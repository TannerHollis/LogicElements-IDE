#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/HardwareController.h"
#include "src/controllers/CompareController.h"
#include "src/controllers/HelpController.h"
#include "src/dialogs/BoardWindow.h"
#include <utility>
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/MenuActionManager.h"
#include "src/controllers/ToolBarManager.h"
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
#include "src/utils/LogLevel.h"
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
#include <QtCore/QTimer>

void LogicElementsIDE::setupConnections()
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
                panels().palette->setScene(m_currentScene);
                if (m_currentScene) {
                    m_currentScene->setProjectModel(m_projectModel);
                    m_currentScene->setGridVisible(actions().showGrid ? actions().showGrid->isChecked() : true);
                    m_currentScene->setSnapToGrid(actions().snapToGrid ? actions().snapToGrid->isChecked() : true);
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

            if (panels().variables) {
                if (widget && widget->property("isModuleTab").toBool()) {
                    QString modId = widget->property("moduleId").toString();
                    QString modName = widget->property("moduleName").toString();
                    panels().variables->setActiveContext(QString(), modId, modName);
                } else {
                    QString sheetName = m_tabWidget->tabText(index);
                    panels().variables->setActiveContext(sheetName, QString(), QString());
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
            panels().console->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
        } else {
            panels().console->logWarning("Cannot close the only circuit sheet in project.");
        }
    });

    // Palette node creation and module actions
    connect(panels().palette, &NodePalettePanel::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
        createNodeAtPosition(nodeType, position);
    });
    connect(panels().palette, &NodePalettePanel::editModuleRequested, this, [this](ModuleDefinition* module) {
        openModuleEditor(module);
    });
    connect(panels().palette, &NodePalettePanel::deleteModuleRequested, this, &LogicElementsIDE::deleteProjectModule);
    connect(panels().palette, &NodePalettePanel::saveModuleToComputerRequested, this, &LogicElementsIDE::saveModuleToMyModules);
    connect(panels().palette, &NodePalettePanel::deleteMyModuleRequested, this, &LogicElementsIDE::deleteMyModule);

    // Board Panel
    connect(panels().board, &BoardPanel::openProjectSettingsRequested, this, &LogicElementsIDE::openProjectSettings);
    connect(panels().board, &BoardPanel::changeBoardRequested, this, [this](const BoardProfile& board) {
        changeBoard(&board, "live");
    });
    connect(panels().board, &BoardPanel::userConfigSaved, this, [this](const QString& name, const QString& path) {
        if (panels().console) {
            panels().console->logInfo(QString("Saved board profile '%1' to configs library: %2").arg(name, path));
        }
    });

    connect(panels().properties, &PropertiesPanel::pulseRequested, m_hardwareController, &HardwareController::pulseOutput);

    // Comms events
    connect(m_comms, &BoardComms::connecting, m_hardwareController, &HardwareController::onCommsConnecting);
    connect(m_comms, &BoardComms::noAnswer, m_hardwareController, &HardwareController::onNoAnswer);
    connect(m_comms, &BoardComms::pulseRefused, m_hardwareController, &HardwareController::onPulseRefused);
    connect(m_comms, &BoardComms::connected, this, &LogicElementsIDE::onCommsConnected);
    connect(m_comms, &BoardComms::disconnected, this, &LogicElementsIDE::onCommsDisconnected);
    connect(m_comms, &BoardComms::commsError, this, &LogicElementsIDE::onCommsError);
    connect(m_comms, &BoardComms::capsReceived, this, &LogicElementsIDE::onCapsReceived);
    // Connect & Upload follows the board
    connect(m_comms, &BoardComms::disconnected, this, [this] { updateBoardWindow(); });
    connect(m_comms, &BoardComms::connecting, this, [this] { updateBoardWindow(); });
    connect(m_comms, &BoardComms::connected, this, [this] { updateBoardWindow(); });
    connect(m_comms, &BoardComms::uploadFinished, this, [this] { updateBoardWindow(); });
    connect(m_comms, &BoardComms::slotActivated, this, [this] { updateBoardWindow(); });
    connect(m_comms, &BoardComms::customNodesReceived, this, &LogicElementsIDE::onCustomNodesReceived);
    connect(m_comms, &BoardComms::uploadProgress, this, &LogicElementsIDE::onUploadProgress);
    connect(m_comms, &BoardComms::uploadFinished, this, &LogicElementsIDE::onUploadFinished);
    connect(m_comms, &BoardComms::processImageUpdated, this, &LogicElementsIDE::onProcessImageUpdated);
    connect(m_comms, &BoardComms::cliOutputReceived, this, &LogicElementsIDE::onCliOutputReceived);
    connect(m_comms, &BoardComms::slotActivated, this, [this](bool success, quint8 slot, const QString& msg) {
        if (success) {
            panels().console->logInfo(QString("[SLOT] %1").arg(msg));
            if (m_comms && m_comms->isConnected()) {
                m_comms->queryCapabilities();
            }
        } else {
            panels().console->logError(QString("[SLOT ERROR] %1").arg(msg));
            if (isVisible()) {
                QMessageBox::critical(this, "Slot Activation Error", msg);
            }
        }
    });

    // BoardPanel & Timing interactions
    if (panels().board) {
        connect(panels().board, &BoardPanel::switchSlotRequested, this, [this](int slot) {
            if (!m_comms || !m_comms->isConnected()) {
                panels().console->logWarning("Cannot switch slot: Target microcontroller not connected.");
                return;
            }
            startSlot(slot);
        });
        connect(panels().board, &BoardPanel::queryTimingRequested, this, [this]() {
            if (!m_comms->isConnected()) {
                panels().console->logWarning("Cannot query timing: Target board not connected.");
                return;
            }
            panels().console->logInfo("Measuring live execution timing on microcontroller...");
            m_comms->queryTiming();
        });
    }
    connect(m_comms, &BoardComms::timingReportReceived, this, [this](const LiveTimingReport& rep) {
        // A measurement of the compiled circuit is kept with its numbers; of another circuit, it is only shown
        CompileStats stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
        if (stats.valid && panels().board && !panels().board->statisticsOutdated()) {
            stats.hasTiming = true;
            stats.measured = true;
            stats.measuredAt = QDateTime::currentDateTime();
            stats.scanPeriodUs = rep.scanPeriodUs; stats.worstCaseUs = rep.worstCaseUs; stats.marginUs = rep.marginUs;
            stats.abstractCycles = rep.abstractCycles; stats.marginPct = rep.marginPct;
            stats.safetyMarginPct = rep.safetyMarginPct; stats.feasible = rep.feasible;
            m_projectModel->setCompileStats(stats);
            m_projectModel->setModified(true);
            panels().board->showStatistics(stats, false);
        } else if (panels().board) {
            panels().board->updateTimingReport(rep.scanPeriodUs, rep.worstCaseUs, rep.marginUs,
                                             rep.abstractCycles, rep.marginPct, rep.safetyMarginPct, rep.feasible);
        }
        QString feasStr = rep.scanPeriodUs == 0 ? "Continuous" : (rep.feasible ? "Timing OK" : "Timing Overrun");
        if (panels().console) {
            QString periodStr = (rep.scanPeriodUs > 0) ? QString("%1 µs").arg(rep.scanPeriodUs) : "Continuous";
            panels().console->logInfo(QString("Live Timing: Loop Window: %1, Execution: %2 µs, Headroom: %3% (%4 µs), Steps: %5, Status: %6")
                                    .arg(periodStr)
                                    .arg(rep.worstCaseUs)
                                    .arg(rep.marginPct)
                                    .arg(rep.marginUs)
                                    .arg(rep.abstractCycles)
                                    .arg(feasStr));
        }
    });

    // Variable Panel interactions - variables are parameters, not canvas blocks
    if (panels().variables) {
        connect(panels().variables, &VariablePanel::variableEditRequested, this, [this](VariableDefinition* varDef) {
            if (varDef && panels().console) {
                panels().console->logInfo(QString("Selected variable: @%1 (Current: %2)").arg(varDef->name(), varDef->currentValue().toString()));
            }
        });
        connect(panels().variables, &VariablePanel::logMessageRequested, this, [this](const QString& msg, LogLevel lvl) {
            if (panels().console) {
                panels().console->log(msg, lvl);
            }
        });
    }

    // Live sync: when variable definitions or values change, refresh properties and circuit views
    const auto watch = [this](auto* sender, auto signal) {
        connect(sender, signal, m_circuitTimer, qOverload<>(&QTimer::start));
        connect(sender, signal, m_projectModel, &ProjectModel::markModified);
    };
    if (panels().variables) watch(panels().variables, &VariablePanel::variableEditRequested);
    watch(VariableManager::instance(), &VariableManager::variableRegistered);
    watch(VariableManager::instance(), &VariableManager::variableChanged);
    watch(VariableManager::instance(), &VariableManager::variableUnregistered);
    connect(VariableManager::instance(), &VariableManager::variableValueChanged, this, [this](const QString&, const QVariant&) {
        if (panels().properties) panels().properties->updateProperties();
        if (m_currentScene) m_currentScene->update();
    });
    connect(VariableManager::instance(), &VariableManager::variableChanged, this, [this](VariableDefinition*) {
        if (panels().properties) panels().properties->updateProperties();
        if (m_currentScene) m_currentScene->update();
    });

    // When modules are reloaded from My Modules directory, refresh UI panels
    connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, this, [this]() {
        if (panels().palette) panels().palette->populateNodeTree();
        int count = ModuleManager::instance()->getAllModules().size();
        QString msg = QString("Reloaded %1 module(s) from My Modules.").arg(count);
        if (panels().console) panels().console->logInfo(msg);
        statusBar()->showMessage(msg, 3000);
    });
}

void LogicElementsIDE::connectActions()
{
    const IdeActions& a = actions();
    const auto on = [this](QAction* action, auto slot) { connect(action, &QAction::triggered, this, slot); };

    on(a.newProject, [this] { newProject(); });
    on(a.openProject, [this] { openProject(); });
    on(a.save, [this] { saveProject(); });
    on(a.saveAs, [this] { saveProjectAs(); });
    on(a.changeBoard, [this] { changeBoard(nullptr, "page"); });
    on(a.projectSettings, [this] { openProjectSettings(); });
    on(a.compare, [this] { m_compareController->chooseFile(); });
    on(a.importCustomNodes, [this] { importCustomNodes(); });
    on(a.exportCustomNodes, [this] { exportCustomNodes(); });
    on(a.exportCircuit, [this] { exportConfiguration(); });
    on(a.exportHeader, [this] { exportCHeader(); });
    on(a.exportDisassembly, [this] { exportDisassembly(); });
    on(a.importBinary, [this] { importBinaryProgram(); });
    on(a.options, [this] { openApplicationOptions(); });

    on(a.undo, [this] { undo(); });
    on(a.redo, [this] { redo(); });
    on(a.createModule, [this] { createModuleFromSelection(); });
    on(a.exitModuleEdit, [this] { exitModuleEditMode(); });
    on(a.alignLeft, [this] { alignLeft(); });
    on(a.alignRight, [this] { alignRight(); });
    on(a.alignTop, [this] { alignTop(); });
    on(a.alignBottom, [this] { alignBottom(); });
    on(a.alignCenterH, [this] { alignCenterH(); });
    on(a.alignCenterV, [this] { alignCenterV(); });
    on(a.distributeH, [this] { distributeH(); });
    on(a.distributeV, [this] { distributeV(); });
    on(a.snapSelected, [this] { snapSelectedToGrid(); });

    on(a.zoomIn, [this] { zoomIn(); });
    on(a.zoomOut, [this] { zoomOut(); });
    on(a.zoomFit, [this] { zoomFit(); });
    on(a.showGrid, [this] { toggleGrid(); });
    on(a.snapToGrid, [this] { toggleSnapToGrid(); });
    on(a.gridLines, [this] { setGridStyle(AppSettings::GridStyle::Lines); });
    on(a.gridPoints, [this] { setGridStyle(AppSettings::GridStyle::Points); });
    on(a.gridBoth, [this] { setGridStyle(AppSettings::GridStyle::LinesAndPoints); });
    on(a.layerNormal, [this] { setOverlayMode(OverlayMode::Normal); });
    on(a.layerSer, [this] { setOverlayMode(OverlayMode::SER); });
    on(a.layerEvents1, [this] { setOverlayMode(OverlayMode::EventRecorderLevel1); });
    on(a.layerEvents2, [this] { setOverlayMode(OverlayMode::EventRecorderLevel2); });
    on(a.layerEvents3, [this] { setOverlayMode(OverlayMode::EventRecorderLevel3); });
    on(a.openSer, [this] { openSerViewer(); });
    on(a.openEvents, [this] { openEventViewer(); });

    on(a.connectAndUpload, [this] { openBoardWindow(); });
    on(a.compile, [this] { compileCircuit(); });
    on(a.upload, [this] { uploadCircuit(); });
    on(a.simulate, [this] { m_hardwareController->runSilSimulation(); });
    on(a.startPlc, [this] { m_hardwareController->runPLC(); });
    on(a.stopPlc, [this] { m_hardwareController->stopPLC(); });
    on(a.resetPlc, [this] { m_hardwareController->resetPLC(); });

    const std::pair<QAction*, const char*> guides[] = {
        {a.userManual, "USER_MANUAL.md"},
        {a.dspGuide, "DSP_AND_PROTECTION_GUIDE.md"},
        {a.modulesGuide, "MODULES_AND_VARIABLES_GUIDE.md"},
        {a.compilerGuide, "COMPILER_GUIDE.md"},
        {a.platformGuide, "PLATFORM_GUIDE.md"},
        {a.customNodesGuide, "CUSTOM_NODES_GUIDE.md"},
        {a.boardProfilesGuide, "COMMUNICATIONS_BOARD_PROFILES.md"},
    };
    for (const auto& [action, guide] : guides) {
        connect(action, &QAction::triggered, m_helpController, [this, file = QString(guide)] { m_helpController->openGuide(file); });
    }
    on(a.elementReference, [this] { openDocumentation(); });
    connect(a.docsFolder, &QAction::triggered, m_helpController, &HelpController::openDocsFolder);
    connect(a.about, &QAction::triggered, m_helpController, &HelpController::showAboutDialog);
}

void LogicElementsIDE::connectToolBars()
{
    connect(m_toolBarManager->layerCombo(), &QComboBox::currentIndexChanged, this, &LogicElementsIDE::onOverlayModeComboChanged);
    connect(m_toolBarManager->docsAction(), &QAction::triggered, this, &LogicElementsIDE::openDocumentation);
    connect(m_toolBarManager->boardButton(), &QPushButton::clicked, this, &LogicElementsIDE::openBoardWindow);
    connect(m_toolBarManager->compileButton(), &QPushButton::clicked, this, &LogicElementsIDE::compileCircuit);
    connect(m_toolBarManager->monitorAction(), &QAction::toggled, m_hardwareController, &HardwareController::toggleLiveMonitoring);
    connect(m_toolBarManager->serButton(), &QPushButton::clicked, this, &LogicElementsIDE::openSerViewer);
    connect(m_toolBarManager->eventsButton(), &QPushButton::clicked, this, &LogicElementsIDE::openEventViewer);
    connect(m_dockLayoutManager, &DockLayoutManager::terminalCommandEntered, m_hardwareController, &HardwareController::sendTerminalCommand);

    connect(m_boardWindow->refreshButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::refreshPorts);
    connect(m_boardWindow->connectButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::connectOrDisconnect);
    connect(m_boardWindow->readBoardButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::queryBoard);
    connect(m_boardWindow->uploadButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::uploadCircuit);
    connect(m_boardWindow->runButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::runPLC);
    connect(m_boardWindow->stopButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::stopPLC);
    connect(m_boardWindow->resetButton(), &QPushButton::clicked, m_hardwareController, &HardwareController::resetPLC);
    connect(m_boardWindow, &BoardWindow::compileRequested, this, &LogicElementsIDE::compileCircuit);
    connect(m_boardWindow, &BoardWindow::startSlotRequested, this, &LogicElementsIDE::startSlot);
}

void LogicElementsIDE::openDocumentation()
{
    m_helpController->openContextualDoc(panels().properties->currentNode(), m_currentScene ? m_currentScene->selectedItems() : QList<QGraphicsItem*>());
}
