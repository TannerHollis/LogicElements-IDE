#include "stdafx.h"
#include "LogicElementsStudio.h"
#include "src/nodes/NodeFactory.h"
#include "src/nodes/NodeDefaultConfigurator.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/elements/LogicNodes.h"
#include "src/elements/PortNodes.h"
#include "src/elements/CodeBlockNode.h"
#include "src/elements/CustomNode.h"
#include "src/nodes/CustomNodeDefinition.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/modules/ModuleManager.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/boards/BoardProfile.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QStatusBar>
#include <QtCore/QDir>

void LogicElementsStudio::createNodeAtPosition(const QString& nodeType, const QPointF& position)
{
    if (!m_currentScene) return;
    if (m_currentOverlayMode != OverlayMode::Normal) return;

    if (NodeFactory::isPortNodeType(nodeType) && !m_currentScene->isInModuleEditMode()) {
        statusBar()->showMessage("Port Input and Port Output elements can only be used inside a module.", 3000);
        return;
    }

    recordUndoPreState();
    syncProjectModelFromScenes();

    if (nodeType.startsWith("Module:", Qt::CaseInsensitive)) {
        QString modId = nodeType.mid(7);
        ModuleDefinition* def = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
        if (def) {
            createModuleInstance(def, position);
            commitUndoPostState(QString("Add %1").arg(nodeType));
            return;
        }
    } else if (nodeType.startsWith("MyModule:", Qt::CaseInsensitive)) {
        QString modId = nodeType.mid(9);
        ModuleDefinition* globalDef = ModuleManager::instance()->getModule(modId);
        if (globalDef && m_projectModel) {
            ModuleDefinition* projDef = m_projectModel->getModule(modId);
            if (!projDef) {
                projDef = m_projectModel->getModuleByName(globalDef->moduleName());
            }
            if (!projDef) {
                projDef = globalDef->clone(globalDef->moduleName());
                m_projectModel->addModule(projDef);
                if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
                if (m_projectTreePanel) m_projectTreePanel->refreshTree();
            }
            createModuleInstance(projDef, position);
            commitUndoPostState(QString("Add %1").arg(nodeType));
            return;
        }
    }

    BoardProfile currentProf = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();
    NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(nodeType, currentProf, m_projectModel);
    if (node) {
        node->setPos(position);

        m_currentScene->addNode(node);

        // Keep NodeGraph model synchronized
        if (m_projectModel->currentGraph()) {
            m_projectModel->currentGraph()->addNode(node);
        }

        if (m_currentScene->isInModuleEditMode()) {
            if (auto* mDef = m_currentScene->getEditingModule()) {
                if (auto* pinIn = qobject_cast<PortInputNode*>(node)) {
                    connect(pinIn, &PortInputNode::portChanged, this, [mDef]() {
                        if (mDef->graph()) mDef->syncFromGraph(mDef->graph());
                    });
                } else if (auto* pinOut = qobject_cast<PortOutputNode*>(node)) {
                    connect(pinOut, &PortOutputNode::portChanged, this, [mDef]() {
                        if (mDef->graph()) mDef->syncFromGraph(mDef->graph());
                    });
                }
                if (mDef->graph()) {
                    mDef->syncFromGraph(mDef->graph());
                }
            }
        }

        m_consolePanel->logInfo(QString("Placed element: %1 (%2)").arg(nodeType, node->title()));
        syncCircuitUsage();
        commitUndoPostState(QString("Add %1").arg(nodeType));
    }
}

void LogicElementsStudio::syncCustomNodesFromProfile(const BoardProfile& profile)
{
    NodeFactory* factory = NodeFactory::instance();
    if (!factory) return;

    for (const auto& cdef : factory->getRegisteredCustomNodes()) {
        factory->unregisterCustomNode(cdef.typeId);
    }

    for (const auto& def : profile.customNodes()) {
        factory->registerCustomNode(def);
    }

    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
}

void LogicElementsStudio::synchronizeAllNodeAliases(const BoardProfile& prof)
{
    if (!m_projectModel) return;

    for (NodeGraph* graph : m_projectModel->graphs()) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            if (!node) continue;
            if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
                QString eff = NodeDefaultConfigurator::getEffectiveAlias(din->address(), prof, m_projectModel);
                din->setAlias(eff);
                din->setAddress(din->address());
                din->update();
            } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
                QString eff = NodeDefaultConfigurator::getEffectiveAlias(dout->address(), prof, m_projectModel);
                dout->setAlias(eff);
                dout->setAddress(dout->address());
                dout->update();
            } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
                QString addr = ain->address();
                if (addr.isEmpty()) addr = QString("AIN%1").arg(ain->channel());
                QString eff = NodeDefaultConfigurator::getEffectiveAlias(addr, prof, m_projectModel);
                ain->setAlias(eff);
                ain->updateAppearance();
                ain->update();
            } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
                QString addr = aout->address();
                if (addr.isEmpty()) addr = QString("AOUT%1").arg(aout->channel());
                QString eff = NodeDefaultConfigurator::getEffectiveAlias(addr, prof, m_projectModel);
                aout->setAlias(eff);
                aout->updateAppearance();
                aout->update();
            }
        }
    }

    for (auto* view : allGraphicsViews()) {
        if (view->scene()) view->scene()->update();
        if (view->viewport()) view->viewport()->update();
    }
}

void LogicElementsStudio::importCustomNodes()
{
    QString initialDir = getLastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this, "Import Custom Node(s)", initialDir, "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    setLastOpenLocation(fileName);

    QString error;
    QList<CustomNodeDefinition> imported = CustomNodeDefinition::loadPackageFromFile(fileName, &error);
    if (imported.isEmpty()) {
        CustomNodeDefinition single = CustomNodeDefinition::loadFromFile(fileName, &error);
        if (!single.typeId.isEmpty()) {
            imported.append(single);
        }
    }

    if (imported.isEmpty()) {
        QMessageBox::critical(this, "Import Error", QString("Failed to load custom node(s):\n%1").arg(error.isEmpty() ? "No valid definitions found." : error));
        return;
    }

    BoardProfile prof = m_boardPanel->currentProfile();
    int addedCount = 0;
    for (const auto& def : imported) {
        prof.addCustomNode(def);
        addedCount++;
    }
    m_boardPanel->setProfile(prof);
    syncCustomNodesFromProfile(prof);

    m_consolePanel->logInfo(QString("Imported %1 custom node(s) into current board profile '%2'.").arg(addedCount).arg(prof.name()));
    QMessageBox::information(this, "Import Successful", QString("Successfully imported %1 custom node(s).").arg(addedCount));
}

void LogicElementsStudio::exportCustomNodes()
{
    const BoardProfile& prof = m_boardPanel->currentProfile();
    const QList<CustomNodeDefinition>& nodes = prof.customNodes();
    if (nodes.isEmpty()) {
        QMessageBox::information(this, "Export Custom Nodes", "The current board profile has no custom nodes to export.");
        return;
    }

    QString defaultName = QString("%1_custom_nodes.json").arg(prof.targetArch().toLower());
    QString initialPath = QDir(getLastSaveLocation()).filePath(defaultName);
    QString fileName = QFileDialog::getSaveFileName(this, "Export Custom Nodes Package", initialPath, "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    setLastSaveLocation(fileName);

    QString error;
    if (CustomNodeDefinition::savePackageToFile(fileName, nodes, &error)) {
        m_consolePanel->logInfo(QString("Exported %1 custom node(s) to %2").arg(nodes.size()).arg(fileName));
        QMessageBox::information(this, "Export Successful", QString("Successfully exported %1 custom node(s) to:\n%2").arg(nodes.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Error", QString("Failed to export custom nodes:\n%1").arg(error));
    }
}

void LogicElementsStudio::onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes)
{
    if (nodes.isEmpty()) return;

    BoardProfile prof = m_boardPanel->currentProfile();
    int added = 0;
    for (const auto& def : nodes) {
        prof.addCustomNode(def);
        added++;
    }
    m_boardPanel->setProfile(prof);
    syncCustomNodesFromProfile(prof);

    m_consolePanel->logInfo(QString("Hardware discovery: received %1 custom node(s) from target board.").arg(added));
}
