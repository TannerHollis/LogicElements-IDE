#include "stdafx.h"
#include "CodeBlockHighlighter.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QRegularExpression>

CodeBlockHighlighter::CodeBlockHighlighter(QTextDocument* parent, bool isDark)
    : QSyntaxHighlighter(parent)
    , m_isDark(isDark)
    , m_theme(ThemeManager::instance()->currentTheme())
{
    setupRules();
}

void CodeBlockHighlighter::setDarkMode(bool isDark)
{
    if (m_isDark != isDark) {
        m_isDark = isDark;
        setupRules();
        setScopedVariables(m_scopedVars);
    }
}

void CodeBlockHighlighter::applyTheme(const ThemeColors& theme)
{
    m_theme = theme;
    m_isDark = theme.isDark;
    setupRules();
    setScopedVariables(m_scopedVars);
}

void CodeBlockHighlighter::setupRules()
{
    m_highlightingRules.clear();
    HighlightingRule rule;

    QColor keywordCol;
    QColor funcCol;
    QColor numCol;
    QColor commentCol;

    if (m_theme.id == "matrix") {
        keywordCol = QColor("#33FF85"); // vibrant matrix neon green
        funcCol = QColor("#A3FFA3");    // light phosphor green
        numCol = QColor("#00FF66");     // matrix green
        commentCol = m_theme.textSecondary.isValid() ? m_theme.textSecondary : QColor("#76A576");
    } else if (m_theme.id == "cyberpunk") {
        keywordCol = QColor("#FF007F"); // neon magenta
        funcCol = QColor("#00F0FF");    // neon cyan
        numCol = QColor("#FFE600");     // cyber yellow
        commentCol = m_theme.textSecondary.isValid() ? m_theme.textSecondary : QColor("#795290");
    } else if (m_theme.id == "nordic_frost") {
        keywordCol = QColor("#81A1C1"); // frost blue
        funcCol = QColor("#88C0D0");    // glacial cyan
        numCol = QColor("#B48EAD");     // frost purple
        commentCol = m_theme.textSecondary.isValid() ? m_theme.textSecondary : QColor("#616E88");
    } else if (m_isDark) {
        keywordCol = m_theme.primaryAccent.isValid() ? m_theme.primaryAccent : QColor(100, 181, 246);
        funcCol = m_theme.wireActive.isValid() ? m_theme.wireActive : QColor(255, 213, 79);
        numCol = m_theme.pinFloat.isValid() ? m_theme.pinFloat : QColor(255, 183, 77);
        commentCol = m_theme.textSecondary.isValid() ? m_theme.textSecondary : QColor(129, 199, 132);
    } else {
        keywordCol = m_theme.primaryAccent.isValid() ? m_theme.primaryAccent.darker(115) : QColor(25, 118, 210);
        funcCol = m_theme.wireActive.isValid() ? m_theme.wireActive.darker(130) : QColor(230, 81, 0);
        numCol = m_theme.pinFloat.isValid() ? m_theme.pinFloat.darker(120) : QColor(191, 54, 12);
        commentCol = m_theme.textSecondary.isValid() ? m_theme.textSecondary : QColor(46, 125, 50);
    }

    // Keywords
    QTextCharFormat keywordFormat;
    keywordFormat.setForeground(keywordCol);
    keywordFormat.setFontWeight(QFont::Bold);
    const QStringList keywordPatterns = {
        QStringLiteral("\\bbool\\b"), QStringLiteral("\\bint\\b"), QStringLiteral("\\bfloat\\b"),
        QStringLiteral("\\bcomplex\\b"), QStringLiteral("\\bwire\\b"), QStringLiteral("\\breg\\b"), QStringLiteral("\\bif\\b"), QStringLiteral("\\belse\\b"),
        QStringLiteral("\\bfor\\b"), QStringLiteral("\\bstatic\\b"), QStringLiteral("\\btrue\\b"),
        QStringLiteral("\\bfalse\\b"), QStringLiteral("\\breturn\\b"), QStringLiteral("\\bvoid\\b")
    };
    for (const QString& pattern : keywordPatterns) {
        rule.pattern = QRegularExpression(pattern);
        rule.format = keywordFormat;
        m_highlightingRules.append(rule);
    }

    // Built-in Math and DSP Functions
    QTextCharFormat funcFormat;
    funcFormat.setForeground(funcCol);
    funcFormat.setFontWeight(QFont::Bold);
    const QStringList funcPatterns = {
        QStringLiteral("\\bsin\\b"), QStringLiteral("\\bcos\\b"), QStringLiteral("\\btan\\b"),
        QStringLiteral("\\basin\\b"), QStringLiteral("\\bacos\\b"), QStringLiteral("\\batan\\b"),
        QStringLiteral("\\batan2\\b"), QStringLiteral("\\bexp\\b"), QStringLiteral("\\blog\\b"),
        QStringLiteral("\\bln\\b"), QStringLiteral("\\blog10\\b"), QStringLiteral("\\bpow\\b"),
        QStringLiteral("\\bsqrt\\b"), QStringLiteral("\\bclamp\\b"), QStringLiteral("\\bmin\\b"),
        QStringLiteral("\\bmax\\b"), QStringLiteral("\\babs\\b"),
        QStringLiteral("\\bpolar2complex\\b"), QStringLiteral("\\brect2complex\\b"),
        QStringLiteral("\\bpolar2rect\\b"), QStringLiteral("\\brect2polar\\b")
    };
    for (const QString& pattern : funcPatterns) {
        rule.pattern = QRegularExpression(pattern);
        rule.format = funcFormat;
        m_highlightingRules.append(rule);
    }

    // Complex Phasor Member Access (.real, .imag)
    QTextCharFormat memberFormat;
    memberFormat.setForeground(funcCol);
    memberFormat.setFontItalic(true);
    rule.pattern = QRegularExpression(QStringLiteral("\\.(real|imag|re|im|r|i|mag|magnitude|angle|ang)\\b"));
    rule.format = memberFormat;
    m_highlightingRules.append(rule);

    // Numbers (integers and floats)
    QTextCharFormat numberFormat;
    numberFormat.setForeground(numCol);
    rule.pattern = QRegularExpression(QStringLiteral("\\b[0-9]+(\\.[0-9]+)?(f|F)?\\b"));
    rule.format = numberFormat;
    m_highlightingRules.append(rule);

    // Comments
    m_commentFormat.setForeground(commentCol);
    m_commentFormat.setFontItalic(true);
}

void CodeBlockHighlighter::setScopedVariables(const QStringList& varNames)
{
    m_scopedVars = varNames;
    m_variableRules.clear();
    QTextCharFormat varFormat;

    QColor varCol;
    if (m_theme.id == "matrix") {
        varCol = QColor("#D0F5D0");
    } else if (m_theme.id == "cyberpunk") {
        varCol = QColor("#00FFA3");
    } else if (m_theme.id == "nordic_frost") {
        varCol = QColor("#A3BE8C");
    } else if (m_isDark) {
        varCol = m_theme.pinComplex.isValid() ? m_theme.pinComplex : QColor(179, 136, 255);
    } else {
        varCol = m_theme.pinComplex.isValid() ? m_theme.pinComplex.darker(120) : QColor(106, 27, 154);
    }

    varFormat.setForeground(varCol);
    varFormat.setFontWeight(QFont::Bold);

    for (const QString& v : varNames) {
        if (v.trimmed().isEmpty()) continue;
        HighlightingRule rule;
        rule.pattern = QRegularExpression(QString("\\b%1\\b").arg(QRegularExpression::escape(v.trimmed())));
        rule.format = varFormat;
        m_variableRules.append(rule);
    }
    rehighlight();
}

void CodeBlockHighlighter::highlightBlock(const QString& text)
{
    for (const HighlightingRule& rule : m_highlightingRules) {
        QRegularExpressionMatchIterator matchIterator = rule.pattern.globalMatch(text);
        while (matchIterator.hasNext()) {
            QRegularExpressionMatch match = matchIterator.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    for (const HighlightingRule& rule : m_variableRules) {
        QRegularExpressionMatchIterator matchIterator = rule.pattern.globalMatch(text);
        while (matchIterator.hasNext()) {
            QRegularExpressionMatch match = matchIterator.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    QRegularExpression commentRegex(QStringLiteral("//[^\n]*"));
    QRegularExpressionMatchIterator commentIterator = commentRegex.globalMatch(text);
    while (commentIterator.hasNext()) {
        QRegularExpressionMatch match = commentIterator.next();
        setFormat(match.capturedStart(), match.capturedLength(), m_commentFormat);
    }
}
