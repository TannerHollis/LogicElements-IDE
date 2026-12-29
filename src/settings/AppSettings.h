#pragma once

#include <QtCore/QSettings>
#include <QtCore/QString>
#include <QtCore/QVariant>

/** The settings of the program, and the folder with everything that belongs to the user. */
class AppSettings
{
public:
    /** What belongs to this computer, such as the window and the recent projects. With LOGICELEMENTS_USER_DIR, as in
        the tests, it is a file in that folder, so that the user's own stays as it is */
    static QSettings ofThisComputer();
    /** From now on, this program changes no setting, module, or folder of the user. It still reads them */
    static void useReadOnly();
    static bool isReadOnly();
    static void makeFolder(const QString& path);
    static QString defaultUserDataDirectory();

    /** Copies a folder of user data, without replacing files. The program was called LogicElementsUI, and then LogicElementsStudio. */
    static void copyUserData(const QString& from, const QString& to);

    /** Copies all settings once. The old ones stay where they are. */
    static void copySettings(const QSettings& from, QSettings& to);

    /** Brings over what the program saved under its old names, the latest one first. Has to run before anything reads a setting. */
    static void migrateFromOldName();

    // Root local user's folder (condensing all configs, modules, and settings)
    static QString userDataDirectory();
    static void setUserDataDirectory(const QString& path);

    // Subdirectory /configs: stores board profiles and hardware configs
    static QString configsDirectory();

    // Subdirectory /modules: stores saved user modules ("My Modules")
    static QString modulesDirectory();

    // Subdirectory /autosaves: stores automatic periodic project backups
    static QString autosavesDirectory();

    // Settings file directly under / (root of user data folder)
    static QString settingsFilePath();

    // Migration and directory preparation helper
    static void ensureDirectoriesAndMigrate();
    static QString lastOpenLocation();
    static void setLastOpenLocation(const QString& path);
    static QString lastSaveLocation();
    static void setLastSaveLocation(const QString& path);
    static QVariant value(const QString& key, const QVariant& defaultValue = QVariant());
    static void setValue(const QString& key, const QVariant& val);
    static void remove(const QString& key);

    /** On Linux: leave the title bars to the system. */
    static bool systemTitleBar();
    static void setSystemTitleBar(bool on);

    // Autosave settings
    static bool autosaveEnabled();
    static void setAutosaveEnabled(bool enabled);
    static int autosaveIntervalMinutes();
    static void setAutosaveIntervalMinutes(int minutes);
    static int autosaveMaxCount();
    static void setAutosaveMaxCount(int count);

    // Prune autosaves so that at most maxToKeep files exist (default uses autosaveMaxCount())
    static int pruneAutosaves(int maxToKeep = -1);
    static int clearAllAutosaves();
    static int autosavesCount();
    static qint64 autosavesTotalBytes();

    // General & Canvas preferences
    static bool autoLoadLastProject();
    static void setAutoLoadLastProject(bool enable);
    static bool defaultSnapToGrid();
    static void setDefaultSnapToGrid(bool snap);
    static int gridStepSize();
    static void setGridStepSize(int step);
    static bool showGrid();
    static void setShowGrid(bool show);

    enum class GridStyle {
        Lines = 0,
        Points = 1,
        LinesAndPoints = 2
    };

    static GridStyle gridStyle();
    static void setGridStyle(GridStyle style);

    // Element appearance preferences
    static bool showElementWatermarks();
    static void setShowElementWatermarks(bool enabled);

    /** The file of the compiler that the user chose. Empty for the one that comes with the IDE, see CompilerLibrary */
    static QString compilerPath();
    static void setCompilerPath(const QString& path);

    // Hardware acceleration and GPU preferences
    static bool hardwareAccelerationEnabled();
    static void setHardwareAccelerationEnabled(bool enabled);
    static QString selectedGpuName();
    static void setSelectedGpuName(const QString& gpuName);
    static int msaaSamples();
    static void setMsaaSamples(int samples);
    static bool lowFpsPromptEnabled();
    static void setLowFpsPromptEnabled(bool enabled);
    static bool suppressLowFpsPrompt();
    static void setSuppressLowFpsPrompt(bool suppress);

    /** The name that the user gave, for the history of a project: in the options, or else for their last new project. Can be empty */
    static QString userName();
    static void setUserName(const QString& name);

    // Undo / Redo history limit (default 100, up to 1000)
    static int undoLimit();
    static void setUndoLimit(int limit);

    // Theme and visual styling preferences
    static QString currentThemeId();
    static void setCurrentThemeId(const QString& id);
    static QString customThemeColor(const QString& token, const QString& defaultHex);
    static void setCustomThemeColor(const QString& token, const QString& hex);
};
