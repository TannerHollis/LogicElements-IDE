#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QDateTime>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include "DockLayoutManager.h"

class BoardController;
class CompilationController;
class JsonSerializer;
class ProjectModel;
class ProjectUndoController;
class QJsonObject;
class QMenu;
class QTimer;
class QWidget;
class SheetController;
struct NewProjectSpec;

/** The file of the project: makes, opens and saves it, saves copies by itself, and remembers the recent ones */
class ProjectManager : public QObject
{
    Q_OBJECT

public:
    static constexpr int MAX_RECENT_PROJECTS = 10;

    /** Without a window it only has the recent projects and the timer */
    explicit ProjectManager(QWidget* window = nullptr, ProjectModel* project = nullptr, JsonSerializer* serializer = nullptr, const IdePanels& panels = {},
                            SheetController* sheets = nullptr, ProjectUndoController* undo = nullptr, BoardController* boards = nullptr,
                            CompilationController* compilation = nullptr, QMenu* recentProjectsMenu = nullptr, QObject* parent = nullptr);

    /** Asks about unsaved changes. False if the user cancels */
    bool maybeSave();
    /** Asks for the name and the board of a new project, and makes it */
    void runNewProjectWizard();
    /** An empty project without a file */
    void newProject();
    /** Makes and saves the project that the wizard describes. */
    bool createProject(const NewProjectSpec& spec);
    void openProject();
    bool openProjectFile(const QString& fileName);
    /** Asks first if something else has changed the file since it was opened */
    bool saveProject();
    bool saveProjectAs();
    /** Asks whether to open the file again if something else has changed it, such as an AI agent. Not while the project
     *  has unsaved changes: then it is saveProject() that asks */
    void lookForOtherChanges();
    /** Asks for the name of a copy that doesn't tell what was done before. The open project stays as it is */
    void saveWithoutHistory();
    bool saveCopyWithoutHistory(const QString& fileName);

    QStringList recentProjects() const;
    void addRecentProject(const QString& filePath);
    void clearRecentProjects();
    void updateRecentProjectsMenu();

    QTimer* autosaveTimer() const { return m_autosaveTimer; }
    /** Starts or stops the timer, as the options say */
    void applyAutosaveSettings();
    bool performAutosave();

signals:
    /** Another project is open, or it has another name */
    void projectChanged();

private:
    bool openTemplate(const NewProjectSpec& spec);
    void takeInfo(const NewProjectSpec& spec);
    void closeProject();
    void showOpenedProject(const QJsonObject& file);
    void collectForSaving();
    bool writeTo(const QString& fileName);
    /** Tells the user if it fails */
    bool write(const QString& fileName, const QJsonObject& file);
    bool hasContent() const;
    /** The open file as it is now, to see later whether something else changes it */
    void rememberFile(const QString& fileName);
    bool isChangedByOthers() const;
    void openAgain();
    void logInfo(const QString& message) const;
    void logWarning(const QString& message) const;
    void logError(const QString& message) const;

    QWidget* m_window;
    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    IdePanels m_panels;
    SheetController* m_sheets;
    ProjectUndoController* m_undo;
    BoardController* m_boards;
    CompilationController* m_compilation;
    QMenu* m_recentProjectsMenu;
    QTimer* m_autosaveTimer;
    QString m_filePath;       ///< The file that these are of
    QDateTime m_fileTime;
    QByteArray m_fileCheck;
    QByteArray m_declined;    ///< Of a changed file that the user didn't want to open
};
