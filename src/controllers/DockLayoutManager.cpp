#include "stdafx.h"
#include "DockLayoutManager.h"
#include "LogicElementsIDE.h"
#include "../settings/AppSettings.h"
#include "src/panels/InspectorDockWidget.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/models/ProjectModel.h"

#include <QtCore/QSettings>
#include <QtCore/QCoreApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>

DockLayoutManager::DockLayoutManager(LogicElementsIDE* ui, QObject* parent)
    : QObject(parent)
    , m_ui(ui)
{
}

void DockLayoutManager::setupDockWidgets()
{
    if (!m_ui) return;

    // 1. Left Docks: Logic Elements Catalog
    m_ui->m_projectTreeDock = nullptr;
    m_ui->m_projectTreePanel = nullptr;

    m_ui->m_nodePaletteDock = new QDockWidget("Logic Elements Catalog", m_ui);
    m_ui->m_nodePaletteDock->setObjectName("NodePaletteDock");
    m_ui->m_nodePalettePanel = new NodePalettePanel(m_ui);
    m_ui->m_nodePalettePanel->setProjectModel(m_ui->m_projectModel);
    m_ui->m_nodePaletteDock->setWidget(m_ui->m_nodePalettePanel);
    m_ui->addDockWidget(Qt::LeftDockWidgetArea, m_ui->m_nodePaletteDock);

    // 2. Right Dock: Tabbed Panel combining Element Properties & Target Board
    m_ui->m_propertiesDock = new InspectorDockWidget("Inspector", m_ui);
    m_ui->m_propertiesDock->setObjectName("PropertiesDock");
    m_ui->m_boardDock = nullptr;

    m_ui->m_rightTabWidget = new InspectorTabWidget(m_ui->m_propertiesDock);
    m_ui->m_rightTabWidget->setDocumentMode(true);

    m_ui->m_propertiesPanel = new PropertiesPanel(m_ui->m_rightTabWidget);
    m_ui->m_boardPanel = new BoardPanel(m_ui->m_rightTabWidget);
    m_ui->m_variablePanel = new VariablePanel(m_ui->m_projectModel->variables(), m_ui->m_rightTabWidget);

    m_ui->m_rightTabWidget->addTab(m_ui->m_propertiesPanel, "Properties");
    m_ui->m_rightTabWidget->addTab(m_ui->m_boardPanel, "Target Board");
    m_ui->m_rightTabWidget->addTab(m_ui->m_variablePanel, "Variables");

    m_ui->m_propertiesDock->setWidget(m_ui->m_rightTabWidget);
    m_ui->addDockWidget(Qt::RightDockWidgetArea, m_ui->m_propertiesDock);

    m_ui->resizeDocks({m_ui->m_propertiesDock}, {340}, Qt::Horizontal);

    m_ui->m_propertiesPanel->setBoardProfile(m_ui->m_boardPanel->currentProfile());
    if (m_ui->m_projectModel) {
        m_ui->m_propertiesPanel->setScanRateHz(m_ui->m_projectModel->scanRateHz());
    }
    m_ui->m_nodePalettePanel->setBoardProfile(m_ui->m_boardPanel->currentProfile());

    // 3. Bottom Docks
    m_ui->m_consoleDock = new QDockWidget("System Log", m_ui);
    m_ui->m_consoleDock->setObjectName("ConsoleDock");
    m_ui->m_consolePanel = new ConsolePanel(m_ui);
    m_ui->m_consoleDock->setWidget(m_ui->m_consolePanel);
    m_ui->addDockWidget(Qt::BottomDockWidgetArea, m_ui->m_consoleDock);

    m_ui->m_disasmDock = new QDockWidget("Disassembly (.lebin)", m_ui);
    m_ui->m_disasmDock->setObjectName("DisasmDock");
    m_ui->m_disasmText = new InteractiveDisassemblyViewer(m_ui);
    m_ui->m_disasmDock->setWidget(m_ui->m_disasmText);
    m_ui->addDockWidget(Qt::BottomDockWidgetArea, m_ui->m_disasmDock);

    m_ui->m_terminalDock = new QDockWidget("Interactive Microcontroller CLI", m_ui);
    m_ui->m_terminalDock->setObjectName("TerminalDock");
    QWidget* termWidget = new QWidget(m_ui);
    QVBoxLayout* termLayout = new QVBoxLayout(termWidget);
    termLayout->setContentsMargins(4, 4, 4, 4);
    termLayout->setSpacing(4);
    m_ui->m_terminalOutput = new QTextEdit(termWidget);
    m_ui->m_terminalOutput->setReadOnly(true);
    m_ui->m_terminalOutput->setFontFamily("Courier New");
    m_ui->m_terminalOutput->setPlaceholderText("Live serial terminal output (type 'help', 'status', 'io', 'slots', etc.)");
    termLayout->addWidget(m_ui->m_terminalOutput);

    QHBoxLayout* inputLayout = new QHBoxLayout();
    m_ui->m_terminalInput = new QLineEdit(termWidget);
    m_ui->m_terminalInput->setPlaceholderText("Enter command...");
    connect(m_ui->m_terminalInput, &QLineEdit::returnPressed, m_ui, &LogicElementsIDE::onSendTerminalCommand);
    QPushButton* sendBtn = new QPushButton("Send", termWidget);
    connect(sendBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onSendTerminalCommand);
    inputLayout->addWidget(m_ui->m_terminalInput);
    inputLayout->addWidget(sendBtn);
    termLayout->addLayout(inputLayout);
    m_ui->m_terminalDock->setWidget(termWidget);
    m_ui->addDockWidget(Qt::BottomDockWidgetArea, m_ui->m_terminalDock);

    // Tabify bottom docks
    m_ui->tabifyDockWidget(m_ui->m_consoleDock, m_ui->m_disasmDock);
    m_ui->tabifyDockWidget(m_ui->m_disasmDock, m_ui->m_terminalDock);
    m_ui->m_consoleDock->raise();
}

void DockLayoutManager::setupPanelsMenu()
{
    if (!m_ui) return;

    if (m_ui->m_propertiesDock) {
        connect(m_ui->m_propertiesDock, &QDockWidget::visibilityChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }
    if (m_ui->m_nodePaletteDock) {
        connect(m_ui->m_nodePaletteDock, &QDockWidget::visibilityChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }
    if (m_ui->m_consoleDock) {
        connect(m_ui->m_consoleDock, &QDockWidget::visibilityChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }
    if (m_ui->m_disasmDock) {
        connect(m_ui->m_disasmDock, &QDockWidget::visibilityChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }
    if (m_ui->m_terminalDock) {
        connect(m_ui->m_terminalDock, &QDockWidget::visibilityChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }
    if (m_ui->m_rightTabWidget) {
        connect(m_ui->m_rightTabWidget, &QTabWidget::currentChanged, m_ui, &LogicElementsIDE::updateDockActionStates);
    }

    updateDockActionStates();
}

void DockLayoutManager::showPropertiesPanel()
{
    if (!m_ui) return;
    if (m_ui->m_propertiesDock) {
        m_ui->m_propertiesDock->show();
        m_ui->m_propertiesDock->raise();
        if (m_ui->m_rightTabWidget && m_ui->m_propertiesPanel) {
            m_ui->m_rightTabWidget->setCurrentWidget(m_ui->m_propertiesPanel);
        }
    }
    updateDockActionStates();
}

void DockLayoutManager::showBoardPanel()
{
    if (!m_ui) return;
    if (m_ui->m_propertiesDock) {
        m_ui->m_propertiesDock->show();
        m_ui->m_propertiesDock->raise();
        if (m_ui->m_rightTabWidget && m_ui->m_boardPanel) {
            m_ui->m_rightTabWidget->setCurrentWidget(m_ui->m_boardPanel);
        }
    }
    updateDockActionStates();
}

void DockLayoutManager::showVariablePanel()
{
    if (!m_ui) return;
    if (m_ui->m_propertiesDock) {
        m_ui->m_propertiesDock->show();
        m_ui->m_propertiesDock->raise();
        if (m_ui->m_rightTabWidget && m_ui->m_variablePanel) {
            m_ui->m_rightTabWidget->setCurrentWidget(m_ui->m_variablePanel);
        }
    }
    updateDockActionStates();
}

void DockLayoutManager::showNodePalette()
{
    if (!m_ui) return;
    if (m_ui->m_nodePaletteDock) {
        m_ui->m_nodePaletteDock->show();
        m_ui->m_nodePaletteDock->raise();
    }
    updateDockActionStates();
}

void DockLayoutManager::showConsolePanel()
{
    if (!m_ui) return;
    if (m_ui->m_consoleDock) {
        m_ui->m_consoleDock->show();
        m_ui->m_consoleDock->raise();
    }
    updateDockActionStates();
}

void DockLayoutManager::showDisasmPanel()
{
    if (!m_ui) return;
    if (m_ui->m_disasmDock) {
        m_ui->m_disasmDock->show();
        m_ui->m_disasmDock->raise();
    }
    updateDockActionStates();
}

void DockLayoutManager::showTerminalPanel()
{
    if (!m_ui) return;
    if (m_ui->m_terminalDock) {
        m_ui->m_terminalDock->show();
        m_ui->m_terminalDock->raise();
    }
    updateDockActionStates();
}

void DockLayoutManager::resetDockLayout()
{
    if (!m_ui) return;

    if (m_ui->m_nodePaletteDock) {
        if (m_ui->m_nodePaletteDock->isFloating()) {
            m_ui->m_nodePaletteDock->setFloating(false);
        }
        m_ui->m_nodePaletteDock->show();
        m_ui->m_nodePaletteDock->raise();
    }
    if (m_ui->m_propertiesDock) {
        if (m_ui->m_propertiesDock->isFloating()) {
            m_ui->m_propertiesDock->setFloating(false);
        }
        m_ui->m_propertiesDock->show();
        m_ui->m_propertiesDock->raise();
        if (m_ui->m_rightTabWidget && m_ui->m_propertiesPanel) {
            m_ui->m_rightTabWidget->setCurrentWidget(m_ui->m_propertiesPanel);
        }
        m_ui->resizeDocks({m_ui->m_propertiesDock}, {340}, Qt::Horizontal);
    }
    if (m_ui->m_consoleDock) {
        if (m_ui->m_consoleDock->isFloating()) {
            m_ui->m_consoleDock->setFloating(false);
        }
        m_ui->m_consoleDock->show();
        m_ui->m_consoleDock->raise();
    }
    updateDockActionStates();
    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->logInfo("Restored window and dock panel layout to default arrangement.");
    }
}

void DockLayoutManager::updateDockActionStates()
{
    if (!m_ui) return;

    if (m_ui->m_propertiesDockAction && m_ui->m_propertiesDock) {
        m_ui->m_propertiesDockAction->setChecked(!m_ui->m_propertiesDock->isHidden() &&
            (!m_ui->m_rightTabWidget || m_ui->m_rightTabWidget->currentWidget() == m_ui->m_propertiesPanel));
    }
    if (m_ui->m_boardPanelAction && m_ui->m_propertiesDock) {
        m_ui->m_boardPanelAction->setChecked(!m_ui->m_propertiesDock->isHidden() &&
            m_ui->m_rightTabWidget && m_ui->m_rightTabWidget->currentWidget() == m_ui->m_boardPanel);
    }
    if (m_ui->m_variablePanelAction && m_ui->m_propertiesDock) {
        m_ui->m_variablePanelAction->setChecked(!m_ui->m_propertiesDock->isHidden() &&
            m_ui->m_rightTabWidget && m_ui->m_rightTabWidget->currentWidget() == m_ui->m_variablePanel);
    }
    if (m_ui->m_nodePaletteDockAction && m_ui->m_nodePaletteDock) {
        m_ui->m_nodePaletteDockAction->setChecked(!m_ui->m_nodePaletteDock->isHidden());
    }
    if (m_ui->m_consoleDockAction && m_ui->m_consoleDock) {
        m_ui->m_consoleDockAction->setChecked(!m_ui->m_consoleDock->isHidden());
    }
    if (m_ui->m_disasmDockAction && m_ui->m_disasmDock) {
        m_ui->m_disasmDockAction->setChecked(!m_ui->m_disasmDock->isHidden());
    }
    if (m_ui->m_terminalDockAction && m_ui->m_terminalDock) {
        m_ui->m_terminalDockAction->setChecked(!m_ui->m_terminalDock->isHidden());
    }
}

void DockLayoutManager::saveWindowStateAndGeometry()
{
    if (!m_ui) return;

    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsIDE");

    QByteArray geom = m_ui->savePlace();
    QByteArray state = m_ui->saveState();

    iniSettings.setValue("geometry", geom);
    iniSettings.setValue("windowState", state);
    regSettings.setValue("geometry", geom);
    regSettings.setValue("windowState", state);

    if (!m_ui->isMinimized()) {
        iniSettings.setValue("windowPos", m_ui->pos());
        iniSettings.setValue("windowSize", m_ui->size());
        regSettings.setValue("windowPos", m_ui->pos());
        regSettings.setValue("windowSize", m_ui->size());
    }
    iniSettings.setValue("isMaximized", m_ui->isMaximized());
    regSettings.setValue("isMaximized", m_ui->isMaximized());
    iniSettings.sync();
}

void DockLayoutManager::restoreWindowStateAndGeometry()
{
    if (!m_ui) return;

    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (isTestRun) {
        m_ui->resize(1400, 900);
        return;
    }

    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsIDE");

    QByteArray geom = iniSettings.value("geometry").toByteArray();
    if (geom.isEmpty()) {
        geom = regSettings.value("geometry").toByteArray();
    }
    if (!geom.isEmpty()) {
        m_ui->restorePlace(geom);
    } else {
        QVariant sizeVal = iniSettings.contains("windowSize") ? iniSettings.value("windowSize") : regSettings.value("windowSize");
        if (sizeVal.isValid()) {
            m_ui->resize(sizeVal.toSize());
        } else {
            m_ui->resize(1400, 900);
        }
        QVariant posVal = iniSettings.contains("windowPos") ? iniSettings.value("windowPos") : regSettings.value("windowPos");
        if (posVal.isValid()) {
            m_ui->move(posVal.toPoint());
        }
        bool isMax = iniSettings.contains("isMaximized") ? iniSettings.value("isMaximized").toBool() : regSettings.value("isMaximized", false).toBool();
        if (isMax) {
            m_ui->setMaximized(true);
        }
    }
    QByteArray state = iniSettings.value("windowState").toByteArray();
    if (state.isEmpty()) {
        state = regSettings.value("windowState").toByteArray();
    }
    if (!state.isEmpty()) {
        m_ui->restoreState(state);
    }
}
