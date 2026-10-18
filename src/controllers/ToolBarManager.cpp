#include "stdafx.h"
#include "ToolBarManager.h"
#include "../../LogicElementsUI.h"
#include "../comms/BoardComms.h"
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>

ToolBarManager::ToolBarManager(LogicElementsUI* ui, QObject* parent)
    : QObject(parent ? parent : ui)
    , m_ui(ui)
{
}

void ToolBarManager::setupToolBar()
{
    if (!m_ui) return;

    QToolBar* mainToolBar = m_ui->addToolBar("Main");
    mainToolBar->setObjectName("MainToolBar");
    mainToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    mainToolBar->setIconSize(QSize(18, 18));
    mainToolBar->addAction(m_ui->m_newAction);
    mainToolBar->addAction(m_ui->m_openAction);
    mainToolBar->addAction(m_ui->m_saveAction);
    mainToolBar->addAction(m_ui->m_projectSettingsAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_ui->m_undoAction);
    mainToolBar->addAction(m_ui->m_redoAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_ui->m_zoomInAction);
    mainToolBar->addAction(m_ui->m_zoomOutAction);
    mainToolBar->addAction(m_ui->m_zoomFitAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_ui->m_toggleGridAction);
    mainToolBar->addAction(m_ui->m_toggleSnapAction);
    mainToolBar->addAction(m_ui->m_exitModuleEditAction);
    mainToolBar->addSeparator();

    QLabel* layerLbl = new QLabel(" Layer: ", m_ui);
    layerLbl->setStyleSheet("font-weight: bold; color: #888888; font-size: 11px;");
    mainToolBar->addWidget(layerLbl);

    m_ui->m_layerModeCombo = new QComboBox(m_ui);
    m_ui->m_layerModeCombo->addItem("Normal View", static_cast<int>(OverlayMode::Normal));
    m_ui->m_layerModeCombo->addItem("SER Overlay", static_cast<int>(OverlayMode::SER));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 1", static_cast<int>(OverlayMode::EventRecorderLevel1));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 2", static_cast<int>(OverlayMode::EventRecorderLevel2));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 3", static_cast<int>(OverlayMode::EventRecorderLevel3));
    m_ui->m_layerModeCombo->setToolTip("Switch active layer overlay mode (Normal, SER, or Event Recorder Levels 1-3)");
    QObject::connect(m_ui->m_layerModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), m_ui, &LogicElementsUI::onOverlayModeComboChanged);
    mainToolBar->addWidget(m_ui->m_layerModeCombo);

    mainToolBar->addSeparator();
    QAction* helpAction = mainToolBar->addAction(QIcon(":/LogicElementsUI/resources/icons/docs.svg"), "Docs (F1)");
    helpAction->setToolTip("Open Documentation and Element Reference Guide (F1)");
    QObject::connect(helpAction, &QAction::triggered, m_ui, &LogicElementsUI::openDocumentation);

    // Alignment and Organization Toolbar
    QToolBar* alignToolBar = m_ui->addToolBar("Align & Organize");
    alignToolBar->setObjectName("AlignToolBar");
    alignToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    alignToolBar->setIconSize(QSize(18, 18));
    alignToolBar->addAction(m_ui->m_alignLeftAction);
    alignToolBar->addAction(m_ui->m_alignCenterHAction);
    alignToolBar->addAction(m_ui->m_alignRightAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_ui->m_alignTopAction);
    alignToolBar->addAction(m_ui->m_alignCenterVAction);
    alignToolBar->addAction(m_ui->m_alignBottomAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_ui->m_distributeHAction);
    alignToolBar->addAction(m_ui->m_distributeVAction);
    alignToolBar->addSeparator();
    alignToolBar->addAction(m_ui->m_snapSelectedAction);
}

void ToolBarManager::setupHardwareToolBar()
{
    if (!m_ui) return;

    m_ui->m_hardwareToolBar = m_ui->addToolBar("Hardware Control");
    m_ui->m_hardwareToolBar->setObjectName("HardwareToolBar");
    m_ui->m_hardwareToolBar->setIconSize(QSize(18, 18));

    QLabel* portLbl = new QLabel(" Target: ", m_ui);
    portLbl->setStyleSheet("color: #888888; font-weight: bold; font-size: 11px;");
    m_ui->m_hardwareToolBar->addWidget(portLbl);

    m_ui->m_portCombo = new QComboBox(m_ui);
    m_ui->m_portCombo->setMinimumWidth(110);
    m_ui->m_portCombo->setToolTip("Active target microcontroller serial port");
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_portCombo);

    m_ui->m_refreshPortsBtn = new QPushButton(m_ui);
    m_ui->m_refreshPortsBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/refresh.svg"));
    m_ui->m_refreshPortsBtn->setToolTip("Refresh available serial ports");
    m_ui->m_refreshPortsBtn->setFixedSize(28, 26);
    QObject::connect(m_ui->m_refreshPortsBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onRefreshPortsClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_refreshPortsBtn);

    m_ui->m_connectBtn = new QPushButton("Connect", m_ui);
    m_ui->m_connectBtn->setToolTip("Connect to target microcontroller");
    QObject::connect(m_ui->m_connectBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onConnectClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_connectBtn);

    m_ui->m_queryBoardBtn = new QPushButton("Query Board", m_ui);
    m_ui->m_queryBoardBtn->setToolTip("Query board capabilities and peripheral configuration");
    QObject::connect(m_ui->m_queryBoardBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onQueryBoardClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_queryBoardBtn);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_compileBtn = new QPushButton("Compile", m_ui);
    m_ui->m_compileBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/compile.svg"));
    m_ui->m_compileBtn->setToolTip("Compile Circuit to VM Bytecode (F7)");
    QObject::connect(m_ui->m_compileBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::compileCircuit);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_compileBtn);

    QLabel* slotLbl = new QLabel(" Slot: ", m_ui);
    slotLbl->setStyleSheet("color: #888888; font-weight: bold; font-size: 11px;");
    slotLbl->setToolTip("Target flash configuration slot for upload");
    m_ui->m_hardwareToolBar->addWidget(slotLbl);

    m_ui->m_slotCombo = new QComboBox(m_ui);
    m_ui->m_slotCombo->setToolTip("Select target config slot on the microcontroller.\nAuto (Safe Slot) chooses a non-active slot so the running program is not interrupted.");
    m_ui->m_slotCombo->addItem("Auto (Safe Slot)", -1);
    m_ui->m_slotCombo->setMinimumWidth(125);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_slotCombo);

    m_ui->m_uploadBtn = new QPushButton("Upload", m_ui);
    m_ui->m_uploadBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/upload.svg"));
    m_ui->m_uploadBtn->setToolTip("Upload compiled bytecode to target flash slot (F5)");
    QObject::connect(m_ui->m_uploadBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::uploadCircuit);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_uploadBtn);

    m_ui->m_uploadProgressBar = new QProgressBar(m_ui);
    m_ui->m_uploadProgressBar->setRange(0, 100);
    m_ui->m_uploadProgressBar->setValue(0);
    m_ui->m_uploadProgressBar->setFixedWidth(100);
    m_ui->m_uploadProgressBar->setVisible(false);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_uploadProgressBar);

    m_ui->m_hardwareToolBar->addSeparator();

    // Visual Studio 2026-style sleek execution controls
    m_ui->m_runBtn = new QPushButton("Run", m_ui);
    m_ui->m_runBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/run.svg"));
    m_ui->m_runBtn->setToolTip("Start program execution on target");
    QObject::connect(m_ui->m_runBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onRunClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_runBtn);

    m_ui->m_stopBtn = new QPushButton(m_ui);
    m_ui->m_stopBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/stop.svg"));
    m_ui->m_stopBtn->setFixedSize(28, 26);
    m_ui->m_stopBtn->setToolTip("Stop program execution on target");
    QObject::connect(m_ui->m_stopBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onStopClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_stopBtn);

    m_ui->m_resetBtn = new QPushButton(m_ui);
    m_ui->m_resetBtn->setIcon(QIcon(":/LogicElementsUI/resources/icons/reset.svg"));
    m_ui->m_resetBtn->setFixedSize(28, 26);
    m_ui->m_resetBtn->setToolTip("Reset target microcontroller");
    QObject::connect(m_ui->m_resetBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::onResetClicked);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_resetBtn);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_monitorAction = new QAction("Live Telemetry", m_ui);
    m_ui->m_monitorAction->setCheckable(true);
    m_ui->m_monitorAction->setToolTip("Toggle real-time live telemetry stream");
    QObject::connect(m_ui->m_monitorAction, &QAction::toggled, m_ui, &LogicElementsUI::onToggleLiveMonitoring);
    m_ui->m_hardwareToolBar->addAction(m_ui->m_monitorAction);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_serToolBtn = new QPushButton("SER", m_ui);
    m_ui->m_serToolBtn->setToolTip("Open Sequence of Events Recorder (Ctrl+Shift+S)");
    QObject::connect(m_ui->m_serToolBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::openSerViewer);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_serToolBtn);

    m_ui->m_eventsToolBtn = new QPushButton("Events", m_ui);
    m_ui->m_eventsToolBtn->setToolTip("Open Event Recorder Oscillography (Ctrl+Shift+E)");
    QObject::connect(m_ui->m_eventsToolBtn, &QPushButton::clicked, m_ui, &LogicElementsUI::openEventViewer);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_eventsToolBtn);

    updateHardwareToolbarState(m_ui->m_comms && m_ui->m_comms->isConnected());
}

void ToolBarManager::updateHardwareToolbarState(bool connected)
{
    if (!m_ui) return;

    if (m_ui->m_queryBoardBtn) m_ui->m_queryBoardBtn->setEnabled(connected);
    if (m_ui->m_slotCombo) m_ui->m_slotCombo->setEnabled(connected);
    if (m_ui->m_uploadBtn) m_ui->m_uploadBtn->setEnabled(connected);
    if (m_ui->m_runBtn) m_ui->m_runBtn->setEnabled(connected);
    if (m_ui->m_stopBtn) m_ui->m_stopBtn->setEnabled(connected);
    if (m_ui->m_resetBtn) m_ui->m_resetBtn->setEnabled(connected);
    if (m_ui->m_monitorAction) {
        if (!connected && m_ui->m_monitorAction->isChecked()) {
            m_ui->m_monitorAction->setChecked(false);
        }
        m_ui->m_monitorAction->setEnabled(connected);
    }
    // Keep port selector, refresh, connect, offline compile, SER viewer, and Event Recorder viewer enabled
    if (m_ui->m_portCombo) m_ui->m_portCombo->setEnabled(true);
    if (m_ui->m_refreshPortsBtn) m_ui->m_refreshPortsBtn->setEnabled(true);
    if (m_ui->m_connectBtn) m_ui->m_connectBtn->setEnabled(true);
    if (m_ui->m_compileBtn) m_ui->m_compileBtn->setEnabled(true);
    if (m_ui->m_serToolBtn) m_ui->m_serToolBtn->setEnabled(true);
    if (m_ui->m_eventsToolBtn) m_ui->m_eventsToolBtn->setEnabled(true);
}

void ToolBarManager::setupStatusBar()
{
    if (!m_ui || !m_ui->statusBar()) return;

    m_ui->m_statusLabel = new QLabel("Ready");
    m_ui->statusBar()->addWidget(m_ui->m_statusLabel);

    m_ui->m_boardStatusLabel = new QLabel("Board: STM32F401RE | Disconnected");
    m_ui->statusBar()->addPermanentWidget(m_ui->m_boardStatusLabel);

    m_ui->m_coordinateLabel = new QLabel("(0, 0)");
    m_ui->statusBar()->addPermanentWidget(m_ui->m_coordinateLabel);
}
