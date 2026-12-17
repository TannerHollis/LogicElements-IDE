#include "stdafx.h"
#include "CodeBlockNode.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../models/NodeGraph.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableManager.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleDefinition.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QMenu>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>

static DataType parseDataTypeString(const QString& typeStr)
{
    QString s = typeStr.toLower().trimmed();
    if (s.startsWith("bool")) return DataType::Boolean;
    if (s.startsWith("int")) return DataType::Integer;
    if (s.startsWith("complex")) return DataType::Complex;
    return DataType::Float;
}

static bool areIoListsEquivalent(const QVariantList& a, const QVariantList& b)
{
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        QVariantMap ma = a[i].toMap();
        QVariantMap mb = b[i].toMap();
        if (ma.value("name").toString().trimmed() != mb.value("name").toString().trimmed()) {
            return false;
        }
        if (ma.value("type").toString().trimmed().toLower() != mb.value("type").toString().trimmed().toLower()) {
            return false;
        }
    }
    return true;
}

CodeBlockNode::CodeBlockNode(QGraphicsItem* parent, const QString& typeId)
    : NodeBase(typeId, parent)
{
    if (typeId == "CODE_BLOCK") {
        setTitle("CODE BLOCK");
    } else {
        setTitle("HDL BLOCK");
    }
    setBackgroundColor(QColor(40, 53, 147)); // Deep Indigo

    // Default HDL block logic
    QString defaultCode = QStringLiteral(
        "// LogicElements HDL Block\n"
        "// Inputs: in_a, in_b\n"
        "// Outputs: out\n"
        "// Use 'wire' for combinational nets and 'reg' for clocked registers (z^-1)\n"
        "out = in_a + in_b;\n"
    );
    setProperty("code", defaultCode);

    QVariantList defaultInputs = {
        QVariantMap{{"name", "in_a"}, {"type", "float"}},
        QVariantMap{{"name", "in_b"}, {"type", "float"}}
    };
    setProperty("inputs", defaultInputs);

    QVariantList defaultOutputs = {
        QVariantMap{{"name", "out"}, {"type", "float"}}
    };
    setProperty("outputs", defaultOutputs);

    rebuildPins();
}

QString CodeBlockNode::code() const
{
    return getProperty("code").toString();
}

void CodeBlockNode::setCode(const QString& code)
{
    setProperty("code", code);
}

QVariantList CodeBlockNode::inputsList() const
{
    return getProperty("inputs").toList();
}

void CodeBlockNode::setInputsList(const QVariantList& inputs)
{
    setProperty("inputs", inputs);
    rebuildPins();
}

QVariantList CodeBlockNode::outputsList() const
{
    return getProperty("outputs").toList();
}

void CodeBlockNode::setOutputsList(const QVariantList& outputs)
{
    setProperty("outputs", outputs);
    rebuildPins();
}

void CodeBlockNode::syncConfiguration()
{
    rebuildPins();
}

void CodeBlockNode::rebuildPins()
{
    struct DesiredPinInfo {
        QString name;
        DataType dataType;
    };

    // 1. Gather desired input pins
    QList<DesiredPinInfo> desiredInputs;
    QVariantList ins = inputsList();
    for (const auto& item : ins) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString().trimmed();
        QString typeStr = m.value("type").toString().trimmed();
        if (name.isEmpty()) continue;

        DataType dt = parseDataTypeString(typeStr);
        // Check for array syntax e.g. float[4]
        int bpos = typeStr.indexOf('[');
        if (bpos != -1) {
            int endpos = typeStr.indexOf(']', bpos);
            if (endpos != -1) {
                int arrLen = typeStr.mid(bpos + 1, endpos - bpos - 1).trimmed().toInt();
                if (arrLen > 0 && arrLen <= 32) {
                    for (int k = 0; k < arrLen; ++k) {
                        desiredInputs.append({QString("%1_%2").arg(name).arg(k), dt});
                    }
                    continue;
                }
            }
        }
        desiredInputs.append({name, dt});
    }

    // 2. Gather desired output pins
    QList<DesiredPinInfo> desiredOutputs;
    QVariantList outs = outputsList();
    for (const auto& item : outs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString().trimmed();
        QString typeStr = m.value("type").toString().trimmed();
        if (name.isEmpty()) continue;

        DataType dt = parseDataTypeString(typeStr);
        int bpos = typeStr.indexOf('[');
        if (bpos != -1) {
            int endpos = typeStr.indexOf(']', bpos);
            if (endpos != -1) {
                int arrLen = typeStr.mid(bpos + 1, endpos - bpos - 1).trimmed().toInt();
                if (arrLen > 0 && arrLen <= 32) {
                    for (int k = 0; k < arrLen; ++k) {
                        desiredOutputs.append({QString("%1_%2").arg(name).arg(k), dt});
                    }
                    continue;
                }
            }
        }
        desiredOutputs.append({name, dt});
    }

    // 3. Fast path check: if existing pins already match desired pins, do not touch pins or wires!
    bool inputsMatch = (m_inputPins.size() == desiredInputs.size());
    if (inputsMatch) {
        for (int i = 0; i < desiredInputs.size(); ++i) {
            if (m_inputPins[i]->name() != desiredInputs[i].name ||
                m_inputPins[i]->dataType() != desiredInputs[i].dataType) {
                inputsMatch = false;
                break;
            }
        }
    }

    bool outputsMatch = (m_outputPins.size() == desiredOutputs.size());
    if (outputsMatch) {
        for (int i = 0; i < desiredOutputs.size(); ++i) {
            if (m_outputPins[i]->name() != desiredOutputs[i].name ||
                m_outputPins[i]->dataType() != desiredOutputs[i].dataType) {
                outputsMatch = false;
                break;
            }
        }
    }

    if (inputsMatch && outputsMatch) {
        return;
    }

    // 4. Reconcile pins safely without destroying connections to unchanged pins
    auto reconcilePinList = [this](QList<NodePin*>& currentPins, const QList<DesiredPinInfo>& desiredPins, PinType pType) {
        QList<NodePin*> newPinList;
        QSet<NodePin*> keptPins;

        auto removePinSafely = [this](NodePin* pin) {
            if (!pin) return;
            if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto conns = pin->connections();
                for (NodeConnection* conn : conns) {
                    if (conn) ngs->removeConnection(conn);
                }
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        };

        for (const auto& desired : desiredPins) {
            NodePin* match = nullptr;
            for (NodePin* existing : currentPins) {
                if (existing && !keptPins.contains(existing) && existing->name() == desired.name) {
                    match = existing;
                    break;
                }
            }

            if (match) {
                if (match->dataType() != desired.dataType) {
                    match->setDataType(desired.dataType);
                    if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                        const auto conns = match->connections();
                        for (NodeConnection* conn : conns) {
                            if (!conn) continue;
                            NodePin* other = (conn->startPin() == match) ? conn->endPin() : conn->startPin();
                            if (other && (desired.dataType != other->dataType())) {
                                ngs->removeConnection(conn);
                            }
                        }
                    }
                }
                keptPins.insert(match);
                newPinList.append(match);
            } else {
                NodePin* newPin = new NodePin(desired.name, pType, desired.dataType, this);
                connect(newPin, &NodePin::pinClicked, this, &CodeBlockNode::onPinClicked);
                connect(newPin, &NodePin::dataTypeChanged, this, &CodeBlockNode::onPinDataTypeChanged);
                newPinList.append(newPin);
            }
        }

        for (NodePin* existing : currentPins) {
            if (existing && !keptPins.contains(existing)) {
                removePinSafely(existing);
            }
        }

        currentPins = newPinList;
    };

    reconcilePinList(m_inputPins, desiredInputs, PinType::Input);
    reconcilePinList(m_outputPins, desiredOutputs, PinType::Output);

    updateNodeSize();
    layoutPins();
    update();
    if (scene()) {
        scene()->update();
    }
}

void CodeBlockNode::openCodeBlockEditor()
{
    QWidget* parentWidget = nullptr;
    if (scene() && !scene()->views().isEmpty()) {
        parentWidget = scene()->views().first();
    }

    QString activeCircuit;
    QString activeModule;

    if (graph()) {
        activeCircuit = graph()->name();
        if (ModuleManager::instance()) {
            for (ModuleDefinition* mod : ModuleManager::instance()->getAllModules()) {
                if (mod && mod->graph() == graph()) {
                    activeModule = mod->moduleId();
                    break;
                }
            }
        }
    }

    if (VariableManager::instance()) {
        if (activeCircuit.isEmpty()) {
            activeCircuit = VariableManager::instance()->activeCircuit();
        }
        if (activeModule.isEmpty()) {
            activeModule = VariableManager::instance()->activeModule();
        }
    }

    CodeBlockEditorDialog dlg(code(), inputsList(), outputsList(), parentWidget, activeCircuit, activeModule, title());
    if (dlg.exec() == QDialog::Accepted) {
        bool codeChanged = (code() != dlg.code());
        bool inputsChanged = !areIoListsEquivalent(inputsList(), dlg.inputs());
        bool outputsChanged = !areIoListsEquivalent(outputsList(), dlg.outputs());
        QString newTitle = dlg.blockTitle().trimmed();
        if (newTitle.isEmpty()) {
            newTitle = (nodeType() == "CODE_BLOCK") ? tr("CODE BLOCK") : tr("HDL BLOCK");
        }
        bool titleChanged = (title() != newTitle);

        if (titleChanged) {
            setTitle(newTitle);
            emit propertyChanged("title", newTitle);
        }
        if (codeChanged) {
            setCode(dlg.code());
            emit propertyChanged("code", code());
        }
        if (inputsChanged) {
            setProperty("inputs", dlg.inputs());
            emit propertyChanged("inputs", dlg.inputs());
        }
        if (outputsChanged) {
            setProperty("outputs", dlg.outputs());
            emit propertyChanged("outputs", dlg.outputs());
        }

        if (inputsChanged || outputsChanged) {
            rebuildPins();
        }

        if (graph() && (codeChanged || inputsChanged || outputsChanged || titleChanged)) {
            emit graph()->graphChanged();
        }
    }
}

void CodeBlockNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    event->accept();
    openCodeBlockEditor();
}

void CodeBlockNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Ensure node is selected
    if (!isSelected()) {
        if (scene()) scene()->clearSelection();
        setSelected(true);
    }

    QMenu contextMenu;
    QAction* editAction = contextMenu.addAction(tr("Edit HDL Block..."));
    editAction->setFont(QFont(contextMenu.font().family(), contextMenu.font().pointSize(), QFont::Bold));
    connect(editAction, &QAction::triggered, this, &CodeBlockNode::openCodeBlockEditor);

    QAction* renameAction = contextMenu.addAction(tr("Rename Block..."));
    connect(renameAction, &QAction::triggered, this, [this]() {
        bool ok = false;
        QString newTitle = QInputDialog::getText(nullptr, tr("Rename HDL Block"),
                                                 tr("Block Title:"), QLineEdit::Normal,
                                                 title(), &ok);
        if (ok) {
            QString trimmed = newTitle.trimmed();
            if (trimmed.isEmpty()) {
                trimmed = (nodeType() == "CODE_BLOCK") ? tr("CODE BLOCK") : tr("HDL BLOCK");
            }
            if (trimmed != title()) {
                setTitle(trimmed);
                emit propertyChanged("title", trimmed);
                if (graph()) {
                    emit graph()->graphChanged();
                }
            }
        }
    });

    contextMenu.addSeparator();

    // Standard items
    QAction* copyAction = contextMenu.addAction(tr("Copy"));
    QAction* delAction = contextMenu.addAction(tr("Delete"));
    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(delAction, &QAction::triggered, this, &NodeBase::deleteRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}

void CodeBlockNode::serializeToJson(QJsonObject& el, const BoardProfile& board,
                                    QMap<NodeBase*, QString>& nodeAddresses,
                                    int& autoDinIdx, int& autoDoutIdx) const
{
    Q_UNUSED(board);
    Q_UNUSED(nodeAddresses);
    Q_UNUSED(autoDinIdx);
    Q_UNUSED(autoDoutIdx);

    el["type"] = nodeType().isEmpty() ? "HDL_BLOCK" : nodeType();
    el["code"] = getProperty("code").toString();

    QJsonArray inArr;
    QVariant inVar = getProperty("inputs");
    if (inVar.canConvert<QVariantList>()) {
        for (const auto& item : inVar.toList()) {
            QVariantMap m = item.toMap();
            QJsonObject io;
            io["name"] = m.value("name").toString().toLower();
            QString tStr = m.value("type").toString().toLower();
            io["type"] = tStr.isEmpty() ? "float" : tStr;
            inArr.append(io);
        }
    }
    el["inputs"] = inArr;

    QJsonArray outArr;
    QVariant outVar = getProperty("outputs");
    if (outVar.canConvert<QVariantList>()) {
        for (const auto& item : outVar.toList()) {
            QVariantMap m = item.toMap();
            QJsonObject oo;
            oo["name"] = m.value("name").toString().toLower();
            QString tStr = m.value("type").toString().toLower();
            oo["type"] = tStr.isEmpty() ? "float" : tStr;
            outArr.append(oo);
        }
    }
    el["outputs"] = outArr;

    // Attach scoped variables visible to this code block element
    QJsonObject cbVars;
    QVariant propVars = getProperty("_scoped_variables");
    if (propVars.isValid() && propVars.canConvert<QVariantMap>()) {
        QVariantMap vm = propVars.toMap();
        for (auto it = vm.begin(); it != vm.end(); ++it) {
            QVariant v = it.value();
            if (v.typeId() == QMetaType::Bool) {
                cbVars[it.key()] = v.toBool();
            } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                cbVars[it.key()] = v.toInt();
            } else {
                bool ok = false;
                double d = v.toDouble(&ok);
                if (ok) {
                    cbVars[it.key()] = d;
                } else {
                    cbVars[it.key()] = v.toString();
                }
            }
        }
    } else if (VariableManager::instance()) {
        QString nodeCircuit;
        QString nodeModule;
        if (graph()) {
            nodeCircuit = graph()->name();
        }
        if (ModuleManager::instance()) {
            for (ModuleDefinition* modDef : ModuleManager::instance()->getAllModules()) {
                if (modDef && modDef->graph() == graph()) {
                    nodeModule = modDef->moduleId();
                    break;
                }
            }
        }
        for (VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(nodeCircuit, nodeModule)) {
            if (!vd || vd->name().isEmpty()) continue;
            QVariant v = VariableManager::instance()->resolveVariableValue(vd->name(), nodeCircuit, nodeModule);
            if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                cbVars[vd->name()] = v.toBool();
            } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                cbVars[vd->name()] = v.toInt();
            } else {
                bool ok = false;
                double d = v.toDouble(&ok);
                if (ok) {
                    cbVars[vd->name()] = d;
                } else {
                    cbVars[vd->name()] = v.toString();
                }
            }
        }
    }
    if (!cbVars.isEmpty()) {
        el["variables"] = cbVars;
    }
}


