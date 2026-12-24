#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/HardwareController.h"
#include "src/controllers/CompilationController.h"
#include "src/modules/ModuleNode.h"
#include "src/models/NodeGraph.h"
#include "src/controllers/OverlayModeController.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/CompareController.h"
#include "src/controllers/HelpController.h"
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
        m_sheetController->applyTheme(colors.canvasBg);
        performanceBanner()->updateStyling();
    });

    // Sheets
    connect(m_sheetController, &SheetController::canvasCreated, this, &LogicElementsIDE::connectCanvas);
    connect(m_sheetController, &SheetController::currentSceneChanged, panels().palette, &NodePalettePanel::setScene);
    connect(m_sheetController, &SheetController::sheetDuplicated, m_compilationController, &CompilationController::syncCircuitUsage);
    connect(m_sheetController, &SheetController::moduleOpenRequested, this, [this](ModuleDefinition* module) { openModuleEditor(module); });
    connect(performanceBanner(), &PerformanceBannerWidget::openSettingsRequested, this, [this] { openApplicationOptions(2); });

    // Undo puts back another project
    connect(m_projectUndoController, &ProjectUndoController::restored, panels().variables, &VariablePanel::refreshVariables);
    connect(m_projectUndoController, &ProjectUndoController::restored, m_compilationController, &CompilationController::syncCircuitUsage);
    connect(m_projectUndoController, &ProjectUndoController::restored, this, &LogicElementsIDE::updateWindowTitle);
    connect(m_compilationController, &CompilationController::usageSynced, m_sheetController, &SheetController::updateAllModuleEditorOverlays);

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

    connect(m_comms, &BoardComms::customNodesReceived, this, &LogicElementsIDE::onCustomNodesReceived);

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
        connect(sender, signal, m_compilationController, &CompilationController::circuitChanged);
        connect(sender, signal, m_projectModel, &ProjectModel::markModified);
    };
    if (panels().variables) watch(panels().variables, &VariablePanel::variableEditRequested);
    watch(VariableManager::instance(), &VariableManager::variableRegistered);
    watch(VariableManager::instance(), &VariableManager::variableChanged);
    watch(VariableManager::instance(), &VariableManager::variableUnregistered);
    connect(VariableManager::instance(), &VariableManager::variableValueChanged, this, [this](const QString&, const QVariant&) {
        if (panels().properties) panels().properties->updateProperties();
        if (currentScene()) currentScene()->update();
    });
    connect(VariableManager::instance(), &VariableManager::variableChanged, this, [this](VariableDefinition*) {
        if (panels().properties) panels().properties->updateProperties();
        if (currentScene()) currentScene()->update();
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

// For each sheet, and each module that is opened
void LogicElementsIDE::connectCanvas(NodeGraphicsView* view, NodeGraph* graph)
{
    auto* scene = qobject_cast<NodeGraphicsScene*>(view->scene());
    m_canvasActionController->attach(view);
    m_overlayModeController->attach(scene);
    connect(scene, &NodeGraphicsScene::nodeSelected, m_dockLayoutManager, &DockLayoutManager::inspect);
    connect(scene, &NodeGraphicsScene::nodeDeselected, panels().properties, &PropertiesPanel::clearNode);

    for (NodeBase* node : graph->nodes()) setupModuleNodeConnections(qobject_cast<ModuleNode*>(node));
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) setupModuleNodeConnections(qobject_cast<ModuleNode*>(node));
        m_compilationController->syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::nodeRemoved, m_compilationController, &CompilationController::syncCircuitUsage);
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
        if (auto* module = qobject_cast<ModuleNode*>(node)) openModuleEditor(module->definition(), module);
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsIDE::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::createRegionRequested, this, [this](const QPointF& position) { createRegionFromSelection(position); });
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsIDE::navigateToNode);
    if (!scene->isInModuleEditMode()) connect(scene, &NodeGraphicsScene::nodeRequested, this, &LogicElementsIDE::createNodeAtPosition);

    m_projectUndoController->attach(scene);
    m_compilationController->watchCircuit(graph);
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

    on(a.undo, [this] { m_projectUndoController->undo(); });
    on(a.redo, [this] { m_projectUndoController->redo(); });
    on(a.createModule, [this] { createModuleFromSelection(); });
    on(a.exitModuleEdit, [this] { m_sheetController->exitModuleEditMode(); });
    on(a.alignLeft, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::Left); });
    on(a.alignRight, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::Right); });
    on(a.alignTop, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::Top); });
    on(a.alignBottom, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::Bottom); });
    on(a.alignCenterH, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::CenterHorizontal); });
    on(a.alignCenterV, [this] { m_canvasActionController->align(NodeGraphicsScene::AlignType::CenterVertical); });
    on(a.distributeH, [this] { m_canvasActionController->distribute(NodeGraphicsScene::DistributeType::Horizontal); });
    on(a.distributeV, [this] { m_canvasActionController->distribute(NodeGraphicsScene::DistributeType::Vertical); });
    on(a.snapSelected, [this] { m_canvasActionController->snapSelectedToGrid(); });

    on(a.zoomIn, [this] { m_canvasActionController->zoomIn(); });
    on(a.zoomOut, [this] { m_canvasActionController->zoomOut(); });
    on(a.zoomFit, [this] { m_canvasActionController->zoomFit(); });
    on(a.showGrid, [this] { m_canvasActionController->applyGridVisible(); });
    on(a.snapToGrid, [this] { m_canvasActionController->applySnapToGrid(); });
    on(a.gridLines, [this] { m_canvasActionController->setGridStyle(AppSettings::GridStyle::Lines); });
    on(a.gridPoints, [this] { m_canvasActionController->setGridStyle(AppSettings::GridStyle::Points); });
    on(a.gridBoth, [this] { m_canvasActionController->setGridStyle(AppSettings::GridStyle::LinesAndPoints); });
    on(a.layerNormal, [this] { m_overlayModeController->setOverlayMode(OverlayMode::Normal); });
    on(a.layerSer, [this] { m_overlayModeController->setOverlayMode(OverlayMode::SER); });
    on(a.layerEvents1, [this] { m_overlayModeController->setOverlayMode(OverlayMode::EventRecorderLevel1); });
    on(a.layerEvents2, [this] { m_overlayModeController->setOverlayMode(OverlayMode::EventRecorderLevel2); });
    on(a.layerEvents3, [this] { m_overlayModeController->setOverlayMode(OverlayMode::EventRecorderLevel3); });
    on(a.openSer, [this] { openSerViewer(); });
    on(a.openEvents, [this] { openEventViewer(); });

    on(a.connectAndUpload, [this] { m_hardwareController->openBoardWindow(); });
    on(a.compile, [this] { compileCircuit(); });
    on(a.upload, [this] { m_hardwareController->uploadCircuit(); });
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
    connect(m_toolBarManager->docsAction(), &QAction::triggered, this, &LogicElementsIDE::openDocumentation);
    connect(m_toolBarManager->boardButton(), &QPushButton::clicked, m_hardwareController.get(), &HardwareController::openBoardWindow);
    connect(m_toolBarManager->compileButton(), &QPushButton::clicked, m_compilationController, &CompilationController::compileCircuit);
    connect(m_toolBarManager->monitorAction(), &QAction::toggled, m_hardwareController.get(), &HardwareController::toggleLiveMonitoring);
    connect(m_toolBarManager->serButton(), &QPushButton::clicked, this, &LogicElementsIDE::openSerViewer);
    connect(m_toolBarManager->eventsButton(), &QPushButton::clicked, this, &LogicElementsIDE::openEventViewer);
    connect(m_dockLayoutManager, &DockLayoutManager::terminalCommandEntered, m_hardwareController.get(), &HardwareController::sendTerminalCommand);
}

void LogicElementsIDE::openDocumentation()
{
    m_helpController->openContextualDoc(panels().properties->currentNode(), currentScene() ? currentScene()->selectedItems() : QList<QGraphicsItem*>());
}
