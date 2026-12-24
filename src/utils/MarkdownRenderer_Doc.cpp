#include "stdafx.h"
#include "MarkdownRenderer.h"
#include "HelpManager.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QList>

// What the help says about an element: the tooltip on the sheet, and its page in the element reference.

namespace {

// ---------------------------------------------------------------- the tooltip

QString tipPins(const QString& title, const QList<PinDocInfo>& pins, const ThemeColors& theme)
{
    if (pins.isEmpty()) return QString();
    QStringList names;
    for (const PinDocInfo& p : pins) {
        names << QString("<b style='color: %1;'>%2</b> <span style='color: %3;'>[%4]</span>")
                     .arg(theme.textPrimary.name(), p.name, theme.pin(p.type).name(), p.type);
    }
    return QString("<tr><td style='color: %1; font-weight: bold; width: 55px; vertical-align: top; padding: 2px 0;'>%2</td>"
                   "<td style='vertical-align: top; padding: 2px 0;'>%3</td></tr>").arg(theme.textSecondary.name(), title, names.join(", "));
}

// ---------------------------------------------------------------- the page

struct Cell
{
    QString html;
    QColor color;
    QString look = {}; // more CSS
};

/// A box with a word in it, next to the title.
QString pageBadge(const QString& text, const QColor& ground, const QColor& ink, const QString& look)
{
    return QString("<span style='background-color: %1; color: %2; padding: 2px 8px; border-radius: 3px; font-size: 11px; %3'>%4</span>")
        .arg(ground.name(), ink.name(), look, text);
}

QString pageSection(const QString& title, const QString& body, const ThemeColors& theme)
{
    return QString("<div style='margin-bottom: 16px;'><h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>%2</h3>%3</div>")
        .arg(theme.primaryAccent.name(), title, body);
}

QString pageTable(const QStringList& heads, const QList<QList<Cell>>& rows, const ThemeColors& theme)
{
    const QString border = theme.borderColor.name();
    QString html = QString("<table style='width: 100%; border-collapse: collapse; margin-top: 4px; font-size: 12px; border: 1px solid %1;'>").arg(border);
    html += QString("<tr style='background-color: %1; color: %2; text-align: left;'>").arg(theme.surfaceVariantBg.name(), theme.textPrimary.name());
    for (const QString& head : heads) html += QString("<th style='padding: 6px 8px; border: 1px solid %1;'>%2</th>").arg(border, head);
    html += "</tr>";
    for (int row = 0; row < rows.size(); ++row) {
        html += QString("<tr style='background-color: %1;'>").arg((row % 2 == 1 ? theme.surfaceVariantBg : theme.surfaceBg).name());
        for (const Cell& cell : rows[row]) {
            html += QString("<td style='padding: 5px 8px; border: 1px solid %1; color: %2; %3'>%4</td>").arg(border, cell.color.name(), cell.look, cell.html);
        }
        html += "</tr>";
    }
    return html + "</table>";
}

QString pageCode(const QString& code, const ThemeColors& theme)
{
    return QString("<table width='100%' style='background-color: %1; border: 1px solid %2; border-collapse: collapse; margin-top: 4px;'>"
                   "<tr><td style='background-color: %1; padding: 8px 12px;'>"
                   "<pre style='margin: 0; font-family: Consolas; font-size: 11px; color: %3; white-space: pre-wrap;'>%4</pre>"
                   "</td></tr></table>")
        .arg(theme.windowBg.name(), theme.borderColor.name(), theme.textPrimary.name(), code.toHtmlEscaped());
}

QString pageTitle(const ElementDocInfo& info, const ThemeColors& theme)
{
    QString badges;
    if (!info.standard.isEmpty()) {
        const QColor ground = ThemeColors::fill(Tone::Special);
        badges += pageBadge(info.standard, ground, ThemeColors::inkOn(ground), "font-weight: bold; margin-right: 6px;");
    }
    badges += pageBadge(info.category, theme.primaryAccent, theme.onAccent(), "font-weight: bold; margin-right: 6px;");
    badges += pageBadge("Type: " + info.typeId, theme.surfaceVariantBg, theme.textSecondary,
                        QString("border: 1px solid %1; font-family: Consolas;").arg(theme.borderColor.name()));
    return QString("<div style='margin-bottom: 12px; border-bottom: 1px solid %1; padding-bottom: 8px;'>"
                   "<h1 style='color: %2; margin: 0 0 6px 0; font-size: 20px;'>%3</h1><div>%4</div></div>")
        .arg(theme.borderColor.name(), theme.textPrimary.name(), info.displayName, badges);
}

QString pageFormula(const ElementDocInfo& info, const ThemeColors& theme)
{
    return pageSection("Operating Model & Equations",
        QString("<div style='background-color: %1; border-left: 4px solid %2; border: 1px solid %3; padding: 8px 12px; font-family: Consolas, monospace; font-size: 12px; color: %4;'>%5</div>")
            .arg(theme.surfaceVariantBg.name(), theme.primaryAccent.name(), theme.borderColor.name(), theme.textPrimary.name(), info.formulaOrTiming), theme);
}

QString pagePins(const ElementDocInfo& info, const ThemeColors& theme)
{
    QList<QList<Cell>> rows;
    const auto add = [&](const QList<PinDocInfo>& pins, const QString& direction, const QColor& color) {
        for (const PinDocInfo& p : pins) {
            rows.append({{"<b>" + direction + "</b>", color},
                         {p.name, theme.textPrimary, "font-family: Consolas; font-weight: bold;"},
                         {p.type, theme.wireActive},
                         {p.description, theme.textPrimary}});
        }
    };
    add(info.inputs, "INPUT", theme.pinFloat);
    add(info.outputs, "OUTPUT", theme.primaryAccent);
    return pageSection("Pin Connections & Interfaces", pageTable({"Direction", "Pin Name", "Data Type", "Description"}, rows, theme), theme);
}

QString pageParameters(const ElementDocInfo& info, const ThemeColors& theme)
{
    QList<QList<Cell>> rows;
    for (const ParamDocInfo& p : info.parameters) {
        rows.append({{"<b>" + p.name + "</b>", theme.primaryAccent, "font-family: Consolas;"},
                     {p.type, theme.textSecondary},
                     {p.defaultValue, theme.pinFloat},
                     {p.description, theme.textPrimary}});
    }
    const QString note = QString("<p style='font-size: 11px; color: %1; margin: 0 0 6px 0;'>These properties are baked into the <code>.lebin</code> state image at compile time and directly loaded into target RAM.</p>")
                             .arg(theme.textSecondary.name());
    return pageSection("Configurable Properties (Baked Runtime State)",
                       note + pageTable({"Property Key", "Type", "Default", "Description"}, rows, theme), theme);
}

} // namespace

QString MarkdownRenderer::renderRichTooltip(const ElementDocInfo& info)
{
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    const QString text = theme.textPrimary.name(), muted = theme.textSecondary.name(), border = theme.borderColor.name();
    const auto badge = [](const QString& word, Tone tone, const char* weight) {
        const QColor ground = ThemeColors::fill(tone);
        return QString("<span style='background-color: %1; color: %2; padding: 1px 5px; border-radius: 3px; font-size: 10px; font-weight: %3;'>%4</span>")
            .arg(ground.name(), ThemeColors::inkOn(ground).name(), weight, word);
    };

    QString html = QString("<div style='font-family: Segoe UI, sans-serif; background-color: %1; color: %2; padding: 6px; border: 1px solid %3; border-radius: 4px; min-width: 260px; max-width: 380px;'>")
                       .arg(theme.surfaceBg.name(), text, border);

    html += QString("<div style='margin-bottom: 6px;'><span style='font-size: 13px; font-weight: bold;'>%1</span> ").arg(info.displayName);
    if (!info.standard.isEmpty()) html += badge(info.standard, Tone::Special, "bold") + " ";
    html += badge(info.category, Tone::Info, "normal") + "</div>";

    if (!info.summary.isEmpty()) {
        html += QString("<div style='font-size: 11px; margin-bottom: 6px; line-height: 1.3;'>%1</div>").arg(info.summary);
    }
    if (!info.formulaOrTiming.isEmpty()) {
        html += QString("<div style='background-color: %1; border-left: 3px solid %2; padding: 3px 6px; margin-bottom: 6px; font-family: Consolas, monospace; font-size: 10px;'>%3</div>")
                    .arg(theme.windowBg.name(), theme.primaryAccent.name(), info.formulaOrTiming);
    }
    const QString pins = tipPins("Inputs:", info.inputs, theme) + tipPins("Outputs:", info.outputs, theme);
    if (!pins.isEmpty()) html += "<table style='width: 100%; border-collapse: collapse; font-size: 10px; margin-bottom: 4px;'>" + pins + "</table>";
    if (!info.parameters.isEmpty()) {
        QStringList names;
        for (const ParamDocInfo& p : info.parameters) names << QString("<span style='color: %1;'>%2</span>").arg(theme.info().name(), p.name);
        html += QString("<div style='font-size: 10px; color: %1; margin-bottom: 2px;'><b>Parameters:</b> %2</div>").arg(muted, names.join(", "));
    }
    html += QString("<div style='margin-top: 6px; padding-top: 4px; border-top: 1px solid %1; color: %2; font-size: 9px;'>"
                    "<b>Press F1</b> or right-click for full documentation & examples</div>").arg(border, muted);
    return html + "</div>";
}

QString MarkdownRenderer::renderElementHtml(const ElementDocInfo& info)
{
    return renderElementHtml(info, ThemeManager::instance()->currentTheme());
}

QString MarkdownRenderer::renderElementHtml(const ElementDocInfo& info, const ThemeColors& theme)
{
    QString html = QString("<div style='font-family: -apple-system, BlinkMacSystemFont, Segoe UI, Roboto, sans-serif; background-color: %1; color: %2; line-height: 1.5; padding: 12px;'>")
                       .arg(theme.surfaceBg.name(), theme.textPrimary.name());
    html += pageTitle(info, theme);
    html += QString("<div style='margin-bottom: 16px;'><p style='font-size: 13px; color: %1;'>%2</p></div>")
                .arg(theme.textPrimary.name(), info.detailedDescription.isEmpty() ? info.summary : info.detailedDescription);
    if (!info.formulaOrTiming.isEmpty()) html += pageFormula(info, theme);
    if (!info.inputs.isEmpty() || !info.outputs.isEmpty()) html += pagePins(info, theme);
    if (!info.parameters.isEmpty()) html += pageParameters(info, theme);
    if (!info.exampleJson.isEmpty()) html += pageSection("Circuit JSON Specification", pageCode(info.exampleJson, theme), theme);
    if (!info.exampleDisasm.isEmpty()) html += pageSection("Lowered VM Bytecode Disassembly (-O0)", pageCode(info.exampleDisasm, theme), theme);

    html += QString("<div style='margin-top: 20px; padding: 8px; background-color: %1; border: 1px solid %2; border-radius: 4px; font-size: 11px; color: %3;'>"
                    "Documented in detail inside <b><code>docs/%4</code></b>. Click the <i>Open Guide Externally</i> button above to view full source guide.</div>")
                .arg(theme.surfaceVariantBg.name(), theme.borderColor.name(), theme.textSecondary.name(),
                     info.markdownFile.isEmpty() ? "ELEMENTS.md" : info.markdownFile);
    return html + "</div>";
}
