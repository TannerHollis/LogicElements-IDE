#include "stdafx.h"
#include "LogicElementsUI.h"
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


bool LogicElementsUI::s_autoLoadLastProject = true;

void LogicElementsUI::setAutoLoadLastProject(bool enable)
{
    s_autoLoadLastProject = enable;
}

bool LogicElementsUI::autoLoadLastProject()
{
    return s_autoLoadLastProject;
}

LogicElementsUI::LogicElementsUI(QWidget *parent)
    : QMainWindow(parent)
    , m_tabWidget(nullptr)
    , m_currentView(nullptr)
    , m_currentScene(nullptr)
    , m_projectTreeDock(nullptr)
    , m_nodePaletteDock(nullptr)
    , m_propertiesDock(nullptr)
    , m_consoleDock(nullptr)
    , m_moduleDock(nullptr)
    , m_boardDock(nullptr)
    , m_disasmDock(nullptr)
    , m_terminalDock(nullptr)
    , m_projectTreePanel(nullptr)
    , m_nodePalettePanel(nullptr)
    , m_propertiesPanel(nullptr)
    , m_consolePanel(nullptr)
    , m_modulePanel(nullptr)
    , m_boardPanel(nullptr)
    , m_variablePanel(nullptr)
    , m_rightTabWidget(nullptr)
    , m_addTabButton(nullptr)
    , m_disasmText(nullptr)
    , m_terminalOutput(nullptr)
    , m_terminalInput(nullptr)
    , m_hardwareToolBar(nullptr)
    , m_portCombo(nullptr)
    , m_refreshPortsBtn(nullptr)
    , m_connectBtn(nullptr)
    , m_queryBoardBtn(nullptr)
    , m_compileBtn(nullptr)
    , m_slotCombo(nullptr)
    , m_uploadBtn(nullptr)
    , m_runBtn(nullptr)
    , m_stopBtn(nullptr)
    , m_resetBtn(nullptr)
    , m_monitorAction(nullptr)
    , m_uploadProgressBar(nullptr)
    , m_currentOverlayMode(OverlayMode::Normal)
    , m_layerModeCombo(nullptr)
    , m_layerActionGroup(nullptr)
    , m_layerNormalAction(nullptr)
    , m_layerEventRec1Action(nullptr)
    , m_layerEventRec2Action(nullptr)
    , m_layerEventRec3Action(nullptr)
    , m_statusLabel(nullptr)
    , m_coordinateLabel(nullptr)
    , m_boardStatusLabel(nullptr)
    , m_projectModel(nullptr)
    , m_serializer(nullptr)
    , m_comms(nullptr)
    , m_compiler(nullptr)
    , m_recentProjectsMenu(nullptr)
{
    ui.setupUi(this);
    
    setWindowTitle("LogicElements IDE - Microcontroller PLC Studio");
    setWindowIcon(QIcon(":/LogicElementsUI/resources/icons/app_icon.svg"));
    resize(1400, 900);
    
    // Core models & engines
    m_projectModel = new ProjectModel(this);
    ClipboardManager::instance()->setProjectModel(m_projectModel);
    m_serializer = new JsonSerializer(this);
    m_comms = new BoardComms(this);
    m_compiler = new CircuitCompiler();
    m_compilationController = new CompilationController(this);
    m_hardwareController = new HardwareController(this, this);
    m_projectManager = new ProjectManager(this, this);
    m_exportController = new ExportController(this, this);
    m_sheetController = new SheetController(this, this);
    m_helpController = new HelpController(this, this);
    m_canvasActionController = new CanvasActionController(this);
    m_projectUndoController = new ProjectUndoController(this, this);
    m_undoStack = m_projectUndoController->undoStack();
    m_overlayModeController = new OverlayModeController(this, this);
    m_moduleWorkspaceController = new ModuleWorkspaceController(this, this);
    m_dockLayoutManager = new DockLayoutManager(this, this);
    m_menuActionManager = new MenuActionManager(this, this);
    m_toolBarManager = new ToolBarManager(this, this);
    AppSettings::ensureDirectoriesAndMigrate();
    ModuleManager::instance()->ensureModulesDirectory();
    ModuleManager::instance()->loadAllModules();
    VariableManager::instance()->loadVariables();

    createActions();
    setupToolBar();
    setupHardwareToolBar();
    setupDockWidgets();
    setupPanelsMenu();
    setupStatusBar();
    setupConnections();

    m_compilationController->setContext(
        m_tabWidget,
        m_projectModel,
        m_boardPanel,
        m_consolePanel,
        m_disasmText,
        m_disasmDock,
        m_consoleDock,
        m_statusLabel,
        m_compiler);

    m_hardwareController->setContext(
        m_comms,
        m_boardPanel,
        m_consolePanel,
        m_compilationController,
        m_portCombo,
        m_slotCombo,
        m_connectBtn,
        m_queryBoardBtn,
        m_uploadBtn,
        m_runBtn,
        m_stopBtn,
        m_resetBtn,
        m_monitorAction,
        m_uploadProgressBar,
        m_boardStatusLabel,
        m_statusLabel,
        m_terminalOutput,
        m_terminalInput);

    connect(m_hardwareController, &HardwareController::customNodesSyncRequested, this, &LogicElementsUI::syncCustomNodesFromProfile);
    
    m_projectManager->setContext(m_projectModel, m_serializer, m_consolePanel, m_recentProjectsMenu);

    m_exportController->setContext(
        m_projectModel,
        m_boardPanel,
        m_consolePanel,
        m_serializer,
        m_disasmText,
        m_disasmDock,
        m_statusLabel);
    connect(m_exportController, &ExportController::binaryImported, this, [this](const QByteArray& data) {
        m_latestBinary = data;
    });

    m_sheetController->setContext(m_tabWidget, m_projectModel, m_consolePanel, m_variablePanel, [this]() {
        updateAddTabButtonPosition();
    });

    restoreWindowStateAndGeometry();
    updateRecentProjectsMenu();

    bool projectLoaded = false;
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (s_autoLoadLastProject && !isTestRun) {
        QSettings settings("LogicElements", "LogicElementsUI");
        QString lastProject = settings.value("lastProject").toString();
        if (!lastProject.isEmpty() && QFile::exists(lastProject)) {
            projectLoaded = openProjectFile(lastProject);
        }
    }

    if (!projectLoaded) {
        createNewGraph();
        m_projectModel->setModified(false);
    }

    if (m_projectUndoController) {
        m_projectUndoController->reset();
    }

    applyDarkTheme();
    syncCustomNodesFromProfile(m_boardPanel->currentProfile());
    onRefreshPortsClicked();
    updateAddTabButtonPosition();
}

LogicElementsUI::~LogicElementsUI()
{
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
    m_undoAction = nullptr;
    m_redoAction = nullptr;
    delete m_compiler;
    m_compiler = nullptr;
}

bool LogicElementsUI::maybeSave()
{
    return m_projectManager ? m_projectManager->maybeSave() : true;
}

void LogicElementsUI::closeEvent(QCloseEvent* event)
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
    QMainWindow::closeEvent(event);
}

void LogicElementsUI::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    static bool inResize = false;
    if (inResize) return;
    inResize = true;
    if (m_propertiesDock && !m_propertiesDock->isFloating() && m_propertiesDock->isVisible()) {
        auto* inspDock = dynamic_cast<InspectorDockWidget*>(m_propertiesDock);
        if (inspDock && inspDock->userWidth() >= 180) {
            resizeDocks({m_propertiesDock}, {inspDock->userWidth()}, Qt::Horizontal);
        }
    }
    inResize = false;
}

void LogicElementsUI::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F1) {
        openDocumentation();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool LogicElementsUI::eventFilter(QObject* watched, QEvent* event)
{
    if (m_tabWidget && watched == m_tabWidget->tabBar()) {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest ||
            event->type() == QEvent::Show || event->type() == QEvent::Move ||
            event->type() == QEvent::ChildAdded || event->type() == QEvent::ChildRemoved) {
            updateAddTabButtonPosition();
            QTimer::singleShot(0, this, &LogicElementsUI::updateAddTabButtonPosition);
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
    return QMainWindow::eventFilter(watched, event);
}

void LogicElementsUI::updateAddTabButtonPosition()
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

void LogicElementsUI::openUserManual()
{
    if (m_helpController) {
        m_helpController->openGuide("USER_MANUAL.md");
    }
}

void LogicElementsUI::openDocumentation()
{
    if (m_helpController) {
        NodeBase* curr = m_propertiesPanel ? m_propertiesPanel->currentNode() : nullptr;
        QList<QGraphicsItem*> selected = m_currentScene ? m_currentScene->selectedItems() : QList<QGraphicsItem*>();
        m_helpController->openContextualDoc(curr, selected);
    }
}

void LogicElementsUI::openModulesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("MODULES_AND_VARIABLES_GUIDE.md");
    }
}

void LogicElementsUI::openDspProtectionGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("DSP_AND_PROTECTION_GUIDE.md");
    }
}

void LogicElementsUI::openCompilerGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMPILER_GUIDE.md");
    }
}

void LogicElementsUI::openPlatformGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("PLATFORM_GUIDE.md");
    }
}

void LogicElementsUI::openCustomNodesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("CUSTOM_NODES_GUIDE.md");
    }
}

void LogicElementsUI::openBoardProfilesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMMUNICATIONS_BOARD_PROFILES.md");
    }
}

void LogicElementsUI::openDocsFolder()
{
    if (m_helpController) {
        m_helpController->openDocsFolder();
    }
}

void LogicElementsUI::openAboutDialog()
{
    if (m_helpController) {
        m_helpController->showAboutDialog();
    }
}

void LogicElementsUI::createNewGraph()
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
    if (m_nodePalettePanel && m_currentScene) {
        m_nodePalettePanel->setScene(m_currentScene);
    }

    m_consolePanel->logInfo(QString("Created circuit tab: %1").arg(graphName));
}

void LogicElementsUI::openGraph(const QString& graphName)
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (m_tabWidget->tabText(i) == graphName) {
            m_tabWidget->setCurrentIndex(i);
            return;
        }
    }
}

// Note: syncCircuitUsage() is implemented in LogicElementsUI_Views.cpp.

void LogicElementsUI::syncProjectModelFromScenes()
{
    SceneGraphBinder::syncProjectModelFromScenes(m_tabWidget, m_projectModel);
}

void LogicElementsUI::saveWindowStateAndGeometry()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->saveWindowStateAndGeometry();
    }
}

void LogicElementsUI::restoreWindowStateAndGeometry()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->restoreWindowStateAndGeometry();
    }
}

QJsonObject LogicElementsUI::captureProjectSnapshot()
{
    return m_projectUndoController ? m_projectUndoController->captureProjectSnapshot() : QJsonObject();
}

void LogicElementsUI::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (m_projectUndoController) {
        m_projectUndoController->restoreProjectSnapshot(snapshot);
    }
}

void LogicElementsUI::recordUndoPreState()
{
    if (m_projectUndoController) {
        m_projectUndoController->recordUndoPreState();
    }
}

void LogicElementsUI::commitUndoPostState(const QString& actionName)
{
    if (m_projectUndoController) {
        m_projectUndoController->commitUndoPostState(actionName);
    }
}

void LogicElementsUI::undo()
{
    if (m_projectUndoController) {
        m_projectUndoController->undo();
    }
}

void LogicElementsUI::redo()
{
    if (m_projectUndoController) {
        m_projectUndoController->redo();
    }
}

void LogicElementsUI::updateWindowTitle()
{
    setWindowTitle(QString("LogicElements IDE - %1").arg(m_projectModel->projectName()));
}

void LogicElementsUI::applyDarkTheme()
{
    QString themeId = AppSettings::currentThemeId();
    ThemeManager::instance()->applyTheme(themeId, this);
}

// Note: Project options, settings dialog, board configuration loading, autosave timer,
// and export/import pipeline dispatch are implemented in LogicElementsUI_Config.cpp.

// Note: Canvas navigation, alignment, tag navigation, and overlay modes are implemented in LogicElementsUI_Views.cpp.

// Note: Circuit compilation, firmware flashing, telemetry, live monitoring, and SIL are implemented in LogicElementsUI_Hardware.cpp.

// Note: Subcircuit extraction, module instances, overlays, and module tabs are implemented in LogicElementsUI_Modules.cpp.

// Note: Node canvas placement, pin alias sync, and custom node registration are implemented in LogicElementsUI_Nodes.cpp.
