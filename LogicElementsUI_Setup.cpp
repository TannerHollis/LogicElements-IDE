#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/MenuActionManager.h"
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
    if (m_menuActionManager) {
        m_menuActionManager->createActions();
    }
}

void LogicElementsUI::setupFileMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupFileMenuActions();
    }
}

void LogicElementsUI::setupEditMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupEditMenuActions();
    }
}

void LogicElementsUI::setupViewMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupViewMenuActions();
    }
}

void LogicElementsUI::setupMicrocontrollerMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupMicrocontrollerMenuActions();
    }
}

void LogicElementsUI::setupHelpMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupHelpMenuActions();
    }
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
    if (m_dockLayoutManager) {
        m_dockLayoutManager->setupDockWidgets();
    }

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
    if (m_dockLayoutManager) {
        m_dockLayoutManager->setupPanelsMenu();
    }
}

void LogicElementsUI::showPropertiesPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showPropertiesPanel();
    }
}

void LogicElementsUI::showBoardPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showBoardPanel();
    }
}

void LogicElementsUI::showVariablePanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showVariablePanel();
    }
}

void LogicElementsUI::showNodePalette()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showNodePalette();
    }
}

void LogicElementsUI::showConsolePanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showConsolePanel();
    }
}

void LogicElementsUI::showDisasmPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showDisasmPanel();
    }
}

void LogicElementsUI::showTerminalPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showTerminalPanel();
    }
}

void LogicElementsUI::resetDockLayout()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->resetDockLayout();
    }
}

void LogicElementsUI::updateDockActionStates()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->updateDockActionStates();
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
