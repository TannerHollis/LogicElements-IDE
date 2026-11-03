#include "stdafx.h"
#include "MarkdownRenderer.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QMap>
#include <QtCore/QList>

// ============================================================================
// Mermaid Flowchart & Graph Diagram Rendering
// ============================================================================

QString MarkdownRenderer::renderMermaidDiagram(const QStringList& mLines, const ThemeColors& theme)
{
    QString firstNonEmpty;
    for (const QString& l : mLines) {
        QString tr = l.trimmed();
        if (!tr.isEmpty() && !tr.startsWith("%%")) {
            firstNonEmpty = tr;
            break;
        }
    }
    if (!firstNonEmpty.startsWith("flowchart", Qt::CaseInsensitive) &&
        !firstNonEmpty.startsWith("graph", Qt::CaseInsensitive)) {
        return QString();
    }

    bool isHorizontal = firstNonEmpty.contains(" LR", Qt::CaseInsensitive);

    struct MermaidNode {
        QString id;
        QString label;
    };
    QList<MermaidNode> nodes;
    QMap<QString, int> idToIdx;

    struct MermaidEdge {
        int fromIdx;
        int toIdx;
        QString text;
    };
    QList<MermaidEdge> edges;

    auto parseNodeToken = [&](QString token) -> int {
        token = token.trimmed();
        if (token.isEmpty()) return -1;

        QString id = token;
        QString label = id;

        static const QRegularExpression bracketRe(R"re(^([A-Za-z0-9_]+)\s*\["?(.*?)"?\]$)re");
        static const QRegularExpression parenRe(R"re(^([A-Za-z0-9_]+)\s*\("?(.*?)"?\)$)re");
        static const QRegularExpression braceRe(R"re(^([A-Za-z0-9_]+)\s*\{"?(.*?)"?\}$)re");

        auto mB = bracketRe.match(token);
        auto mP = parenRe.match(token);
        auto mBr = braceRe.match(token);

        if (mB.hasMatch()) {
            id = mB.captured(1).trimmed();
            label = mB.captured(2).trimmed();
        } else if (mP.hasMatch()) {
            id = mP.captured(1).trimmed();
            label = mP.captured(2).trimmed();
        } else if (mBr.hasMatch()) {
            id = mBr.captured(1).trimmed();
            label = mBr.captured(2).trimmed();
        }

        if (idToIdx.contains(id)) {
            int existingIdx = idToIdx[id];
            if (label != id && nodes[existingIdx].label == id) {
                nodes[existingIdx].label = label;
            }
            return existingIdx;
        }

        int newIdx = nodes.size();
        nodes.append({id, label});
        idToIdx[id] = newIdx;
        return newIdx;
    };

    static const QRegularExpression arrowRe(R"((-->|==>|-\.->))");

    for (const QString& line : mLines) {
        QString tr = line.trimmed();
        if (tr.isEmpty() || tr.startsWith("flowchart", Qt::CaseInsensitive) ||
            tr.startsWith("graph", Qt::CaseInsensitive) || tr.startsWith("%%")) {
            continue;
        }

        static const QRegularExpression textArrowRe(R"(--\s*([^>]+?)\s*-->)");
        tr.replace(textArrowRe, "-->|\\1| ");

        if (tr.contains("-->") || tr.contains("==>") || tr.contains("-.->")) {
            QStringList parts = tr.split(arrowRe);
            if (parts.size() >= 2) {
                int prevIdx = -1;
                for (int p = 0; p < parts.size(); ++p) {
                    QString seg = parts[p].trimmed();
                    QString edgeLabel;
                    if (seg.startsWith('|')) {
                        int endPipe = seg.indexOf('|', 1);
                        if (endPipe != -1) {
                            edgeLabel = seg.mid(1, endPipe - 1).trimmed();
                            seg = seg.mid(endPipe + 1).trimmed();
                        }
                    }
                    int curIdx = parseNodeToken(seg);
                    if (prevIdx != -1 && curIdx != -1) {
                        edges.append({prevIdx, curIdx, edgeLabel});
                    }
                    prevIdx = curIdx;
                }
            }
        } else {
            parseNodeToken(tr);
        }
    }

    if (nodes.isEmpty()) return QString();

    bool isDark = theme.isDark;
    QString nodeBg = theme.surfaceVariantBg.isValid() ? theme.surfaceVariantBg.name() : (isDark ? "#23232E" : "#F3F4F8");
    QString nodeBorder = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "#383848" : "#D1D5DB");
    QString accent = theme.primaryAccent.isValid() ? theme.primaryAccent.name() : (isDark ? "#38BDF8" : "#0284C7");
    QString textCol = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#FFFFFF" : "#111827");
    QString labelCol = theme.textSecondary.isValid() ? theme.textSecondary.name() : (isDark ? "#9CA3AF" : "#6B7280");

    QString diag;
    diag += "<table align=\"center\" style=\"margin: 18px auto; border-collapse: separate; border-spacing: 0;\">\n";

    if (!isHorizontal) {
        for (int i = 0; i < nodes.size(); ++i) {
            diag += "  <tr><td align=\"center\">\n";
            diag += QString(
                "    <table style=\"background-color: %1; border: 1px solid %2; border-left: 4px solid %3; border-collapse: collapse;\">\n"
                "      <tr><td style=\"padding: 8px 18px; font-weight: bold; color: %4; font-size: 12.5px; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; background-color: %1;\">%5</td></tr>\n"
                "    </table>\n"
            ).arg(nodeBg, nodeBorder, accent, textCol, nodes[i].label.toHtmlEscaped());
            diag += "  </td></tr>\n";

            if (i < nodes.size() - 1) {
                QString edgeDesc;
                for (const auto& e : edges) {
                    if (e.fromIdx == i && e.toIdx == i + 1) {
                        edgeDesc = e.text;
                        break;
                    }
                }
                if (!edgeDesc.isEmpty()) {
                    diag += QString(
                        "  <tr><td align=\"center\" style=\"padding: 2px 0;\"><span style=\"font-size: 11px; color: %1; font-style: italic;\">%2</span></td></tr>\n"
                    ).arg(labelCol, edgeDesc.toHtmlEscaped());
                }
                diag += QString(
                    "  <tr><td align=\"center\" style=\"padding: 2px 0 4px 0; color: %1; font-size: 14px; font-weight: bold; line-height: 1;\">&#9660;</td></tr>\n"
                ).arg(accent);
            }
        }
    } else {
        diag += "  <tr>\n";
        for (int i = 0; i < nodes.size(); ++i) {
            diag += QString(
                "    <td align=\"center\" style=\"vertical-align: middle;\">\n"
                "      <table style=\"background-color: %1; border: 1px solid %2; border-left: 4px solid %3; border-collapse: collapse;\">\n"
                "        <tr><td style=\"padding: 8px 16px; font-weight: bold; color: %4; font-size: 12px; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; background-color: %1;\">%5</td></tr>\n"
                "      </table>\n"
                "    </td>\n"
            ).arg(nodeBg, nodeBorder, accent, textCol, nodes[i].label.toHtmlEscaped());

            if (i < nodes.size() - 1) {
                diag += QString(
                    "    <td align=\"center\" style=\"vertical-align: middle; padding: 0 8px; color: %1; font-size: 14px; font-weight: bold;\">&#9654;</td>\n"
                ).arg(accent);
            }
        }
        diag += "  </tr>\n";
    }

    diag += "</table>\n";
    return diag;
}
