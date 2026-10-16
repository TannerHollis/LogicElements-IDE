#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/styles/ThemeManager.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/ModulePanel.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/modules/ModuleManager.h"
#include "src/clipboard/ClipboardManager.h"
#include "src/variables/VariableManager.h"
#include "src/variables/VariableDefinition.h"
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QMessageBox>
#include <QtGui/QPainter>
#include <QtGui/QEnterEvent>
#include <QtGui/QActionGroup>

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

void LogicElementsUI::createActions()
{
    setupFileMenuActions();
    setupEditMenuActions();
    setupViewMenuActions();
    setupMicrocontrollerMenuActions();
    setupHelpMenuActions();
}

void LogicElementsUI::setupFileMenuActions()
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
}

void LogicElementsUI::setupEditMenuActions()
{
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

    m_undoStack = m_projectUndoController ? m_projectUndoController->undoStack() : new QUndoStack(this);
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
}

void LogicElementsUI::setupViewMenuActions()
{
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
}

void LogicElementsUI::setupMicrocontrollerMenuActions()
{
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
}

void LogicElementsUI::setupHelpMenuActions()
{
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
