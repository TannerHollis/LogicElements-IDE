#include "stdafx.h"
#include "MenuActionManager.h"
#include "../settings/AppSettings.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>

void MenuActionManager::setupViewMenu()
{
    IdeActions& a = m_actions;
    a.zoomIn = add("Zoom &In", "Zoom In (Ctrl++)", QKeySequence::ZoomIn, "zoom_in");
    a.zoomOut = add("Zoom &Out", "Zoom Out (Ctrl+-)", QKeySequence::ZoomOut, "zoom_out");
    a.zoomFit = add("Zoom to &Fit", "Fit Circuit in View", QKeySequence(), "zoom_fit");
    createGridActions();
    createLayerActions();
    createViewerActions();
    createPanelActions();

    m_viewMenu = m_window->menuBar()->addMenu("&View");
    m_viewMenu->addActions({a.zoomIn, a.zoomOut, a.zoomFit});
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(a.showGrid);
    fillGridStyleMenu(m_viewMenu->addMenu("&Grid Style"));
    m_viewMenu->addAction(a.snapToGrid);
    m_viewMenu->addSeparator();

    m_panelsMenu = m_viewMenu->addMenu("&Panels");
    fillPanelsMenu();
    // The panels that are opened most are in the View menu too
    m_viewMenu->addActions({a.propertiesPanel, a.palettePanel, a.consolePanel});
    m_viewMenu->addSeparator();

    fillLayerMenu(m_viewMenu->addMenu("&Layer Overlay"));
    m_viewMenu->addSeparator();
    m_viewMenu->addActions({a.openSer, a.openEvents});
}

void MenuActionManager::createGridActions()
{
    IdeActions& a = m_actions;
    a.showGrid = add("Show &Grid", "Toggle Grid Visibility", QKeySequence(), "grid");
    a.snapToGrid = add("&Snap to Grid", "Toggle Grid Snapping", QKeySequence(), "snap");
    for (QAction* toggle : {a.showGrid, a.snapToGrid}) {
        toggle->setCheckable(true);
        toggle->setChecked(true);
    }

    auto* styles = new QActionGroup(m_window);
    styles->setExclusive(true);
    a.gridLines = addCheckable("Grid &Lines", styles);
    a.gridPoints = addCheckable("Grid &Points", styles);
    a.gridBoth = addCheckable("&Lines && Points", styles);
    switch (AppSettings::gridStyle()) {
    case AppSettings::GridStyle::Points: a.gridPoints->setChecked(true); break;
    case AppSettings::GridStyle::LinesAndPoints: a.gridBoth->setChecked(true); break;
    default: a.gridLines->setChecked(true); break;
    }
}

void MenuActionManager::createLayerActions()
{
    IdeActions& a = m_actions;
    auto* layers = new QActionGroup(m_window);
    layers->setExclusive(true);

    a.layerNormal = addCheckable("&Normal View", layers);
    a.layerNormal->setChecked(true);
    a.layerNormal->setToolTip("Standard schematic view with all elements rendered normally");
    a.layerSer = addCheckable("&SER Overlay (Sequence of Events)", layers);
    a.layerSer->setToolTip("Highlight all registers and I/O channels monitored by the Sequence of Events Recorder (SER)");
    a.layerEvents1 = addCheckable("Event Recorder Level &1 (Fast)", layers);
    a.layerEvents1->setToolTip("Highlight Event Recorder Level 1 channels");
    a.layerEvents2 = addCheckable("Event Recorder Level &2 (Medium)", layers);
    a.layerEvents2->setToolTip("Highlight Event Recorder Level 2 channels");
    a.layerEvents3 = addCheckable("Event Recorder Level &3 (Slow)", layers);
    a.layerEvents3->setToolTip("Highlight Event Recorder Level 3 channels");
}

void MenuActionManager::createViewerActions()
{
    m_actions.openSer = add("Sequence of Events (&SER) Viewer...",
                            "Open the Sequence of Events Recorder (SER) real-time grid viewer and session manager", QKeySequence("Ctrl+Shift+S"));
    m_actions.openEvents = add("&Event Recorder (Oscillography) Viewer...",
                               "Open the Event Recorder multi-level waveform viewer and session manager", QKeySequence("Ctrl+Shift+E"));
}

void MenuActionManager::createPanelActions()
{
    const auto panel = [this](const QString& text, const QString& statusTip, const QKeySequence& shortcut = QKeySequence()) {
        QAction* action = addCheckable(text);
        action->setStatusTip(statusTip);
        if (!shortcut.isEmpty()) action->setShortcut(shortcut);
        return action;
    };
    IdeActions& a = m_actions;
    a.propertiesPanel = panel("&Properties Panel", "Toggle or display the Properties Inspector panel (F4)", QKeySequence(Qt::Key_F4));
    a.palettePanel = panel("Logic &Elements Catalog", "Toggle the Logic Elements Catalog palette (Ctrl+Alt+C)", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    a.boardPanel = panel("&Target Hardware && Pins", "Display the Target Board and Hardware Configuration panel");
    a.variablePanel = panel("Project &Variables", "Display the Project Variables and Binding panel");
    a.historyPanel = panel("&History", "Display what was done in the project, and when it was saved");
    a.consolePanel = panel("&System Log", "Toggle the System Log and Compilation Console (Ctrl+Alt+L)", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_L));
    a.disassemblyPanel = panel("&Disassembly (.lebin)", "Toggle the Bytecode Disassembly panel");
    a.terminalPanel = panel("Interactive Microcontroller &CLI", "Toggle the Interactive Microcontroller CLI serial terminal");
    a.resetLayout = add("&Reset Dock Layout to Default");
    a.resetLayout->setStatusTip("Restore all dock panels and tool windows to their default arrangement");
}

void MenuActionManager::fillGridStyleMenu(QMenu* menu)
{
    menu->addActions({m_actions.gridLines, m_actions.gridPoints, m_actions.gridBoth});
}

void MenuActionManager::fillPanelsMenu()
{
    const IdeActions& a = m_actions;
    m_panelsMenu->addActions({a.propertiesPanel, a.palettePanel, a.boardPanel, a.variablePanel, a.historyPanel});
    m_panelsMenu->addSeparator();
    m_panelsMenu->addActions({a.consolePanel, a.disassemblyPanel, a.terminalPanel});
    m_panelsMenu->addSeparator();
    m_panelsMenu->addAction(a.resetLayout);
}

void MenuActionManager::fillLayerMenu(QMenu* menu)
{
    menu->addActions({m_actions.layerNormal, m_actions.layerSer});
    menu->addSeparator();
    menu->addActions({m_actions.layerEvents1, m_actions.layerEvents2, m_actions.layerEvents3});
}
