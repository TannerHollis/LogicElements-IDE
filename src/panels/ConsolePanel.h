#pragma once

#include "../utils/LogLevel.h"
#include <QtGui/QColor>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtCore/QString>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

class ConsolePanel : public QWidget
{
    Q_OBJECT

public:
    explicit ConsolePanel(QWidget* parent = nullptr);
    ~ConsolePanel();

    void log(const QString& message, LogLevel level = LogLevel::Info);
    void logInfo(const QString& message);
    void logWarning(const QString& message);
    void logError(const QString& message);
    void logDebug(const QString& message);
    
    void clear();
    void setMaxLines(int maxLines);
    int maxLines() const { return m_maxLines; }
    QTextEdit* textEdit() const { return m_textEdit; }
    QString toPlainText() const;

signals:
    void messageLogged(const QString& message, LogLevel level);

private slots:
    void onClearClicked();
    void onLevelFilterChanged(int index);

private:
    void setupUI();
    void addMessage(const QString& message, LogLevel level);
    QString getLevelString(LogLevel level) const;
    QColor getLevelColor(LogLevel level) const;
    void trimMessages();
    
    QVBoxLayout* m_layout;
    QHBoxLayout* m_toolbarLayout;
    QTextEdit* m_textEdit;
    QPushButton* m_clearButton;
    QComboBox* m_levelFilter;
    
    int m_maxLines;
    LogLevel m_currentFilterLevel;
};
