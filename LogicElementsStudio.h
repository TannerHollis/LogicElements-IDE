#pragma once

#include <QtWidgets/QMainWindow>
#include "src/widgets/TitleBar.h"
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QToolButton>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QCloseEvent>
#include <QtGui/QUndoStack>
#include <QtGui/QUndoCommand>
#include "ui_LogicElementsStudio.h"
#include "src/Common.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/ModulePanel.h"
#include "src/models/ProjectModel.h"
#include "src/serialization/JsonSerializer.h"
#include "src/boards/BoardPanel.h"
#include "src/boards/BoardProfile.h"
#include "src/compiler/CircuitCompiler.h"
#include "src/comms/BoardComms.h"
#include "src/panels/VariablePanel.h"
#include "src/panels/InspectorDockWidget.h"

class ModuleDefinition;
class PerformanceBannerWidget;
class InteractiveDisassemblyViewer;
class CompilationController;
class HardwareController;
class ProjectManager;
class ExportController;
class SheetController;
class HelpController;
class CanvasActionController;
class ProjectUndoController;
class OverlayModeController;
class ModuleWorkspaceController;
class DockLayoutManager;
class MenuActionManager;
class ToolBarManager;
class SceneGraphBinder;

namespace LogicElements {
class SerViewerDialog;
class EventViewerDialog;
}

// LogicElementsStudio is the main application window and coordinating controller
// for the LogicElements PLC CAD & Runtime IDE.
//
// The implementation of LogicElementsStudio is organized across modular compilation units:
//   - LogicElementsStudio.cpp: Core lifecycle, project serialization, undo/redo, view zoom/align/grid.
//   - LogicElementsStudio_Setup.cpp: Action creation, toolbars, dock widgets, status bar, signal wiring.
//   - LogicElementsStudio_Hardware.cpp: Circuit compilation, firmware flashing, telemetry, live monitoring, SIL.
//   - LogicElementsStudio_Modules.cpp: Subcircuit extraction, module instances, overlays, module tabs.
//   - LogicElementsStudio_Nodes.cpp: Node canvas placement, pin alias sync, custom node registration.
class LogicElementsStudio : public StudioWindow
{
    Q_OBJECT
    friend class SceneGraphBinder;
    friend class ProjectUndoController;
    friend class OverlayModeController;
    friend class ModuleWorkspaceController;
    friend class DockLayoutManager;
    friend class MenuActionManager;
    friend class ToolBarManager;
    friend class ProjectManager;
    friend class SheetController;

public:
    LogicElementsStudio(QWidget *parent = nullptr);
    ~LogicElementsStudio();

    VariablePanel* variablePanel() const { return m_variablePanel; }
    ConsolePanel* consolePanel() const { return m_consolePanel; }
    BoardPanel* boardPanel() const { return m_boardPanel; }
    BoardComms* comms() const { return m_comms; }
    QTabWidget* tabWidget() const { return m_tabWidget; }
    ProjectModel* projectModel() const { return m_projectModel; }
    QTabWidget* rightTabWidget() const { return m_rightTabWidget; }
    NodeGraphicsScene* currentScene() const { return m_currentScene; }
    QDockWidget* consoleDock() const { return m_consoleDock; }
    QComboBox* slotCombo() const { return m_slotCombo; }
    PerformanceBannerWidget* performanceBanner() const { return m_performanceBanner; }
    OverlayMode currentOverlayMode() const { return m_currentOverlayMode; }
    QMenu* recentProjectsMenu() const { return m_recentProjectsMenu; }
    QStringList recentProjects() const;
    void addRecentProject(const QString& filePath);
    void clearRecentProjects();
    bool openProjectFile(const QString& filePath);
    void saveWindowStateAndGeometry();
    void restoreWindowStateAndGeometry();
    void updateRecentProjectsMenu();
    QDockWidget* propertiesDock() const { return m_propertiesDock; }
    QDockWidget* nodePaletteDock() const { return m_nodePaletteDock; }
    QDockWidget* disasmDock() const { return m_disasmDock; }
    QDockWidget* terminalDock() const { return m_terminalDock; }
    ProjectManager* projectManager() const { return m_projectManager; }
    ExportController* exportController() const { return m_exportController; }
    SheetController* sheetController() const { return m_sheetController; }
    HelpController* helpController() const { return m_helpController; }
    CanvasActionController* canvasActionController() const { return m_canvasActionController; }
    ProjectUndoController* projectUndoController() const { return m_projectUndoController; }
    OverlayModeController* overlayModeController() const { return m_overlayModeController; }
    ModuleWorkspaceController* moduleWorkspaceController() const { return m_moduleWorkspaceController; }
    DockLayoutManager* dockLayoutManager() const { return m_dockLayoutManager; }
    MenuActionManager* menuActionManager() const { return m_menuActionManager; }
    ToolBarManager* toolBarManager() const { return m_toolBarManager; }
    PropertiesPanel* propertiesPanel() const { return m_propertiesPanel; }
    QMenu* viewMenu() const { return m_viewMenu; }
    QMenu* panelsMenu() const { return m_panelsMenu; }
    QAction* propertiesDockAction() const { return m_propertiesDockAction; }
    QAction* nodePaletteDockAction() const { return m_nodePaletteDockAction; }
    QAction* consoleDockAction() const { return m_consoleDockAction; }
    QAction* disasmDockAction() const { return m_disasmDockAction; }
    QAction* terminalDockAction() const { return m_terminalDockAction; }
    QAction* boardPanelAction() const { return m_boardPanelAction; }
    QAction* variablePanelAction() const { return m_variablePanelAction; }
    QAction* resetLayoutAction() const { return m_resetLayoutAction; }

    void showPropertiesPanel();
    void showBoardPanel();
    void showVariablePanel();
    void showNodePalette();
    void showConsolePanel();
    void showDisasmPanel();
    void openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance = nullptr);
    void createNewGraph();
    void showTerminalPanel();
    void resetDockLayout();
    void updateDockActionStates();

    void openSerViewer();
    void openEventViewer();
    LogicElements::SerViewerDialog* serViewer() const { return m_serViewer; }
    LogicElements::EventViewerDialog* eventViewer() const { return m_eventViewer; }
    CompilationController* compilationController() const { return m_compilationController; }
    HardwareController* hardwareController() const { return m_hardwareController; }

    static void setAutoLoadLastProject(bool enable);
    static bool autoLoadLastProject();

    QString getLastOpenLocation() const;
    void setLastOpenLocation(const QString& path);
    QString getLastSaveLocation() const;
    void setLastSaveLocation(const QString& path);
    void updateAddTabButtonPosition();
    void openApplicationOptions(int initialTabIndex = -1);
    void setupAutosaveTimer();
    void performAutosave();
    QTimer* autosaveTimer() const { return m_autosaveTimer; }
    QAction* optionsAction() const { return m_optionsAction; }
    QAction* newAction() const { return m_newAction; }
    QAction* saveAction() const { return m_saveAction; }
    QAction* undoAction() const { return m_undoAction; }
    QAction* redoAction() const { return m_redoAction; }
    QUndoStack* undoStack() const { return m_undoStack; }
    void recordUndoPreState();
    void commitUndoPostState(const QString& actionName);
    QJsonObject captureProjectSnapshot();
    void restoreProjectSnapshot(const QJsonObject& snapshot);
    QAction* zoomInAction() const { return m_zoomInAction; }
    QAction* toggleGridAction() const { return m_toggleGridAction; }
    QAction* toggleSnapAction() const { return m_toggleSnapAction; }
    QAction* alignLeftAction() const { return m_alignLeftAction; }
    QAction* alignRightAction() const { return m_alignRightAction; }
    QAction* alignTopAction() const { return m_alignTopAction; }
    QAction* alignBottomAction() const { return m_alignBottomAction; }
    QAction* alignCenterHAction() const { return m_alignCenterHAction; }
    QAction* alignCenterVAction() const { return m_alignCenterVAction; }
    QAction* distributeHAction() const { return m_distributeHAction; }
    QAction* distributeVAction() const { return m_distributeVAction; }
    QAction* snapSelectedAction() const { return m_snapSelectedAction; }
    QAction* gridLinesAction() const { return m_gridLinesAction; }
    QAction* gridPointsAction() const { return m_gridPointsAction; }
    QAction* gridBothAction() const { return m_gridBothAction; }

    QPushButton* queryBoardButton() const { return m_queryBoardBtn; }
    QPushButton* uploadButton() const { return m_uploadBtn; }
    QPushButton* runButton() const { return m_runBtn; }
    QPushButton* stopButton() const { return m_stopBtn; }
    QPushButton* resetButton() const { return m_resetBtn; }
    QPushButton* connectButton() const { return m_connectBtn; }
    QPushButton* compileButton() const { return m_compileBtn; }
    QPushButton* serToolButton() const { return m_serToolBtn; }
    QPushButton* eventsToolButton() const { return m_eventsToolBtn; }
    QAction* monitorAction() const { return m_monitorAction; }
    void updateHardwareToolbarState(bool connected);
    class RegionNode* createRegionFromSelection(const QPointF& fallbackPos = QPointF(), const QString& subtitleOverride = QString());

public slots:
    void compileCircuit();
    void setOverlayMode(OverlayMode mode);
    void onOverlayModeComboChanged(int index);
    void setEventRecorderLevel(int level);
    void onEventRecLevelComboChanged(int index);
    void onLowFpsDetected(double fps);
    void applyHardwareAccelerationToAllViews();
    void setGridStyle(AppSettings::GridStyle style);
    void applyGridSettingsToAllViews();
    QList<NodeGraphicsView*> allGraphicsViews() const;

private slots:
    void newProject();
    void openProject();
    bool saveProject();
    bool saveProjectAs();
    void openProjectSettings();
    void importCustomNodes();
    void exportCustomNodes();
    void exportConfiguration();
    void exportCHeader();
    void exportDisassembly();
    void importBinaryProgram(const QString& filePath = QString());
    void loadBoardConfig(const QString& filePath = QString());
    void undo();
    void redo();
    void zoomIn();
    void zoomOut();
    void zoomFit();
    void toggleGrid();
    void toggleSnapToGrid();

    // Hardware & Compilation slots
    void uploadCircuit();
    void onConnectClicked();
    void onRefreshPortsClicked();
    void onQueryBoardClicked();
    void onRunClicked();
    void onStopClicked();
    void onResetClicked();
    void onToggleLiveMonitoring(bool checked);
    void onSendTerminalCommand();
    void runSilSimulation();

    // Comms event handlers
    void onCommsConnected(const QString& port);
    void onCommsDisconnected();
    void onCommsError(const QString& error);
    void onCapsReceived(const BoardProfile& profile);
    void onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes);
    void onUploadProgress(int percent, const QString& message);
    void onUploadFinished(bool success, const QString& message);
    void onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs);
    void onCliOutputReceived(const QString& text);

    // Help & Documentation slots
public slots:
    void openUserManual();
    void openDocumentation();
    void openModulesGuide();
    void openDspProtectionGuide();
    void openCompilerGuide();
    void openPlatformGuide();
    void openCustomNodesGuide();
    void openBoardProfilesGuide();
    void openDocsFolder();
    void openAboutDialog();

private slots:
    // Alignment and Organization
    void alignLeft();
    void alignRight();
    void alignTop();
    void alignBottom();
    void alignCenterH();
    void alignCenterV();
    void distributeH();
    void distributeV();
    void snapSelectedToGrid();

    // Tag and Node Navigation
    void navigateToNode(NodeBase* targetNode);

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setupToolBar();
    void setupHardwareToolBar();
    void setupDockWidgets();
    void setupPanelsMenu();
    void setupStatusBar();
    void setupConnections();
    void createActions();
    void setupFileMenuActions();
    void setupEditMenuActions();
    void setupViewMenuActions();
    void setupMicrocontrollerMenuActions();
    void setupHelpMenuActions();
    
    // Helper methods
    bool maybeSave();
    void syncCustomNodesFromProfile(const BoardProfile& profile);
    void synchronizeAllNodeAliases(const BoardProfile& prof);
    void openGraph(const QString& graphName);
    void createNodeAtPosition(const QString& nodeType, const QPointF& position);
    void createModuleInstance(ModuleDefinition* module, const QPointF& position);
    void openModuleDefinitionDialog(ModuleNode* node);
    void openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab = 0);
    void onModuleMakeUnique(ModuleNode* node);
    void setupModuleNodeConnections(ModuleNode* mod);
    void deleteProjectModule(ModuleDefinition* modDef);
    void saveModuleToMyModules(ModuleDefinition* modDef);
    void deleteMyModule(ModuleDefinition* modDef);
    void exitModuleEditMode();
    void closeModuleTab(int index);
    void onTabBarContextMenu(const QPoint& pos);
    void renameTab(int index);
    void duplicateTab(int index);
    void closeOtherTabs(int keepIndex);
    void closeTabsToRight(int fromIndex);
    void updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module = nullptr);
    void updateAllModuleEditorOverlays();
    void createModuleFromSelection();
    void updateWindowTitle();
    void applyDarkTheme();
    void syncCircuitUsage();
    void syncProjectModelFromScenes();
    void setupViewSignals(NodeGraphicsView* view);

    Ui::LogicElementsStudioClass ui;
    
    // Central widget
    PerformanceBannerWidget* m_performanceBanner = nullptr;
    QTabWidget* m_tabWidget;
    NodeGraphicsView* m_currentView;
    NodeGraphicsScene* m_currentScene;
    
    // Dock widgets
    QDockWidget* m_projectTreeDock;
    QDockWidget* m_nodePaletteDock;
    QDockWidget* m_propertiesDock;
    QDockWidget* m_consoleDock;
    QDockWidget* m_moduleDock;
    QDockWidget* m_boardDock;
    QDockWidget* m_disasmDock;
    QDockWidget* m_terminalDock;
    
    // Panels
    ProjectTreePanel* m_projectTreePanel;
    NodePalettePanel* m_nodePalettePanel;
    PropertiesPanel* m_propertiesPanel;
    ConsolePanel* m_consolePanel;
    ModulePanel* m_modulePanel;
    BoardPanel* m_boardPanel;
    VariablePanel* m_variablePanel;
    QTabWidget* m_rightTabWidget;
    QToolButton* m_addTabButton;
    InteractiveDisassemblyViewer* m_disasmText;
    QTextEdit* m_terminalOutput;
    QLineEdit* m_terminalInput;
    
    // Hardware & Comms Toolbar
    QToolBar* m_hardwareToolBar;
    QComboBox* m_portCombo;
    QPushButton* m_refreshPortsBtn;
    QPushButton* m_connectBtn;
    QPushButton* m_queryBoardBtn;
    QPushButton* m_compileBtn;
    QComboBox* m_slotCombo;
    QPushButton* m_uploadBtn;
    QPushButton* m_runBtn;
    QPushButton* m_stopBtn;
    QPushButton* m_resetBtn;
    QAction* m_monitorAction;
    QProgressBar* m_uploadProgressBar;

    // Actions
    QAction* m_newAction;
    QAction* m_openAction;
    QAction* m_saveAction;
    QAction* m_saveAsAction;
    QAction* m_loadBoardConfigAction;
    QAction* m_projectSettingsAction;
    QAction* m_importCustomNodesAction;
    QAction* m_exportCustomNodesAction;
    QAction* m_exportAction;
    QAction* m_exportHeaderAction;
    QAction* m_exportDisasmAction;
    QAction* m_importBinaryAction;
    QAction* m_optionsAction = nullptr;
    QTimer* m_autosaveTimer = nullptr;
    QUndoStack* m_undoStack = nullptr;
    QJsonObject m_pendingUndoPreState;
    bool m_isRestoringUndo = false;
    QAction* m_undoAction;
    QAction* m_redoAction;
    QAction* m_zoomInAction;
    QAction* m_zoomOutAction;
    QAction* m_zoomFitAction;
    QAction* m_toggleGridAction;
    QAction* m_toggleSnapAction;
    QAction* m_exitModuleEditAction;
    QAction* m_alignLeftAction = nullptr;
    QAction* m_alignRightAction = nullptr;
    QAction* m_alignTopAction = nullptr;
    QAction* m_alignBottomAction = nullptr;
    QAction* m_alignCenterHAction = nullptr;
    QAction* m_alignCenterVAction = nullptr;
    QAction* m_distributeHAction = nullptr;
    QAction* m_distributeVAction = nullptr;
    QAction* m_snapSelectedAction = nullptr;
    QAction* m_gridLinesAction = nullptr;
    QAction* m_gridPointsAction = nullptr;
    QAction* m_gridBothAction = nullptr;
    QActionGroup* m_gridStyleActionGroup = nullptr;

    // View menu & dock panels actions
    QMenu* m_viewMenu = nullptr;
    QMenu* m_panelsMenu = nullptr;
    QAction* m_propertiesDockAction = nullptr;
    QAction* m_nodePaletteDockAction = nullptr;
    QAction* m_consoleDockAction = nullptr;
    QAction* m_disasmDockAction = nullptr;
    QAction* m_terminalDockAction = nullptr;
    QAction* m_boardPanelAction = nullptr;
    QAction* m_variablePanelAction = nullptr;
    QAction* m_resetLayoutAction = nullptr;

    // Layer Overlay Controls
    OverlayMode m_currentOverlayMode;
    int m_currentEventRecLevel = 1;
    QComboBox* m_layerModeCombo;
    QComboBox* m_eventRecLevelCombo;
    QActionGroup* m_layerActionGroup;
    QAction* m_layerNormalAction;
    QAction* m_layerSerAction;
    QAction* m_layerEventRec1Action;
    QAction* m_layerEventRec2Action;
    QAction* m_layerEventRec3Action;
    
    // Status bar labels
    QLabel* m_statusLabel;
    QLabel* m_coordinateLabel;
    QLabel* m_boardStatusLabel;
    
    // Subsystem instances
    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    BoardComms* m_comms;
    CircuitCompiler* m_compiler;
    CompilationController* m_compilationController = nullptr;
    HardwareController* m_hardwareController = nullptr;
    ProjectManager* m_projectManager = nullptr;
    ExportController* m_exportController = nullptr;
    SheetController* m_sheetController = nullptr;
    HelpController* m_helpController = nullptr;
    CanvasActionController* m_canvasActionController = nullptr;
    ProjectUndoController* m_projectUndoController = nullptr;
    OverlayModeController* m_overlayModeController = nullptr;
    ModuleWorkspaceController* m_moduleWorkspaceController = nullptr;
    DockLayoutManager* m_dockLayoutManager = nullptr;
    MenuActionManager* m_menuActionManager = nullptr;
    ToolBarManager* m_toolBarManager = nullptr;

    // Cache of latest compiled bytecode
    QByteArray m_latestBinary;
    QString m_latestCHeader;

    // Recent projects
    QMenu* m_recentProjectsMenu = nullptr;
    static bool s_autoLoadLastProject;
    static constexpr int MAX_RECENT_PROJECTS = 10;

    // Viewers
    LogicElements::SerViewerDialog* m_serViewer = nullptr;
    LogicElements::EventViewerDialog* m_eventViewer = nullptr;
    QAction* m_openSerAction = nullptr;
    QAction* m_openEventViewerAction = nullptr;
    QPushButton* m_serToolBtn = nullptr;
    QPushButton* m_eventsToolBtn = nullptr;
};
