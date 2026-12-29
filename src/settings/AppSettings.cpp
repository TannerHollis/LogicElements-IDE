#include "stdafx.h"
#include "AppSettings.h"
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>

namespace {

/** The folder that was chosen while the program runs. It goes before the saved one. */
QString& customUserDataDir()
{
    static QString dir;
    return dir;
}

bool& readOnly()
{
    static bool on = false;
    return on;
}

QString lastLocation(const QString& key)
{
    QSettings iniSettings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    QString path = iniSettings.value(key).toString();
    if (path.isEmpty() || !QDir(path).exists()) {
        QSettings regSettings = AppSettings::ofThisComputer();
        path = regSettings.value(key).toString();
    }
    if (path.isEmpty() || !QDir(path).exists()) {
        path = AppSettings::modulesDirectory();
        if (path.isEmpty() || !QDir(path).exists()) {
            path = QDir::homePath();
        }
    }
    return path;
}

void setLastLocation(const QString& key, const QString& path)
{
    if (path.isEmpty()) return;
    const QFileInfo fi(path);
    const QString dir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
    if (!dir.isEmpty() && QDir(dir).exists()) AppSettings::setValue(key, dir);
}

} // namespace

QSettings AppSettings::ofThisComputer()
{
    const QString folder = qEnvironmentVariable("LOGICELEMENTS_USER_DIR");
    if (!folder.isEmpty()) return QSettings(QDir(folder).filePath("computer.ini"), QSettings::IniFormat);
    return QSettings("LogicElements", "LogicElementsIDE");
}

void AppSettings::useReadOnly()
{
    readOnly() = true;
}

bool AppSettings::isReadOnly()
{
    return readOnly();
}

void AppSettings::makeFolder(const QString& path)
{
    if (!readOnly()) QDir().mkpath(path);
}

QString AppSettings::defaultUserDataDirectory()
{
    QString envDir = qEnvironmentVariable("LOGICELEMENTS_USER_DIR");
    if (!envDir.isEmpty()) {
        return envDir;
    }
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty()) {
        path = QDir(QDir::homePath()).filePath(".logicelements");
    }
    return path;
}

void AppSettings::copyUserData(const QString& from, const QString& to)
{
    if (!QDir(from).exists() || QFile::exists(QDir(to).filePath("settings.ini"))) return;
    makeFolder(to);
    QDirIterator files(from, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString source = files.next(), target = QDir(to).filePath(QDir(from).relativeFilePath(source));
        makeFolder(QFileInfo(target).absolutePath());
        if (!QFile::exists(target)) QFile::copy(source, target);
    }
}

void AppSettings::copySettings(const QSettings& from, QSettings& to)
{
    if (to.contains("copiedFromOldName")) return;
    for (const QString& key : from.allKeys()) to.setValue(key, from.value(key));
    to.setValue("copiedFromOldName", true);
}

void AppSettings::migrateFromOldName()
{
    if (!qEnvironmentVariableIsEmpty("LOGICELEMENTS_USER_DIR")) return;
    const QString folder = defaultUserDataDirectory();
    for (const char* name : {"LogicElementsStudio", "LogicElementsUI"}) copyUserData(QFileInfo(folder).dir().filePath(name), folder);
    QSettings settings = AppSettings::ofThisComputer();
    const QSettings studio("LogicElements", "LogicElementsStudio"), ui("LogicElements", "LogicElementsUI");
    copySettings(studio.contains("copiedFromLogicElementsUI") ? studio : ui, settings); // Studio sets this when it starts
}

QString AppSettings::userDataDirectory()
{
    if (!customUserDataDir().isEmpty()) {
        makeFolder(customUserDataDir());
        return customUserDataDir();
    }
    QString envDir = qEnvironmentVariable("LOGICELEMENTS_USER_DIR");
    if (!envDir.isEmpty()) {
        makeFolder(envDir);
        return envDir;
    }
    // Do NOT call value() here because value() calls settingsFilePath() which calls userDataDirectory().
    // Read directly from registry settings first, or fallback to defaultUserDataDirectory().
    QSettings regSettings = AppSettings::ofThisComputer();
    QString configured = regSettings.value("storage/userDataDir", "").toString();
    if (!configured.isEmpty() && QDir(configured).exists()) {
        return configured;
    }
    QString path = defaultUserDataDirectory();
    makeFolder(path);
    return path;
}

void AppSettings::setUserDataDirectory(const QString& path)
{
    customUserDataDir() = path;
    QSettings regSettings = AppSettings::ofThisComputer();
    regSettings.setValue("storage/userDataDir", path);
    if (!path.isEmpty()) {
        makeFolder(path);
        QSettings iniSettings(QDir(path).filePath("settings.ini"), QSettings::IniFormat);
        iniSettings.setValue("storage/userDataDir", path);
        iniSettings.sync();
    }
}

QString AppSettings::configsDirectory()
{
    QString dir = QDir(userDataDirectory()).filePath("configs");
    makeFolder(dir);
    return dir;
}

QString AppSettings::modulesDirectory()
{
    QString dir = QDir(userDataDirectory()).filePath("modules");
    makeFolder(dir);
    return dir;
}

QString AppSettings::autosavesDirectory()
{
    QString dir = QDir(userDataDirectory()).filePath("autosaves");
    makeFolder(dir);
    return dir;
}

QString AppSettings::settingsFilePath()
{
    return QDir(userDataDirectory()).filePath("settings.ini");
}

void AppSettings::ensureDirectoriesAndMigrate()
{
    QString configsDir = configsDirectory();
    QString modulesDir = modulesDirectory();
    QString autosavesDir = autosavesDirectory();
    makeFolder(configsDir);
    makeFolder(modulesDir);
    makeFolder(autosavesDir);
    if (readOnly()) return;

    // Migrate legacy configs from Documents/LogicElements/Configs if any exist
    if (customUserDataDir().isEmpty() && qEnvironmentVariableIsEmpty("LOGICELEMENTS_USER_DIR")) {
        QString docDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        if (!docDir.isEmpty()) {
            QString legacyConfigs = QDir(docDir).filePath("LogicElements/Configs");
            if (QDir(legacyConfigs).exists()) {
                QDir oldDir(legacyConfigs);
                for (const QFileInfo& fi : oldDir.entryInfoList(QStringList() << "*.leconfig" << "*.json", QDir::Files)) {
                    QString target = QDir(configsDir).filePath(fi.fileName());
                    if (!QFile::exists(target)) {
                        QFile::copy(fi.absoluteFilePath(), target);
                    }
                }
            }
        }
    }

    // Migrate legacy boardConfigsDir setting if it points to old Documents folder
    QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
    QString currentSetting = iniSettings.value("boardConfigsDir").toString();
    if (currentSetting.isEmpty()) {
        QSettings regSettings = AppSettings::ofThisComputer();
        currentSetting = regSettings.value("boardConfigsDir").toString();
    }
    if (currentSetting.contains("Documents/LogicElements", Qt::CaseInsensitive) ||
        currentSetting.contains("Documents\\LogicElements", Qt::CaseInsensitive) ||
        currentSetting.contains("LogicElements/Configs", Qt::CaseInsensitive) ||
        currentSetting.contains("LogicElements\\Configs", Qt::CaseInsensitive)) {
        setValue("boardConfigsDir", configsDir);
    }
}

QString AppSettings::lastOpenLocation()
{
    return lastLocation("lastOpenLocation");
}

void AppSettings::setLastOpenLocation(const QString& path)
{
    setLastLocation("lastOpenLocation", path);
}

QString AppSettings::lastSaveLocation()
{
    return lastLocation("lastSaveLocation");
}

void AppSettings::setLastSaveLocation(const QString& path)
{
    setLastLocation("lastSaveLocation", path);
}

QVariant AppSettings::value(const QString& key, const QVariant& defaultValue)
{
    QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
    if (iniSettings.contains(key)) {
        QVariant val = iniSettings.value(key);
        if (val.isValid() && val.toString() != "") {
            return val;
        }
        return defaultValue;
    }
    QSettings regSettings = AppSettings::ofThisComputer();
    if (regSettings.contains(key)) {
        QVariant val = regSettings.value(key);
        if (val.isValid() && val.toString() != "") {
            return val;
        }
    }
    return defaultValue;
}

void AppSettings::setValue(const QString& key, const QVariant& val)
{
    if (readOnly()) return;
    QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
    iniSettings.setValue(key, val);
    iniSettings.sync();
    QSettings regSettings = AppSettings::ofThisComputer();
    regSettings.setValue(key, val);
}

void AppSettings::remove(const QString& key)
{
    if (readOnly()) return;
    QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
    iniSettings.remove(key);
    iniSettings.sync();
    QSettings regSettings = AppSettings::ofThisComputer();
    regSettings.remove(key);
}

bool AppSettings::systemTitleBar()
{
    return value("ui/systemTitleBar", false).toBool();
}

void AppSettings::setSystemTitleBar(bool on)
{
    setValue("ui/systemTitleBar", on);
}

bool AppSettings::autosaveEnabled()
{
    return value("autosave/enabled", true).toBool();
}

void AppSettings::setAutosaveEnabled(bool enabled)
{
    setValue("autosave/enabled", enabled);
}

int AppSettings::autosaveIntervalMinutes()
{
    int mins = value("autosave/intervalMinutes", 5).toInt();
    return qBound(1, mins, 120);
}

void AppSettings::setAutosaveIntervalMinutes(int minutes)
{
    setValue("autosave/intervalMinutes", qBound(1, minutes, 120));
}

int AppSettings::autosaveMaxCount()
{
    int count = value("autosave/maxCount", 100).toInt();
    return qBound(5, count, 1000);
}

void AppSettings::setAutosaveMaxCount(int count)
{
    setValue("autosave/maxCount", qBound(5, count, 1000));
}

int AppSettings::pruneAutosaves(int maxToKeep)
{
    int limit = (maxToKeep >= 0) ? maxToKeep : autosaveMaxCount();
    QDir dir(autosavesDirectory());
    if (!dir.exists()) return 0;

    QFileInfoList entries = dir.entryInfoList(QStringList() << "*.leproj" << "*.json", QDir::Files, QDir::Time);
    int removedCount = 0;
    for (int i = limit; i < entries.size(); ++i) {
        if (QFile::remove(entries[i].absoluteFilePath())) {
            removedCount++;
        }
    }
    return removedCount;
}

int AppSettings::clearAllAutosaves()
{
    return pruneAutosaves(0);
}

int AppSettings::autosavesCount()
{
    QDir dir(autosavesDirectory());
    if (!dir.exists()) return 0;
    return dir.entryInfoList(QStringList() << "*.leproj" << "*.json", QDir::Files).size();
}

qint64 AppSettings::autosavesTotalBytes()
{
    QDir dir(autosavesDirectory());
    if (!dir.exists()) return 0;
    qint64 total = 0;
    for (const QFileInfo& fi : dir.entryInfoList(QStringList() << "*.leproj" << "*.json", QDir::Files)) {
        total += fi.size();
    }
    return total;
}

bool AppSettings::autoLoadLastProject()
{
    return value("startup/autoLoadLastProject", true).toBool();
}

void AppSettings::setAutoLoadLastProject(bool enable)
{
    setValue("startup/autoLoadLastProject", enable);
}

bool AppSettings::defaultSnapToGrid()
{
    return value("canvas/defaultSnapToGrid", true).toBool();
}

void AppSettings::setDefaultSnapToGrid(bool snap)
{
    setValue("canvas/defaultSnapToGrid", snap);
}

int AppSettings::gridStepSize()
{
    int step = value("canvas/gridStepSize", 20).toInt();
    return qBound(5, step, 100);
}

void AppSettings::setGridStepSize(int step)
{
    setValue("canvas/gridStepSize", qBound(5, step, 100));
}

bool AppSettings::showGrid()
{
    return value("canvas/showGrid", true).toBool();
}

void AppSettings::setShowGrid(bool show)
{
    setValue("canvas/showGrid", show);
}

AppSettings::GridStyle AppSettings::gridStyle()
{
    int style = value("canvas/gridStyle", static_cast<int>(GridStyle::Lines)).toInt();
    if (style < 0 || style > 2) style = 0;
    return static_cast<GridStyle>(style);
}

void AppSettings::setGridStyle(GridStyle style)
{
    setValue("canvas/gridStyle", static_cast<int>(style));
}

bool AppSettings::showElementWatermarks()
{
    return value("canvas/showElementWatermarks", false).toBool();
}

void AppSettings::setShowElementWatermarks(bool enabled)
{
    setValue("canvas/showElementWatermarks", enabled);
}

QString AppSettings::compilerPath()
{
    return value("compiler/path", "").toString();
}

void AppSettings::setCompilerPath(const QString& path)
{
    setValue("compiler/path", path);
}

bool AppSettings::hardwareAccelerationEnabled()
{
    return value("canvas/hardwareAcceleration", true).toBool();
}

void AppSettings::setHardwareAccelerationEnabled(bool enabled)
{
    setValue("canvas/hardwareAcceleration", enabled);
}

QString AppSettings::selectedGpuName()
{
    return value("canvas/selectedGpu", "").toString();
}

void AppSettings::setSelectedGpuName(const QString& gpuName)
{
    setValue("canvas/selectedGpu", gpuName);
}

int AppSettings::msaaSamples()
{
    int samples = value("canvas/msaaSamples", 4).toInt();
    return (samples == 0 || samples == 2 || samples == 4 || samples == 8) ? samples : 4;
}

void AppSettings::setMsaaSamples(int samples)
{
    setValue("canvas/msaaSamples", samples);
}

bool AppSettings::lowFpsPromptEnabled()
{
    return value("canvas/lowFpsPromptEnabled", true).toBool();
}

void AppSettings::setLowFpsPromptEnabled(bool enabled)
{
    setValue("canvas/lowFpsPromptEnabled", enabled);
}

bool AppSettings::suppressLowFpsPrompt()
{
    return value("canvas/suppressLowFpsPrompt", false).toBool();
}

void AppSettings::setSuppressLowFpsPrompt(bool suppress)
{
    setValue("canvas/suppressLowFpsPrompt", suppress);
}

QString AppSettings::userName()
{
    return value("user/name", value("newProject/author")).toString();
}

void AppSettings::setUserName(const QString& name)
{
    setValue("user/name", name.trimmed());
}

int AppSettings::undoLimit()
{
    int limit = value("editing/undoLimit", 100).toInt();
    return qBound(10, limit, 1000);
}

void AppSettings::setUndoLimit(int limit)
{
    setValue("editing/undoLimit", qBound(10, limit, 1000));
}

QString AppSettings::currentThemeId()
{
    return value("theme/presetId", "vs_dark").toString();
}

void AppSettings::setCurrentThemeId(const QString& id)
{
    setValue("theme/presetId", id);
}

QString AppSettings::customThemeColor(const QString& token, const QString& defaultHex)
{
    return value(QString("theme/custom/%1").arg(token), defaultHex).toString();
}

void AppSettings::setCustomThemeColor(const QString& token, const QString& hex)
{
    setValue(QString("theme/custom/%1").arg(token), hex);
}
