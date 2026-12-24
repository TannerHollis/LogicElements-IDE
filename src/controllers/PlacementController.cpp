#include "stdafx.h"
#include "PlacementController.h"
#include "CompilationController.h"
#include "ModuleWorkspaceController.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../boards/BoardPanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../nodes/NodeFactory.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../utils/TestRun.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStatusBar>

PlacementController::PlacementController(IdeWindow* window, ProjectModel* project, SheetController* sheets, const IdePanels& panels, ProjectUndoController* undo,
                                         CompilationController* compilation, ModuleWorkspaceController* modules, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_sheets(sheets)
    , m_panels(panels)
    , m_undo(undo)
    , m_compilation(compilation)
    , m_modules(modules)
{
    connect(m_panels.palette, &NodePalettePanel::nodeRequested, this, &PlacementController::createNodeAtPosition);
}

void PlacementController::attach(NodeGraphicsScene* scene)
{
    connect(scene, &NodeGraphicsScene::createRegionRequested, this, [this](const QPointF& position) { createRegionFromSelection(position); });
    connect(scene, &NodeGraphicsScene::nodeRequested, this, &PlacementController::createNodeAtPosition);
}

NodeGraph* PlacementController::graphOf(const NodeGraphicsScene* scene) const
{
    const ModuleDefinition* module = scene->isInModuleEditMode() ? scene->getEditingModule() : nullptr;
    return module ? module->graph() : m_projectModel->currentGraph();
}

void PlacementController::createNodeAtPosition(const QString& nodeType, const QPointF& position)
{
    NodeGraphicsScene* scene = m_sheets->currentScene();
    if (!scene || scene->overlayMode() != OverlayMode::Normal) return;
    if (NodeFactory::isPortNodeType(nodeType) && !scene->isInModuleEditMode()) {
        m_window->statusBar()->showMessage("Port Input and Port Output elements can only be used inside a module.", 3000);
        return;
    }

    m_undo->recordUndoPreState();
    m_sheets->syncProjectModel();
    if (ModuleDefinition* module = requestedModule(nodeType)) m_modules->createModuleInstance(module, position);
    else if (!placeElement(scene, nodeType, position)) return;
    keepInModule(scene);
    m_undo->commitUndoPostState(QString("Add %1").arg(nodeType));
}

ModuleDefinition* PlacementController::requestedModule(const QString& nodeType)
{
    if (nodeType.startsWith("Module:", Qt::CaseInsensitive)) return m_projectModel->getModule(nodeType.mid(7));
    if (!nodeType.startsWith("MyModule:", Qt::CaseInsensitive)) return nullptr;

    // The project gets its own copy of a module from this computer
    const QString id = nodeType.mid(9);
    const ModuleDefinition* mine = ModuleManager::instance()->getModule(id);
    if (!mine) return nullptr;
    ModuleDefinition* module = m_projectModel->getModule(id);
    if (!module) module = m_projectModel->getModuleByName(mine->moduleName());
    if (!module) {
        module = mine->clone(mine->moduleName());
        m_projectModel->addModule(module);
        m_panels.palette->populateNodeTree();
    }
    return module;
}

bool PlacementController::placeElement(NodeGraphicsScene* scene, const QString& nodeType, const QPointF& position)
{
    NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(nodeType, m_panels.board->currentProfile(), m_projectModel);
    if (!node) return false;
    node->setPos(position);
    scene->addNode(node);
    if (NodeGraph* graph = graphOf(scene)) graph->addNode(node);
    followPort(node, scene->getEditingModule());

    m_panels.console->logInfo(QString("Placed element: %1 (%2)").arg(nodeType, node->title()));
    m_compilation->syncCircuitUsage();
    return true;
}

/** The interface of a module follows its ports */
void PlacementController::followPort(NodeBase* node, ModuleDefinition* module)
{
    if (!module) return;
    const auto sync = [module] { module->syncFromGraph(module->graph()); };
    if (auto* in = qobject_cast<PortInputNode*>(node)) connect(in, &PortInputNode::portChanged, this, sync);
    else if (auto* out = qobject_cast<PortOutputNode*>(node)) connect(out, &PortOutputNode::portChanged, this, sync);
}

/** A module is saved as JSON. Without this, undo and Save don't know what was put into it */
void PlacementController::keepInModule(const NodeGraphicsScene* scene)
{
    if (ModuleDefinition* module = scene->getEditingModule()) module->syncFromGraph(module->graph());
}

QString PlacementController::askSubtitle()
{
    if (isTestRun()) return "Region";
    bool ok = false;
    const QString subtitle = QInputDialog::getText(m_window, "Create Circuit Region", "Enter region subtitle (displayed in top-left corner):",
                                                   QLineEdit::Normal, "Region", &ok).trimmed();
    if (!ok) return QString();
    return subtitle.isEmpty() ? QString("Region") : subtitle;
}

QRectF PlacementController::regionAround(const NodeGraphicsScene* scene, const QPointF& fallbackPos)
{
    QRectF around;
    for (NodeBase* node : scene->selectedNodes()) {
        if (!qobject_cast<RegionNode*>(node)) around = around.united(node->sceneBoundingRect());
    }
    if (around.isNull()) return QRectF(scene->snapToGrid() ? scene->snapToGrid(fallbackPos) : fallbackPos, QSizeF(320, 200));
    around.adjust(-28, -44, 28, 28); // room for the subtitle at the top
    return QRectF(around.topLeft(), around.size().expandedTo(QSizeF(180, 120)));
}

RegionNode* PlacementController::createRegionFromSelection(const QPointF& fallbackPos, const QString& subtitle)
{
    NodeGraphicsScene* scene = m_sheets->currentScene();
    if (!scene || scene->overlayMode() != OverlayMode::Normal) return nullptr;
    const QString text = subtitle.trimmed().isEmpty() ? askSubtitle() : subtitle.trimmed();
    if (text.isEmpty()) return nullptr;

    const QRectF area = regionAround(scene, fallbackPos);
    m_undo->recordUndoPreState();
    auto* region = new RegionNode;
    region->setSubtitle(text);
    region->setPos(area.topLeft());
    region->setRegionSize(area.width(), area.height());
    scene->addNode(region);
    if (NodeGraph* graph = graphOf(scene)) graph->addNode(region);
    keepInModule(scene);

    scene->clearSelection();
    region->setSelected(true);
    m_panels.properties->setNode(region);
    m_panels.console->logInfo(QString("Created circuit region '%1'").arg(text));
    m_undo->commitUndoPostState("Create Region");
    return region;
}
