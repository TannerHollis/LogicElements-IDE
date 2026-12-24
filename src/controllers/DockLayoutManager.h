#pragma once

#include <QtCore/QObject>

struct IdeActions;
class BoardPanel;
class ConsolePanel;
class HistoryPanel;
class IdeWindow;
class InspectorDockWidget;
class InteractiveDisassemblyViewer;
class NodeBase;
class NodePalettePanel;
class ProjectModel;
class PropertiesPanel;
class QAction;
class QDockWidget;
class QLineEdit;
class QTabWidget;
class QTextEdit;
class QWidget;
class VariablePanel;

/** What is in the docks, for the controllers that show something there */
struct IdePanels
{
    NodePalettePanel* palette = nullptr;
    PropertiesPanel* properties = nullptr;
    BoardPanel* board = nullptr;
    VariablePanel* variables = nullptr;
    HistoryPanel* history = nullptr;
    ConsolePanel* console = nullptr;
    InteractiveDisassemblyViewer* disassembly = nullptr;
    QTextEdit* terminalOutput = nullptr;
    QLineEdit* terminalInput = nullptr;
};

/**
 * @brief Makes the docks of the main window with the panels in them, shows and hides them,
 * and keeps the place of the window and its docks between two starts.
 */
class DockLayoutManager : public QObject
{
    Q_OBJECT

public:
    DockLayoutManager(IdeWindow* window, const IdeActions& actions, ProjectModel* project, QObject* parent = nullptr);
    ~DockLayoutManager() override = default;

    const IdePanels& panels() const { return m_panels; }
    QDockWidget* nodePaletteDock() const { return m_nodePaletteDock; }
    QDockWidget* propertiesDock() const;
    QDockWidget* consoleDock() const { return m_consoleDock; }
    QDockWidget* disasmDock() const { return m_disasmDock; }
    QDockWidget* terminalDock() const { return m_terminalDock; }
    /** The panels in the inspector dock: properties, board, variables and history */
    QTabWidget* rightTabWidget() const { return m_rightTabWidget; }

    void showPropertiesPanel();
    void showBoardPanel();
    void showVariablePanel();
    void showHistoryPanel();
    /** Shows the properties of an element that was clicked. A hidden inspector stays hidden */
    void inspect(NodeBase* node);

    void resetDockLayout();
    /** The inspector keeps the width that the user gave it when the window is resized */
    void keepInspectorWidth();

    void saveWindowStateAndGeometry();
    void restoreWindowStateAndGeometry();

signals:
    /** Enter in the command line of the terminal, or its Send button */
    void terminalCommandEntered();

private:
    void setupPalette(ProjectModel* project);
    void setupInspector(ProjectModel* project);
    void setupBottomDocks();
    QWidget* createTerminal();
    QDockWidget* addDock(Qt::DockWidgetArea area, const QString& title, const QString& name, QWidget* content);
    void connectActions();
    void togglePanel(QWidget* panel);
    void showPanel(QWidget* panel);
    void updateDockActionStates();

    IdeWindow* m_window;
    const IdeActions& m_actions;
    IdePanels m_panels;
    QDockWidget* m_nodePaletteDock = nullptr;
    InspectorDockWidget* m_propertiesDock = nullptr;
    QDockWidget* m_consoleDock = nullptr;
    QDockWidget* m_disasmDock = nullptr;
    QDockWidget* m_terminalDock = nullptr;
    QTabWidget* m_rightTabWidget = nullptr;
    bool m_resizingInspector = false;
};
