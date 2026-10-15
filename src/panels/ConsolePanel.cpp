#include "stdafx.h"
#include "ConsolePanel.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QComboBox>
#include <QtCore/QDateTime>
#include <QtCore/QDebug>

ConsolePanel::ConsolePanel(QWidget* parent)
    : QWidget(parent)
    , m_maxLines(1000)
    , m_currentFilterLevel(LogLevel::Info)
{
    setupUI();
}

ConsolePanel::~ConsolePanel()
{
}

void ConsolePanel::log(const QString& message, LogLevel level)
{
    addMessage(message, level);
    emit messageLogged(message, level);
}

void ConsolePanel::logInfo(const QString& message)
{
    log(message, LogLevel::Info);
}

void ConsolePanel::logWarning(const QString& message)
{
    log(message, LogLevel::Warning);
}

void ConsolePanel::logError(const QString& message)
{
    log(message, LogLevel::Error);
}

void ConsolePanel::logDebug(const QString& message)
{
    log(message, LogLevel::Debug);
}

void ConsolePanel::clear()
{
    m_textEdit->clear();
}

void ConsolePanel::setMaxLines(int maxLines)
{
    m_maxLines = qMax(100, maxLines);
    trimMessages();
}

void ConsolePanel::setupUI()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(5, 5, 5, 5);
    m_layout->setSpacing(5);
    
    // Toolbar
    m_toolbarLayout = new QHBoxLayout();
    m_toolbarLayout->setSpacing(5);
    
    // Level filter
    QLabel* levelLabel = new QLabel("Level:", this);
    levelLabel->setStyleSheet("color: #cccccc;");
    m_toolbarLayout->addWidget(levelLabel);
    
    m_levelFilter = new QComboBox(this);
    m_levelFilter->addItem("All", static_cast<int>(LogLevel::Debug));
    m_levelFilter->addItem("Info+", static_cast<int>(LogLevel::Info));
    m_levelFilter->addItem("Warning+", static_cast<int>(LogLevel::Warning));
    m_levelFilter->addItem("Error", static_cast<int>(LogLevel::Error));
    m_levelFilter->setCurrentIndex(1); // Default to Info+
    connect(m_levelFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ConsolePanel::onLevelFilterChanged);
    m_toolbarLayout->addWidget(m_levelFilter);
    
    m_toolbarLayout->addStretch();
    
    // Clear button
    m_clearButton = new QPushButton("Clear", this);
    m_clearButton->setMaximumWidth(60);
    connect(m_clearButton, &QPushButton::clicked, this, &ConsolePanel::onClearClicked);
    m_toolbarLayout->addWidget(m_clearButton);
    
    m_layout->addLayout(m_toolbarLayout);
    
    // Text edit
    m_textEdit = new QTextEdit(this);
    m_textEdit->setReadOnly(true);
    // Note: setMaximumBlockCount doesn't exist in Qt6, we'll handle this in trimMessages()
    
    // Set console styling
    m_textEdit->setStyleSheet(
        "QTextEdit {"
        "    background-color: #1e1e1e;"
        "    color: #ffffff;"
        "    border: 1px solid #555555;"
        "    border-radius: 3px;"
        "    font-family: 'Consolas', 'Monaco', monospace;"
        "    font-size: 12px;"
        "    padding: 5px;"
        "}"
    );
    
    m_layout->addWidget(m_textEdit);
    
    // Set widget style
    setStyleSheet(
        "ConsolePanel {"
        "    background-color: #2b2b2b;"
        "    color: #ffffff;"
        "}"
        "QPushButton {"
        "    background-color: #404040;"
        "    color: #ffffff;"
        "    border: 1px solid #555555;"
        "    border-radius: 3px;"
        "    padding: 3px 8px;"
        "}"
        "QPushButton:hover {"
        "    background-color: #505050;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #353535;"
        "}"
        "QComboBox {"
        "    background-color: #404040;"
        "    color: #ffffff;"
        "    border: 1px solid #555555;"
        "    border-radius: 3px;"
        "    padding: 3px;"
        "}"
        "QComboBox:focus {"
        "    border: 2px solid #0066cc;"
        "}"
    );
    
    // Add welcome message
    logInfo("Console initialized");
}

void ConsolePanel::addMessage(const QString& message, LogLevel level)
{
    // Check if message should be filtered
    if (level < m_currentFilterLevel) {
        return;
    }
    
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString levelStr = getLevelString(level);
    QString formattedMessage = QString("[%1] %2: %3")
        .arg(timestamp)
        .arg(levelStr)
        .arg(message);
    
    // Set text color based on level
    QTextCharFormat format;
    format.setForeground(QBrush(getLevelColor(level)));
    
    QTextCursor cursor = m_textEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(formattedMessage + "\n", format);
    
    // Auto-scroll to bottom
    m_textEdit->moveCursor(QTextCursor::End);
    
    // Trim messages if needed
    trimMessages();
}

QString ConsolePanel::getLevelString(LogLevel level) const
{
    switch (level) {
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warning:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Debug:
        return "DEBUG";
    default:
        return "UNKNOWN";
    }
}

QColor ConsolePanel::getLevelColor(LogLevel level) const
{
    switch (level) {
    case LogLevel::Info:
        return QColor(200, 200, 200); // Light gray
    case LogLevel::Warning:
        return QColor(255, 200, 100); // Orange
    case LogLevel::Error:
        return QColor(255, 100, 100); // Red
    case LogLevel::Debug:
        return QColor(150, 150, 150); // Dark gray
    default:
        return QColor(255, 255, 255); // White
    }
}

void ConsolePanel::trimMessages()
{
    if (m_textEdit->document()->blockCount() > m_maxLines) {
        QTextCursor cursor = m_textEdit->textCursor();
        cursor.movePosition(QTextCursor::Start);
        
        int blocksToRemove = m_textEdit->document()->blockCount() - m_maxLines;
        for (int i = 0; i < blocksToRemove; ++i) {
            cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor);
        }
        
        cursor.removeSelectedText();
    }
}

void ConsolePanel::onClearClicked()
{
    clear();
}

void ConsolePanel::onLevelFilterChanged(int index)
{
    m_currentFilterLevel = static_cast<LogLevel>(m_levelFilter->itemData(index).toInt());
    
    // Re-display all messages with new filter
    QString content = m_textEdit->toPlainText();
    m_textEdit->clear();
    
    QStringList lines = content.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        // Parse level from line and re-add if it passes filter
        // This is a simplified approach - in practice you'd want to store messages separately
        if (line.contains("ERROR:") && m_currentFilterLevel <= LogLevel::Error) {
            m_textEdit->append(line);
        } else if (line.contains("WARN:") && m_currentFilterLevel <= LogLevel::Warning) {
            m_textEdit->append(line);
        } else if (line.contains("INFO:") && m_currentFilterLevel <= LogLevel::Info) {
            m_textEdit->append(line);
        } else if (line.contains("DEBUG:") && m_currentFilterLevel <= LogLevel::Debug) {
            m_textEdit->append(line);
        }
    }
}

QString ConsolePanel::toPlainText() const
{
    return m_textEdit ? m_textEdit->toPlainText() : QString();
}
