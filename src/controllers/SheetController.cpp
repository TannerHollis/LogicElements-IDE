#include "stdafx.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/SceneGraphBinder.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableManager.h"
#include "../widgets/NewTabButton.h"
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QKeySequence>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>

SheetController::SheetController(QWidget* window, ProjectModel* project, const IdePanels& panels, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_panels(panels)
{
    createTabs();
}

void SheetController::createTabs()
{
    m_tabWidget = new QTabWidget(m_window);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);

    QTabBar* bar = m_tabWidget->tabBar();
    m_addTabButton = new NewTabButton(bar);
    connect(m_addTabButton, &QToolButton::clicked, this, &SheetController::createSheet);
    bar->installEventFilter(this);
    bar->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(bar, &QTabBar::customContextMenuRequested, this, &SheetController::showTabBarContextMenu);

    connect(m_tabWidget, &QTabWidget::currentChanged, this, &SheetController::onCurrentChanged);
    connect(m_tabWidget, &QTabWidget::tabBarDoubleClicked, this, &SheetController::renameTab);
    connect(m_tabWidget, &QTabWidget::tabCloseRequested, this, &SheetController::closeSheet);
}

bool SheetController::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::Resize:
    case QEvent::LayoutRequest:
    case QEvent::Show:
    case QEvent::Move:
    case QEvent::ChildAdded:
    case QEvent::ChildRemoved:
        updateAddTabButtonPosition();
        QTimer::singleShot(0, this, &SheetController::updateAddTabButtonPosition); // and once the tabs have their new places
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

void SheetController::updateAddTabButtonPosition()
{
    if (!m_addTabButton) return;
    const QTabBar* bar = m_tabWidget->tabBar();
    const int size = m_addTabButton->width();
    int x = 6;
    int y = qMax(0, (bar->height() - size) / 2);
    if (m_tabWidget->count() > 0) {
        const QRect last = bar->tabRect(m_tabWidget->count() - 1);
        y = last.top() + qMax(0, (last.height() - size) / 2);
        x = last.right() + 4;
        if (x + size > bar->width()) x = qMax(0, bar->width() - size - 4);
    }
    m_addTabButton->move(x, y);
    m_addTabButton->show();
    m_addTabButton->raise();
}

// --- The tab in front

NodeGraphicsView* SheetController::currentView() const { return m_currentView; }
NodeGraphicsScene* SheetController::currentScene() const { return m_currentScene; }

NodeGraphicsView* SheetController::viewIn(QWidget* page)
{
    if (auto* view = qobject_cast<NodeGraphicsView*>(page)) return view;
    return page ? page->findChild<NodeGraphicsView*>() : nullptr; // a module has its view in a page
}

QList<NodeGraphicsView*> SheetController::views() const
{
    QList<NodeGraphicsView*> found;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (NodeGraphicsView* view = viewIn(m_tabWidget->widget(i))) found.append(view);
    }
    return found;
}

QList<NodeGraphicsScene*> SheetController::scenes() const
{
    QList<NodeGraphicsScene*> found;
    for (const NodeGraphicsView* view : views()) {
        if (auto* scene = qobject_cast<NodeGraphicsScene*>(view->scene())) found.append(scene);
    }
    return found;
}

NodeGraph* SheetController::graphOf(const QWidget* page)
{
    return page ? reinterpret_cast<NodeGraph*>(page->property("nodeGraph").value<quintptr>()) : nullptr;
}

void SheetController::setCurrentView(NodeGraphicsView* view)
{
    m_currentView = view;
    m_currentScene = view ? qobject_cast<NodeGraphicsScene*>(view->scene()) : nullptr;
    if (m_currentScene) emit currentSceneChanged(m_currentScene);
}

void SheetController::onCurrentChanged(int index)
{
    updateAddTabButtonPosition();
    if (index < 0) return;

    QWidget* page = m_tabWidget->widget(index);
    setCurrentView(viewIn(page));
    if (m_currentView && isModuleTab(page)) {
        m_currentView->zoomFit();
        updateModuleEditorOverlay(page);
    }

    if (NodeGraph* graph = graphOf(page)) {
        m_projectModel->setCurrentGraph(graph);
    } else if (index < m_projectModel->graphs().size()) {
        m_projectModel->setCurrentGraph(m_projectModel->graphs()[index]);
    }
    updateVariableContext(index);
}

void SheetController::updateVariableContext(int index)
{
    const QWidget* page = m_tabWidget->widget(index);
    if (isModuleTab(page)) {
        m_panels.variables->setActiveContext(QString(), page->property("moduleId").toString(), page->property("moduleName").toString());
    } else {
        m_panels.variables->setActiveContext(m_tabWidget->tabText(index), QString(), QString());
    }
}

void SheetController::makeCurrent(int index)
{
    m_tabWidget->setCurrentIndex(index);
    setCurrentView(viewIn(m_tabWidget->currentWidget())); // also when this tab was in front already
    if (index < m_projectModel->graphs().size()) m_projectModel->setCurrentGraph(m_projectModel->graphs().at(index));
    updateAddTabButtonPosition();
}

void SheetController::applyTheme(const QColor& canvasBg)
{
    for (NodeGraphicsScene* scene : scenes()) scene->applyTheme(canvasBg);
    m_addTabButton->update();
}

// --- Opening

void SheetController::bind(NodeGraphicsView* view, NodeGraph* graph)
{
    SceneGraphBinder::follow(qobject_cast<NodeGraphicsScene*>(view->scene()), graph);
    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(graph)));
    emit canvasCreated(view, graph);
}

NodeGraphicsView* SheetController::createSheetView(NodeGraph* graph)
{
    auto* scene = new NodeGraphicsScene(m_window);
    scene->setProjectModel(m_projectModel);
    auto* view = new NodeGraphicsView(scene, m_window);
    SceneGraphBinder::populate(scene, graph);
    bind(view, graph);
    return view;
}

void SheetController::showNewSheet(NodeGraph* graph)
{
    m_projectModel->addGraph(graph);
    m_projectModel->setCurrentGraph(graph);
    NodeGraphicsView* view = createSheetView(graph);
    m_tabWidget->setCurrentIndex(m_tabWidget->addTab(view, graph->name()));
    updateAddTabButtonPosition();
    setCurrentView(view);
}

void SheetController::createSheet()
{
    const QString name = QString("Circuit %1").arg(m_projectModel->graphs().size() + 1);
    showNewSheet(new NodeGraph(name, m_projectModel));
    m_panels.console->logInfo(QString("Created circuit tab: %1").arg(name));
}

bool SheetController::openProjectSheets()
{
    for (NodeGraph* graph : m_projectModel->graphs()) m_tabWidget->addTab(createSheetView(graph), graph->name());
    return m_tabWidget->count() > 0;
}

void SheetController::duplicateTab(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    const QWidget* page = m_tabWidget->widget(index);
    if (isModuleTab(page)) {
        if (ModuleDefinition* module = m_projectModel->getModule(page->property("moduleId").toString())) duplicateModule(module);
        return;
    }
    NodeGraph* graph = graphOf(page);
    if (!graph && index < m_projectModel->graphs().size()) graph = m_projectModel->graphs()[index];
    if (graph) duplicateSheet(graph);
}

void SheetController::duplicateModule(ModuleDefinition* module)
{
    const QString baseName = module->moduleName() + " (Copy)";
    QString newName = baseName;
    for (int i = 2; m_projectModel->getModuleByName(newName); ++i) newName = QString("%1 %2").arg(baseName).arg(i);
    ModuleDefinition* copy = module->clone(newName);
    m_projectModel->addModule(copy);
    m_panels.palette->populateNodeTree();
    emit moduleOpenRequested(copy);
    m_panels.console->logInfo(QString("Duplicated module '%1' as '%2'").arg(module->moduleName(), newName));
}

void SheetController::duplicateSheet(NodeGraph* graph)
{
    const QString newName = graph->name() + " (Copy)";
    auto* copy = new NodeGraph(newName, m_projectModel);
    JsonSerializer serializer;
    serializer.deserializeGraph(copy, serializer.serializeGraph(graph));
    showNewSheet(copy);
    m_panels.console->logInfo(QString("Duplicated circuit page '%1' as '%2'").arg(graph->name(), newName));
    emit sheetDuplicated();
}

void SheetController::syncProjectModel()
{
    SceneGraphBinder::syncProjectModelFromScenes(m_tabWidget, m_projectModel);
}

// --- Closing

void SheetController::closeAll()
{
    while (m_tabWidget->count() > 0) {
        QWidget* page = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete page;
    }
}

void SheetController::closeSheet(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    QWidget* page = m_tabWidget->widget(index);
    if (isModuleTab(page)) {
        closeModuleTab(index);
        return;
    }
    if (m_tabWidget->count() == 1) {
        m_panels.console->logWarning("Cannot close the only circuit sheet in project.");
        return;
    }

    const QString name = m_tabWidget->tabText(index);
    m_tabWidget->removeTab(index);
    updateAddTabButtonPosition();
    if (index < m_projectModel->graphs().size()) m_projectModel->removeGraph(m_projectModel->graphs()[index]);
    page->deleteLater();
    m_panels.console->logInfo(QString("Closed circuit sheet '%1'").arg(name));
}

void SheetController::closeOtherTabs(int keepIndex)
{
    if (keepIndex < 0 || keepIndex >= m_tabWidget->count()) return;
    const QWidget* keep = m_tabWidget->widget(keepIndex);
    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        if (m_tabWidget->widget(i) != keep) closeSheet(i);
    }
}

void SheetController::closeTabsToRight(int fromIndex)
{
    if (fromIndex < 0) return;
    for (int i = m_tabWidget->count() - 1; i > fromIndex; --i) closeSheet(i);
}

// --- The menu of a tab, and its name

void SheetController::showTabBarContextMenu(const QPoint& pos)
{
    const int index = m_tabWidget->tabBar()->tabAt(pos);
    const bool onTab = index >= 0 && index < m_tabWidget->count();
    const bool isModule = onTab && isModuleTab(m_tabWidget->widget(index));

    QMenu menu(m_window);
    if (onTab) {
        m_tabWidget->setCurrentIndex(index);
        menu.addAction(isModule ? "Rename Module..." : "Rename Page...", this, [this, index] { renameTab(index); });
        menu.addSeparator();
    }
    QAction* newPage = menu.addAction("New Page", this, &SheetController::createSheet);
    newPage->setShortcut(QKeySequence::AddTab);
    if (onTab) {
        menu.addAction(isModule ? "Duplicate Module" : "Duplicate Page", this, [this, index] { duplicateTab(index); });
        menu.addSeparator();
        QAction* close = menu.addAction("Close", this, [this, index] { closeSheet(index); });
        close->setEnabled(isModule || m_tabWidget->count() > 1);
        QAction* closeOthers = menu.addAction("Close Other Pages", this, [this, index] { closeOtherTabs(index); });
        closeOthers->setEnabled(m_tabWidget->count() > 1);
        QAction* closeRight = menu.addAction("Close Pages to the Right", this, [this, index] { closeTabsToRight(index); });
        closeRight->setEnabled(index < m_tabWidget->count() - 1);
    }
    menu.exec(m_tabWidget->tabBar()->mapToGlobal(pos));
}

void SheetController::renameTab(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    const bool isModule = isModuleTab(m_tabWidget->widget(index));

    QString oldName = m_tabWidget->tabText(index);
    if (isModule && oldName.startsWith("[Mod] ")) oldName = oldName.mid(6);

    bool ok = false;
    const QString newName = QInputDialog::getText(m_window, isModule ? "Rename Module" : "Rename Circuit Page",
                                                  isModule ? "Enter new module name:" : "Enter new page name:",
                                                  QLineEdit::Normal, oldName, &ok).trimmed();
    if (!ok || newName.isEmpty()) return;
    if (isModule) renameModule(index, newName);
    else renameSheet(index, oldName, newName);
    updateAddTabButtonPosition();
}

void SheetController::renameModule(int index, const QString& newName)
{
    QWidget* page = m_tabWidget->widget(index);
    m_tabWidget->setTabText(index, QString("[Mod] %1").arg(newName));
    ModuleDefinition* module = m_projectModel->getModule(page->property("moduleId").toString());
    if (module) module->setModuleName(newName);
    if (NodeGraph* graph = graphOf(page)) graph->setName(newName);
    page->setProperty("moduleName", newName);
    updateModuleEditorOverlay(page, module);
    updateVariableContext(index);
    m_panels.console->logInfo(QString("Renamed module to '%1'").arg(newName));
}

void SheetController::renameSheet(int index, const QString& oldName, const QString& newName)
{
    m_tabWidget->setTabText(index, newName);
    if (NodeGraph* graph = graphOf(m_tabWidget->widget(index))) {
        graph->setName(newName);
    } else if (index < m_projectModel->graphs().size()) {
        m_projectModel->graphs()[index]->setName(newName);
    }
    m_projectModel->variables()->renameCircuit(oldName, newName);
    emit m_projectModel->graphRenamed(oldName, newName);
    m_projectModel->setModified(true);
    updateVariableContext(index);
    m_panels.console->logInfo(QString("Renamed circuit page to '%1'").arg(newName));
}
