#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/HardwareController.h"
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
    connect(m_nodePalettePanel, &NodePalettePanel::deleteModuleRequested, this, &LogicElementsIDE::deleteProjectModule);
    connect(m_nodePalettePanel, &NodePalettePanel::saveModuleToComputerRequested, this, &LogicElementsIDE::saveModuleToMyModules);
    connect(m_nodePalettePanel, &NodePalettePanel::deleteMyModuleRequested, this, &LogicElementsIDE::deleteMyModule);

    // Board Panel
    connect(m_boardPanel, &BoardPanel::openProjectSettingsRequested, this, &LogicElementsIDE::openProjectSettings);
    connect(m_boardPanel, &BoardPanel::changeBoardRequested, this, [this](const BoardProfile& board) {
        changeBoard(&board, "live");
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
    connect(m_comms, &BoardComms::connecting, m_hardwareController, &HardwareController::onCommsConnecting);
    connect(m_comms, &BoardComms::noAnswer, m_hardwareController, &HardwareController::onNoAnswer);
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
            startSlot(slot);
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
        // A measurement of the compiled circuit is kept with its numbers; of another circuit, it is only shown
        CompileStats stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
        if (stats.valid && m_boardPanel && !m_boardPanel->statisticsOutdated()) {
            stats.hasTiming = true;
            stats.measured = true;
            stats.measuredAt = QDateTime::currentDateTime();
            stats.scanPeriodUs = rep.scanPeriodUs; stats.worstCaseUs = rep.worstCaseUs; stats.marginUs = rep.marginUs;
            stats.abstractCycles = rep.abstractCycles; stats.marginPct = rep.marginPct;
            stats.safetyMarginPct = rep.safetyMarginPct; stats.feasible = rep.feasible;
            m_projectModel->setCompileStats(stats);
            m_projectModel->setModified(true);
            m_boardPanel->showStatistics(stats, false);
        } else if (m_boardPanel) {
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
    const auto watch = [this](auto* sender, auto signal) {
        connect(sender, signal, m_circuitTimer, qOverload<>(&QTimer::start));
        connect(sender, signal, m_projectModel, &ProjectModel::markModified);
    };
    if (m_variablePanel) watch(m_variablePanel, &VariablePanel::variableEditRequested);
    watch(VariableManager::instance(), &VariableManager::variableRegistered);
    watch(VariableManager::instance(), &VariableManager::variableChanged);
    watch(VariableManager::instance(), &VariableManager::variableUnregistered);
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