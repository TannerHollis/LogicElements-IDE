#include "stdafx.h"
#include "../styles/ThemeManager.h"
#include "ToolBarManager.h"
#include "../../LogicElementsIDE.h"
#include "../comms/BoardComms.h"
#include "../dialogs/BoardWindow.h"
#include "../canvas/OverlayMode.h"
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>

ToolBarManager::ToolBarManager(LogicElementsIDE* ui, QObject* parent)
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
    layerLbl->setProperty("role", "muted");
    mainToolBar->addWidget(layerLbl);

    m_ui->m_layerModeCombo = new QComboBox(m_ui);
    m_ui->m_layerModeCombo->addItem("Normal View", static_cast<int>(OverlayMode::Normal));
    m_ui->m_layerModeCombo->addItem("SER Overlay", static_cast<int>(OverlayMode::SER));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 1", static_cast<int>(OverlayMode::EventRecorderLevel1));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 2", static_cast<int>(OverlayMode::EventRecorderLevel2));
    m_ui->m_layerModeCombo->addItem("Event Recorder Level 3", static_cast<int>(OverlayMode::EventRecorderLevel3));
    m_ui->m_layerModeCombo->setToolTip("Switch active layer overlay mode (Normal, SER, or Event Recorder Levels 1-3)");
    QObject::connect(m_ui->m_layerModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), m_ui, &LogicElementsIDE::onOverlayModeComboChanged);
    mainToolBar->addWidget(m_ui->m_layerModeCombo);

    mainToolBar->addSeparator();
    QAction* helpAction = mainToolBar->addAction(themedIcon("docs"), "Docs (F1)");
    helpAction->setToolTip("Open Documentation and Element Reference Guide (F1)");
    QObject::connect(helpAction, &QAction::triggered, m_ui, &LogicElementsIDE::openDocumentation);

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

    // The board on the cable has a window of its own: Connect & Upload. The toolbar says how it is, and opens it.
    BoardWindow* boardWindow = new BoardWindow(m_ui);
    m_ui->m_boardWindow = boardWindow;
    m_ui->m_portCombo = boardWindow->portCombo();
    m_ui->m_refreshPortsBtn = boardWindow->refreshButton();
    m_ui->m_connectBtn = boardWindow->connectButton();
    m_ui->m_queryBoardBtn = boardWindow->readBoardButton();
    m_ui->m_slotCombo = boardWindow->slotCombo();
    m_ui->m_uploadBtn = boardWindow->uploadButton();
    m_ui->m_uploadProgressBar = boardWindow->progressBar();
    m_ui->m_runBtn = boardWindow->runButton();
    m_ui->m_stopBtn = boardWindow->stopButton();
    m_ui->m_resetBtn = boardWindow->resetButton();
    QObject::connect(m_ui->m_refreshPortsBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onRefreshPortsClicked);
    QObject::connect(m_ui->m_connectBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onConnectClicked);
    QObject::connect(m_ui->m_queryBoardBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onQueryBoardClicked);
    QObject::connect(m_ui->m_uploadBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::uploadCircuit);
    QObject::connect(m_ui->m_runBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onRunClicked);
    QObject::connect(m_ui->m_stopBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onStopClicked);
    QObject::connect(m_ui->m_resetBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::onResetClicked);
    QObject::connect(boardWindow, &BoardWindow::compileRequested, m_ui, &LogicElementsIDE::compileCircuit);
    QObject::connect(boardWindow, &BoardWindow::startSlotRequested, m_ui, &LogicElementsIDE::startSlot);

    m_ui->m_boardButton = new QPushButton(m_ui);
    m_ui->m_boardButton->setObjectName("boardButton");
    m_ui->m_boardButton->setIcon(themedIcon("upload"));
    m_ui->m_boardButton->setToolTip("Connect && Upload (Ctrl+B): connect to the board, check it, and upload");
    QObject::connect(m_ui->m_boardButton, &QPushButton::clicked, m_ui, &LogicElementsIDE::openBoardWindow);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_boardButton);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_compileBtn = new QPushButton("Compile", m_ui);
    m_ui->m_compileBtn->setIcon(themedIcon("compile"));
    m_ui->m_compileBtn->setToolTip("Compile Circuit to VM Bytecode (F7)");
    QObject::connect(m_ui->m_compileBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::compileCircuit);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_compileBtn);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_monitorAction = new QAction("Live Telemetry", m_ui);
    m_ui->m_monitorAction->setCheckable(true);
    m_ui->m_monitorAction->setToolTip("Toggle real-time live telemetry stream");
    QObject::connect(m_ui->m_monitorAction, &QAction::toggled, m_ui, &LogicElementsIDE::onToggleLiveMonitoring);
    m_ui->m_hardwareToolBar->addAction(m_ui->m_monitorAction);

    m_ui->m_hardwareToolBar->addSeparator();

    m_ui->m_serToolBtn = new QPushButton("SER", m_ui);
    m_ui->m_serToolBtn->setToolTip("Open Sequence of Events Recorder (Ctrl+Shift+S)");
    QObject::connect(m_ui->m_serToolBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::openSerViewer);
    m_ui->m_hardwareToolBar->addWidget(m_ui->m_serToolBtn);

    m_ui->m_eventsToolBtn = new QPushButton("Events", m_ui);
    m_ui->m_eventsToolBtn->setToolTip("Open Event Recorder Oscillography (Ctrl+Shift+E)");
    QObject::connect(m_ui->m_eventsToolBtn, &QPushButton::clicked, m_ui, &LogicElementsIDE::openEventViewer);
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
