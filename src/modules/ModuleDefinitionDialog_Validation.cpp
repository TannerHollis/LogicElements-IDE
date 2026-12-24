#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "ModuleDefinition.h"
#include "../elements/PortNodes.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/NodeGraph.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../serialization/JsonSerializer.h"
#include "../circuit/DataType.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTabWidget>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QList>

bool ModuleDefinitionDialog::validateAndSave()
{
    if (!m_definition) return false;

    QString modName = m_nameEdit->text().trimmed();
    if (modName.isEmpty()) {
        QMessageBox::warning(this, "Validation Error", "Module name cannot be empty.");
        m_tabs->setCurrentIndex(0);
        m_nameEdit->setFocus();
        return false;
    }

    // Validate inputs
    QSet<QString> seenInNames;
    struct PinRowData {
        QString name;
        DataType dt;
        QString nodeId;
    };
    QList<PinRowData> inPins;
    for (int r = 0; r < m_inputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_inputsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Input pin in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        if (seenInNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate input pin name '%1'.").arg(name));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        seenInNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_inputsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Boolean;
        QString nodeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        inPins.append({name, dt, nodeId});
    }

    // Validate outputs
    QSet<QString> seenOutNames;
    QList<PinRowData> outPins;
    for (int r = 0; r < m_outputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_outputsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Output pin in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        if (seenOutNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate output pin name '%1'.").arg(name));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        seenOutNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_outputsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Boolean;
        QString nodeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        outPins.append({name, dt, nodeId});
    }

    // Validate parameters
    QSet<QString> seenParamNames;
    struct ParamRowData {
        QString name;
        DataType dt;
        QString defaultValue;
        QString description;
    };
    QList<ParamRowData> params;
    static QRegularExpression identRegex("^[a-zA-Z_][a-zA-Z0-9_]*$");
    for (int r = 0; r < m_paramsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_paramsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(1);
            return false;
        }
        if (!identRegex.match(name).hasMatch()) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter name '%1' is invalid. Must start with a letter or underscore and contain only alphanumeric characters and underscores.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }
        if (seenParamNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate parameter name '%1'.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }

        QString excludeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        if (excludeId.isEmpty()) {
            if (VariableDefinition* existingParam = m_definition->getParameter(name)) {
                excludeId = existingParam->variableId();
            }
        }
        if (!VariableManager::instance()->isVariableNameAvailable(name, VariableScope::ModuleParameter, m_definition->moduleId(), excludeId)) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter name '%1' collides with an existing variable or parameter in the project or scope.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }

        seenParamNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_paramsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Float;
        QTableWidgetItem* valItem = m_paramsTable->item(r, 2);
        QString valStr = valItem ? valItem->text().trimmed() : QString();
        QTableWidgetItem* descItem = m_paramsTable->item(r, 3);
        QString descStr = descItem ? descItem->text().trimmed() : QString();
        params.append({name, dt, valStr, descStr});
    }

    // Update metadata
    m_definition->setModuleName(modName);
    m_definition->setDescription(m_descriptionEdit->toPlainText().trimmed());

    // Update parameters
    QList<VariableDefinition*> existingParams = m_definition->parameters();
    for (VariableDefinition* p : existingParams) {
        if (!seenParamNames.contains(p->name().toLower())) {
            m_definition->removeParameter(p->name());
        }
    }
    for (const auto& p : params) {
        QVariant typedVal = p.defaultValue;
        if (p.dt == DataType::Boolean) {
            typedVal = (p.defaultValue.compare("true", Qt::CaseInsensitive) == 0 || p.defaultValue == "1");
        } else if (p.dt == DataType::Integer) {
            bool ok = false;
            int iv = p.defaultValue.toInt(&ok);
            if (ok) typedVal = iv;
        } else if (p.dt == DataType::Float) {
            bool ok = false;
            double dv = p.defaultValue.toDouble(&ok);
            if (ok) typedVal = dv;
        }
        m_definition->addParameter(p.name, p.dt, typedVal, p.description);
    }
    if (VariableManager* vm = VariableManager::instance()) {
        vm->scheduleSaveVariables();
    }

    // Synchronize boundary pins with Graph
    NodeGraph* modGraph = m_definition->graph();
    if (!modGraph) {
        modGraph = new NodeGraph(m_definition->moduleName(), m_definition);
        if (!m_definition->internalGraph().isEmpty()) {
            JsonSerializer serializer;
            serializer.deserializeGraph(modGraph, m_definition->internalGraph());
        }
        m_definition->setGraph(modGraph);
    }

    // If graph has no nodes yet but pins existed, populate initial port nodes
    if (modGraph->nodes().isEmpty()) {
        qreal initialInY = 50.0;
        for (const auto& pin : m_definition->inputPins()) {
            PortInputNode* pinIn = new PortInputNode();
            pinIn->setPortName(pin.name);
            pinIn->setPortDataType(pin.dataType);
            pinIn->setPos(40.0, initialInY);
            modGraph->addNode(pinIn);
            initialInY += 90.0;
        }
        qreal initialOutY = 50.0;
        for (const auto& pin : m_definition->outputPins()) {
            PortOutputNode* pinOut = new PortOutputNode();
            pinOut->setPortName(pin.name);
            pinOut->setPortDataType(pin.dataType);
            pinOut->setPos(500.0, initialOutY);
            modGraph->addNode(pinOut);
            initialOutY += 90.0;
        }
    }

    // Check if graph is currently open in an active NodeGraphicsScene
    QGraphicsScene* openScene = nullptr;
    for (NodeBase* n : modGraph->nodes()) {
        if (n && n->scene()) {
            openScene = n->scene();
            break;
        }
    }

    // Match and update PortInputNodes
    QList<PortInputNode*> existingInNodes;
    for (NodeBase* n : modGraph->nodes()) {
        if (auto* pinIn = qobject_cast<PortInputNode*>(n)) {
            existingInNodes.append(pinIn);
        }
    }

    QSet<PortInputNode*> retainedInNodes;
    qreal inY = 50.0;
    for (const auto& p : inPins) {
        PortInputNode* targetNode = nullptr;
        if (!p.nodeId.isEmpty()) {
            for (PortInputNode* inNode : existingInNodes) {
                if (inNode->nodeId() == p.nodeId) {
                    targetNode = inNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            for (PortInputNode* inNode : existingInNodes) {
                if (!retainedInNodes.contains(inNode) && inNode->portName().compare(p.name, Qt::CaseInsensitive) == 0) {
                    targetNode = inNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            targetNode = new PortInputNode();
            targetNode->setPos(40.0, inY);
            modGraph->addNode(targetNode);
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->addNode(targetNode);
                } else {
                    openScene->addItem(targetNode);
                }
            }
        } else {
            targetNode->setPos(targetNode->pos().x(), inY);
        }

        targetNode->setPortName(p.name);
        targetNode->setPortDataType(p.dt);
        retainedInNodes.insert(targetNode);
        inY += 90.0;
    }

    // Remove obsolete input port nodes
    for (PortInputNode* inNode : existingInNodes) {
        if (!retainedInNodes.contains(inNode)) {
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->removeNode(inNode);
                } else {
                    openScene->removeItem(inNode);
                }
            }
            modGraph->removeNode(inNode);
            delete inNode;
        }
    }

    // Match and update PortOutputNodes
    QList<PortOutputNode*> existingOutNodes;
    for (NodeBase* n : modGraph->nodes()) {
        if (auto* pinOut = qobject_cast<PortOutputNode*>(n)) {
            existingOutNodes.append(pinOut);
        }
    }

    QSet<PortOutputNode*> retainedOutNodes;
    qreal outY = 50.0;
    for (const auto& p : outPins) {
        PortOutputNode* targetNode = nullptr;
        if (!p.nodeId.isEmpty()) {
            for (PortOutputNode* outNode : existingOutNodes) {
                if (outNode->nodeId() == p.nodeId) {
                    targetNode = outNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            for (PortOutputNode* outNode : existingOutNodes) {
                if (!retainedOutNodes.contains(outNode) && outNode->portName().compare(p.name, Qt::CaseInsensitive) == 0) {
                    targetNode = outNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            targetNode = new PortOutputNode();
            targetNode->setPos(500.0, outY);
            modGraph->addNode(targetNode);
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->addNode(targetNode);
                } else {
                    openScene->addItem(targetNode);
                }
            }
        } else {
            targetNode->setPos(targetNode->pos().x(), outY);
        }

        targetNode->setPortName(p.name);
        targetNode->setPortDataType(p.dt);
        retainedOutNodes.insert(targetNode);
        outY += 90.0;
    }

    // Remove obsolete output port nodes
    for (PortOutputNode* outNode : existingOutNodes) {
        if (!retainedOutNodes.contains(outNode)) {
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->removeNode(outNode);
                } else {
                    openScene->removeItem(outNode);
                }
            }
            modGraph->removeNode(outNode);
            delete outNode;
        }
    }

    // Sync definition from graph (sorts vertically, updates pin lists, serializes internal graph, emits pinsChanged)
    m_definition->syncFromGraph(modGraph);
    emit m_definition->moduleChanged();

    return true;
}
