#include "stdafx.h"
#include "MarkdownRenderer.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QMap>
#include <QtCore/QList>

// Flowcharts written in Mermaid, as a row or a column of boxes: enough for the diagrams of the guides.

namespace {

struct Flowchart
{
    struct Node { QString id, label; };
    struct Edge { int from, to; QString text; };

    bool isRow = false; // left to right, otherwise top to bottom
    QList<Node> nodes;
    QList<Edge> edges;

    QString textBetween(int from, int to) const
    {
        for (const Edge& e : edges) if (e.from == from && e.to == to) return e.text;
        return QString();
    }
};

class FlowchartReader
{
public:
    Flowchart read(const QStringList& lines);

private:
    static bool isHeader(const QString& line);
    void readLine(QString line);
    int readNode(const QString& token);

    Flowchart m_chart;
    QMap<QString, int> m_index; // of a node, by its id
};

bool FlowchartReader::isHeader(const QString& line)
{
    return line.startsWith("flowchart", Qt::CaseInsensitive) || line.startsWith("graph", Qt::CaseInsensitive);
}

/// The chart, or one without nodes if this is another kind of diagram.
Flowchart FlowchartReader::read(const QStringList& lines)
{
    bool hasHeader = false;
    for (const QString& line : lines) {
        const QString text = line.trimmed();
        if (text.isEmpty() || text.startsWith("%%")) continue; // a comment
        if (!hasHeader) {
            if (!isHeader(text)) break;
            hasHeader = true;
            m_chart.isRow = text.contains(" LR", Qt::CaseInsensitive);
        } else if (!isHeader(text)) {
            readLine(text);
        }
    }
    return m_chart;
}

/// One node, or several with arrows between them, such as A[First] -->|then| B.
void FlowchartReader::readLine(QString line)
{
    static const QRegularExpression textInArrow(R"(--\s*([^>]+?)\s*-->)");
    static const QRegularExpression arrow(R"((-->|==>|-\.->))");
    line.replace(textInArrow, "-->|\\1| ");

    int previous = -1;
    for (const QString& part : line.split(arrow)) {
        QString token = part.trimmed();
        QString text;
        const int end = token.startsWith('|') ? token.indexOf('|', 1) : -1;
        if (end != -1) {
            text = token.mid(1, end - 1).trimmed();
            token = token.mid(end + 1).trimmed();
        }
        const int node = readNode(token);
        if (previous != -1 && node != -1) m_chart.edges.append({previous, node, text});
        previous = node;
    }
}

/// The index of the node, which may be new. Its label is in brackets, and only needed once.
int FlowchartReader::readNode(const QString& token)
{
    if (token.isEmpty()) return -1;
    static const QRegularExpression shapes[] = {
        QRegularExpression(R"re(^([A-Za-z0-9_]+)\s*\["?(.*?)"?\]$)re"),
        QRegularExpression(R"re(^([A-Za-z0-9_]+)\s*\("?(.*?)"?\)$)re"),
        QRegularExpression(R"re(^([A-Za-z0-9_]+)\s*\{"?(.*?)"?\}$)re"),
    };
    QString id = token, label = token;
    for (const QRegularExpression& shape : shapes) {
        const auto match = shape.match(token);
        if (!match.hasMatch()) continue;
        id = match.captured(1).trimmed();
        label = match.captured(2).trimmed();
        break;
    }

    if (m_index.contains(id)) {
        Flowchart::Node& known = m_chart.nodes[m_index[id]];
        if (known.label == id) known.label = label;
        return m_index[id];
    }
    m_index[id] = m_chart.nodes.size();
    m_chart.nodes.append({id, label});
    return m_index[id];
}

QString boxHtml(const QString& label, bool isRow, const ThemeColors& theme)
{
    return QString(
        "<table style=\"background-color: %1; border: 1px solid %2; border-left: 4px solid %3; border-collapse: collapse;\">\n"
        "  <tr><td style=\"padding: %4; font-weight: bold; color: %5; font-size: %6; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; background-color: %1;\">%7</td></tr>\n"
        "</table>\n"
    ).arg(theme.surfaceVariantBg.name(), theme.borderColor.name(), theme.primaryAccent.name(), isRow ? "8px 16px" : "8px 18px",
          theme.textPrimary.name(), isRow ? "12px" : "12.5px", label.toHtmlEscaped());
}

QString rowHtml(const Flowchart& chart, const ThemeColors& theme)
{
    const QString arrow = QString("    <td align=\"center\" style=\"vertical-align: middle; padding: 0 8px; color: %1; font-size: 14px; font-weight: bold;\">&#9654;</td>\n")
                              .arg(theme.primaryAccent.name());
    QStringList cells;
    for (const Flowchart::Node& node : chart.nodes) {
        cells << "    <td align=\"center\" style=\"vertical-align: middle;\">\n" + boxHtml(node.label, true, theme) + "    </td>\n";
    }
    return "  <tr>\n" + cells.join(arrow) + "  </tr>\n";
}

QString columnHtml(const Flowchart& chart, const ThemeColors& theme)
{
    const QString arrow = QString("  <tr><td align=\"center\" style=\"padding: 2px 0 4px 0; color: %1; font-size: 14px; font-weight: bold; line-height: 1;\">&#9660;</td></tr>\n")
                              .arg(theme.primaryAccent.name());
    QString html;
    for (int i = 0; i < chart.nodes.size(); ++i) {
        if (i > 0) {
            const QString text = chart.textBetween(i - 1, i);
            if (!text.isEmpty()) {
                html += QString("  <tr><td align=\"center\" style=\"padding: 2px 0;\"><span style=\"font-size: 11px; color: %1; font-style: italic;\">%2</span></td></tr>\n")
                            .arg(theme.textSecondary.name(), text.toHtmlEscaped());
            }
            html += arrow;
        }
        html += "  <tr><td align=\"center\">\n" + boxHtml(chart.nodes[i].label, false, theme) + "  </td></tr>\n";
    }
    return html;
}

} // namespace

QString MarkdownRenderer::renderMermaidDiagram(const QStringList& mLines, const ThemeColors& theme)
{
    const Flowchart chart = FlowchartReader().read(mLines);
    if (chart.nodes.isEmpty()) return QString();
    return "<table align=\"center\" style=\"margin: 18px auto; border-collapse: separate; border-spacing: 0;\">\n"
           + (chart.isRow ? rowHtml(chart, theme) : columnHtml(chart, theme)) + "</table>\n";
}
