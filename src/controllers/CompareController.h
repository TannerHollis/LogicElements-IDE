#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>

class CompareWindow;
class LogicElementsIDE;
class ProjectSnapshot;

/** File > Compare With: chooses the other project, and jumps from its list to the elements of the open one */
class CompareController : public QObject
{
    Q_OBJECT

public:
    explicit CompareController(LogicElementsIDE* ui);

    /** Asks for the file */
    void chooseFile();
    /** Shows the window with the comparison. False if the file can't be read, which the console says */
    bool compareWithFile(const QString& path, bool show = true);
    CompareWindow* window() const { return m_window; }

    /** Shows an element of the open project, in a module if moduleId says so */
    bool jumpTo(const QString& moduleId, const QString& elementId);

private:
    ProjectSnapshot openProject() const;

    LogicElementsIDE* m_ui;
    CompareWindow* m_window = nullptr; // of the main window
};
