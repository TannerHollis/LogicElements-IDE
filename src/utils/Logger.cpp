#include "stdafx.h"
#include "Logger.h"
#include <QtCore/QDateTime>
#include <QtCore/QTextStream>
#include <QtCore/QMutexLocker>
#include <QtCore/QStandardPaths>
#include <QtCore/QDir>
#include <QtCore/QDebug>

Logger& Logger::instance()
{
    static Logger instance;
    return instance;
}

Logger::Logger()
    : m_minLevel(Level::Debug)
    , m_consoleOutput(true)
    , m_file(nullptr)
    , m_fileStream(nullptr)
{
    // Enable all categories by default
    m_enabledCategories.insert(LogCategory::Nodes);
    m_enabledCategories.insert(LogCategory::Scene);
    m_enabledCategories.insert(LogCategory::Connections);
    m_enabledCategories.insert(LogCategory::UI);
    m_enabledCategories.insert(LogCategory::Properties);
    m_enabledCategories.insert(LogCategory::Modules);
    m_enabledCategories.insert(LogCategory::Serialization);
    m_enabledCategories.insert(LogCategory::Performance);
    m_enabledCategories.insert(LogCategory::Events);
    m_enabledCategories.insert(LogCategory::Factory);
}

Logger::~Logger()
{
    if (m_fileStream) {
        delete m_fileStream;
        m_fileStream = nullptr;
    }
    if (m_file) {
        m_file->close();
        delete m_file;
        m_file = nullptr;
    }
}

void Logger::setLevel(Level level)
{
    QMutexLocker locker(&m_mutex);
    m_minLevel = level;
}

void Logger::setCategoryEnabled(const QString& category, bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (enabled) {
        m_enabledCategories.insert(category);
    } else {
        m_enabledCategories.remove(category);
    }
}

void Logger::setFileOutput(const QString& filePath)
{
    QMutexLocker locker(&m_mutex);
    
    // Close existing file
    if (m_fileStream) {
        delete m_fileStream;
        m_fileStream = nullptr;
    }
    if (m_file) {
        m_file->close();
        delete m_file;
        m_file = nullptr;
    }
    
    if (!filePath.isEmpty()) {
        m_file = new QFile(filePath);
        if (m_file->open(QIODevice::WriteOnly | QIODevice::Append)) {
            m_fileStream = new QTextStream(m_file);
            m_filePath = filePath;
        } else {
            qWarning() << "Failed to open log file:" << filePath;
            delete m_file;
            m_file = nullptr;
        }
    }
}

void Logger::setConsoleOutput(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    m_consoleOutput = enabled;
}

void Logger::log(Level level, const QString& category, const QString& message)
{
    if (!isLevelEnabled(level) || !isCategoryEnabled(category)) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString levelStr = levelToString(level);
    QString fullMessage = QString("[%1] [%2] [%3] %4")
                         .arg(timestamp)
                         .arg(levelStr)
                         .arg(category)
                         .arg(message);
    
    if (m_consoleOutput) {
        writeToConsole(level, category, fullMessage);
    }
    
    if (m_fileStream) {
        writeToFile(level, category, fullMessage);
    }
}

void Logger::logDebug(const QString& category, const QString& message)
{
    log(Level::Debug, category, message);
}

void Logger::logInfo(const QString& category, const QString& message)
{
    log(Level::Info, category, message);
}

void Logger::logWarning(const QString& category, const QString& message)
{
    log(Level::Warning, category, message);
}

void Logger::logError(const QString& category, const QString& message)
{
    log(Level::Error, category, message);
}

bool Logger::isLevelEnabled(Level level) const
{
    return level >= m_minLevel;
}

bool Logger::isCategoryEnabled(const QString& category) const
{
    return m_enabledCategories.contains(category);
}

QString Logger::levelToString(Level level) const
{
    switch (level) {
        case Level::Debug: return "DEBUG";
        case Level::Info: return "INFO ";
        case Level::Warning: return "WARN ";
        case Level::Error: return "ERROR";
        default: return "UNKNOWN";
    }
}

void Logger::writeToConsole(Level level, const QString& category, const QString& message)
{
    // Use appropriate Qt debug output based on level
    switch (level) {
        case Level::Debug:
            qDebug() << message;
            break;
        case Level::Info:
            qDebug() << message;
            break;
        case Level::Warning:
            qWarning() << message;
            break;
        case Level::Error:
            qCritical() << message;
            break;
    }
}

void Logger::writeToFile(Level level, const QString& category, const QString& message)
{
    if (m_fileStream) {
        *m_fileStream << message << Qt::endl;
        m_fileStream->flush();
    }
}





