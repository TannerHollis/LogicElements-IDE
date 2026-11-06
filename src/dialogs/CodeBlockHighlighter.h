#pragma once

#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextCharFormat>
#include <QtCore/QRegularExpression>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include "../styles/ThemeManager.h"

/**
 * @class CodeBlockHighlighter
 * @brief Real-time syntax highlighter for custom HDL / C control algorithm code blocks.
 *
 * Highlights keywords, built-in math/DSP functions, complex phasor accessors,
 * literals, comments, and dynamically bound in-scope project/circuit variables.
 */
class CodeBlockHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit CodeBlockHighlighter(QTextDocument* parent = nullptr, bool isDark = true);
    ~CodeBlockHighlighter() override = default;

    void setScopedVariables(const QStringList& varNames);
    void setDarkMode(bool isDark);
    void applyTheme(const ThemeColors& theme);

    const QStringList& scopedVariables() const { return m_scopedVars; }
    bool isDarkMode() const { return m_isDark; }
    const ThemeColors& currentTheme() const { return m_theme; }

protected:
    void highlightBlock(const QString& text) override;

private:
    void setupRules();

    bool m_isDark{true};
    ThemeColors m_theme;
    QStringList m_scopedVars;
    struct HighlightingRule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<HighlightingRule> m_highlightingRules;
    QVector<HighlightingRule> m_variableRules;
    QTextCharFormat m_commentFormat;
};

using HdlBlockHighlighter = CodeBlockHighlighter;
