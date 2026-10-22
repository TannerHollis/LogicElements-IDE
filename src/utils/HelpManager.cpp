#include "stdafx.h"
#include "HelpManager.h"
#include "../panels/ElementDocDialog.h"
#include "../nodes/NodeFactory.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTextStream>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QApplication>
#include "../styles/ThemeManager.h"

HelpManager* HelpManager::instance()
{
    static HelpManager s_instance;
    return &s_instance;
}

HelpManager::HelpManager()
{
    initializeCatalog();
}

void HelpManager::registerDoc(const ElementDocInfo& doc)
{
    m_catalog[doc.typeId] = doc;
    if (doc.typeId == "OVERCURRENT_51") {
        // Transparent alias
        ElementDocInfo alias = doc;
        alias.typeId = "OVERCURRENT";
        m_catalog["OVERCURRENT"] = alias;
    }
}

bool HelpManager::hasElementInfo(const QString& typeId)
{
    QString key = typeId;
    if (key == "OVERCURRENT") key = "OVERCURRENT_51";
    return instance()->m_catalog.contains(key);
}

ElementDocInfo HelpManager::getElementInfo(const QString& typeId)
{
    QString key = typeId;
    if (key == "OVERCURRENT") key = "OVERCURRENT_51";
    if (instance()->m_catalog.contains(key)) {
        return instance()->m_catalog.value(key);
    }

    // Fallback: Generate basic info from NodeFactory if custom node
    ElementDocInfo info;
    info.typeId = typeId;
    info.displayName = typeId;
    info.category = "Custom & Board Elements";
    info.standard = "Custom";
    info.summary = QString("Element %1").arg(typeId);
    info.detailedDescription = "Custom or board-specific peripheral element.";
    info.markdownFile = "CUSTOM_NODES_GUIDE.md";
    return info;
}

QList<ElementDocInfo> HelpManager::getAllElements()
{
    QList<ElementDocInfo> list;
    QSet<QString> seen;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        if (!seen.contains(info.typeId) && info.typeId != "OVERCURRENT") {
            seen.insert(info.typeId);
            list.append(info);
        }
    }
    return list;
}

QStringList HelpManager::getCategories()
{
    QSet<QString> cats;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        cats.insert(info.category);
    }
    QStringList result = cats.values();
    result.sort();
    return result;
}

QList<ElementDocInfo> HelpManager::getElementsByCategory(const QString& category)
{
    QList<ElementDocInfo> list;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        if (info.category == category && info.typeId != "OVERCURRENT") {
            list.append(info);
        }
    }
    return list;
}

QString HelpManager::docsDirectory()
{
    if (!instance()->m_docsDir.isEmpty() && QDir(instance()->m_docsDir).exists()) {
        return instance()->m_docsDir;
    }

    QStringList candidates;
    // 1. Current working directory / docs
    candidates << QDir::currentPath() + "/docs";
    // 2. Application dir / docs
    candidates << QCoreApplication::applicationDirPath() + "/docs";
    // 3. Application dir / ../docs
    candidates << QCoreApplication::applicationDirPath() + "/../docs";
    candidates << QCoreApplication::applicationDirPath() + "/../../docs";
    // 4. Source root docs
    QDir d(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 4; ++i) {
        if (d.exists("docs/ELEMENTS.md")) {
            candidates << d.absoluteFilePath("docs");
            break;
        }
        d.cdUp();
    }

    for (const QString& path : candidates) {
        QFileInfo fi(path + "/ELEMENTS.md");
        if (fi.exists()) {
            instance()->m_docsDir = QDir(path).absolutePath();
            return instance()->m_docsDir;
        }
    }

    // Default to relative "docs"
    instance()->m_docsDir = QDir::currentPath() + "/docs";
    return instance()->m_docsDir;
}

QString HelpManager::getGuideFilePath(const QString& guideFileName)
{
    QString dir = docsDirectory();
    QFileInfo fi(QDir(dir).filePath(guideFileName));
    if (fi.exists()) {
        return fi.absoluteFilePath();
    }
    return QString();
}

QString HelpManager::loadMarkdownFile(const QString& guideFileName)
{
    QString path = getGuideFilePath(guideFileName);
    if (path.isEmpty()) {
        return QString("# Guide Not Found\n\nCould not find document `%1` in `%2`.").arg(guideFileName, docsDirectory());
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString("# Error Reading Guide\n\nCould not open `%1` for reading.").arg(path);
    }

    QTextStream in(&file);
    return in.readAll();
}

QStringList HelpManager::getAvailableGuides()
{
    return QStringList()
        << "USER_MANUAL.md"
        << "HDL_BLOCK_GUIDE.md"
        << "CODE_BLOCK_GUIDE.md"
        << "MODULES_AND_VARIABLES_GUIDE.md"
        << "DSP_AND_PROTECTION_GUIDE.md"
        << "ELEMENTS.md"
        << "COMPILER_GUIDE.md"
        << "PLATFORM_GUIDE.md"
        << "CUSTOM_NODES_GUIDE.md"
        << "COMMUNICATIONS_BOARD_PROFILES.md"
        << "ARCHITECTURE.md";
}

void HelpManager::openDocsFolder()
{
    QString dir = docsDirectory();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void HelpManager::openElementDoc(const QString& typeId, QWidget* parent)
{
    ElementDocDialog* dlg = new ElementDocDialog(parent ? parent : QApplication::activeWindow());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->showElement(typeId);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void HelpManager::openGuide(const QString& guideName, QWidget* parent)
{
    ElementDocDialog* dlg = new ElementDocDialog(parent ? parent : QApplication::activeWindow());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->showGuide(guideName);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

QString HelpManager::generateRichTooltip(const QString& typeId)
{
    ElementDocInfo info = getElementInfo(typeId);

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

QString HelpManager::generateElementHtml(const ElementDocInfo& info)
{
    return generateElementHtml(info, ThemeManager::instance()->currentTheme());
}

QString HelpManager::generateElementHtml(const ElementDocInfo& info, const ThemeColors& theme)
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

QString HelpManager::markdownToRichHtml(const QString& markdown, const ThemeColors& theme)
{
    bool isDark = theme.isDark;
    QString bgPage = theme.surfaceBg.isValid() ? theme.surfaceBg.name() : (isDark ? "#18181D" : "#FFFFFF");
    QString fgText = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#D8D8E0" : "#242428");
    QString fgMuted = theme.textSecondary.isValid() ? theme.textSecondary.name() : (isDark ? "#9CA3AF" : "#6B7280");
    QString fgHeader = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#FFFFFF" : "#111827");
    QString borderCol = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "#2E2E38" : "#E2E2E8");
    QString hrCol = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "rgba(255, 255, 255, 0.12)" : "rgba(0, 0, 0, 0.10)");
    QString codeBg = theme.surfaceVariantBg.isValid() ? theme.surfaceVariantBg.name() : (isDark ? "#22222B" : "#F1F1F5");
    QString codeFg = theme.wireActive.isValid() ? theme.wireActive.name() : (isDark ? "#F6C177" : "#B45309");
    QString codeBorder = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "#363644" : "#E0E0E6");
    QString preBg = theme.windowBg.isValid() ? theme.windowBg.name() : (isDark ? "#16161B" : "#F8F8FB");
    QString preBorder = theme.borderColor.isValid() ? theme.borderColor.name() : (isDark ? "#2B2B36" : "#E2E2E8");
    QString preFg = theme.textPrimary.isValid() ? theme.textPrimary.name() : (isDark ? "#E2E8F0" : "#1E293B");
    QString tableThBg = theme.surfaceVariantBg.isValid() ? theme.surfaceVariantBg.name() : (isDark ? "#202028" : "#F1F3F6");
    QString tableAltBg = theme.windowBg.isValid() ? theme.windowBg.name() : (isDark ? "#1B1B21" : "#FAFAFC");
    QString linkCol = theme.primaryAccent.isValid() ? theme.primaryAccent.name() : (isDark ? "#38BDF8" : "#0284C7");

    // Helper for inline text transformations
    auto processInline = [&](QString text) -> QString {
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
        text.replace(inlineMathRe, R"(<i style="font-family: Georgia, serif; color: #80CBC4;">\1</i>)");

        // Inline code `...`
        static const QRegularExpression inlineCodeRe(R"(`([^`]+)`)");
        QString codeHtml = QString(R"(<code style="background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 1px 5px; font-family: Consolas, monospace; font-size: 11.5px;">\1</code>)")
            .arg(codeBg, codeFg, codeBorder);
        text.replace(inlineCodeRe, codeHtml);

        // Images: ![alt](url)
        static const QRegularExpression imgRe(R"(!\[([^\]]*)\]\(([^)]+)\))");
        text.replace(imgRe, R"(<div style="text-align: center; margin: 12px 0;"><img src="\2" alt="\1" style="max-width: 100%; border-radius: 4px;"/></div>)");

        // Markdown Links: [text](target)
        static const QRegularExpression linkRe(R"(\[([^\]]+)\]\(([^)]+)\))");
        QString linkHtml = QString(R"(<a href="\2" style="color: %1; text-decoration: none; font-weight: 600;">\1</a>)").arg(linkCol);
        text.replace(linkRe, linkHtml);

        // Bold: **text**
        static const QRegularExpression boldRe(R"(\*\*([^*]+)\*\*)");
        text.replace(boldRe, QString(R"(<strong style="color: %1; font-weight: bold;">\1</strong>)").arg(fgHeader));

        // Italic: *text*
        static const QRegularExpression italicRe(R"(\*([^*]+)\*)");
        text.replace(italicRe, R"(<i>\1</i>)");

        return text;
    };

    auto makeSlugs = [](const QString& text) -> QStringList {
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
    };

    QStringList lines = markdown.split('\n');
    QString out;
    out += "<!DOCTYPE html><html><head><meta charset=\"utf-8\"/>";
    out += QString(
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
    ).arg(fgText, bgPage, linkCol, hrCol);

    bool inCodeBlock = false;
    QString codeBlockLang;
    QStringList codeLines;

    bool inTable = false;
    QStringList tableLines;

    bool inAlert = false;
    QString alertType;
    QStringList alertLines;

    bool inList = false;
    bool isOrdered = false;

    auto flushList = [&]() {
        if (inList) {
            out += isOrdered ? "</ol>\n" : "</ul>\n";
            inList = false;
        }
    };

    auto flushTable = [&]() {
        if (!inTable || tableLines.isEmpty()) {
            inTable = false;
            tableLines.clear();
            return;
        }

        out += QString("<table style=\"width: 100%; border-collapse: collapse; margin: 14px 0; font-size: 12px; border: 1px solid %1;\">\n").arg(borderCol);

        int rowIdx = 0;
        for (const QString& tLine : tableLines) {
            QString trLine = tLine.trimmed();
            if (trLine.startsWith('|')) trLine.remove(0, 1);
            if (trLine.endsWith('|')) trLine.chop(1);
            QStringList cells = trLine.split('|');

            // Skip separator line (e.g. |:---|:---|)
            if (rowIdx == 1 && cells.size() > 0 && cells[0].contains('-')) {
                rowIdx++;
                continue;
            }

            if (rowIdx == 0) {
                out += QString("  <thead><tr style=\"background-color: %1;\">\n").arg(tableThBg);
                for (QString c : cells) {
                    out += QString("    <th style=\"padding: 8px 10px; border: 1px solid %1; color: %2; text-align: left;\">%3</th>\n")
                        .arg(borderCol, fgHeader, processInline(c.trimmed()));
                }
                out += "  </tr></thead><tbody>\n";
            } else {
                QString rowBg = (rowIdx % 2 == 1) ? tableAltBg : bgPage;
                out += QString("  <tr style=\"background-color: %1;\">\n").arg(rowBg);
                for (QString c : cells) {
                    out += QString("    <td style=\"padding: 6px 10px; border: 1px solid %1; color: %2;\">%3</td>\n")
                        .arg(borderCol, fgText, processInline(c.trimmed()));
                }
                out += "  </tr>\n";
            }
            rowIdx++;
        }
        if (rowIdx > 0) {
            out += "</tbody></table>\n";
        }
        inTable = false;
        tableLines.clear();
    };

    auto flushAlert = [&]() {
        if (!inAlert) return;
        QString borderColor = "#29B6F6";
        QString boxBg = isDark ? "#172331" : "#E1F5FE";
        QString title = "Note";

        if (alertType == "TIP") {
            borderColor = "#66BB6A";
            boxBg = isDark ? "#1A2B1D" : "#E8F5E9";
            title = "Tip";
        } else if (alertType == "IMPORTANT") {
            borderColor = "#AB47BC";
            boxBg = isDark ? "#281B30" : "#F3E5F5";
            title = "Important";
        } else if (alertType == "WARNING") {
            borderColor = "#FFA726";
            boxBg = isDark ? "#312314" : "#FFF3E0";
            title = "Warning";
        } else if (alertType == "CAUTION") {
            borderColor = "#EF5350";
            boxBg = isDark ? "#321A1A" : "#FFEBEE";
            title = "Caution";
        }

        QString bodyContent;
        for (const QString& al : alertLines) {
            bodyContent += processInline(al) + "<br/>";
        }
        if (bodyContent.endsWith("<br/>")) bodyContent.chop(5);

        out += QString(
            "<div style=\"background-color: %1; border-left: 4px solid %2; border-radius: 4px; padding: 10px 14px; margin: 14px 0;\">\n"
            "  <div style=\"color: %2; font-weight: bold; font-size: 12.5px; margin-bottom: 4px;\">%3</div>\n"
            "  <div style=\"color: %4; font-size: 12.5px; line-height: 1.55;\">%5</div>\n"
            "</div>\n"
        ).arg(boxBg, borderColor, title, fgText, bodyContent);

        inAlert = false;
        alertLines.clear();
    };

    auto renderMermaidDiagram = [&](const QStringList& mLines) -> QString {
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
    };

    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines[i];
        QString trimmed = line.trimmed();

        // 1. Code blocks
        if (trimmed.startsWith("```")) {
            flushList();
            flushTable();
            flushAlert();
            if (!inCodeBlock) {
                inCodeBlock = true;
                codeBlockLang = trimmed.mid(3).trimmed().toLower();
                codeLines.clear();
            } else {
                inCodeBlock = false;
                if (codeBlockLang == "mermaid") {
                    QString diag = renderMermaidDiagram(codeLines);
                    if (!diag.isEmpty()) {
                        out += diag;
                        codeLines.clear();
                        codeBlockLang.clear();
                        continue;
                    }
                }
                QString escapedCode;
                for (const QString& cl : codeLines) {
                    QString esc = cl;
                    esc.replace('&', "&amp;");
                    esc.replace('<', "&lt;");
                    esc.replace('>', "&gt;");
                    escapedCode += esc + "\n";
                }
                if (escapedCode.endsWith('\n')) escapedCode.chop(1);
                out += QString(
                    "<table width=\"100%\" style=\"background-color: %1; border: 1px solid %2; border-collapse: collapse; margin: 12px 0;\">\n"
                    "  <tr><td style=\"background-color: %1; padding: 10px 14px;\">\n"
                    "    <pre style=\"margin: 0; font-family: Consolas, monospace; font-size: 12px; color: %3; line-height: 1.45; white-space: pre-wrap;\">%4</pre>\n"
                    "  </td></tr>\n"
                    "</table>\n"
                ).arg(preBg, preBorder, preFg, escapedCode);
                codeLines.clear();
                codeBlockLang.clear();
            }
            continue;
        }

        if (inCodeBlock) {
            codeLines.append(line);
            continue;
        }

        // 2. GitHub Alerts
        static const QRegularExpression alertHeaderRe(R"(^>\s*\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\])");
        auto alertMatch = alertHeaderRe.match(trimmed);
        if (alertMatch.hasMatch()) {
            flushList();
            flushTable();
            flushAlert();
            inAlert = true;
            alertType = alertMatch.captured(1).toUpper();
            alertLines.clear();
            continue;
        }

        if (inAlert) {
            if (trimmed.startsWith('>')) {
                QString c = trimmed.mid(1).trimmed();
                if (!c.isEmpty()) alertLines.append(c);
                continue;
            } else {
                flushAlert();
            }
        }

        // 3. Tables
        if (trimmed.contains('|') && (trimmed.startsWith('|') || (i + 1 < lines.size() && lines[i + 1].contains("---")))) {
            flushList();
            inTable = true;
            tableLines.append(trimmed);
            continue;
        } else if (inTable) {
            flushTable();
        }

        // 4. Horizontal dividers
        if (trimmed == "---" || trimmed == "***" || trimmed == "___") {
            flushList();
            out += QString("<hr style=\"border: none; border-top: 1px solid %1; margin: 22px 0;\"/>\n").arg(hrCol);
            continue;
        }

        // 5. Headings
        static const QRegularExpression headerRe(R"(^(#{1,6})\s+(.*)$)");
        auto hMatch = headerRe.match(trimmed);
        if (hMatch.hasMatch()) {
            flushList();
            int level = hMatch.captured(1).length();
            QString rawTitle = hMatch.captured(2).trimmed();
            QString title = processInline(rawTitle);
            QStringList slugs = makeSlugs(rawTitle);

            // Insert HTML anchors for all slug variations so markdown links match seamlessly
            for (const QString& slug : slugs) {
                out += QString("<a name=\"%1\" id=\"%1\"></a>").arg(slug);
            }

            QString mainSlug = slugs.isEmpty() ? QString("h_%1").arg(i) : slugs.first();

            if (level == 1) {
                out += QString("<h1 id=\"%1\" style=\"font-size: 20px; font-weight: bold; color: %2; margin: 24px 0 10px 0; padding-bottom: 6px; border-bottom: 1px solid %3;\">%4</h1>\n")
                    .arg(mainSlug, fgHeader, borderCol, title);
            } else if (level == 2) {
                out += QString("<h2 id=\"%1\" style=\"font-size: 16px; font-weight: bold; color: %2; margin: 20px 0 8px 0; padding-bottom: 4px; border-bottom: 1px solid %3;\">%4</h2>\n")
                    .arg(mainSlug, fgHeader, borderCol, title);
            } else if (level == 3) {
                out += QString("<h3 id=\"%1\" style=\"font-size: 14px; font-weight: bold; color: %2; margin: 16px 0 6px 0;\">%3</h3>\n")
                    .arg(mainSlug, linkCol, title);
            } else {
                out += QString("<h4 id=\"%1\" style=\"font-size: 13px; font-weight: bold; color: %2; margin: 12px 0 4px 0;\">%3</h4>\n")
                    .arg(mainSlug, fgText, title);
            }
            continue;
        }

        // 6. Lists
        static const QRegularExpression uListRe(R"(^[\*\-]\s+(.*)$)");
        static const QRegularExpression oListRe(R"(^\d+\.\s+(.*)$)");
        auto uMatch = uListRe.match(trimmed);
        auto oMatch = oListRe.match(trimmed);

        if (uMatch.hasMatch()) {
            if (!inList || isOrdered) {
                flushList();
                inList = true;
                isOrdered = false;
                out += QString("<ul style=\"margin: 6px 0 12px 0; padding-left: 24px; line-height: 1.6; color: %1;\">\n").arg(fgText);
            }
            out += QString("  <li style=\"margin-bottom: 4px;\">%1</li>\n").arg(processInline(uMatch.captured(1)));
            continue;
        } else if (oMatch.hasMatch()) {
            if (!inList || !isOrdered) {
                flushList();
                inList = true;
                isOrdered = true;
                out += QString("<ol style=\"margin: 6px 0 12px 0; padding-left: 24px; line-height: 1.6; color: %1;\">\n").arg(fgText);
            }
            out += QString("  <li style=\"margin-bottom: 4px;\">%1</li>\n").arg(processInline(oMatch.captured(1)));
            continue;
        } else {
            flushList();
        }

        // 7. Regular blockquotes
        if (trimmed.startsWith('>')) {
            QString content = trimmed.mid(1).trimmed();
            out += QString("<blockquote style=\"border-left: 3px solid %1; margin: 10px 0; padding: 4px 14px; color: %2; font-style: italic;\">%3</blockquote>\n")
                .arg(linkCol, fgMuted, processInline(content));
            continue;
        }

        // 8. Blank line / Empty paragraph
        if (trimmed.isEmpty()) {
            continue;
        }

        // 9. Standard body paragraph
        out += QString("<p style=\"margin: 0 0 10px 0; line-height: 1.6;\">%1</p>\n").arg(processInline(trimmed));
    }

    flushList();
    flushTable();
    flushAlert();

    if (inCodeBlock) {
        inCodeBlock = false;
        if (codeBlockLang == "mermaid") {
            QString diag = renderMermaidDiagram(codeLines);
            if (!diag.isEmpty()) {
                out += diag;
            }
        }
        if (out.isEmpty() || !out.endsWith("</table>\n")) {
            QString escapedCode;
            for (const QString& cl : codeLines) {
                QString esc = cl;
                esc.replace('&', "&amp;");
                esc.replace('<', "&lt;");
                esc.replace('>', "&gt;");
                escapedCode += esc + "\n";
            }
            if (escapedCode.endsWith('\n')) escapedCode.chop(1);
            out += QString(
                "<table width=\"100%\" style=\"background-color: %1; border: 1px solid %2; border-collapse: collapse; margin: 12px 0;\">\n"
                "  <tr><td style=\"background-color: %1; padding: 10px 14px;\">\n"
                "    <pre style=\"margin: 0; font-family: Consolas, monospace; font-size: 12px; color: %3; line-height: 1.45; white-space: pre-wrap;\">%4</pre>\n"
                "  </td></tr>\n"
                "</table>\n"
            ).arg(preBg, preBorder, preFg, escapedCode);
        }
        codeLines.clear();
        codeBlockLang.clear();
    }

    out += "</body></html>";
    return out;
}

void HelpManager::initializeCatalog()
{
    initializeCatalogDspProt();
    initializeCatalogLogic();
    initializeCatalogMemory();
    initializeCatalogMath();
    initializeCatalogIo();
}
