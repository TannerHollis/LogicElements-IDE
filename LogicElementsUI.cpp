#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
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

namespace {
class NewTabButton : public QToolButton
{
public:
    explicit NewTabButton(QWidget* parent = nullptr)
        : QToolButton(parent)
    {
        setObjectName("newTabButton");
        setToolTip("New tab (Ctrl+T)");
        setCursor(Qt::PointingHandCursor);
        setFixedSize(20, 20);
        setAttribute(Qt::WA_Hover, true);
    }

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent* event) override
    {
        QToolButton::enterEvent(event);
        update();
    }
#else
    void enterEvent(QEvent* event) override
    {
        QToolButton::enterEvent(event);
        update();
    }
#endif

    void leaveEvent(QEvent* event) override
    {
        QToolButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const auto& theme = ThemeManager::instance()->currentTheme();
        if (isDown()) {
            p.setBrush(theme.isDark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 30));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(rect(), 3, 3);
        } else if (underMouse()) {
            p.setBrush(theme.isDark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 18));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(rect(), 3, 3);
        }

        // Draw mathematically centered '+' vector glyph with theme accent on hover
        QColor plusColor = underMouse() ? theme.primaryAccent : (theme.isDark ? QColor(204, 204, 204) : QColor(80, 80, 80));
        QPen pen(plusColor, 1.5, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);

        const qreal cx = width() / 2.0;
        const qreal cy = height() / 2.0;
        const qreal arm = 4.0; // 8px line span + round caps = 9.5px total visual span

        p.drawLine(QPointF(cx - arm, cy), QPointF(cx + arm, cy));
        p.drawLine(QPointF(cx, cy - arm), QPointF(cx, cy + arm));
    }
};
} // anonymous namespace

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

    if (m_undoStack) {
        m_undoStack->clear();
    }
    m_pendingUndoPreState = QJsonObject();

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
    if (m_undoStack) {
        m_undoStack->disconnect();
        m_undoStack->clear();
    }
    m_undoAction = nullptr;
    m_redoAction = nullptr;
    delete m_compiler;
    m_compiler = nullptr;
}

bool LogicElementsUI::maybeSave()
{
    // Don't block on modal prompts during automated self-test runs
    if (qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"))) {
        return true;
    }

    if (!m_projectModel || !m_projectModel->isModified()) {
        return true;
    }

    QMessageBox::StandardButton ret = QMessageBox::warning(
        this,
        tr("Unsaved Changes"),
        tr("The project has unsaved changes.\nDo you want to save your changes?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save
    );

    if (ret == QMessageBox::Save) {
        return saveProject();
    } else if (ret == QMessageBox::Cancel) {
        return false;
    }
    // Discard
    return true;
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
    HelpManager::openGuide("USER_MANUAL.md", this);
}

void LogicElementsUI::openDocumentation()
{
    if (m_propertiesPanel && m_propertiesPanel->currentNode()) {
        HelpManager::openElementDoc(m_propertiesPanel->currentNode()->nodeType(), this);
        return;
    }
    if (m_currentScene) {
        QList<QGraphicsItem*> selected = m_currentScene->selectedItems();
        for (QGraphicsItem* item : selected) {
            if (NodeBase* node = dynamic_cast<NodeBase*>(item)) {
                HelpManager::openElementDoc(node->nodeType(), this);
                return;
            }
        }
    }
    HelpManager::openGuide("USER_MANUAL.md", this);
}

void LogicElementsUI::openModulesGuide()
{
    HelpManager::openGuide("MODULES_AND_VARIABLES_GUIDE.md", this);
}

void LogicElementsUI::openDspProtectionGuide()
{
    HelpManager::openGuide("DSP_AND_PROTECTION_GUIDE.md", this);
}

void LogicElementsUI::openCompilerGuide()
{
    HelpManager::openGuide("COMPILER_GUIDE.md", this);
}

void LogicElementsUI::openPlatformGuide()
{
    HelpManager::openGuide("PLATFORM_GUIDE.md", this);
}

void LogicElementsUI::openCustomNodesGuide()
{
    HelpManager::openGuide("CUSTOM_NODES_GUIDE.md", this);
}

void LogicElementsUI::openBoardProfilesGuide()
{
    HelpManager::openGuide("COMMUNICATIONS_BOARD_PROFILES.md", this);
}

void LogicElementsUI::openDocsFolder()
{
    HelpManager::openDocsFolder();
}

void LogicElementsUI::openAboutDialog()
{
    QMessageBox::about(this, "About LogicElements",
        "<h3>LogicElements PLC CAD & Runtime</h3>"
        "<p><b>Version 2.4.0</b></p>"
        "<p>A deterministic, real-time logic execution runtime and visual CAD environment "
        "designed for embedded microcontrollers (RP2040, RP2350, STM32, ESP32).</p>"
        "<p>Includes offline documentation, rich element tooltips, "
        "ANSI/IEEE power protection relays (ANSI 51, 87, 21), and DSP filters.</p>"
        "<p>Documentation is located in the <code>docs/</code> directory.</p>"
    );
}

void LogicElementsUI::createActions()
{
    m_newAction = new QAction("&New Project", this);
    m_newAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/new.svg"));
    m_newAction->setShortcut(QKeySequence::New);
    m_newAction->setToolTip("New Project (Ctrl+N)");
    connect(m_newAction, &QAction::triggered, this, &LogicElementsUI::newProject);
    
    m_openAction = new QAction("&Open Project...", this);
    m_openAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/open.svg"));
    m_openAction->setShortcut(QKeySequence::Open);
    m_openAction->setToolTip("Open Project (Ctrl+O)");
    connect(m_openAction, &QAction::triggered, this, &LogicElementsUI::openProject);
    
    m_saveAction = new QAction("&Save", this);
    m_saveAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/save.svg"));
    m_saveAction->setShortcut(QKeySequence::Save);
    m_saveAction->setToolTip("Save Project (Ctrl+S)");
    connect(m_saveAction, &QAction::triggered, this, &LogicElementsUI::saveProject);
    
    m_saveAsAction = new QAction("Save &As...", this);
    m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    m_saveAsAction->setToolTip("Save Project As (Ctrl+Shift+S)");
    connect(m_saveAsAction, &QAction::triggered, this, &LogicElementsUI::saveProjectAs);

    m_loadBoardConfigAction = new QAction("Load &Board Profile (.leconfig)...", this);
    m_loadBoardConfigAction->setToolTip("Load a board configuration file (.leconfig) to update pin maps, default aliases, limits, and custom nodes");
    connect(m_loadBoardConfigAction, &QAction::triggered, this, [this]() { loadBoardConfig(); });

    m_projectSettingsAction = new QAction("&Project Settings...", this);
    m_projectSettingsAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/project.svg"));
    m_projectSettingsAction->setShortcut(QKeySequence("Ctrl+Alt+S"));
    m_projectSettingsAction->setToolTip("Project Settings & Target Microcontroller (Ctrl+Alt+S)");
    connect(m_projectSettingsAction, &QAction::triggered, this, &LogicElementsUI::openProjectSettings);
    
    m_exportAction = new QAction("&Export Circuit JSON...", this);
    m_exportAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/export.svg"));
    connect(m_exportAction, &QAction::triggered, this, &LogicElementsUI::exportConfiguration);

    m_exportHeaderAction = new QAction("Export C Embedded &Header (.h)...", this);
    connect(m_exportHeaderAction, &QAction::triggered, this, &LogicElementsUI::exportCHeader);

    m_exportDisasmAction = new QAction("Export &Disassembly Listing...", this);
    connect(m_exportDisasmAction, &QAction::triggered, this, &LogicElementsUI::exportDisassembly);

    m_importBinaryAction = new QAction("&Import Binary Program (.lebin)...", this);
    m_importBinaryAction->setToolTip("Import a compiled .lebin binary file to inspect disassembly and flash usage");
    connect(m_importBinaryAction, &QAction::triggered, this, [this]() { importBinaryProgram(); });

    m_importCustomNodesAction = new QAction("Import Custom Nodes...", this);
    connect(m_importCustomNodesAction, &QAction::triggered, this, &LogicElementsUI::importCustomNodes);

    m_exportCustomNodesAction = new QAction("Export Board Custom Nodes...", this);
    connect(m_exportCustomNodesAction, &QAction::triggered, this, &LogicElementsUI::exportCustomNodes);
    
    m_undoAction = new QAction("&Undo", this);
    m_undoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/undo.svg"));
    m_undoAction->setShortcut(QKeySequence::Undo);
    m_undoAction->setToolTip("Undo (Ctrl+Z)");
    m_undoAction->setEnabled(false);
    connect(m_undoAction, &QAction::triggered, this, &LogicElementsUI::undo);
    
    m_redoAction = new QAction("&Redo", this);
    m_redoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/redo.svg"));
    m_redoAction->setShortcut(QKeySequence::Redo);
    m_redoAction->setToolTip("Redo (Ctrl+Y)");
    m_redoAction->setEnabled(false);
    connect(m_redoAction, &QAction::triggered, this, &LogicElementsUI::redo);

    m_undoStack = new QUndoStack(this);
    m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
    connect(m_undoStack, &QUndoStack::canUndoChanged, m_undoAction, &QAction::setEnabled);
    connect(m_undoStack, &QUndoStack::canRedoChanged, m_redoAction, &QAction::setEnabled);
    connect(m_undoStack, &QUndoStack::undoTextChanged, this, [this](const QString& text) {
        if (!m_undoAction) return;
        if (text.isEmpty()) {
            m_undoAction->setText("&Undo");
            m_undoAction->setToolTip("Undo (Ctrl+Z)");
        } else {
            m_undoAction->setText(QString("&Undo %1").arg(text));
            m_undoAction->setToolTip(QString("Undo %1 (Ctrl+Z)").arg(text));
        }
    });
    connect(m_undoStack, &QUndoStack::redoTextChanged, this, [this](const QString& text) {
        if (!m_redoAction) return;
        if (text.isEmpty()) {
            m_redoAction->setText("&Redo");
            m_redoAction->setToolTip("Redo (Ctrl+Y)");
        } else {
            m_redoAction->setText(QString("&Redo %1").arg(text));
            m_redoAction->setToolTip(QString("Redo %1 (Ctrl+Y)").arg(text));
        }
    });
    
    m_zoomInAction = new QAction("Zoom &In", this);
    m_zoomInAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_in.svg"));
    m_zoomInAction->setShortcut(QKeySequence::ZoomIn);
    m_zoomInAction->setToolTip("Zoom In (Ctrl++)");
    connect(m_zoomInAction, &QAction::triggered, this, &LogicElementsUI::zoomIn);
    
    m_zoomOutAction = new QAction("Zoom &Out", this);
    m_zoomOutAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_out.svg"));
    m_zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    m_zoomOutAction->setToolTip("Zoom Out (Ctrl+-)");
    connect(m_zoomOutAction, &QAction::triggered, this, &LogicElementsUI::zoomOut);
    
    m_zoomFitAction = new QAction("Zoom to &Fit", this);
    m_zoomFitAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_fit.svg"));
    m_zoomFitAction->setToolTip("Fit Circuit in View");
    connect(m_zoomFitAction, &QAction::triggered, this, &LogicElementsUI::zoomFit);
    
    m_toggleGridAction = new QAction("Show &Grid", this);
    m_toggleGridAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/grid.svg"));
    m_toggleGridAction->setCheckable(true);
    m_toggleGridAction->setChecked(true);
    m_toggleGridAction->setToolTip("Toggle Grid Visibility");
    connect(m_toggleGridAction, &QAction::triggered, this, &LogicElementsUI::toggleGrid);
    
    m_toggleSnapAction = new QAction("&Snap to Grid", this);
    m_toggleSnapAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/snap.svg"));
    m_toggleSnapAction->setCheckable(true);
    m_toggleSnapAction->setChecked(true);
    m_toggleSnapAction->setToolTip("Toggle Grid Snapping");
    connect(m_toggleSnapAction, &QAction::triggered, this, &LogicElementsUI::toggleSnapToGrid);
    
    m_exitModuleEditAction = new QAction("Exit Module Edit", this);
    m_exitModuleEditAction->setVisible(false);
    connect(m_exitModuleEditAction, &QAction::triggered, this, &LogicElementsUI::exitModuleEditMode);

    // Alignment and Organization Actions
    m_alignLeftAction = new QAction("Align Left", this);
    m_alignLeftAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_left.svg"));
    m_alignLeftAction->setShortcut(QKeySequence("Ctrl+Alt+Left"));
    m_alignLeftAction->setToolTip("Align selected nodes to the leftmost edge (Ctrl+Alt+Left)");
    connect(m_alignLeftAction, &QAction::triggered, this, &LogicElementsUI::alignLeft);

    m_alignRightAction = new QAction("Align Right", this);
    m_alignRightAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_right.svg"));
    m_alignRightAction->setShortcut(QKeySequence("Ctrl+Alt+Right"));
    m_alignRightAction->setToolTip("Align selected nodes to the rightmost edge (Ctrl+Alt+Right)");
    connect(m_alignRightAction, &QAction::triggered, this, &LogicElementsUI::alignRight);

    m_alignTopAction = new QAction("Align Top", this);
    m_alignTopAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_top.svg"));
    m_alignTopAction->setShortcut(QKeySequence("Ctrl+Alt+Up"));
    m_alignTopAction->setToolTip("Align selected nodes to the topmost edge (Ctrl+Alt+Up)");
    connect(m_alignTopAction, &QAction::triggered, this, &LogicElementsUI::alignTop);

    m_alignBottomAction = new QAction("Align Bottom", this);
    m_alignBottomAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_bottom.svg"));
    m_alignBottomAction->setShortcut(QKeySequence("Ctrl+Alt+Down"));
    m_alignBottomAction->setToolTip("Align selected nodes to the bottommost edge (Ctrl+Alt+Down)");
    connect(m_alignBottomAction, &QAction::triggered, this, &LogicElementsUI::alignBottom);

    m_alignCenterHAction = new QAction("Align Centers Horizontally", this);
    m_alignCenterHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_h.svg"));
    m_alignCenterHAction->setShortcut(QKeySequence("Ctrl+Alt+H"));
    m_alignCenterHAction->setToolTip("Align centers of selected nodes horizontally (Ctrl+Alt+H)");
    connect(m_alignCenterHAction, &QAction::triggered, this, &LogicElementsUI::alignCenterH);

    m_alignCenterVAction = new QAction("Align Centers Vertically", this);
    m_alignCenterVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_v.svg"));
    m_alignCenterVAction->setShortcut(QKeySequence("Ctrl+Alt+V"));
    m_alignCenterVAction->setToolTip("Align centers of selected nodes vertically (Ctrl+Alt+V)");
    connect(m_alignCenterVAction, &QAction::triggered, this, &LogicElementsUI::alignCenterV);

    m_distributeHAction = new QAction("Distribute Horizontally", this);
    m_distributeHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_h.svg"));
    m_distributeHAction->setToolTip("Equally space selected nodes horizontally");
    connect(m_distributeHAction, &QAction::triggered, this, &LogicElementsUI::distributeH);

    m_distributeVAction = new QAction("Distribute Vertically", this);
    m_distributeVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_v.svg"));
    m_distributeVAction->setToolTip("Equally space selected nodes vertically");
    connect(m_distributeVAction, &QAction::triggered, this, &LogicElementsUI::distributeV);

    m_snapSelectedAction = new QAction("Snap Selection to Grid", this);
    m_snapSelectedAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/snap_selection.svg"));
    m_snapSelectedAction->setShortcut(QKeySequence("Ctrl+Shift+G"));
    m_snapSelectedAction->setToolTip("Snap all selected nodes to nearest grid lines (Ctrl+Shift+G)");
    connect(m_snapSelectedAction, &QAction::triggered, this, &LogicElementsUI::snapSelectedToGrid);

    // Layer Overlay Actions
    m_layerActionGroup = new QActionGroup(this);
    m_layerActionGroup->setExclusive(true);

    m_layerNormalAction = new QAction("&Normal View", this);
    m_layerNormalAction->setCheckable(true);
    m_layerNormalAction->setChecked(true);
    m_layerNormalAction->setActionGroup(m_layerActionGroup);
    m_layerNormalAction->setToolTip("Standard schematic view with all elements rendered normally");
    connect(m_layerNormalAction, &QAction::triggered, this, [this]() { setOverlayMode(OverlayMode::Normal); });

    m_layerSerAction = new QAction("&SER Overlay (Sequence of Events)", this);
    m_layerSerAction->setCheckable(true);
    m_layerSerAction->setActionGroup(m_layerActionGroup);
    m_layerSerAction->setToolTip("Highlight all registers and I/O channels monitored by the Sequence of Events Recorder (SER)");
    connect(m_layerSerAction, &QAction::triggered, this, [this]() { setOverlayMode(OverlayMode::SER); });

    m_layerEventRec1Action = new QAction("Event Recorder Level &1 (Fast)", this);
    m_layerEventRec1Action->setCheckable(true);
    m_layerEventRec1Action->setActionGroup(m_layerActionGroup);
    m_layerEventRec1Action->setToolTip("Highlight Event Recorder Level 1 channels");
    connect(m_layerEventRec1Action, &QAction::triggered, this, [this]() { setOverlayMode(OverlayMode::EventRecorderLevel1); });

    m_layerEventRec2Action = new QAction("Event Recorder Level &2 (Medium)", this);
    m_layerEventRec2Action->setCheckable(true);
    m_layerEventRec2Action->setActionGroup(m_layerActionGroup);
    m_layerEventRec2Action->setToolTip("Highlight Event Recorder Level 2 channels");
    connect(m_layerEventRec2Action, &QAction::triggered, this, [this]() { setOverlayMode(OverlayMode::EventRecorderLevel2); });

    m_layerEventRec3Action = new QAction("Event Recorder Level &3 (Slow)", this);
    m_layerEventRec3Action->setCheckable(true);
    m_layerEventRec3Action->setActionGroup(m_layerActionGroup);
    m_layerEventRec3Action->setToolTip("Highlight Event Recorder Level 3 channels");
    connect(m_layerEventRec3Action, &QAction::triggered, this, [this]() { setOverlayMode(OverlayMode::EventRecorderLevel3); });

    m_openSerAction = new QAction("Sequence of Events (&SER) Viewer...", this);
    m_openSerAction->setShortcut(QKeySequence("Ctrl+Shift+S"));
    m_openSerAction->setToolTip("Open the Sequence of Events Recorder (SER) real-time grid viewer and session manager");
    connect(m_openSerAction, &QAction::triggered, this, &LogicElementsUI::openSerViewer);

    m_openEventViewerAction = new QAction("&Event Recorder (Oscillography) Viewer...", this);
    m_openEventViewerAction->setShortcut(QKeySequence("Ctrl+Shift+E"));
    m_openEventViewerAction->setToolTip("Open the Event Recorder multi-level waveform viewer and session manager");
    connect(m_openEventViewerAction, &QAction::triggered, this, &LogicElementsUI::openEventViewer);

    m_optionsAction = new QAction("&Options...", this);
    m_optionsAction->setShortcut(QKeySequence("Ctrl+,"));
    m_optionsAction->setToolTip("Configure application preferences, autosave, and storage options (Ctrl+,)");
    m_optionsAction->setStatusTip("Configure application preferences, autosave, and storage options");
    connect(m_optionsAction, &QAction::triggered, this, &LogicElementsUI::openApplicationOptions);

    // Populate File menu
    QMenu* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction(m_newAction);
    fileMenu->addAction(m_openAction);
    m_recentProjectsMenu = fileMenu->addMenu("Open &Recent");
    fileMenu->addAction(m_saveAction);
    fileMenu->addAction(m_saveAsAction);
    fileMenu->addAction(m_loadBoardConfigAction);
    fileMenu->addAction(m_projectSettingsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_importCustomNodesAction);
    fileMenu->addAction(m_exportCustomNodesAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exportAction);
    fileMenu->addAction(m_exportHeaderAction);
    fileMenu->addAction(m_exportDisasmAction);
    fileMenu->addAction(m_importBinaryAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_optionsAction);

    // Edit menu
    QMenu* editMenu = menuBar()->addMenu("&Edit");
    editMenu->addAction(m_undoAction);
    editMenu->addAction(m_redoAction);
    editMenu->addAction("Create Module from Selection...", QKeySequence("Ctrl+M"), this, &LogicElementsUI::createModuleFromSelection);
    editMenu->addSeparator();

    QMenu* alignMenu = editMenu->addMenu("&Align");
    alignMenu->addAction(m_alignLeftAction);
    alignMenu->addAction(m_alignRightAction);
    alignMenu->addAction(m_alignTopAction);
    alignMenu->addAction(m_alignBottomAction);
    alignMenu->addSeparator();
    alignMenu->addAction(m_alignCenterHAction);
    alignMenu->addAction(m_alignCenterVAction);

    QMenu* distMenu = editMenu->addMenu("&Distribute");
    distMenu->addAction(m_distributeHAction);
    distMenu->addAction(m_distributeVAction);

    editMenu->addSeparator();
    editMenu->addAction(m_snapSelectedAction);

    // View menu
    QMenu* viewMenu = menuBar()->addMenu("&View");
    m_viewMenu = viewMenu;
    viewMenu->addAction(m_zoomInAction);
    viewMenu->addAction(m_zoomOutAction);
    viewMenu->addAction(m_zoomFitAction);
    viewMenu->addSeparator();
    viewMenu->addAction(m_toggleGridAction);

    QMenu* gridStyleMenu = viewMenu->addMenu("&Grid Style");
    m_gridStyleActionGroup = new QActionGroup(this);
    m_gridStyleActionGroup->setExclusive(true);

    m_gridLinesAction = gridStyleMenu->addAction("Grid &Lines", this, [this]() {
        setGridStyle(AppSettings::GridStyle::Lines);
    });
    m_gridLinesAction->setCheckable(true);
    m_gridStyleActionGroup->addAction(m_gridLinesAction);

    m_gridPointsAction = gridStyleMenu->addAction("Grid &Points", this, [this]() {
        setGridStyle(AppSettings::GridStyle::Points);
    });
    m_gridPointsAction->setCheckable(true);
    m_gridStyleActionGroup->addAction(m_gridPointsAction);

    m_gridBothAction = gridStyleMenu->addAction("&Lines && Points", this, [this]() {
        setGridStyle(AppSettings::GridStyle::LinesAndPoints);
    });
    m_gridBothAction->setCheckable(true);
    m_gridStyleActionGroup->addAction(m_gridBothAction);

    AppSettings::GridStyle curGridStyle = AppSettings::gridStyle();
    if (curGridStyle == AppSettings::GridStyle::Points) {
        m_gridPointsAction->setChecked(true);
    } else if (curGridStyle == AppSettings::GridStyle::LinesAndPoints) {
        m_gridBothAction->setChecked(true);
    } else {
        m_gridLinesAction->setChecked(true);
    }

    viewMenu->addAction(m_toggleSnapAction);
    viewMenu->addSeparator();

    // Panels Submenu & Tool Windows
    m_panelsMenu = viewMenu->addMenu("&Panels");

    m_propertiesDockAction = new QAction("&Properties Panel", this);
    m_propertiesDockAction->setCheckable(true);
    m_propertiesDockAction->setShortcut(QKeySequence(Qt::Key_F4));
    m_propertiesDockAction->setStatusTip("Toggle or display the Properties Inspector panel (F4)");
    connect(m_propertiesDockAction, &QAction::triggered, this, [this]() {
        if (m_propertiesDock && m_propertiesDock->isVisible() && m_rightTabWidget && m_rightTabWidget->currentWidget() == m_propertiesPanel) {
            m_propertiesDock->hide();
        } else {
            showPropertiesPanel();
        }
    });
    m_panelsMenu->addAction(m_propertiesDockAction);

    m_nodePaletteDockAction = new QAction("Logic &Elements Catalog", this);
    m_nodePaletteDockAction->setCheckable(true);
    m_nodePaletteDockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    m_nodePaletteDockAction->setStatusTip("Toggle the Logic Elements Catalog palette (Ctrl+Alt+C)");
    connect(m_nodePaletteDockAction, &QAction::triggered, this, [this]() {
        if (m_nodePaletteDock) {
            m_nodePaletteDock->setVisible(!m_nodePaletteDock->isVisible());
            if (m_nodePaletteDock->isVisible()) m_nodePaletteDock->raise();
        }
    });
    m_panelsMenu->addAction(m_nodePaletteDockAction);

    m_boardPanelAction = new QAction("&Target Hardware && Pins", this);
    m_boardPanelAction->setCheckable(true);
    m_boardPanelAction->setStatusTip("Display the Target Board and Hardware Configuration panel");
    connect(m_boardPanelAction, &QAction::triggered, this, [this]() {
        if (m_propertiesDock && m_propertiesDock->isVisible() && m_rightTabWidget && m_rightTabWidget->currentWidget() == m_boardPanel) {
            m_propertiesDock->hide();
        } else {
            showBoardPanel();
        }
    });
    m_panelsMenu->addAction(m_boardPanelAction);

    m_variablePanelAction = new QAction("Project &Variables", this);
    m_variablePanelAction->setCheckable(true);
    m_variablePanelAction->setStatusTip("Display the Project Variables and Binding panel");
    connect(m_variablePanelAction, &QAction::triggered, this, [this]() {
        if (m_propertiesDock && m_propertiesDock->isVisible() && m_rightTabWidget && m_rightTabWidget->currentWidget() == m_variablePanel) {
            m_propertiesDock->hide();
        } else {
            showVariablePanel();
        }
    });
    m_panelsMenu->addAction(m_variablePanelAction);

    m_panelsMenu->addSeparator();

    m_consoleDockAction = new QAction("&System Log", this);
    m_consoleDockAction->setCheckable(true);
    m_consoleDockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_L));
    m_consoleDockAction->setStatusTip("Toggle the System Log and Compilation Console (Ctrl+Alt+L)");
    connect(m_consoleDockAction, &QAction::triggered, this, [this]() {
        if (m_consoleDock) {
            m_consoleDock->setVisible(!m_consoleDock->isVisible());
            if (m_consoleDock->isVisible()) m_consoleDock->raise();
        }
    });
    m_panelsMenu->addAction(m_consoleDockAction);

    m_disasmDockAction = new QAction("&Disassembly (.lebin)", this);
    m_disasmDockAction->setCheckable(true);
    m_disasmDockAction->setStatusTip("Toggle the Bytecode Disassembly panel");
    connect(m_disasmDockAction, &QAction::triggered, this, [this]() {
        if (m_disasmDock) {
            m_disasmDock->setVisible(!m_disasmDock->isVisible());
            if (m_disasmDock->isVisible()) m_disasmDock->raise();
        }
    });
    m_panelsMenu->addAction(m_disasmDockAction);

    m_terminalDockAction = new QAction("Interactive Microcontroller &CLI", this);
    m_terminalDockAction->setCheckable(true);
    m_terminalDockAction->setStatusTip("Toggle the Interactive Microcontroller CLI serial terminal");
    connect(m_terminalDockAction, &QAction::triggered, this, [this]() {
        if (m_terminalDock) {
            m_terminalDock->setVisible(!m_terminalDock->isVisible());
            if (m_terminalDock->isVisible()) m_terminalDock->raise();
        }
    });
    m_panelsMenu->addAction(m_terminalDockAction);

    m_panelsMenu->addSeparator();

    m_resetLayoutAction = new QAction("&Reset Dock Layout to Default", this);
    m_resetLayoutAction->setStatusTip("Restore all dock panels and tool windows to their default arrangement");
    connect(m_resetLayoutAction, &QAction::triggered, this, [this]() { resetDockLayout(); });
    m_panelsMenu->addAction(m_resetLayoutAction);

    // Direct items on View menu for top-level access
    viewMenu->addAction(m_propertiesDockAction);
    viewMenu->addAction(m_nodePaletteDockAction);
    viewMenu->addAction(m_consoleDockAction);
    viewMenu->addSeparator();

    QMenu* layerMenu = viewMenu->addMenu("&Layer Overlay");
    layerMenu->addAction(m_layerNormalAction);
    layerMenu->addAction(m_layerSerAction);
    layerMenu->addSeparator();
    layerMenu->addAction(m_layerEventRec1Action);
    layerMenu->addAction(m_layerEventRec2Action);
    layerMenu->addAction(m_layerEventRec3Action);

    viewMenu->addSeparator();
    viewMenu->addAction(m_openSerAction);
    viewMenu->addAction(m_openEventViewerAction);

    // Hardware menu
    QMenu* hwMenu = menuBar()->addMenu("&Microcontroller");
    hwMenu->addAction("Compile Circuit", QKeySequence(Qt::Key_F7), this, &LogicElementsUI::compileCircuit);
    hwMenu->addAction("Upload to Flash", QKeySequence(Qt::Key_F5), this, &LogicElementsUI::uploadCircuit);
    hwMenu->addAction("Run SIL Simulation (Desktop)", QKeySequence(Qt::Key_F6), this, &LogicElementsUI::runSilSimulation);
    hwMenu->addAction(m_loadBoardConfigAction);
    hwMenu->addAction(m_importBinaryAction);
    hwMenu->addSeparator();
    hwMenu->addAction("Start PLC", this, &LogicElementsUI::onRunClicked);
    hwMenu->addAction("Stop PLC", this, &LogicElementsUI::onStopClicked);
    hwMenu->addAction("Reset PLC", this, &LogicElementsUI::onResetClicked);
    hwMenu->addSeparator();
    hwMenu->addAction(m_openSerAction);
    hwMenu->addAction(m_openEventViewerAction);

    // Help menu
    QMenu* helpMenu = menuBar()->addMenu("&Help");
    helpMenu->addAction("User Manual and Getting Started Guide", QKeySequence(Qt::Key_F1), this, &LogicElementsUI::openUserManual);
    helpMenu->addAction("Element Reference Guide", this, &LogicElementsUI::openDocumentation);
    helpMenu->addSeparator();
    helpMenu->addAction("DSP & Electrical Protection Guide", this, &LogicElementsUI::openDspProtectionGuide);
    helpMenu->addAction("Hierarchical Modules & Variables Guide", this, &LogicElementsUI::openModulesGuide);
    helpMenu->addAction("Compiler & VM Architecture Guide", this, &LogicElementsUI::openCompilerGuide);
    helpMenu->addAction("Target Microcontroller Platforms & Hardware", this, &LogicElementsUI::openPlatformGuide);
    helpMenu->addAction("Custom Peripheral Nodes Guide", this, &LogicElementsUI::openCustomNodesGuide);
    helpMenu->addAction("Board Profiles & Communications Guide", this, &LogicElementsUI::openBoardProfilesGuide);
    helpMenu->addSeparator();
    helpMenu->addAction("Open Documentation Folder...", this, &LogicElementsUI::openDocsFolder);
    helpMenu->addAction("About LogicElements...", this, &LogicElementsUI::openAboutDialog);
}

void LogicElementsUI::setupToolBar()
{
    QToolBar* mainToolBar = addToolBar("Main");
    mainToolBar->setObjectName("MainToolBar");
    mainToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    mainToolBar->setIconSize(QSize(18, 18));
    mainToolBar->addAction(m_newAction);
    mainToolBar->addAction(m_openAction);
    mainToolBar->addAction(m_saveAction);
    mainToolBar->addAction(m_projectSettingsAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_undoAction);
    mainToolBar->addAction(m_redoAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_zoomInAction);
    mainToolBar->addAction(m_zoomOutAction);
    mainToolBar->addAction(m_zoomFitAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_toggleGridAction);
    mainToolBar->addAction(m_toggleSnapAction);
    mainToolBar->addAction(m_exitModuleEditAction);
    mainToolBar->addSeparator();

    QLabel* layerLbl = new QLabel(" Layer: ", this);
    layerLbl->setStyleSheet("font-weight: bold; color: #888888; font-size: 11px;");
    mainToolBar->addWidget(layerLbl);

    m_layerModeCombo = new QComboBox(this);
    m_layerModeCombo->addItem("Normal View", static_cast<int>(OverlayMode::Normal));
    m_layerModeCombo->addItem("SER Overlay", static_cast<int>(OverlayMode::SER));
    m_layerModeCombo->addItem("Event Recorder Level 1", static_cast<int>(OverlayMode::EventRecorderLevel1));
    m_layerModeCombo->addItem("Event Recorder Level 2", static_cast<int>(OverlayMode::EventRecorderLevel2));
    m_layerModeCombo->addItem("Event Recorder Level 3", static_cast<int>(OverlayMode::EventRecorderLevel3));
    m_layerModeCombo->setToolTip("Switch active layer overlay mode (Normal, SER, or Event Recorder Levels 1-3)");
    connect(m_layerModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &LogicElementsUI::onOverlayModeComboChanged);
    mainToolBar->addWidget(m_layerModeCombo);

    mainToolBar->addSeparator();
    QAction* helpAction = mainToolBar->addAction(QIcon(":/LogicElementsUI/resources/icons/docs.svg"), "Docs (F1)");
    helpAction->setToolTip("Open Documentation and Element Reference Guide (F1)");
    connect(helpAction, &QAction::triggered, this, &LogicElementsUI::openDocumentation);

    // Alignment and Organization Toolbar
    QToolBar* alignToolBar = addToolBar("Align & Organize");
    alignToolBar->setObjectName("AlignToolBar");
    alignToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    alignToolBar->setIconSize(QSize(18, 18));
    alignToolBar->addAction(m_alignLeftAction);
    alignToolBar->addAction(m_alignCenterHAction);
    alignToolBar->addAction(m_alignRightAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_alignTopAction);
    alignToolBar->addAction(m_alignCenterVAction);
    alignToolBar->addAction(m_alignBottomAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_distributeHAction);
    alignToolBar->addAction(m_distributeVAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_snapSelectedAction);
}

void LogicElementsUI::setupHardwareToolBar()
{
    m_hardwareToolBar = addToolBar("Hardware Control");
    m_hardwareToolBar->setObjectName("HardwareToolBar");
    m_hardwareToolBar->setIconSize(QSize(18, 18));

    QLabel* portLbl = new QLabel(" Target: ", this);
    portLbl->setStyleSheet("color: #888888; font-weight: bold; font-size: 11px;");
    m_hardwareToolBar->addWidget(portLbl);

    m_portCombo = new QComboBox(this);
    m_portCombo->setMinimumWidth(110);
    m_portCombo->setToolTip("Active target microcontroller serial port");
    m_hardwareToolBar->addWidget(m_portCombo);

    m_refreshPortsBtn = new QPushButton(this);
    m_refreshPortsBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/refresh.svg"));
    m_refreshPortsBtn->setToolTip("Refresh available serial ports");
    m_refreshPortsBtn->setFixedSize(28, 26);
    connect(m_refreshPortsBtn, &QPushButton::clicked, this, &LogicElementsUI::onRefreshPortsClicked);
    m_hardwareToolBar->addWidget(m_refreshPortsBtn);

    m_connectBtn = new QPushButton("Connect", this);
    m_connectBtn->setToolTip("Connect to target microcontroller");
    connect(m_connectBtn, &QPushButton::clicked, this, &LogicElementsUI::onConnectClicked);
    m_hardwareToolBar->addWidget(m_connectBtn);

    m_queryBoardBtn = new QPushButton("Query Board", this);
    m_queryBoardBtn->setToolTip("Query board capabilities and peripheral configuration");
    connect(m_queryBoardBtn, &QPushButton::clicked, this, &LogicElementsUI::onQueryBoardClicked);
    m_hardwareToolBar->addWidget(m_queryBoardBtn);

    m_hardwareToolBar->addSeparator();

    m_compileBtn = new QPushButton("Compile", this);
    m_compileBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/compile.svg"));
    m_compileBtn->setToolTip("Compile Circuit to VM Bytecode (F7)");
    connect(m_compileBtn, &QPushButton::clicked, this, &LogicElementsUI::compileCircuit);
    m_hardwareToolBar->addWidget(m_compileBtn);

    QLabel* slotLbl = new QLabel(" Slot: ", this);
    slotLbl->setStyleSheet("color: #888888; font-weight: bold; font-size: 11px;");
    slotLbl->setToolTip("Target flash configuration slot for upload");
    m_hardwareToolBar->addWidget(slotLbl);

    m_slotCombo = new QComboBox(this);
    m_slotCombo->setToolTip("Select target config slot on the microcontroller.\nAuto (Safe Slot) chooses a non-active slot so the running program is not interrupted.");
    m_slotCombo->addItem("Auto (Safe Slot)", -1);
    m_slotCombo->setMinimumWidth(125);
    m_hardwareToolBar->addWidget(m_slotCombo);

    m_uploadBtn = new QPushButton("Upload", this);
    m_uploadBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/upload.svg"));
    m_uploadBtn->setToolTip("Upload compiled bytecode to target flash slot (F5)");
    connect(m_uploadBtn, &QPushButton::clicked, this, &LogicElementsUI::uploadCircuit);
    m_hardwareToolBar->addWidget(m_uploadBtn);

    m_uploadProgressBar = new QProgressBar(this);
    m_uploadProgressBar->setRange(0, 100);
    m_uploadProgressBar->setValue(0);
    m_uploadProgressBar->setFixedWidth(100);
    m_uploadProgressBar->setVisible(false);
    m_hardwareToolBar->addWidget(m_uploadProgressBar);

    m_hardwareToolBar->addSeparator();

    // Visual Studio 2026-style sleek execution controls
    m_runBtn = new QPushButton("Run", this);
    m_runBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/run.svg"));
    m_runBtn->setToolTip("Start program execution on target");
    connect(m_runBtn, &QPushButton::clicked, this, &LogicElementsUI::onRunClicked);
    m_hardwareToolBar->addWidget(m_runBtn);

    m_stopBtn = new QPushButton(this);
    m_stopBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/stop.svg"));
    m_stopBtn->setFixedSize(28, 26);
    m_stopBtn->setToolTip("Stop program execution on target");
    connect(m_stopBtn, &QPushButton::clicked, this, &LogicElementsUI::onStopClicked);
    m_hardwareToolBar->addWidget(m_stopBtn);

    m_resetBtn = new QPushButton(this);
    m_resetBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/reset.svg"));
    m_resetBtn->setFixedSize(28, 26);
    m_resetBtn->setToolTip("Reset target microcontroller");
    connect(m_resetBtn, &QPushButton::clicked, this, &LogicElementsUI::onResetClicked);
    m_hardwareToolBar->addWidget(m_resetBtn);

    m_hardwareToolBar->addSeparator();

    m_monitorAction = new QAction("Live Telemetry", this);
    m_monitorAction->setCheckable(true);
    m_monitorAction->setToolTip("Toggle real-time live telemetry stream");
    connect(m_monitorAction, &QAction::toggled, this, &LogicElementsUI::onToggleLiveMonitoring);
    m_hardwareToolBar->addAction(m_monitorAction);

    m_hardwareToolBar->addSeparator();

    m_serToolBtn = new QPushButton("SER", this);
    m_serToolBtn->setToolTip("Open Sequence of Events Recorder (Ctrl+Shift+S)");
    connect(m_serToolBtn, &QPushButton::clicked, this, &LogicElementsUI::openSerViewer);
    m_hardwareToolBar->addWidget(m_serToolBtn);

    m_eventsToolBtn = new QPushButton("Events", this);
    m_eventsToolBtn->setToolTip("Open Event Recorder Oscillography (Ctrl+Shift+E)");
    connect(m_eventsToolBtn, &QPushButton::clicked, this, &LogicElementsUI::openEventViewer);
    m_hardwareToolBar->addWidget(m_eventsToolBtn);

    updateHardwareToolbarState(m_comms && m_comms->isConnected());
}

void LogicElementsUI::updateHardwareToolbarState(bool connected)
{
    if (m_queryBoardBtn) m_queryBoardBtn->setEnabled(connected);
    if (m_slotCombo) m_slotCombo->setEnabled(connected);
    if (m_uploadBtn) m_uploadBtn->setEnabled(connected);
    if (m_runBtn) m_runBtn->setEnabled(connected);
    if (m_stopBtn) m_stopBtn->setEnabled(connected);
    if (m_resetBtn) m_resetBtn->setEnabled(connected);
    if (m_monitorAction) {
        if (!connected && m_monitorAction->isChecked()) {
            m_monitorAction->setChecked(false);
        }
        m_monitorAction->setEnabled(connected);
    }
    // Keep port selector, refresh, connect, offline compile, SER viewer, and Event Recorder viewer enabled
    if (m_portCombo) m_portCombo->setEnabled(true);
    if (m_refreshPortsBtn) m_refreshPortsBtn->setEnabled(true);
    if (m_connectBtn) m_connectBtn->setEnabled(true);
    if (m_compileBtn) m_compileBtn->setEnabled(true);
    if (m_serToolBtn) m_serToolBtn->setEnabled(true);
    if (m_eventsToolBtn) m_eventsToolBtn->setEnabled(true);
}

void LogicElementsUI::setupDockWidgets()
{
    // 1. Left Docks: Logic Elements Catalog
    // (Circuits are now represented as browser-style tabs across the top, replacing the left project tree)
    m_projectTreeDock = nullptr;
    m_projectTreePanel = nullptr;

    m_nodePaletteDock = new QDockWidget("Logic Elements Catalog", this);
    m_nodePaletteDock->setObjectName("NodePaletteDock");
    m_nodePalettePanel = new NodePalettePanel(this);
    m_nodePalettePanel->setProjectModel(m_projectModel);
    m_nodePaletteDock->setWidget(m_nodePalettePanel);
    addDockWidget(Qt::LeftDockWidgetArea, m_nodePaletteDock);

    // 2. Right Dock: Tabbed Panel combining Element Properties & Target Board
    m_propertiesDock = new InspectorDockWidget("Inspector & Target Hardware", this);
    m_propertiesDock->setObjectName("PropertiesDock");
    m_boardDock = nullptr;

    m_rightTabWidget = new InspectorTabWidget(m_propertiesDock);
    m_rightTabWidget->setDocumentMode(true);

    m_propertiesPanel = new PropertiesPanel(m_rightTabWidget);
    m_boardPanel = new BoardPanel(m_rightTabWidget);
    m_variablePanel = new VariablePanel(m_rightTabWidget);

    m_rightTabWidget->addTab(m_propertiesPanel, "Properties");
    m_rightTabWidget->addTab(m_boardPanel, "Target Board");
    m_rightTabWidget->addTab(m_variablePanel, "Variables");

    m_propertiesDock->setWidget(m_rightTabWidget);
    addDockWidget(Qt::RightDockWidgetArea, m_propertiesDock);

    resizeDocks({m_propertiesDock}, {340}, Qt::Horizontal);

    m_propertiesPanel->setBoardProfile(m_boardPanel->currentProfile());
    if (m_projectModel) {
        m_propertiesPanel->setScanRateHz(m_projectModel->scanRateHz());
    }
    m_nodePalettePanel->setBoardProfile(m_boardPanel->currentProfile());

    // 3. Bottom Docks
    m_consoleDock = new QDockWidget("System Log", this);
    m_consoleDock->setObjectName("ConsoleDock");
    m_consolePanel = new ConsolePanel(this);
    m_consoleDock->setWidget(m_consolePanel);
    addDockWidget(Qt::BottomDockWidgetArea, m_consoleDock);

    m_disasmDock = new QDockWidget("Disassembly (.lebin)", this);
    m_disasmDock->setObjectName("DisasmDock");
    m_disasmText = new InteractiveDisassemblyViewer(this);
    m_disasmDock->setWidget(m_disasmText);
    addDockWidget(Qt::BottomDockWidgetArea, m_disasmDock);

    m_terminalDock = new QDockWidget("Interactive Microcontroller CLI", this);
    m_terminalDock->setObjectName("TerminalDock");
    QWidget* termWidget = new QWidget(this);
    QVBoxLayout* termLayout = new QVBoxLayout(termWidget);
    termLayout->setContentsMargins(4, 4, 4, 4);
    termLayout->setSpacing(4);
    m_terminalOutput = new QTextEdit(termWidget);
    m_terminalOutput->setReadOnly(true);
    m_terminalOutput->setFontFamily("Courier New");
    m_terminalOutput->setPlaceholderText("Live serial terminal output (type 'help', 'status', 'io', 'slots', etc.)");
    termLayout->addWidget(m_terminalOutput);

    QHBoxLayout* inputLayout = new QHBoxLayout();
    m_terminalInput = new QLineEdit(termWidget);
    m_terminalInput->setPlaceholderText("Enter command...");
    connect(m_terminalInput, &QLineEdit::returnPressed, this, &LogicElementsUI::onSendTerminalCommand);
    QPushButton* sendBtn = new QPushButton("Send", termWidget);
    connect(sendBtn, &QPushButton::clicked, this, &LogicElementsUI::onSendTerminalCommand);
    inputLayout->addWidget(m_terminalInput);
    inputLayout->addWidget(sendBtn);
    termLayout->addLayout(inputLayout);
    m_terminalDock->setWidget(termWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_terminalDock);

    // Tabify bottom docks
    tabifyDockWidget(m_consoleDock, m_disasmDock);
    tabifyDockWidget(m_disasmDock, m_terminalDock);
    m_consoleDock->raise();

    // Central Tab Widget: Browser-Style Project Sheets with '+' button
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);

    m_addTabButton = new NewTabButton(m_tabWidget->tabBar());
    m_addTabButton->setStyleSheet(
        "QToolButton#newTabButton {"
        "    background-color: transparent;"
        "    border: none;"
        "    padding: 0px;"
        "    margin: 0px;"
        "}"
    );
    connect(m_addTabButton, &QToolButton::clicked, this, &LogicElementsUI::createNewGraph);

    if (m_tabWidget->tabBar()) {
        m_tabWidget->tabBar()->installEventFilter(this);
        m_tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_tabWidget->tabBar(), &QTabBar::customContextMenuRequested, this, &LogicElementsUI::onTabBarContextMenu);
    }
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int) {
        updateAddTabButtonPosition();
    });

    QWidget* centralContainer = new QWidget(this);
    QVBoxLayout* centralLayout = new QVBoxLayout(centralContainer);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_performanceBanner = new PerformanceBannerWidget(centralContainer);
    m_performanceBanner->setVisible(false);
    connect(m_performanceBanner, &PerformanceBannerWidget::openSettingsRequested, this, [this]() {
        openApplicationOptions(2);
    });

    centralLayout->addWidget(m_performanceBanner);
    centralLayout->addWidget(m_tabWidget, 1);

    setCentralWidget(centralContainer);
    setupAutosaveTimer();
}

void LogicElementsUI::setupPanelsMenu()
{
    // Connect visibility changed signals so check states stay synchronized
    if (m_propertiesDock) {
        connect(m_propertiesDock, &QDockWidget::visibilityChanged, this, &LogicElementsUI::updateDockActionStates);
    }
    if (m_nodePaletteDock) {
        connect(m_nodePaletteDock, &QDockWidget::visibilityChanged, this, &LogicElementsUI::updateDockActionStates);
    }
    if (m_consoleDock) {
        connect(m_consoleDock, &QDockWidget::visibilityChanged, this, &LogicElementsUI::updateDockActionStates);
    }
    if (m_disasmDock) {
        connect(m_disasmDock, &QDockWidget::visibilityChanged, this, &LogicElementsUI::updateDockActionStates);
    }
    if (m_terminalDock) {
        connect(m_terminalDock, &QDockWidget::visibilityChanged, this, &LogicElementsUI::updateDockActionStates);
    }
    if (m_rightTabWidget) {
        connect(m_rightTabWidget, &QTabWidget::currentChanged, this, &LogicElementsUI::updateDockActionStates);
    }

    updateDockActionStates();
}

void LogicElementsUI::showPropertiesPanel()
{
    if (m_propertiesDock) {
        m_propertiesDock->show();
        m_propertiesDock->raise();
        if (m_rightTabWidget && m_propertiesPanel) {
            m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        }
    }
    updateDockActionStates();
}

void LogicElementsUI::showBoardPanel()
{
    if (m_propertiesDock) {
        m_propertiesDock->show();
        m_propertiesDock->raise();
        if (m_rightTabWidget && m_boardPanel) {
            m_rightTabWidget->setCurrentWidget(m_boardPanel);
        }
    }
    updateDockActionStates();
}

void LogicElementsUI::showVariablePanel()
{
    if (m_propertiesDock) {
        m_propertiesDock->show();
        m_propertiesDock->raise();
        if (m_rightTabWidget && m_variablePanel) {
            m_rightTabWidget->setCurrentWidget(m_variablePanel);
        }
    }
    updateDockActionStates();
}

void LogicElementsUI::showNodePalette()
{
    if (m_nodePaletteDock) {
        m_nodePaletteDock->show();
        m_nodePaletteDock->raise();
    }
    updateDockActionStates();
}

void LogicElementsUI::showConsolePanel()
{
    if (m_consoleDock) {
        m_consoleDock->show();
        m_consoleDock->raise();
    }
    updateDockActionStates();
}

void LogicElementsUI::showDisasmPanel()
{
    if (m_disasmDock) {
        m_disasmDock->show();
        m_disasmDock->raise();
    }
    updateDockActionStates();
}

void LogicElementsUI::showTerminalPanel()
{
    if (m_terminalDock) {
        m_terminalDock->show();
        m_terminalDock->raise();
    }
    updateDockActionStates();
}

void LogicElementsUI::resetDockLayout()
{
    if (m_nodePaletteDock) {
        if (m_nodePaletteDock->isFloating()) {
            m_nodePaletteDock->setFloating(false);
        }
        m_nodePaletteDock->show();
        m_nodePaletteDock->raise();
    }
    if (m_propertiesDock) {
        if (m_propertiesDock->isFloating()) {
            m_propertiesDock->setFloating(false);
        }
        m_propertiesDock->show();
        m_propertiesDock->raise();
        if (m_rightTabWidget && m_propertiesPanel) {
            m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        }
        resizeDocks({m_propertiesDock}, {340}, Qt::Horizontal);
    }
    if (m_consoleDock) {
        if (m_consoleDock->isFloating()) {
            m_consoleDock->setFloating(false);
        }
        m_consoleDock->show();
        m_consoleDock->raise();
    }
    updateDockActionStates();
    if (m_consolePanel) {
        m_consolePanel->logInfo("Restored window and dock panel layout to default arrangement.");
    }
}

void LogicElementsUI::updateDockActionStates()
{
    if (m_propertiesDockAction && m_propertiesDock) {
        m_propertiesDockAction->setChecked(!m_propertiesDock->isHidden() &&
            (!m_rightTabWidget || m_rightTabWidget->currentWidget() == m_propertiesPanel));
    }
    if (m_boardPanelAction && m_propertiesDock) {
        m_boardPanelAction->setChecked(!m_propertiesDock->isHidden() &&
            m_rightTabWidget && m_rightTabWidget->currentWidget() == m_boardPanel);
    }
    if (m_variablePanelAction && m_propertiesDock) {
        m_variablePanelAction->setChecked(!m_propertiesDock->isHidden() &&
            m_rightTabWidget && m_rightTabWidget->currentWidget() == m_variablePanel);
    }
    if (m_nodePaletteDockAction && m_nodePaletteDock) {
        m_nodePaletteDockAction->setChecked(!m_nodePaletteDock->isHidden());
    }
    if (m_consoleDockAction && m_consoleDock) {
        m_consoleDockAction->setChecked(!m_consoleDock->isHidden());
    }
    if (m_disasmDockAction && m_disasmDock) {
        m_disasmDockAction->setChecked(!m_disasmDock->isHidden());
    }
    if (m_terminalDockAction && m_terminalDock) {
        m_terminalDockAction->setChecked(!m_terminalDock->isHidden());
    }
}

void LogicElementsUI::setupStatusBar()
{
    m_statusLabel = new QLabel("Ready");
    statusBar()->addWidget(m_statusLabel);

    m_boardStatusLabel = new QLabel("Board: STM32F401RE | Disconnected");
    statusBar()->addPermanentWidget(m_boardStatusLabel);

    m_coordinateLabel = new QLabel("(0, 0)");
    statusBar()->addPermanentWidget(m_coordinateLabel);
}

void LogicElementsUI::setupConnections()
{
    // Theme application updates
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this](const ThemeColors& colors) {
        if (m_tabWidget) {
            for (int i = 0; i < m_tabWidget->count(); ++i) {
                QWidget* page = m_tabWidget->widget(i);
                if (auto* view = page->findChild<NodeGraphicsView*>()) {
                    if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
                        sc->applyTheme(colors.canvasBg);
                    }
                }
            }
        }
        if (m_addTabButton) {
            m_addTabButton->update();
        }
        if (m_performanceBanner) {
            m_performanceBanner->updateStyling();
        }
    });

    // Tab switching
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        if (index >= 0) {
            QWidget* widget = m_tabWidget->widget(index);
            m_currentView = qobject_cast<NodeGraphicsView*>(widget);
            if (!m_currentView && widget) {
                m_currentView = widget->findChild<NodeGraphicsView*>();
            }
            if (m_currentView) {
                m_currentScene = qobject_cast<NodeGraphicsScene*>(m_currentView->scene());
                m_nodePalettePanel->setScene(m_currentScene);
                if (m_currentScene) {
                    m_currentScene->setProjectModel(m_projectModel);
                    m_currentScene->setGridVisible(m_toggleGridAction ? m_toggleGridAction->isChecked() : true);
                    m_currentScene->setSnapToGrid(m_toggleSnapAction ? m_toggleSnapAction->isChecked() : true);
                    m_currentScene->setOverlayMode(m_currentOverlayMode);
                }
                if (widget && widget->property("isModuleTab").toBool()) {
                    m_currentView->zoomFit();
                    updateModuleEditorOverlay(widget);
                }
            }

            quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
            if (ptr != 0 && m_projectModel) {
                m_projectModel->setCurrentGraph(reinterpret_cast<NodeGraph*>(ptr));
            } else if (m_projectModel && index < m_projectModel->graphs().size()) {
                m_projectModel->setCurrentGraph(m_projectModel->graphs()[index]);
            }

            if (m_variablePanel) {
                if (widget && widget->property("isModuleTab").toBool()) {
                    QString modId = widget->property("moduleId").toString();
                    QString modName = widget->property("moduleName").toString();
                    m_variablePanel->setActiveContext(QString(), modId, modName);
                } else {
                    QString sheetName = m_tabWidget->tabText(index);
                    m_variablePanel->setActiveContext(sheetName, QString(), QString());
                }
            }
        }
    });

    // Double click tab to rename circuit sheet or module
    connect(m_tabWidget, &QTabWidget::tabBarDoubleClicked, this, [this](int index) {
        renameTab(index);
    });

    // Tab close request
    connect(m_tabWidget, &QTabWidget::tabCloseRequested, this, [this](int index) {
        if (index < 0 || index >= m_tabWidget->count()) return;
        QWidget* widget = m_tabWidget->widget(index);
        bool isMod = widget && widget->property("isModuleTab").toBool();
        if (isMod) {
            closeModuleTab(index);
            return;
        }

        if (m_tabWidget->count() > 1) {
            QString sheetName = m_tabWidget->tabText(index);
            m_tabWidget->removeTab(index);
            updateAddTabButtonPosition();
            if (index < m_projectModel->graphs().size()) {
                m_projectModel->removeGraph(m_projectModel->graphs()[index]);
            }
            if (widget) widget->deleteLater();
            m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
        } else {
            m_consolePanel->logWarning("Cannot close the only circuit sheet in project.");
        }
    });

    // Palette node creation and module actions
    connect(m_nodePalettePanel, &NodePalettePanel::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
        createNodeAtPosition(nodeType, position);
    });
    connect(m_nodePalettePanel, &NodePalettePanel::editModuleRequested, this, [this](ModuleDefinition* module) {
        openModuleEditor(module);
    });
    connect(m_nodePalettePanel, &NodePalettePanel::deleteModuleRequested, this, &LogicElementsUI::deleteProjectModule);
    connect(m_nodePalettePanel, &NodePalettePanel::saveModuleToComputerRequested, this, &LogicElementsUI::saveModuleToMyModules);
    connect(m_nodePalettePanel, &NodePalettePanel::deleteMyModuleRequested, this, &LogicElementsUI::deleteMyModule);

    // Board Panel
    connect(m_boardPanel, &BoardPanel::openProjectSettingsRequested, this, &LogicElementsUI::openProjectSettings);
    connect(m_boardPanel, &BoardPanel::profileChanged, this, [this](const BoardProfile& prof) {
        if (m_projectModel) {
            m_projectModel->setBoardProfile(prof);
            m_projectModel->setTargetDevice(prof.name());
        }
        if (m_boardStatusLabel) {
            m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(prof.name(), (m_comms && m_comms->isConnected()) ? "Connected" : "Disconnected"));
        }
        if (m_propertiesPanel) {
            m_propertiesPanel->setBoardProfile(prof);
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(prof);
        }
        syncCustomNodesFromProfile(prof);
        synchronizeAllNodeAliases(prof);
        syncCircuitUsage();
        updateWindowTitle();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Target microcontroller profile set to: %1 (%2)").arg(prof.name(), prof.targetArch()));
        }
    });
    connect(m_boardPanel, &BoardPanel::userConfigSaved, this, [this](const QString& name, const QString& path) {
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Saved board profile '%1' to configs library: %2").arg(name, path));
        }
    });

    // Properties Panel Pulse Action
    connect(m_propertiesPanel, &PropertiesPanel::pulseRequested, this, [this](const QString& target, float seconds) {
        if (!m_comms || !m_comms->isConnected()) {
            m_consolePanel->logWarning("Pulse command ignored: Microcontroller is not connected.");
            return;
        }
        QString t = target.trimmed();
        bool isAddr = false;
        quint16 addr = 0;
        if (t.startsWith("%Q", Qt::CaseInsensitive) || (t.startsWith("Q", Qt::CaseInsensitive) && t.length() > 1 && t[1].isDigit())) {
            QString numStr = t.mid(t.startsWith("%") ? 2 : 1);
            bool ok = false;
            int ch = numStr.toInt(&ok);
            if (ok) {
                addr = LogicElements::ADDR_MAKE_DOUT(ch);
                isAddr = true;
            }
        } else if (t.startsWith("%B", Qt::CaseInsensitive) || (t.startsWith("B", Qt::CaseInsensitive) && t.length() > 1 && t[1].isDigit())) {
            QString numStr = t.mid(t.startsWith("%") ? 2 : 1);
            bool ok = false;
            int idx = numStr.toInt(&ok);
            if (ok) {
                addr = LogicElements::ADDR_MAKE_BOOL_REG(idx);
                isAddr = true;
            }
        }

        if (isAddr) {
            quint32 ms = static_cast<quint32>(seconds * 1000.0f);
            m_comms->pulseRegister(addr, ms > 0 ? ms : 1000);
            m_consolePanel->logInfo(QString("Dispatched binary pulse to address 0x%1 (%2s)").arg(addr, 4, 16, QChar('0')).arg(seconds));
        } else {
            m_comms->pulseAlias(target, seconds);
            m_consolePanel->logInfo(QString("Dispatched CLI pulse command for alias '%1' (%2s)").arg(target).arg(seconds));
        }
    });

    // Comms events
    connect(m_comms, &BoardComms::connected, this, &LogicElementsUI::onCommsConnected);
    connect(m_comms, &BoardComms::disconnected, this, &LogicElementsUI::onCommsDisconnected);
    connect(m_comms, &BoardComms::commsError, this, &LogicElementsUI::onCommsError);
    connect(m_comms, &BoardComms::capsReceived, this, &LogicElementsUI::onCapsReceived);
    connect(m_comms, &BoardComms::customNodesReceived, this, &LogicElementsUI::onCustomNodesReceived);
    connect(m_comms, &BoardComms::uploadProgress, this, &LogicElementsUI::onUploadProgress);
    connect(m_comms, &BoardComms::uploadFinished, this, &LogicElementsUI::onUploadFinished);
    connect(m_comms, &BoardComms::processImageUpdated, this, &LogicElementsUI::onProcessImageUpdated);
    connect(m_comms, &BoardComms::cliOutputReceived, this, &LogicElementsUI::onCliOutputReceived);
    connect(m_comms, &BoardComms::slotActivated, this, [this](bool success, quint8 slot, const QString& msg) {
        if (success) {
            m_consolePanel->logInfo(QString("[SLOT] %1").arg(msg));
            if (m_comms && m_comms->isConnected()) {
                m_comms->queryCapabilities();
            }
        } else {
            m_consolePanel->logError(QString("[SLOT ERROR] %1").arg(msg));
            if (isVisible()) {
                QMessageBox::critical(this, "Slot Activation Error", msg);
            }
        }
    });

    // BoardPanel & Timing interactions
    if (m_boardPanel) {
        connect(m_boardPanel, &BoardPanel::switchSlotRequested, this, [this](int slot) {
            if (!m_comms || !m_comms->isConnected()) {
                m_consolePanel->logWarning("Cannot switch slot: Target microcontroller not connected.");
                return;
            }
            m_consolePanel->logInfo(QString("Requesting microcontroller to switch active slot to Slot %1...").arg(slot));
            m_comms->activateSlot(static_cast<quint8>(slot));
        });
        connect(m_boardPanel, &BoardPanel::queryTimingRequested, this, [this]() {
            if (!m_comms->isConnected()) {
                m_consolePanel->logWarning("Cannot query timing: Target board not connected.");
                return;
            }
            m_consolePanel->logInfo("Measuring live execution timing on microcontroller...");
            m_comms->queryTiming();
        });
    }
    connect(m_comms, &BoardComms::timingReportReceived, this, [this](const LiveTimingReport& rep) {
        if (m_boardPanel) {
            m_boardPanel->updateTimingReport(rep.scanPeriodUs, rep.worstCaseUs, rep.marginUs,
                                             rep.abstractCycles, rep.marginPct, rep.safetyMarginPct, rep.feasible);
        }
        QString feasStr = rep.scanPeriodUs == 0 ? "Continuous" : (rep.feasible ? "Timing OK" : "Timing Overrun");
        if (m_consolePanel) {
            QString periodStr = (rep.scanPeriodUs > 0) ? QString("%1 µs").arg(rep.scanPeriodUs) : "Continuous";
            m_consolePanel->logInfo(QString("Live Timing: Loop Window: %1, Execution: %2 µs, Headroom: %3% (%4 µs), Steps: %5, Status: %6")
                                    .arg(periodStr)
                                    .arg(rep.worstCaseUs)
                                    .arg(rep.marginPct)
                                    .arg(rep.marginUs)
                                    .arg(rep.abstractCycles)
                                    .arg(feasStr));
        }
    });

    // Variable Panel interactions - variables are parameters, not canvas blocks
    if (m_variablePanel) {
        connect(m_variablePanel, &VariablePanel::variableEditRequested, this, [this](VariableDefinition* varDef) {
            if (varDef && m_consolePanel) {
                m_consolePanel->logInfo(QString("Selected variable: @%1 (Current: %2)").arg(varDef->name(), varDef->currentValue().toString()));
            }
        });
        connect(m_variablePanel, &VariablePanel::logMessageRequested, this, [this](const QString& msg, LogLevel lvl) {
            if (m_consolePanel) {
                m_consolePanel->log(msg, lvl);
            }
        });
    }

    // Live sync: when variable definitions or values change, refresh properties and circuit views
    connect(VariableManager::instance(), &VariableManager::variableValueChanged, this, [this](const QString&, const QVariant&) {
        if (m_propertiesPanel) m_propertiesPanel->updateProperties();
        if (m_currentScene) m_currentScene->update();
    });
    connect(VariableManager::instance(), &VariableManager::variableChanged, this, [this](VariableDefinition*) {
        if (m_propertiesPanel) m_propertiesPanel->updateProperties();
        if (m_currentScene) m_currentScene->update();
    });

    // When modules are reloaded from My Modules directory, refresh UI panels
    connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, this, [this]() {
        if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
        if (m_modulePanel) m_modulePanel->refreshModules();
        int count = ModuleManager::instance()->getAllModules().size();
        QString msg = QString("Reloaded %1 module(s) from My Modules.").arg(count);
        if (m_consolePanel) m_consolePanel->logInfo(msg);
        statusBar()->showMessage(msg, 3000);
    });
}

void LogicElementsUI::createNewGraph()
{
    QString graphName = QString("Circuit %1").arg(m_projectModel->graphs().size() + 1);
    NodeGraph* graph = new NodeGraph(graphName, m_projectModel);
    m_projectModel->addGraph(graph);
    m_projectModel->setCurrentGraph(graph);

    NodeGraphicsScene* scene = new NodeGraphicsScene(this);
    scene->setProjectModel(m_projectModel);
    scene->setGridVisible(m_toggleGridAction->isChecked());
    scene->setSnapToGrid(m_toggleSnapAction->isChecked());
    scene->setOverlayMode(m_currentOverlayMode);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
    NodeGraphicsView* view = new NodeGraphicsView(scene, this);
    setupViewSignals(view);

    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(graph)));
    int tabIndex = m_tabWidget->addTab(view, graphName);
    m_tabWidget->setCurrentIndex(tabIndex);
    updateAddTabButtonPosition();

    m_currentView = view;
    m_currentScene = scene;
    m_nodePalettePanel->setScene(scene);

    connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
        createNodeAtPosition(nodeType, position);
    });

    connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
        m_propertiesPanel->setNode(node);
        if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
    });
    connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
        if (auto* mod = qobject_cast<ModuleNode*>(node)) {
            openModuleEditor(mod->definition(), mod);
        }
    });
    connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, graph](NodeBase* node) {
        if (graph) {
            graph->removeNode(node);
        }
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, graph](NodeConnection* connection) {
        if (graph) {
            graph->addConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, graph](NodeConnection* connection) {
        if (graph) {
            graph->removeConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, graph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (graph) {
                graph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                setupModuleNodeConnections(mod);
            }
        }
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
    connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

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

void LogicElementsUI::createNodeAtPosition(const QString& nodeType, const QPointF& position)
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

    NodeBase* node = NodeFactory::instance()->createNode(nodeType);
    if (node) {
        node->setPos(position);

        BoardProfile currentProf = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();

        auto getEffectiveAlias = [&](const QString& addr) -> QString {
            if (m_projectModel) {
                QString norm = BoardProfile::normalizeAddressKey(addr);
                if (m_projectModel->pinAliases().contains(norm) && !m_projectModel->pinAliases().value(norm).isEmpty()) {
                    return m_projectModel->pinAliases().value(norm);
                }
                if (m_projectModel->pinAliases().contains(addr) && !m_projectModel->pinAliases().value(addr).isEmpty()) {
                    return m_projectModel->pinAliases().value(addr);
                }
            }
            PinInfo p = currentProf.getPinInfo(addr);
            return p.alias;
        };

        // Auto-assign next unused channel and configure alias/title for I/O nodes
        if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherDin = qobject_cast<DigitalInputNode*>(n)) {
                            QString a = otherDin->address();
                            if (a.startsWith("%I", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int ch = a.mid(2).toInt(&ok);
                                if (ok) usedChannels.insert(ch);
                            }
                        }
                    }
                }
            }
            int maxDin = currentProf.limits().digitalInputs > 0 ? currentProf.limits().digitalInputs : 32;
            int chosenCh = 0;
            for (int i = 0; i < maxDin; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("%I%1").arg(chosenCh);
            PinInfo p = currentProf.getPinInfo(addr);
            din->setAlias(getEffectiveAlias(addr));
            din->setProperty("debounceMs", p.debounceMs);
            din->setProperty("mode", p.mode);
            din->setAddress(addr);
        } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherDout = qobject_cast<DigitalOutputNode*>(n)) {
                            QString a = otherDout->address();
                            if (a.startsWith("%Q", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int ch = a.mid(2).toInt(&ok);
                                if (ok) usedChannels.insert(ch);
                            }
                        }
                    }
                }
            }
            int maxDout = currentProf.limits().digitalOutputs > 0 ? currentProf.limits().digitalOutputs : 32;
            int chosenCh = 0;
            for (int i = 0; i < maxDout; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("%Q%1").arg(chosenCh);
            PinInfo p = currentProf.getPinInfo(addr);
            dout->setAlias(getEffectiveAlias(addr));
            dout->setProperty("outputType", p.mode);
            dout->setAddress(addr);
        } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherAin = qobject_cast<AnalogInputNode*>(n)) {
                            usedChannels.insert(otherAin->channel());
                        }
                    }
                }
            }
            int maxAin = currentProf.limits().analogInputs > 0 ? currentProf.limits().analogInputs : 16;
            int chosenCh = 0;
            for (int i = 0; i < maxAin; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("AIN%1").arg(chosenCh);
            ain->setAlias(getEffectiveAlias(addr));
            ain->setChannel(chosenCh);
        } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherAout = qobject_cast<AnalogOutputNode*>(n)) {
                            usedChannels.insert(otherAout->channel());
                        }
                    }
                }
            }
            int maxAout = currentProf.limits().analogOutputs > 0 ? currentProf.limits().analogOutputs : 16;
            int chosenCh = 0;
            for (int i = 0; i < maxAout; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("AOUT%1").arg(chosenCh);
            aout->setAlias(getEffectiveAlias(addr));
            aout->setChannel(chosenCh);
        } else if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherBreg = qobject_cast<BoolRegisterNode*>(n)) {
                            QString a = otherBreg->address();
                            if (a.startsWith("%M", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherBreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherBreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int maxM = currentProf.limits().boolRegs > 0 ? currentProf.limits().boolRegs : 256;
            int chosenIdx = 0;
            for (int i = 0; i < maxM; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("B_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            breg->setAddress(QString("%%M%1").arg(chosenIdx));
            breg->setAlias(QString("B_REG%1").arg(aliasNum));
        } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherIreg = qobject_cast<IntRegisterNode*>(n)) {
                            bool ok = false;
                            int idx = otherIreg->address().toInt(&ok);
                            if (ok) usedIndices.insert(idx);
                            if (!otherIreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherIreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int chosenIdx = 0;
            for (int i = 0; i < 256; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("I_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            ireg->setAddress(QString::number(chosenIdx));
            ireg->setAlias(QString("I_REG%1").arg(aliasNum));
        } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherFreg = qobject_cast<FloatRegisterNode*>(n)) {
                            QString a = otherFreg->address();
                            if (a.startsWith("%R", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            } else {
                                bool ok = false;
                                int idx = a.toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherFreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherFreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int maxF = currentProf.limits().floats > 0 ? currentProf.limits().floats : 64;
            int chosenIdx = 0;
            for (int i = 0; i < maxF; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("F_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            freg->setAddress(QString("%%R%1").arg(chosenIdx));
            freg->setAlias(QString("F_REG%1").arg(aliasNum));
        } else if (auto* creg = qobject_cast<ComplexRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherCreg = qobject_cast<ComplexRegisterNode*>(n)) {
                            QString a = otherCreg->address();
                            if (a.startsWith("%C", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherCreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherCreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int chosenIdx = 0;
            for (int i = 0; i < 64; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("C_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            creg->setAddress(QString("%%C%1").arg(chosenIdx));
            creg->setAlias(QString("C_REG%1").arg(aliasNum));
        }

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

void LogicElementsUI::compileCircuit()
{
    // Collect all nodes and connections across all open project sheets
    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;

    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) continue;
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (view && view->scene()) {
            for (QGraphicsItem* item : view->scene()->items()) {
                NodeBase* n = dynamic_cast<NodeBase*>(item);
                if (n && !allNodes.contains(n)) {
                    allNodes.append(n);
                }
                NodeConnection* c = dynamic_cast<NodeConnection*>(item);
                if (c && !allConnections.contains(c)) {
                    allConnections.append(c);
                }
            }
        }
    }

    if (allNodes.isEmpty()) {
        m_consolePanel->logWarning("Cannot compile: No elements found in project sheets.");
        return;
    }

    m_consolePanel->logInfo(QString("Compiling project (%1 sheet%2, %3 elements, %4 connections)...")
        .arg(m_tabWidget->count())
        .arg(m_tabWidget->count() == 1 ? "" : "s")
        .arg(allNodes.size())
        .arg(allConnections.size()));

    int opt = m_projectModel ? m_projectModel->optLevel() : 2;
    int scanRate = m_projectModel ? m_projectModel->scanRateHz() : 0;
    int safetyMargin = m_projectModel ? m_projectModel->safetyMarginPct() : 150;
    CompileResult res = m_compiler->compile(
        allNodes,
        allConnections,
        m_boardPanel->currentProfile(),
        opt,
        m_projectModel ? m_projectModel->pinAliases() : QMap<QString, QString>{},
        {},
        scanRate,
        safetyMargin,
        m_projectModel ? m_projectModel->eventRecorderConfig() : EventRecorderConfig{},
        m_projectModel ? m_projectModel->serConfig() : SerConfig{},
        m_projectModel);

    // Update board panel usage bars
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = (res.complexCount > 0);
    int dspCount = 0;
    for (NodeBase* n : allNodes) {
        if (!n) continue;
        QString t = n->nodeType().toUpper();
        if (t == "PID" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") usesProt = true;
        if (t == "I2C" || t == "SPI") usesBus = true;
        if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
            usesDsp = true;
            dspCount++;
        }
        if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER" || t == "RECT2POLAR" || t == "POLAR2RECT" || t == "PHASOR_SHIFT" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") {
            usesComplex = true;
        }
    }
    int nvramBytes = m_projectModel ? static_cast<int>(m_projectModel->calculateTotalNvramBytes()) : 0;
    m_boardPanel->updateUsage(res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
                              res.timerCount, res.counterCount, res.binaryData.size(),
                              usesProt, usesBus, res.ainCount,
                              res.intCount, res.complexCount, res.totalRamWorkspaceBytes,
                              usesDsp, dspCount, usesComplex, nvramBytes);

    QMap<QString, QString> allAliases;
    if (m_projectModel) {
        allAliases = m_projectModel->pinAliases();
    }
    if (m_boardPanel) {
        const auto& prof = m_boardPanel->currentProfile();
        for (const auto& pin : prof.inputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.outputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogOutputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
    }

    if (res.success) {
        if (m_boardPanel && res.abstractCycles > 0) {
            quint32 scanPeriodUs = 0;
            if (res.scanRateHz > 0) {
                scanPeriodUs = static_cast<quint32>(1000000 / res.scanRateHz);
            }
            quint32 worstCaseUs = static_cast<quint32>(qMax(0.0, res.estimatedExecUs));
            quint32 marginUs = (scanPeriodUs > worstCaseUs) ? (scanPeriodUs - worstCaseUs) : 0;
            quint16 marginPct = (scanPeriodUs > 0) ? static_cast<quint16>(marginUs * 100 / scanPeriodUs) : 0;
            bool feasible = (scanPeriodUs == 0) || (worstCaseUs <= scanPeriodUs);
            m_boardPanel->updateTimingReport(scanPeriodUs, worstCaseUs, marginUs,
                                             res.abstractCycles, marginPct,
                                             static_cast<quint16>(res.safetyMarginPct), feasible);
        }

        m_latestBinary = res.binaryData;
        m_latestCHeader = res.cHeaderCode;
        m_disasmText->setDisassembly(res.disassemblyText, allAliases);
        m_disasmDock->raise();

        QString optMsg;
        if (res.eliminatedInstructions > 0 || res.eliminatedRegisters > 0) {
            optMsg = QString(" [Optimized: -%1 instrs, -%2 regs]").arg(res.eliminatedInstructions).arg(res.eliminatedRegisters);
        }
        QString timingMsg;
        if (res.abstractCycles > 0) {
            timingMsg = QString(" | Timing: %1 abstract cycles").arg(res.abstractCycles);
            if (res.estimatedExecUs > 0.0) {
                timingMsg += QString(", est. scan %1 µs").arg(res.estimatedExecUs, 0, 'f', 1);
            }
            if (res.scanRateHz > 0) {
                double periodUs = 1000000.0 / res.scanRateHz;
                double marginUs = periodUs - res.estimatedExecUs;
                timingMsg += QString(" (Fixed %1 Hz, %2 µs period, margin: %3 µs / %4%)")
                             .arg(res.scanRateHz)
                             .arg(periodUs, 0, 'f', 1)
                             .arg(marginUs, 0, 'f', 1)
                             .arg(marginUs > 0 ? (marginUs / periodUs * 100.0) : 0.0, 0, 'f', 1);
            }
        }
        QString crcStr = QString("%1").arg(res.crc32, 8, 16, QChar('0')).toUpper();
        m_consolePanel->logInfo(QString("Compilation SUCCEEDED (-O%1): %2 instructions, %3 bytes (.lebin), CRC32: 0x%4%5%6")
                                .arg(opt)
                                .arg(res.instructionCount).arg(res.binaryData.size())
                                .arg(crcStr)
                                .arg(optMsg)
                                .arg(timingMsg));

        QString containerType = res.isChunkedContainer ? "v13 Chunked Container (LEB2)" : "v12 Flat Container (LEB1)";
        QString secMsg = res.isSigned ? QString(" | Signed [Ed25519: %1...]").arg(res.signatureHex.left(16)) : " | Unsigned";
        QString mrMsg = res.multiRateEnabled ? QString(" | Multi-Rate: Fast (%1 instrs), Med (/%2), Slow (/%3)").arg(res.rateFastCount).arg(res.rateMedDiv).arg(res.rateSlowDiv) : "";
        m_consolePanel->logInfo(QString("  Container Format: %1%2%3").arg(containerType, secMsg, mrMsg));

        if (m_boardPanel) {
            m_boardPanel->updateSecurityStatus(res.isSigned, res.isChunkedContainer);
            m_boardPanel->updateMultiRateCadence(res.multiRateEnabled, res.scanRateHz, res.rateMedDiv, res.rateSlowDiv);
        }
        for (const QString& w : res.warnings) {
            m_consolePanel->logWarning(QString("Warning: %1").arg(w));
        }
        m_statusLabel->setText(QString("Compiled (-O%1): %2 instructions, CRC32: 0x%3%4")
                               .arg(opt)
                               .arg(res.instructionCount).arg(crcStr)
                               .arg(optMsg));
    } else {
        m_latestBinary.clear();
        m_latestCHeader.clear();
        m_disasmText->setDisassembly(res.disassemblyText, allAliases);

        m_consoleDock->show();
        m_consoleDock->raise();

        m_consolePanel->logError(QString("COMPILATION FAILED [%1 | -O%2]:")
                                 .arg(m_boardPanel->currentProfile().name())
                                 .arg(opt));

        QStringList errLines = res.errorMessage.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : errLines) {
            m_consolePanel->logError(QString("  [Error] %1").arg(line.trimmed()));
        }

        for (const QString& w : res.warnings) {
            m_consolePanel->logWarning(QString("  [Warning] %1").arg(w.trimmed()));
        }

        m_consolePanel->logInfo(QString("  Circuit Scope: %1 sheet%2, %3 elements, %4 connections | Target: %5 (%6)")
                                .arg(m_tabWidget->count())
                                .arg(m_tabWidget->count() == 1 ? "" : "s")
                                .arg(allNodes.size())
                                .arg(allConnections.size())
                                .arg(m_boardPanel->currentProfile().name())
                                .arg(m_boardPanel->currentProfile().targetArch()));

        QStringList budgetErrors;
        if (!m_boardPanel->currentProfile().validateCircuit(
                res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
                res.timerCount, res.counterCount, res.binaryData.size(),
                usesProt, usesBus, budgetErrors, res.ainCount, usesDsp, dspCount,
                res.complexCount, res.intCount, res.totalRamWorkspaceBytes, usesComplex,
                res.abstractCycles, res.scanRateHz, res.safetyMarginPct)) {
            for (const QString& bErr : budgetErrors) {
                m_consolePanel->logError(QString("  [Hardware Budget Exceeded] %1").arg(bErr));
            }
        }

        m_statusLabel->setText(QString("Compilation FAILED (-O%1) — See System Log for details").arg(opt));
    }
}

void LogicElementsUI::uploadCircuit()
{
    if (!m_comms->isConnected()) {
        QMessageBox::warning(this, "Upload", "Target microcontroller is not connected. Please select a serial port and connect first.");
        return;
    }

    compileCircuit();
    if (m_latestBinary.isEmpty()) {
        m_consolePanel->logError("Upload aborted: compile produced no binary.");
        return;
    }

    int targetSlot = -1;
    if (m_slotCombo) {
        targetSlot = m_slotCombo->currentData().toInt();
    }

    // Check if user explicitly selected the currently active slot
    if (targetSlot >= 0 && m_boardPanel) {
        int activeSlot = m_boardPanel->currentProfile().activeSlot();
        if (targetSlot == activeSlot) {
            int numSlots = m_boardPanel->currentProfile().limits().configSlots;
            int safeSlot = (numSlots > 1) ? ((activeSlot + 1) % numSlots) : 1;
            QMessageBox::StandardButton reply = QMessageBox::warning(
                this,
                "Active Slot Selected",
                QString("Slot %1 is currently the active running configuration on the microcontroller.\n\n"
                        "The microcontroller protects active execution by rejecting uploads into the active slot.\n\n"
                        "Would you like to automatically upload to safe Slot %2 instead?")
                    .arg(targetSlot).arg(safeSlot),
                QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Yes
            );
            if (reply == QMessageBox::Yes) {
                targetSlot = -1; // Auto-select safe slot
                if (m_slotCombo) {
                    m_slotCombo->setCurrentIndex(0); // Switch combo to Auto
                }
            } else {
                m_consolePanel->logWarning("Upload cancelled by user: active slot selected.");
                return;
            }
        }
    }

    m_uploadProgressBar->setValue(0);
    m_uploadProgressBar->setVisible(true);
    m_comms->uploadProgram(m_latestBinary, targetSlot);
}

void LogicElementsUI::onRefreshPortsClicked()
{
    m_portCombo->clear();
    if (qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"))) {
        m_portCombo->addItem("No COM ports");
        return;
    }
    QStringList ports = BoardComms::availablePorts();
    if (ports.isEmpty()) {
        m_portCombo->addItem("No COM ports");
    } else {
        for (const QString& p : ports) {
            m_portCombo->addItem(p);
        }
    }
}

void LogicElementsUI::onConnectClicked()
{
    if (m_comms->isConnected()) {
        m_comms->disconnectFromPort();
    } else {
        QString port = m_portCombo->currentText();
        if (port.isEmpty() || port.contains("No COM")) {
            QMessageBox::information(this, "Connect", "No serial port available.");
            return;
        }
        m_comms->connectToPort(port, 115200);
    }
}

void LogicElementsUI::onQueryBoardClicked()
{
    if (!m_comms->isConnected()) {
        m_consolePanel->logWarning("Cannot query board: Not connected.");
        return;
    }
    m_consolePanel->logInfo("Querying board capabilities over UART (LE_CMD_GET_CAPS)...");
    m_comms->queryCapabilities();
}

void LogicElementsUI::onRunClicked()
{
    if (m_comms->isConnected()) {
        m_comms->startPLC();
        m_consolePanel->logInfo("Sent RUN command to PLC scan loop.");
    }
}

void LogicElementsUI::onStopClicked()
{
    if (m_comms->isConnected()) {
        m_comms->stopPLC();
        m_consolePanel->logInfo("Sent STOP command to PLC scan loop.");
    }
}

void LogicElementsUI::onResetClicked()
{
    if (m_comms->isConnected()) {
        m_comms->resetPLC();
        m_consolePanel->logInfo("Sent RESET command to clear process image.");
    }
}

void LogicElementsUI::onToggleLiveMonitoring(bool checked)
{
    if (checked && !m_comms->isConnected()) {
        QMessageBox::information(this, "Telemetry", "Connect to microcontroller first to stream live telemetry.");
        m_monitorAction->setChecked(false);
        return;
    }
    m_comms->setLiveMonitoringEnabled(checked, 100);
    m_consolePanel->logInfo(checked ? "Live telemetry monitoring STARTED." : "Live telemetry monitoring STOPPED.");
}

void LogicElementsUI::onSendTerminalCommand()
{
    QString cmd = m_terminalInput->text().trimmed();
    if (cmd.isEmpty()) return;

    m_comms->sendCliCommand(cmd);
    m_terminalInput->clear();
}

void LogicElementsUI::runSilSimulation()
{
    compileCircuit();
    if (m_latestBinary.isEmpty()) {
        m_consolePanel->logError("SIL Simulation aborted: circuit compilation failed or produced no binary.");
        return;
    }

    QString cliPath = BoardComms::findCliExecutable();
    if (cliPath.isEmpty() || !QFile::exists(cliPath)) {
        m_consolePanel->logError("SIL Simulation aborted: canonical LogicElements CLI 'le.exe' not found.");
        return;
    }

    QString tempBinPath = QDir::temp().filePath("le_sil_sim.lebin");
    QFile f(tempBinPath);
    if (!f.open(QIODevice::WriteOnly)) {
        m_consolePanel->logError(QString("SIL Simulation aborted: cannot write temporary binary '%1'.").arg(tempBinPath));
        return;
    }
    f.write(m_latestBinary);
    f.close();

    m_consolePanel->logInfo(QString("Starting Software-In-The-Loop (SIL) Desktop Simulation (50 cycles)..."));
    m_consoleDock->show();
    m_consoleDock->raise();

    QProcess* proc = new QProcess(this);
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        QString out = QString::fromUtf8(proc->readAllStandardOutput());
        QStringList lines = out.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            m_consolePanel->logInfo(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
        QString err = QString::fromUtf8(proc->readAllStandardError());
        QStringList lines = err.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            m_consolePanel->logError(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, proc, tempBinPath](int exitCode) {
        if (exitCode == 0) {
            m_consolePanel->logInfo("Software-In-The-Loop (SIL) simulation completed successfully.");
        } else {
            m_consolePanel->logWarning(QString("Software-In-The-Loop (SIL) simulation exited with code %1.").arg(exitCode));
        }
        QFile::remove(tempBinPath);
        proc->deleteLater();
    });

    QStringList args;
    args << "sim" << tempBinPath << "50";
    proc->start(cliPath, args);
}

void LogicElementsUI::onCommsConnected(const QString& port)
{
    updateHardwareToolbarState(true);
    if (m_connectBtn) {
        m_connectBtn->setText("Disconnect");
        const auto& theme = ThemeManager::instance()->currentTheme();
        m_connectBtn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold;")
            .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
    }
    if (m_boardStatusLabel && m_boardPanel) {
        m_boardStatusLabel->setText(QString("Board: %1 | Connected (%2)").arg(m_boardPanel->currentProfile().name(), port));
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Connected to target device on %1 @ 115200 baud.").arg(port));
    }
}

void LogicElementsUI::onCommsDisconnected()
{
    updateHardwareToolbarState(false);
    if (m_connectBtn) {
        m_connectBtn->setText("Connect");
        m_connectBtn->setStyleSheet("");
    }
    if (m_monitorAction) {
        m_monitorAction->setChecked(false);
    }
    if (m_boardStatusLabel && m_boardPanel) {
        m_boardStatusLabel->setText(QString("Board: %1 | Disconnected").arg(m_boardPanel->currentProfile().name()));
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo("Serial port disconnected.");
    }
}

void LogicElementsUI::onCommsError(const QString& error)
{
    if (m_consolePanel) {
        m_consolePanel->logError(QString("Serial Comms Error: %1").arg(error));
    }
}

void LogicElementsUI::onCapsReceived(const BoardProfile& profile)
{
    if (m_boardPanel) {
        m_boardPanel->showDiscoveredBoard(profile);
    }
    syncCustomNodesFromProfile(profile);

    // Update target slot selector in Hardware Toolbar
    if (m_slotCombo) {
        int currentChoice = m_slotCombo->currentData().toInt();
        m_slotCombo->blockSignals(true);
        m_slotCombo->clear();
        m_slotCombo->addItem("Auto (Safe Slot)", -1);

        int numSlots = profile.limits().configSlots;
        if (numSlots <= 0) numSlots = 2;
        int active = profile.activeSlot();

        for (int i = 0; i < numSlots; ++i) {
            if (i == active) {
                m_slotCombo->addItem(QString("Slot %1 (Active)").arg(i), i);
            } else {
                m_slotCombo->addItem(QString("Slot %1").arg(i), i);
            }
        }

        int idx = m_slotCombo->findData(currentChoice);
        if (idx >= 0) {
            m_slotCombo->setCurrentIndex(idx);
        } else {
            m_slotCombo->setCurrentIndex(0);
        }
        m_slotCombo->blockSignals(false);
    }

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Discovered target hardware on serial: %1 (v%2, DIN:%3, DOUT:%4, AIN:%5, Floats:%6, Active Slot:%7)")
                                .arg(profile.name()).arg(profile.firmwareVersion())
                                .arg(profile.limits().digitalInputs).arg(profile.limits().digitalOutputs)
                                .arg(profile.limits().analogInputs).arg(profile.limits().floats)
                                .arg(profile.activeSlot()));
    }
}

void LogicElementsUI::onUploadProgress(int percent, const QString& message)
{
    if (m_uploadProgressBar) {
        m_uploadProgressBar->setValue(percent);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(message);
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo(message);
    }
}

void LogicElementsUI::onUploadFinished(bool success, const QString& message)
{
    if (m_uploadProgressBar) {
        m_uploadProgressBar->setVisible(false);
    }
    if (m_consolePanel) {
        if (success) {
            m_consolePanel->logInfo(QString("[SUCCESS] %1").arg(message));
        } else {
            m_consolePanel->logError(QString("[FAILED] %1").arg(message));
        }
    }
    if (isVisible()) {
        if (success) {
            QMessageBox::information(this, "Upload Complete", message);
        } else {
            QMessageBox::critical(this, "Upload Error", message);
        }
    }
}

void LogicElementsUI::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (!m_currentScene) return;

    for (QGraphicsItem* item : m_currentScene->items()) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        if (!node) continue;
        QString type = node->nodeType().toUpper();

        if (type == "INPUT" || type == "DIGITALINPUT") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("I", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Input ", Qt::CaseInsensitive)) {
                idx = addr.mid(6).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("DIN", Qt::CaseInsensitive)) {
                idx = addr.mid(3).toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < din.size()) {
                    bool active = (din.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* outPin = node->getPinByName("Out", PinType::Output);
                    if (outPin) outPin->setSignalActive(active);
                }
            }
        } else if (type == "OUTPUT" || type == "DIGITALOUTPUT") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("Q", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Output ", Qt::CaseInsensitive)) {
                idx = addr.mid(7).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("DOUT", Qt::CaseInsensitive)) {
                idx = addr.mid(4).toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < dout.size()) {
                    bool active = (dout.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* inPin = node->getPinByName("In", PinType::Input);
                    if (inPin) inPin->setSignalActive(active);
                }
            }
        } else if (type == "BOOLREGISTER") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("M", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Bool Reg ", Qt::CaseInsensitive)) {
                idx = addr.mid(9).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("BOOL", Qt::CaseInsensitive)) {
                idx = addr.mid(4).toInt();
            } else if (!addr.isEmpty() && addr[0].isDigit()) {
                idx = addr.toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < boolRegs.size()) {
                    bool active = (boolRegs.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* outPin = node->getPinByName("Out", PinType::Output);
                    if (outPin) outPin->setSignalActive(active);
                }
            }
        }
    }
}

void LogicElementsUI::onCliOutputReceived(const QString& text)
{
    if (m_terminalOutput) {
        if (text == "\b") {
            QTextCursor cur = m_terminalOutput->textCursor();
            cur.deletePreviousChar();
            m_terminalOutput->setTextCursor(cur);
        } else {
            m_terminalOutput->moveCursor(QTextCursor::End);
            m_terminalOutput->insertPlainText(text);
            m_terminalOutput->ensureCursorVisible();
        }
    }
}

void LogicElementsUI::syncCircuitUsage()
{
    if (!m_boardPanel) return;

    int dinCount = 0, doutCount = 0, boolRegs = 0, floats = 0, timers = 0, counters = 0;
    int ainCount = 0, intRegs = 0, complexRegs = 0, dspCount = 0;
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = false;

    for (int i = 0; i < m_tabWidget->count(); ++i) {
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(m_tabWidget->widget(i));
        if (!view || !view->scene()) continue;

        for (QGraphicsItem* item : view->scene()->items()) {
            NodeBase* n = dynamic_cast<NodeBase*>(item);
            if (!n) continue;
            QString t = n->nodeType().toUpper();
            if (t == "INPUT" || t == "DIGITALINPUT") dinCount++;
            else if (t == "OUTPUT" || t == "DIGITALOUTPUT") doutCount++;
            else if (t == "AIN" || t == "ANALOGINPUT") ainCount++;
            else if (t == "AOUT" || t == "ANALOGOUTPUT") { /* Analog Output */ }
            else if (t == "BOOLREGISTER" || t == "BOOL_REGISTER") boolRegs++;
            else if (t == "FLOATREGISTER" || t == "FLOAT_REGISTER") floats++;
            else if (t == "INTREGISTER" || t == "INTEGERREGISTER" || t == "INT_REGISTER") intRegs++;
            else if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER") { complexRegs++; usesComplex = true; }
            else if (t == "TON" || t == "TOF" || t == "TP") timers++;
            else if (t == "CTU" || t == "CTD" || t == "CTUD") counters++;

            if (t == "PID" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") usesProt = true;
            if (t == "I2C" || t == "SPI") usesBus = true;
            if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
                usesDsp = true;
                dspCount++;
            }
            if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER" || t == "RECT2POLAR" || t == "POLAR2RECT" || t == "PHASOR_SHIFT" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") {
                usesComplex = true;
            }
        }
    }

    int estArena = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(dinCount),
        static_cast<quint16>(doutCount),
        static_cast<quint16>(boolRegs),
        static_cast<quint16>(floats),
        static_cast<quint16>(intRegs),
        static_cast<quint16>(complexRegs),
        static_cast<quint16>(ainCount)
    );
    int estStateImg = timers * 16 + counters * 8 + dspCount * 24;
    int estWorkspace = estArena + estStateImg;

    int estBytes = static_cast<int>(sizeof(LogicElements::BinaryHeader)) + (dinCount + doutCount + boolRegs + floats + intRegs + complexRegs + timers + counters + dspCount) * static_cast<int>(sizeof(LogicElements::BinaryInstruction));
    int nvramBytes = m_projectModel ? static_cast<int>(m_projectModel->calculateTotalNvramBytes()) : 0;

    m_boardPanel->updateUsage(dinCount, doutCount, boolRegs, floats, timers, counters, estBytes,
                              usesProt, usesBus, ainCount,
                              intRegs, complexRegs, estWorkspace,
                              usesDsp, dspCount, usesComplex, nvramBytes);
    updateAllModuleEditorOverlays();
}

void LogicElementsUI::syncProjectModelFromScenes()
{
    if (!m_projectModel) return;

    QStringList openTabNames;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QString sheetName = m_tabWidget->tabText(i);
        openTabNames.append(sheetName);

        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(m_tabWidget->widget(i));
        if (!view || !view->scene()) continue;
        NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(view->scene());
        if (!scene) continue;

        NodeGraph* graph = m_projectModel->getGraph(sheetName);
        if (!graph) {
            graph = new NodeGraph(sheetName, m_projectModel);
            m_projectModel->addGraph(graph);
        }

        // Collect all nodes and connections from this scene efficiently
        QList<NodeBase*> sceneNodes;
        QSet<NodeBase*> nodeSet;
        QList<NodeConnection*> sceneConns;
        QSet<NodeConnection*> connSet;

        if (scene->connectionManager()) {
            sceneConns = scene->connectionManager()->getConnections();
            for (NodeConnection* c : sceneConns) {
                connSet.insert(c);
            }
        }

        const auto sceneItems = scene->items();
        sceneNodes.reserve(sceneItems.size());
        for (QGraphicsItem* item : sceneItems) {
            if (auto* n = dynamic_cast<NodeBase*>(item)) {
                if (!nodeSet.contains(n)) {
                    nodeSet.insert(n);
                    sceneNodes.append(n);
                }
            } else if (auto* c = dynamic_cast<NodeConnection*>(item)) {
                if (!connSet.contains(c)) {
                    connSet.insert(c);
                    sceneConns.append(c);
                }
            }
        }

        graph->setNodes(sceneNodes);
        graph->setConnections(sceneConns);
    }

    // Remove any graphs from project model that no longer correspond to an open tab
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!openTabNames.contains(g->name())) {
            m_projectModel->removeGraph(g);
        }
    }
}

void LogicElementsUI::exportConfiguration()
{
    syncProjectModelFromScenes();
    QString initialPath = QDir(getLastSaveLocation()).filePath("circuit.json");
    QString fileName = QFileDialog::getSaveFileName(this, "Export LogicElements Circuit JSON", initialPath, "JSON (*.json)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        if (m_serializer->exportLogicElementsJson(m_projectModel, m_boardPanel->currentProfile(), fileName)) {
            m_consolePanel->logInfo(QString("Successfully exported circuit JSON: %1").arg(fileName));
        } else {
            m_consolePanel->logError("Failed to export circuit JSON.");
        }
    }
}

void LogicElementsUI::exportCHeader()
{
    syncProjectModelFromScenes();
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        compileCircuit();
    }
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        return;
    }
    QString initialPath = QDir(getLastSaveLocation()).filePath("le_program.h");
    QString fileName = QFileDialog::getSaveFileName(this, "Export C Embedded Header", initialPath, "C Headers (*.h)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        QFile f(fileName);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(m_latestCHeader.toUtf8());
            f.close();
            m_consolePanel->logInfo(QString("Exported C embedded program header: %1").arg(fileName));
        }
    }
}

void LogicElementsUI::exportDisassembly()
{
    if (m_latestBinary.isEmpty()) {
        compileCircuit();
    }
    if (m_latestBinary.isEmpty()) {
        return;
    }
    QString initialPath = QDir(getLastSaveLocation()).filePath("disassembly.txt");
    QString fileName = QFileDialog::getSaveFileName(this, "Export Disassembly Listing", initialPath, "Text Files (*.txt)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        QFile f(fileName);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(m_disasmText->toPlainText().toUtf8());
            f.close();
            m_consolePanel->logInfo(QString("Exported disassembly listing: %1").arg(fileName));
        }
    }
}

void LogicElementsUI::importBinaryProgram(const QString& filePath)
{
    QString selectedPath = filePath;
    if (selectedPath.isEmpty()) {
        QString initialDir = getLastOpenLocation();
        selectedPath = QFileDialog::getOpenFileName(this, "Import Compiled LogicElements Binary (.lebin)", initialDir, "LogicElements Binary (*.lebin);;All Files (*.*)");
    }
    if (selectedPath.isEmpty()) return;
    setLastOpenLocation(selectedPath);

    QFile file(selectedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Failed to open binary file: %1").arg(selectedPath));
        }
        QMessageBox::warning(this, "Import Failed", QString("Could not open binary file:\n%1").arg(selectedPath));
        return;
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.size() < static_cast<int>(sizeof(LogicElements::BinaryHeader))) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary file: size (%1 bytes) is smaller than header (%2 bytes)")
                                     .arg(data.size()).arg(sizeof(LogicElements::BinaryHeader)));
        }
        QMessageBox::warning(this, "Invalid Binary", "File is smaller than LogicElements binary header.");
        return;
    }

    const auto* hdr = reinterpret_cast<const LogicElements::BinaryHeader*>(data.constData());
    if (hdr->magic != LogicElements::BIN_MAGIC) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary magic: 0x%1 (expected 0x%2)")
                                     .arg(hdr->magic, 8, 16, QChar('0'))
                                     .arg(LogicElements::BIN_MAGIC, 8, 16, QChar('0')));
        }
        QMessageBox::warning(this, "Invalid Binary", "File does not contain valid LogicElements binary magic (LEB1).");
        return;
    }

    m_latestBinary = data;

    // Disassemble program into disassembly dock
    QString disasm = CircuitCompiler::disassemble(data, hdr->bool_reg_count, hdr->float_reg_count, hdr->int_reg_count);
    if (m_disasmText) {
        m_disasmText->setPlainText(disasm);
    }
    if (m_disasmDock) {
        m_disasmDock->show();
        m_disasmDock->raise();
    }

    // Update board panel usage bars with accurate metrics from the binary header
    if (m_boardPanel) {
        int dinCount = hdr->digital_in_count;
        int doutCount = hdr->digital_out_count;
        int ainCount = hdr->analog_in_count;
        int boolCount = hdr->bool_reg_count;
        int floatCount = hdr->float_reg_count;
        int intCount = hdr->int_reg_count;
        int cmplxCount = hdr->complex_reg_count;
        int timerCount = 0; // State groups hold timers/counters
        int counterCount = 0;
        int bytecodeBytes = data.size();

        int regArena = LogicElements::calculateRegisterArenaBytes(dinCount, doutCount, boolCount, floatCount, intCount, cmplxCount, ainCount);
        int totalWorkspace = regArena + hdr->state_img_len;

        m_boardPanel->updateUsage(dinCount, doutCount, boolCount, floatCount, timerCount, counterCount,
                                  bytecodeBytes, false, false, ainCount, intCount, cmplxCount,
                                  totalWorkspace, false, 0, (cmplxCount > 0), 0);
    }

    QString infoMsg = QString("Imported binary program '%1' (%2, %3 instructions, CRC32: 0x%4)")
                      .arg(QFileInfo(selectedPath).fileName())
                      .arg(LogicElements::formatBytes(data.size()))
                      .arg(hdr->instruction_count)
                      .arg(hdr->crc32, 8, 16, QChar('0')).toUpper();

    if (m_consolePanel) {
        m_consolePanel->logInfo(infoMsg);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(infoMsg);
    }
}

void LogicElementsUI::newProject()
{
    if (!maybeSave()) {
        return;
    }

    m_propertiesPanel->clearNode();
    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }
    VariableManager::instance()->clearVariables();
    if (m_variablePanel) {
        m_variablePanel->refreshVariables();
    }
    if (m_disasmText) {
        m_disasmText->clear();
    }
    if (m_consolePanel) {
        m_consolePanel->clear();
    }
    m_projectModel->newProject();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }
    createNewGraph();
    m_projectModel->setModified(false);
    if (m_undoStack) {
        m_undoStack->clear();
    }
    m_pendingUndoPreState = QJsonObject();
    updateWindowTitle();
    syncCircuitUsage();
    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
    m_consolePanel->logInfo("New project created.");
}

void LogicElementsUI::openProject()
{
    if (!maybeSave()) {
        return;
    }

    QString initialDir = getLastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this, "Open Project", initialDir, "Logic Elements Project (*.lep *.json)");
    if (!fileName.isEmpty()) {
        setLastOpenLocation(fileName);
        openProjectFile(fileName);
    }
}

bool LogicElementsUI::openProjectFile(const QString& fileName)
{
    if (fileName.isEmpty()) return false;
    if (!QFile::exists(fileName)) {
        m_consolePanel->logError(QString("Project file does not exist: %1").arg(fileName));
        return false;
    }
    setLastOpenLocation(fileName);

    m_propertiesPanel->clearNode();

    // Delete existing tab widgets and scenes cleanly
    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }

    // Clear existing graphs and variables so old ones don't remain
    m_projectModel->clearProject();
    VariableManager::instance()->clearVariables();
    if (m_disasmText) {
        m_disasmText->clear();
    }

    if (m_serializer->loadProjectFromFile(m_projectModel, fileName)) {
        m_consolePanel->logInfo(QString("Project opened: %1").arg(fileName));
        m_projectModel->setProjectFilePath(fileName);
        m_projectModel->setNewProject(false);
        m_projectModel->setModified(false);

        for (NodeGraph* g : m_projectModel->graphs()) {
            NodeGraphicsScene* scene = new NodeGraphicsScene(this);
            scene->setProjectModel(m_projectModel);
            scene->setGridVisible(m_toggleGridAction->isChecked());
            scene->setSnapToGrid(m_toggleSnapAction->isChecked());
            scene->setOverlayMode(m_currentOverlayMode);
            connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
            NodeGraphicsView* view = new NodeGraphicsView(scene, this);
            setupViewSignals(view);

            for (NodeBase* n : g->nodes()) {
                scene->addNode(n);
                if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                    setupModuleNodeConnections(mod);
                }
            }
            for (NodeConnection* c : g->connections()) {
                scene->addConnection(c);
                c->updatePath();
            }

            connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
                createNodeAtPosition(nodeType, position);
            });
            connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
                m_propertiesPanel->setNode(node);
                if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
            });
            connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
            connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    openModuleEditor(mod->definition(), mod);
                }
            });
            connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, g](NodeBase* node) {
                if (g) {
                    g->removeNode(node);
                }
                syncCircuitUsage();
            });
            connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, g](NodeConnection* connection) {
                if (g) {
                    g->addConnection(connection);
                }
            });
            connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, g](NodeConnection* connection) {
                if (g) {
                    g->removeConnection(connection);
                }
            });
            connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
            connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, g](const QList<NodeBase*>& pasted) {
                for (NodeBase* node : pasted) {
                    if (g) {
                        g->addNode(node);
                    }
                    if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                        setupModuleNodeConnections(mod);
                    }
                }
                syncCircuitUsage();
            });
            connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
            connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

            view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(g)));
            m_tabWidget->addTab(view, g->name());
        }

        if (m_tabWidget->count() > 0) {
            m_tabWidget->setCurrentIndex(0);
            m_currentView = qobject_cast<NodeGraphicsView*>(m_tabWidget->currentWidget());
            m_currentScene = m_currentView ? qobject_cast<NodeGraphicsScene*>(m_currentView->scene()) : nullptr;
            if (m_nodePalettePanel) {
                m_nodePalettePanel->setScene(m_currentScene);
            }
            m_projectModel->setCurrentGraph(m_projectModel->graphs().first());
        } else {
            createNewGraph();
        }
        updateAddTabButtonPosition();

        if (m_undoStack) {
            m_undoStack->clear();
        }
        m_pendingUndoPreState = QJsonObject();

        // Restore board profile (prefer embedded profile, fallback to user configs or built-ins)
        BoardProfile prof = m_projectModel->boardProfile();
        QString boardName = prof.name().trimmed().isEmpty() ? m_projectModel->targetDevice().trimmed() : prof.name().trimmed();
        if (!boardName.isEmpty()) {
            BoardProfile canonicalProf;
            bool foundCanonical = false;
            auto userConfigs = BoardProfile::loadUserConfigs();
            if (userConfigs.contains(boardName)) {
                canonicalProf = userConfigs[boardName];
                foundCanonical = true;
            } else {
                for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
                    if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                        it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                        canonicalProf = it.value();
                        foundCanonical = true;
                        break;
                    }
                }
            }

            if (!foundCanonical) {
                auto builtins = BoardProfile::builtinProfiles();
                if (builtins.contains(boardName)) {
                    canonicalProf = builtins[boardName];
                    foundCanonical = true;
                } else {
                    for (auto it = builtins.begin(); it != builtins.end(); ++it) {
                        if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                            it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                            canonicalProf = it.value();
                            foundCanonical = true;
                            break;
                        }
                    }
                }
            }

            if (foundCanonical) {
                if (prof.name().trimmed().isEmpty()) {
                    prof = canonicalProf;
                } else {
                    // Merge any custom nodes from canonical profile that are not yet in prof
                    for (const auto& def : canonicalProf.customNodes()) {
                        if (!prof.hasCustomNode(def.typeId)) {
                            prof.addCustomNode(def);
                        }
                    }
                }
            }
        }
        if (prof.name().trimmed().isEmpty()) {
            prof = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile::createDefaultSTM32();
        }

        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            prof.setPinAlias(it.key(), it.value());
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            prof.setPinDebounce(it.key(), it.value());
        }

        m_projectModel->setBoardProfile(prof);
        m_boardPanel->setProfile(prof);
        m_propertiesPanel->setBoardProfile(prof);
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(prof);
        }
        syncCustomNodesFromProfile(prof);
        synchronizeAllNodeAliases(prof);

        updateWindowTitle();
        syncCircuitUsage();
        addRecentProject(fileName);
        if (m_serViewer) m_serViewer->setProjectModel(m_projectModel);
        if (m_eventViewer) m_eventViewer->setProjectModel(m_projectModel);
        if (m_variablePanel) m_variablePanel->refreshVariables();
        return true;
    } else {
        m_consolePanel->logError(QString("Failed to open project: %1").arg(fileName));
        createNewGraph();
        if (m_variablePanel) m_variablePanel->refreshVariables();
        return false;
    }
}

QStringList LogicElementsUI::recentProjects() const
{
    QSettings settings("LogicElements", "LogicElementsUI");
    return settings.value("recentProjects").toStringList();
}

void LogicElementsUI::addRecentProject(const QString& filePath)
{
    if (filePath.trimmed().isEmpty()) return;
    QString cleanPath = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();
    files.removeAll(cleanPath);
    files.prepend(cleanPath);
    while (files.size() > MAX_RECENT_PROJECTS) {
        files.removeLast();
    }
    settings.setValue("recentProjects", files);
    settings.setValue("lastProject", cleanPath);

    updateRecentProjectsMenu();
}

void LogicElementsUI::clearRecentProjects()
{
    QSettings settings("LogicElements", "LogicElementsUI");
    settings.remove("recentProjects");
    settings.remove("lastProject");
    updateRecentProjectsMenu();
}

void LogicElementsUI::updateRecentProjectsMenu()
{
    if (!m_recentProjectsMenu) return;
    m_recentProjectsMenu->clear();

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();

    if (files.isEmpty()) {
        QAction* emptyAction = m_recentProjectsMenu->addAction("No Recent Projects");
        emptyAction->setEnabled(false);
        return;
    }

    for (int i = 0; i < files.size(); ++i) {
        const QString& path = files.at(i);
        QString fileName = QFileInfo(path).fileName();
        QString actionText = QString("&%1. %2").arg(i + 1).arg(fileName);
        QAction* action = m_recentProjectsMenu->addAction(actionText);
        action->setToolTip(path);
        action->setStatusTip(path);
        connect(action, &QAction::triggered, this, [this, path]() {
            openProjectFile(path);
        });
    }

    m_recentProjectsMenu->addSeparator();
    QAction* clearAction = m_recentProjectsMenu->addAction("Clear Recent Projects");
    connect(clearAction, &QAction::triggered, this, &LogicElementsUI::clearRecentProjects);
}

void LogicElementsUI::saveWindowStateAndGeometry()
{
    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsUI");

    QByteArray geom = saveGeometry();
    QByteArray state = saveState();

    iniSettings.setValue("geometry", geom);
    iniSettings.setValue("windowState", state);
    regSettings.setValue("geometry", geom);
    regSettings.setValue("windowState", state);

    if (!isMinimized()) {
        iniSettings.setValue("windowPos", pos());
        iniSettings.setValue("windowSize", size());
        regSettings.setValue("windowPos", pos());
        regSettings.setValue("windowSize", size());
    }
    iniSettings.setValue("isMaximized", isMaximized());
    regSettings.setValue("isMaximized", isMaximized());
    iniSettings.sync();
}

void LogicElementsUI::restoreWindowStateAndGeometry()
{
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (isTestRun) {
        resize(1400, 900);
        return;
    }

    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsUI");

    QByteArray geom = iniSettings.value("geometry").toByteArray();
    if (geom.isEmpty()) {
        geom = regSettings.value("geometry").toByteArray();
    }
    if (!geom.isEmpty()) {
        restoreGeometry(geom);
    } else {
        QVariant sizeVal = iniSettings.contains("windowSize") ? iniSettings.value("windowSize") : regSettings.value("windowSize");
        if (sizeVal.isValid()) {
            resize(sizeVal.toSize());
        } else {
            resize(1400, 900);
        }
        QVariant posVal = iniSettings.contains("windowPos") ? iniSettings.value("windowPos") : regSettings.value("windowPos");
        if (posVal.isValid()) {
            move(posVal.toPoint());
        }
        bool isMax = iniSettings.contains("isMaximized") ? iniSettings.value("isMaximized").toBool() : regSettings.value("isMaximized", false).toBool();
        if (isMax) {
            showMaximized();
        }
    }
    QByteArray state = iniSettings.value("windowState").toByteArray();
    if (state.isEmpty()) {
        state = regSettings.value("windowState").toByteArray();
    }
    if (!state.isEmpty()) {
        restoreState(state);
    }
}

bool LogicElementsUI::saveProject()
{
    syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }
    if (m_projectModel->isNewProject()) {
        return saveProjectAs();
    }
    bool success = m_serializer->saveProjectToFile(m_projectModel, m_projectModel->projectFilePath());
    if (success) {
        m_projectModel->setModified(false);
        setLastSaveLocation(m_projectModel->projectFilePath());
        m_consolePanel->logInfo(QString("Project saved: %1").arg(m_projectModel->projectFilePath()));
        addRecentProject(m_projectModel->projectFilePath());
    }
    return success;
}

bool LogicElementsUI::saveProjectAs()
{
    syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }

    QString defaultFileName = "project.lep";
    if (m_projectModel && !m_projectModel->projectFilePath().isEmpty()) {
        defaultFileName = QFileInfo(m_projectModel->projectFilePath()).fileName();
    }
    QString saveDir = getLastSaveLocation();
    QString initialPath = QDir(saveDir).filePath(defaultFileName);

    QString fileName = QFileDialog::getSaveFileName(this, "Save Project As", initialPath, "Logic Elements Project (*.lep)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        if (m_serializer->saveProjectToFile(m_projectModel, fileName)) {
            m_projectModel->setProjectFilePath(fileName);
            m_projectModel->setNewProject(false);
            m_projectModel->setModified(false);
            updateWindowTitle();
            m_consolePanel->logInfo(QString("Project saved: %1").arg(fileName));
            addRecentProject(fileName);
            return true;
        }
    }
    return false;
}

void LogicElementsUI::openProjectSettings()
{
    syncProjectModelFromScenes();
    ProjectSettingsDialog dlg(m_projectModel, m_boardPanel->currentProfile(), this);
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, &LogicElementsUI::onQueryBoardClicked);
    if (dlg.exec() == QDialog::Accepted) {
        if (!dlg.projectName().isEmpty()) {
            m_projectModel->setProjectName(dlg.projectName());
            updateWindowTitle();
        }
        if (!dlg.projectVersion().isEmpty()) {
            m_projectModel->setProjectVersion(dlg.projectVersion());
        }
        ProjectInfo pInfo = m_projectModel->projectInfo();
        pInfo.description = dlg.projectDescription();
        m_projectModel->setProjectInfo(pInfo);

        BoardProfile chosen = dlg.selectedProfile();
        m_projectModel->setTargetDevice(chosen.name());

        // Extract circuit designer aliases and debounces into ProjectModel
        QMap<QString, QString> aliases;
        QMap<QString, int> debounces;
        for (const auto& p : chosen.inputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
            debounces[normKey] = p.debounceMs;
        }
        for (const auto& p : chosen.outputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogOutputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        m_projectModel->setPinAliases(aliases);
        m_projectModel->setPinDebounceOverrides(debounces);
        m_projectModel->setBoardProfile(chosen);
        m_projectModel->setModified(true);

        m_boardPanel->setProfile(chosen);
        m_propertiesPanel->setBoardProfile(chosen);
        if (m_projectModel) {
            m_propertiesPanel->setScanRateHz(m_projectModel->scanRateHz());
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(chosen);
        }
        syncCustomNodesFromProfile(chosen);
        synchronizeAllNodeAliases(chosen);
        for (auto* view : allGraphicsViews()) {
            if (view->scene()) view->scene()->update();
            if (view->viewport()) view->viewport()->update();
        }
        m_propertiesPanel->updateProperties();

        if (m_variablePanel) {
            m_variablePanel->refreshVariables();
        }

        m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(chosen.name(), m_comms->isConnected() ? "Connected" : "Disconnected"));
        syncCircuitUsage();
        m_consolePanel->logInfo(QString("Updated target board profile to: %1").arg(chosen.name()));
    }
}

void LogicElementsUI::openApplicationOptions(int initialTabIndex)
{
    ApplicationOptionsDialog dlg(this);
    if (initialTabIndex >= 0 && dlg.tabWidget() && initialTabIndex < dlg.tabWidget()->count()) {
        dlg.tabWidget()->setCurrentIndex(initialTabIndex);
    }
    connect(&dlg, &ApplicationOptionsDialog::optionsApplied, this, [this]() {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_undoStack->clear();
            m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
        }
        if (m_consolePanel) {
            m_consolePanel->logInfo("Application options updated.");
        }
    });
    if (dlg.exec() == QDialog::Accepted) {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_undoStack->clear();
            m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
        }
    }
}

void LogicElementsUI::setupViewSignals(NodeGraphicsView* view)
{
    if (!view) return;
    connect(view, &NodeGraphicsView::lowFpsDetected, this, &LogicElementsUI::onLowFpsDetected);
    view->setHardwareAcceleration(AppSettings::hardwareAccelerationEnabled(), AppSettings::msaaSamples());
    if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
        sc->setGridStyle(AppSettings::gridStyle());
        sc->setGridSize(AppSettings::gridStepSize());
        sc->setGridVisible(m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid());
        disconnect(sc, &NodeGraphicsScene::createRegionRequested, this, nullptr);
        connect(sc, &NodeGraphicsScene::createRegionRequested, this, [this](const QPointF& fallbackPos) {
            createRegionFromSelection(fallbackPos);
        });
    }
}

void LogicElementsUI::onLowFpsDetected(double fps)
{
    // Strictly only when hardware acceleration is disabled
    if (AppSettings::hardwareAccelerationEnabled() || AppSettings::suppressLowFpsPrompt() || !AppSettings::lowFpsPromptEnabled()) {
        return;
    }

    if (m_performanceBanner) {
        m_performanceBanner->showBanner(fps);
    }
}

QList<NodeGraphicsView*> LogicElementsUI::allGraphicsViews() const
{
    QList<NodeGraphicsView*> views;
    if (!m_tabWidget) return views;
    for (int t = 0; t < m_tabWidget->count(); ++t) {
        QWidget* w = m_tabWidget->widget(t);
        if (auto* v = qobject_cast<NodeGraphicsView*>(w)) {
            if (!views.contains(v)) views.append(v);
        } else if (w) {
            for (auto* childView : w->findChildren<NodeGraphicsView*>()) {
                if (childView && !views.contains(childView)) {
                    views.append(childView);
                }
            }
        }
    }
    return views;
}

void LogicElementsUI::applyHardwareAccelerationToAllViews()
{
    bool enabled = AppSettings::hardwareAccelerationEnabled();
    int msaa = AppSettings::msaaSamples();
    if (enabled && m_performanceBanner) {
        m_performanceBanner->hideBanner();
    }
    for (auto* v : allGraphicsViews()) {
        v->setHardwareAcceleration(enabled, msaa);
    }
}

void LogicElementsUI::setGridStyle(AppSettings::GridStyle style)
{
    AppSettings::setGridStyle(style);
    applyGridSettingsToAllViews();
    if (m_gridLinesAction) m_gridLinesAction->setChecked(style == AppSettings::GridStyle::Lines);
    if (m_gridPointsAction) m_gridPointsAction->setChecked(style == AppSettings::GridStyle::Points);
    if (m_gridBothAction) m_gridBothAction->setChecked(style == AppSettings::GridStyle::LinesAndPoints);
}

void LogicElementsUI::applyGridSettingsToAllViews()
{
    AppSettings::GridStyle style = AppSettings::gridStyle();
    int step = AppSettings::gridStepSize();
    bool show = m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid();

    auto updateScene = [style, step, show](NodeGraphicsScene* sc) {
        if (!sc) return;
        sc->setGridStyle(style);
        sc->setGridSize(step);
        sc->setGridVisible(show);
    };

    if (m_currentScene) {
        updateScene(m_currentScene);
    }
    for (auto* v : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
            updateScene(sc);
        }
    }
}

void LogicElementsUI::setupAutosaveTimer()
{
    if (!m_autosaveTimer) {
        m_autosaveTimer = new QTimer(this);
        connect(m_autosaveTimer, &QTimer::timeout, this, &LogicElementsUI::performAutosave);
    }
    if (AppSettings::autosaveEnabled()) {
        int intervalMs = AppSettings::autosaveIntervalMinutes() * 60 * 1000;
        m_autosaveTimer->start(intervalMs);
    } else {
        m_autosaveTimer->stop();
    }
}

void LogicElementsUI::performAutosave()
{
    if (!AppSettings::autosaveEnabled()) return;
    if (!m_projectModel) return;

    // Check if there is any content to autosave
    bool hasNodes = false;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (g && !g->nodes().isEmpty()) {
            hasNodes = true;
            break;
        }
    }
    if (!hasNodes) {
        for (ModuleDefinition* m : m_projectModel->modules()) {
            if (m && m->graph() && !m->graph()->nodes().isEmpty()) {
                hasNodes = true;
                break;
            }
        }
    }
    if (!hasNodes) return;

    QString projName = m_projectModel->projectName().trimmed();
    if (projName.isEmpty()) {
        projName = "Untitled";
    }
    static const QRegularExpression invalidChars(R"([<>:"/\\|?*])");
    projName.replace(invalidChars, "_");

    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString fileName = QString("%1_autosave_%2.leproj").arg(projName, timestamp);
    QString autosavesDir = AppSettings::autosavesDirectory();
    QString fullPath = QDir(autosavesDir).filePath(fileName);

    if (m_serializer && m_serializer->saveProjectToFile(m_projectModel, fullPath)) {
        int pruned = AppSettings::pruneAutosaves();
        if (m_consolePanel) {
            QString msg = QString("Autosaved project to %1").arg(fileName);
            if (pruned > 0) {
                msg += QString(" (purged %1 older autosave(s))").arg(pruned);
            }
            m_consolePanel->logInfo(msg);
        }
    }
}

class ProjectSnapshotCommand : public QUndoCommand
{
public:
    ProjectSnapshotCommand(LogicElementsUI* ui,
                           const QJsonObject& beforeState,
                           const QJsonObject& afterState,
                           const QString& actionText,
                           QUndoCommand* parent = nullptr)
        : QUndoCommand(actionText, parent)
        , m_ui(ui)
        , m_beforeState(beforeState)
        , m_afterState(afterState)
        , m_isFirstRedo(true)
    {
    }

    void undo() override
    {
        if (m_ui) {
            m_ui->restoreProjectSnapshot(m_beforeState);
        }
    }

    void redo() override
    {
        if (m_isFirstRedo) {
            m_isFirstRedo = false;
            return;
        }
        if (m_ui) {
            m_ui->restoreProjectSnapshot(m_afterState);
        }
    }

private:
    LogicElementsUI* m_ui;
    QJsonObject m_beforeState;
    QJsonObject m_afterState;
    bool m_isFirstRedo;
};

QJsonObject LogicElementsUI::captureProjectSnapshot()
{
    syncProjectModelFromScenes();
    if (!m_projectModel || !m_serializer) return QJsonObject();
    QJsonObject snapshot = m_serializer->serializeProject(m_projectModel).object();
    if (m_tabWidget) {
        snapshot["__activeTabIndex"] = m_tabWidget->currentIndex();
        snapshot["__activeTabName"] = m_tabWidget->tabText(m_tabWidget->currentIndex());
    }
    return snapshot;
}

void LogicElementsUI::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (snapshot.isEmpty() || !m_projectModel || !m_serializer) return;

    m_isRestoringUndo = true;
    m_pendingUndoPreState = QJsonObject();

    if (m_propertiesPanel) {
        m_propertiesPanel->clearNode();
    }

    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }

    m_projectModel->clearProject();

    QJsonObject cleanSnapshot = snapshot;
    int targetTabIndex = cleanSnapshot.value("__activeTabIndex").toInt(0);
    QString targetTabName = cleanSnapshot.value("__activeTabName").toString();
    cleanSnapshot.remove("__activeTabIndex");
    cleanSnapshot.remove("__activeTabName");

    m_serializer->deserializeProject(m_projectModel, QJsonDocument(cleanSnapshot));

    for (NodeGraph* g : m_projectModel->graphs()) {
        NodeGraphicsScene* scene = new NodeGraphicsScene(this);
        scene->setProjectModel(m_projectModel);
        scene->setGridVisible(m_toggleGridAction->isChecked());
        scene->setSnapToGrid(m_toggleSnapAction->isChecked());
        scene->setOverlayMode(m_currentOverlayMode);
        connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
        NodeGraphicsView* view = new NodeGraphicsView(scene, this);
        setupViewSignals(view);

        for (NodeBase* n : g->nodes()) {
            scene->addNode(n);
            if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                setupModuleNodeConnections(mod);
            }
        }
        for (NodeConnection* c : g->connections()) {
            scene->addConnection(c);
            c->updatePath();
        }

        connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
            createNodeAtPosition(nodeType, position);
        });
        connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
            m_propertiesPanel->setNode(node);
            if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        });
        connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
        connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                openModuleEditor(mod->definition(), mod);
            }
        });
        connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, g](NodeBase* node) {
            if (g) {
                g->removeNode(node);
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, g](NodeConnection* connection) {
            if (g) {
                g->addConnection(connection);
            }
        });
        connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, g](NodeConnection* connection) {
            if (g) {
                g->removeConnection(connection);
            }
        });
        connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
        connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, g](const QList<NodeBase*>& pasted) {
            for (NodeBase* node : pasted) {
                if (g) {
                    g->addNode(node);
                }
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    setupModuleNodeConnections(mod);
                }
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
        connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

        view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(g)));
        m_tabWidget->addTab(view, g->name());
    }

    if (m_tabWidget->count() > 0) {
        int restoredIdx = 0;
        if (!targetTabName.isEmpty()) {
            for (int i = 0; i < m_tabWidget->count(); ++i) {
                if (m_tabWidget->tabText(i) == targetTabName) {
                    restoredIdx = i;
                    break;
                }
            }
        } else if (targetTabIndex >= 0 && targetTabIndex < m_tabWidget->count()) {
            restoredIdx = targetTabIndex;
        }
        m_tabWidget->setCurrentIndex(restoredIdx);
        m_currentView = qobject_cast<NodeGraphicsView*>(m_tabWidget->currentWidget());
        m_currentScene = m_currentView ? qobject_cast<NodeGraphicsScene*>(m_currentView->scene()) : nullptr;
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setScene(m_currentScene);
        }
        if (m_projectModel->graphs().size() > restoredIdx) {
            m_projectModel->setCurrentGraph(m_projectModel->graphs().at(restoredIdx));
        }
    } else {
        createNewGraph();
    }
    updateAddTabButtonPosition();

    if (m_variablePanel) {
        m_variablePanel->refreshVariables();
    }
    if (m_projectTreePanel) {
        m_projectTreePanel->refreshTree();
    }
    syncCircuitUsage();
    m_projectModel->setModified(true);
    updateWindowTitle();

    m_isRestoringUndo = false;
}

void LogicElementsUI::recordUndoPreState()
{
    if (m_isRestoringUndo) return;
    if (m_pendingUndoPreState.isEmpty()) {
        m_pendingUndoPreState = captureProjectSnapshot();
    }
}

void LogicElementsUI::commitUndoPostState(const QString& actionName)
{
    if (m_isRestoringUndo || m_pendingUndoPreState.isEmpty()) return;
    QJsonObject postState = captureProjectSnapshot();
    if (postState != m_pendingUndoPreState && !actionName.isEmpty() && m_undoStack) {
        m_undoStack->push(new ProjectSnapshotCommand(this, m_pendingUndoPreState, postState, actionName));
    }
    m_pendingUndoPreState = QJsonObject();
}

void LogicElementsUI::undo()
{
    if (m_undoStack && m_undoStack->canUndo()) {
        m_undoStack->undo();
    }
}

void LogicElementsUI::redo()
{
    if (m_undoStack && m_undoStack->canRedo()) {
        m_undoStack->redo();
    }
}
void LogicElementsUI::zoomIn() { if (m_currentView) m_currentView->scale(1.2, 1.2); }
void LogicElementsUI::zoomOut() { if (m_currentView) m_currentView->scale(1.0 / 1.2, 1.0 / 1.2); }
void LogicElementsUI::zoomFit() { if (m_currentView && m_currentScene) m_currentView->fitInView(m_currentScene->itemsBoundingRect(), Qt::KeepAspectRatio); }

void LogicElementsUI::toggleGrid()
{
    bool visible = m_toggleGridAction->isChecked();
    for (auto* v : allGraphicsViews()) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setGridVisible(visible);
            }
        }
    }
}

void LogicElementsUI::toggleSnapToGrid()
{
    bool snap = m_toggleSnapAction->isChecked();
    for (auto* v : allGraphicsViews()) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setSnapToGrid(snap);
            }
        }
    }
}

void LogicElementsUI::alignLeft()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
}

void LogicElementsUI::alignRight()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Right);
}

void LogicElementsUI::alignTop()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
}

void LogicElementsUI::alignBottom()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Bottom);
}

void LogicElementsUI::alignCenterH()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterHorizontal);
}

void LogicElementsUI::alignCenterV()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterVertical);
}

void LogicElementsUI::distributeH()
{
    if (m_currentScene) m_currentScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
}

void LogicElementsUI::distributeV()
{
    if (m_currentScene) m_currentScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
}

void LogicElementsUI::snapSelectedToGrid()
{
    if (m_currentScene) m_currentScene->snapSelectedNodesToGrid();
}

void LogicElementsUI::navigateToNode(NodeBase* targetNode)
{
    if (!targetNode) return;

    // 1. Search existing open tabs
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (!view && w) view = w->findChild<NodeGraphicsView*>();
        if (view && view->scene() == targetNode->scene()) {
            m_tabWidget->setCurrentIndex(i);
            targetNode->scene()->clearSelection();
            targetNode->setSelected(true);
            view->centerOn(targetNode);
            m_propertiesPanel->setNode(targetNode);
            if (m_statusLabel) {
                m_statusLabel->setText(QString("Navigated to tag '%1' in tab '%2'").arg(targetNode->title(), m_tabWidget->tabText(i)));
            }
            return;
        }
    }

    // 2. Search un-opened module definitions in the project
    if (m_projectModel) {
        for (ModuleDefinition* modDef : m_projectModel->modules()) {
            if (modDef && modDef->graph() && modDef->graph()->nodes().contains(targetNode)) {
                openModuleEditor(modDef);
                QWidget* w = m_tabWidget->currentWidget();
                NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
                if (!view && w) view = w->findChild<NodeGraphicsView*>();
                if (view && targetNode->scene()) {
                    targetNode->scene()->clearSelection();
                    targetNode->setSelected(true);
                    view->centerOn(targetNode);
                    m_propertiesPanel->setNode(targetNode);
                }
                if (m_statusLabel) {
                    m_statusLabel->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(modDef->moduleName(), targetNode->title()));
                }
                return;
            }
        }
    }
}

void LogicElementsUI::setOverlayMode(OverlayMode mode)
{
    m_currentOverlayMode = mode;

    // Synchronize toolbar combo without emitting signals
    if (m_layerModeCombo) {
        QSignalBlocker blocker(m_layerModeCombo);
        int idx = m_layerModeCombo->findData(static_cast<int>(mode));
        if (idx >= 0) {
            m_layerModeCombo->setCurrentIndex(idx);
        }
    }

    // Synchronize View menu actions
    if (mode == OverlayMode::Normal && m_layerNormalAction) {
        m_layerNormalAction->setChecked(true);
    } else if (mode == OverlayMode::SER && m_layerSerAction) {
        m_layerSerAction->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel1 && m_layerEventRec1Action) {
        m_layerEventRec1Action->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel2 && m_layerEventRec2Action) {
        m_layerEventRec2Action->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel3 && m_layerEventRec3Action) {
        m_layerEventRec3Action->setChecked(true);
    }

    // Disable editing actions and palette in overlay modes
    bool isNormal = (mode == OverlayMode::Normal);
    if (m_nodePalettePanel) {
        m_nodePalettePanel->setEnabled(isNormal);
    }
    if (m_undoAction) {
        m_undoAction->setEnabled(isNormal);
    }
    if (m_redoAction) {
        m_redoAction->setEnabled(isNormal);
    }

    // Apply overlay mode across all scenes in tabs (regular sheets and module editor tabs)
    for (auto* view : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
            sc->setOverlayMode(mode);
        }
    }
    if (m_currentScene && m_currentScene->overlayMode() != mode) {
        m_currentScene->setOverlayMode(mode);
    }

    // Update status bar
    QString modeDesc = "Normal View";
    if (mode == OverlayMode::SER) {
        modeDesc = "SER Overlay Active (Click boolean registers to cycle Rising -> Falling -> Both -> Off; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel1) {
        modeDesc = "Event Recorder Level 1 Active (Click registers to toggle Level 1 recording; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel2) {
        modeDesc = "Event Recorder Level 2 Active (Click registers to toggle Level 2 recording; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel3) {
        modeDesc = "Event Recorder Level 3 Active (Click registers to toggle Level 3 recording; circuit editing disabled)";
    }

    if (m_statusLabel) {
        m_statusLabel->setText(QString("Layer: %1").arg(modeDesc));
    }
}

void LogicElementsUI::setEventRecorderLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    m_currentEventRecLevel = level;

    if (m_eventRecLevelCombo) {
        QSignalBlocker blocker(m_eventRecLevelCombo);
        int idx = m_eventRecLevelCombo->findData(level);
        if (idx >= 0) {
            m_eventRecLevelCombo->setCurrentIndex(idx);
        }
    }

    for (auto* view : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
            sc->setEventRecorderLevel(level);
        }
    }
    if (m_currentScene) {
        m_currentScene->setEventRecorderLevel(level);
    }

    if (m_currentOverlayMode == OverlayMode::EventRecorder && m_statusLabel) {
        m_statusLabel->setText(QString("Layer: Event Recorder Overlay Active (Level %1 - Click registers to toggle)").arg(m_currentEventRecLevel));
    }
}

void LogicElementsUI::onEventRecLevelComboChanged(int index)
{
    if (index < 0 || !m_eventRecLevelCombo) return;
    int lvl = m_eventRecLevelCombo->itemData(index).toInt();
    setEventRecorderLevel(lvl);
}

void LogicElementsUI::onOverlayModeComboChanged(int index)
{
    if (index < 0 || !m_layerModeCombo) return;
    OverlayMode mode = static_cast<OverlayMode>(m_layerModeCombo->itemData(index).toInt());
    setOverlayMode(mode);
}
void LogicElementsUI::createModuleInstance(ModuleDefinition* module, const QPointF& position)
{
    if (!module || !m_currentScene) return;

    ModuleNode* node = new ModuleNode(module);
    node->setPos(position);

    setupModuleNodeConnections(node);

    m_currentScene->addNode(node);

    if (m_projectModel && m_projectModel->currentGraph()) {
        m_projectModel->currentGraph()->addNode(node);
    }

    m_consolePanel->logInfo(QString("Placed module instance: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    syncCircuitUsage();
}

void LogicElementsUI::setupModuleNodeConnections(ModuleNode* mod)
{
    if (!mod) return;
    disconnect(mod, nullptr, this, nullptr);
    connect(mod, &ModuleNode::moduleEditRequested, this, [this](ModuleDefinition* d) { openModuleEditor(d); });
    connect(mod, &ModuleNode::instanceEditRequested, this, [this](ModuleNode* inst) { openModuleEditor(inst->definition(), inst); });
    connect(mod, &ModuleNode::moduleEditorDialogRequested, this, &LogicElementsUI::openModuleDefinitionDialog);
    connect(mod, &ModuleNode::makeUniqueRequested, this, &LogicElementsUI::onModuleMakeUnique);
}

void LogicElementsUI::openModuleDefinitionDialog(ModuleNode* node)
{
    if (!node || !node->definition()) return;
    openModuleDefinitionDialogForDef(node->definition());
    if (m_propertiesPanel && m_propertiesPanel->currentNode() == node) {
        m_propertiesPanel->setNode(node);
    }
}

void LogicElementsUI::openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab)
{
    if (!def) return;
    ModuleDefinitionDialog dlg(def, this);
    if (initialTab > 0) {
        dlg.setCurrentTab(initialTab);
    }
    if (dlg.exec() == QDialog::Accepted) {
        m_consolePanel->logInfo(QString("Updated module definition: %1 (%2)").arg(def->moduleName(), def->moduleId()));
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            QWidget* w = m_tabWidget->widget(i);
            if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == def->moduleId()) {
                m_tabWidget->setTabText(i, def->moduleName());
                w->setProperty("moduleName", def->moduleName());
                updateModuleEditorOverlay(w, def);
                break;
            }
        }
        syncCircuitUsage();
        if (m_currentScene) m_currentScene->update();
        if (m_variablePanel) m_variablePanel->refreshVariables();
    }
}

void LogicElementsUI::onModuleMakeUnique(ModuleNode* node)
{
    if (!node) return;
    node->setMakeUniqueHandled(true);
    if (!node->definition() || !m_projectModel) return;
    ModuleDefinition* origDef = node->definition();
    QString baseName = origDef->moduleName() + " (Copy)";
    QString defaultName = baseName;
    int copyIdx = 2;
    while (m_projectModel->getModuleByName(defaultName)) {
        defaultName = QString("%1 %2").arg(baseName).arg(copyIdx++);
    }

    QString newName = defaultName;
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (!isTestRun) {
        bool ok = false;
        QString prompted = QInputDialog::getText(
            this,
            "Make Module Unique",
            "Enter a name for the new unique module definition:",
            QLineEdit::Normal,
            defaultName,
            &ok
        );
        if (!ok || prompted.trimmed().isEmpty()) {
            return;
        }
        newName = prompted.trimmed();
        if (m_projectModel->getModuleByName(newName) || m_projectModel->getModule(newName)) {
            QMessageBox::warning(this, "Make Module Unique",
                QString("A module named '%1' already exists in the project. Please choose a unique name.").arg(newName));
            return;
        }
    }

    recordUndoPreState();
    ModuleDefinition* forkedDef = origDef->clone(newName);
    m_projectModel->addModule(forkedDef);
    node->setDefinition(forkedDef);
    node->setReferencedModuleId(forkedDef->moduleId());
    if (m_modulePanel) m_modulePanel->refreshModules();
    m_consolePanel->logInfo(QString("Made module instance unique: created '%1' (%2)").arg(forkedDef->moduleName(), forkedDef->moduleId()));
    syncCircuitUsage();
    if (m_propertiesPanel && m_propertiesPanel->currentNode() == node) {
        m_propertiesPanel->setNode(node);
    }
    if (m_currentScene) m_currentScene->update();
    commitUndoPostState("Make Module Unique");
}

void LogicElementsUI::deleteProjectModule(ModuleDefinition* modDef)
{
    if (!modDef || !m_projectModel) return;

    QString modId = modDef->moduleId();
    QString modName = modDef->moduleName();

    // 1. Count all instances used across all circuit sheets and other module graphs
    QList<QPair<NodeGraph*, ModuleNode*>> instances;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!g) continue;
        for (NodeBase* nb : g->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == modId || mn->definition() == modDef) {
                    instances.append(qMakePair(g, mn));
                }
            }
        }
    }
    for (ModuleDefinition* otherMod : m_projectModel->modules()) {
        if (!otherMod || otherMod == modDef || !otherMod->graph()) continue;
        for (NodeBase* nb : otherMod->graph()->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == modId || mn->definition() == modDef) {
                    instances.append(qMakePair(otherMod->graph(), mn));
                }
            }
        }
    }

    int instanceCount = instances.size();

    // 2. Display warning if instances are being used
    if (instanceCount > 0) {
        QMessageBox::StandardButton reply = QMessageBox::warning(
            this,
            "Delete Module",
            QString("Module '%1' is currently used by %2 instance(s) in the project.\n\n"
                    "Deleting this module will destroy all %2 instance(s) and their connections.\n\n"
                    "Are you sure you want to proceed?")
                .arg(modName)
                .arg(instanceCount),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel
        );
        if (reply != QMessageBox::Yes) return;
    } else {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            "Delete Module",
            QString("Are you sure you want to delete module '%1' from the project?")
                .arg(modName),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel
        );
        if (reply != QMessageBox::Yes) return;
    }

    // 3. Destroy all instances and their connections across scenes and graphs
    for (const auto& pair : instances) {
        NodeGraph* graph = pair.first;
        ModuleNode* mn = pair.second;
        if (!mn) continue;

        if (mn->scene()) {
            if (auto* ns = qobject_cast<NodeGraphicsScene*>(mn->scene())) {
                ns->removeNode(mn);
            }
        }
        if (graph) {
            graph->removeNode(mn);
        }
        delete mn;
    }

    // 4. Close any open module editor tab for this module
    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
            closeModuleTab(i);
        }
    }

    // 5. Remove module definition from project model
    m_projectModel->removeModule(modId);
    delete modDef;

    // 6. Refresh UI
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_projectTreePanel) m_projectTreePanel->refreshTree();
    if (m_modulePanel) m_modulePanel->refreshModules();
    syncCircuitUsage();

    QString msg = QString("Deleted module '%1' and destroyed %2 instance(s).").arg(modName).arg(instanceCount);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
}

void LogicElementsUI::saveModuleToMyModules(ModuleDefinition* modDef)
{
    if (!modDef) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QDir().mkpath(modulesDir);

    QString baseName = modDef->moduleName().trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString fileName = baseName + ".module.json";
    QString targetFile = QDir(modulesDir).filePath(fileName);

    bool isOverwriting = QFile::exists(targetFile) || (ModuleManager::instance()->getModuleByName(modDef->moduleName()) != nullptr);
    if (isOverwriting) {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            "Overwrite Module",
            QString("A module named '%1' already exists in My Modules on your computer.\n\n"
                    "Do you want to overwrite it?")
                .arg(modDef->moduleName()),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply != QMessageBox::Yes) return;
    }

    // Inspect the module for any referenced variables from project / global settings
    QSet<QString> referencedVarNames;
    QJsonObject graphObj = modDef->internalGraph();
    if (graphObj.contains("nodes") && graphObj["nodes"].isArray()) {
        QJsonArray nodesArr = graphObj["nodes"].toArray();
        for (const QJsonValue& nVal : nodesArr) {
            QJsonObject nObj = nVal.toObject();
            if (nObj.contains("variable_bindings") && nObj["variable_bindings"].isObject()) {
                QJsonObject vb = nObj["variable_bindings"].toObject();
                for (auto it = vb.begin(); it != vb.end(); ++it) {
                    QString vName = it.value().toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            if (nObj.contains("properties") && nObj["properties"].isObject()) {
                QJsonObject props = nObj["properties"].toObject();
                if (props.contains("variableName")) {
                    QString vName = props["variableName"].toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            QString title = nObj["title"].toString().trimmed();
            if (nObj["type"].toString() == "Variable" || nObj["type"].toString() == "VariableReference") {
                if (title.endsWith(" Ref")) title = title.left(title.length() - 4).trimmed();
                if (!title.isEmpty()) referencedVarNames.insert(title);
            }
        }
    }

    // Also inspect formulas in existing module variables/parameters
    VariableManager* vm = VariableManager::instance();
    if (vm) {
        static const QRegularExpression idRx("[a-zA-Z_][a-zA-Z0-9_]*");
        for (VariableDefinition* v : modDef->moduleVariables()) {
            if (v && !v->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(v->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
        for (VariableDefinition* p : modDef->parameters()) {
            if (p && !p->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(p->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
    }

    // Check which of these are global/project variables that need to be packaged with the module
    QList<VariableDefinition*> globalVarsToConvert;
    if (vm) {
        for (const QString& vName : referencedVarNames) {
            VariableDefinition* foundVar = vm->getVariableByName(vName);
            if (foundVar) {
                if (foundVar->scope() == VariableScope::Project || foundVar->scope() == VariableScope::Circuit) {
                    if (!globalVarsToConvert.contains(foundVar)) {
                        globalVarsToConvert.append(foundVar);
                    }
                }
            }
        }
    }

    // If global variables are used, notify the user that they will be converted to module variables
    if (!globalVarsToConvert.isEmpty()) {
        QStringList varList;
        for (VariableDefinition* gv : globalVarsToConvert) {
            varList.append(QString(" • %1 (%2)").arg(gv->name(), gv->defaultValue().toString()));
        }
        QMessageBox::information(
            this,
            "Global Variables Converted",
            QString("Module '%1' uses %2 global variable(s) from project settings:\n\n%3\n\n"
                    "For exporting, these have been converted into module variables so the module is self-contained.")
                .arg(modDef->moduleName())
                .arg(globalVarsToConvert.size())
                .arg(varList.join("\n"))
        );
    }

    ModuleDefinition* globalClone = modDef->clone(modDef->moduleName());

    // If an existing module with this name was already registered or exists on disk, reuse its moduleId
    ModuleDefinition* existingMyMod = ModuleManager::instance()->getModuleByName(modDef->moduleName());
    if (existingMyMod) {
        globalClone->setModuleId(existingMyMod->moduleId());
    } else if (QFile::exists(targetFile)) {
        QFile existingFile(targetFile);
        if (existingFile.open(QFile::ReadOnly)) {
            QJsonDocument exDoc = QJsonDocument::fromJson(existingFile.readAll());
            existingFile.close();
            if (exDoc.isObject() && exDoc.object().contains("module_id")) {
                QString existingId = exDoc.object()["module_id"].toString();
                if (!existingId.isEmpty()) {
                    globalClone->setModuleId(existingId);
                }
            }
        }
    }

    // Incorporate the converted global variables into the cloned module definition
    for (VariableDefinition* gv : globalVarsToConvert) {
        if (!globalClone->hasModuleVariable(gv->name()) && !globalClone->hasParameter(gv->name())) {
            globalClone->addModuleVariable(
                gv->name(),
                gv->dataType(),
                gv->defaultValue(),
                gv->description().isEmpty() ? "Converted from project settings for module export" : gv->description(),
                gv->expression()
            );
        }
    }

    QFile file(targetFile);
    if (!file.open(QFile::WriteOnly)) {
        QMessageBox::critical(this, "Save Error", QString("Failed to write module file:\n%1").arg(targetFile));
        delete globalClone;
        return;
    }

    QJsonDocument doc(globalClone->toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    // Clean up old <id>.module.json if it existed separately
    QString oldIdFile = QDir(modulesDir).filePath(globalClone->moduleId() + ".module.json");
    if (oldIdFile != targetFile && QFile::exists(oldIdFile)) {
        QFile::remove(oldIdFile);
    }

    ModuleManager::instance()->registerModule(globalClone);
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_modulePanel) m_modulePanel->refreshModules();

    QString msg = QString("Saved module '%1' to My Modules (%2)").arg(modDef->moduleName(), targetFile);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
    QMessageBox::information(this, "Module Saved", QString("Module '%1' was successfully saved to My Modules.").arg(modDef->moduleName()));
}

void LogicElementsUI::deleteMyModule(ModuleDefinition* modDef)
{
    if (!modDef) return;

    QString modName = modDef->moduleName();
    QString modId = modDef->moduleId();

    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "Delete from My Modules",
        QString("Are you sure you want to delete module '%1' from My Modules on your computer?\n\n"
                "This will permanently delete the file from your computer.")
            .arg(modName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QString baseName = modName.trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString filePath = QDir(modulesDir).filePath(baseName + ".module.json");
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modName + ".module.json");
    }
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modId + ".module.json");
    }
    if (QFile::exists(filePath)) {
        QFile::remove(filePath);
    }

    // Close any open module editor tabs for this module to avoid dangling pointers
    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
            closeModuleTab(i);
        }
    }

    ModuleManager::instance()->unregisterModule(modId);
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_modulePanel) m_modulePanel->refreshModules();

    QString msg = QString("Deleted module '%1' from My Modules.").arg(modName);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
}

void LogicElementsUI::openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance)
{
    if (!module) return;

    // Check if an editor tab for this module is already open
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == module->moduleId()) {
            m_tabWidget->setCurrentIndex(i);
            return;
        }
    }

    // Ensure module has a valid NodeGraph
    NodeGraph* modGraph = module->graph();
    if (!modGraph) {
        modGraph = new NodeGraph(module->moduleName(), module);
        if (!module->internalGraph().isEmpty() && m_serializer) {
            m_serializer->deserializeGraph(modGraph, module->internalGraph());
        }
        module->setGraph(modGraph);
    }

    // Create container tab widget
    QWidget* tabContainer = new QWidget(this);
    tabContainer->setProperty("isModuleTab", true);
    tabContainer->setProperty("moduleId", module->moduleId());
    tabContainer->setProperty("moduleName", module->moduleName());
    tabContainer->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));

    QVBoxLayout* tabLayout = new QVBoxLayout(tabContainer);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);

    // Canvas view and scene (scene moduleEditMode draws distinct module workspace background)
    NodeGraphicsScene* scene = new NodeGraphicsScene(tabContainer);
    scene->setProjectModel(m_projectModel);
    scene->setGridVisible(m_toggleGridAction->isChecked());
    scene->setSnapToGrid(m_toggleSnapAction->isChecked());
    scene->setOverlayMode(m_currentOverlayMode);
    scene->setModuleEditMode(true, module);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
    connect(scene, &NodeGraphicsScene::editModulePropertiesRequested, this, [this](ModuleDefinition* def) {
        openModuleDefinitionDialogForDef(def, 1);
    });
    NodeGraphicsView* view = new NodeGraphicsView(scene, tabContainer);
    setupViewSignals(view);
    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));
    tabLayout->addWidget(view);

    // Populate scene from modGraph
    for (NodeBase* n : modGraph->nodes()) {
        scene->addNode(n);
        if (auto* mNode = qobject_cast<ModuleNode*>(n)) {
            setupModuleNodeConnections(mNode);
        }
        if (auto* pinIn = qobject_cast<PortInputNode*>(n)) {
            connect(pinIn, &PortInputNode::portChanged, this, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        } else if (auto* pinOut = qobject_cast<PortOutputNode*>(n)) {
            connect(pinOut, &PortOutputNode::portChanged, this, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        }
    }
    for (NodeConnection* c : modGraph->connections()) {
        scene->addConnection(c);
        c->updatePath();
    }

    auto syncModuleGraph = [module, modGraph]() {
        if (module && modGraph) {
            module->syncFromGraph(modGraph);
        }
    };

    connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& pos) {
        createNodeAtPosition(nodeType, pos);
    });
    connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
        m_propertiesPanel->setNode(node);
        if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
    });
    connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
        if (auto* mod = qobject_cast<ModuleNode*>(node)) {
            openModuleEditor(mod->definition(), mod);
        }
    });
    connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, modGraph, syncModuleGraph](NodeBase* node) {
        if (modGraph) {
            modGraph->removeNode(node);
        }
        syncModuleGraph();
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, modGraph, syncModuleGraph](NodeConnection* conn) {
        if (modGraph) {
            modGraph->addConnection(conn);
        }
        syncModuleGraph();
    });
    connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, modGraph, syncModuleGraph](NodeConnection* conn) {
        if (modGraph) {
            modGraph->removeConnection(conn);
        }
        syncModuleGraph();
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, modGraph, syncModuleGraph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (modGraph) {
                modGraph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                setupModuleNodeConnections(mod);
            } else if (auto* pinIn = qobject_cast<PortInputNode*>(node)) {
                connect(pinIn, &PortInputNode::portChanged, this, [syncModuleGraph]() {
                    syncModuleGraph();
                });
            } else if (auto* pinOut = qobject_cast<PortOutputNode*>(node)) {
                connect(pinOut, &PortOutputNode::portChanged, this, [syncModuleGraph]() {
                    syncModuleGraph();
                });
            }
        }
        syncModuleGraph();
        syncCircuitUsage();
    });

    if (view->viewport()) {
        view->viewport()->installEventFilter(this);
    }
    view->installEventFilter(this);
    if (view->horizontalScrollBar()) {
        connect(view->horizontalScrollBar(), &QScrollBar::valueChanged, this, [view]() {
            if (auto* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay")) {
                if (overlay->pos() != QPoint(16, 16)) overlay->move(16, 16);
                overlay->raise();
            }
        });
    }
    if (view->verticalScrollBar()) {
        connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, [view]() {
            if (auto* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay")) {
                if (overlay->pos() != QPoint(16, 16)) overlay->move(16, 16);
                overlay->raise();
            }
        });
    }
    updateModuleEditorOverlay(tabContainer, module);

    QString tabTitle = QString("[Mod] %1").arg(module->moduleName());
    int tabIndex = m_tabWidget->addTab(tabContainer, tabTitle);
    m_tabWidget->setCurrentIndex(tabIndex);
    updateAddTabButtonPosition();

    m_currentView = view;
    m_currentScene = scene;
    m_nodePalettePanel->setScene(scene);
    if (m_projectModel) {
        m_projectModel->setCurrentGraph(modGraph);
    }

    // Zoom to fit components when entering the module editor
    view->zoomFit();
    QTimer::singleShot(50, view, [view]() {
        view->zoomFit();
    });

    m_consolePanel->logInfo(QString("Opened module editor for '%1'").arg(module->moduleName()));
}

void LogicElementsUI::closeModuleTab(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    QWidget* widget = m_tabWidget->widget(index);
    if (!widget || !widget->property("isModuleTab").toBool()) return;

    quintptr ptr = widget->property("nodeGraph").value<quintptr>();
    auto* modGraph = reinterpret_cast<NodeGraph*>(ptr);
    auto* view = widget->findChild<NodeGraphicsView*>();
    auto* scene = view ? view->scene() : nullptr;

    if (scene && modGraph) {
        for (NodeConnection* c : modGraph->connections()) {
            if (c && c->scene() == scene) {
                scene->removeItem(c);
            }
        }
        for (NodeBase* n : modGraph->nodes()) {
            if (n && n->scene() == scene) {
                scene->removeItem(n);
            }
        }
    }

    QString sheetName = m_tabWidget->tabText(index);
    m_tabWidget->removeTab(index);
    updateAddTabButtonPosition();
    widget->deleteLater();
    m_consolePanel->logInfo(QString("Closed module editor '%1'").arg(sheetName));
}

void LogicElementsUI::onTabBarContextMenu(const QPoint& pos)
{
    if (!m_tabWidget || !m_tabWidget->tabBar()) return;
    int index = m_tabWidget->tabBar()->tabAt(pos);

    QMenu menu(this);
    if (index >= 0 && index < m_tabWidget->count()) {
        m_tabWidget->setCurrentIndex(index);
        QWidget* widget = m_tabWidget->widget(index);
        bool isMod = widget && widget->property("isModuleTab").toBool();

        QAction* renameAct = menu.addAction(isMod ? "Rename Module..." : "Rename Page...");
        connect(renameAct, &QAction::triggered, this, [this, index]() {
            renameTab(index);
        });

        menu.addSeparator();

        QAction* newPageAct = menu.addAction("New Page");
        newPageAct->setShortcut(QKeySequence::AddTab);
        connect(newPageAct, &QAction::triggered, this, &LogicElementsUI::createNewGraph);

        QAction* duplicateAct = menu.addAction(isMod ? "Duplicate Module" : "Duplicate Page");
        connect(duplicateAct, &QAction::triggered, this, [this, index]() {
            duplicateTab(index);
        });

        menu.addSeparator();

        QAction* closeAct = menu.addAction("Close");
        closeAct->setEnabled(isMod || m_tabWidget->count() > 1);
        connect(closeAct, &QAction::triggered, this, [this, index]() {
            emit m_tabWidget->tabCloseRequested(index);
        });

        QAction* closeOthersAct = menu.addAction("Close Other Pages");
        closeOthersAct->setEnabled(m_tabWidget->count() > 1);
        connect(closeOthersAct, &QAction::triggered, this, [this, index]() {
            closeOtherTabs(index);
        });

        QAction* closeRightAct = menu.addAction("Close Pages to the Right");
        closeRightAct->setEnabled(index < m_tabWidget->count() - 1);
        connect(closeRightAct, &QAction::triggered, this, [this, index]() {
            closeTabsToRight(index);
        });
    } else {
        QAction* newPageAct = menu.addAction("New Page");
        newPageAct->setShortcut(QKeySequence::AddTab);
        connect(newPageAct, &QAction::triggered, this, &LogicElementsUI::createNewGraph);
    }

    menu.exec(m_tabWidget->tabBar()->mapToGlobal(pos));
}

void LogicElementsUI::renameTab(int index)
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count()) return;

    QWidget* widget = m_tabWidget->widget(index);
    bool isMod = widget && widget->property("isModuleTab").toBool();

    QString currentName = m_tabWidget->tabText(index);
    QString cleanName = currentName;
    if (isMod && cleanName.startsWith("[Mod] ")) {
        cleanName = cleanName.mid(6);
    }

    bool ok = false;
    QString title = isMod ? "Rename Module" : "Rename Circuit Page";
    QString label = isMod ? "Enter new module name:" : "Enter new page name:";
    QString newName = QInputDialog::getText(this, title, label, QLineEdit::Normal, cleanName, &ok);

    if (ok && !newName.trimmed().isEmpty()) {
        newName = newName.trimmed();
        if (isMod) {
            QString tabTitle = QString("[Mod] %1").arg(newName);
            m_tabWidget->setTabText(index, tabTitle);

            QString modId = widget->property("moduleId").toString();
            ModuleDefinition* modDef = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
            if (modDef) {
                modDef->setModuleName(newName);
            }
            quintptr ptr = widget->property("nodeGraph").value<quintptr>();
            if (ptr != 0) {
                auto* modGraph = reinterpret_cast<NodeGraph*>(ptr);
                if (modGraph) modGraph->setName(newName);
            }
            widget->setProperty("moduleName", newName);
            updateModuleEditorOverlay(widget, modDef);
            if (m_variablePanel) {
                m_variablePanel->setActiveContext(QString(), modId, newName);
            }
            m_consolePanel->logInfo(QString("Renamed module to '%1'").arg(newName));
        } else {
            m_tabWidget->setTabText(index, newName);
            quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
            if (ptr != 0) {
                auto* graph = reinterpret_cast<NodeGraph*>(ptr);
                if (graph) graph->setName(newName);
            } else if (m_projectModel && index < m_projectModel->graphs().size()) {
                m_projectModel->graphs()[index]->setName(newName);
            }
            if (m_projectModel) {
                emit m_projectModel->graphRenamed(cleanName, newName);
                m_projectModel->setModified(true);
            }
            if (m_variablePanel) {
                m_variablePanel->setActiveContext(newName, QString(), QString());
            }
            m_consolePanel->logInfo(QString("Renamed circuit page to '%1'").arg(newName));
        }

        updateAddTabButtonPosition();
    }
}

void LogicElementsUI::duplicateTab(int index)
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count() || !m_projectModel) return;

    QWidget* widget = m_tabWidget->widget(index);
    bool isMod = widget && widget->property("isModuleTab").toBool();

    if (isMod) {
        QString modId = widget->property("moduleId").toString();
        ModuleDefinition* origDef = m_projectModel->getModule(modId);
        if (origDef) {
            QString newName = origDef->moduleName() + " (Copy)";
            ModuleDefinition* copyDef = origDef->clone(newName);
            m_projectModel->addModule(copyDef);
            openModuleEditor(copyDef);
            m_consolePanel->logInfo(QString("Duplicated module '%1' as '%2'").arg(origDef->moduleName(), newName));
        }
    } else {
        quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
        NodeGraph* srcGraph = ptr ? reinterpret_cast<NodeGraph*>(ptr) : 
            (index < m_projectModel->graphs().size() ? m_projectModel->graphs()[index] : nullptr);
        if (!srcGraph) return;

        QString newName = srcGraph->name() + " (Copy)";
        NodeGraph* dupGraph = new NodeGraph(newName, m_projectModel);

        if (m_serializer) {
            QJsonObject json = m_serializer->serializeGraph(srcGraph);
            m_serializer->deserializeGraph(dupGraph, json);
        }

        m_projectModel->addGraph(dupGraph);
        m_projectModel->setCurrentGraph(dupGraph);

        NodeGraphicsScene* scene = new NodeGraphicsScene(this);
        scene->setProjectModel(m_projectModel);
        scene->setGridVisible(m_toggleGridAction->isChecked());
        scene->setSnapToGrid(m_toggleSnapAction->isChecked());
        scene->setOverlayMode(m_currentOverlayMode);
        connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
        NodeGraphicsView* view = new NodeGraphicsView(scene, this);
        setupViewSignals(view);

        view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(dupGraph)));

        for (NodeBase* n : dupGraph->nodes()) {
            scene->addNode(n);
            if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                setupModuleNodeConnections(mod);
            }
        }
        for (NodeConnection* c : dupGraph->connections()) {
            scene->addConnection(c);
            c->updatePath();
        }

        connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& pos) {
            createNodeAtPosition(nodeType, pos);
        });
        connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
            m_propertiesPanel->setNode(node);
            if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        });
        connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
        connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                openModuleEditor(mod->definition(), mod);
            }
        });
        connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, dupGraph](NodeBase* node) {
            if (dupGraph) {
                dupGraph->removeNode(node);
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
        connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, dupGraph](const QList<NodeBase*>& pasted) {
            for (NodeBase* node : pasted) {
                if (dupGraph) {
                    dupGraph->addNode(node);
                }
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    setupModuleNodeConnections(mod);
                }
            }
            syncCircuitUsage();
        });

        int tabIndex = m_tabWidget->addTab(view, newName);
        m_tabWidget->setCurrentIndex(tabIndex);
        updateAddTabButtonPosition();

        m_currentView = view;
        m_currentScene = scene;
        m_nodePalettePanel->setScene(scene);

        m_consolePanel->logInfo(QString("Duplicated circuit page '%1' as '%2'").arg(srcGraph->name(), newName));
        syncCircuitUsage();
    }
}

void LogicElementsUI::closeOtherTabs(int keepIndex)
{
    if (!m_tabWidget || keepIndex < 0 || keepIndex >= m_tabWidget->count()) return;

    QWidget* keepWidget = m_tabWidget->widget(keepIndex);

    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        if (m_tabWidget->widget(i) != keepWidget) {
            QWidget* w = m_tabWidget->widget(i);
            bool isMod = w && w->property("isModuleTab").toBool();
            if (isMod) {
                closeModuleTab(i);
            } else {
                if (m_tabWidget->count() > 1) {
                    QString sheetName = m_tabWidget->tabText(i);
                    m_tabWidget->removeTab(i);
                    updateAddTabButtonPosition();
                    if (m_projectModel && i < m_projectModel->graphs().size()) {
                        m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                    }
                    if (w) w->deleteLater();
                    m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
                }
            }
        }
    }
}

void LogicElementsUI::closeTabsToRight(int fromIndex)
{
    if (!m_tabWidget || fromIndex < 0) return;

    for (int i = m_tabWidget->count() - 1; i > fromIndex; --i) {
        QWidget* w = m_tabWidget->widget(i);
        bool isMod = w && w->property("isModuleTab").toBool();
        if (isMod) {
            closeModuleTab(i);
        } else {
            if (m_tabWidget->count() > 1) {
                QString sheetName = m_tabWidget->tabText(i);
                m_tabWidget->removeTab(i);
                updateAddTabButtonPosition();
                if (m_projectModel && i < m_projectModel->graphs().size()) {
                    m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                }
                if (w) w->deleteLater();
                m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
            }
        }
    }
}

void LogicElementsUI::updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module)
{
    if (!tabContainer || !tabContainer->property("isModuleTab").toBool()) return;

    QString modId = tabContainer->property("moduleId").toString();
    ModuleDefinition* mod = module;
    if (!mod && m_projectModel) {
        mod = m_projectModel->getModule(modId);
    }
    if (!mod) {
        mod = ModuleManager::instance()->getModule(modId);
    }

    auto* view = tabContainer->findChild<NodeGraphicsView*>();
    if (!view || !view->viewport()) return;

    const auto& theme = ThemeManager::instance()->currentTheme();
    QLabel* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay");
    if (!overlay) {
        overlay = new QLabel(view->viewport());
        overlay->setObjectName("moduleScopeOverlay");
        overlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }
    overlay->setStyleSheet(QString(
        "background-color: %1;"
        "color: %2;"
        "border: 1px solid %3;"
        "border-radius: 6px;"
        "padding: 6px 14px;"
        "font-family: 'Segoe UI', Arial, sans-serif;"
        "font-size: 11px;"
    ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));

    int linkedCount = m_projectModel ? m_projectModel->countModuleInstances(modId) : 1;
    QString modName = mod ? mod->moduleName() : tabContainer->property("moduleName").toString();
    if (modName.isEmpty()) modName = "Module";
    QString scopeText;
    if (linkedCount > 1) {
        scopeText = QString("<b>Module:</b> <span style='color:%1;'>%2</span> &nbsp;&bull;&nbsp; <span style='color:%3; font-weight:bold;'>Editing all modules of this type (%4 linked instances)</span>")
                    .arg(theme.primaryAccent.name(), modName.toHtmlEscaped(), theme.textSecondary.name()).arg(linkedCount);
        overlay->setProperty("isAllModules", true);
    } else {
        scopeText = QString("<b>Module:</b> <span style='color:%1;'>%2</span> &nbsp;&bull;&nbsp; <span style='color:%3; font-weight:bold;'>Editing a single instance</span>")
                    .arg(theme.primaryAccent.name(), modName.toHtmlEscaped(), theme.textSecondary.name());
        overlay->setProperty("isAllModules", false);
    }
    overlay->setProperty("instanceCount", linkedCount);
    overlay->setProperty("moduleName", modName);
    overlay->setText(scopeText);
    overlay->adjustSize();
    overlay->move(16, 16);
    overlay->show();
    overlay->raise();

    // The canvas overlay is a clean status badge; module parameters are configured via right-click or dock panel
    QPushButton* paramBtn = view->viewport()->findChild<QPushButton*>("moduleParamsOverlayBtn");
    if (paramBtn) {
        delete paramBtn;
    }
}

void LogicElementsUI::updateAllModuleEditorOverlays()
{
    if (!m_tabWidget) return;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) {
            updateModuleEditorOverlay(w);
        }
    }
}

void LogicElementsUI::exitModuleEditMode()
{
    int idx = m_tabWidget->currentIndex();
    if (idx >= 0) {
        QWidget* w = m_tabWidget->widget(idx);
        if (w && w->property("isModuleTab").toBool()) {
            closeModuleTab(idx);
        }
    }
}

RegionNode* LogicElementsUI::createRegionFromSelection(const QPointF& fallbackPos, const QString& subtitleOverride)
{
    if (!m_currentScene || !m_projectModel) return nullptr;
    if (m_currentOverlayMode != OverlayMode::Normal) return nullptr;

    QString subtitle = subtitleOverride.trimmed();
    if (subtitle.isEmpty()) {
        bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
        if (isTestRun) {
            subtitle = "Region";
        } else {
            bool ok = false;
            QString prompted = QInputDialog::getText(
                this,
                "Create Circuit Region",
                "Enter region subtitle (displayed in top-left corner):",
                QLineEdit::Normal,
                "Region",
                &ok
            );
            if (!ok) return nullptr;
            subtitle = prompted.trimmed().isEmpty() ? QString("Region") : prompted.trimmed();
        }
    }

    QList<NodeBase*> selected = m_currentScene->selectedNodes();
    QList<NodeBase*> targetNodes;
    for (NodeBase* n : selected) {
        if (n && !qobject_cast<RegionNode*>(n)) {
            targetNodes.append(n);
        }
    }

    QPointF regionPos = fallbackPos;
    qreal regionW = 320.0;
    qreal regionH = 200.0;

    if (!targetNodes.isEmpty()) {
        QRectF bbox;
        for (int i = 0; i < targetNodes.size(); ++i) {
            QRectF r = targetNodes[i]->sceneBoundingRect();
            bbox = (i == 0) ? r : bbox.united(r);
        }
        bbox.adjust(-28.0, -44.0, 28.0, 28.0);
        regionPos = bbox.topLeft();
        regionW = qMax(180.0, bbox.width());
        regionH = qMax(120.0, bbox.height());
    } else if (m_currentScene->snapToGrid()) {
        regionPos = m_currentScene->snapToGrid(regionPos);
    }

    recordUndoPreState();
    auto* region = new RegionNode();
    region->setSubtitle(subtitle);
    region->setPos(regionPos);
    region->setRegionSize(regionW, regionH);

    m_currentScene->addNode(region);

    NodeGraph* activeGraph = nullptr;
    if (m_currentScene->isInModuleEditMode() && m_currentScene->getEditingModule()) {
        activeGraph = m_currentScene->getEditingModule()->graph();
    } else {
        activeGraph = m_projectModel->currentGraph();
    }
    if (activeGraph) {
        activeGraph->addNode(region);
    }

    m_currentScene->clearSelection();
    region->setSelected(true);
    if (m_propertiesPanel) {
        m_propertiesPanel->setNode(region);
    }

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Created circuit region '%1'").arg(subtitle));
    }
    commitUndoPostState("Create Region");
    return region;
}

void LogicElementsUI::createModuleFromSelection()
{
    if (!m_currentScene || !m_projectModel) return;

    QList<NodeBase*> selected = m_currentScene->selectedNodes();
    if (selected.isEmpty()) {
        QMessageBox::information(this, "Create Module", "Please select one or more nodes to convert into a module.");
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(this, "Create Module from Selection",
        "Enter module name:", QLineEdit::Normal, "NewModule", &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    name = name.trimmed();

    if (m_projectModel->getModuleByName(name) || m_projectModel->getModule(name)) {
        QMessageBox::warning(this, "Create Module", QString("A module named '%1' already exists. Please choose a different name.").arg(name));
        return;
    }

    QSet<NodeBase*> selectedSet(selected.begin(), selected.end());

    // Compute bounding box
    QRectF bbox;
    for (int i = 0; i < selected.size(); ++i) {
        QRectF r = selected[i]->sceneBoundingRect();
        bbox = (i == 0) ? r : bbox.united(r);
    }
    QPointF center = bbox.center();

    ModuleDefinition* def = new ModuleDefinition(QUuid::createUuid().toString(), name, m_projectModel);
    NodeGraph* modGraph = new NodeGraph(name, def);

    // Identify connections in scene
    struct WireEndpoint {
        NodePin* outPin;
        NodePin* inPin;
    };
    QList<WireEndpoint> internalWires;
    QList<WireEndpoint> inWires;  // Signal into selection: outPin is external, inPin is internal
    QList<WireEndpoint> outWires; // Signal out of selection: outPin is internal, inPin is external

    for (QGraphicsItem* item : m_currentScene->items()) {
        if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
            NodePin* p1 = conn->startPin();
            NodePin* p2 = conn->endPin();
            if (!p1 || !p2) continue;

            NodePin* outPin = (p1->pinType() == PinType::Output) ? p1 : p2;
            NodePin* inPin = (p1->pinType() == PinType::Input) ? p1 : p2;

            NodeBase* srcNode = outPin->parentNode();
            NodeBase* dstNode = inPin->parentNode();
            if (!srcNode || !dstNode) continue;

            bool srcIn = selectedSet.contains(srcNode);
            bool dstIn = selectedSet.contains(dstNode);

            if (srcIn && dstIn) {
                internalWires.append(WireEndpoint{outPin, inPin});
            } else if (!srcIn && dstIn) {
                inWires.append(WireEndpoint{outPin, inPin});
            } else if (srcIn && !dstIn) {
                outWires.append(WireEndpoint{outPin, inPin});
            }
        }
    }

    // Remove selected nodes from current scene and current graph
    // Note: NodeGraphicsScene::removeNode cleanly unlinks and deletes all connections attached to n in the scene
    for (NodeBase* n : selected) {
        m_currentScene->removeNode(n);
        if (m_projectModel->currentGraph()) {
            m_projectModel->currentGraph()->removeNode(n);
        }
    }

    // Offset selected nodes so they appear near (200, 100) inside the module editor
    QPointF offset = bbox.topLeft() - QPointF(200, 100);
    for (NodeBase* n : selected) {
        n->setPos(n->pos() - offset);
        modGraph->addNode(n);
    }

    // Reconstruct internal connections inside modGraph
    for (const auto& wire : internalWires) {
        NodeConnection* internalConn = new NodeConnection(wire.outPin, wire.inPin);
        modGraph->addConnection(internalConn);
    }

    // Map input boundary wires to PortInput nodes
    QMap<NodePin*, PortInputNode*> createdInPorts;
    QSet<QString> usedInNames;
    int inPortIdx = 1;
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (!inPort) {
            inPort = new PortInputNode();
            QString baseName = wire.inPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("in", Qt::CaseInsensitive) == 0) {
                baseName = "in";
            }
            QString portName = baseName;
            while (usedInNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(inPortIdx++);
            }
            usedInNames.insert(portName.toLower());

            inPort->setPortName(portName);
            inPort->setPortDataType(wire.inPin->dataType());
            inPort->setPos(wire.inPin->parentNode()->pos() - QPointF(160, 0));
            modGraph->addNode(inPort);
            createdInPorts.insert(wire.inPin, inPort);

            NodeConnection* internalConn = new NodeConnection(inPort->outputPins().first(), wire.inPin);
            modGraph->addConnection(internalConn);
        }
    }

    // Map output boundary wires to PortOutput nodes
    QMap<NodePin*, PortOutputNode*> createdOutPorts;
    QSet<QString> usedOutNames;
    int outPortIdx = 1;
    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (!outPort) {
            outPort = new PortOutputNode();
            QString baseName = wire.outPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("out", Qt::CaseInsensitive) == 0) {
                baseName = "out";
            }
            QString portName = baseName;
            while (usedOutNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(outPortIdx++);
            }
            usedOutNames.insert(portName.toLower());

            outPort->setPortName(portName);
            outPort->setPortDataType(wire.outPin->dataType());
            outPort->setPos(wire.outPin->parentNode()->pos() + QPointF(200, 0));
            modGraph->addNode(outPort);
            createdOutPorts.insert(wire.outPin, outPort);

            NodeConnection* internalConn = new NodeConnection(wire.outPin, outPort->inputPins().first());
            modGraph->addConnection(internalConn);
        }
    }

    // Register module in project
    def->setGraph(modGraph);
    m_projectModel->addModule(def);

    // Place ModuleNode instance on canvas
    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(center);
    setupModuleNodeConnections(modNode);

    m_currentScene->addNode(modNode);
    if (m_projectModel->currentGraph()) {
        m_projectModel->currentGraph()->addNode(modNode);
    }

    // Reconnect external wires to modNode
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (inPort) {
            NodePin* modInPin = modNode->getPinByName(inPort->portName(), PinType::Input);
            if (modInPin && wire.outPin) {
                NodeConnection* extConn = new NodeConnection(wire.outPin, modInPin);
                m_currentScene->addConnection(extConn);
                if (m_projectModel->currentGraph()) {
                    m_projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (outPort) {
            NodePin* modOutPin = modNode->getPinByName(outPort->portName(), PinType::Output);
            if (modOutPin && wire.inPin) {
                NodeConnection* extConn = new NodeConnection(modOutPin, wire.inPin);
                m_currentScene->addConnection(extConn);
                if (m_projectModel->currentGraph()) {
                    m_projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    // Update canvas selection
    m_currentScene->clearSelection();
    modNode->setSelected(true);

    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
    if (m_modulePanel) {
        m_modulePanel->refreshModules();
    }

    m_consolePanel->logInfo(QString("Created module '%1' from selection (%2 nodes converted)").arg(name).arg(selected.size()));
    syncCircuitUsage();
}
void LogicElementsUI::updateWindowTitle() { setWindowTitle(QString("LogicElements IDE - %1").arg(m_projectModel->projectName())); }

void LogicElementsUI::applyDarkTheme()
{
    QString themeId = AppSettings::currentThemeId();
    ThemeManager::instance()->applyTheme(themeId, this);
}

void LogicElementsUI::syncCustomNodesFromProfile(const BoardProfile& profile)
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

void LogicElementsUI::synchronizeAllNodeAliases(const BoardProfile& prof)
{
    if (!m_projectModel) return;

    const auto& projectOverrides = m_projectModel->pinAliases();

    auto getEffectiveAlias = [&](const QString& addr) -> QString {
        // Priority 1: Check project alias overrides (normalized and direct key)
        QString norm = BoardProfile::normalizeAddressKey(addr);
        if (projectOverrides.contains(norm) && !projectOverrides.value(norm).isEmpty()) {
            return projectOverrides.value(norm);
        }
        if (projectOverrides.contains(addr) && !projectOverrides.value(addr).isEmpty()) {
            return projectOverrides.value(addr);
        }
        // Priority 2: Board profile default alias
        PinInfo p = prof.getPinInfo(addr);
        return p.alias;
    };

    for (NodeGraph* graph : m_projectModel->graphs()) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            if (!node) continue;
            if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
                QString eff = getEffectiveAlias(din->address());
                din->setAlias(eff);
                din->setAddress(din->address());
                din->update();
            } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
                QString eff = getEffectiveAlias(dout->address());
                dout->setAlias(eff);
                dout->setAddress(dout->address());
                dout->update();
            } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
                QString addr = ain->address();
                if (addr.isEmpty()) addr = QString("AIN%1").arg(ain->channel());
                QString eff = getEffectiveAlias(addr);
                ain->setAlias(eff);
                ain->updateAppearance();
                ain->update();
            } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
                QString addr = aout->address();
                if (addr.isEmpty()) addr = QString("AOUT%1").arg(aout->channel());
                QString eff = getEffectiveAlias(addr);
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

void LogicElementsUI::loadBoardConfig(const QString& filePath)
{
    QString file = filePath;
    if (file.isEmpty()) {
        QString initialDir = BoardProfile::userConfigsDirectory();
        file = QFileDialog::getOpenFileName(this, "Load Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    }
    if (file.isEmpty()) return;

    BoardProfile prof;
    if (prof.loadFromFile(file)) {
        if (m_boardPanel) {
            m_boardPanel->setProfile(prof);
            m_boardPanel->refreshBoardSelector();
        }
        if (m_projectModel) {
            m_projectModel->setBoardProfile(prof);
            m_projectModel->setTargetDevice(prof.name());
        }
        if (m_boardStatusLabel) {
            m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(prof.name(), (m_comms && m_comms->isConnected()) ? "Connected" : "Disconnected"));
        }
        if (m_propertiesPanel) {
            m_propertiesPanel->setBoardProfile(prof);
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(prof);
        }
        syncCustomNodesFromProfile(prof);
        synchronizeAllNodeAliases(prof);
        syncCircuitUsage();
        updateWindowTitle();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Loaded board configuration: %1 (%2)").arg(prof.name(), prof.targetArch()));
        }
    } else {
        QMessageBox::warning(this, "Load Error", "Failed to load board configuration file.");
    }
}

void LogicElementsUI::importCustomNodes()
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

void LogicElementsUI::exportCustomNodes()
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

void LogicElementsUI::onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes)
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

void LogicElementsUI::openSerViewer()
{
    if (!m_serViewer) {
        m_serViewer = new LogicElements::SerViewerDialog(this, m_comms, m_projectModel);
    } else {
        m_serViewer->setBoardComms(m_comms);
        m_serViewer->setProjectModel(m_projectModel);
    }
    m_serViewer->show();
    m_serViewer->raise();
    m_serViewer->activateWindow();
}

void LogicElementsUI::openEventViewer()
{
    if (!m_eventViewer) {
        m_eventViewer = new LogicElements::EventViewerDialog(this, m_comms, m_projectModel);
    } else {
        m_eventViewer->setBoardComms(m_comms);
        m_eventViewer->setProjectModel(m_projectModel);
    }
    m_eventViewer->show();
    m_eventViewer->raise();
    m_eventViewer->activateWindow();
}

QString LogicElementsUI::getLastOpenLocation() const
{
    return AppSettings::lastOpenLocation();
}

void LogicElementsUI::setLastOpenLocation(const QString& path)
{
    AppSettings::setLastOpenLocation(path);
}

QString LogicElementsUI::getLastSaveLocation() const
{
    return AppSettings::lastSaveLocation();
}

void LogicElementsUI::setLastSaveLocation(const QString& path)
{
    AppSettings::setLastSaveLocation(path);
}
