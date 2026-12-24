#pragma once

#include <QtCore/QString>
#include <memory>
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/MenuActionManager.h"
#include "src/controllers/SheetController.h"
#include "src/widgets/TitleBar.h"

class BoardComms;
class BoardController;
class CanvasActionController;
class CompareController;
class CompilationController;
class ExportController;
class HardwareController;
class HelpController;
class JsonSerializer;
class ModuleWorkspaceController;
class NodeGraph;
class NodeGraphicsScene;
class NodeGraphicsView;
class OverlayModeController;
class PlacementController;
class ProjectManager;
class ProjectModel;
class ProjectUndoController;
class ToolBarManager;

namespace LogicElements {
class SerViewerDialog;
class EventViewerDialog;
}

/**
 * @brief The main window. It makes the parts in src/controllers, gives each one the others that it needs,
 * and connects them. What the user can do is in those parts:
 *   - MenuActionManager, ToolBarManager, DockLayoutManager: the actions, the buttons and the panels
 *   - SheetController, CanvasActionController, OverlayModeController: the tabs, the view and the layers
 *   - PlacementController, ModuleWorkspaceController, ProjectUndoController: what is drawn
 *   - ProjectManager, ExportController, CompareController: files
 *   - BoardController, CompilationController, HardwareController: the board, the program and the cable
 *
 * LogicElementsIDE.cpp has the start and the end, LogicElementsIDE_Connections.cpp the connections.
 */
class LogicElementsIDE : public IdeWindow
{
    Q_OBJECT

public:
    explicit LogicElementsIDE(QWidget* parent = nullptr);
    ~LogicElementsIDE() override;

    /** Whether new windows open the project of the last time */
    static void setAutoLoadLastProject(bool enable);
    /** No project was opened at the start, so the window shows an empty one. */
    bool startedEmpty() const { return m_startedEmpty; }

    bool openProjectFile(const QString& filePath);
    void compileCircuit();

    ProjectModel* projectModel() const { return m_projectModel; }
    BoardComms* comms() const { return m_comms.get(); }
    QTabWidget* tabWidget() const { return m_sheets->tabWidget(); }
    NodeGraphicsScene* currentScene() const { return m_sheets->currentScene(); }

    const IdeActions& actions() const { return m_menus->actions(); }
    const IdePanels& panels() const { return m_docks->panels(); }
    PropertiesPanel* propertiesPanel() const { return panels().properties; }
    BoardPanel* boardPanel() const { return panels().board; }
    VariablePanel* variablePanel() const { return panels().variables; }
    ConsolePanel* consolePanel() const { return panels().console; }

    MenuActionManager* menuActionManager() const { return m_menus.get(); }
    ToolBarManager* toolBarManager() const { return m_toolBars.get(); }
    DockLayoutManager* dockLayoutManager() const { return m_docks.get(); }
    SheetController* sheetController() const { return m_sheets.get(); }
    CanvasActionController* canvasActionController() const { return m_canvas.get(); }
    OverlayModeController* overlayModeController() const { return m_overlay.get(); }
    ProjectUndoController* projectUndoController() const { return m_undo.get(); }
    CompilationController* compilationController() const { return m_compilation.get(); }
    HardwareController* hardwareController() const { return m_hardware.get(); }
    BoardController* boardController() const { return m_boards.get(); }
    ModuleWorkspaceController* moduleWorkspaceController() const { return m_modules.get(); }
    PlacementController* placementController() const { return m_placement.get(); }
    ProjectManager* projectManager() const { return m_projects.get(); }
    ExportController* exportController() const { return m_exports.get(); }
    CompareController* compareController() const { return m_compare.get(); }
    HelpController* helpController() const { return m_help.get(); }

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void createParts();
    void setupCentralWidget();
    bool openLastProject();

    void connectSheets();
    void connectProject();
    void connectHistory();
    void connectPalette();
    void connectVariables();
    void connectActions();
    void connectToolBars();
    void connectCanvas(NodeGraphicsView* view, NodeGraph* graph);

    void openApplicationOptions(int initialTab = -1);
    void applyOptions();
    void openDocumentation();
    void openSerViewer();
    void openEventViewer();
    void onProjectChanged();

    static bool s_autoLoadLastProject;
    bool m_startedEmpty = false;

    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    std::unique_ptr<BoardComms> m_comms;

    // Each one can use those above it, and goes before them
    std::unique_ptr<MenuActionManager> m_menus;
    std::unique_ptr<ToolBarManager> m_toolBars;
    std::unique_ptr<DockLayoutManager> m_docks;
    std::unique_ptr<SheetController> m_sheets;
    std::unique_ptr<CanvasActionController> m_canvas;
    std::unique_ptr<OverlayModeController> m_overlay;
    std::unique_ptr<ProjectUndoController> m_undo;
    std::unique_ptr<CompilationController> m_compilation;
    std::unique_ptr<HardwareController> m_hardware;
    std::unique_ptr<BoardController> m_boards;
    std::unique_ptr<ModuleWorkspaceController> m_modules;
    std::unique_ptr<PlacementController> m_placement;
    std::unique_ptr<ProjectManager> m_projects;
    std::unique_ptr<ExportController> m_exports;
    std::unique_ptr<CompareController> m_compare;
    std::unique_ptr<HelpController> m_help;
    std::unique_ptr<LogicElements::SerViewerDialog> m_serViewer;     ///< Null until it is opened
    std::unique_ptr<LogicElements::EventViewerDialog> m_eventViewer; ///< Null until it is opened
};
