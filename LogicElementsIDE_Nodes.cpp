#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/HardwareController.h"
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
#include "src/canvas/OverlayMode.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QStatusBar>
#include <QtCore/QDir>

void LogicElementsIDE::createNodeAtPosition(const QString& nodeType, const QPointF& position)
{
    NodeGraphicsScene* scene = currentScene();
    if (!scene) return;
    if (currentOverlayMode() != OverlayMode::Normal) return;

    if (NodeFactory::isPortNodeType(nodeType) && !scene->isInModuleEditMode()) {
        statusBar()->showMessage("Port Input and Port Output elements can only be used inside a module.", 3000);
        return;
    }

    m_projectUndoController->recordUndoPreState();
    m_sheetController->syncProjectModel();

    if (nodeType.startsWith("Module:", Qt::CaseInsensitive)) {
        QString modId = nodeType.mid(7);
        ModuleDefinition* def = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
        if (def) {
            createModuleInstance(def, position);
            m_projectUndoController->commitUndoPostState(QString("Add %1").arg(nodeType));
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
                if (panels().palette) panels().palette->populateNodeTree();
            }
            createModuleInstance(projDef, position);
            m_projectUndoController->commitUndoPostState(QString("Add %1").arg(nodeType));
            return;
        }
    }

    BoardProfile currentProf = panels().board ? panels().board->currentProfile() : BoardProfile();
    NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(nodeType, currentProf, m_projectModel);
    if (node) {
        node->setPos(position);

        scene->addNode(node);

        // Keep NodeGraph model synchronized
        if (m_projectModel->currentGraph()) {
            m_projectModel->currentGraph()->addNode(node);
        }

        if (scene->isInModuleEditMode()) {
            if (auto* mDef = scene->getEditingModule()) {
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

        panels().console->logInfo(QString("Placed element: %1 (%2)").arg(nodeType, node->title()));
        m_compilationController->syncCircuitUsage();
        m_projectUndoController->commitUndoPostState(QString("Add %1").arg(nodeType));
    }
}

void LogicElementsIDE::syncCustomNodesFromProfile(const BoardProfile& profile)
{
    NodeFactory* factory = NodeFactory::instance();
    if (!factory) return;

    for (const auto& cdef : factory->getRegisteredCustomNodes()) {
        factory->unregisterCustomNode(cdef.typeId);
    }

    for (const auto& def : profile.customNodes()) {
        factory->registerCustomNode(def);
    }

    if (panels().palette) {
        panels().palette->populateNodeTree();
    }
}

void LogicElementsIDE::useBoard(BoardProfile board)
{
    if (m_projectModel) {
        board.applyOverrides(m_projectModel->pinAliases(), m_projectModel->pinDebounceOverrides());
        m_projectModel->setBoardProfile(board);
        m_projectModel->setTargetDevice(board.name());
    }
    if (panels().board) panels().board->setProfile(board);
    if (m_hardwareController) m_hardwareController->updateBoardStatus();
    if (panels().properties) panels().properties->setBoardProfile(board);
    if (panels().palette) panels().palette->setBoardProfile(board);
    syncCustomNodesFromProfile(board);
    synchronizeAllNodeAliases(board);
    m_compilationController->syncCircuitUsage();
}

void LogicElementsIDE::synchronizeAllNodeAliases(const BoardProfile& prof)
{
    if (!m_projectModel) return;

    QList<NodeGraph*> graphs = m_projectModel->graphs();
    for (ModuleDefinition* module : m_projectModel->modules()) graphs.append(module ? module->graph() : nullptr);
    for (NodeGraph* graph : graphs) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            const auto rename = [&](auto* pin) {
                if (!pin) return;
                pin->setAlias(NodeDefaultConfigurator::getEffectiveAlias(pin->address(), prof, m_projectModel));
                pin->update();
            };
            rename(qobject_cast<DigitalInputNode*>(node));
            rename(qobject_cast<DigitalOutputNode*>(node));
            rename(qobject_cast<AnalogInputNode*>(node));
            rename(qobject_cast<AnalogOutputNode*>(node));
        }
    }

    for (auto* view : m_sheetController->views()) {
        if (view->scene()) view->scene()->update();
        if (view->viewport()) view->viewport()->update();
    }
}

void LogicElementsIDE::importCustomNodes()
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

    BoardProfile prof = panels().board->currentProfile();
    int addedCount = 0;
    for (const auto& def : imported) {
        prof.addCustomNode(def);
        addedCount++;
    }
    panels().board->setProfile(prof);
    syncCustomNodesFromProfile(prof);

    panels().console->logInfo(QString("Imported %1 custom node(s) into current board profile '%2'.").arg(addedCount).arg(prof.name()));
    QMessageBox::information(this, "Import Successful", QString("Successfully imported %1 custom node(s).").arg(addedCount));
}

void LogicElementsIDE::exportCustomNodes()
{
    const BoardProfile& prof = panels().board->currentProfile();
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
        panels().console->logInfo(QString("Exported %1 custom node(s) to %2").arg(nodes.size()).arg(fileName));
        QMessageBox::information(this, "Export Successful", QString("Successfully exported %1 custom node(s) to:\n%2").arg(nodes.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Error", QString("Failed to export custom nodes:\n%1").arg(error));
    }
}

void LogicElementsIDE::onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes)
{
    if (nodes.isEmpty()) return;

    // They belong to the board on the cable. The project keeps its own until the user takes over the board.
    panels().board->updateLiveBoard(m_comms->lastProfile());
    QStringList names;
    for (const auto& def : nodes) names << def.displayName;
    panels().console->logInfo(QString("Custom elements on the connected board: %1").arg(names.join(", ")));
}
