#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>

class BoardPanel;
class CompareWindow;
class ModuleWorkspaceController;
class ProjectModel;
class ProjectSnapshot;
class ProjectUndoController;
class QWidget;

/** File > Compare With: chooses the other project, and jumps from its list to the elements of the open one */
class CompareController : public QObject
{
    Q_OBJECT

public:
    CompareController(QWidget* mainWindow, ProjectModel* project, const BoardPanel* boardPanel, ProjectUndoController* undo,
                      ModuleWorkspaceController* modules, QObject* parent = nullptr);

    /** Asks for the file */
    void chooseFile();
    /** Shows the window with the comparison. False if the file can't be read, which the console says */
    bool compareWithFile(const QString& path, bool show = true);
    CompareWindow* window() const { return m_window; }

    /** Shows an element of the open project, in a module if moduleId says so */
    bool jumpTo(const QString& moduleId, const QString& elementId);

private:
    ProjectSnapshot openProject() const;

    QWidget* m_mainWindow;
    ProjectModel* m_projectModel;
    const BoardPanel* m_boardPanel;
    ProjectUndoController* m_undo;
    ModuleWorkspaceController* m_modules;
    CompareWindow* m_window = nullptr; // of the main window
};
