#pragma once

#include <QtCore/QFile>
#include <QtCore/QMutex>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QTextStream>

/**
 * @brief Centralized logging system for LogicElementsIDE
 * 
 * Provides configurable logging with levels, categories, and optional file output.
 * Performance-friendly - can be completely disabled in release builds.
 */
class Logger
{
public:
    enum class Level
    {
        Debug = 0,
        Info = 1,
        Warning = 2,
        Error = 3
    };

    static Logger& instance();
    
    // Configuration
    void setLevel(Level level);
    void setCategoryEnabled(const QString& category, bool enabled);
    void setFileOutput(const QString& filePath);
    void setConsoleOutput(bool enabled);
    
    // Logging methods
    void log(Level level, const QString& category, const QString& message);
    void logDebug(const QString& category, const QString& message);
    void logInfo(const QString& category, const QString& message);
    void logWarning(const QString& category, const QString& message);
    void logError(const QString& category, const QString& message);
    
    // Utility methods
    bool isLevelEnabled(Level level) const;
    bool isCategoryEnabled(const QString& category) const;
    QString levelToString(Level level) const;

private:
    Logger();
    ~Logger();
    
    Level m_minLevel;
    QSet<QString> m_enabledCategories;
    bool m_consoleOutput;
    QString m_filePath;
    QFile* m_file;
    QTextStream* m_fileStream;
    QMutex m_mutex;
    
    void writeToConsole(Level level, const QString& category, const QString& message);
    void writeToFile(Level level, const QString& category, const QString& message);
};

// Convenience macros for easy usage
#define LOG_DEBUG(category, message) Logger::instance().logDebug(category, message)
#define LOG_INFO(category, message) Logger::instance().logInfo(category, message)
#define LOG_WARNING(category, message) Logger::instance().logWarning(category, message)
#define LOG_ERROR(category, message) Logger::instance().logError(category, message)

// Formatted logging macros
#define LOG_DEBUG_F(category, format, ...) Logger::instance().logDebug(category, QString::asprintf(format, ##__VA_ARGS__))
#define LOG_INFO_F(category, format, ...) Logger::instance().logInfo(category, QString::asprintf(format, ##__VA_ARGS__))
#define LOG_WARNING_F(category, format, ...) Logger::instance().logWarning(category, QString::asprintf(format, ##__VA_ARGS__))
#define LOG_ERROR_F(category, format, ...) Logger::instance().logError(category, QString::asprintf(format, ##__VA_ARGS__))

// Conditional logging (only evaluates arguments if logging is enabled)
#define LOG_DEBUG_IF(category, condition, message) \
    do { if (Logger::instance().isLevelEnabled(Logger::Level::Debug) && (condition)) { \
        Logger::instance().logDebug(category, message); \
    } } while(0)

#define LOG_INFO_IF(category, condition, message) \
    do { if (Logger::instance().isLevelEnabled(Logger::Level::Info) && (condition)) { \
        Logger::instance().logInfo(category, message); \
    } } while(0)

// Performance-critical logging (can be disabled at compile time)
#ifdef QT_NO_DEBUG_OUTPUT
    #define LOG_PERF(category, message) do {} while(0)
    #define LOG_PERF_F(category, format, ...) do {} while(0)
#else
    #define LOG_PERF(category, message) LOG_DEBUG(category, message)
    #define LOG_PERF_F(category, format, ...) LOG_DEBUG_F(category, format, __VA_ARGS__)
#endif

// Common categories
namespace LogCategory {
    const QString Nodes = "Nodes";
    const QString Scene = "Scene";
    const QString Connections = "Connections";
    const QString UI = "UI";
    const QString Properties = "Properties";
    const QString Modules = "Modules";
    const QString Serialization = "Serialization";
    const QString Performance = "Performance";
    const QString Events = "Events";
    const QString Factory = "Factory";
}





