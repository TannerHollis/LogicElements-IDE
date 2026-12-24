#include "stdafx.h"
#include "DockLayoutManager.h"
#include "IdeActions.h"
#include "../boards/BoardPanel.h"
#include "../models/ProjectModel.h"
#include "../panels/ConsolePanel.h"
#include "../panels/HistoryPanel.h"
#include "../panels/InspectorDockWidget.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../settings/AppSettings.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "../widgets/TitleBar.h"

#include <QtCore/QSettings>
#include <QtCore/QCoreApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>

DockLayoutManager::DockLayoutManager(IdeWindow* window, const IdeActions& actions, ProjectModel* project, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_actions(actions)
{
    setupPalette(project);
    setupInspector(project);
    setupBottomDocks();
    m_panels.palette->setBoardProfile(m_panels.board->currentProfile());
    connectActions();
    updateDockActionStates();
}

QDockWidget* DockLayoutManager::propertiesDock() const
{
    return m_propertiesDock;
}

QDockWidget* DockLayoutManager::addDock(Qt::DockWidgetArea area, const QString& title, const QString& name, QWidget* content)
{
    auto* dock = new QDockWidget(title, m_window);
    dock->setObjectName(name); // the saved layout knows the dock by this
    dock->setWidget(content);
    m_window->addDockWidget(area, dock);
    return dock;
}

void DockLayoutManager::setupPalette(ProjectModel* project)
{
    m_panels.palette = new NodePalettePanel(m_window);
    m_panels.palette->setProjectModel(project);
    m_nodePaletteDock = addDock(Qt::LeftDockWidgetArea, "Logic Elements Catalog", "NodePaletteDock", m_panels.palette);
}

void DockLayoutManager::setupInspector(ProjectModel* project)
{
    m_propertiesDock = new InspectorDockWidget("Inspector", m_window);
    m_propertiesDock->setObjectName("PropertiesDock");
    m_rightTabWidget = new InspectorTabWidget(m_propertiesDock);
    m_rightTabWidget->setDocumentMode(true);

    m_panels.properties = new PropertiesPanel(m_rightTabWidget);
    m_panels.board = new BoardPanel(m_rightTabWidget);
    m_panels.variables = new VariablePanel(project->variables(), m_rightTabWidget);
    m_panels.history = new HistoryPanel(m_rightTabWidget);
    m_rightTabWidget->addTab(m_panels.properties, "Properties");
    m_rightTabWidget->addTab(m_panels.board, "Target Board");
    m_rightTabWidget->addTab(m_panels.variables, "Variables");
    m_rightTabWidget->addTab(m_panels.history, "History");

    m_propertiesDock->setWidget(m_rightTabWidget);
    m_window->addDockWidget(Qt::RightDockWidgetArea, m_propertiesDock);
    m_window->resizeDocks({m_propertiesDock}, {340}, Qt::Horizontal);

    m_panels.properties->setBoardProfile(m_panels.board->currentProfile());
    m_panels.properties->setScanRateHz(project->scanRateHz());
}

void DockLayoutManager::setupBottomDocks()
{
    m_panels.console = new ConsolePanel(m_window);
    m_consoleDock = addDock(Qt::BottomDockWidgetArea, "System Log", "ConsoleDock", m_panels.console);
    m_panels.disassembly = new InteractiveDisassemblyViewer(m_window);
    m_disasmDock = addDock(Qt::BottomDockWidgetArea, "Disassembly (.lebin)", "DisasmDock", m_panels.disassembly);
    m_terminalDock = addDock(Qt::BottomDockWidgetArea, "Interactive Microcontroller CLI", "TerminalDock", createTerminal());

    m_window->tabifyDockWidget(m_consoleDock, m_disasmDock);
    m_window->tabifyDockWidget(m_disasmDock, m_terminalDock);
    m_consoleDock->raise();
}

QWidget* DockLayoutManager::createTerminal()
{
    auto* terminal = new QWidget(m_window);
    auto* layout = new QVBoxLayout(terminal);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    m_panels.terminalOutput = new QTextEdit(terminal);
    m_panels.terminalOutput->setReadOnly(true);
    m_panels.terminalOutput->setFontFamily("Courier New");
    m_panels.terminalOutput->setPlaceholderText("Live serial terminal output (type 'help', 'status', 'io', 'slots', etc.)");
    layout->addWidget(m_panels.terminalOutput);

    auto* commandLine = new QHBoxLayout();
    m_panels.terminalInput = new QLineEdit(terminal);
    m_panels.terminalInput->setPlaceholderText("Enter command...");
    connect(m_panels.terminalInput, &QLineEdit::returnPressed, this, &DockLayoutManager::terminalCommandEntered);
    auto* sendButton = new QPushButton("Send", terminal);
    connect(sendButton, &QPushButton::clicked, this, &DockLayoutManager::terminalCommandEntered);
    commandLine->addWidget(m_panels.terminalInput);
    commandLine->addWidget(sendButton);
    layout->addLayout(commandLine);
    return terminal;
}

void DockLayoutManager::connectActions()
{
    connect(m_actions.propertiesPanel, &QAction::triggered, this, [this] { togglePanel(m_panels.properties); });
    connect(m_actions.boardPanel, &QAction::triggered, this, [this] { togglePanel(m_panels.board); });
    connect(m_actions.variablePanel, &QAction::triggered, this, [this] { togglePanel(m_panels.variables); });
    connect(m_actions.historyPanel, &QAction::triggered, this, [this] { togglePanel(m_panels.history); });

    const auto toggles = [this](QAction* action, QDockWidget* dock) {
        connect(action, &QAction::triggered, this, [dock] {
            dock->setVisible(!dock->isVisible());
            if (dock->isVisible()) dock->raise();
        });
    };
    toggles(m_actions.palettePanel, m_nodePaletteDock);
    toggles(m_actions.consolePanel, m_consoleDock);
    toggles(m_actions.disassemblyPanel, m_disasmDock);
    toggles(m_actions.terminalPanel, m_terminalDock);
    connect(m_actions.resetLayout, &QAction::triggered, this, &DockLayoutManager::resetDockLayout);

    // A dock can also be closed or brought to the front without its action
    for (QDockWidget* dock : {m_nodePaletteDock, propertiesDock(), m_consoleDock, m_disasmDock, m_terminalDock}) {
        connect(dock, &QDockWidget::visibilityChanged, this, &DockLayoutManager::updateDockActionStates);
    }
    connect(m_rightTabWidget, &QTabWidget::currentChanged, this, &DockLayoutManager::updateDockActionStates);
}

void DockLayoutManager::showPropertiesPanel() { showPanel(m_panels.properties); }
void DockLayoutManager::showBoardPanel() { showPanel(m_panels.board); }
void DockLayoutManager::showVariablePanel() { showPanel(m_panels.variables); }
void DockLayoutManager::showHistoryPanel() { showPanel(m_panels.history); }

void DockLayoutManager::togglePanel(QWidget* panel)
{
    if (m_propertiesDock->isVisible() && m_rightTabWidget->currentWidget() == panel) m_propertiesDock->hide();
    else showPanel(panel);
}

void DockLayoutManager::showPanel(QWidget* panel)
{
    m_propertiesDock->show();
    m_propertiesDock->raise();
    m_rightTabWidget->setCurrentWidget(panel);
    updateDockActionStates();
}

void DockLayoutManager::inspect(NodeBase* node)
{
    m_panels.properties->setNode(node);
    m_rightTabWidget->setCurrentWidget(m_panels.properties);
}

void DockLayoutManager::resetDockLayout()
{
    for (QDockWidget* dock : {m_nodePaletteDock, propertiesDock(), m_consoleDock}) {
        if (dock->isFloating()) dock->setFloating(false);
        dock->show();
        dock->raise();
    }
    m_rightTabWidget->setCurrentWidget(m_panels.properties);
    m_window->resizeDocks({m_propertiesDock}, {340}, Qt::Horizontal);
    updateDockActionStates();
    m_panels.console->logInfo("Restored window and dock panel layout to default arrangement.");
}

void DockLayoutManager::updateDockActionStates()
{
    const auto shows = [this](QWidget* panel) { return !m_propertiesDock->isHidden() && m_rightTabWidget->currentWidget() == panel; };
    m_actions.propertiesPanel->setChecked(shows(m_panels.properties));
    m_actions.boardPanel->setChecked(shows(m_panels.board));
    m_actions.variablePanel->setChecked(shows(m_panels.variables));
    m_actions.historyPanel->setChecked(shows(m_panels.history));
    m_actions.palettePanel->setChecked(!m_nodePaletteDock->isHidden());
    m_actions.consolePanel->setChecked(!m_consoleDock->isHidden());
    m_actions.disassemblyPanel->setChecked(!m_disasmDock->isHidden());
    m_actions.terminalPanel->setChecked(!m_terminalDock->isHidden());
}

void DockLayoutManager::keepInspectorWidth()
{
    if (m_resizingInspector) return;
    m_resizingInspector = true;
    if (!m_propertiesDock->isFloating() && m_propertiesDock->isVisible() && m_propertiesDock->userWidth() >= 180) {
        m_window->resizeDocks({m_propertiesDock}, {m_propertiesDock->userWidth()}, Qt::Horizontal);
    }
    m_resizingInspector = false;
}

void DockLayoutManager::saveWindowStateAndGeometry()
{
    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsIDE");

    QByteArray geom = m_window->savePlace();
    QByteArray state = m_window->saveState();

    iniSettings.setValue("geometry", geom);
    iniSettings.setValue("windowState", state);
    regSettings.setValue("geometry", geom);
    regSettings.setValue("windowState", state);

    if (!m_window->isMinimized()) {
        iniSettings.setValue("windowPos", m_window->pos());
        iniSettings.setValue("windowSize", m_window->size());
        regSettings.setValue("windowPos", m_window->pos());
        regSettings.setValue("windowSize", m_window->size());
    }
    iniSettings.setValue("isMaximized", m_window->isMaximized());
    regSettings.setValue("isMaximized", m_window->isMaximized());
    iniSettings.sync();
}

void DockLayoutManager::restoreWindowStateAndGeometry()
{
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (isTestRun) {
        m_window->resize(1400, 900);
        return;
    }

    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsIDE");

    QByteArray geom = iniSettings.value("geometry").toByteArray();
    if (geom.isEmpty()) {
        geom = regSettings.value("geometry").toByteArray();
    }
    if (!geom.isEmpty()) {
        m_window->restorePlace(geom);
    } else {
        QVariant sizeVal = iniSettings.contains("windowSize") ? iniSettings.value("windowSize") : regSettings.value("windowSize");
        if (sizeVal.isValid()) {
            m_window->resize(sizeVal.toSize());
        } else {
            m_window->resize(1400, 900);
        }
        QVariant posVal = iniSettings.contains("windowPos") ? iniSettings.value("windowPos") : regSettings.value("windowPos");
        if (posVal.isValid()) {
            m_window->move(posVal.toPoint());
        }
        bool isMax = iniSettings.contains("isMaximized") ? iniSettings.value("isMaximized").toBool() : regSettings.value("isMaximized", false).toBool();
        if (isMax) {
            m_window->setMaximized(true);
        }
    }
    QByteArray state = iniSettings.value("windowState").toByteArray();
    if (state.isEmpty()) {
        state = regSettings.value("windowState").toByteArray();
    }
    if (!state.isEmpty()) {
        m_window->restoreState(state);
    }
}
