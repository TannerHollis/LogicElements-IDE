#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <functional>

class QMenu;
class QTimer;
class ProjectModel;
class JsonSerializer;
class ConsolePanel;
class LogicElementsIDE;

struct NewProjectSpec;

class ProjectManager : public QObject
{
    Q_OBJECT

public:
    static constexpr int MAX_RECENT_PROJECTS = 10;

    explicit ProjectManager(LogicElementsIDE* ui = nullptr, QObject* parent = nullptr);
    ~ProjectManager() override = default;

    void setContext(ProjectModel* projectModel,
                    JsonSerializer* serializer,
                    ConsolePanel* consolePanel,
                    QMenu* recentProjectsMenu);

    // Project Lifecycle
    bool maybeSave();
    void newProject();
    /** Makes and saves the project that the wizard describes. */
    bool createProject(const NewProjectSpec& spec);
    /** Forget the compiled program and the timing: they belong to another project or board. */
    void clearResults();
    void openProject();
    bool openProjectFile(const QString& fileName);
    bool saveProject();
    bool saveProjectAs();

    // Recent Projects
    QStringList recentProjects() const;
    void addRecentProject(const QString& filePath);
    void clearRecentProjects();
    void updateRecentProjectsMenu(std::function<void(const QString&)> onOpenProjectCallback = nullptr);

    // Autosave
    void setupAutosaveTimer(QTimer* timer, std::function<void()> onPerformAutosave = nullptr);
    bool performAutosave();

    // Locations
    QString lastOpenLocation() const;
    void setLastOpenLocation(const QString& path);
    QString lastSaveLocation() const;
    void setLastSaveLocation(const QString& path);

signals:
    void recentProjectsChanged();
    void autosaveCompleted(const QString& fileName, int prunedCount);

private:
    LogicElementsIDE* m_ui = nullptr;
    ProjectModel* m_projectModel = nullptr;
    JsonSerializer* m_serializer = nullptr;
    ConsolePanel* m_consolePanel = nullptr;
    QMenu* m_recentProjectsMenu = nullptr;
    std::function<void(const QString&)> m_onOpenProjectCallback;
};
