#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>

struct HistoryPlace;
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
    CompareController(QWidget* mainWindow, ProjectModel* project, ProjectUndoController* undo, ModuleWorkspaceController* modules, QObject* parent = nullptr);

    /** Asks for the file */
    void chooseFile();
    /** Shows the window with the comparison. False if the file can't be read, which the console says */
    bool compareWithFile(const QString& path, bool show = true);
    /** Shows what changed between two places of the history, the older one first, or between one and the open project */
    bool compareHistory(const QList<HistoryPlace>& places, bool show = true);
    /** The open project has changed */
    void markOutdated();
    CompareWindow* window() const { return m_window; }

    /** Shows an element of the open project, in a module if moduleId says so */
    bool jumpTo(const QString& moduleId, const QString& elementId);

private:
    ProjectSnapshot openProject() const;
    ProjectSnapshot stateAt(const HistoryPlace& place) const;
    void makeWindow();
    void showWindow();

    QWidget* m_mainWindow;
    ProjectModel* m_projectModel;
    ProjectUndoController* m_undo;
    ModuleWorkspaceController* m_modules;
    CompareWindow* m_window = nullptr; // of the main window
};
