#include "stdafx.h"
#include "CodeBlockHighlighter.h"
#include "HdlLanguage.h"

namespace {

constexpr int kInComment = 1; // the state of a line that ends inside /* */

} // namespace

CodeBlockHighlighter::CodeBlockHighlighter(QTextDocument* parent, bool isDark)
    : QSyntaxHighlighter(parent)
    , m_isDark(isDark)
    , m_theme(ThemeManager::instance()->currentTheme())
{
    updateColors();
}

void CodeBlockHighlighter::updateColors()
{
    ThemeColors theme = m_theme;
    theme.isDark = m_isDark;
    m_colors = CodeColors::of(theme);
}

void CodeBlockHighlighter::setDarkMode(bool isDark)
{
    if (m_isDark == isDark) return;
    m_isDark = isDark;
    updateColors();
    rehighlight();
}

void CodeBlockHighlighter::applyTheme(const ThemeColors& theme)
{
    m_theme = theme;
    m_isDark = theme.isDark;
    updateColors();
    rehighlight();
}

void CodeBlockHighlighter::setScopedVariables(const QStringList& varNames)
{
    m_scopedVars = varNames;
    m_variables = QSet<QString>(varNames.begin(), varNames.end());
    rehighlight();
}

void CodeBlockHighlighter::setPorts(const QStringList& portNames)
{
    const QSet<QString> ports(portNames.begin(), portNames.end());
    if (ports == m_ports) return;
    m_ports = ports;
    rehighlight();
}

void CodeBlockHighlighter::highlightBlock(const QString& text)
{
    const auto paint = [this](int from, int to, const QColor& color, bool italic = false) {
        QTextCharFormat format;
        format.setForeground(color);
        format.setFontItalic(italic);
        setFormat(from, to - from, format);
    };

    setCurrentBlockState(0);
    int offset = 0;
    if (previousBlockState() == kInComment) {
        const int end = static_cast<int>(text.indexOf("*/"));
        offset = end < 0 ? static_cast<int>(text.size()) : end + 2;
        paint(0, offset, m_colors.comment, true);
        if (end < 0) {
            setCurrentBlockState(kInComment);
            return;
        }
    }

    const QVector<Hdl::Token> tokens = Hdl::tokenize(text.mid(offset));
    for (int i = 0; i < tokens.size(); ++i) {
        const Hdl::Token& t = tokens[i];
        const int from = offset + t.from;
        const int to = offset + t.to;
        if (t.isComment()) {
            paint(from, to, m_colors.comment, true);
            if (!t.complete) setCurrentBlockState(kInComment);
        } else if (t.kind == Hdl::TokenKind::Number) {
            paint(from, to, m_colors.number);
        } else if (t.kind == Hdl::TokenKind::Word) {
            const bool called = i + 1 < tokens.size() && tokens[i + 1].is("(");
            if (i > 0 && tokens[i - 1].is(".")) paint(from, to, m_colors.function, true);
            else if (Hdl::keywords().contains(t.text)) paint(from, to, m_colors.keyword);
            else if (called) paint(from, to, m_colors.function);
            else if (Hdl::typeNames().contains(t.text)) paint(from, to, m_colors.type);
            else if (m_ports.contains(t.text)) paint(from, to, m_colors.port);
            else if (m_variables.contains(t.text)) paint(from, to, m_colors.variable);
        }
    }
}
