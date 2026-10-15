#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/ConnectionManager.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/utils/HelpManager.h"
#include "src/modules/ModuleEditorWindow.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/modules/ModuleEditChoiceDialog.h"
#include "src/modules/ModuleDefinitionDialog.h"
#include "src/modules/ModuleManager.h"
#include "src/modules/ModuleCreationDialog.h"
#include "src/elements/PortNodes.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/serialization/JsonSerializer.h"
#include "src/nodes/NodeFactory.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/elements/LogicNodes.h"
#include "src/nodes/CustomNodeDefinition.h"
#include "src/clipboard/ClipboardManager.h"
#include "src/boards/ProjectSettingsDialog.h"
#include "src/panels/VariablePanel.h"
#include "src/variables/VariableManager.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/dialogs/ApplicationOptionsDialog.h"
#include "src/dialogs/LowFpsPromptDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/utils/GpuUtils.h"
#include "src/styles/ThemeManager.h"
#include <iostream>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QToolButton>
#include <QtGui/QPainter>
#include <QtGui/QEnterEvent>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>


bool LogicElementsUI::s_autoLoadLastProject = true;

void LogicElementsUI::setAutoLoadLastProject(bool enable)
{
    s_autoLoadLastProject = enable;
}

bool LogicElementsUI::autoLoadLastProject()
{
    return s_autoLoadLastProject;
}

LogicElementsUI::LogicElementsUI(QWidget *parent)
    : QMainWindow(parent)
    , m_tabWidget(nullptr)
    , m_currentView(nullptr)
    , m_currentScene(nullptr)
    , m_projectTreeDock(nullptr)
    , m_nodePaletteDock(nullptr)
    , m_propertiesDock(nullptr)
    , m_consoleDock(nullptr)
    , m_moduleDock(nullptr)
    , m_boardDock(nullptr)
    , m_disasmDock(nullptr)
    , m_terminalDock(nullptr)
    , m_projectTreePanel(nullptr)
    , m_nodePalettePanel(nullptr)
    , m_propertiesPanel(nullptr)
    , m_consolePanel(nullptr)
    , m_modulePanel(nullptr)
    , m_boardPanel(nullptr)
    , m_variablePanel(nullptr)
    , m_rightTabWidget(nullptr)
    , m_addTabButton(nullptr)
    , m_disasmText(nullptr)
    , m_terminalOutput(nullptr)
    , m_terminalInput(nullptr)
    , m_hardwareToolBar(nullptr)
    , m_portCombo(nullptr)
    , m_refreshPortsBtn(nullptr)
    , m_connectBtn(nullptr)
    , m_queryBoardBtn(nullptr)
    , m_compileBtn(nullptr)
    , m_slotCombo(nullptr)
    , m_uploadBtn(nullptr)
    , m_runBtn(nullptr)
    , m_stopBtn(nullptr)
    , m_resetBtn(nullptr)
    , m_monitorAction(nullptr)
    , m_uploadProgressBar(nullptr)
    , m_currentOverlayMode(OverlayMode::Normal)
    , m_layerModeCombo(nullptr)
    , m_layerActionGroup(nullptr)
    , m_layerNormalAction(nullptr)
    , m_layerEventRec1Action(nullptr)
    , m_layerEventRec2Action(nullptr)
    , m_layerEventRec3Action(nullptr)
    , m_statusLabel(nullptr)
    , m_coordinateLabel(nullptr)
    , m_boardStatusLabel(nullptr)
    , m_projectModel(nullptr)
    , m_serializer(nullptr)
    , m_comms(nullptr)
    , m_compiler(nullptr)
    , m_recentProjectsMenu(nullptr)
{
    ui.setupUi(this);
    
    setWindowTitle("LogicElements IDE - Microcontroller PLC Studio");
    setWindowIcon(QIcon(":/LogicElementsUI/resources/icons/app_icon.svg"));
    resize(1400, 900);
    
    // Core models & engines
    m_projectModel = new ProjectModel(this);
    ClipboardManager::instance()->setProjectModel(m_projectModel);
    m_serializer = new JsonSerializer(this);
    m_comms = new BoardComms(this);
    m_compiler = new CircuitCompiler();
    AppSettings::ensureDirectoriesAndMigrate();
    ModuleManager::instance()->ensureModulesDirectory();
    ModuleManager::instance()->loadAllModules();
    VariableManager::instance()->loadVariables();

    createActions();
    setupToolBar();
    setupHardwareToolBar();
    setupDockWidgets();
    setupPanelsMenu();
    setupStatusBar();
    setupConnections();
    
    restoreWindowStateAndGeometry();
    updateRecentProjectsMenu();

    bool projectLoaded = false;
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (s_autoLoadLastProject && !isTestRun) {
        QSettings settings("LogicElements", "LogicElementsUI");
        QString lastProject = settings.value("lastProject").toString();
        if (!lastProject.isEmpty() && QFile::exists(lastProject)) {
            projectLoaded = openProjectFile(lastProject);
        }
    }

    if (!projectLoaded) {
        createNewGraph();
        m_projectModel->setModified(false);
    }

    if (m_undoStack) {
        m_undoStack->clear();
    }
    m_pendingUndoPreState = QJsonObject();

    applyDarkTheme();
    syncCustomNodesFromProfile(m_boardPanel->currentProfile());
    onRefreshPortsClicked();
    updateAddTabButtonPosition();
}

LogicElementsUI::~LogicElementsUI()
{
    if (m_serViewer) {
        delete m_serViewer;
        m_serViewer = nullptr;
    }
    if (m_eventViewer) {
        delete m_eventViewer;
        m_eventViewer = nullptr;
    }
    if (m_comms) {
        m_comms->disconnect(this);
        m_comms->setLiveMonitoringEnabled(false);
        if (m_comms->isConnected()) {
            m_comms->disconnectFromPort();
        }
        delete m_comms;
        m_comms = nullptr;
    }
    if (m_undoStack) {
        m_undoStack->disconnect();
        m_undoStack->clear();
    }
    m_undoAction = nullptr;
    m_redoAction = nullptr;
    delete m_compiler;
    m_compiler = nullptr;
}

bool LogicElementsUI::maybeSave()
{
    // Don't block on modal prompts during automated self-test runs
    if (qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"))) {
        return true;
    }

    if (!m_projectModel || !m_projectModel->isModified()) {
        return true;
    }

    QMessageBox::StandardButton ret = QMessageBox::warning(
        this,
        tr("Unsaved Changes"),
        tr("The project has unsaved changes.\nDo you want to save your changes?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save
    );

    if (ret == QMessageBox::Save) {
        return saveProject();
    } else if (ret == QMessageBox::Cancel) {
        return false;
    }
    // Discard
    return true;
}

void LogicElementsUI::closeEvent(QCloseEvent* event)
{
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    saveWindowStateAndGeometry();
    if (m_serViewer && m_serViewer->isVisible()) {
        m_serViewer->close();
    }
    if (m_eventViewer && m_eventViewer->isVisible()) {
        m_eventViewer->close();
    }
    if (m_comms) {
        m_comms->disconnect(this);
        m_comms->setLiveMonitoringEnabled(false);
        if (m_comms->isConnected()) {
            m_comms->disconnectFromPort();
        }
    }
    QMainWindow::closeEvent(event);
}

void LogicElementsUI::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    static bool inResize = false;
    if (inResize) return;
    inResize = true;
    if (m_propertiesDock && !m_propertiesDock->isFloating() && m_propertiesDock->isVisible()) {
        auto* inspDock = dynamic_cast<InspectorDockWidget*>(m_propertiesDock);
        if (inspDock && inspDock->userWidth() >= 180) {
            resizeDocks({m_propertiesDock}, {inspDock->userWidth()}, Qt::Horizontal);
        }
    }
    inResize = false;
}

void LogicElementsUI::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F1) {
        openDocumentation();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool LogicElementsUI::eventFilter(QObject* watched, QEvent* event)
{
    if (m_tabWidget && watched == m_tabWidget->tabBar()) {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest ||
            event->type() == QEvent::Show || event->type() == QEvent::Move ||
            event->type() == QEvent::ChildAdded || event->type() == QEvent::ChildRemoved) {
            updateAddTabButtonPosition();
            QTimer::singleShot(0, this, &LogicElementsUI::updateAddTabButtonPosition);
        }
    }
    if (watched && (event->type() == QEvent::Resize || event->type() == QEvent::Paint ||
                    event->type() == QEvent::LayoutRequest || event->type() == QEvent::Move)) {
        if (auto* overlay = watched->findChild<QLabel*>("moduleScopeOverlay")) {
            if (overlay->pos() != QPoint(16, 16)) {
                overlay->move(16, 16);
            }
            overlay->raise();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void LogicElementsUI::updateAddTabButtonPosition()
{
    if (!m_tabWidget || !m_addTabButton) return;
    QTabBar* bar = m_tabWidget->tabBar();
    if (!bar) return;

    int count = m_tabWidget->count();
    const int btnWidth = 20;
    const int btnHeight = 20;

    int y = 0;
    if (count > 0) {
        QRect lastRect = bar->tabRect(count - 1);
        y = lastRect.top() + qMax(0, (lastRect.height() - btnHeight) / 2);
        int x = lastRect.right() + 4;

        if (x + btnWidth <= bar->width()) {
            m_addTabButton->move(x, y);
        } else {
            m_addTabButton->move(qMax(0, bar->width() - btnWidth - 4), y);
        }
    } else {
        y = qMax(0, (bar->height() - btnHeight) / 2);
        m_addTabButton->move(6, y);
    }

    m_addTabButton->show();
    m_addTabButton->raise();
}

void LogicElementsUI::openUserManual()
{
    HelpManager::openGuide("USER_MANUAL.md", this);
}

void LogicElementsUI::openDocumentation()
{
    if (m_propertiesPanel && m_propertiesPanel->currentNode()) {
        HelpManager::openElementDoc(m_propertiesPanel->currentNode()->nodeType(), this);
        return;
    }
    if (m_currentScene) {
        QList<QGraphicsItem*> selected = m_currentScene->selectedItems();
        for (QGraphicsItem* item : selected) {
            if (NodeBase* node = dynamic_cast<NodeBase*>(item)) {
                HelpManager::openElementDoc(node->nodeType(), this);
                return;
            }
        }
    }
    HelpManager::openGuide("USER_MANUAL.md", this);
}

void LogicElementsUI::openModulesGuide()
{
    HelpManager::openGuide("MODULES_AND_VARIABLES_GUIDE.md", this);
}

void LogicElementsUI::openDspProtectionGuide()
{
    HelpManager::openGuide("DSP_AND_PROTECTION_GUIDE.md", this);
}

void LogicElementsUI::openCompilerGuide()
{
    HelpManager::openGuide("COMPILER_GUIDE.md", this);
}

void LogicElementsUI::openPlatformGuide()
{
    HelpManager::openGuide("PLATFORM_GUIDE.md", this);
}

void LogicElementsUI::openCustomNodesGuide()
{
    HelpManager::openGuide("CUSTOM_NODES_GUIDE.md", this);
}

void LogicElementsUI::openBoardProfilesGuide()
{
    HelpManager::openGuide("COMMUNICATIONS_BOARD_PROFILES.md", this);
}

void LogicElementsUI::openDocsFolder()
{
    HelpManager::openDocsFolder();
}

void LogicElementsUI::openAboutDialog()
{
    QMessageBox::about(this, "About LogicElements",
        "<h3>LogicElements PLC CAD & Runtime</h3>"
        "<p><b>Version 2.4.0</b></p>"
        "<p>A deterministic, real-time logic execution runtime and visual CAD environment "
        "designed for embedded microcontrollers (RP2040, RP2350, STM32, ESP32).</p>"
        "<p>Includes offline documentation, rich element tooltips, "
        "ANSI/IEEE power protection relays (ANSI 51, 87, 21), and DSP filters.</p>"
        "<p>Documentation is located in the <code>docs/</code> directory.</p>"
    );
}

void LogicElementsUI::createNewGraph()
{
    QString graphName = QString("Circuit %1").arg(m_projectModel->graphs().size() + 1);
    NodeGraph* graph = new NodeGraph(graphName, m_projectModel);
    m_projectModel->addGraph(graph);
    m_projectModel->setCurrentGraph(graph);

    NodeGraphicsScene* scene = new NodeGraphicsScene(this);
    scene->setProjectModel(m_projectModel);
    scene->setGridVisible(m_toggleGridAction->isChecked());
    scene->setSnapToGrid(m_toggleSnapAction->isChecked());
    scene->setOverlayMode(m_currentOverlayMode);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
    NodeGraphicsView* view = new NodeGraphicsView(scene, this);
    setupViewSignals(view);

    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(graph)));
    int tabIndex = m_tabWidget->addTab(view, graphName);
    m_tabWidget->setCurrentIndex(tabIndex);
    updateAddTabButtonPosition();

    m_currentView = view;
    m_currentScene = scene;
    m_nodePalettePanel->setScene(scene);

    connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
        createNodeAtPosition(nodeType, position);
    });

    connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
        m_propertiesPanel->setNode(node);
        if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
    });
    connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
        if (auto* mod = qobject_cast<ModuleNode*>(node)) {
            openModuleEditor(mod->definition(), mod);
        }
    });
    connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, graph](NodeBase* node) {
        if (graph) {
            graph->removeNode(node);
        }
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, graph](NodeConnection* connection) {
        if (graph) {
            graph->addConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, graph](NodeConnection* connection) {
        if (graph) {
            graph->removeConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, graph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (graph) {
                graph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                setupModuleNodeConnections(mod);
            }
        }
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
    connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

    m_consolePanel->logInfo(QString("Created circuit tab: %1").arg(graphName));
}

void LogicElementsUI::openGraph(const QString& graphName)
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (m_tabWidget->tabText(i) == graphName) {
            m_tabWidget->setCurrentIndex(i);
            return;
        }
    }
}

void LogicElementsUI::syncCircuitUsage()
{
    if (!m_boardPanel) return;

    int dinCount = 0, doutCount = 0, boolRegs = 0, floats = 0, timers = 0, counters = 0;
    int ainCount = 0, intRegs = 0, complexRegs = 0, dspCount = 0;
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = false;

    for (int i = 0; i < m_tabWidget->count(); ++i) {
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(m_tabWidget->widget(i));
        if (!view || !view->scene()) continue;

        for (QGraphicsItem* item : view->scene()->items()) {
            NodeBase* n = dynamic_cast<NodeBase*>(item);
            if (!n) continue;
            QString t = n->nodeType().toUpper();
            if (t == "INPUT" || t == "DIGITALINPUT") dinCount++;
            else if (t == "OUTPUT" || t == "DIGITALOUTPUT") doutCount++;
            else if (t == "AIN" || t == "ANALOGINPUT") ainCount++;
            else if (t == "AOUT" || t == "ANALOGOUTPUT") { /* Analog Output */ }
            else if (t == "BOOLREGISTER" || t == "BOOL_REGISTER") boolRegs++;
            else if (t == "FLOATREGISTER" || t == "FLOAT_REGISTER") floats++;
            else if (t == "INTREGISTER" || t == "INTEGERREGISTER" || t == "INT_REGISTER") intRegs++;
            else if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER") { complexRegs++; usesComplex = true; }
            else if (t == "TON" || t == "TOF" || t == "TP") timers++;
            else if (t == "CTU" || t == "CTD" || t == "CTUD") counters++;

            if (t == "PID" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") usesProt = true;
            if (t == "I2C" || t == "SPI") usesBus = true;
            if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
                usesDsp = true;
                dspCount++;
            }
            if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER" || t == "RECT2POLAR" || t == "POLAR2RECT" || t == "PHASOR_SHIFT" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") {
                usesComplex = true;
            }
        }
    }

    int estArena = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(dinCount),
        static_cast<quint16>(doutCount),
        static_cast<quint16>(boolRegs),
        static_cast<quint16>(floats),
        static_cast<quint16>(intRegs),
        static_cast<quint16>(complexRegs),
        static_cast<quint16>(ainCount)
    );
    int estStateImg = timers * 16 + counters * 8 + dspCount * 24;
    int estWorkspace = estArena + estStateImg;

    int estBytes = static_cast<int>(sizeof(LogicElements::BinaryHeader)) + (dinCount + doutCount + boolRegs + floats + intRegs + complexRegs + timers + counters + dspCount) * static_cast<int>(sizeof(LogicElements::BinaryInstruction));
    int nvramBytes = m_projectModel ? static_cast<int>(m_projectModel->calculateTotalNvramBytes()) : 0;

    m_boardPanel->updateUsage(dinCount, doutCount, boolRegs, floats, timers, counters, estBytes,
                              usesProt, usesBus, ainCount,
                              intRegs, complexRegs, estWorkspace,
                              usesDsp, dspCount, usesComplex, nvramBytes);
    updateAllModuleEditorOverlays();
}

void LogicElementsUI::syncProjectModelFromScenes()
{
    if (!m_projectModel) return;

    QStringList openTabNames;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QString sheetName = m_tabWidget->tabText(i);
        openTabNames.append(sheetName);

        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(m_tabWidget->widget(i));
        if (!view || !view->scene()) continue;
        NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(view->scene());
        if (!scene) continue;

        NodeGraph* graph = m_projectModel->getGraph(sheetName);
        if (!graph) {
            graph = new NodeGraph(sheetName, m_projectModel);
            m_projectModel->addGraph(graph);
        }

        // Collect all nodes and connections from this scene efficiently
        QList<NodeBase*> sceneNodes;
        QSet<NodeBase*> nodeSet;
        QList<NodeConnection*> sceneConns;
        QSet<NodeConnection*> connSet;

        if (scene->connectionManager()) {
            sceneConns = scene->connectionManager()->getConnections();
            for (NodeConnection* c : sceneConns) {
                connSet.insert(c);
            }
        }

        const auto sceneItems = scene->items();
        sceneNodes.reserve(sceneItems.size());
        for (QGraphicsItem* item : sceneItems) {
            if (auto* n = dynamic_cast<NodeBase*>(item)) {
                if (!nodeSet.contains(n)) {
                    nodeSet.insert(n);
                    sceneNodes.append(n);
                }
            } else if (auto* c = dynamic_cast<NodeConnection*>(item)) {
                if (!connSet.contains(c)) {
                    connSet.insert(c);
                    sceneConns.append(c);
                }
            }
        }

        graph->setNodes(sceneNodes);
        graph->setConnections(sceneConns);
    }

    // Remove any graphs from project model that no longer correspond to an open tab
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!openTabNames.contains(g->name())) {
            m_projectModel->removeGraph(g);
        }
    }
}

void LogicElementsUI::exportConfiguration()
{
    syncProjectModelFromScenes();
    QString initialPath = QDir(getLastSaveLocation()).filePath("circuit.json");
    QString fileName = QFileDialog::getSaveFileName(this, "Export LogicElements Circuit JSON", initialPath, "JSON (*.json)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        if (m_serializer->exportLogicElementsJson(m_projectModel, m_boardPanel->currentProfile(), fileName)) {
            m_consolePanel->logInfo(QString("Successfully exported circuit JSON: %1").arg(fileName));
        } else {
            m_consolePanel->logError("Failed to export circuit JSON.");
        }
    }
}

void LogicElementsUI::exportCHeader()
{
    syncProjectModelFromScenes();
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        compileCircuit();
    }
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        return;
    }
    QString initialPath = QDir(getLastSaveLocation()).filePath("le_program.h");
    QString fileName = QFileDialog::getSaveFileName(this, "Export C Embedded Header", initialPath, "C Headers (*.h)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        QFile f(fileName);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(m_latestCHeader.toUtf8());
            f.close();
            m_consolePanel->logInfo(QString("Exported C embedded program header: %1").arg(fileName));
        }
    }
}

void LogicElementsUI::exportDisassembly()
{
    if (m_latestBinary.isEmpty()) {
        compileCircuit();
    }
    if (m_latestBinary.isEmpty()) {
        return;
    }
    QString initialPath = QDir(getLastSaveLocation()).filePath("disassembly.txt");
    QString fileName = QFileDialog::getSaveFileName(this, "Export Disassembly Listing", initialPath, "Text Files (*.txt)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        QFile f(fileName);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(m_disasmText->toPlainText().toUtf8());
            f.close();
            m_consolePanel->logInfo(QString("Exported disassembly listing: %1").arg(fileName));
        }
    }
}

void LogicElementsUI::importBinaryProgram(const QString& filePath)
{
    QString selectedPath = filePath;
    if (selectedPath.isEmpty()) {
        QString initialDir = getLastOpenLocation();
        selectedPath = QFileDialog::getOpenFileName(this, "Import Compiled LogicElements Binary (.lebin)", initialDir, "LogicElements Binary (*.lebin);;All Files (*.*)");
    }
    if (selectedPath.isEmpty()) return;
    setLastOpenLocation(selectedPath);

    QFile file(selectedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Failed to open binary file: %1").arg(selectedPath));
        }
        QMessageBox::warning(this, "Import Failed", QString("Could not open binary file:\n%1").arg(selectedPath));
        return;
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.size() < static_cast<int>(sizeof(LogicElements::BinaryHeader))) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary file: size (%1 bytes) is smaller than header (%2 bytes)")
                                     .arg(data.size()).arg(sizeof(LogicElements::BinaryHeader)));
        }
        QMessageBox::warning(this, "Invalid Binary", "File is smaller than LogicElements binary header.");
        return;
    }

    const auto* hdr = reinterpret_cast<const LogicElements::BinaryHeader*>(data.constData());
    if (hdr->magic != LogicElements::BIN_MAGIC) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary magic: 0x%1 (expected 0x%2)")
                                     .arg(hdr->magic, 8, 16, QChar('0'))
                                     .arg(LogicElements::BIN_MAGIC, 8, 16, QChar('0')));
        }
        QMessageBox::warning(this, "Invalid Binary", "File does not contain valid LogicElements binary magic (LEB1).");
        return;
    }

    m_latestBinary = data;

    // Disassemble program into disassembly dock
    QString disasm = CircuitCompiler::disassemble(data, hdr->bool_reg_count, hdr->float_reg_count, hdr->int_reg_count);
    if (m_disasmText) {
        m_disasmText->setPlainText(disasm);
    }
    if (m_disasmDock) {
        m_disasmDock->show();
        m_disasmDock->raise();
    }

    // Update board panel usage bars with accurate metrics from the binary header
    if (m_boardPanel) {
        int dinCount = hdr->digital_in_count;
        int doutCount = hdr->digital_out_count;
        int ainCount = hdr->analog_in_count;
        int boolCount = hdr->bool_reg_count;
        int floatCount = hdr->float_reg_count;
        int intCount = hdr->int_reg_count;
        int cmplxCount = hdr->complex_reg_count;
        int timerCount = 0; // State groups hold timers/counters
        int counterCount = 0;
        int bytecodeBytes = data.size();

        int regArena = LogicElements::calculateRegisterArenaBytes(dinCount, doutCount, boolCount, floatCount, intCount, cmplxCount, ainCount);
        int totalWorkspace = regArena + hdr->state_img_len;

        m_boardPanel->updateUsage(dinCount, doutCount, boolCount, floatCount, timerCount, counterCount,
                                  bytecodeBytes, false, false, ainCount, intCount, cmplxCount,
                                  totalWorkspace, false, 0, (cmplxCount > 0), 0);
    }

    QString infoMsg = QString("Imported binary program '%1' (%2, %3 instructions, CRC32: 0x%4)")
                      .arg(QFileInfo(selectedPath).fileName())
                      .arg(LogicElements::formatBytes(data.size()))
                      .arg(hdr->instruction_count)
                      .arg(hdr->crc32, 8, 16, QChar('0')).toUpper();

    if (m_consolePanel) {
        m_consolePanel->logInfo(infoMsg);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(infoMsg);
    }
}

void LogicElementsUI::newProject()
{
    if (!maybeSave()) {
        return;
    }

    m_propertiesPanel->clearNode();
    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }
    VariableManager::instance()->clearVariables();
    if (m_variablePanel) {
        m_variablePanel->refreshVariables();
    }
    if (m_disasmText) {
        m_disasmText->clear();
    }
    if (m_consolePanel) {
        m_consolePanel->clear();
    }
    m_projectModel->newProject();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }
    createNewGraph();
    m_projectModel->setModified(false);
    if (m_undoStack) {
        m_undoStack->clear();
    }
    m_pendingUndoPreState = QJsonObject();
    updateWindowTitle();
    syncCircuitUsage();
    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
    m_consolePanel->logInfo("New project created.");
}

void LogicElementsUI::openProject()
{
    if (!maybeSave()) {
        return;
    }

    QString initialDir = getLastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this, "Open Project", initialDir, "Logic Elements Project (*.lep *.json)");
    if (!fileName.isEmpty()) {
        setLastOpenLocation(fileName);
        openProjectFile(fileName);
    }
}

bool LogicElementsUI::openProjectFile(const QString& fileName)
{
    if (fileName.isEmpty()) return false;
    if (!QFile::exists(fileName)) {
        m_consolePanel->logError(QString("Project file does not exist: %1").arg(fileName));
        return false;
    }
    setLastOpenLocation(fileName);

    m_propertiesPanel->clearNode();

    // Delete existing tab widgets and scenes cleanly
    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }

    // Clear existing graphs and variables so old ones don't remain
    m_projectModel->clearProject();
    VariableManager::instance()->clearVariables();
    if (m_disasmText) {
        m_disasmText->clear();
    }

    if (m_serializer->loadProjectFromFile(m_projectModel, fileName)) {
        m_consolePanel->logInfo(QString("Project opened: %1").arg(fileName));
        m_projectModel->setProjectFilePath(fileName);
        m_projectModel->setNewProject(false);
        m_projectModel->setModified(false);

        for (NodeGraph* g : m_projectModel->graphs()) {
            NodeGraphicsScene* scene = new NodeGraphicsScene(this);
            scene->setProjectModel(m_projectModel);
            scene->setGridVisible(m_toggleGridAction->isChecked());
            scene->setSnapToGrid(m_toggleSnapAction->isChecked());
            scene->setOverlayMode(m_currentOverlayMode);
            connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
            NodeGraphicsView* view = new NodeGraphicsView(scene, this);
            setupViewSignals(view);

            for (NodeBase* n : g->nodes()) {
                scene->addNode(n);
                if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                    setupModuleNodeConnections(mod);
                }
            }
            for (NodeConnection* c : g->connections()) {
                scene->addConnection(c);
                c->updatePath();
            }

            connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
                createNodeAtPosition(nodeType, position);
            });
            connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
                m_propertiesPanel->setNode(node);
                if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
            });
            connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
            connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    openModuleEditor(mod->definition(), mod);
                }
            });
            connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, g](NodeBase* node) {
                if (g) {
                    g->removeNode(node);
                }
                syncCircuitUsage();
            });
            connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, g](NodeConnection* connection) {
                if (g) {
                    g->addConnection(connection);
                }
            });
            connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, g](NodeConnection* connection) {
                if (g) {
                    g->removeConnection(connection);
                }
            });
            connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
            connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, g](const QList<NodeBase*>& pasted) {
                for (NodeBase* node : pasted) {
                    if (g) {
                        g->addNode(node);
                    }
                    if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                        setupModuleNodeConnections(mod);
                    }
                }
                syncCircuitUsage();
            });
            connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
            connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

            view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(g)));
            m_tabWidget->addTab(view, g->name());
        }

        if (m_tabWidget->count() > 0) {
            m_tabWidget->setCurrentIndex(0);
            m_currentView = qobject_cast<NodeGraphicsView*>(m_tabWidget->currentWidget());
            m_currentScene = m_currentView ? qobject_cast<NodeGraphicsScene*>(m_currentView->scene()) : nullptr;
            if (m_nodePalettePanel) {
                m_nodePalettePanel->setScene(m_currentScene);
            }
            m_projectModel->setCurrentGraph(m_projectModel->graphs().first());
        } else {
            createNewGraph();
        }
        updateAddTabButtonPosition();

        if (m_undoStack) {
            m_undoStack->clear();
        }
        m_pendingUndoPreState = QJsonObject();

        // Restore board profile (prefer embedded profile, fallback to user configs or built-ins)
        BoardProfile prof = m_projectModel->boardProfile();
        QString boardName = prof.name().trimmed().isEmpty() ? m_projectModel->targetDevice().trimmed() : prof.name().trimmed();
        if (!boardName.isEmpty()) {
            BoardProfile canonicalProf;
            bool foundCanonical = false;
            auto userConfigs = BoardProfile::loadUserConfigs();
            if (userConfigs.contains(boardName)) {
                canonicalProf = userConfigs[boardName];
                foundCanonical = true;
            } else {
                for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
                    if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                        it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                        canonicalProf = it.value();
                        foundCanonical = true;
                        break;
                    }
                }
            }

            if (!foundCanonical) {
                auto builtins = BoardProfile::builtinProfiles();
                if (builtins.contains(boardName)) {
                    canonicalProf = builtins[boardName];
                    foundCanonical = true;
                } else {
                    for (auto it = builtins.begin(); it != builtins.end(); ++it) {
                        if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                            it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                            canonicalProf = it.value();
                            foundCanonical = true;
                            break;
                        }
                    }
                }
            }

            if (foundCanonical) {
                if (prof.name().trimmed().isEmpty()) {
                    prof = canonicalProf;
                } else {
                    // Merge any custom nodes from canonical profile that are not yet in prof
                    for (const auto& def : canonicalProf.customNodes()) {
                        if (!prof.hasCustomNode(def.typeId)) {
                            prof.addCustomNode(def);
                        }
                    }
                }
            }
        }
        if (prof.name().trimmed().isEmpty()) {
            prof = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile::createDefaultSTM32();
        }

        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            prof.setPinAlias(it.key(), it.value());
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            prof.setPinDebounce(it.key(), it.value());
        }

        m_projectModel->setBoardProfile(prof);
        m_boardPanel->setProfile(prof);
        m_propertiesPanel->setBoardProfile(prof);
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(prof);
        }
        syncCustomNodesFromProfile(prof);
        synchronizeAllNodeAliases(prof);

        updateWindowTitle();
        syncCircuitUsage();
        addRecentProject(fileName);
        if (m_serViewer) m_serViewer->setProjectModel(m_projectModel);
        if (m_eventViewer) m_eventViewer->setProjectModel(m_projectModel);
        if (m_variablePanel) m_variablePanel->refreshVariables();
        return true;
    } else {
        m_consolePanel->logError(QString("Failed to open project: %1").arg(fileName));
        createNewGraph();
        if (m_variablePanel) m_variablePanel->refreshVariables();
        return false;
    }
}

QStringList LogicElementsUI::recentProjects() const
{
    QSettings settings("LogicElements", "LogicElementsUI");
    return settings.value("recentProjects").toStringList();
}

void LogicElementsUI::addRecentProject(const QString& filePath)
{
    if (filePath.trimmed().isEmpty()) return;
    QString cleanPath = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();
    files.removeAll(cleanPath);
    files.prepend(cleanPath);
    while (files.size() > MAX_RECENT_PROJECTS) {
        files.removeLast();
    }
    settings.setValue("recentProjects", files);
    settings.setValue("lastProject", cleanPath);

    updateRecentProjectsMenu();
}

void LogicElementsUI::clearRecentProjects()
{
    QSettings settings("LogicElements", "LogicElementsUI");
    settings.remove("recentProjects");
    settings.remove("lastProject");
    updateRecentProjectsMenu();
}

void LogicElementsUI::updateRecentProjectsMenu()
{
    if (!m_recentProjectsMenu) return;
    m_recentProjectsMenu->clear();

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();

    if (files.isEmpty()) {
        QAction* emptyAction = m_recentProjectsMenu->addAction("No Recent Projects");
        emptyAction->setEnabled(false);
        return;
    }

    for (int i = 0; i < files.size(); ++i) {
        const QString& path = files.at(i);
        QString fileName = QFileInfo(path).fileName();
        QString actionText = QString("&%1. %2").arg(i + 1).arg(fileName);
        QAction* action = m_recentProjectsMenu->addAction(actionText);
        action->setToolTip(path);
        action->setStatusTip(path);
        connect(action, &QAction::triggered, this, [this, path]() {
            openProjectFile(path);
        });
    }

    m_recentProjectsMenu->addSeparator();
    QAction* clearAction = m_recentProjectsMenu->addAction("Clear Recent Projects");
    connect(clearAction, &QAction::triggered, this, &LogicElementsUI::clearRecentProjects);
}

void LogicElementsUI::saveWindowStateAndGeometry()
{
    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsUI");

    QByteArray geom = saveGeometry();
    QByteArray state = saveState();

    iniSettings.setValue("geometry", geom);
    iniSettings.setValue("windowState", state);
    regSettings.setValue("geometry", geom);
    regSettings.setValue("windowState", state);

    if (!isMinimized()) {
        iniSettings.setValue("windowPos", pos());
        iniSettings.setValue("windowSize", size());
        regSettings.setValue("windowPos", pos());
        regSettings.setValue("windowSize", size());
    }
    iniSettings.setValue("isMaximized", isMaximized());
    regSettings.setValue("isMaximized", isMaximized());
    iniSettings.sync();
}

void LogicElementsUI::restoreWindowStateAndGeometry()
{
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (isTestRun) {
        resize(1400, 900);
        return;
    }

    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QSettings regSettings("LogicElements", "LogicElementsUI");

    QByteArray geom = iniSettings.value("geometry").toByteArray();
    if (geom.isEmpty()) {
        geom = regSettings.value("geometry").toByteArray();
    }
    if (!geom.isEmpty()) {
        restoreGeometry(geom);
    } else {
        QVariant sizeVal = iniSettings.contains("windowSize") ? iniSettings.value("windowSize") : regSettings.value("windowSize");
        if (sizeVal.isValid()) {
            resize(sizeVal.toSize());
        } else {
            resize(1400, 900);
        }
        QVariant posVal = iniSettings.contains("windowPos") ? iniSettings.value("windowPos") : regSettings.value("windowPos");
        if (posVal.isValid()) {
            move(posVal.toPoint());
        }
        bool isMax = iniSettings.contains("isMaximized") ? iniSettings.value("isMaximized").toBool() : regSettings.value("isMaximized", false).toBool();
        if (isMax) {
            showMaximized();
        }
    }
    QByteArray state = iniSettings.value("windowState").toByteArray();
    if (state.isEmpty()) {
        state = regSettings.value("windowState").toByteArray();
    }
    if (!state.isEmpty()) {
        restoreState(state);
    }
}

bool LogicElementsUI::saveProject()
{
    syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }
    if (m_projectModel->isNewProject()) {
        return saveProjectAs();
    }
    bool success = m_serializer->saveProjectToFile(m_projectModel, m_projectModel->projectFilePath());
    if (success) {
        m_projectModel->setModified(false);
        setLastSaveLocation(m_projectModel->projectFilePath());
        m_consolePanel->logInfo(QString("Project saved: %1").arg(m_projectModel->projectFilePath()));
        addRecentProject(m_projectModel->projectFilePath());
    }
    return success;
}

bool LogicElementsUI::saveProjectAs()
{
    syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_boardPanel) {
        m_projectModel->setBoardProfile(m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_boardPanel->currentProfile().name());
    }

    QString defaultFileName = "project.lep";
    if (m_projectModel && !m_projectModel->projectFilePath().isEmpty()) {
        defaultFileName = QFileInfo(m_projectModel->projectFilePath()).fileName();
    }
    QString saveDir = getLastSaveLocation();
    QString initialPath = QDir(saveDir).filePath(defaultFileName);

    QString fileName = QFileDialog::getSaveFileName(this, "Save Project As", initialPath, "Logic Elements Project (*.lep)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        if (m_serializer->saveProjectToFile(m_projectModel, fileName)) {
            m_projectModel->setProjectFilePath(fileName);
            m_projectModel->setNewProject(false);
            m_projectModel->setModified(false);
            updateWindowTitle();
            m_consolePanel->logInfo(QString("Project saved: %1").arg(fileName));
            addRecentProject(fileName);
            return true;
        }
    }
    return false;
}

void LogicElementsUI::openProjectSettings()
{
    syncProjectModelFromScenes();
    ProjectSettingsDialog dlg(m_projectModel, m_boardPanel->currentProfile(), this);
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, &LogicElementsUI::onQueryBoardClicked);
    if (dlg.exec() == QDialog::Accepted) {
        if (!dlg.projectName().isEmpty()) {
            m_projectModel->setProjectName(dlg.projectName());
            updateWindowTitle();
        }
        if (!dlg.projectVersion().isEmpty()) {
            m_projectModel->setProjectVersion(dlg.projectVersion());
        }
        ProjectInfo pInfo = m_projectModel->projectInfo();
        pInfo.description = dlg.projectDescription();
        m_projectModel->setProjectInfo(pInfo);

        BoardProfile chosen = dlg.selectedProfile();
        m_projectModel->setTargetDevice(chosen.name());

        // Extract circuit designer aliases and debounces into ProjectModel
        QMap<QString, QString> aliases;
        QMap<QString, int> debounces;
        for (const auto& p : chosen.inputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
            debounces[normKey] = p.debounceMs;
        }
        for (const auto& p : chosen.outputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogOutputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        m_projectModel->setPinAliases(aliases);
        m_projectModel->setPinDebounceOverrides(debounces);
        m_projectModel->setBoardProfile(chosen);
        m_projectModel->setModified(true);

        m_boardPanel->setProfile(chosen);
        m_propertiesPanel->setBoardProfile(chosen);
        if (m_projectModel) {
            m_propertiesPanel->setScanRateHz(m_projectModel->scanRateHz());
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(chosen);
        }
        syncCustomNodesFromProfile(chosen);
        synchronizeAllNodeAliases(chosen);
        for (auto* view : allGraphicsViews()) {
            if (view->scene()) view->scene()->update();
            if (view->viewport()) view->viewport()->update();
        }
        m_propertiesPanel->updateProperties();

        if (m_variablePanel) {
            m_variablePanel->refreshVariables();
        }

        m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(chosen.name(), m_comms->isConnected() ? "Connected" : "Disconnected"));
        syncCircuitUsage();
        m_consolePanel->logInfo(QString("Updated target board profile to: %1").arg(chosen.name()));
    }
}

void LogicElementsUI::openApplicationOptions(int initialTabIndex)
{
    ApplicationOptionsDialog dlg(this);
    if (initialTabIndex >= 0 && dlg.tabWidget() && initialTabIndex < dlg.tabWidget()->count()) {
        dlg.tabWidget()->setCurrentIndex(initialTabIndex);
    }
    connect(&dlg, &ApplicationOptionsDialog::optionsApplied, this, [this]() {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_undoStack->clear();
            m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
        }
        if (m_consolePanel) {
            m_consolePanel->logInfo("Application options updated.");
        }
    });
    if (dlg.exec() == QDialog::Accepted) {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_undoStack->clear();
            m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
        }
    }
}

void LogicElementsUI::setupViewSignals(NodeGraphicsView* view)
{
    if (!view) return;
    connect(view, &NodeGraphicsView::lowFpsDetected, this, &LogicElementsUI::onLowFpsDetected);
    view->setHardwareAcceleration(AppSettings::hardwareAccelerationEnabled(), AppSettings::msaaSamples());
    if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
        sc->setGridStyle(AppSettings::gridStyle());
        sc->setGridSize(AppSettings::gridStepSize());
        sc->setGridVisible(m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid());
        disconnect(sc, &NodeGraphicsScene::createRegionRequested, this, nullptr);
        connect(sc, &NodeGraphicsScene::createRegionRequested, this, [this](const QPointF& fallbackPos) {
            createRegionFromSelection(fallbackPos);
        });
    }
}

void LogicElementsUI::onLowFpsDetected(double fps)
{
    // Strictly only when hardware acceleration is disabled
    if (AppSettings::hardwareAccelerationEnabled() || AppSettings::suppressLowFpsPrompt() || !AppSettings::lowFpsPromptEnabled()) {
        return;
    }

    if (m_performanceBanner) {
        m_performanceBanner->showBanner(fps);
    }
}

QList<NodeGraphicsView*> LogicElementsUI::allGraphicsViews() const
{
    QList<NodeGraphicsView*> views;
    if (!m_tabWidget) return views;
    for (int t = 0; t < m_tabWidget->count(); ++t) {
        QWidget* w = m_tabWidget->widget(t);
        if (auto* v = qobject_cast<NodeGraphicsView*>(w)) {
            if (!views.contains(v)) views.append(v);
        } else if (w) {
            for (auto* childView : w->findChildren<NodeGraphicsView*>()) {
                if (childView && !views.contains(childView)) {
                    views.append(childView);
                }
            }
        }
    }
    return views;
}

void LogicElementsUI::applyHardwareAccelerationToAllViews()
{
    bool enabled = AppSettings::hardwareAccelerationEnabled();
    int msaa = AppSettings::msaaSamples();
    if (enabled && m_performanceBanner) {
        m_performanceBanner->hideBanner();
    }
    for (auto* v : allGraphicsViews()) {
        v->setHardwareAcceleration(enabled, msaa);
    }
}

void LogicElementsUI::setGridStyle(AppSettings::GridStyle style)
{
    AppSettings::setGridStyle(style);
    applyGridSettingsToAllViews();
    if (m_gridLinesAction) m_gridLinesAction->setChecked(style == AppSettings::GridStyle::Lines);
    if (m_gridPointsAction) m_gridPointsAction->setChecked(style == AppSettings::GridStyle::Points);
    if (m_gridBothAction) m_gridBothAction->setChecked(style == AppSettings::GridStyle::LinesAndPoints);
}

void LogicElementsUI::applyGridSettingsToAllViews()
{
    AppSettings::GridStyle style = AppSettings::gridStyle();
    int step = AppSettings::gridStepSize();
    bool show = m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid();

    auto updateScene = [style, step, show](NodeGraphicsScene* sc) {
        if (!sc) return;
        sc->setGridStyle(style);
        sc->setGridSize(step);
        sc->setGridVisible(show);
    };

    if (m_currentScene) {
        updateScene(m_currentScene);
    }
    for (auto* v : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
            updateScene(sc);
        }
    }
}

void LogicElementsUI::setupAutosaveTimer()
{
    if (!m_autosaveTimer) {
        m_autosaveTimer = new QTimer(this);
        connect(m_autosaveTimer, &QTimer::timeout, this, &LogicElementsUI::performAutosave);
    }
    if (AppSettings::autosaveEnabled()) {
        int intervalMs = AppSettings::autosaveIntervalMinutes() * 60 * 1000;
        m_autosaveTimer->start(intervalMs);
    } else {
        m_autosaveTimer->stop();
    }
}

void LogicElementsUI::performAutosave()
{
    if (!AppSettings::autosaveEnabled()) return;
    if (!m_projectModel) return;

    // Check if there is any content to autosave
    bool hasNodes = false;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (g && !g->nodes().isEmpty()) {
            hasNodes = true;
            break;
        }
    }
    if (!hasNodes) {
        for (ModuleDefinition* m : m_projectModel->modules()) {
            if (m && m->graph() && !m->graph()->nodes().isEmpty()) {
                hasNodes = true;
                break;
            }
        }
    }
    if (!hasNodes) return;

    QString projName = m_projectModel->projectName().trimmed();
    if (projName.isEmpty()) {
        projName = "Untitled";
    }
    static const QRegularExpression invalidChars(R"([<>:"/\\|?*])");
    projName.replace(invalidChars, "_");

    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString fileName = QString("%1_autosave_%2.leproj").arg(projName, timestamp);
    QString autosavesDir = AppSettings::autosavesDirectory();
    QString fullPath = QDir(autosavesDir).filePath(fileName);

    if (m_serializer && m_serializer->saveProjectToFile(m_projectModel, fullPath)) {
        int pruned = AppSettings::pruneAutosaves();
        if (m_consolePanel) {
            QString msg = QString("Autosaved project to %1").arg(fileName);
            if (pruned > 0) {
                msg += QString(" (purged %1 older autosave(s))").arg(pruned);
            }
            m_consolePanel->logInfo(msg);
        }
    }
}

class ProjectSnapshotCommand : public QUndoCommand
{
public:
    ProjectSnapshotCommand(LogicElementsUI* ui,
                           const QJsonObject& beforeState,
                           const QJsonObject& afterState,
                           const QString& actionText,
                           QUndoCommand* parent = nullptr)
        : QUndoCommand(actionText, parent)
        , m_ui(ui)
        , m_beforeState(beforeState)
        , m_afterState(afterState)
        , m_isFirstRedo(true)
    {
    }

    void undo() override
    {
        if (m_ui) {
            m_ui->restoreProjectSnapshot(m_beforeState);
        }
    }

    void redo() override
    {
        if (m_isFirstRedo) {
            m_isFirstRedo = false;
            return;
        }
        if (m_ui) {
            m_ui->restoreProjectSnapshot(m_afterState);
        }
    }

private:
    LogicElementsUI* m_ui;
    QJsonObject m_beforeState;
    QJsonObject m_afterState;
    bool m_isFirstRedo;
};

QJsonObject LogicElementsUI::captureProjectSnapshot()
{
    syncProjectModelFromScenes();
    if (!m_projectModel || !m_serializer) return QJsonObject();
    QJsonObject snapshot = m_serializer->serializeProject(m_projectModel).object();
    if (m_tabWidget) {
        snapshot["__activeTabIndex"] = m_tabWidget->currentIndex();
        snapshot["__activeTabName"] = m_tabWidget->tabText(m_tabWidget->currentIndex());
    }
    return snapshot;
}

void LogicElementsUI::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (snapshot.isEmpty() || !m_projectModel || !m_serializer) return;

    m_isRestoringUndo = true;
    m_pendingUndoPreState = QJsonObject();

    if (m_propertiesPanel) {
        m_propertiesPanel->clearNode();
    }

    while (m_tabWidget->count() > 0) {
        QWidget* w = m_tabWidget->widget(0);
        m_tabWidget->removeTab(0);
        delete w;
    }

    m_projectModel->clearProject();

    QJsonObject cleanSnapshot = snapshot;
    int targetTabIndex = cleanSnapshot.value("__activeTabIndex").toInt(0);
    QString targetTabName = cleanSnapshot.value("__activeTabName").toString();
    cleanSnapshot.remove("__activeTabIndex");
    cleanSnapshot.remove("__activeTabName");

    m_serializer->deserializeProject(m_projectModel, QJsonDocument(cleanSnapshot));

    for (NodeGraph* g : m_projectModel->graphs()) {
        NodeGraphicsScene* scene = new NodeGraphicsScene(this);
        scene->setProjectModel(m_projectModel);
        scene->setGridVisible(m_toggleGridAction->isChecked());
        scene->setSnapToGrid(m_toggleSnapAction->isChecked());
        scene->setOverlayMode(m_currentOverlayMode);
        connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
        NodeGraphicsView* view = new NodeGraphicsView(scene, this);
        setupViewSignals(view);

        for (NodeBase* n : g->nodes()) {
            scene->addNode(n);
            if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                setupModuleNodeConnections(mod);
            }
        }
        for (NodeConnection* c : g->connections()) {
            scene->addConnection(c);
            c->updatePath();
        }

        connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& position) {
            createNodeAtPosition(nodeType, position);
        });
        connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
            m_propertiesPanel->setNode(node);
            if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        });
        connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
        connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                openModuleEditor(mod->definition(), mod);
            }
        });
        connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, g](NodeBase* node) {
            if (g) {
                g->removeNode(node);
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, g](NodeConnection* connection) {
            if (g) {
                g->addConnection(connection);
            }
        });
        connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, g](NodeConnection* connection) {
            if (g) {
                g->removeConnection(connection);
            }
        });
        connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
        connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, g](const QList<NodeBase*>& pasted) {
            for (NodeBase* node : pasted) {
                if (g) {
                    g->addNode(node);
                }
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    setupModuleNodeConnections(mod);
                }
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::beforeStateModified, this, &LogicElementsUI::recordUndoPreState);
        connect(scene, &NodeGraphicsScene::stateModified, this, &LogicElementsUI::commitUndoPostState);

        view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(g)));
        m_tabWidget->addTab(view, g->name());
    }

    if (m_tabWidget->count() > 0) {
        int restoredIdx = 0;
        if (!targetTabName.isEmpty()) {
            for (int i = 0; i < m_tabWidget->count(); ++i) {
                if (m_tabWidget->tabText(i) == targetTabName) {
                    restoredIdx = i;
                    break;
                }
            }
        } else if (targetTabIndex >= 0 && targetTabIndex < m_tabWidget->count()) {
            restoredIdx = targetTabIndex;
        }
        m_tabWidget->setCurrentIndex(restoredIdx);
        m_currentView = qobject_cast<NodeGraphicsView*>(m_tabWidget->currentWidget());
        m_currentScene = m_currentView ? qobject_cast<NodeGraphicsScene*>(m_currentView->scene()) : nullptr;
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setScene(m_currentScene);
        }
        if (m_projectModel->graphs().size() > restoredIdx) {
            m_projectModel->setCurrentGraph(m_projectModel->graphs().at(restoredIdx));
        }
    } else {
        createNewGraph();
    }
    updateAddTabButtonPosition();

    if (m_variablePanel) {
        m_variablePanel->refreshVariables();
    }
    if (m_projectTreePanel) {
        m_projectTreePanel->refreshTree();
    }
    syncCircuitUsage();
    m_projectModel->setModified(true);
    updateWindowTitle();

    m_isRestoringUndo = false;
}

void LogicElementsUI::recordUndoPreState()
{
    if (m_isRestoringUndo) return;
    if (m_pendingUndoPreState.isEmpty()) {
        m_pendingUndoPreState = captureProjectSnapshot();
    }
}

void LogicElementsUI::commitUndoPostState(const QString& actionName)
{
    if (m_isRestoringUndo || m_pendingUndoPreState.isEmpty()) return;
    QJsonObject postState = captureProjectSnapshot();
    if (postState != m_pendingUndoPreState && !actionName.isEmpty() && m_undoStack) {
        m_undoStack->push(new ProjectSnapshotCommand(this, m_pendingUndoPreState, postState, actionName));
    }
    m_pendingUndoPreState = QJsonObject();
}

void LogicElementsUI::undo()
{
    if (m_undoStack && m_undoStack->canUndo()) {
        m_undoStack->undo();
    }
}

void LogicElementsUI::redo()
{
    if (m_undoStack && m_undoStack->canRedo()) {
        m_undoStack->redo();
    }
}
void LogicElementsUI::zoomIn() { if (m_currentView) m_currentView->scale(1.2, 1.2); }
void LogicElementsUI::zoomOut() { if (m_currentView) m_currentView->scale(1.0 / 1.2, 1.0 / 1.2); }
void LogicElementsUI::zoomFit() { if (m_currentView && m_currentScene) m_currentView->fitInView(m_currentScene->itemsBoundingRect(), Qt::KeepAspectRatio); }

void LogicElementsUI::toggleGrid()
{
    bool visible = m_toggleGridAction->isChecked();
    for (auto* v : allGraphicsViews()) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setGridVisible(visible);
            }
        }
    }
}

void LogicElementsUI::toggleSnapToGrid()
{
    bool snap = m_toggleSnapAction->isChecked();
    for (auto* v : allGraphicsViews()) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setSnapToGrid(snap);
            }
        }
    }
}

void LogicElementsUI::alignLeft()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
}

void LogicElementsUI::alignRight()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Right);
}

void LogicElementsUI::alignTop()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
}

void LogicElementsUI::alignBottom()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Bottom);
}

void LogicElementsUI::alignCenterH()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterHorizontal);
}

void LogicElementsUI::alignCenterV()
{
    if (m_currentScene) m_currentScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterVertical);
}

void LogicElementsUI::distributeH()
{
    if (m_currentScene) m_currentScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
}

void LogicElementsUI::distributeV()
{
    if (m_currentScene) m_currentScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
}

void LogicElementsUI::snapSelectedToGrid()
{
    if (m_currentScene) m_currentScene->snapSelectedNodesToGrid();
}

void LogicElementsUI::navigateToNode(NodeBase* targetNode)
{
    if (!targetNode) return;

    // 1. Search existing open tabs
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (!view && w) view = w->findChild<NodeGraphicsView*>();
        if (view && view->scene() == targetNode->scene()) {
            m_tabWidget->setCurrentIndex(i);
            targetNode->scene()->clearSelection();
            targetNode->setSelected(true);
            view->centerOn(targetNode);
            m_propertiesPanel->setNode(targetNode);
            if (m_statusLabel) {
                m_statusLabel->setText(QString("Navigated to tag '%1' in tab '%2'").arg(targetNode->title(), m_tabWidget->tabText(i)));
            }
            return;
        }
    }

    // 2. Search un-opened module definitions in the project
    if (m_projectModel) {
        for (ModuleDefinition* modDef : m_projectModel->modules()) {
            if (modDef && modDef->graph() && modDef->graph()->nodes().contains(targetNode)) {
                openModuleEditor(modDef);
                QWidget* w = m_tabWidget->currentWidget();
                NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
                if (!view && w) view = w->findChild<NodeGraphicsView*>();
                if (view && targetNode->scene()) {
                    targetNode->scene()->clearSelection();
                    targetNode->setSelected(true);
                    view->centerOn(targetNode);
                    m_propertiesPanel->setNode(targetNode);
                }
                if (m_statusLabel) {
                    m_statusLabel->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(modDef->moduleName(), targetNode->title()));
                }
                return;
            }
        }
    }
}

void LogicElementsUI::setOverlayMode(OverlayMode mode)
{
    m_currentOverlayMode = mode;

    // Synchronize toolbar combo without emitting signals
    if (m_layerModeCombo) {
        QSignalBlocker blocker(m_layerModeCombo);
        int idx = m_layerModeCombo->findData(static_cast<int>(mode));
        if (idx >= 0) {
            m_layerModeCombo->setCurrentIndex(idx);
        }
    }

    // Synchronize View menu actions
    if (mode == OverlayMode::Normal && m_layerNormalAction) {
        m_layerNormalAction->setChecked(true);
    } else if (mode == OverlayMode::SER && m_layerSerAction) {
        m_layerSerAction->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel1 && m_layerEventRec1Action) {
        m_layerEventRec1Action->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel2 && m_layerEventRec2Action) {
        m_layerEventRec2Action->setChecked(true);
    } else if (mode == OverlayMode::EventRecorderLevel3 && m_layerEventRec3Action) {
        m_layerEventRec3Action->setChecked(true);
    }

    // Disable editing actions and palette in overlay modes
    bool isNormal = (mode == OverlayMode::Normal);
    if (m_nodePalettePanel) {
        m_nodePalettePanel->setEnabled(isNormal);
    }
    if (m_undoAction) {
        m_undoAction->setEnabled(isNormal);
    }
    if (m_redoAction) {
        m_redoAction->setEnabled(isNormal);
    }

    // Apply overlay mode across all scenes in tabs (regular sheets and module editor tabs)
    for (auto* view : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
            sc->setOverlayMode(mode);
        }
    }
    if (m_currentScene && m_currentScene->overlayMode() != mode) {
        m_currentScene->setOverlayMode(mode);
    }

    // Update status bar
    QString modeDesc = "Normal View";
    if (mode == OverlayMode::SER) {
        modeDesc = "SER Overlay Active (Click boolean registers to cycle Rising -> Falling -> Both -> Off; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel1) {
        modeDesc = "Event Recorder Level 1 Active (Click registers to toggle Level 1 recording; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel2) {
        modeDesc = "Event Recorder Level 2 Active (Click registers to toggle Level 2 recording; circuit editing disabled)";
    } else if (mode == OverlayMode::EventRecorderLevel3) {
        modeDesc = "Event Recorder Level 3 Active (Click registers to toggle Level 3 recording; circuit editing disabled)";
    }

    if (m_statusLabel) {
        m_statusLabel->setText(QString("Layer: %1").arg(modeDesc));
    }
}

void LogicElementsUI::setEventRecorderLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    m_currentEventRecLevel = level;

    if (m_eventRecLevelCombo) {
        QSignalBlocker blocker(m_eventRecLevelCombo);
        int idx = m_eventRecLevelCombo->findData(level);
        if (idx >= 0) {
            m_eventRecLevelCombo->setCurrentIndex(idx);
        }
    }

    for (auto* view : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
            sc->setEventRecorderLevel(level);
        }
    }
    if (m_currentScene) {
        m_currentScene->setEventRecorderLevel(level);
    }

    if (m_currentOverlayMode == OverlayMode::EventRecorder && m_statusLabel) {
        m_statusLabel->setText(QString("Layer: Event Recorder Overlay Active (Level %1 - Click registers to toggle)").arg(m_currentEventRecLevel));
    }
}

void LogicElementsUI::onEventRecLevelComboChanged(int index)
{
    if (index < 0 || !m_eventRecLevelCombo) return;
    int lvl = m_eventRecLevelCombo->itemData(index).toInt();
    setEventRecorderLevel(lvl);
}

void LogicElementsUI::onOverlayModeComboChanged(int index)
{
    if (index < 0 || !m_layerModeCombo) return;
    OverlayMode mode = static_cast<OverlayMode>(m_layerModeCombo->itemData(index).toInt());
    setOverlayMode(mode);
}

void LogicElementsUI::updateWindowTitle() { setWindowTitle(QString("LogicElements IDE - %1").arg(m_projectModel->projectName())); }

void LogicElementsUI::applyDarkTheme()
{
    QString themeId = AppSettings::currentThemeId();
    ThemeManager::instance()->applyTheme(themeId, this);
}

void LogicElementsUI::loadBoardConfig(const QString& filePath)
{
    QString file = filePath;
    if (file.isEmpty()) {
        QString initialDir = BoardProfile::userConfigsDirectory();
        file = QFileDialog::getOpenFileName(this, "Load Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    }
    if (file.isEmpty()) return;

    BoardProfile prof;
    if (prof.loadFromFile(file)) {
        if (m_boardPanel) {
            m_boardPanel->setProfile(prof);
            m_boardPanel->refreshBoardSelector();
        }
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
            m_consolePanel->logInfo(QString("Loaded board configuration: %1 (%2)").arg(prof.name(), prof.targetArch()));
        }
    } else {
        QMessageBox::warning(this, "Load Error", "Failed to load board configuration file.");
    }
}

void LogicElementsUI::openSerViewer()
{
    if (!m_serViewer) {
        m_serViewer = new LogicElements::SerViewerDialog(this, m_comms, m_projectModel);
    } else {
        m_serViewer->setBoardComms(m_comms);
        m_serViewer->setProjectModel(m_projectModel);
    }
    m_serViewer->show();
    m_serViewer->raise();
    m_serViewer->activateWindow();
}

void LogicElementsUI::openEventViewer()
{
    if (!m_eventViewer) {
        m_eventViewer = new LogicElements::EventViewerDialog(this, m_comms, m_projectModel);
    } else {
        m_eventViewer->setBoardComms(m_comms);
        m_eventViewer->setProjectModel(m_projectModel);
    }
    m_eventViewer->show();
    m_eventViewer->raise();
    m_eventViewer->activateWindow();
}

QString LogicElementsUI::getLastOpenLocation() const
{
    return AppSettings::lastOpenLocation();
}

void LogicElementsUI::setLastOpenLocation(const QString& path)
{
    AppSettings::setLastOpenLocation(path);
}

QString LogicElementsUI::getLastSaveLocation() const
{
    return AppSettings::lastSaveLocation();
}

void LogicElementsUI::setLastSaveLocation(const QString& path)
{
    AppSettings::setLastSaveLocation(path);
}
