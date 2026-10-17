#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsUI.h"
#include "ProjectUndoController.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QUndoStack>

MenuActionManager::MenuActionManager(LogicElementsUI* ui, QObject* parent)
    : QObject(parent)
    , m_ui(ui)
{
}

void MenuActionManager::createActions()
{
    setupFileMenuActions();
    setupEditMenuActions();
    setupViewMenuActions();
    setupMicrocontrollerMenuActions();
    setupHelpMenuActions();
}

void MenuActionManager::setupFileMenuActions()
{
    m_ui->m_newAction = new QAction("&New Project", m_ui);
    m_ui->m_newAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/new.svg"));
    m_ui->m_newAction->setShortcut(QKeySequence::New);
    m_ui->m_newAction->setToolTip("New Project (Ctrl+N)");
    connect(m_ui->m_newAction, &QAction::triggered, m_ui, &LogicElementsUI::newProject);
    
    m_ui->m_openAction = new QAction("&Open Project...", m_ui);
    m_ui->m_openAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/open.svg"));
    m_ui->m_openAction->setShortcut(QKeySequence::Open);
    m_ui->m_openAction->setToolTip("Open Project (Ctrl+O)");
    connect(m_ui->m_openAction, &QAction::triggered, m_ui, &LogicElementsUI::openProject);
    
    m_ui->m_saveAction = new QAction("&Save", m_ui);
    m_ui->m_saveAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/save.svg"));
    m_ui->m_saveAction->setShortcut(QKeySequence::Save);
    m_ui->m_saveAction->setToolTip("Save Project (Ctrl+S)");
    connect(m_ui->m_saveAction, &QAction::triggered, m_ui, &LogicElementsUI::saveProject);
    
    m_ui->m_saveAsAction = new QAction("Save &As...", m_ui);
    m_ui->m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    m_ui->m_saveAsAction->setToolTip("Save Project As (Ctrl+Shift+S)");
    connect(m_ui->m_saveAsAction, &QAction::triggered, m_ui, &LogicElementsUI::saveProjectAs);

    m_ui->m_loadBoardConfigAction = new QAction("Load &Board Profile (.leconfig)...", m_ui);
    m_ui->m_loadBoardConfigAction->setToolTip("Load a board configuration file (.leconfig) to update pin maps, default aliases, limits, and custom nodes");
    connect(m_ui->m_loadBoardConfigAction, &QAction::triggered, m_ui, [this]() { m_ui->loadBoardConfig(); });

    m_ui->m_projectSettingsAction = new QAction("&Project Settings...", m_ui);
    m_ui->m_projectSettingsAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/project.svg"));
    m_ui->m_projectSettingsAction->setShortcut(QKeySequence("Ctrl+Alt+S"));
    m_ui->m_projectSettingsAction->setToolTip("Project Settings & Target Microcontroller (Ctrl+Alt+S)");
    connect(m_ui->m_projectSettingsAction, &QAction::triggered, m_ui, &LogicElementsUI::openProjectSettings);
    
    m_ui->m_exportAction = new QAction("&Export Circuit JSON...", m_ui);
    m_ui->m_exportAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/export.svg"));
    connect(m_ui->m_exportAction, &QAction::triggered, m_ui, &LogicElementsUI::exportConfiguration);

    m_ui->m_exportHeaderAction = new QAction("Export C Embedded &Header (.h)...", m_ui);
    connect(m_ui->m_exportHeaderAction, &QAction::triggered, m_ui, &LogicElementsUI::exportCHeader);

    m_ui->m_exportDisasmAction = new QAction("Export &Disassembly Listing...", m_ui);
    connect(m_ui->m_exportDisasmAction, &QAction::triggered, m_ui, &LogicElementsUI::exportDisassembly);

    m_ui->m_importBinaryAction = new QAction("&Import Binary Program (.lebin)...", m_ui);
    m_ui->m_importBinaryAction->setToolTip("Import a compiled .lebin binary file to inspect disassembly and flash usage");
    connect(m_ui->m_importBinaryAction, &QAction::triggered, m_ui, [this]() { m_ui->importBinaryProgram(); });

    m_ui->m_importCustomNodesAction = new QAction("Import Custom Nodes...", m_ui);
    connect(m_ui->m_importCustomNodesAction, &QAction::triggered, m_ui, &LogicElementsUI::importCustomNodes);

    m_ui->m_exportCustomNodesAction = new QAction("Export Board Custom Nodes...", m_ui);
    connect(m_ui->m_exportCustomNodesAction, &QAction::triggered, m_ui, &LogicElementsUI::exportCustomNodes);

    m_ui->m_optionsAction = new QAction("&Options...", m_ui);
    m_ui->m_optionsAction->setShortcut(QKeySequence("Ctrl+,"));
    m_ui->m_optionsAction->setToolTip("Configure application preferences, autosave, and storage options (Ctrl+,)");
    m_ui->m_optionsAction->setStatusTip("Configure application preferences, autosave, and storage options");
    connect(m_ui->m_optionsAction, &QAction::triggered, m_ui, &LogicElementsUI::openApplicationOptions);

    // Populate File menu
    QMenu* fileMenu = m_ui->menuBar()->addMenu("&File");
    fileMenu->addAction(m_ui->m_newAction);
    fileMenu->addAction(m_ui->m_openAction);
    m_ui->m_recentProjectsMenu = fileMenu->addMenu("Open &Recent");
    fileMenu->addAction(m_ui->m_saveAction);
    fileMenu->addAction(m_ui->m_saveAsAction);
    fileMenu->addAction(m_ui->m_loadBoardConfigAction);
    fileMenu->addAction(m_ui->m_projectSettingsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_importCustomNodesAction);
    fileMenu->addAction(m_ui->m_exportCustomNodesAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_exportAction);
    fileMenu->addAction(m_ui->m_exportHeaderAction);
    fileMenu->addAction(m_ui->m_exportDisasmAction);
    fileMenu->addAction(m_ui->m_importBinaryAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_optionsAction);
}

void MenuActionManager::setupEditMenuActions()
{
    m_ui->m_undoAction = new QAction("&Undo", m_ui);
    m_ui->m_undoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/undo.svg"));
    m_ui->m_undoAction->setShortcut(QKeySequence::Undo);
    m_ui->m_undoAction->setToolTip("Undo (Ctrl+Z)");
    m_ui->m_undoAction->setEnabled(false);
    connect(m_ui->m_undoAction, &QAction::triggered, m_ui, &LogicElementsUI::undo);
    
    m_ui->m_redoAction = new QAction("&Redo", m_ui);
    m_ui->m_redoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/redo.svg"));
    m_ui->m_redoAction->setShortcut(QKeySequence::Redo);
    m_ui->m_redoAction->setToolTip("Redo (Ctrl+Y)");
    m_ui->m_redoAction->setEnabled(false);
    connect(m_ui->m_redoAction, &QAction::triggered, m_ui, &LogicElementsUI::redo);

    m_ui->m_undoStack = m_ui->m_projectUndoController ? m_ui->m_projectUndoController->undoStack() : new QUndoStack(m_ui);
    m_ui->m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
    connect(m_ui->m_undoStack, &QUndoStack::canUndoChanged, m_ui->m_undoAction, &QAction::setEnabled);
    connect(m_ui->m_undoStack, &QUndoStack::canRedoChanged, m_ui->m_redoAction, &QAction::setEnabled);
    connect(m_ui->m_undoStack, &QUndoStack::undoTextChanged, m_ui, [this](const QString& text) {
        if (!m_ui->m_undoAction) return;
        if (text.isEmpty()) {
            m_ui->m_undoAction->setText("&Undo");
            m_ui->m_undoAction->setToolTip("Undo (Ctrl+Z)");
        } else {
            m_ui->m_undoAction->setText(QString("&Undo %1").arg(text));
            m_ui->m_undoAction->setToolTip(QString("Undo %1 (Ctrl+Z)").arg(text));
        }
    });
    connect(m_ui->m_undoStack, &QUndoStack::redoTextChanged, m_ui, [this](const QString& text) {
        if (!m_ui->m_redoAction) return;
        if (text.isEmpty()) {
            m_ui->m_redoAction->setText("&Redo");
            m_ui->m_redoAction->setToolTip("Redo (Ctrl+Y)");
        } else {
            m_ui->m_redoAction->setText(QString("&Redo %1").arg(text));
            m_ui->m_redoAction->setToolTip(QString("Redo %1 (Ctrl+Y)").arg(text));
        }
    });

    m_ui->m_exitModuleEditAction = new QAction("Exit Module Edit", m_ui);
    m_ui->m_exitModuleEditAction->setVisible(false);
    connect(m_ui->m_exitModuleEditAction, &QAction::triggered, m_ui, &LogicElementsUI::exitModuleEditMode);

    // Alignment and Organization Actions
    m_ui->m_alignLeftAction = new QAction("Align Left", m_ui);
    m_ui->m_alignLeftAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_left.svg"));
    m_ui->m_alignLeftAction->setShortcut(QKeySequence("Ctrl+Alt+Left"));
    m_ui->m_alignLeftAction->setToolTip("Align selected nodes to the leftmost edge (Ctrl+Alt+Left)");
    connect(m_ui->m_alignLeftAction, &QAction::triggered, m_ui, &LogicElementsUI::alignLeft);

    m_ui->m_alignRightAction = new QAction("Align Right", m_ui);
    m_ui->m_alignRightAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_right.svg"));
    m_ui->m_alignRightAction->setShortcut(QKeySequence("Ctrl+Alt+Right"));
    m_ui->m_alignRightAction->setToolTip("Align selected nodes to the rightmost edge (Ctrl+Alt+Right)");
    connect(m_ui->m_alignRightAction, &QAction::triggered, m_ui, &LogicElementsUI::alignRight);

    m_ui->m_alignTopAction = new QAction("Align Top", m_ui);
    m_ui->m_alignTopAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_top.svg"));
    m_ui->m_alignTopAction->setShortcut(QKeySequence("Ctrl+Alt+Up"));
    m_ui->m_alignTopAction->setToolTip("Align selected nodes to the topmost edge (Ctrl+Alt+Up)");
    connect(m_ui->m_alignTopAction, &QAction::triggered, m_ui, &LogicElementsUI::alignTop);

    m_ui->m_alignBottomAction = new QAction("Align Bottom", m_ui);
    m_ui->m_alignBottomAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_bottom.svg"));
    m_ui->m_alignBottomAction->setShortcut(QKeySequence("Ctrl+Alt+Down"));
    m_ui->m_alignBottomAction->setToolTip("Align selected nodes to the bottommost edge (Ctrl+Alt+Down)");
    connect(m_ui->m_alignBottomAction, &QAction::triggered, m_ui, &LogicElementsUI::alignBottom);

    m_ui->m_alignCenterHAction = new QAction("Align Centers Horizontally", m_ui);
    m_ui->m_alignCenterHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_h.svg"));
    m_ui->m_alignCenterHAction->setShortcut(QKeySequence("Ctrl+Alt+H"));
    m_ui->m_alignCenterHAction->setToolTip("Align centers of selected nodes horizontally (Ctrl+Alt+H)");
    connect(m_ui->m_alignCenterHAction, &QAction::triggered, m_ui, &LogicElementsUI::alignCenterH);

    m_ui->m_alignCenterVAction = new QAction("Align Centers Vertically", m_ui);
    m_ui->m_alignCenterVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_v.svg"));
    m_ui->m_alignCenterVAction->setShortcut(QKeySequence("Ctrl+Alt+V"));
    m_ui->m_alignCenterVAction->setToolTip("Align centers of selected nodes vertically (Ctrl+Alt+V)");
    connect(m_ui->m_alignCenterVAction, &QAction::triggered, m_ui, &LogicElementsUI::alignCenterV);

    m_ui->m_distributeHAction = new QAction("Distribute Horizontally", m_ui);
    m_ui->m_distributeHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_h.svg"));
    m_ui->m_distributeHAction->setToolTip("Equally space selected nodes horizontally");
    connect(m_ui->m_distributeHAction, &QAction::triggered, m_ui, &LogicElementsUI::distributeH);

    m_ui->m_distributeVAction = new QAction("Distribute Vertically", m_ui);
    m_ui->m_distributeVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_v.svg"));
    m_ui->m_distributeVAction->setToolTip("Equally space selected nodes vertically");
    connect(m_ui->m_distributeVAction, &QAction::triggered, m_ui, &LogicElementsUI::distributeV);

    m_ui->m_snapSelectedAction = new QAction("Snap Selection to Grid", m_ui);
    m_ui->m_snapSelectedAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/snap_selection.svg"));
    m_ui->m_snapSelectedAction->setShortcut(QKeySequence("Ctrl+Shift+G"));
    m_ui->m_snapSelectedAction->setToolTip("Snap all selected nodes to nearest grid lines (Ctrl+Shift+G)");
    connect(m_ui->m_snapSelectedAction, &QAction::triggered, m_ui, &LogicElementsUI::snapSelectedToGrid);

    // Edit menu
    QMenu* editMenu = m_ui->menuBar()->addMenu("&Edit");
    editMenu->addAction(m_ui->m_undoAction);
    editMenu->addAction(m_ui->m_redoAction);
    editMenu->addAction("Create Module from Selection...", QKeySequence("Ctrl+M"), m_ui, &LogicElementsUI::createModuleFromSelection);
    editMenu->addSeparator();

    QMenu* alignMenu = editMenu->addMenu("&Align");
    alignMenu->addAction(m_ui->m_alignLeftAction);
    alignMenu->addAction(m_ui->m_alignRightAction);
    alignMenu->addAction(m_ui->m_alignTopAction);
    alignMenu->addAction(m_ui->m_alignBottomAction);
    alignMenu->addSeparator();
    alignMenu->addAction(m_ui->m_alignCenterHAction);
    alignMenu->addAction(m_ui->m_alignCenterVAction);

    QMenu* distMenu = editMenu->addMenu("&Distribute");
    distMenu->addAction(m_ui->m_distributeHAction);
    distMenu->addAction(m_ui->m_distributeVAction);

    editMenu->addSeparator();
    editMenu->addAction(m_ui->m_snapSelectedAction);
}

void MenuActionManager::setupViewMenuActions()
{
    m_ui->m_zoomInAction = new QAction("Zoom &In", m_ui);
    m_ui->m_zoomInAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_in.svg"));
    m_ui->m_zoomInAction->setShortcut(QKeySequence::ZoomIn);
    m_ui->m_zoomInAction->setToolTip("Zoom In (Ctrl++)");
    connect(m_ui->m_zoomInAction, &QAction::triggered, m_ui, &LogicElementsUI::zoomIn);
    
    m_ui->m_zoomOutAction = new QAction("Zoom &Out", m_ui);
    m_ui->m_zoomOutAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_out.svg"));
    m_ui->m_zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    m_ui->m_zoomOutAction->setToolTip("Zoom Out (Ctrl+-)");
    connect(m_ui->m_zoomOutAction, &QAction::triggered, m_ui, &LogicElementsUI::zoomOut);
    
    m_ui->m_zoomFitAction = new QAction("Zoom to &Fit", m_ui);
    m_ui->m_zoomFitAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/zoom_fit.svg"));
    m_ui->m_zoomFitAction->setToolTip("Fit Circuit in View");
    connect(m_ui->m_zoomFitAction, &QAction::triggered, m_ui, &LogicElementsUI::zoomFit);
    
    m_ui->m_toggleGridAction = new QAction("Show &Grid", m_ui);
    m_ui->m_toggleGridAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/grid.svg"));
    m_ui->m_toggleGridAction->setCheckable(true);
    m_ui->m_toggleGridAction->setChecked(true);
    m_ui->m_toggleGridAction->setToolTip("Toggle Grid Visibility");
    connect(m_ui->m_toggleGridAction, &QAction::triggered, m_ui, &LogicElementsUI::toggleGrid);
    
    m_ui->m_toggleSnapAction = new QAction("&Snap to Grid", m_ui);
    m_ui->m_toggleSnapAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/snap.svg"));
    m_ui->m_toggleSnapAction->setCheckable(true);
    m_ui->m_toggleSnapAction->setChecked(true);
    m_ui->m_toggleSnapAction->setToolTip("Toggle Grid Snapping");
    connect(m_ui->m_toggleSnapAction, &QAction::triggered, m_ui, &LogicElementsUI::toggleSnapToGrid);

    // Layer Overlay Actions
    m_ui->m_layerActionGroup = new QActionGroup(m_ui);
    m_ui->m_layerActionGroup->setExclusive(true);

    m_ui->m_layerNormalAction = new QAction("&Normal View", m_ui);
    m_ui->m_layerNormalAction->setCheckable(true);
    m_ui->m_layerNormalAction->setChecked(true);
    m_ui->m_layerNormalAction->setActionGroup(m_ui->m_layerActionGroup);
    m_ui->m_layerNormalAction->setToolTip("Standard schematic view with all elements rendered normally");
    connect(m_ui->m_layerNormalAction, &QAction::triggered, m_ui, [this]() { m_ui->setOverlayMode(OverlayMode::Normal); });

    m_ui->m_layerSerAction = new QAction("&SER Overlay (Sequence of Events)", m_ui);
    m_ui->m_layerSerAction->setCheckable(true);
    m_ui->m_layerSerAction->setActionGroup(m_ui->m_layerActionGroup);
    m_ui->m_layerSerAction->setToolTip("Highlight all registers and I/O channels monitored by the Sequence of Events Recorder (SER)");
    connect(m_ui->m_layerSerAction, &QAction::triggered, m_ui, [this]() { m_ui->setOverlayMode(OverlayMode::SER); });

    m_ui->m_layerEventRec1Action = new QAction("Event Recorder Level &1 (Fast)", m_ui);
    m_ui->m_layerEventRec1Action->setCheckable(true);
    m_ui->m_layerEventRec1Action->setActionGroup(m_ui->m_layerActionGroup);
    m_ui->m_layerEventRec1Action->setToolTip("Highlight Event Recorder Level 1 channels");
    connect(m_ui->m_layerEventRec1Action, &QAction::triggered, m_ui, [this]() { m_ui->setOverlayMode(OverlayMode::EventRecorderLevel1); });

    m_ui->m_layerEventRec2Action = new QAction("Event Recorder Level &2 (Medium)", m_ui);
    m_ui->m_layerEventRec2Action->setCheckable(true);
    m_ui->m_layerEventRec2Action->setActionGroup(m_ui->m_layerActionGroup);
    m_ui->m_layerEventRec2Action->setToolTip("Highlight Event Recorder Level 2 channels");
    connect(m_ui->m_layerEventRec2Action, &QAction::triggered, m_ui, [this]() { m_ui->setOverlayMode(OverlayMode::EventRecorderLevel2); });

    m_ui->m_layerEventRec3Action = new QAction("Event Recorder Level &3 (Slow)", m_ui);
    m_ui->m_layerEventRec3Action->setCheckable(true);
    m_ui->m_layerEventRec3Action->setActionGroup(m_ui->m_layerActionGroup);
    m_ui->m_layerEventRec3Action->setToolTip("Highlight Event Recorder Level 3 channels");
    connect(m_ui->m_layerEventRec3Action, &QAction::triggered, m_ui, [this]() { m_ui->setOverlayMode(OverlayMode::EventRecorderLevel3); });

    m_ui->m_openSerAction = new QAction("Sequence of Events (&SER) Viewer...", m_ui);
    m_ui->m_openSerAction->setShortcut(QKeySequence("Ctrl+Shift+S"));
    m_ui->m_openSerAction->setToolTip("Open the Sequence of Events Recorder (SER) real-time grid viewer and session manager");
    connect(m_ui->m_openSerAction, &QAction::triggered, m_ui, &LogicElementsUI::openSerViewer);

    m_ui->m_openEventViewerAction = new QAction("&Event Recorder (Oscillography) Viewer...", m_ui);
    m_ui->m_openEventViewerAction->setShortcut(QKeySequence("Ctrl+Shift+E"));
    m_ui->m_openEventViewerAction->setToolTip("Open the Event Recorder multi-level waveform viewer and session manager");
    connect(m_ui->m_openEventViewerAction, &QAction::triggered, m_ui, &LogicElementsUI::openEventViewer);

    // View menu
    QMenu* viewMenu = m_ui->menuBar()->addMenu("&View");
    m_ui->m_viewMenu = viewMenu;
    viewMenu->addAction(m_ui->m_zoomInAction);
    viewMenu->addAction(m_ui->m_zoomOutAction);
    viewMenu->addAction(m_ui->m_zoomFitAction);
    viewMenu->addSeparator();
    viewMenu->addAction(m_ui->m_toggleGridAction);

    QMenu* gridStyleMenu = viewMenu->addMenu("&Grid Style");
    m_ui->m_gridStyleActionGroup = new QActionGroup(m_ui);
    m_ui->m_gridStyleActionGroup->setExclusive(true);

    m_ui->m_gridLinesAction = gridStyleMenu->addAction("Grid &Lines", m_ui, [this]() {
        m_ui->setGridStyle(AppSettings::GridStyle::Lines);
    });
    m_ui->m_gridLinesAction->setCheckable(true);
    m_ui->m_gridStyleActionGroup->addAction(m_ui->m_gridLinesAction);

    m_ui->m_gridPointsAction = gridStyleMenu->addAction("Grid &Points", m_ui, [this]() {
        m_ui->setGridStyle(AppSettings::GridStyle::Points);
    });
    m_ui->m_gridPointsAction->setCheckable(true);
    m_ui->m_gridStyleActionGroup->addAction(m_ui->m_gridPointsAction);

    m_ui->m_gridBothAction = gridStyleMenu->addAction("&Lines && Points", m_ui, [this]() {
        m_ui->setGridStyle(AppSettings::GridStyle::LinesAndPoints);
    });
    m_ui->m_gridBothAction->setCheckable(true);
    m_ui->m_gridStyleActionGroup->addAction(m_ui->m_gridBothAction);

    AppSettings::GridStyle curGridStyle = AppSettings::gridStyle();
    if (curGridStyle == AppSettings::GridStyle::Points) {
        m_ui->m_gridPointsAction->setChecked(true);
    } else if (curGridStyle == AppSettings::GridStyle::LinesAndPoints) {
        m_ui->m_gridBothAction->setChecked(true);
    } else {
        m_ui->m_gridLinesAction->setChecked(true);
    }

    viewMenu->addAction(m_ui->m_toggleSnapAction);
    viewMenu->addSeparator();

    // Panels Submenu & Tool Windows
    m_ui->m_panelsMenu = viewMenu->addMenu("&Panels");

    m_ui->m_propertiesDockAction = new QAction("&Properties Panel", m_ui);
    m_ui->m_propertiesDockAction->setCheckable(true);
    m_ui->m_propertiesDockAction->setShortcut(QKeySequence(Qt::Key_F4));
    m_ui->m_propertiesDockAction->setStatusTip("Toggle or display the Properties Inspector panel (F4)");
    connect(m_ui->m_propertiesDockAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_propertiesDock && m_ui->m_propertiesDock->isVisible() && m_ui->m_rightTabWidget && m_ui->m_rightTabWidget->currentWidget() == m_ui->m_propertiesPanel) {
            m_ui->m_propertiesDock->hide();
        } else {
            m_ui->showPropertiesPanel();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_propertiesDockAction);

    m_ui->m_nodePaletteDockAction = new QAction("Logic &Elements Catalog", m_ui);
    m_ui->m_nodePaletteDockAction->setCheckable(true);
    m_ui->m_nodePaletteDockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    m_ui->m_nodePaletteDockAction->setStatusTip("Toggle the Logic Elements Catalog palette (Ctrl+Alt+C)");
    connect(m_ui->m_nodePaletteDockAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_nodePaletteDock) {
            m_ui->m_nodePaletteDock->setVisible(!m_ui->m_nodePaletteDock->isVisible());
            if (m_ui->m_nodePaletteDock->isVisible()) m_ui->m_nodePaletteDock->raise();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_nodePaletteDockAction);

    m_ui->m_boardPanelAction = new QAction("&Target Hardware && Pins", m_ui);
    m_ui->m_boardPanelAction->setCheckable(true);
    m_ui->m_boardPanelAction->setStatusTip("Display the Target Board and Hardware Configuration panel");
    connect(m_ui->m_boardPanelAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_propertiesDock && m_ui->m_propertiesDock->isVisible() && m_ui->m_rightTabWidget && m_ui->m_rightTabWidget->currentWidget() == m_ui->m_boardPanel) {
            m_ui->m_propertiesDock->hide();
        } else {
            m_ui->showBoardPanel();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_boardPanelAction);

    m_ui->m_variablePanelAction = new QAction("Project &Variables", m_ui);
    m_ui->m_variablePanelAction->setCheckable(true);
    m_ui->m_variablePanelAction->setStatusTip("Display the Project Variables and Binding panel");
    connect(m_ui->m_variablePanelAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_propertiesDock && m_ui->m_propertiesDock->isVisible() && m_ui->m_rightTabWidget && m_ui->m_rightTabWidget->currentWidget() == m_ui->m_variablePanel) {
            m_ui->m_propertiesDock->hide();
        } else {
            m_ui->showVariablePanel();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_variablePanelAction);

    m_ui->m_panelsMenu->addSeparator();

    m_ui->m_consoleDockAction = new QAction("&System Log", m_ui);
    m_ui->m_consoleDockAction->setCheckable(true);
    m_ui->m_consoleDockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_L));
    m_ui->m_consoleDockAction->setStatusTip("Toggle the System Log and Compilation Console (Ctrl+Alt+L)");
    connect(m_ui->m_consoleDockAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_consoleDock) {
            m_ui->m_consoleDock->setVisible(!m_ui->m_consoleDock->isVisible());
            if (m_ui->m_consoleDock->isVisible()) m_ui->m_consoleDock->raise();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_consoleDockAction);

    m_ui->m_disasmDockAction = new QAction("&Disassembly (.lebin)", m_ui);
    m_ui->m_disasmDockAction->setCheckable(true);
    m_ui->m_disasmDockAction->setStatusTip("Toggle the Bytecode Disassembly panel");
    connect(m_ui->m_disasmDockAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_disasmDock) {
            m_ui->m_disasmDock->setVisible(!m_ui->m_disasmDock->isVisible());
            if (m_ui->m_disasmDock->isVisible()) m_ui->m_disasmDock->raise();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_disasmDockAction);

    m_ui->m_terminalDockAction = new QAction("Interactive Microcontroller &CLI", m_ui);
    m_ui->m_terminalDockAction->setCheckable(true);
    m_ui->m_terminalDockAction->setStatusTip("Toggle the Interactive Microcontroller CLI serial terminal");
    connect(m_ui->m_terminalDockAction, &QAction::triggered, m_ui, [this]() {
        if (m_ui->m_terminalDock) {
            m_ui->m_terminalDock->setVisible(!m_ui->m_terminalDock->isVisible());
            if (m_ui->m_terminalDock->isVisible()) m_ui->m_terminalDock->raise();
        }
    });
    m_ui->m_panelsMenu->addAction(m_ui->m_terminalDockAction);

    m_ui->m_panelsMenu->addSeparator();

    m_ui->m_resetLayoutAction = new QAction("&Reset Dock Layout to Default", m_ui);
    m_ui->m_resetLayoutAction->setStatusTip("Restore all dock panels and tool windows to their default arrangement");
    connect(m_ui->m_resetLayoutAction, &QAction::triggered, m_ui, [this]() { m_ui->resetDockLayout(); });
    m_ui->m_panelsMenu->addAction(m_ui->m_resetLayoutAction);

    // Direct items on View menu for top-level access
    viewMenu->addAction(m_ui->m_propertiesDockAction);
    viewMenu->addAction(m_ui->m_nodePaletteDockAction);
    viewMenu->addAction(m_ui->m_consoleDockAction);
    viewMenu->addSeparator();

    QMenu* layerMenu = viewMenu->addMenu("&Layer Overlay");
    layerMenu->addAction(m_ui->m_layerNormalAction);
    layerMenu->addAction(m_ui->m_layerSerAction);
    layerMenu->addSeparator();
    layerMenu->addAction(m_ui->m_layerEventRec1Action);
    layerMenu->addAction(m_ui->m_layerEventRec2Action);
    layerMenu->addAction(m_ui->m_layerEventRec3Action);

    viewMenu->addSeparator();
    viewMenu->addAction(m_ui->m_openSerAction);
    viewMenu->addAction(m_ui->m_openEventViewerAction);
}

void MenuActionManager::setupMicrocontrollerMenuActions()
{
    QMenu* hwMenu = m_ui->menuBar()->addMenu("&Microcontroller");
    hwMenu->addAction("Compile Circuit", QKeySequence(Qt::Key_F7), m_ui, &LogicElementsUI::compileCircuit);
    hwMenu->addAction("Upload to Flash", QKeySequence(Qt::Key_F5), m_ui, &LogicElementsUI::uploadCircuit);
    hwMenu->addAction("Run SIL Simulation (Desktop)", QKeySequence(Qt::Key_F6), m_ui, &LogicElementsUI::runSilSimulation);
    hwMenu->addAction(m_ui->m_loadBoardConfigAction);
    hwMenu->addAction(m_ui->m_importBinaryAction);
    hwMenu->addSeparator();
    hwMenu->addAction("Start PLC", m_ui, &LogicElementsUI::onRunClicked);
    hwMenu->addAction("Stop PLC", m_ui, &LogicElementsUI::onStopClicked);
    hwMenu->addAction("Reset PLC", m_ui, &LogicElementsUI::onResetClicked);
    hwMenu->addSeparator();
    hwMenu->addAction(m_ui->m_openSerAction);
    hwMenu->addAction(m_ui->m_openEventViewerAction);
}

void MenuActionManager::setupHelpMenuActions()
{
    QMenu* helpMenu = m_ui->menuBar()->addMenu("&Help");
    helpMenu->addAction("User Manual and Getting Started Guide", QKeySequence(Qt::Key_F1), m_ui, &LogicElementsUI::openUserManual);
    helpMenu->addAction("Element Reference Guide", m_ui, &LogicElementsUI::openDocumentation);
    helpMenu->addSeparator();
    helpMenu->addAction("DSP & Electrical Protection Guide", m_ui, &LogicElementsUI::openDspProtectionGuide);
    helpMenu->addAction("Hierarchical Modules & Variables Guide", m_ui, &LogicElementsUI::openModulesGuide);
    helpMenu->addAction("Compiler & VM Architecture Guide", m_ui, &LogicElementsUI::openCompilerGuide);
    helpMenu->addAction("Target Microcontroller Platforms & Hardware", m_ui, &LogicElementsUI::openPlatformGuide);
    helpMenu->addAction("Custom Peripheral Nodes Guide", m_ui, &LogicElementsUI::openCustomNodesGuide);
    helpMenu->addAction("Board Profiles & Communications Guide", m_ui, &LogicElementsUI::openBoardProfilesGuide);
    helpMenu->addSeparator();
    helpMenu->addAction("Open Documentation Folder...", m_ui, &LogicElementsUI::openDocsFolder);
    helpMenu->addAction("About LogicElements...", m_ui, &LogicElementsUI::openAboutDialog);
}
