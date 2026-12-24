#include "stdafx.h"
#include "MarkdownRenderer.h"
#include "HelpManager.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QRegularExpression>

// Note: renderRichTooltip and renderElementHtml are implemented in MarkdownRenderer_Doc.cpp.

QString MarkdownRenderer::processInline(QString text, const ThemeColors& theme)
{
    // 1. Math symbols
    text.replace("$\\rightarrow$", "&rarr;");
    text.replace("$\\leftarrow$", "&larr;");
    text.replace("$\\leftrightarrow$", "&harr;");
    text.replace("$\\approx$", "&asymp;");
    text.replace("$\\le$", "&le;");
    text.replace("$\\leq$", "&le;");
    text.replace("$\\ge$", "&ge;");
    text.replace("$\\geq$", "&ge;");
    text.replace("$\\ne$", "&ne;");
    text.replace("$\\neq$", "&ne;");
    text.replace("$\\times$", "&times;");
    text.replace("$\\pm$", "&plusmn;");
    text.replace("$\\Delta$", "&Delta;");
    text.replace("$\\mu$", "&mu;");
    text.replace("$\\Omega$", "&Omega;");
    text.replace("$\\pi$", "&pi;");
    text.replace("$\\dots$", "&hellip;");
    text.replace("\\rightarrow", "&rarr;");
    text.replace("\\leftarrow", "&larr;");
    text.replace("\\approx", "&asymp;");
    text.replace("\\le", "&le;");
    text.replace("\\ge", "&ge;");
    text.replace("\\times", "&times;");
    text.replace("\\pm", "&plusmn;");
    text.replace("\\Delta", "&Delta;");
    text.replace("\\Omega", "&Omega;");
    text.replace("\\pi", "&pi;");

    // KaTeX inline math $...$
    static const QRegularExpression inlineMathRe(R"(\$([^\$]+)\$)");
    text.replace(inlineMathRe, QString(R"(<i style="font-family: Georgia, serif; color: %1;">\1</i>)").arg(theme.info().name()));

    // Inline code `...`
    static const QRegularExpression inlineCodeRe(R"(`([^`]+)`)");
    QString codeHtml = QString(R"(<code style="background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 1px 5px; font-family: Consolas, monospace; font-size: 11.5px;">\1</code>)")
        .arg(theme.surfaceVariantBg.name(), theme.wireActive.name(), theme.borderColor.name());
    text.replace(inlineCodeRe, codeHtml);

    // Images: ![alt](url)
    static const QRegularExpression imgRe(R"(!\[([^\]]*)\]\(([^)]+)\))");
    text.replace(imgRe, R"(<div style="text-align: center; margin: 12px 0;"><img src="\2" alt="\1" width="640"/></div>)");

    // Markdown Links: [text](target)
    static const QRegularExpression linkRe(R"(\[([^\]]+)\]\(([^)]+)\))");
    QString linkHtml = QString(R"(<a href="\2" style="color: %1; text-decoration: none; font-weight: 600;">\1</a>)").arg(theme.primaryAccent.name());
    text.replace(linkRe, linkHtml);

    // Bold: **text**
    static const QRegularExpression boldRe(R"(\*\*([^*]+)\*\*)");
    text.replace(boldRe, QString(R"(<strong style="color: %1; font-weight: bold;">\1</strong>)").arg(theme.textPrimary.name()));

    // Italic: *text*
    static const QRegularExpression italicRe(R"(\*([^*]+)\*)");
    text.replace(italicRe, R"(<i>\1</i>)");

    return text;
}

QStringList MarkdownRenderer::makeSlugs(const QString& text)
{
    QString s = text.trimmed().toLower();
    QString res;
    for (QChar c : s) {
        if (c.isLetterOrNumber()) {
            res.append(c);
        } else if (c == ' ' || c == '-' || c == '_') {
            res.append('-');
        }
    }
    while (res.startsWith('-')) res.remove(0, 1);
    while (res.endsWith('-')) res.chop(1);

    QStringList list;
    if (!res.isEmpty()) {
        list.append(res);
        QString singleH = res;
        static const QRegularExpression multiHyphenRe("-+");
        singleH.replace(multiHyphenRe, "-");
        if (!list.contains(singleH)) list.append(singleH);

        QString noNum = singleH;
        static const QRegularExpression leadNumRe(R"(^[\d\-]+)");
        noNum.remove(leadNumRe);
        while (noNum.startsWith('-')) noNum.remove(0, 1);
        if (!noNum.isEmpty() && !list.contains(noNum)) list.append(noNum);
    }
    return list;
}

namespace {

struct Alert
{
    QString type; // as in the text, for example "NOTE"
    QString title;
    Tone tone;
};

const Alert& alertOf(const QString& type)
{
    static const Alert alerts[] = {
        {"NOTE", "Note", Tone::Info},
        {"TIP", "Tip", Tone::Success},
        {"IMPORTANT", "Important", Tone::Special},
        {"WARNING", "Warning", Tone::Warning},
        {"CAUTION", "Caution", Tone::Error},
    };
    for (const Alert& alert : alerts) if (alert.type == type) return alert;
    return alerts[0];
}

bool isRule(const QString& line) { return line == "---" || line == "***" || line == "___"; }

} // namespace

/// Turns Markdown into HTML line by line. A block of several lines, such as a table, is collected and written at its end.
class MarkdownRenderer::HtmlWriter
{
public:
    explicit HtmlWriter(const ThemeColors& theme) : m_theme(theme) {}

    QString write(const QString& markdown);

private:
    QString inlined(const QString& text) const { return processInline(text, m_theme); }

    void writeHead();
    void writeLine(const QString& line, const QString& next, int number);
    // Each writes the line and returns true if the line is one of its kind
    bool writeCode(const QString& line, const QString& trimmed);
    bool writeAlert(const QString& trimmed);
    bool writeTable(const QString& trimmed, const QString& next);
    bool writeHeading(const QString& trimmed, int number);
    bool writeListItem(const QString& trimmed);

    void endCode();
    void endAlert();
    void endTable();
    void endList();
    void endBlocks();

    void writeTableRow(const QStringList& cells, int row);

    const ThemeColors& m_theme;
    QString m_out;

    bool m_inCode = false;
    QString m_codeLanguage;
    QStringList m_codeLines;

    bool m_inAlert = false;
    QString m_alertType;
    QStringList m_alertLines;

    QStringList m_tableLines; // empty outside a table

    QString m_list;           // "ul" or "ol", empty outside a list
};

QString MarkdownRenderer::toRichHtml(const QString& markdown, const ThemeColors& theme)
{
    return HtmlWriter(theme).write(markdown);
}

QString MarkdownRenderer::HtmlWriter::write(const QString& markdown)
{
    writeHead();
    const QStringList lines = markdown.split('\n');
    for (int i = 0; i < lines.size(); ++i) writeLine(lines[i], lines.value(i + 1), i);
    endBlocks();
    if (m_inCode) endCode(); // the closing fence is missing
    m_out += "</body></html>";
    return m_out;
}

void MarkdownRenderer::HtmlWriter::writeHead()
{
    m_out += "<!DOCTYPE html><html><head><meta charset=\"utf-8\"/>";
    m_out += QString(
        "<style>"
        "body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif; font-size: 13.5px; line-height: 1.65; color: %1; background-color: %2; margin: 0; padding: 14px 20px; }"
        "p { margin: 0 0 10px 0; }"
        "a { color: %3; text-decoration: none; font-weight: 600; }"
        "a:hover { text-decoration: underline; }"
        "hr { border: none; border-top: 1px solid %4; margin: 22px 0; }"
        "ul, ol { margin: 6px 0 12px 0; padding-left: 24px; line-height: 1.6; }"
        "li { margin-bottom: 4px; }"
        "code { font-family: Consolas, 'Courier New', monospace; }"
        "pre { font-family: Consolas, 'Courier New', monospace; }"
        "</style></head><body>\n"
    ).arg(m_theme.textPrimary.name(), m_theme.surfaceBg.name(), m_theme.primaryAccent.name(), m_theme.borderColor.name());
}

void MarkdownRenderer::HtmlWriter::writeLine(const QString& line, const QString& next, int number)
{
    const QString trimmed = line.trimmed();
    if (writeCode(line, trimmed) || writeAlert(trimmed) || writeTable(trimmed, next)) return;

    if (isRule(trimmed)) {
        endList();
        m_out += QString("<hr style=\"border: none; border-top: 1px solid %1; margin: 22px 0;\"/>\n").arg(m_theme.borderColor.name());
        return;
    }
    if (writeHeading(trimmed, number) || writeListItem(trimmed)) return;

    endList();
    if (trimmed.startsWith('>')) {
        m_out += QString("<blockquote style=\"border-left: 3px solid %1; margin: 10px 0; padding: 4px 14px; color: %2; font-style: italic;\">%3</blockquote>\n")
            .arg(m_theme.primaryAccent.name(), m_theme.textSecondary.name(), inlined(trimmed.mid(1).trimmed()));
    } else if (!trimmed.isEmpty()) {
        m_out += QString("<p style=\"margin: 0 0 10px 0; line-height: 1.6;\">%1</p>\n").arg(inlined(trimmed));
    }
}

bool MarkdownRenderer::HtmlWriter::writeCode(const QString& line, const QString& trimmed)
{
    if (trimmed.startsWith("```")) {
        endBlocks();
        if (m_inCode) {
            endCode();
        } else {
            m_inCode = true;
            m_codeLanguage = trimmed.mid(3).trimmed().toLower();
        }
        return true;
    }
    if (m_inCode) m_codeLines.append(line);
    return m_inCode;
}

void MarkdownRenderer::HtmlWriter::endCode()
{
    QString html;
    if (m_codeLanguage == "mermaid") html = renderMermaidDiagram(m_codeLines, m_theme);
    if (html.isEmpty()) {
        QString code = m_codeLines.join('\n');
        code.replace('&', "&amp;");
        code.replace('<', "&lt;");
        code.replace('>', "&gt;");
        html = QString(
            "<table width=\"100%\" style=\"background-color: %1; border: 1px solid %2; border-collapse: collapse; margin: 12px 0;\">\n"
            "  <tr><td style=\"background-color: %1; padding: 10px 14px;\">\n"
            "    <pre style=\"margin: 0; font-family: Consolas, monospace; font-size: 12px; color: %3; line-height: 1.45; white-space: pre-wrap;\">%4</pre>\n"
            "  </td></tr>\n"
            "</table>\n"
        ).arg(m_theme.windowBg.name(), m_theme.borderColor.name(), m_theme.textPrimary.name(), code);
    }
    m_out += html;
    m_inCode = false;
    m_codeLines.clear();
}

bool MarkdownRenderer::HtmlWriter::writeAlert(const QString& trimmed)
{
    static const QRegularExpression header(R"(^>\s*\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\])");
    const auto match = header.match(trimmed);
    if (match.hasMatch()) {
        endBlocks();
        m_inAlert = true;
        m_alertType = match.captured(1);
        return true;
    }
    if (m_inAlert && trimmed.startsWith('>')) {
        const QString text = trimmed.mid(1).trimmed();
        if (!text.isEmpty()) m_alertLines.append(inlined(text));
        return true;
    }
    endAlert();
    return false;
}

void MarkdownRenderer::HtmlWriter::endAlert()
{
    if (!m_inAlert) return;
    const Alert& alert = alertOf(m_alertType);
    m_out += QString(
        "<div style=\"background-color: %1; border-left: 4px solid %2; border-radius: 4px; padding: 10px 14px; margin: 14px 0;\">\n"
        "  <div style=\"color: %2; font-weight: bold; font-size: 12.5px; margin-bottom: 4px;\">%3</div>\n"
        "  <div style=\"color: %4; font-size: 12.5px; line-height: 1.55;\">%5</div>\n"
        "</div>\n"
    ).arg(m_theme.tint(alert.tone).name(), m_theme.ink(alert.tone).name(), alert.title, m_theme.textPrimary.name(), m_alertLines.join("<br/>"));
    m_inAlert = false;
    m_alertLines.clear();
}

bool MarkdownRenderer::HtmlWriter::writeTable(const QString& trimmed, const QString& next)
{
    if (trimmed.contains('|') && (trimmed.startsWith('|') || next.contains("---"))) {
        endList();
        m_tableLines.append(trimmed);
        return true;
    }
    endTable();
    return false;
}

void MarkdownRenderer::HtmlWriter::endTable()
{
    if (m_tableLines.isEmpty()) return;
    m_out += QString("<table style=\"width: 100%; border-collapse: collapse; margin: 14px 0; font-size: 12px; border: 1px solid %1;\">\n").arg(m_theme.borderColor.name());
    for (int row = 0; row < m_tableLines.size(); ++row) {
        QString line = m_tableLines[row];
        if (line.startsWith('|')) line.remove(0, 1);
        if (line.endsWith('|')) line.chop(1);
        const QStringList cells = line.split('|');
        if (row == 1 && cells[0].contains('-')) continue; // the line under the head, such as |:---|:---|
        writeTableRow(cells, row);
    }
    m_out += "</tbody></table>\n";
    m_tableLines.clear();
}

void MarkdownRenderer::HtmlWriter::writeTableRow(const QStringList& cells, int row)
{
    const bool isHead = row == 0;
    const QString cellHtml = isHead ? "    <th style=\"padding: 8px 10px; border: 1px solid %1; color: %2; text-align: left;\">%3</th>\n"
                                    : "    <td style=\"padding: 6px 10px; border: 1px solid %1; color: %2;\">%3</td>\n";
    const QColor ground = isHead ? m_theme.surfaceVariantBg : row % 2 == 1 ? m_theme.windowBg : m_theme.surfaceBg;
    m_out += QString(isHead ? "  <thead><tr style=\"background-color: %1;\">\n" : "  <tr style=\"background-color: %1;\">\n").arg(ground.name());
    for (const QString& cell : cells) m_out += cellHtml.arg(m_theme.borderColor.name(), m_theme.textPrimary.name(), inlined(cell.trimmed()));
    m_out += isHead ? "  </tr></thead><tbody>\n" : "  </tr>\n";
}

bool MarkdownRenderer::HtmlWriter::writeHeading(const QString& trimmed, int number)
{
    static const QRegularExpression heading(R"(^(#{1,6})\s+(.*)$)");
    const auto match = heading.match(trimmed);
    if (!match.hasMatch()) return false;
    endList();

    const QString title = match.captured(2).trimmed();
    const QStringList slugs = makeSlugs(title);
    // An anchor for each way to write the heading in a link
    for (const QString& slug : slugs) m_out += QString("<a name=\"%1\" id=\"%1\"></a>").arg(slug);

    const QString rule = QString(" border-bottom: 1px solid %1;").arg(m_theme.borderColor.name());
    const QString text = m_theme.textPrimary.name();
    QString color = text, look; // the look has the place of the color in it
    const int level = qMin(int(match.captured(1).length()), 4);
    switch (level) {
    case 1: look = "font-size: 20px; font-weight: bold; color: %1; margin: 24px 0 10px 0; padding-bottom: 6px;" + rule; break;
    case 2: look = "font-size: 16px; font-weight: bold; color: %1; margin: 20px 0 8px 0; padding-bottom: 4px;" + rule; break;
    case 3: look = "font-size: 14px; font-weight: bold; color: %1; margin: 16px 0 6px 0;"; color = m_theme.primaryAccent.name(); break;
    default: look = "font-size: 13px; font-weight: bold; color: %1; margin: 12px 0 4px 0;"; break;
    }
    m_out += QString("<h%1 id=\"%2\" style=\"%3\">%4</h%1>\n")
        .arg(QString::number(level), slugs.value(0, QString("h_%1").arg(number)), look.arg(color), inlined(title));
    return true;
}

bool MarkdownRenderer::HtmlWriter::writeListItem(const QString& trimmed)
{
    static const QRegularExpression bullet(R"(^[\*\-]\s+(.*)$)");
    static const QRegularExpression numbered(R"(^\d+\.\s+(.*)$)");
    QString list = "ul";
    auto match = bullet.match(trimmed);
    if (!match.hasMatch()) {
        list = "ol";
        match = numbered.match(trimmed);
        if (!match.hasMatch()) return false;
    }
    if (m_list != list) {
        endList();
        m_list = list;
        m_out += QString("<%1 style=\"margin: 6px 0 12px 0; padding-left: 24px; line-height: 1.6; color: %2;\">\n").arg(list, m_theme.textPrimary.name());
    }
    m_out += QString("  <li style=\"margin-bottom: 4px;\">%1</li>\n").arg(inlined(match.captured(1)));
    return true;
}

void MarkdownRenderer::HtmlWriter::endList()
{
    if (m_list.isEmpty()) return;
    m_out += QString("</%1>\n").arg(m_list);
    m_list.clear();
}

void MarkdownRenderer::HtmlWriter::endBlocks()
{
    endList();
    endTable();
    endAlert();
}
