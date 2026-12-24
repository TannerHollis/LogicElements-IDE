#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/SceneGraphBinder.h"
#include "src/canvas/ConnectionManager.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/utils/HelpManager.h"
#include "src/modules/ModuleEditorWindow.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/modules/ModuleEditChoiceDialog.h"
#include "src/modules/ModuleDefinitionDialog.h"
#include "src/modules/ModuleManager.h"
#include "src/modules/ModuleCreationDialog.h"
#include "src/elements/PortNodes.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/serialization/JsonSerializer.h"
#include "src/nodes/NodeFactory.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/elements/LogicNodes.h"
#include "src/nodes/CustomNodeDefinition.h"
#include "src/clipboard/ClipboardManager.h"
#include "src/boards/ProjectSettingsDialog.h"
#include "src/panels/VariablePanel.h"
#include "src/variables/VariableManager.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/dialogs/ApplicationOptionsDialog.h"
#include "src/dialogs/LowFpsPromptDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/utils/GpuUtils.h"
#include "src/styles/ThemeManager.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/HardwareController.h"
#include "src/controllers/ProjectManager.h"
#include "src/controllers/CompareController.h"
#include "src/controllers/ExportController.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/HelpController.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/OverlayModeController.h"
#include "src/controllers/ModuleWorkspaceController.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/MenuActionManager.h"
#include "src/controllers/ToolBarManager.h"
#include "src/settings/AppSettings.h"
#include "src/canvas/OverlayMode.h"
#include "src/dialogs/BoardWindow.h"
#include "src/utils/TestRun.h"
#include "src/widgets/NewTabButton.h"
#include <iostream>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QToolButton>
#include <QtGui/QPainter>
#include <QtGui/QEnterEvent>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>


bool LogicElementsIDE::s_autoLoadLastProject = true;

void LogicElementsIDE::setAutoLoadLastProject(bool enable)
{
    s_autoLoadLastProject = enable;
}

bool LogicElementsIDE::autoLoadLastProject()
{
    return s_autoLoadLastProject;
}

LogicElementsIDE::LogicElementsIDE(QWidget *parent)
    : IdeWindow(parent)
{
    ui.setupUi(this);
    
    setWindowTitle("LogicElements IDE");
    setWindowIcon(QIcon(":/LogicElementsIDE/resources/icons/app_icon.svg"));
    resize(1400, 900);
    
    // Core models & engines
    m_projectModel = new ProjectModel(this);
    ClipboardManager::instance()->setProjectModel(m_projectModel);
    m_serializer = new JsonSerializer(this);
    m_comms = new BoardComms(this);
    m_compiler = new CircuitCompiler();
    m_compilationController = new CompilationController(this);
    m_circuitTimer = new QTimer(this);
    m_circuitTimer->setSingleShot(true);
    m_circuitTimer->setInterval(400); // a pause in typing: the check takes up to 0.1 s in a large project
    connect(m_circuitTimer, &QTimer::timeout, this, &LogicElementsIDE::syncCircuitUsage);
    m_hardwareController = new HardwareController(this, this);
    m_projectManager = new ProjectManager(this, this);
    m_exportController = new ExportController(this, this);
    m_compareController = new CompareController(this);
    m_sheetController = new SheetController(this, this);
    m_helpController = new HelpController(this, this);
    m_canvasActionController = new CanvasActionController(this);
    m_projectUndoController = new ProjectUndoController(this, this);
    m_undoStack = m_projectUndoController->undoStack();
    m_overlayModeController = new OverlayModeController(this, this);
    m_moduleWorkspaceController = new ModuleWorkspaceController(this, this);
    AppSettings::ensureDirectoriesAndMigrate();
    ModuleManager::instance()->ensureModulesDirectory();
    ModuleManager::instance()->loadAllModules();
    VariableManager::instance()->loadVariables();

    m_menuActionManager = new MenuActionManager(this, this);
    m_menuActionManager->followUndoStack(m_undoStack);
    m_toolBarManager = new ToolBarManager(this, actions(), this);
    m_dockLayoutManager = new DockLayoutManager(this, actions(), m_projectModel, this);
    m_boardWindow = new BoardWindow(this);
    setupCentralWidget();
    setupConnections();
    connectActions();
    connectToolBars();

    m_compilationController->setContext(
        m_tabWidget,
        m_projectModel,
        panels().board,
        panels().console,
        panels().disassembly,
        m_dockLayoutManager->disasmDock(),
        m_dockLayoutManager->consoleDock(),
        m_toolBarManager->statusLabel(),
        m_compiler);

    m_hardwareController->setContext(
        m_comms,
        panels().board,
        panels().console,
        m_compilationController,
        m_boardWindow->portCombo(),
        m_boardWindow->slotCombo(),
        m_boardWindow->connectButton(),
        m_boardWindow->readBoardButton(),
        m_boardWindow->uploadButton(),
        m_boardWindow->runButton(),
        m_boardWindow->stopButton(),
        m_boardWindow->resetButton(),
        m_toolBarManager->monitorAction(),
        m_boardWindow->progressBar(),
        m_toolBarManager->boardStatusLabel(),
        m_toolBarManager->statusLabel(),
        panels().terminalOutput,
        panels().terminalInput);
    m_hardwareController->updateHardwareToolbarState(false);

    
    m_projectManager->setContext(m_projectModel, m_serializer, panels().console, m_menuActionManager->recentProjectsMenu());

    m_exportController->setContext(
        m_projectModel,
        panels().board,
        panels().console,
        m_serializer,
        panels().disassembly,
        m_dockLayoutManager->disasmDock(),
        m_toolBarManager->statusLabel());
    connect(m_exportController, &ExportController::binaryImported, this, [this](const QByteArray& data) {
        m_latestBinary = data;
    });

    m_sheetController->setContext(m_tabWidget, m_projectModel, panels().console, panels().variables, [this]() {
        updateAddTabButtonPosition();
    });

    restoreWindowStateAndGeometry();
    updateRecentProjectsMenu();

    bool projectLoaded = false;
    if (s_autoLoadLastProject && !isTestRun()) {
        QSettings settings("LogicElements", "LogicElementsIDE");
        QString lastProject = settings.value("lastProject").toString();
        if (!lastProject.isEmpty() && QFile::exists(lastProject)) {
            projectLoaded = openProjectFile(lastProject);
        }
    }

    if (!projectLoaded) {
        m_startedEmpty = true;
        createNewGraph();
        m_projectModel->setModified(false);
    }

    if (m_projectUndoController) {
        m_projectUndoController->reset();
    }

    applyDarkTheme();
    syncCustomNodesFromProfile(panels().board->currentProfile());
    onRefreshPortsClicked();
    updateAddTabButtonPosition();
}

LogicElementsIDE::~LogicElementsIDE()
{
    // The variables of the project go one by one, and each would build the inspector of the selected element again
    VariableManager::instance()->disconnect(this);
    if (m_serViewer) {
        delete m_serViewer;
        m_serViewer = nullptr;
    }
    if (m_eventViewer) {
        delete m_eventViewer;
        m_eventViewer = nullptr;
    }
    if (m_comms) {
        m_comms->disconnect(this);
        m_comms->setLiveMonitoringEnabled(false);
        if (m_comms->isConnected()) {
            m_comms->disconnectFromPort();
        }
        delete m_comms;
        m_comms = nullptr;
    }
    if (m_projectUndoController) {
        m_projectUndoController->reset();
    }
    delete m_compiler;
    m_compiler = nullptr;
}

bool LogicElementsIDE::maybeSave()
{
    return m_projectManager ? m_projectManager->maybeSave() : true;
}

void LogicElementsIDE::closeEvent(QCloseEvent* event)
{
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    saveWindowStateAndGeometry();
    if (m_serViewer && m_serViewer->isVisible()) {
        m_serViewer->close();
    }
    if (m_eventViewer && m_eventViewer->isVisible()) {
        m_eventViewer->close();
    }
    if (m_comms) {
        m_comms->disconnect(this);
        m_comms->setLiveMonitoringEnabled(false);
        if (m_comms->isConnected()) {
            m_comms->disconnectFromPort();
        }
    }
    IdeWindow::closeEvent(event);
}

void LogicElementsIDE::resizeEvent(QResizeEvent* event)
{
    IdeWindow::resizeEvent(event);
    if (m_dockLayoutManager) m_dockLayoutManager->keepInspectorWidth();
}

void LogicElementsIDE::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F1) {
        openDocumentation();
        event->accept();
        return;
    }
    IdeWindow::keyPressEvent(event);
}

bool LogicElementsIDE::eventFilter(QObject* watched, QEvent* event)
{
    if (m_tabWidget && watched == m_tabWidget->tabBar()) {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest ||
            event->type() == QEvent::Show || event->type() == QEvent::Move ||
            event->type() == QEvent::ChildAdded || event->type() == QEvent::ChildRemoved) {
            updateAddTabButtonPosition();
            QTimer::singleShot(0, this, &LogicElementsIDE::updateAddTabButtonPosition);
        }
    }
    if (watched && (event->type() == QEvent::Resize || event->type() == QEvent::Paint ||
                    event->type() == QEvent::LayoutRequest || event->type() == QEvent::Move)) {
        if (auto* overlay = watched->findChild<QLabel*>("moduleScopeOverlay")) {
            if (overlay->pos() != QPoint(16, 16)) {
                overlay->move(16, 16);
            }
            overlay->raise();
        }
    }
    return IdeWindow::eventFilter(watched, event);
}

void LogicElementsIDE::updateAddTabButtonPosition()
{
    if (!m_tabWidget || !m_addTabButton) return;
    QTabBar* bar = m_tabWidget->tabBar();
    if (!bar) return;

    int count = m_tabWidget->count();
    const int btnWidth = 20;
    const int btnHeight = 20;

    int y = 0;
    if (count > 0) {
        QRect lastRect = bar->tabRect(count - 1);
        y = lastRect.top() + qMax(0, (lastRect.height() - btnHeight) / 2);
        int x = lastRect.right() + 4;

        if (x + btnWidth <= bar->width()) {
            m_addTabButton->move(x, y);
        } else {
            m_addTabButton->move(qMax(0, bar->width() - btnWidth - 4), y);
        }
    } else {
        y = qMax(0, (bar->height() - btnHeight) / 2);
        m_addTabButton->move(6, y);
    }

    m_addTabButton->show();
    m_addTabButton->raise();
}

// Note: Help guide launchers, contextual documentation routing, and About dialog handling
// (openUserManual, openDocumentation, openModulesGuide, openDspProtectionGuide, openCompilerGuide,
// openPlatformGuide, openCustomNodesGuide, openBoardProfilesGuide, openDocsFolder, openAboutDialog)
// have been decomposed into LogicElementsIDE_Help.cpp.

void LogicElementsIDE::createNewGraph()
{
    QString graphName = QString("Circuit %1").arg(m_projectModel->graphs().size() + 1);
    NodeGraph* graph = new NodeGraph(graphName, m_projectModel);
    m_projectModel->addGraph(graph);
    m_projectModel->setCurrentGraph(graph);

    NodeGraphicsView* view = SceneGraphBinder::createViewForGraph(graph, this);
    int tabIndex = m_tabWidget->addTab(view, graphName);
    m_tabWidget->setCurrentIndex(tabIndex);
    updateAddTabButtonPosition();

    m_currentView = view;
    m_currentScene = view ? qobject_cast<NodeGraphicsScene*>(view->scene()) : nullptr;
    if (panels().palette && m_currentScene) {
        panels().palette->setScene(m_currentScene);
    }

    panels().console->logInfo(QString("Created circuit tab: %1").arg(graphName));
}

void LogicElementsIDE::openGraph(const QString& graphName)
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (m_tabWidget->tabText(i) == graphName) {
            m_tabWidget->setCurrentIndex(i);
            return;
        }
    }
}

// Note: syncCircuitUsage() is implemented in LogicElementsIDE_Views.cpp.

void LogicElementsIDE::syncProjectModelFromScenes()
{
    SceneGraphBinder::syncProjectModelFromScenes(m_tabWidget, m_projectModel);
}

void LogicElementsIDE::saveWindowStateAndGeometry()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->saveWindowStateAndGeometry();
    }
}

void LogicElementsIDE::restoreWindowStateAndGeometry()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->restoreWindowStateAndGeometry();
    }
}

QJsonObject LogicElementsIDE::captureProjectSnapshot()
{
    return m_projectUndoController ? m_projectUndoController->captureProjectSnapshot() : QJsonObject();
}

void LogicElementsIDE::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (m_projectUndoController) {
        m_projectUndoController->restoreProjectSnapshot(snapshot);
    }
}

void LogicElementsIDE::recordUndoPreState()
{
    if (m_projectUndoController) {
        m_projectUndoController->recordUndoPreState();
    }
}

void LogicElementsIDE::commitUndoPostState(const QString& actionName)
{
    if (m_projectUndoController) {
        m_projectUndoController->commitUndoPostState(actionName);
    }
}

void LogicElementsIDE::undo()
{
    if (m_projectUndoController) {
        m_projectUndoController->undo();
    }
}

void LogicElementsIDE::redo()
{
    if (m_projectUndoController) {
        m_projectUndoController->redo();
    }
}

void LogicElementsIDE::updateWindowTitle()
{
    setWindowTitle(QString("LogicElements IDE - %1").arg(m_projectModel->projectName()));
}

void LogicElementsIDE::applyDarkTheme()
{
    QString themeId = AppSettings::currentThemeId();
    ThemeManager::instance()->applyTheme(themeId, this);
}

// Note: Project options, settings dialog, board configuration loading, autosave timer,
// and export/import pipeline dispatch are implemented in LogicElementsIDE_Config.cpp.

// Note: Canvas navigation, alignment, tag navigation, and overlay modes are implemented in LogicElementsIDE_Views.cpp.

// Note: Circuit compilation, firmware flashing, telemetry, live monitoring, and SIL are implemented in LogicElementsIDE_Hardware.cpp.

// Note: Subcircuit extraction, module instances, overlays, and module tabs are implemented in LogicElementsIDE_Modules.cpp.

// Note: Node canvas placement, pin alias sync, and custom node registration are implemented in LogicElementsIDE_Nodes.cpp.

void LogicElementsIDE::setupCentralWidget()
{
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);

    m_addTabButton = new NewTabButton(m_tabWidget->tabBar());
    connect(m_addTabButton, &QToolButton::clicked, this, &LogicElementsIDE::createNewGraph);
    m_tabWidget->tabBar()->installEventFilter(this);
    m_tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tabWidget->tabBar(), &QTabBar::customContextMenuRequested, this, &LogicElementsIDE::onTabBarContextMenu);
    connect(m_tabWidget, &QTabWidget::currentChanged, this, &LogicElementsIDE::updateAddTabButtonPosition);

    auto* center = new QWidget(this);
    auto* layout = new QVBoxLayout(center);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_performanceBanner = new PerformanceBannerWidget(center);
    m_performanceBanner->setVisible(false);
    connect(m_performanceBanner, &PerformanceBannerWidget::openSettingsRequested, this, [this] { openApplicationOptions(2); });
    layout->addWidget(m_performanceBanner);
    layout->addWidget(m_tabWidget, 1);
    setCentralWidget(center);
    setupAutosaveTimer();
}
