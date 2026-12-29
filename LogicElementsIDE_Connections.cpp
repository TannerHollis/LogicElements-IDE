#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/controllers/BoardController.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/CompareController.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/ExportController.h"
#include "src/controllers/HardwareController.h"
#include "src/controllers/HelpController.h"
#include "src/controllers/ModuleWorkspaceController.h"
#include "src/controllers/OverlayModeController.h"
#include "src/controllers/PlacementController.h"
#include "src/controllers/ProjectManager.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/models/ProjectModel.h"
#include "src/modules/ModuleManager.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/HistoryPanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/settings/AppSettings.h"
#include "src/styles/ThemeManager.h"
#include "src/utils/LogLevel.h"
#include "src/variables/VariableDefinition.h"
#include "src/variables/VariableManager.h"
#include <QtGui/QAction>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <utility>

void LogicElementsIDE::connectSheets()
{
    connect(m_sheets.get(), &SheetController::canvasCreated, this, &LogicElementsIDE::connectCanvas);
    connect(m_sheets.get(), &SheetController::currentSceneChanged, panels().palette, &NodePalettePanel::setScene);
    connect(m_sheets.get(), &SheetController::sheetDuplicated, m_compilation.get(), &CompilationController::syncCircuitUsage);
    connect(m_sheets.get(), &SheetController::moduleOpenRequested, m_modules.get(), &ModuleWorkspaceController::openModuleEditor);
    connect(m_compilation.get(), &CompilationController::usageSynced, m_sheets.get(), &SheetController::updateAllModuleEditorOverlays);
    connect(m_canvas->performanceBanner(), &PerformanceBannerWidget::openSettingsRequested, this, [this] { openApplicationOptions(2); });
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this](const ThemeColors& colors) {
        m_sheets->applyTheme(colors.canvasBg);
    });
}

void LogicElementsIDE::connectHistory()
{
    connect(m_undo.get(), &ProjectUndoController::historyChanged, this, [this] {
        m_menus->nameUndoAndRedo(m_undo->undoText(), m_undo->redoText());
        panels().history->showHistory(m_undo->history());
        m_compare->markOutdated();
    });
    connect(m_undo.get(), &ProjectUndoController::historyLost, this, [this](const QString& why) {
        consolePanel()->logWarning(QString("The history of the project can't be used: %1. A new one starts here.").arg(why));
    });
    connect(m_compilation.get(), &CompilationController::circuitSettled, m_undo.get(), &ProjectUndoController::recordOtherChanges);
    connect(panels().history, &HistoryPanel::goToRequested, m_undo.get(), &ProjectUndoController::goTo);
    connect(panels().history, &HistoryPanel::noteChanged, m_undo.get(), &ProjectUndoController::setNote);
    connect(panels().history, &HistoryPanel::compareRequested, this, [this](const QList<HistoryPlace>& places) { m_compare->compareHistory(places); });
}

/** What another project means for the parts that show something of it. Undo puts back another one too */
void LogicElementsIDE::connectProject()
{
    connect(m_projects.get(), &ProjectManager::projectChanged, this, &LogicElementsIDE::onProjectChanged);
    connect(m_boards.get(), &BoardController::projectRenamed, this, &LogicElementsIDE::onProjectChanged);
    connect(m_undo.get(), &ProjectUndoController::restored, m_boards.get(), &BoardController::useBoardOfProject);
    connect(m_undo.get(), &ProjectUndoController::restored, panels().variables, &VariablePanel::refreshVariables);
    connect(m_undo.get(), &ProjectUndoController::restored, m_compilation.get(), &CompilationController::syncCircuitUsage);
    connect(m_undo.get(), &ProjectUndoController::restored, this, &LogicElementsIDE::onProjectChanged);
}

void LogicElementsIDE::connectPalette()
{
    const NodePalettePanel* palette = panels().palette;
    connect(palette, &NodePalettePanel::editModuleRequested, m_modules.get(), &ModuleWorkspaceController::openModuleEditor);
    connect(palette, &NodePalettePanel::deleteModuleRequested, m_modules.get(), &ModuleWorkspaceController::deleteProjectModule);
    connect(palette, &NodePalettePanel::saveModuleToComputerRequested, m_modules.get(), &ModuleWorkspaceController::saveModuleToMyModules);
    connect(palette, &NodePalettePanel::deleteMyModuleRequested, m_modules.get(), &ModuleWorkspaceController::deleteMyModule);
    connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, this, [this] {
        panels().palette->populateNodeTree();
        const QString message = QString("Reloaded %1 module(s) from My Modules.").arg(ModuleManager::instance()->getAllModules().size());
        consolePanel()->logInfo(message);
        statusBar()->showMessage(message, 3000);
    });
}

void LogicElementsIDE::connectVariables()
{
    connect(panels().variables, &VariablePanel::variableEditRequested, this, [this](VariableDefinition* variable) {
        if (variable) consolePanel()->logInfo(QString("Selected variable: @%1 (Current: %2)").arg(variable->name(), variable->currentValue().toString()));
    });
    connect(panels().variables, &VariablePanel::logMessageRequested, this, [this](const QString& message, LogLevel level) { consolePanel()->log(message, level); });

    // A variable is part of the circuit, and of what the inspector and the canvas show
    const auto watch = [this](auto* sender, auto signal) {
        connect(sender, signal, m_compilation.get(), &CompilationController::circuitChanged);
        connect(sender, signal, m_projectModel, &ProjectModel::markModified);
    };
    const auto showValues = [this] {
        propertiesPanel()->updateProperties();
        if (currentScene()) currentScene()->update();
    };
    watch(panels().variables, &VariablePanel::variableEditRequested);
    watch(m_projectModel->variables(), &VariableManager::variableRegistered);
    watch(m_projectModel->variables(), &VariableManager::variableChanged);
    watch(m_projectModel->variables(), &VariableManager::variableUnregistered);
    connect(m_projectModel->variables(), &VariableManager::variableValueChanged, this, showValues);
    connect(m_projectModel->variables(), &VariableManager::variableChanged, this, showValues);
}

// For each sheet, and each module that is opened
void LogicElementsIDE::connectCanvas(NodeGraphicsView* view, NodeGraph* graph)
{
    auto* scene = qobject_cast<NodeGraphicsScene*>(view->scene());
    m_canvas->attach(view);
    m_overlay->attach(scene);
    connect(scene, &NodeGraphicsScene::nodeSelected, m_docks.get(), &DockLayoutManager::inspect);
    connect(scene, &NodeGraphicsScene::nodeDeselected, panels().properties, &PropertiesPanel::clearNode);
    connect(scene, &NodeGraphicsScene::nodeRemoved, m_compilation.get(), &CompilationController::syncCircuitUsage);
    m_modules->attach(scene, graph);
    m_placement->attach(scene);
    m_undo->attach(scene);
    m_compilation->watchCircuit(graph);
}

void LogicElementsIDE::connectActions()
{
    const IdeActions& a = actions();
    const auto on = [this](QAction* action, auto slot) { connect(action, &QAction::triggered, this, slot); };

    on(a.newProject, [this] { m_projects->runNewProjectWizard(); });
    on(a.openProject, [this] { m_projects->openProject(); });
    on(a.save, [this] { m_projects->saveProject(); });
    on(a.saveAs, [this] { m_projects->saveProjectAs(); });
    on(a.saveWithoutHistory, [this] { m_projects->saveWithoutHistory(); });
    on(a.changeBoard, [this] { m_boards->changeBoard(nullptr, "page"); });
    on(a.projectSettings, [this] { m_boards->changeBoard(); });
    on(a.compare, [this] { m_compare->chooseFile(); });
    on(a.importCustomNodes, [this] { m_boards->importCustomNodes(); });
    on(a.exportCustomNodes, [this] { m_boards->exportCustomNodes(); });
    on(a.exportCircuit, [this] { m_exports->exportConfiguration(); });
    on(a.exportHeader, [this] { m_exports->exportCHeader(); });
    on(a.exportDisassembly, [this] { m_exports->exportDisassembly(); });
    on(a.importBinary, [this] { m_exports->importBinaryProgram(); });
    on(a.options, [this] { openApplicationOptions(); });

    on(a.undo, [this] { m_undo->undo(); });
    on(a.redo, [this] { m_undo->redo(); });
    on(a.createModule, [this] { m_modules->createModuleFromSelection(); });
    on(a.exitModuleEdit, [this] { m_sheets->exitModuleEditMode(); });
    on(a.alignLeft, [this] { m_canvas->align(NodeGraphicsScene::AlignType::Left); });
    on(a.alignRight, [this] { m_canvas->align(NodeGraphicsScene::AlignType::Right); });
    on(a.alignTop, [this] { m_canvas->align(NodeGraphicsScene::AlignType::Top); });
    on(a.alignBottom, [this] { m_canvas->align(NodeGraphicsScene::AlignType::Bottom); });
    on(a.alignCenterH, [this] { m_canvas->align(NodeGraphicsScene::AlignType::CenterHorizontal); });
    on(a.alignCenterV, [this] { m_canvas->align(NodeGraphicsScene::AlignType::CenterVertical); });
    on(a.distributeH, [this] { m_canvas->distribute(NodeGraphicsScene::DistributeType::Horizontal); });
    on(a.distributeV, [this] { m_canvas->distribute(NodeGraphicsScene::DistributeType::Vertical); });
    on(a.snapSelected, [this] { m_canvas->snapSelectedToGrid(); });

    on(a.zoomIn, [this] { m_canvas->zoomIn(); });
    on(a.zoomOut, [this] { m_canvas->zoomOut(); });
    on(a.zoomFit, [this] { m_canvas->zoomFit(); });
    on(a.showGrid, [this] { m_canvas->applyGridVisible(); });
    on(a.snapToGrid, [this] { m_canvas->applySnapToGrid(); });
    on(a.gridLines, [this] { m_canvas->setGridStyle(AppSettings::GridStyle::Lines); });
    on(a.gridPoints, [this] { m_canvas->setGridStyle(AppSettings::GridStyle::Points); });
    on(a.gridBoth, [this] { m_canvas->setGridStyle(AppSettings::GridStyle::LinesAndPoints); });
    on(a.layerNormal, [this] { m_overlay->setOverlayMode(OverlayMode::Normal); });
    on(a.layerSer, [this] { m_overlay->setOverlayMode(OverlayMode::SER); });
    on(a.layerEvents1, [this] { m_overlay->setOverlayMode(OverlayMode::EventRecorderLevel1); });
    on(a.layerEvents2, [this] { m_overlay->setOverlayMode(OverlayMode::EventRecorderLevel2); });
    on(a.layerEvents3, [this] { m_overlay->setOverlayMode(OverlayMode::EventRecorderLevel3); });
    on(a.openSer, [this] { openSerViewer(); });
    on(a.openEvents, [this] { openEventViewer(); });

    on(a.connectAndUpload, [this] { m_hardware->openBoardWindow(); });
    on(a.compile, [this] { compileCircuit(); });
    on(a.upload, [this] { m_hardware->uploadCircuit(); });
    on(a.simulate, [this] { m_hardware->runSilSimulation(); });
    on(a.startPlc, [this] { m_hardware->runPLC(); });
    on(a.stopPlc, [this] { m_hardware->stopPLC(); });
    on(a.resetPlc, [this] { m_hardware->resetPLC(); });

    const std::pair<QAction*, const char*> guides[] = {
        {a.userManual, "USER_MANUAL.md"},
        {a.dspGuide, "DSP_AND_PROTECTION_GUIDE.md"},
        {a.modulesGuide, "MODULES_AND_VARIABLES_GUIDE.md"},
        {a.compilerGuide, "COMPILER_GUIDE.md"},
        {a.platformGuide, "PLATFORM_GUIDE.md"},
        {a.customNodesGuide, "CUSTOM_NODES_GUIDE.md"},
        {a.boardProfilesGuide, "COMMUNICATIONS_BOARD_PROFILES.md"},
        {a.licenses, "LICENSES.md"},
    };
    for (const auto& [action, guide] : guides) {
        connect(action, &QAction::triggered, m_help.get(), [this, file = QString(guide)] { m_help->openGuide(file); });
    }
    on(a.elementReference, [this] { openDocumentation(); });
    connect(a.webGuide, &QAction::triggered, m_help.get(), &HelpController::openGuideOnTheWeb);
    connect(a.about, &QAction::triggered, m_help.get(), &HelpController::showAboutDialog);
}

void LogicElementsIDE::connectToolBars()
{
    connect(m_toolBars->docsAction(), &QAction::triggered, this, &LogicElementsIDE::openDocumentation);
    connect(m_toolBars->boardButton(), &QPushButton::clicked, m_hardware.get(), &HardwareController::openBoardWindow);
    connect(m_toolBars->compileButton(), &QPushButton::clicked, m_compilation.get(), &CompilationController::compileCircuit);
    connect(m_toolBars->monitorAction(), &QAction::toggled, m_hardware.get(), &HardwareController::toggleLiveMonitoring);
    connect(m_toolBars->serButton(), &QPushButton::clicked, this, &LogicElementsIDE::openSerViewer);
    connect(m_toolBars->eventsButton(), &QPushButton::clicked, this, &LogicElementsIDE::openEventViewer);
    connect(m_docks.get(), &DockLayoutManager::terminalCommandEntered, m_hardware.get(), &HardwareController::sendTerminalCommand);
}
