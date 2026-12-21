#pragma once

#include <QtCore/QString>
#include <QtCore/QVariant>
#include <QtCore/QVariantMap>
#include <QtCore/QPointF>
#include <QtCore/QList>
#include <QtCore/QDateTime>
#include <QtCore/QObject>
#include <QtCore/QMetaObject>
#include <functional>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QGraphicsPathItem>
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QWidget>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QAbstractItemView>
#include <QtCore/QSettings>
#include <QtCore/QDirIterator>
#include <QtCore/QStandardPaths>
#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QDebug>
#include <QtCore/QTimer>
#include <QtCore/QVariantList>
#include <QtCore/QStringList>
#include <QtCore/QMap>
#include <QtCore/QVector>
#include <QtCore/QPair>
#include <QtCore/QHash>
#include <functional>
#include <QtCore/QLineF>
#include <QtCore/QRectF>
#include <QtCore/QSizeF>
#include <QtGui/QPolygonF>
#include <QtGui/QPainterPath>
#include <QtGui/QPainterPathStroker>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QBrush>
#include <QtGui/QColor>
#include <QtGui/QFont>
#include <QtGui/QFontMetrics>
#include <QtGui/QIcon>
#include <QtGui/QTransform>
#include <QtGui/QWheelEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QHoverEvent>
#include <QtCore/QUuid>

// Hash functions for Qt types to use in QHash/QSet
namespace Qt {
    inline size_t qHash(const QPointF& point, size_t seed = 0)
    {
        return ::qHash(QPair<qreal, qreal>(point.x(), point.y()), seed);
    }

    inline size_t qHash(const QLineF& line, size_t seed = 0)
    {
        // Combine the hash of both endpoints using global qHash
        size_t h1 = ::qHash(line.p1().x(), seed);
        size_t h2 = ::qHash(line.p1().y(), h1);
        size_t h3 = ::qHash(line.p2().x(), h2);
        size_t h4 = ::qHash(line.p2().y(), h3);
        return h4;
    }
}

// Alternative std::hash specializations for Qt types
namespace std {
    template<>
    struct hash<QPointF> {
        size_t operator()(const QPointF& point) const {
            return ::qHash(QPair<qreal, qreal>(point.x(), point.y()));
        }
    };

    template<>
    struct hash<QLineF> {
        size_t operator()(const QLineF& line) const {
            size_t h1 = ::qHash(line.p1().x());
            size_t h2 = ::qHash(line.p1().y(), h1);
            size_t h3 = ::qHash(line.p2().x(), h2);
            size_t h4 = ::qHash(line.p2().y(), h3);
            return h4;
        }
    };
}

// Persistent application settings helpers and consolidated user data directory manager
class AppSettings
{
public:
    static AppSettings* instance()
    {
        static AppSettings s_instance;
        return &s_instance;
    }

    static QString defaultUserDataDirectory()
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

    /** Copies a folder of user data, without replacing files. The program was called LogicElementsUI, and then LogicElementsStudio. */
    static void copyUserData(const QString& from, const QString& to)
    {
        if (!QDir(from).exists() || QFile::exists(QDir(to).filePath("settings.ini"))) return;
        QDir().mkpath(to);
        QDirIterator files(from, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const QString source = files.next(), target = QDir(to).filePath(QDir(from).relativeFilePath(source));
            QDir().mkpath(QFileInfo(target).absolutePath());
            if (!QFile::exists(target)) QFile::copy(source, target);
        }
    }

    /** Copies all settings once. The old ones stay where they are. */
    static void copySettings(const QSettings& from, QSettings& to)
    {
        if (to.contains("copiedFromOldName")) return;
        for (const QString& key : from.allKeys()) to.setValue(key, from.value(key));
        to.setValue("copiedFromOldName", true);
    }

    /** Brings over what the program saved under its old names, the latest one first. Has to run before anything reads a setting. */
    static void migrateFromOldName()
    {
        if (!qEnvironmentVariableIsEmpty("LOGICELEMENTS_USER_DIR")) return;
        const QString folder = defaultUserDataDirectory();
        for (const char* name : {"LogicElementsStudio", "LogicElementsUI"}) copyUserData(QFileInfo(folder).dir().filePath(name), folder);
        QSettings settings("LogicElements", "LogicElementsIDE");
        const QSettings studio("LogicElements", "LogicElementsStudio"), ui("LogicElements", "LogicElementsUI");
        copySettings(studio.contains("copiedFromLogicElementsUI") ? studio : ui, settings); // Studio sets this when it starts
    }

    // Root local user's folder (condensing all configs, modules, and settings)
    static QString userDataDirectory()
    {
        if (!customUserDataDir().isEmpty()) {
            QDir().mkpath(customUserDataDir());
            return customUserDataDir();
        }
        QString envDir = qEnvironmentVariable("LOGICELEMENTS_USER_DIR");
        if (!envDir.isEmpty()) {
            QDir().mkpath(envDir);
            return envDir;
        }
        // Do NOT call value() here because value() calls settingsFilePath() which calls userDataDirectory().
        // Read directly from registry settings first, or fallback to defaultUserDataDirectory().
        QSettings regSettings("LogicElements", "LogicElementsIDE");
        QString configured = regSettings.value("storage/userDataDir", "").toString();
        if (!configured.isEmpty() && QDir(configured).exists()) {
            return configured;
        }
        QString path = defaultUserDataDirectory();
        QDir().mkpath(path);
        return path;
    }

    static void setUserDataDirectory(const QString& path)
    {
        customUserDataDir() = path;
        QSettings regSettings("LogicElements", "LogicElementsIDE");
        regSettings.setValue("storage/userDataDir", path);
        if (!path.isEmpty()) {
            QDir().mkpath(path);
            QSettings iniSettings(QDir(path).filePath("settings.ini"), QSettings::IniFormat);
            iniSettings.setValue("storage/userDataDir", path);
            iniSettings.sync();
        }
    }

    // Subdirectory /configs: stores board profiles and hardware configs
    static QString configsDirectory()
    {
        QString dir = QDir(userDataDirectory()).filePath("configs");
        QDir().mkpath(dir);
        return dir;
    }

    // Subdirectory /modules: stores saved user modules ("My Modules")
    static QString modulesDirectory()
    {
        QString dir = QDir(userDataDirectory()).filePath("modules");
        QDir().mkpath(dir);
        return dir;
    }

    // Subdirectory /autosaves: stores automatic periodic project backups
    static QString autosavesDirectory()
    {
        QString dir = QDir(userDataDirectory()).filePath("autosaves");
        QDir().mkpath(dir);
        return dir;
    }

    // Settings file directly under / (root of user data folder)
    static QString settingsFilePath()
    {
        return QDir(userDataDirectory()).filePath("settings.ini");
    }

    // Migration and directory preparation helper
    static void ensureDirectoriesAndMigrate()
    {
        QString configsDir = configsDirectory();
        QString modulesDir = modulesDirectory();
        QString autosavesDir = autosavesDirectory();
        QDir().mkpath(configsDir);
        QDir().mkpath(modulesDir);
        QDir().mkpath(autosavesDir);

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
            QSettings regSettings("LogicElements", "LogicElementsIDE");
            currentSetting = regSettings.value("boardConfigsDir").toString();
        }
        if (currentSetting.contains("Documents/LogicElements", Qt::CaseInsensitive) ||
            currentSetting.contains("Documents\\LogicElements", Qt::CaseInsensitive) ||
            currentSetting.contains("LogicElements/Configs", Qt::CaseInsensitive) ||
            currentSetting.contains("LogicElements\\Configs", Qt::CaseInsensitive)) {
            setValue("boardConfigsDir", configsDir);
        }
    }

    static QString lastOpenLocation()
    {
        QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
        QString path = iniSettings.value("lastOpenLocation").toString();
        if (path.isEmpty() || !QDir(path).exists()) {
            QSettings regSettings("LogicElements", "LogicElementsIDE");
            path = regSettings.value("lastOpenLocation").toString();
        }
        if (path.isEmpty() || !QDir(path).exists()) {
            path = modulesDirectory();
            if (path.isEmpty() || !QDir(path).exists()) {
                path = QDir::homePath();
            }
        }
        return path;
    }

    static void setLastOpenLocation(const QString& path)
    {
        if (path.isEmpty()) return;
        QFileInfo fi(path);
        QString dir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
        if (!dir.isEmpty() && QDir(dir).exists()) {
            QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
            iniSettings.setValue("lastOpenLocation", dir);
            iniSettings.sync();
            QSettings regSettings("LogicElements", "LogicElementsIDE");
            regSettings.setValue("lastOpenLocation", dir);
        }
    }

    static QString lastSaveLocation()
    {
        QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
        QString path = iniSettings.value("lastSaveLocation").toString();
        if (path.isEmpty() || !QDir(path).exists()) {
            QSettings regSettings("LogicElements", "LogicElementsIDE");
            path = regSettings.value("lastSaveLocation").toString();
        }
        if (path.isEmpty() || !QDir(path).exists()) {
            path = modulesDirectory();
            if (path.isEmpty() || !QDir(path).exists()) {
                path = QDir::homePath();
            }
        }
        return path;
    }

    static void setLastSaveLocation(const QString& path)
    {
        if (path.isEmpty()) return;
        QFileInfo fi(path);
        QString dir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
        if (!dir.isEmpty() && QDir(dir).exists()) {
            QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
            iniSettings.setValue("lastSaveLocation", dir);
            iniSettings.sync();
            QSettings regSettings("LogicElements", "LogicElementsIDE");
            regSettings.setValue("lastSaveLocation", dir);
        }
    }

    static QVariant value(const QString& key, const QVariant& defaultValue = QVariant())
    {
        QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
        if (iniSettings.contains(key)) {
            QVariant val = iniSettings.value(key);
            if (val.isValid() && val.toString() != "") {
                return val;
            }
            return defaultValue;
        }
        QSettings regSettings("LogicElements", "LogicElementsIDE");
        if (regSettings.contains(key)) {
            QVariant val = regSettings.value(key);
            if (val.isValid() && val.toString() != "") {
                return val;
            }
        }
        return defaultValue;
    }

    static void setValue(const QString& key, const QVariant& val)
    {
        QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
        iniSettings.setValue(key, val);
        iniSettings.sync();
        QSettings regSettings("LogicElements", "LogicElementsIDE");
        regSettings.setValue(key, val);
    }

    static void remove(const QString& key)
    {
        QSettings iniSettings(settingsFilePath(), QSettings::IniFormat);
        iniSettings.remove(key);
        iniSettings.sync();
        QSettings regSettings("LogicElements", "LogicElementsIDE");
        regSettings.remove(key);
    }

    // Autosave settings
    /** On Linux: leave the title bars to the system. */
    static bool systemTitleBar()
    {
        return value("ui/systemTitleBar", false).toBool();
    }

    static void setSystemTitleBar(bool on)
    {
        setValue("ui/systemTitleBar", on);
    }

    static bool autosaveEnabled()
    {
        return value("autosave/enabled", true).toBool();
    }

    static void setAutosaveEnabled(bool enabled)
    {
        setValue("autosave/enabled", enabled);
    }

    static int autosaveIntervalMinutes()
    {
        int mins = value("autosave/intervalMinutes", 5).toInt();
        return qBound(1, mins, 120);
    }

    static void setAutosaveIntervalMinutes(int minutes)
    {
        setValue("autosave/intervalMinutes", qBound(1, minutes, 120));
    }

    static int autosaveMaxCount()
    {
        int count = value("autosave/maxCount", 100).toInt();
        return qBound(5, count, 1000);
    }

    static void setAutosaveMaxCount(int count)
    {
        setValue("autosave/maxCount", qBound(5, count, 1000));
    }

    // Prune autosaves so that at most maxToKeep files exist (default uses autosaveMaxCount())
    static int pruneAutosaves(int maxToKeep = -1)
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

    static int clearAllAutosaves()
    {
        return pruneAutosaves(0);
    }

    static int autosavesCount()
    {
        QDir dir(autosavesDirectory());
        if (!dir.exists()) return 0;
        return dir.entryInfoList(QStringList() << "*.leproj" << "*.json", QDir::Files).size();
    }

    static qint64 autosavesTotalBytes()
    {
        QDir dir(autosavesDirectory());
        if (!dir.exists()) return 0;
        qint64 total = 0;
        for (const QFileInfo& fi : dir.entryInfoList(QStringList() << "*.leproj" << "*.json", QDir::Files)) {
            total += fi.size();
        }
        return total;
    }

    // General & Canvas preferences
    static bool autoLoadLastProject()
    {
        return value("startup/autoLoadLastProject", true).toBool();
    }

    static void setAutoLoadLastProject(bool enable)
    {
        setValue("startup/autoLoadLastProject", enable);
    }

    static bool defaultSnapToGrid()
    {
        return value("canvas/defaultSnapToGrid", true).toBool();
    }

    static void setDefaultSnapToGrid(bool snap)
    {
        setValue("canvas/defaultSnapToGrid", snap);
    }

    static int gridStepSize()
    {
        int step = value("canvas/gridStepSize", 20).toInt();
        return qBound(5, step, 100);
    }

    static void setGridStepSize(int step)
    {
        setValue("canvas/gridStepSize", qBound(5, step, 100));
    }

    static bool showGrid()
    {
        return value("canvas/showGrid", true).toBool();
    }

    static void setShowGrid(bool show)
    {
        setValue("canvas/showGrid", show);
    }

    enum class GridStyle {
        Lines = 0,
        Points = 1,
        LinesAndPoints = 2
    };

    static GridStyle gridStyle()
    {
        int style = value("canvas/gridStyle", static_cast<int>(GridStyle::Lines)).toInt();
        if (style < 0 || style > 2) style = 0;
        return static_cast<GridStyle>(style);
    }

    static void setGridStyle(GridStyle style)
    {
        setValue("canvas/gridStyle", static_cast<int>(style));
    }

    // Element appearance preferences
    static bool showElementWatermarks()
    {
        return value("canvas/showElementWatermarks", false).toBool();
    }

    static void setShowElementWatermarks(bool enabled)
    {
        setValue("canvas/showElementWatermarks", enabled);
    }

    // Hardware acceleration and GPU preferences
    static bool hardwareAccelerationEnabled()
    {
        return value("canvas/hardwareAcceleration", true).toBool();
    }

    static void setHardwareAccelerationEnabled(bool enabled)
    {
        setValue("canvas/hardwareAcceleration", enabled);
    }

    static QString selectedGpuName()
    {
        return value("canvas/selectedGpu", "").toString();
    }

    static void setSelectedGpuName(const QString& gpuName)
    {
        setValue("canvas/selectedGpu", gpuName);
    }

    static int msaaSamples()
    {
        int samples = value("canvas/msaaSamples", 4).toInt();
        return (samples == 0 || samples == 2 || samples == 4 || samples == 8) ? samples : 4;
    }

    static void setMsaaSamples(int samples)
    {
        setValue("canvas/msaaSamples", samples);
    }

    static bool lowFpsPromptEnabled()
    {
        return value("canvas/lowFpsPromptEnabled", true).toBool();
    }

    static void setLowFpsPromptEnabled(bool enabled)
    {
        setValue("canvas/lowFpsPromptEnabled", enabled);
    }

    static bool suppressLowFpsPrompt()
    {
        return value("canvas/suppressLowFpsPrompt", false).toBool();
    }

    static void setSuppressLowFpsPrompt(bool suppress)
    {
        setValue("canvas/suppressLowFpsPrompt", suppress);
    }

    // Undo / Redo history limit (default 100, up to 1000)
    static int undoLimit()
    {
        int limit = value("editing/undoLimit", 100).toInt();
        return qBound(10, limit, 1000);
    }

    static void setUndoLimit(int limit)
    {
        setValue("editing/undoLimit", qBound(10, limit, 1000));
    }

    // Theme and visual styling preferences
    static QString currentThemeId()
    {
        return value("theme/presetId", "vs_dark").toString();
    }

    static void setCurrentThemeId(const QString& id)
    {
        setValue("theme/presetId", id);
    }

    static QString customThemeColor(const QString& token, const QString& defaultHex)
    {
        return value(QString("theme/custom/%1").arg(token), defaultHex).toString();
    }

    static void setCustomThemeColor(const QString& token, const QString& hex)
    {
        setValue(QString("theme/custom/%1").arg(token), hex);
    }

private:
    static QString& customUserDataDir()
    {
        static QString dir;
        return dir;
    }
};

// Forward declarations
class NodeBase;
class NodePin;
class NodeConnection;
class NodeGraphicsScene;
class NodeGraphicsView;
class ProjectModel;
class NodeGraph;
class JsonSerializer;
class NodeFactory;
class Logger;
class CustomNode;
struct CustomNodeDefinition;

// Enums
enum class PinType
{
    Input,
    Output
};
using PinDirection = PinType;

enum class DataType
{
    Boolean,
    Integer,
    Float,
    String,
    Signal,
    Complex
};

inline QString dataTypeToString(DataType dt)
{
    switch (dt) {
        case DataType::Boolean: return "Bool";
        case DataType::Integer: return "Int";
        case DataType::Float:   return "Float";
        case DataType::String:  return "String";
        case DataType::Signal:  return "Signal";
        case DataType::Complex: return "Complex";
        default:                return "Unknown";
    }
}

enum class LogLevel
{
    Info,
    Warning,
    Error,
    Debug
};

enum class OverlayMode
{
    Normal,
    SER,
    EventRecorderLevel1,
    EventRecorderLevel2,
    EventRecorderLevel3,
    EventRecorder = EventRecorderLevel1
};

struct EventRecLevelConfig
{
    int levelId = 1;
    bool enabled = true;
    int rateDiv = 1;          // Decimation divider (1 = full rate, 2 = half rate, etc.)
    int length = 32;          // Total sample buffer capacity
    int preTrigger = 8;       // Pre-trigger samples to capture before event trigger

    bool operator==(const EventRecLevelConfig& other) const
    {
        return levelId == other.levelId && enabled == other.enabled && rateDiv == other.rateDiv &&
               length == other.length && preTrigger == other.preTrigger;
    }
};

struct EventRecorderConfig
{
    bool enabled = false;     // Marks or trigger blocks on the sheets also turn the recorder on
    bool off = false;         // Switched off in the settings, whatever is on the sheets
    QString trigger;          // Only used where no trigger block is on the sheets (element name, alias, or address)
    QString triggerEdge = "rising"; // "rising", "falling", "both"
    QList<EventRecLevelConfig> levels;

    EventRecorderConfig()
    {
        EventRecLevelConfig l1; l1.levelId = 1; l1.enabled = true; l1.rateDiv = 1; l1.length = 32; l1.preTrigger = 8;
        EventRecLevelConfig l2; l2.levelId = 2; l2.enabled = false; l2.rateDiv = 4; l2.length = 32; l2.preTrigger = 8;
        EventRecLevelConfig l3; l3.levelId = 3; l3.enabled = false; l3.rateDiv = 8; l3.length = 32; l3.preTrigger = 8;
        levels.append(l1);
        levels.append(l2);
        levels.append(l3);
    }

    bool operator==(const EventRecorderConfig& other) const
    {
        return enabled == other.enabled && off == other.off && trigger == other.trigger &&
               triggerEdge == other.triggerEdge && levels == other.levels;
    }
    bool operator!=(const EventRecorderConfig& other) const { return !(*this == other); }
};

struct SerConfig
{
    bool off = false;  // leaves the marked signals out of the program
    int capacity = 64; // changes that the board keeps

    bool operator==(const SerConfig& other) const { return off == other.off && capacity == other.capacity; }
    bool operator!=(const SerConfig& other) const { return !(*this == other); }
};

// Structs
struct NodeInfo
{
    QString name;
    QString category;
    QString description;
    std::function<NodeBase*(QGraphicsItem*)> createFunc;
    QColor color;
};

struct ProjectInfo
{
    QString name;
    QString version;
    QString description;
    QString author;
    QString site;        // the customer or the place it is for
    QString targetDevice;
    int optLevel = 2;
    int scanRateHz = 0;
    int safetyMarginPct = 150;

    // Advanced Compiler & Container Options
    bool emitChunkedContainer = true;   // v13 LEB2 Extensible Chunked Container format
    bool simplifyBoolean = true;         // Boolean algebraic simplification
    bool fuseInstructions = true;        // Hardware FMA/FMS instruction fusion
    bool enableMultiRate = false;        // Multi-rate execution domain partitioning
    int rateMedDiv = 48;                 // Medium rate scan divisor (e.g. 100 Hz at 4800 Hz)
    int rateSlowDiv = 480;               // Slow rate scan divisor (e.g. 10 Hz at 4800 Hz)

    // Security & Cryptographic Signing
    bool signBinary = false;             // Ed25519 cryptographic signing
    QString ed25519PublicKeyHex;         // 32-byte public key hex string
    QString ed25519SecretKeyHex;         // 64-byte secret key hex string

    QDateTime createdDate;
    QDateTime modifiedDate;
};

// =============================================================================
// LogicElements v2 Binary Architecture & Protocol Constants
// =============================================================================
namespace LogicElements {
    constexpr quint32 BIN_MAGIC = 0x4C454232; // ASCII "LEB2" (Canonical chunked container)
    constexpr quint32 BIN_MAGIC_V1 = 0x4C454231; // ASCII "LEB1" (Legacy flat)
    constexpr quint32 BIN_MAGIC_V2 = 0x4C454232; // ASCII "LEB2" (Chunked container)
    constexpr quint16 BIN_VERSION = 13;
    constexpr quint16 CONTAINER_VERSION = 13;
    constexpr quint16 FLAG_AUTOSTART = 0x0001;
    constexpr size_t  TIMING_DESC_SIZE = 10; // 10-byte le_timing_desc_t

    // Memory Regions (16-bit) - v12 Architecture
    constexpr quint16 REGION_DIN      = 0x0000;
    constexpr quint16 REGION_DOUT     = 0x1000;
    constexpr quint16 REGION_AIN      = 0x2000;
    constexpr quint16 REGION_AOUT     = 0x3000;
    constexpr quint16 REGION_BOOL_REG = 0x4000;
    constexpr quint16 REGION_INT_REG  = 0x6000;
    constexpr quint16 REGION_FLOAT    = 0x8000;
    constexpr quint16 REGION_CMPLX    = 0xA000;
    constexpr quint16 REGION_CONST    = 0xC000;

    inline quint16 ADDR_MAKE_DIN(quint16 channel) { return REGION_DIN | (channel & 0x0FFF); }
    inline quint16 ADDR_MAKE_DOUT(quint16 channel) { return REGION_DOUT | (channel & 0x0FFF); }
    inline quint16 ADDR_MAKE_AIN(quint16 channel) { return REGION_AIN | (channel & 0x0FFF); }
    inline quint16 ADDR_MAKE_AOUT(quint16 channel) { return REGION_AOUT | (channel & 0x0FFF); }
    inline quint16 ADDR_MAKE_BOOL_REG(quint16 idx) { return REGION_BOOL_REG | (idx & 0x1FFF); }
    inline quint16 ADDR_MAKE_INT_REG(quint16 idx) { return REGION_INT_REG | (idx & 0x1FFF); }
    inline quint16 ADDR_MAKE_FLOAT(quint16 idx) { return REGION_FLOAT | (idx & 0x1FFF); }
    inline quint16 ADDR_MAKE_CMPLX(quint16 idx) { return REGION_CMPLX | (idx & 0x0FFF); }

    constexpr quint16 CONST_FALSE    = 0xC000;
    constexpr quint16 CONST_TRUE     = 0xC001;
    constexpr quint16 CONST_ZERO_F   = 0xC002;
    constexpr quint16 CONST_ONE_F    = 0xC003;
    constexpr quint16 ADDR_UNUSED    = 0xFFFF;

    // Architectural Wire-Format Limits (16-bit address encoding)
    constexpr quint16 LE_ARCH_MAX_BOOL_REGS = 8192;   // %M: 0..8191, base 0x2000
    constexpr quint16 LE_ARCH_MAX_FLOATS    = 16384;  // %R: 0..16383, base 0x4000
    constexpr quint16 LE_ARCH_MAX_INT_REGS  = 4096;   // %I: 0..4095, base 0xA000
    constexpr quint16 LE_ARCH_MAX_COMPLEX   = 4096;   // %C: 0..4095, base 0xD000

    // Protocol Constants
    constexpr quint8 COMMS_SYNC_BYTE = 0xAA;
    constexpr quint8 CMD_PING        = 0x01;
    constexpr quint8 CMD_PONG        = 0x81;
    constexpr quint8 CMD_GET_CAPS    = 0x02;
    constexpr quint8 CMD_CAPS_DATA   = 0x82;
    constexpr quint8 CMD_GET_CUSTOM_NODES  = 0x03;
    constexpr quint8 CMD_CUSTOM_NODES_DATA = 0x83;
    constexpr quint8 CMD_PROG_BEGIN  = 0x10;
    constexpr quint8 CMD_PROG_CHUNK  = 0x11;
    constexpr quint8 CMD_PROG_END    = 0x12;
    constexpr quint8 CMD_SELECT_SLOT = 0x15;
    constexpr quint8 CMD_CONFIG_VERIFY = 0x15;
    constexpr quint8 CMD_CONFIG_COMMIT = 0x16;
    constexpr quint8 LE_SLOT_PHANTOM = 0xFF;
    constexpr quint8 CMD_ACK         = 0x80;
    constexpr quint8 CMD_NACK        = 0x8F;
    constexpr quint8 CMD_GET_IMAGE   = 0x20;
    constexpr quint8 CMD_IMAGE_DATA  = 0xA0;
    constexpr quint8 CMD_CONTROL     = 0x30;
    constexpr quint8 CMD_FORCE_IO    = 0x40;
    constexpr quint8 CMD_PULSE       = 0x41;
    constexpr quint8 CMD_GET_TIMING  = 0x42;

    // Feature Flags bitmask
    constexpr quint16 CAP_PROTECTION = (1U << 0);
    constexpr quint16 CAP_SERIAL_BUS = (1U << 1);
    constexpr quint16 CAP_I2C        = (1U << 2);
    constexpr quint16 CAP_SPI        = (1U << 3);
    constexpr quint16 CAP_COMPLEX    = (1U << 4);
    constexpr quint16 CAP_ANALOG     = (1U << 5);
    constexpr quint16 CAP_DSP        = (1U << 6);
    constexpr quint16 CAP_FPU        = (1U << 7);
    constexpr quint16 CAP_EVENT_REC  = (1U << 8);
    constexpr quint16 CAP_SAFE_OUTPUTS = (1U << 9);
    constexpr quint16 CAP_SER        = (1U << 10);

    // Register arena bytes calculation (matches runtime le_process_image_regs_len)
    inline quint32 calculateRegisterArenaBytes(quint16 din, quint16 dout, quint16 boolc, quint16 floats, quint16 ints, quint16 cmplx, quint16 ain, quint16 aout = 0)
    {
        quint32 bits_bytes = (din + dout + boolc + 7u) / 8u;
        quint32 floats_off = (bits_bytes + 3u) & ~3u;
        quint32 ints_off   = (floats_off + floats * 4u + 3u) & ~3u;
        quint32 cmplx_off  = (ints_off   + ints   * 4u + 3u) & ~3u;
        quint32 ain_off    = (cmplx_off  + cmplx  * 8u + 3u) & ~3u;
        quint32 aout_off   = (ain_off    + ain    * 8u + 3u) & ~3u;
        return aout_off + aout * 4u;
    }

    // Format byte quantities into clean engineering units (B, kB, MB, GB)
    inline QString formatBytes(qint64 bytes)
    {
        if (bytes < 0) return QString("%1 B").arg(bytes);
        if (bytes < 1024) return QString("%1 B").arg(bytes);
        if (bytes < 1024LL * 1024LL) {
            double kb = bytes / 1024.0;
            if (bytes % 1024 == 0) {
                return QString("%1 kB").arg(static_cast<qint64>(kb));
            }
            return QString("%1 kB").arg(QString::number(kb, 'f', (kb < 10.0 ? 1 : 0)));
        }
        if (bytes < 1024LL * 1024LL * 1024LL) {
            double mb = bytes / (1024.0 * 1024.0);
            if (bytes % (1024 * 1024) == 0) {
                return QString("%1 MB").arg(static_cast<qint64>(mb));
            }
            return QString("%1 MB").arg(QString::number(mb, 'f', (mb < 10.0 ? 2 : 1)));
        }
        double gb = bytes / (1024.0 * 1024.0 * 1024.0);
        return QString("%1 GB").arg(QString::number(gb, 'f', 2));
    }

    // Opcodes
    enum Opcode : quint8 {
        OP_NOP          = 0x00,
        OP_MOVE         = 0x01,
        OP_NOT          = 0x02,
        OP_AND          = 0x03,
        OP_OR           = 0x04,
        OP_XOR          = 0x05,
        OP_NAND         = 0x06,
        OP_NOR          = 0x07,
        OP_MUX          = 0x08,

        OP_RTRIG        = 0x20,
        OP_FTRIG        = 0x21,
        OP_SR           = 0x22,
        OP_RS           = 0x23,

        OP_TON          = 0x30,
        OP_TOF          = 0x31,
        OP_TP           = 0x32,
        OP_CTU          = 0x33,
        OP_CTD          = 0x34,
        OP_CTUD         = 0x35,

        OP_MOVE_F       = 0x40,
        OP_ADD_F        = 0x41,
        OP_SUB_F        = 0x42,
        OP_MUL_F        = 0x43,
        OP_DIV_F        = 0x44,
        OP_NEG_F        = 0x45,
        OP_ABS_F        = 0x46,
        OP_MIN_F        = 0x47,
        OP_MAX_F        = 0x48,
        OP_CLAMP_F      = 0x49,
        OP_SCALE_F      = 0x4A,

        OP_CADD_F       = 0x4B,
        OP_CSUB_F       = 0x4C,
        OP_CMUL_F       = 0x4D,
        OP_CDIV_F       = 0x4E,
        OP_MOVE_C       = 0x4F,

        OP_CMP_GT       = 0x60,
        OP_CMP_LT       = 0x61,
        OP_CMP_GE       = 0x62,
        OP_CMP_LE       = 0x63,
        OP_CMP_EQ       = 0x64,
        OP_CMP_NE       = 0x65,

        OP_PID          = 0x70,
        OP_SYM_COMP     = 0x72,
        OP_DIST_21      = 0x73,
        OP_I2C          = 0x74,
        OP_SPI          = 0x75,

        OP_EXT_CALL     = 0x80,

        OP_LPF_1P       = 0x90,
        OP_BIQUAD_IIR   = 0x91,
        OP_MOVING_AVG   = 0x92,
        OP_RATE_LIMITER = 0x93,
        OP_DEADBAND     = 0x94,
        OP_WASHOUT      = 0x95,
        OP_PEAK_DETECTOR= 0x96,
        OP_RMS          = 0x97,
        OP_MEDIAN       = 0x98,
        OP_DERIVATIVE   = 0x99,
        OP_ZERO_CROSSING= 0x9A,
        OP_LUT_1D       = 0x9B,
        OP_TOTALIZER    = 0x9C,
        OP_MIN_MAX_HOLD = 0x9D,
        OP_FIR_FILTER   = 0x9E,

        OP_BLOCK        = 0xA0,

        OP_END          = 0xFF
    };

    #pragma pack(push, 1)
    struct ContainerHeader {
        quint32 magic;         // 0x4C454232 (ASCII "LEB2")
        quint16 version;       // 13
        quint16 flags;         // Autostart, etc.
        quint32 total_size;
        quint16 chunk_count;
        quint16 reserved;
        quint32 header_crc32;
    };
    static_assert(sizeof(ContainerHeader) == 20, "ContainerHeader size mismatch with le_container_header_t");

    struct ChunkHeader {
        quint32 tag;           // FourCC (e.g. 'HEAD', 'INST')
        quint32 length;
        quint32 crc32;
        quint32 flags;
    };
    static_assert(sizeof(ChunkHeader) == 16, "ChunkHeader size mismatch with le_chunk_header_t");

    struct BinaryHeader {
        quint32 magic;             // "LEB1"
        quint16 version;           // 12 (matches LE_BIN_VERSION)
        quint16 flags;             // Autostart, etc.
        quint16 instruction_count;
        quint16 digital_in_count;
        quint16 digital_out_count;
        quint16 bool_reg_count;
        quint16 float_reg_count;
        quint16 complex_reg_count;
        quint16 int_reg_count;
        quint16 analog_in_count;
        quint16 analog_out_count;
        quint16 block_count;
        quint16 state_desc_count;
        quint32 state_img_len;
        quint16 alias_count;
        quint16 timing_count;      // 1 when le_timing_desc_t follows payload, 0 otherwise
        quint16 reserved;
        quint32 crc32;
    };
    static_assert(sizeof(BinaryHeader) == 44, "BinaryHeader size mismatch with le_header_t");

    struct BinaryInstruction {
        quint8  opcode;
        quint8  modifier;
        quint16 in_a;
        quint16 in_b;
        quint16 out;
    };

    struct CapsPayload {
        quint8  protocol_version;
        quint8  firmware_major;
        quint8  firmware_minor;
        char    platform_name[32];
        quint16 max_digital_in;
        quint16 max_digital_out;
        quint16 max_analog_in;
        quint16 max_bool_regs;
        quint16 max_floats;
        quint32 workspace_bytes;
        quint8  config_slots;
        quint32 slot_size_bytes;
        quint8  active_slot;       // Currently active config slot (never a valid upload target)
        quint16 feature_flags;
    };
    static_assert(sizeof(CapsPayload) == 57, "CapsPayload wire layout mismatch with le_caps_payload_t");
    #pragma pack(pop)
}

// Forward declarations for newly added subsystems
class BoardProfile;
class BoardManager;
class CircuitCompiler;
class BoardComms;
