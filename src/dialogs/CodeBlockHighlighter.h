#pragma once

#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextCharFormat>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include "../styles/ThemeManager.h"

/// The colors of code, which go with a theme.
struct CodeColors
{
    QColor keyword;
    QColor type;
    QColor function;
    QColor number;
    QColor comment;
    QColor port;
    QColor variable;
    QColor bracket; // behind a pair of brackets
    QColor currentLine;

    static CodeColors of(const ThemeColors& theme);
};

/**
 * @class CodeBlockHighlighter
 * @brief Real-time syntax highlighter for custom HDL / C control algorithm code blocks.
 *
 * Colors keywords, types, functions, members of complex numbers, literals, comments (also over several lines), the ports of
 * the block, and the project and circuit variables in scope. The words come from HdlLanguage, like those of completion.
 */
class CodeBlockHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit CodeBlockHighlighter(QTextDocument* parent = nullptr, bool isDark = true);
    ~CodeBlockHighlighter() override = default;

    void setScopedVariables(const QStringList& varNames);
    void setPorts(const QStringList& portNames);
    void setDarkMode(bool isDark);
    void applyTheme(const ThemeColors& theme);

    const QStringList& scopedVariables() const { return m_scopedVars; }
    bool isDarkMode() const { return m_isDark; }
    const ThemeColors& currentTheme() const { return m_theme; }

protected:
    void highlightBlock(const QString& text) override;

private:
    void updateColors();

    bool m_isDark{true};
    ThemeColors m_theme;
    CodeColors m_colors;
    QStringList m_scopedVars;
    QSet<QString> m_variables;
    QSet<QString> m_ports;
};

using HdlBlockHighlighter = CodeBlockHighlighter;
