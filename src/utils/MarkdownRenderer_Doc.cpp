#include "stdafx.h"
#include "MarkdownRenderer.h"
#include "HelpManager.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QMap>
#include <QtCore/QList>

QString MarkdownRenderer::renderRichTooltip(const ElementDocInfo& info)
{
    QString html;
    html += "<div style='font-family: Segoe UI, sans-serif; background-color: #252526; color: #d4d4d4; padding: 6px; border: 1px solid #3e3e42; border-radius: 4px; min-width: 260px; max-width: 380px;'>";

    // Header: Title and Badges
    html += "<div style='margin-bottom: 6px;'>";
    html += QString("<span style='font-size: 13px; font-weight: bold; color: #ffffff;'>%1</span> ").arg(info.displayName);
    if (!info.standard.isEmpty()) {
        html += QString("<span style='background-color: #6a1b9a; color: #ffffff; padding: 1px 5px; border-radius: 3px; font-size: 10px; font-weight: bold;'>%1</span> ").arg(info.standard);
    }
    html += QString("<span style='background-color: #0e639c; color: #ffffff; padding: 1px 5px; border-radius: 3px; font-size: 10px;'>%1</span>").arg(info.category);
    html += "</div>";

    // Summary
    if (!info.summary.isEmpty()) {
        html += QString("<div style='font-size: 11px; color: #cccccc; margin-bottom: 6px; line-height: 1.3;'>%1</div>").arg(info.summary);
    }

    // Formula or Timing snippet
    if (!info.formulaOrTiming.isEmpty()) {
        html += QString("<div style='background-color: #1e1e1e; border-left: 3px solid #007acc; padding: 3px 6px; margin-bottom: 6px; font-family: Consolas, monospace; font-size: 10px; color: #4ec9b0;'>%1</div>").arg(info.formulaOrTiming);
    }

    // Pin Information
    if (!info.inputs.isEmpty() || !info.outputs.isEmpty()) {
        html += "<table style='width: 100%; border-collapse: collapse; font-size: 10px; margin-bottom: 4px;'>";
        if (!info.inputs.isEmpty()) {
            html += "<tr><td style='color: #858585; font-weight: bold; width: 55px; vertical-align: top; padding: 2px 0;'>Inputs:</td>";
            html += "<td style='vertical-align: top; padding: 2px 0;'>";
            for (int i = 0; i < info.inputs.size(); ++i) {
                const PinDocInfo& p = info.inputs[i];
                QString typeColor = "#4caf50";
                if (p.type.contains("Float")) typeColor = "#ff9800";
                else if (p.type.contains("Int")) typeColor = "#00bcd4";
                else if (p.type.contains("Complex")) typeColor = "#ba68c8";
                html += QString("<b style='color: #ffffff;'>%1</b> <span style='color: %2;'>[%3]</span>%4")
                    .arg(p.name, typeColor, p.type, (i + 1 < info.inputs.size() ? ", " : ""));
            }
            html += "</td></tr>";
        }
        if (!info.outputs.isEmpty()) {
            html += "<tr><td style='color: #858585; font-weight: bold; width: 55px; vertical-align: top; padding: 2px 0;'>Outputs:</td>";
            html += "<td style='vertical-align: top; padding: 2px 0;'>";
            for (int i = 0; i < info.outputs.size(); ++i) {
                const PinDocInfo& p = info.outputs[i];
                QString typeColor = "#4caf50";
                if (p.type.contains("Float")) typeColor = "#ff9800";
                else if (p.type.contains("Int")) typeColor = "#00bcd4";
                else if (p.type.contains("Complex")) typeColor = "#ba68c8";
                html += QString("<b style='color: #ffffff;'>%1</b> <span style='color: %2;'>[%3]</span>%4")
                    .arg(p.name, typeColor, p.type, (i + 1 < info.outputs.size() ? ", " : ""));
            }
            html += "</td></tr>";
        }
        html += "</table>";
    }

    // Key Parameters
    if (!info.parameters.isEmpty()) {
        html += "<div style='font-size: 10px; color: #858585; margin-bottom: 2px;'><b>Parameters:</b> ";
        QStringList paramNames;
        for (const ParamDocInfo& p : info.parameters) {
            paramNames << QString("<span style='color: #9cdcfe;'>%1</span>").arg(p.name);
        }
        html += paramNames.join(", ") + "</div>";
    }

    // Footer Hint
    html += "<div style='margin-top: 6px; padding-top: 4px; border-top: 1px solid #3e3e42; color: #858585; font-size: 9px;'>";
    html += "<b>Press F1</b> or right-click for full documentation & examples";
    html += "</div>";

    html += "</div>";
    return html;
}

QString MarkdownRenderer::renderElementHtml(const ElementDocInfo& info)
{
    return renderElementHtml(info, ThemeManager::instance()->currentTheme());
}

QString MarkdownRenderer::renderElementHtml(const ElementDocInfo& info, const ThemeColors& theme)
{
    bool isDark = theme.isDark;
    QString bgPage = theme.surfaceBg.isValid() ? theme.surfaceBg.name() : (isDark ? "#18181D" : "#FFFFFF");
    QString fgText = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#D8D8E0" : "#242428");
    QString fgMuted = theme.textSecondary.isValid() ? theme.textSecondary.name() : (isDark ? "#9CA3AF" : "#6B7280");
    QString fgHeader = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#FFFFFF" : "#111827");
    QString borderCol = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "#2E2E38" : "#E2E2E8");
    QString codeBg = theme.windowBg.isValid() ? theme.windowBg.name() : (isDark ? "#16161B" : "#F8F8FB");
    QString accentCol = theme.primaryAccent.isValid() ? theme.primaryAccent.name() : (isDark ? "#38BDF8" : "#0284C7");
    QString accentFg = (theme.primaryAccent.lightness() > 140) ? "#000000" : "#FFFFFF";
    QString tableThBg = theme.surfaceVariantBg.isValid() ? theme.surfaceVariantBg.name() : (isDark ? "#202028" : "#F1F3F6");
    QString cardBg = theme.surfaceVariantBg.isValid() ? theme.surfaceVariantBg.name() : (isDark ? "#22222B" : "#F1F1F5");

    QString html;
    html += QString("<div style='font-family: -apple-system, BlinkMacSystemFont, Segoe UI, Roboto, sans-serif; background-color: %1; color: %2; line-height: 1.5; padding: 12px;'>")
        .arg(bgPage, fgText);

    // Title and Badges
    html += QString("<div style='margin-bottom: 12px; border-bottom: 1px solid %1; padding-bottom: 8px;'>").arg(borderCol);
    html += QString("<h1 style='color: %1; margin: 0 0 6px 0; font-size: 20px;'>%2</h1>").arg(fgHeader, info.displayName);
    html += "<div>";
    if (!info.standard.isEmpty()) {
        html += QString("<span style='background-color: #6A1B9A; color: #FFFFFF; padding: 2px 8px; border-radius: 3px; font-size: 11px; font-weight: bold; margin-right: 6px;'>%1</span>").arg(info.standard);
    }
    html += QString("<span style='background-color: %1; color: %2; padding: 2px 8px; border-radius: 3px; font-size: 11px; font-weight: bold; margin-right: 6px;'>%3</span>")
        .arg(accentCol, accentFg, info.category);
    html += QString("<span style='background-color: %1; color: %2; border: 1px solid %3; padding: 2px 8px; border-radius: 3px; font-size: 11px; font-family: Consolas;'>Type: %4</span>")
        .arg(cardBg, fgMuted, borderCol, info.typeId);
    html += "</div>";
    html += "</div>";

    // Summary & Detailed Description
    html += "<div style='margin-bottom: 16px;'>";
    html += QString("<p style='font-size: 13px; color: %1;'>%2</p>").arg(fgText, info.detailedDescription.isEmpty() ? info.summary : info.detailedDescription);
    html += "</div>";

    // Formula or Mathematical Model
    if (!info.formulaOrTiming.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Operating Model & Equations</h3>").arg(accentCol);
        html += QString("<div style='background-color: %1; border-left: 4px solid %2; border: 1px solid %3; padding: 8px 12px; font-family: Consolas, monospace; font-size: 12px; color: %4;'>%5</div>")
            .arg(cardBg, accentCol, borderCol, fgText, info.formulaOrTiming);
        html += "</div>";
    }

    // Pin Specifications
    if (!info.inputs.isEmpty() || !info.outputs.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Pin Connections & Interfaces</h3>").arg(accentCol);
        html += QString("<table style='width: 100%; border-collapse: collapse; margin-top: 4px; font-size: 12px; border: 1px solid %1;'>").arg(borderCol);
        html += QString("<tr style='background-color: %1; color: %2; text-align: left;'>").arg(tableThBg, fgHeader);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Direction</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Pin Name</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Data Type</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Description</th>").arg(borderCol);
        html += "</tr>";

        QString pinInCol = theme.pinFloat.isValid() ? theme.pinFloat.name() : "#4CAF50";
        QString pinOutCol = theme.primaryAccent.isValid() ? theme.primaryAccent.name() : "#2196F3";
        QString typeCol = theme.wireActive.isValid() ? theme.wireActive.name() : (isDark ? "#9CDCFE" : "#0284C7");

        int rowIdx = 0;
        for (const PinDocInfo& p : info.inputs) {
            QString rowBg = (rowIdx % 2 == 1) ? tableThBg : bgPage;
            html += QString("<tr style='background-color: %1;'>").arg(rowBg);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'><b>INPUT</b></td>").arg(borderCol, pinInCol);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; font-family: Consolas; font-weight: bold; color: %2;'>%3</td>").arg(borderCol, fgHeader, p.name);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, typeCol, p.type);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, fgText, p.description);
            html += "</tr>";
            rowIdx++;
        }
        for (const PinDocInfo& p : info.outputs) {
            QString rowBg = (rowIdx % 2 == 1) ? tableThBg : bgPage;
            html += QString("<tr style='background-color: %1;'>").arg(rowBg);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'><b>OUTPUT</b></td>").arg(borderCol, pinOutCol);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; font-family: Consolas; font-weight: bold; color: %2;'>%3</td>").arg(borderCol, fgHeader, p.name);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, typeCol, p.type);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, fgText, p.description);
            html += "</tr>";
            rowIdx++;
        }
        html += "</table>";
        html += "</div>";
    }

    // Configurable Parameters (Baked State)
    if (!info.parameters.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Configurable Properties (Baked Runtime State)</h3>").arg(accentCol);
        html += QString("<p style='font-size: 11px; color: %1; margin: 0 0 6px 0;'>These properties are baked into the <code>.lebin</code> state image at compile time and directly loaded into target RAM.</p>").arg(fgMuted);
        html += QString("<table style='width: 100%; border-collapse: collapse; font-size: 12px; border: 1px solid %1;'>").arg(borderCol);
        html += QString("<tr style='background-color: %1; color: %2; text-align: left;'>").arg(tableThBg, fgHeader);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Property Key</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Type</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Default</th>").arg(borderCol);
        html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>Description</th>").arg(borderCol);
        html += "</tr>";

        int rowIdx = 0;
        for (const ParamDocInfo& p : info.parameters) {
            QString rowBg = (rowIdx % 2 == 1) ? tableThBg : bgPage;
            html += QString("<tr style='background-color: %1;'>").arg(rowBg);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; font-family: Consolas; color: %2;'><b>%3</b></td>").arg(borderCol, accentCol, p.name);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, fgMuted, p.type);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, theme.pinFloat.isValid() ? theme.pinFloat.name() : "#B5CEA8", p.defaultValue);
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2;'>%3</td>").arg(borderCol, fgText, p.description);
            html += "</tr>";
            rowIdx++;
        }
        html += "</table>";
        html += "</div>";
    }

    // JSON Circuit Example
    if (!info.exampleJson.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Circuit JSON Specification</h3>").arg(accentCol);
        html += QString("<table width='100%' style='background-color: %1; border: 1px solid %2; border-collapse: collapse; margin-top: 4px;'>"
                        "<tr><td style='background-color: %1; padding: 8px 12px;'>"
                        "<pre style='margin: 0; font-family: Consolas; font-size: 11px; color: %3; white-space: pre-wrap;'>%4</pre>"
                        "</td></tr></table>")
            .arg(codeBg, borderCol, fgText, info.exampleJson.toHtmlEscaped());
        html += "</div>";
    }

    // Lowered Bytecode Disassembly Example
    if (!info.exampleDisasm.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Lowered VM Bytecode Disassembly (-O0)</h3>").arg(accentCol);
        html += QString("<table width='100%' style='background-color: %1; border: 1px solid %2; border-collapse: collapse; margin-top: 4px;'>"
                        "<tr><td style='background-color: %1; padding: 8px 12px;'>"
                        "<pre style='margin: 0; font-family: Consolas; font-size: 11px; color: %3; white-space: pre-wrap;'>%4</pre>"
                        "</td></tr></table>")
            .arg(codeBg, borderCol, fgText, info.exampleDisasm.toHtmlEscaped());
        html += "</div>";
    }

    // Guide Reference Link
    html += QString("<div style='margin-top: 20px; padding: 8px; background-color: %1; border: 1px solid %2; border-radius: 4px; font-size: 11px; color: %3;'>")
        .arg(cardBg, borderCol, fgMuted);
    html += QString("Documented in detail inside <b><code>docs/%1</code></b>. Click the <i>Open Guide Externally</i> button above to view full source guide.").arg(info.markdownFile.isEmpty() ? "ELEMENTS.md" : info.markdownFile);
    html += "</div>";

    html += "</div>";
    return html;
}
