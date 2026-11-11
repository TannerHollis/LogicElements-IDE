#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsUI.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>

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
        m_ui->gridLinesAction()->setChecked(true); // fallback or direct check
        if (m_ui->m_gridLinesAction) m_ui->m_gridLinesAction->setChecked(true);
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
