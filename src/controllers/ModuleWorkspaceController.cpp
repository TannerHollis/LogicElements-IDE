#include "stdafx.h"
#include "ModuleWorkspaceController.h"
#include "CompilationController.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../boards/BoardPanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/SceneGraphBinder.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../modules/ModuleNode.h"
#include "../modules/SubcircuitExtractor.h"
#include "../nodes/NodeFactory.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../utils/TestRun.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

ModuleWorkspaceController::ModuleWorkspaceController(IdeWindow* window, ProjectModel* project, JsonSerializer* serializer, SheetController* sheets,
                                                     const IdePanels& panels, ProjectUndoController* undo, CompilationController* compilation,
                                                     QLabel* statusLabel, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_serializer(serializer)
    , m_sheets(sheets)
    , m_panels(panels)
    , m_undo(undo)
    , m_compilation(compilation)
    , m_statusLabel(statusLabel)
{
}

void ModuleWorkspaceController::attach(NodeGraphicsScene* scene, NodeGraph* graph)
{
    for (NodeBase* node : graph->nodes()) followModuleNode(node);
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) followModuleNode(node);
        m_compilation->syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
        if (auto* module = qobject_cast<ModuleNode*>(node)) openModuleEditor(module->definition());
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &ModuleWorkspaceController::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &ModuleWorkspaceController::navigateToNode);
    connect(scene, &NodeGraphicsScene::editModulePropertiesRequested, this, [this](ModuleDefinition* module) { editDefinition(module, 1); });
}

// Also for a node that is followed already, for one that comes back
void ModuleWorkspaceController::followModuleNode(NodeBase* node)
{
    auto* module = qobject_cast<ModuleNode*>(node);
    if (!module) return;
    module->disconnect(this);
    connect(module, &ModuleNode::moduleEditRequested, this, &ModuleWorkspaceController::openModuleEditor);
    connect(module, &ModuleNode::instanceEditRequested, this, [this](ModuleNode* instance) { openModuleEditor(instance->definition()); });
    connect(module, &ModuleNode::moduleEditorDialogRequested, this, &ModuleWorkspaceController::openModuleDefinitionDialog);
    connect(module, &ModuleNode::makeUniqueRequested, this, &ModuleWorkspaceController::makeUnique);
}

void ModuleWorkspaceController::createModuleInstance(ModuleDefinition* module, const QPointF& position)
{
    NodeGraphicsScene* scene = m_sheets->currentScene();
    if (!module || !scene) return;

    auto* node = new ModuleNode(module);
    node->setPos(position);
    followModuleNode(node);
    scene->addNode(node);
    if (NodeGraph* graph = m_projectModel->currentGraph()) graph->addNode(node);

    m_panels.console->logInfo(QString("Placed module instance: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    m_compilation->syncCircuitUsage();
}

void ModuleWorkspaceController::openModuleDefinitionDialog(ModuleNode* node)
{
    if (!node || !node->definition()) return;
    editDefinition(node->definition());
    if (m_panels.properties->currentNode() == node) m_panels.properties->setNode(node);
}

void ModuleWorkspaceController::editDefinition(ModuleDefinition* module, int initialTab)
{
    if (!module) return;
    ModuleDefinitionDialog dlg(module, m_window);
    if (initialTab > 0) dlg.setCurrentTab(initialTab);
    if (dlg.exec() != QDialog::Accepted) return;

    m_projectModel->setModified(true);
    m_panels.console->logInfo(QString("Updated module definition: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    const int tab = m_sheets->moduleTab(module->moduleId());
    if (tab >= 0) {
        QWidget* page = m_sheets->tabWidget()->widget(tab);
        m_sheets->tabWidget()->setTabText(tab, module->moduleName());
        page->setProperty("moduleName", module->moduleName());
        m_sheets->updateModuleEditorOverlay(page, module);
    }
    m_compilation->syncCircuitUsage();
    if (NodeGraphicsScene* scene = m_sheets->currentScene()) scene->update();
    m_panels.variables->refreshVariables();
}

void ModuleWorkspaceController::makeUnique(ModuleNode* node)
{
    if (!node) return;
    node->setMakeUniqueHandled(true);
    const ModuleDefinition* original = node->definition();
    if (!original) return;
    const QString name = askUniqueName(original->moduleName() + " (Copy)");
    if (name.isEmpty()) return;

    m_undo->recordUndoPreState();
    ModuleDefinition* copy = original->clone(name);
    m_projectModel->addModule(copy);
    node->setDefinition(copy);
    node->setReferencedModuleId(copy->moduleId());
    m_panels.console->logInfo(QString("Made module instance unique: created '%1' (%2)").arg(copy->moduleName(), copy->moduleId()));
    m_compilation->syncCircuitUsage();
    if (m_panels.properties->currentNode() == node) m_panels.properties->setNode(node);
    if (NodeGraphicsScene* scene = m_sheets->currentScene()) scene->update();
    m_undo->commitUndoPostState("Make Module Unique");
}

/** Empty if the user cancels, or takes a name that another module has */
QString ModuleWorkspaceController::askUniqueName(const QString& baseName)
{
    QString proposed = baseName;
    for (int i = 2; m_projectModel->getModuleByName(proposed); ++i) proposed = QString("%1 %2").arg(baseName).arg(i);
    if (isTestRun()) return proposed;

    bool ok = false;
    const QString name = QInputDialog::getText(m_window, "Make Module Unique", "Enter a name for the new unique module definition:",
                                               QLineEdit::Normal, proposed, &ok).trimmed();
    if (!ok || name.isEmpty()) return QString();
    if (m_projectModel->getModuleByName(name) || m_projectModel->getModule(name)) {
        QMessageBox::warning(m_window, "Make Module Unique",
                             QString("A module named '%1' already exists in the project. Please choose a unique name.").arg(name));
        return QString();
    }
    return name;
}

QList<ModuleWorkspaceController::Instance> ModuleWorkspaceController::instancesOf(ModuleDefinition* module) const
{
    QList<NodeGraph*> graphs = m_projectModel->graphs();
    for (ModuleDefinition* other : m_projectModel->modules()) {
        if (other && other != module) graphs.append(other->graph());
    }
    QList<Instance> found;
    for (NodeGraph* graph : graphs) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            auto* instance = qobject_cast<ModuleNode*>(node);
            if (instance && (instance->referencedModuleId() == module->moduleId() || instance->definition() == module)) found.append({graph, instance});
        }
    }
    return found;
}

bool ModuleWorkspaceController::confirmDelete(const QString& name, int instances)
{
    const auto buttons = QMessageBox::Yes | QMessageBox::Cancel;
    if (instances == 0) {
        return QMessageBox::question(m_window, "Delete Module",
                                     QString("Are you sure you want to delete module '%1' from the project?").arg(name),
                                     buttons, QMessageBox::Cancel) == QMessageBox::Yes;
    }
    return QMessageBox::warning(m_window, "Delete Module",
                                QString("Module '%1' is currently used by %2 instance(s) in the project.\n\n"
                                        "Deleting this module will destroy all %2 instance(s) and their connections.\n\n"
                                        "Are you sure you want to proceed?").arg(name).arg(instances),
                                buttons, QMessageBox::Cancel) == QMessageBox::Yes;
}

void ModuleWorkspaceController::destroy(const Instance& instance)
{
    const auto& [graph, node] = instance;
    if (auto* scene = qobject_cast<NodeGraphicsScene*>(node->scene())) scene->removeNode(node);
    graph->removeNode(node);
    delete node;
}

void ModuleWorkspaceController::deleteProjectModule(ModuleDefinition* module)
{
    if (!module) return;
    const QString id = module->moduleId();
    const QString name = module->moduleName();
    const QList<Instance> instances = instancesOf(module);
    if (!confirmDelete(name, instances.size())) return;

    for (const Instance& instance : instances) destroy(instance);
    m_sheets->closeModuleTab(m_sheets->moduleTab(id));
    m_projectModel->removeModule(id);
    delete module;

    m_panels.palette->populateNodeTree();
    m_compilation->syncCircuitUsage();
    announce(QString("Deleted module '%1' and destroyed %2 instance(s).").arg(name).arg(instances.size()));
}

void ModuleWorkspaceController::announce(const QString& message)
{
    m_panels.console->logInfo(message);
    m_window->statusBar()->showMessage(message, 4000);
}

// Note: saveModuleToMyModules and deleteMyModule are implemented in ModuleWorkspaceController_Library.cpp.

/** A module that was only loaded has its elements as JSON. Opening it makes them */
NodeGraph* ModuleWorkspaceController::graphOf(ModuleDefinition* module)
{
    if (module->graph()) return module->graph();
    auto* graph = new NodeGraph(module->moduleName(), module);
    if (!module->internalGraph().isEmpty()) m_serializer->deserializeGraph(graph, module->internalGraph());
    module->setGraph(graph);
    return graph;
}

/** The interface of the module follows its ports */
void ModuleWorkspaceController::keepInterface(ModuleDefinition* module, NodeGraph* graph)
{
    const auto sync = [module, graph] { module->syncFromGraph(graph); };
    for (NodeBase* node : graph->nodes()) {
        if (auto* in = qobject_cast<PortInputNode*>(node)) connect(in, &PortInputNode::portChanged, this, sync);
        else if (auto* out = qobject_cast<PortOutputNode*>(node)) connect(out, &PortOutputNode::portChanged, this, sync);
    }
}

QWidget* ModuleWorkspaceController::createEditorPage(ModuleDefinition* module, NodeGraph* graph)
{
    auto* page = new QWidget(m_window);
    page->setProperty("isModuleTab", true);
    page->setProperty("moduleId", module->moduleId());
    page->setProperty("moduleName", module->moduleName());
    page->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(graph)));

    auto* scene = new NodeGraphicsScene(page);
    scene->setProjectModel(m_projectModel);
    scene->setModuleEditMode(true, module); // has a background of its own
    auto* view = new NodeGraphicsView(scene, page);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(view);

    SceneGraphBinder::populate(scene, graph);
    keepInterface(module, graph);
    m_sheets->bind(view, graph);
    connect(scene, &NodeGraphicsScene::nodeRequested, this, [this, scene, graph](const QString& nodeType, const QPointF& position) {
        placeInModule(scene, graph, nodeType, position);
    });
    return page;
}

void ModuleWorkspaceController::placeInModule(NodeGraphicsScene* scene, NodeGraph* graph, const QString& nodeType, const QPointF& position)
{
    m_undo->recordUndoPreState();
    NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(nodeType, m_panels.board->currentProfile(), m_projectModel);
    if (!node) return;
    node->setPos(position);
    scene->addNode(node);
    graph->addNode(node);
    followModuleNode(node);
    if (auto* in = qobject_cast<PortInputNode*>(node)) connect(in, &PortInputNode::portChanged, scene, [scene] { scene->update(); });
    else if (auto* out = qobject_cast<PortOutputNode*>(node)) connect(out, &PortOutputNode::portChanged, scene, [scene] { scene->update(); });
    m_compilation->syncCircuitUsage();
    m_undo->commitUndoPostState(QString("Add %1").arg(nodeType));
}

void ModuleWorkspaceController::openModuleEditor(ModuleDefinition* module)
{
    if (!module) return;
    const int openTab = m_sheets->moduleTab(module->moduleId());
    if (openTab >= 0) {
        m_sheets->makeCurrent(openTab);
        return;
    }

    const bool modified = m_projectModel->isModified();
    QWidget* page = createEditorPage(module, graphOf(module));
    m_sheets->openModuleTab(page, module->moduleName());
    m_projectModel->setModified(modified); // making its graph counts as a change, opening it doesn't
    m_sheets->updateModuleEditorOverlay(page, module);
    m_panels.console->logInfo(QString("Opened module editor for: %1 (%2)").arg(module->moduleName(), module->moduleId()));
}

bool ModuleWorkspaceController::showIn(NodeGraphicsView* view, NodeBase* target)
{
    if (!view || !target->scene() || view->scene() != target->scene()) return false;
    target->scene()->clearSelection();
    target->setSelected(true);
    view->centerOn(target);
    m_panels.properties->setNode(target);
    return true;
}

void ModuleWorkspaceController::navigateToNode(NodeBase* target)
{
    if (!target) return;
    QTabWidget* tabs = m_sheets->tabWidget();
    for (int i = 0; i < tabs->count(); ++i) {
        NodeGraphicsView* view = SheetController::viewIn(tabs->widget(i));
        if (!view || view->scene() != target->scene()) continue;
        tabs->setCurrentIndex(i);
        showIn(view, target);
        m_statusLabel->setText(QString("Navigated to tag '%1' in tab '%2'").arg(target->title(), tabs->tabText(i)));
        return;
    }
    for (ModuleDefinition* module : m_projectModel->modules()) {
        if (!module || !module->graph() || !module->graph()->nodes().contains(target)) continue;
        openModuleEditor(module);
        showIn(m_sheets->currentView(), target);
        m_statusLabel->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(module->moduleName(), target->title()));
        return;
    }
}

void ModuleWorkspaceController::createModuleFromSelection()
{
    NodeGraphicsScene* scene = m_sheets->currentScene();
    if (!scene) return;
    const QList<NodeBase*> selected = scene->selectedNodes();
    if (selected.isEmpty()) {
        QMessageBox::information(m_window, "Create Module", "Please select one or more nodes to convert into a module.");
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(m_window, "Create Module from Selection", "Enter module name:", QLineEdit::Normal, "NewModule", &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    if (m_projectModel->getModuleByName(name) || m_projectModel->getModule(name)) {
        QMessageBox::warning(m_window, "Create Module", QString("A module named '%1' already exists. Please choose a different name.").arg(name));
        return;
    }

    const auto result = SubcircuitExtractor::extract(selected, name, scene, m_projectModel, [this](ModuleNode* node) { followModuleNode(node); });
    if (!result.success) {
        QMessageBox::warning(m_window, "Create Module", result.errorMessage);
        return;
    }
    scene->clearSelection();
    if (result.moduleNode) result.moduleNode->setSelected(true);
    m_panels.palette->populateNodeTree();
    m_panels.console->logInfo(QString("Created module '%1' from selection (%2 nodes converted)").arg(name).arg(selected.size()));
    m_compilation->syncCircuitUsage();
}
