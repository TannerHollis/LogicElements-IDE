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
        html += QString("<pre style='background-color: %1; border: 1px solid %2; border-radius: 4px; padding: 8px 12px; font-family: Consolas; font-size: 11px; color: %3;'>%4</pre>")
            .arg(codeBg, borderCol, fgText, info.exampleJson.toHtmlEscaped());
        html += "</div>";
    }

    // Lowered Bytecode Disassembly Example
    if (!info.exampleDisasm.isEmpty()) {
        html += "<div style='margin-bottom: 16px;'>";
        html += QString("<h3 style='color: %1; margin: 0 0 6px 0; font-size: 14px;'>Lowered VM Bytecode Disassembly (-O0)</h3>").arg(accentCol);
        html += QString("<pre style='background-color: %1; border: 1px solid %2; border-radius: 4px; padding: 8px 12px; font-family: Consolas; font-size: 11px; color: %3;'>%4</pre>")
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
                codeLines.clear();
            } else {
                inCodeBlock = false;
                QString escapedCode;
                for (const QString& cl : codeLines) {
                    QString esc = cl;
                    esc.replace('&', "&amp;");
                    esc.replace('<', "&lt;");
                    esc.replace('>', "&gt;");
                    escapedCode += esc + "\n";
                }
                out += QString(
                    "<pre style=\"background-color: %1; border: 1px solid %2; border-radius: 5px; padding: 10px 14px; font-family: Consolas, monospace; font-size: 12px; color: %3; line-height: 1.45; margin: 12px 0; white-space: pre-wrap;\"><code>%4</code></pre>\n"
                ).arg(preBg, preBorder, preFg, escapedCode.trimmed());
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

    out += "</body></html>";
    return out;
}

void HelpManager::initializeCatalog()
{
    // =========================================================================
    // 1. Protection & Control Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "OVERCURRENT_51";
        d.displayName = "Inverse Overcurrent (51)";
        d.category = "Protection & Control";
        d.standard = "ANSI 51";
        d.summary = "ANSI/IEEE 51 inverse-time complex phasor overcurrent trip element";
        d.detailedDescription = "IEC/IEEE inverse-time overcurrent element (ANSI 51). Evaluates complex phasor current magnitude against pickup threshold and integrates operate/reset time curves. Features directional enable gating: the enable input is AND'd with the pickup evaluation before the timing accumulator. Only an enabled element with per-unit current M > 1 accrues operate time; otherwise it cools along the reset curve and cannot trip.";
        d.formulaOrTiming = 
            "t_operate = time_dial * (A / (M^p - 1) + B),   M = |i_c| / pickup  (for M > 1)\n"
            "t_reset   = time_dial * (4.6 / (1 - M^2))                          (for M < 1)\n"
            "Trip condition: Cumulative integral of (dt / t_operate) >= 1.0";
        d.inputs = {
            {"Current", "Complex Phasor", "Complex phasor input (i_c); magnitude drives inverse-time curve"},
            {"Enable", "Bool", "Directional / supervisory enable. When FALSE, cools along reset curve and never trips"}
        };
        d.outputs = {
            {"Trip", "Bool", "Trip command signal (TRUE when cumulative operate accumulator reaches 1.0)"}
        };
        d.parameters = {
            {"pickup", "Float", "5.0", "Current pickup threshold in primary Amperes (|i_c| > pickup triggers timing)"},
            {"time_dial", "Float", "1.0", "Time dial multiplier scaling operating and reset curves"},
            {"curve_type", "String", "IEC Very Inverse", "Standard curve selection: IEC Normal, IEC Very, IEC Extreme, IEEE Moderate, IEEE Very, IEEE Extreme"},
            {"curve_a", "Float", "13.5", "Custom curve parameter A (used when curve_type is Custom)"},
            {"curve_b", "Float", "0.0", "Custom curve parameter B (used when curve_type is Custom)"},
            {"curve_p", "Float", "1.0", "Custom curve exponent parameter p (used when curve_type is Custom)"},
            {"reset_time_s", "Float", "0.1", "Minimum cool-down / electromechanical reset time constant in seconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "overcurrent--overcurrent_51";
        d.exampleJson = "{\n  \"name\": \"OC51_PhaseA\",\n  \"type\": \"OVERCURRENT_51\",\n  \"pickup\": 600.0,\n  \"time_dial\": 1.0,\n  \"curve_type\": \"IEC_VERY\"\n}";
        d.exampleDisasm = "[0000]  OVERCURRENT_51 BLK[0]  -> 2->1 [CMPLX[0] | T_BOOL[0] | T_BOOL[1]]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PID";
        d.displayName = "PID Controller";
        d.category = "DSP & Filtering";
        d.standard = "Control";
        d.summary = "Proportional-Integral-Derivative closed-loop feedback controller with anti-windup clamping";
        d.detailedDescription = "Industrial PID feedback controller with configurable proportional (Kp), integral (Ki), and derivative (Kd) terms. Includes output limit clamping and integrator anti-windup protection.";
        d.formulaOrTiming = "u(t) = Kp * e(t) + Ki * integral(e(t) dt) + Kd * de(t)/dt\nClamped to: out_min <= u(t) <= out_max";
        d.inputs = {
            {"Setpoint", "Float", "Target reference setpoint (SP)"},
            {"ProcessValue", "Float", "Measured process feedback variable (PV)"}
        };
        d.outputs = {
            {"ControlOutput", "Float", "Clamped control effort output variable (MV)"}
        };
        d.parameters = {
            {"kp", "Float", "1.0", "Proportional gain coefficient"},
            {"ki", "Float", "0.0", "Integral gain coefficient"},
            {"kd", "Float", "0.0", "Derivative gain coefficient"},
            {"out_min", "Float", "0.0", "Minimum allowable control output clamp"},
            {"out_max", "Float", "100.0", "Maximum allowable control output clamp"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleJson = "{\n  \"name\": \"PID1\",\n  \"type\": \"PID\",\n  \"kp\": 2.5,\n  \"ki\": 0.1,\n  \"kd\": 0.05,\n  \"out_min\": 0.0,\n  \"out_max\": 100.0\n}";
        d.exampleDisasm = "[0000]  PID            FLOAT[0]     FLOAT[1]     -> T_FLOAT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIFF_87";
        d.displayName = "Differential Protection (87)";
        d.category = "Protection & Control";
        d.standard = "ANSI 87";
        d.summary = "ANSI 87 multi-phasor percentage differential relay with dual-slope restraint";
        d.detailedDescription = "Evaluates operate current (vector sum of phasors) against restraint current (scalar average or maximum magnitude). Features dual-slope restraint characteristic with knee point to prevent false trips during CT saturation or external through-faults.";
        d.formulaOrTiming = 
            "I_operate   = |sum(I_k)|\n"
            "I_restraint = (sum(|I_k|)) / 2\n"
            "Trip threshold: o87p + (I_rst < irs1 ? slp1 * I_rst : slp1 * irs1 + slp2 * (I_rst - irs1))";
        d.inputs = {
            {"PhasorA", "Complex Phasor", "Primary winding complex phasor current"},
            {"PhasorB", "Complex Phasor", "Secondary winding complex phasor current (with phase compensation applied)"}
        };
        d.outputs = {
            {"Trip", "Bool", "Differential trip boolean output"}
        };
        d.parameters = {
            {"o87p", "Float", "0.3", "Minimum differential pickup current (per unit)"},
            {"slp1", "Float", "0.25", "Slope 1 restraint percentage (for normal load and minor through-faults)"},
            {"irs1", "Float", "1.5", "Restraint current knee point between slope 1 and slope 2"},
            {"slp2", "Float", "0.60", "Slope 2 restraint percentage (for high-current through-fault CT saturation)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIST_21";
        d.displayName = "Distance Relay (21)";
        d.category = "Protection & Control";
        d.standard = "ANSI 21";
        d.summary = "ANSI 21 distance / impedance protection element with Mho and Quad zones";
        d.detailedDescription = "Calculates apparent loop impedance Z = V / I and compares against reach settings on the complex R-X impedance plane. Supports memory voltage polarization for zero-voltage close-in faults.";
        d.formulaOrTiming = "Apparent Impedance Z = V_phase / I_phase\nTrip if Z falls inside Mho circle or quadrilateral boundary";
        d.inputs = {
            {"Voltage", "Complex Phasor", "Line voltage phasor (V)"},
            {"Current", "Complex Phasor", "Line current phasor (I)"}
        };
        d.outputs = {
            {"Trip", "Bool", "Distance zone trip boolean signal"}
        };
        d.parameters = {
            {"reach", "Float", "10.0", "Zone positive-sequence reach impedance (Ohms)"},
            {"line_angle", "Float", "75.0", "Transmission line characteristic angle in degrees"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASOR_1P";
        d.displayName = "1P Phasor Extraction";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "Dynamic DFT sliding window phasor magnitude and angle extraction with self-sync";
        d.detailedDescription = "Extracts continuous fundamental frequency complex phasor (magnitude and phase angle) from raw instantaneous ADC voltage or current samples using a discrete Fourier transform sliding window. Supports dynamic frequency tracking via the Freq input and optional reference alignment.";
        d.formulaOrTiming = "X = (2/N) * sum( x[k] * exp(-j * 2*pi*k / N) ) for k = 0..N-1\nDFT window N is dynamically scaled by Freq input (N = Fs / Freq)";
        d.inputs = {
            {"Sample", "Float", "Instantaneous input sample from ADC or signal generator"},
            {"Sync", "Complex Phasor", "Optional reference phasor for phase alignment / sync"},
            {"Freq", "Float", "Measured system frequency in Hz (dynamically scales DFT window)"}
        };
        d.outputs = {
            {"Phasor", "Complex Phasor", "Extracted fundamental complex phasor"}
        };
        d.parameters = {
            {"samples_per_cycle", "Integer", "16", "Nominal samples per power cycle (DFT buffer size, default 16)"},
            {"self_sync", "Bool", "false", "When true, output angle is 0-degree self-referenced; when false, referenced to Sync"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASOR_3P";
        d.displayName = "3P Phasor Extraction";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "3-Phase simultaneous dynamic sliding window phasor extraction";
        d.detailedDescription = "Processes 3-phase instantaneous samples (Sa, Sb, Sc) simultaneously to extract three synchronized fundamental complex phasors with dynamic frequency tracking and shared reference alignment.";
        d.inputs = {
            {"Sa", "Float", "Phase A instantaneous sample"},
            {"Sb", "Float", "Phase B instantaneous sample"},
            {"Sc", "Float", "Phase C instantaneous sample"},
            {"Sync", "Complex Phasor", "Common reference phasor for 3-phase synchronization"},
            {"Freq", "Float", "System frequency in Hz for dynamic DFT scaling"}
        };
        d.outputs = {
            {"Pa", "Complex Phasor", "Phase A fundamental complex phasor"},
            {"Pb", "Complex Phasor", "Phase B fundamental complex phasor"},
            {"Pc", "Complex Phasor", "Phase C fundamental complex phasor"}
        };
        d.parameters = {
            {"samples_per_cycle", "Integer", "16", "Nominal samples per power cycle (DFT buffer size, default 16)"},
            {"self_sync", "Bool", "false", "When true, output angles are 0-degree self-referenced; when false, referenced to Sync"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FREQ_EST";
        d.displayName = "Frequency Estimator";
        d.category = "Protection & Control";
        d.standard = "Grid / 81";
        d.summary = "Power grid system frequency estimator from waveform zero crossings (ANSI 81)";
        d.detailedDescription = "Measures power grid frequency by tracking waveform zero crossings with Schmitt-trigger hysteresis, sub-sample interpolation, and digital smoothing. Emits calculated system frequency in Hertz and a Lock validity flag.";
        d.inputs = {
            {"Sample", "Float", "Input AC voltage or current waveform instantaneous sample"}
        };
        d.outputs = {
            {"Freq", "Float", "Estimated system fundamental frequency in Hz"},
            {"Lock", "Bool", "True when tracking is locked within valid bounds [min_freq, max_freq]"}
        };
        d.parameters = {
            {"nominal_freq_hz", "Float", "60.0", "Fallback center frequency on loss of signal (50.0 or 60.0 Hz)"},
            {"hysteresis", "Float", "0.05", "Schmitt-trigger zero-crossing noise deadband threshold"},
            {"min_freq_hz", "Float", "45.0", "Minimum valid frequency cutoff"},
            {"max_freq_hz", "Float", "65.0", "Maximum valid frequency cutoff"},
            {"filter_alpha", "Float", "0.0", "Output smoothing filter factor (0.0 = unfiltered, 1.0 = heavy smoothing)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SYM_COMP";
        d.displayName = "Symmetrical Components";
        d.category = "Protection & Control";
        d.standard = "Power / Fortescue";
        d.summary = "Fortescue symmetrical component sequence phasor decomposition (V1, V2, V0)";
        d.detailedDescription = "Decomposes unbalanced 3-phase complex phasors into Positive Sequence (V1), Negative Sequence (V2), and Zero Sequence (V0) components.";
        d.formulaOrTiming = 
            "V0 = (Va + Vb + Vc) / 3\n"
            "V1 = (Va + a*Vb + a^2*Vc) / 3   where a = exp(j*120 deg)\n"
            "V2 = (Va + a^2*Vb + a*Vc) / 3";
        d.inputs = {
            {"Va", "Complex Phasor", "Phase A complex phasor"},
            {"Vb", "Complex Phasor", "Phase B complex phasor"},
            {"Vc", "Complex Phasor", "Phase C complex phasor"}
        };
        d.outputs = {
            {"V1_pos", "Complex Phasor", "Positive-sequence phasor"},
            {"V2_neg", "Complex Phasor", "Negative-sequence phasor"},
            {"V0_zero", "Complex Phasor", "Zero-sequence phasor"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASE_COMP";
        d.displayName = "Phase Compensation";
        d.category = "Protection & Control";
        d.standard = "SEL Matrix";
        d.summary = "Transformer vector group phase and zero-sequence compensation matrix";
        d.detailedDescription = "Applies transformer vector group phase shifts (indices 1 to 12) to compensate for delta-wye winding angular shifts in differential protection.";
        d.inputs = {
            {"PhasorIn", "Complex Phasor", "Input complex phasor"}
        };
        d.outputs = {
            {"PhasorOut", "Complex Phasor", "Compensated complex phasor"}
        };
        d.parameters = {
            {"compensation", "Integer", "1", "Compensation matrix index (1-12 matching SEL relay standards)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 2. Logic Gates & Edge Detectors
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "AND";
        d.displayName = "AND Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical AND gate (True only if all inputs are True)";
        d.formulaOrTiming = "out = in1 AND in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Resulting boolean value"} };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  AND            DIN[0]       DIN[1]       -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "OR";
        d.displayName = "OR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical OR gate (True if any input is True)";
        d.formulaOrTiming = "out = in1 OR in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Resulting boolean value"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NOT";
        d.displayName = "NOT Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical inverter (inverts input boolean signal)";
        d.formulaOrTiming = "out = NOT in";
        d.inputs = { {"in", "Bool", "Signal to invert"} };
        d.outputs = { {"out", "Bool", "Inverted boolean output"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "XOR";
        d.displayName = "XOR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Exclusive OR gate (True when inputs differ)";
        d.formulaOrTiming = "out = in1 XOR in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Result of exclusive-OR"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NAND";
        d.displayName = "NAND Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Negated AND gate";
        d.formulaOrTiming = "out = NOT (in1 AND in2)";
        d.inputs = { {"in1", "Bool", "Input 1"}, {"in2", "Bool", "Input 2"} };
        d.outputs = { {"out", "Bool", "Result of NAND"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NOR";
        d.displayName = "NOR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Negated OR gate";
        d.formulaOrTiming = "out = NOT (in1 OR in2)";
        d.inputs = { {"in1", "Bool", "Input 1"}, {"in2", "Bool", "Input 2"} };
        d.outputs = { {"out", "Bool", "Result of NOR"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MUX";
        d.displayName = "Multiplexer";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "2-to-1 data multiplexer based on boolean selector";
        d.formulaOrTiming = "out = (sel ? in1 : in0)";
        d.inputs = {
            {"sel", "Bool", "Selection input (0 selects in0, 1 selects in1)"},
            {"in0", "Any", "Input selected when sel is FALSE"},
            {"in1", "Any", "Input selected when sel is TRUE"}
        };
        d.outputs = { {"out", "Any", "Selected data output"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RTRIG";
        d.displayName = "Rising Edge (R_TRIG)";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Detects low-to-high transition and emits a single-scan pulse";
        d.formulaOrTiming = "Q = (CLK AND NOT prev_CLK); prev_CLK = CLK;";
        d.inputs = { {"CLK", "Bool", "Input clock signal"} };
        d.outputs = { {"Q", "Bool", "Single scan pulse on rising transition"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FTRIG";
        d.displayName = "Falling Edge (F_TRIG)";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Detects high-to-low transition and emits a single-scan pulse";
        d.formulaOrTiming = "Q = (NOT CLK AND prev_CLK); prev_CLK = CLK;";
        d.inputs = { {"CLK", "Bool", "Input clock signal"} };
        d.outputs = { {"Q", "Bool", "Single scan pulse on falling transition"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Latch";
        d.displayName = "SR Latch";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Set/Reset bistable latch with reset dominance";
        d.formulaOrTiming = "Q = (Set OR prev_Q) AND NOT Reset";
        d.inputs = {
            {"Set", "Bool", "Set input (forces output high)"},
            {"Reset", "Bool", "Reset input (forces output low with priority)"}
        };
        d.outputs = { {"Q", "Bool", "Latched output state"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 3. Timers & Counters
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "TON";
        d.displayName = "On-Delay Timer (TON)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Delays output activation until input has remained TRUE for preset time";
        d.formulaOrTiming = "Q goes TRUE after IN has been continuously TRUE for preset_ms milliseconds";
        d.inputs = {
            {"IN", "Bool", "Timer enable input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Timer output (TRUE when elapsed time >= preset)"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Default preset duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  TON            TIMER[0]     DIN[0]       1000 -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TOF";
        d.displayName = "Off-Delay Timer (TOF)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Extends output activation for preset time after input transitions to FALSE";
        d.inputs = {
            {"IN", "Bool", "Timer trigger input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Timer output (holds TRUE for preset_ms after IN goes low)"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Preset hold duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TP";
        d.displayName = "Pulse Timer (TP)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Emits a fixed-duration pulse of preset_ms when triggered by rising edge";
        d.inputs = {
            {"IN", "Bool", "Rising edge trigger input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Fixed-width pulse output"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Pulse duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTU";
        d.displayName = "Count Up (CTU)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Increments count value on rising edge of CU up to preset limit PV";
        d.inputs = {
            {"CU", "Bool", "Count-up rising edge trigger"},
            {"R", "Bool", "Reset input (resets count to 0)"},
            {"PV", "Integer", "Optional runtime preset value"}
        };
        d.outputs = {
            {"Q", "Bool", "Count threshold reached boolean flag"},
            {"CV", "Integer", "Current accumulated count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset count threshold"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTD";
        d.displayName = "Count Down (CTD)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Decrements count value on rising edge of CD down to zero";
        d.inputs = {
            {"CD", "Bool", "Count-down rising edge trigger"},
            {"LD", "Bool", "Load input (loads preset into CV)"},
            {"PV", "Integer", "Optional runtime preset value"}
        };
        d.outputs = {
            {"Q", "Bool", "TRUE when count reaches 0"},
            {"CV", "Integer", "Current count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset load count value"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTUD";
        d.displayName = "Up/Down Counter (CTUD)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Bi-directional up/down counter with independent count and reset inputs";
        d.inputs = {
            {"CU", "Bool", "Count-up trigger"},
            {"CD", "Bool", "Count-down trigger"},
            {"R", "Bool", "Reset to 0"},
            {"LD", "Bool", "Load preset"}
        };
        d.outputs = {
            {"QU", "Bool", "High when CV >= PV"},
            {"QD", "Bool", "High when CV <= 0"},
            {"CV", "Integer", "Current count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset count limit"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 4. Arithmetic & Comparison Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "ADD";
        d.displayName = "Add (ADD)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Addition of two numeric operands (a + b)";
        d.inputs = { {"a", "Float/Int", "First addend"}, {"b", "Float/Int", "Second addend"} };
        d.outputs = { {"out", "Float/Int", "Sum (a + b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SUB";
        d.displayName = "Subtract (SUB)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Subtraction of two numeric operands (a - b)";
        d.inputs = { {"a", "Float/Int", "Minuend"}, {"b", "Float/Int", "Subtrahend"} };
        d.outputs = { {"out", "Float/Int", "Difference (a - b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MUL";
        d.displayName = "Multiply (MUL)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Multiplication of two numeric operands (a * b)";
        d.inputs = { {"a", "Float/Int", "Multiplicand"}, {"b", "Float/Int", "Multiplier"} };
        d.outputs = { {"out", "Float/Int", "Product (a * b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIV";
        d.displayName = "Divide (DIV)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Division of two numeric operands (a / b) with zero-division safeguard";
        d.inputs = { {"a", "Float/Int", "Numerator"}, {"b", "Float/Int", "Denominator"} };
        d.outputs = { {"out", "Float/Int", "Quotient (a / b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SCALE";
        d.displayName = "Linear Scaler";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Linear interpolation mapping from [in_min, in_max] to [out_min, out_max]";
        d.formulaOrTiming = "out = out_min + (x - in_min) * (out_max - out_min) / (in_max - in_min)";
        d.inputs = { {"in", "Float", "Input raw value to scale"} };
        d.outputs = { {"out", "Float", "Scaled engineering unit output"} };
        d.parameters = {
            {"in_min", "Float", "0.0", "Input domain minimum (e.g. 0)"},
            {"in_max", "Float", "4095.0", "Input domain maximum (e.g. 4095 for 12-bit ADC)"},
            {"out_min", "Float", "0.0", "Output range minimum (e.g. 0.0 A)"},
            {"out_max", "Float", "100.0", "Output range maximum (e.g. 100.0 A)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CLAMP";
        d.displayName = "Clamp / Limiter";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Restricts an input value within configurable lower and upper bounds";
        d.formulaOrTiming = "out = min(max(in, min_val), max_val)";
        d.inputs = { {"in", "Float", "Input value to bound"} };
        d.outputs = { {"out", "Float", "Clamped result"} };
        d.parameters = {
            {"min_val", "Float", "0.0", "Lower clamping bound"},
            {"max_val", "Float", "100.0", "Upper clamping bound"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_GT";
        d.displayName = "Greater Than (>)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is strictly greater than operand b (a > b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a > b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_LT";
        d.displayName = "Less Than (<)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is strictly less than operand b (a < b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a < b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_EQ";
        d.displayName = "Equal (==)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates equality between two operands (a == b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a == b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 5. Signal Conditioning & DSP Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "LPF";
        d.displayName = "Low-Pass Filter (LPF)";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Filter";
        d.summary = "First-order discrete low-pass exponential filter (EWMA)";
        d.formulaOrTiming = "y[n] = y[n-1] + alpha * (x[n] - y[n-1])   (0.0 <= alpha <= 1.0)";
        d.inputs = {
            {"in", "Float", "Raw input signal (x)"},
            {"alpha", "Float", "Optional dynamic smoothing factor override (0.0 to 1.0)"}
        };
        d.outputs = { {"out", "Float", "Smoothed low-pass filtered output"} };
        d.parameters = {
            {"alpha", "Float", "0.1", "Smoothing factor alpha (lower = heavier filtering, higher = faster response)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "BIQUAD";
        d.displayName = "Biquad IIR Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP / IIR";
        d.summary = "Second-order Direct Form II IIR digital biquad filter";
        d.formulaOrTiming = "w[n] = x[n] - a1*w[n-1] - a2*w[n-2]\ny[n] = b0*w[n] + b1*w[n-1] + b2*w[n-2]";
        d.inputs = { {"in", "Float", "Input discrete signal sample"} };
        d.outputs = { {"out", "Float", "Filtered output sample"} };
        d.parameters = {
            {"b0", "Float", "1.0", "Numerator direct feedforward coefficient b0"},
            {"b1", "Float", "0.0", "Numerator 1-sample delay coefficient b1"},
            {"b2", "Float", "0.0", "Numerator 2-sample delay coefficient b2"},
            {"a1", "Float", "0.0", "Denominator 1-sample feedback coefficient a1"},
            {"a2", "Float", "0.0", "Denominator 2-sample feedback coefficient a2"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FIR_FILTER";
        d.displayName = "FIR Filter";
        d.category = "DSP & Filtering";
        d.standard = "DSP / FIR";
        d.summary = "Variable-length Finite Impulse Response filter with windowed-sinc synthesis";
        d.formulaOrTiming = "y[n] = sum(h[k] * x[n - k]) for k=0..taps-1";
        d.inputs = { {"in", "Float", "Input discrete signal sample"} };
        d.outputs = { {"out", "Float", "Filtered output sample"} };
        d.parameters = {
            {"taps", "Integer", "16", "Number of filter taps / impulse response length (2..128)"},
            {"coefficients", "String", "", "Comma-separated list of tap weights h[0]..h[N-1]"},
            {"filter_type", "String", "Lowpass", "Filter characteristic: Lowpass, Highpass, Bandpass, Bandstop, Moving Average, Custom"},
            {"cutoff_hz", "Float", "100.0", "Primary cutoff frequency in Hertz"},
            {"cutoff2_hz", "Float", "200.0", "Secondary cutoff frequency in Hertz (for Bandpass/Bandstop)"},
            {"window_type", "String", "Hamming", "Windowing function: Rectangular, Hann, Hamming, Blackman"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MOVING_AVG";
        d.displayName = "Moving Average";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Sliding circular window boxcar average filter";
        d.formulaOrTiming = "y[n] = (1 / window_size) * sum(x[n - k]) for k=0..window_size-1";
        d.inputs = { {"in", "Float", "Input signal sample"} };
        d.outputs = { {"out", "Float", "Averaged output signal"} };
        d.parameters = {
            {"window_size", "Integer", "8", "Number of historical samples in the moving average buffer (1..64)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RATE_LIMITER";
        d.displayName = "Rate Limiter";
        d.category = "Signal Conditioning";
        d.standard = "Control";
        d.summary = "Slew rate limiter restricting maximum rising and falling rate of change per scan cycle";
        d.inputs = { {"in", "Float", "Demanded target value"} };
        d.outputs = { {"out", "Float", "Rate-bounded output trajectory"} };
        d.parameters = {
            {"rising_rate", "Float", "1.0", "Maximum positive change permitted per scan cycle"},
            {"falling_rate", "Float", "1.0", "Maximum negative change permitted per scan cycle"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RMS";
        d.displayName = "RMS Extractor";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Root-Mean-Square calculation over a sliding circular window buffer";
        d.formulaOrTiming = "RMS = sqrt( (1 / window_size) * sum(x[k]^2) )";
        d.inputs = { {"in", "Float", "AC signal waveform sample"} };
        d.outputs = { {"out", "Float", "Continuous True RMS magnitude"} };
        d.parameters = {
            {"window_size", "Integer", "16", "Sliding window buffer size in discrete samples (1..128)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DEADBAND";
        d.displayName = "Deadband Filter";
        d.category = "Signal Conditioning";
        d.standard = "Control";
        d.summary = "Deadband suppression filter eliminating sensor noise jitter around zero or center baseline";
        d.inputs = { {"in", "Float", "Input signal"} };
        d.outputs = { {"out", "Float", "Output signal with center deadband suppressed"} };
        d.parameters = {
            {"threshold", "Float", "0.0", "Deadband half-width threshold around center"},
            {"center", "Float", "0.0", "Nominal center reference baseline value"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 6. Board I/O & Memory Registers
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "DigitalInput";
        d.displayName = "Digital Input";
        d.category = "Board I/O";
        d.standard = "Microcontroller GPIO";
        d.summary = "Physical digital input pin reading from MCU GPIO (%I0, %I1, ...)";
        d.detailedDescription = "Defines a physical digital input channel mapped to hardware microcontroller GPIO. Evaluated every PLC scan before logic execution.";
        d.outputs = { {"out", "Bool", "Live hardware GPIO state"} };
        d.parameters = {
            {"address", "String", "%I0", "Microcontroller hardware input address"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "(no instruction emitted — defines source address for consumers)";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DigitalOutput";
        d.displayName = "Digital Output";
        d.category = "Board I/O";
        d.standard = "Microcontroller GPIO";
        d.summary = "Physical digital output pin driving MCU GPIO relay or transistor (%Q0, %Q1, ...)";
        d.detailedDescription = "Writes calculated boolean logic state to physical microcontroller GPIO pin at the end of each scan.";
        d.inputs = { {"in", "Bool", "Boolean value to flush to physical hardware pin"} };
        d.parameters = {
            {"address", "String", "%Q0", "Microcontroller hardware output address"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  MOVE           DIN[0]       -            -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "AnalogInput";
        d.displayName = "Analog Input";
        d.category = "Board I/O";
        d.standard = "Microcontroller ADC";
        d.summary = "Physical analog input channel reading from MCU ADC (AIN0, AIN1, ...)";
        d.detailedDescription = "Reads analog voltage from microcontroller ADC converter. Supports automatic linear scaling to engineering units directly at the compiler level.";
        d.outputs = { {"out", "Float", "Analog measurement scaled to engineering units"} };
        d.parameters = {
            {"channel", "String", "AIN0", "Hardware ADC channel index"},
            {"raw_min", "Float", "0.0", "ADC raw minimum count"},
            {"raw_max", "Float", "4095.0", "ADC raw maximum count (e.g. 4095 for 12-bit ADC)"},
            {"scale_min", "Float", "0.0", "Engineering unit minimum (e.g. 0.0 V)"},
            {"scale_max", "Float", "10.0", "Engineering unit maximum (e.g. 10.0 V)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "AnalogOutput";
        d.displayName = "Analog Output";
        d.category = "Board I/O";
        d.standard = "Microcontroller DAC";
        d.summary = "Physical analog output channel driving MCU DAC or filtered PWM (AOUT0, AOUT1, ...)";
        d.detailedDescription = "Drives analog voltage output from microcontroller digital-to-analog converter (DAC). Accepts floating-point values from math and filter blocks.";
        d.inputs = { {"in", "Float", "Analog signal value to write to DAC"} };
        d.parameters = {
            {"channel", "String", "AOUT0", "Hardware DAC channel index"},
            {"safe_value", "Float", "0.0", "Fallback analog output value on safe-state or communication fault"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "BoolRegister";
        d.displayName = "Bool Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Coil (%M)";
        d.summary = "Named boolean memory register / internal coil (%M0, %M1, ...)";
        d.inputs = { {"in", "Bool", "Input value to store in register"} };
        d.outputs = { {"out", "Bool", "Stored boolean register value"} };
        d.parameters = {
            {"address", "String", "%M0", "Internal memory bit address"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FloatRegister";
        d.displayName = "Float Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Register (%R)";
        d.summary = "Named float memory register (%R0, %R1, ...)";
        d.inputs = { {"in", "Float", "Input float value to store in register"} };
        d.outputs = { {"out", "Float", "Stored float register value"} };
        d.parameters = {
            {"address", "String", "%R0", "Internal float register address"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Constant";
        d.displayName = "Constant";
        d.category = "Registers & Memory";
        d.standard = "Literal";
        d.summary = "Literal numeric or boolean constant injected directly into bytecode operands";
        d.outputs = { {"out", "Float/Int/Bool", "Literal constant value"} };
        d.parameters = {
            {"value", "Float", "0.0", "Constant numeric or boolean literal value"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 7. Communication & Hardware Peripherals
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "I2C";
        d.displayName = "I2C Master";
        d.category = "Communication & Peripherals";
        d.standard = "Hardware Bus";
        d.summary = "Hardware I2C bus master peripheral communication block";
        d.inputs = { {"Trigger", "Bool", "Initiate I2C transfer on rising edge"} };
        d.outputs = {
            {"Success", "Bool", "True if transaction acknowledged by peripheral"},
            {"DataByte0", "Integer", "Received data byte"}
        };
        d.parameters = {
            {"bus_address", "String", "0x68", "7-bit hexadecimal I2C device address"},
            {"register_address", "String", "0x00", "Internal device register address"},
            {"read_length", "Integer", "1", "Number of bytes to read"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SPI";
        d.displayName = "SPI Master";
        d.category = "Communication & Peripherals";
        d.standard = "Hardware Bus";
        d.summary = "Hardware SPI synchronous serial peripheral communication block";
        d.inputs = {
            {"Trigger", "Bool", "Initiate transfer"},
            {"TxData", "Integer", "Data byte or word to transmit"}
        };
        d.outputs = {
            {"RxData", "Integer", "Received data byte or word"},
            {"Done", "Bool", "Transfer completed flag"}
        };
        d.parameters = {
            {"chip_select", "Integer", "0", "Hardware chip select / slave select pin index"},
            {"baudrate_hz", "Integer", "1000000", "SPI clock frequency in Hertz"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 8. Unary Arithmetic
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "NEG";
        d.displayName = "Negate (NEG)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Arithmetic negation of a numeric value (unary minus)";
        d.formulaOrTiming = "out = -in";
        d.inputs = { {"in", "Float/Int", "Value to negate"} };
        d.outputs = { {"out", "Float/Int", "Negated result (-in)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ABS";
        d.displayName = "Absolute Value (ABS)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Computes the absolute (unsigned magnitude) value of a numeric input";
        d.formulaOrTiming = "out = |in|";
        d.inputs = { {"in", "Float/Int", "Input value (positive or negative)"} };
        d.outputs = { {"out", "Float/Int", "Absolute magnitude of in"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MIN";
        d.displayName = "Minimum (MIN)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Returns the smaller of two numeric operands";
        d.formulaOrTiming = "out = min(a, b)";
        d.inputs = { {"a", "Float/Int", "First operand"}, {"b", "Float/Int", "Second operand"} };
        d.outputs = { {"out", "Float/Int", "Minimum of a and b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MAX";
        d.displayName = "Maximum (MAX)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Returns the larger of two numeric operands";
        d.formulaOrTiming = "out = max(a, b)";
        d.inputs = { {"a", "Float/Int", "First operand"}, {"b", "Float/Int", "Second operand"} };
        d.outputs = { {"out", "Float/Int", "Maximum of a and b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 9. Missing Comparison Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "CMP_GE";
        d.displayName = "Greater Than or Equal (>=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is greater than or equal to operand b (a >= b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a >= b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_LE";
        d.displayName = "Less Than or Equal (<=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is less than or equal to operand b (a <= b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a <= b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_NE";
        d.displayName = "Not Equal (!=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates inequality between two operands (a != b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a != b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 10. Complex Arithmetic
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "CADD";
        d.displayName = "Complex Add (CADD)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Vector addition of two complex phasors in rectangular form";
        d.formulaOrTiming = "out = (a.re + b.re) + j*(a.im + b.im)";
        d.inputs = {
            {"a", "Complex Phasor", "First complex phasor operand"},
            {"b", "Complex Phasor", "Second complex phasor operand"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor sum"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CSUB";
        d.displayName = "Complex Subtract (CSUB)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Vector subtraction of two complex phasors in rectangular form";
        d.formulaOrTiming = "out = (a.re - b.re) + j*(a.im - b.im)";
        d.inputs = {
            {"a", "Complex Phasor", "Minuend complex phasor"},
            {"b", "Complex Phasor", "Subtrahend complex phasor"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor difference"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMUL";
        d.displayName = "Complex Multiply (CMUL)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Multiplication of two complex phasors (convolution in frequency domain)";
        d.formulaOrTiming =
            "out.re = a.re*b.re - a.im*b.im\n"
            "out.im = a.re*b.im + a.im*b.re\n"
            "Equivalent to: |a|*|b| angle(a+b)";
        d.inputs = {
            {"a", "Complex Phasor", "First complex phasor factor"},
            {"b", "Complex Phasor", "Second complex phasor factor"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor product"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CDIV";
        d.displayName = "Complex Divide (CDIV)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Division of two complex phasors with zero-divisor safeguard";
        d.formulaOrTiming =
            "out = a / b  ==>  |a|/|b| angle(a-b)\n"
            "Guarded: returns 0+j0 when |b| == 0";
        d.inputs = {
            {"a", "Complex Phasor", "Dividend complex phasor"},
            {"b", "Complex Phasor", "Divisor complex phasor (must be non-zero)"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor quotient"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 11. Complex Coordinate Conversion
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "COMPLEX2POLAR";
        d.displayName = "Complex -> Polar";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Decomposes a complex phasor into separate magnitude and angle (polar) float outputs";
        d.formulaOrTiming = "magnitude = sqrt(re^2 + im^2),  angle_deg = atan2(im, re) * (180 / pi)";
        d.inputs = { {"in", "Complex Phasor", "Input rectangular complex phasor"} };
        d.outputs = {
            {"magnitude", "Float", "Phasor magnitude (absolute value)"},
            {"angle_deg", "Float", "Phasor angle in degrees (-180 to +180)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "COMPLEX2RECT";
        d.displayName = "Complex -> Rect";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Decomposes a complex phasor into separate real and imaginary float outputs";
        d.inputs = { {"in", "Complex Phasor", "Input complex phasor"} };
        d.outputs = {
            {"re", "Float", "Real (in-phase) component"},
            {"im", "Float", "Imaginary (quadrature) component"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RECT2COMPLEX";
        d.displayName = "Rect -> Complex";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Constructs a complex phasor from separate real and imaginary float inputs";
        d.inputs = {
            {"re", "Float", "Real (in-phase) component"},
            {"im", "Float", "Imaginary (quadrature) component"}
        };
        d.outputs = { {"out", "Complex Phasor", "Constructed complex phasor"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POLAR2COMPLEX";
        d.displayName = "Polar -> Complex";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Constructs a complex phasor from polar magnitude and angle (degrees)";
        d.formulaOrTiming = "re = mag * cos(angle_deg * pi/180),  im = mag * sin(angle_deg * pi/180)";
        d.inputs = {
            {"magnitude", "Float", "Phasor magnitude"},
            {"angle_deg", "Float", "Phasor angle in degrees"}
        };
        d.outputs = { {"out", "Complex Phasor", "Resulting rectangular complex phasor"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RECT2POLAR";
        d.displayName = "Rect -> Polar";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Converts two separate real/imaginary floats directly to magnitude and angle floats (no complex type)";
        d.formulaOrTiming = "mag = sqrt(re^2 + im^2),  angle_deg = atan2(im, re) * (180/pi)";
        d.inputs = {
            {"re", "Float", "Real component"},
            {"im", "Float", "Imaginary component"}
        };
        d.outputs = {
            {"magnitude", "Float", "Computed magnitude"},
            {"angle_deg", "Float", "Computed angle in degrees"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POLAR2RECT";
        d.displayName = "Polar -> Rect";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Converts polar magnitude and angle floats directly to separate real/imaginary outputs (no complex type)";
        d.formulaOrTiming = "re = mag * cos(angle_deg * pi/180),  im = mag * sin(angle_deg * pi/180)";
        d.inputs = {
            {"magnitude", "Float", "Phasor magnitude"},
            {"angle_deg", "Float", "Angle in degrees"}
        };
        d.outputs = {
            {"re", "Float", "Real component"},
            {"im", "Float", "Imaginary component"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 12. Phasor Shift (Protection / Control)
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "PHASOR_SHIFT";
        d.displayName = "Phasor Phase Shift";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "Rotates a complex phasor by a configurable angle offset in degrees";
        d.formulaOrTiming =
            "out = in * exp(j * shift_deg * pi / 180)\n"
            "Equivalent to: magnitude unchanged, angle = angle(in) + shift_deg";
        d.inputs = { {"in", "Complex Phasor", "Input complex phasor to rotate"} };
        d.outputs = { {"out", "Complex Phasor", "Phase-rotated output phasor"} };
        d.parameters = {
            {"shift_deg", "Float", "0.0", "Rotation angle to add in degrees (positive = leading, negative = lagging)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 13. Advanced DSP Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "WASHOUT";
        d.displayName = "Washout Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP / HPF";
        d.summary = "High-pass washout (DC blocking) filter — passes rate-of-change, removes steady-state offset";
        d.detailedDescription =
            "The washout filter is a discrete high-pass filter that removes the DC component and steady-state "
            "value from a signal, leaving only the transient or oscillatory component. It is widely used in "
            "power system stabilizers (PSS) and damping controllers to prevent integrator windup.";
        d.formulaOrTiming =
            "y[n] = alpha * (y[n-1] + x[n] - x[n-1])   (0.0 <= alpha <= 1.0)";
        d.inputs = { {"in", "Float", "Input signal with DC component"} };
        d.outputs = { {"out", "Float", "AC component of input with DC removed"} };
        d.parameters = {
            {"alpha", "Float", "0.95", "High-pass filter smoothing coefficient (0.0 to 1.0)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DERIVATIVE";
        d.displayName = "Derivative (dX/dt)";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Approximates the instantaneous rate of change (derivative) of an input signal with lowpass smoothing";
        d.formulaOrTiming =
            "raw = (x[n] - x[n-1]) * scan_rate * gain\n"
            "out = y[n-1] + alpha * (raw - y[n-1])   (filtered numerical derivative)";
        d.inputs = {
            {"in", "Float", "Input signal to differentiate (x)"},
            {"alpha", "Float", "Optional dynamic lowpass smoothing factor override (0.0 to 1.0)"}
        };
        d.outputs = { {"out", "Float", "Filtered rate of change output (dx/dt * gain)"} };
        d.parameters = {
            {"alpha", "Float", "0.8", "Lowpass smoothing factor (0.0 to 1.0; 1.0 = raw derivative)"},
            {"gain", "Float", "1.0", "Optional derivative gain / engineering unit multiplier"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PEAK_DETECTOR";
        d.displayName = "Peak Detector";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Tracks and holds the running peak (maximum absolute value) of a signal with configurable decay";
        d.formulaOrTiming =
            "if |in| >= peak: peak = |in|\n"
            "else: peak = peak * decay_rate   (exponential droop)";
        d.inputs = {
            {"in", "Float", "Input signal to envelope-detect"}
        };
        d.outputs = { {"out", "Float", "Running peak hold envelope value"} };
        d.parameters = {
            {"decay_rate", "Float", "0.995", "Per-scan decay multiplier (0.0 to 1.0; 1.0 = infinite hold)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MEDIAN_FILTER";
        d.displayName = "Median Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Sliding-window median filter for robust outlier and impulse noise rejection";
        d.detailedDescription =
            "Maintains a circular buffer of the last N samples and outputs their median value each scan. "
            "Highly effective at rejecting impulse noise and ADC glitches while preserving edges, unlike linear filters.";
        d.inputs = { {"in", "Float", "Raw noisy input signal"} };
        d.outputs = { {"out", "Float", "Median-filtered signal (outlier-robust)"} };
        d.parameters = {
            {"window_size", "Integer", "5", "Number of samples in the median window (odd values: 3..15)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ZERO_CROSSING";
        d.displayName = "Zero Crossing Detector";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Frequency and period counter detecting bipolar waveform transitions with hysteresis";
        d.detailedDescription =
            "Calculates waveform frequency in Hertz by counting scan cycles between positive zero crossings with Schmitt-trigger "
            "hysteresis noise rejection. Scan cadence is derived dynamically from the runtime. Supports synchronous reset.";
        d.formulaOrTiming =
            "frequency_hz = scan_rate / samples_since_crossing\n"
            "Crossing detected on transition across +/- hysteresis band";
        d.inputs = {
            {"in", "Float", "AC input waveform sample"},
            {"reset", "Bool", "Optional synchronous reset — clears measured frequency to 0 on active high"}
        };
        d.outputs = {
            {"freq_hz", "Float", "Calculated fundamental frequency in Hertz"}
        };
        d.parameters = {
            {"hysteresis", "Float", "0.05", "Schmitt-trigger hysteresis noise band around zero to prevent chatter"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LUT_1D";
        d.displayName = "1D Lookup Table (LUT)";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Linearization";
        d.summary = "Piecewise-linear 1D lookup table for arbitrary transfer function or linearization curves";
        d.detailedDescription =
            "Implements a piecewise-linear interpolating lookup table. Define up to 16 breakpoints as (x, y) "
            "pairs in the properties. The element linearly interpolates between breakpoints and clamps flat at the "
            "first and last values outside the defined range. Commonly used for sensor linearization and calibration.";
        d.inputs = { {"in", "Float", "Input abscissa (x-axis lookup value)"} };
        d.outputs = { {"out", "Float", "Interpolated ordinate (y-axis result)"} };
        d.parameters = {
            {"num_points", "Integer", "2", "Number of active breakpoint coordinates (2..16)"},
            {"points", "String", "0:0, 100:100", "Comma-separated breakpoint pairs x:y in ascending x order"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TOTALIZER";
        d.displayName = "Totalizer / Integrator";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "High-precision trapezoidal numerical integrator with Kahan summation and time base scaling";
        d.detailedDescription =
            "Calculates running cumulative total using trapezoidal numerical integration with 48-bit equivalent Kahan compensation "
            "for lost low-order mantissa bits. Scaled by configurable time base (seconds, minutes, hours). Supports synchronous reset and upper limit clamp.";
        d.formulaOrTiming =
            "avg_rate = 0.5 * (in[n] + in[n-1])\n"
            "delta = (avg_rate * (scan_dt / time_base_sec)) * scale_factor\n"
            "accumulator += delta   (Kahan compensated, clamped to max_limit if > 0)";
        d.inputs = {
            {"rate", "Float", "Rate input signal (units per time base)"},
            {"reset", "Bool", "Resets total accumulator and compensation to zero"}
        };
        d.outputs = {
            {"total", "Float", "Accumulated total integral value"}
        };
        d.parameters = {
            {"time_base_sec", "Float", "60.0", "Time base divisor in seconds (1.0 = seconds, 60.0 = minutes, 3600.0 = hours)"},
            {"scale_factor", "Float", "1.0", "Output scaling multiplier"},
            {"max_limit", "Float", "0.0", "Upper clamp limit (0.0 = unlimited)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MIN_MAX_HOLD";
        d.displayName = "Min/Max Hold";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Captures and holds running minimum, maximum, or span since last reset";
        d.detailedDescription =
            "Tracks running minimum and maximum values seen since the last reset. "
            "Outputs selectable value (Peak Max, Peak Min, or Peak Span / Range) with synchronous reset.";
        d.formulaOrTiming =
            "mode 0: out = max_val (Peak Max)\n"
            "mode 1: out = min_val (Peak Min)\n"
            "mode 2: out = max_val - min_val (Span)";
        d.inputs = {
            {"in", "Float", "Input signal to track"},
            {"reset", "Bool", "Resets both min and max registers to current input sample"}
        };
        d.outputs = {
            {"out", "Float", "Selected peak hold value (Max, Min, or Span)"}
        };
        d.parameters = {
            {"mode", "Integer", "0", "Output mode: 0 = Peak Max, 1 = Peak Min, 2 = Peak Span (Max - Min)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 14. Tags & Additional Registers
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "BoolTag";
        d.displayName = "Bool Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named boolean process tag — a labeled read/write boolean variable in the process image";
        d.detailedDescription =
            "A BoolTag defines a named boolean variable in the process data image. Tags serve as symbolic "
            "cross-references: any element can write to or read from a tag by name, enabling clean signal "
            "routing without explicit wiring across long distances in a circuit.";
        d.inputs = { {"in", "Bool", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Bool", "Current tag value"} };
        d.parameters = {
            {"tag_name", "String", "BoolTag0", "Unique symbolic name for this boolean process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "IntTag";
        d.displayName = "Int Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named integer process tag — a labeled read/write integer variable in the process image";
        d.inputs = { {"in", "Integer", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Integer", "Current tag value"} };
        d.parameters = {
            {"tag_name", "String", "IntTag0", "Unique symbolic name for this integer process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FloatTag";
        d.displayName = "Float Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named float process tag — a labeled read/write float variable in the process image";
        d.inputs = { {"in", "Float", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Float", "Current float tag value"} };
        d.parameters = {
            {"tag_name", "String", "FloatTag0", "Unique symbolic name for this float process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ComplexTag";
        d.displayName = "Complex Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named complex phasor process tag — a labeled read/write complex variable in the process image";
        d.inputs = { {"in", "Complex", "Optional write input — complex value to publish to tag"} };
        d.outputs = { {"out", "Complex", "Current complex tag value"} };
        d.parameters = {
            {"tag_name", "String", "ComplexTag0", "Unique symbolic name for this complex process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Tag";
        d.displayName = "Generic Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Generic named process tag with auto-inferred type from connected signals";
        d.inputs = { {"in", "Any", "Input value to publish to the tag"} };
        d.outputs = { {"out", "Any", "Current tag value (same type as in)"} };
        d.parameters = {
            {"tag_name", "String", "Tag0", "Unique symbolic tag name"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "IntRegister";
        d.displayName = "Int Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Register (%N)";
        d.summary = "Named integer memory register (%N0, %N1, ...) in the process image";
        d.inputs = { {"in", "Integer", "Integer value to store in register"} };
        d.outputs = { {"out", "Integer", "Stored integer register value"} };
        d.parameters = {
            {"address", "String", "%N0", "Internal integer register address"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ComplexRegister";
        d.displayName = "Complex Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Register (%C)";
        d.summary = "Named complex phasor memory register (%C0, %C1, ...) in the process image";
        d.inputs = { {"in", "Complex Phasor", "Complex phasor value to store"} };
        d.outputs = { {"out", "Complex Phasor", "Stored complex phasor value"} };
        d.parameters = {
            {"address", "String", "%C0", "Internal complex register address"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // --- Embedded Code ---
    {
        ElementDocInfo d;
        d.typeId = "CODE_BLOCK";
        d.displayName = "C-Style Code Block";
        d.category = "Embedded Code";
        d.standard = "C-Style Hardware Synthesizable (HDL)";
        d.summary = "Programmatic circuit description using C syntax (synthesizes combinatorial logic, multiplexers, and state registers)";
        d.detailedDescription = "Allows authoring circuit designs programmatically using familiar C-like syntax, functioning like a Hardware Description Language (HDL). Statements define combinatorial relationships, arithmetic dataflow, and multiplexer networks rather than sequential CPU instructions. During circuit compilation, the block is expanded deterministically into discrete hardware primitives (ALUs, MUXes, logic gates, and state registers) without adding runtime interpreter overhead.";
        d.formulaOrTiming = "Hardware synthesis: expressions synthesize to combinatorial ALUs; conditionals synthesize to MUXes; static variables synthesize to state registers.";
        d.inputs = { {"in0", "Float / Int / Bool / Complex", "Configurable inputs defined in Code Block Editor"} };
        d.outputs = { {"out0", "Float / Int / Bool / Complex", "Configurable outputs defined in Code Block Editor"} };
        d.parameters = {
            {"code", "String", "out0 = in0;", "C-style circuit definition statements defining internal relationships"},
            {"inputs", "Array", "[]", "JSON array of input port definitions: [{name, type}]"},
            {"outputs", "Array", "[]", "JSON array of output port definitions: [{name, type}]"}
        };
        d.markdownFile = "CODE_BLOCK_GUIDE.md";
        registerDoc(d);
    }

    // --- Math & Trigonometric Elements ---
    {
        ElementDocInfo d;
        d.typeId = "SQRT";
        d.displayName = "Square Root";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the square root of the input signal";
        d.detailedDescription = "Calculates the positive square root of the real floating-point input. For negative inputs, returns NaN or 0 depending on runtime configuration.";
        d.formulaOrTiming = "out = sqrt(in)";
        d.inputs = { {"in", "Float", "Input value (>= 0)"} };
        d.outputs = { {"out", "Float", "Square root of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POW";
        d.displayName = "Power (a^b)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes base a raised to exponent b";
        d.detailedDescription = "Raises base operand 'a' to the power of exponent 'b'.";
        d.formulaOrTiming = "out = pow(a, b)";
        d.inputs = {
            {"a", "Float", "Base operand"},
            {"b", "Float", "Exponent operand"}
        };
        d.outputs = { {"out", "Float", "Result a^b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "EXP";
        d.displayName = "Exponential (e^x)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the natural exponential e raised to the power of in";
        d.detailedDescription = "Returns the base-e exponential function of x (e^x).";
        d.formulaOrTiming = "out = exp(in) = e^in";
        d.inputs = { {"in", "Float", "Exponent value"} };
        d.outputs = { {"out", "Float", "e^in"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LOG";
        d.displayName = "Natural Logarithm (ln)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the natural (base-e) logarithm of the input";
        d.detailedDescription = "Calculates the natural logarithm ln(x) for x > 0.";
        d.formulaOrTiming = "out = ln(in)";
        d.inputs = { {"in", "Float", "Input value (> 0)"} };
        d.outputs = { {"out", "Float", "Natural logarithm of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LOG10";
        d.displayName = "Base-10 Logarithm";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the common (base-10) logarithm of the input";
        d.detailedDescription = "Calculates the base-10 logarithm log10(x) for x > 0.";
        d.formulaOrTiming = "out = log10(in)";
        d.inputs = { {"in", "Float", "Input value (> 0)"} };
        d.outputs = { {"out", "Float", "Common logarithm of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SIN";
        d.displayName = "Sine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric sine function";
        d.detailedDescription = "Computes the sine of the input angle in radians.";
        d.formulaOrTiming = "out = sin(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Sine value in range [-1.0, 1.0]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "COS";
        d.displayName = "Cosine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric cosine function";
        d.detailedDescription = "Computes the cosine of the input angle in radians.";
        d.formulaOrTiming = "out = cos(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Cosine value in range [-1.0, 1.0]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TAN";
        d.displayName = "Tangent";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric tangent function";
        d.detailedDescription = "Computes the tangent of the input angle in radians.";
        d.formulaOrTiming = "out = tan(in) = sin(in) / cos(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Tangent value"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ASIN";
        d.displayName = "Arcsine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric sine (arcsine)";
        d.detailedDescription = "Computes the principal value of the arc sine of in, producing radians in [-pi/2, pi/2]. Input must be in [-1.0, 1.0].";
        d.formulaOrTiming = "out = asin(in)";
        d.inputs = { {"in", "Float", "Value in range [-1.0, 1.0]"} };
        d.outputs = { {"out", "Float", "Angle in radians [-pi/2, +pi/2]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ACOS";
        d.displayName = "Arccosine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric cosine (arccosine)";
        d.detailedDescription = "Computes the principal value of the arc cosine of in, producing radians in [0, pi]. Input must be in [-1.0, 1.0].";
        d.formulaOrTiming = "out = acos(in)";
        d.inputs = { {"in", "Float", "Value in range [-1.0, 1.0]"} };
        d.outputs = { {"out", "Float", "Angle in radians [0, pi]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ATAN";
        d.displayName = "Arctangent";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric tangent (arctangent)";
        d.detailedDescription = "Computes the principal value of the arc tangent of in, producing radians in [-pi/2, pi/2].";
        d.formulaOrTiming = "out = atan(in)";
        d.inputs = { {"in", "Float", "Input value"} };
        d.outputs = { {"out", "Float", "Angle in radians [-pi/2, +pi/2]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ATAN2";
        d.displayName = "Arctangent (2-Argument)";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Four-quadrant inverse tangent atan2(y, x)";
        d.detailedDescription = "Computes the four-quadrant angle in radians whose tangent is a / b, respecting the signs of both arguments to determine the correct quadrant in (-pi, pi]. Operand a corresponds to Y, b corresponds to X.";
        d.formulaOrTiming = "out = atan2(a, b) = atan2(y, x)";
        d.inputs = {
            {"a", "Float", "Y coordinate"},
            {"b", "Float", "X coordinate"}
        };
        d.outputs = { {"out", "Float", "Angle in radians (-pi, +pi]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FMA";
        d.displayName = "Fused Multiply-Add";
        d.category = "Math & Comparators";
        d.standard = "Math / Arithmetic";
        d.summary = "Fused multiply-add: (a * b) + c";
        d.detailedDescription = "Computes (a * b) + c with high precision and optimal instruction pipeline utilization.";
        d.formulaOrTiming = "out = (a * b) + c";
        d.inputs = {
            {"a", "Float", "Multiplicand A"},
            {"b", "Float", "Multiplicand B"},
            {"c", "Float", "Addend C"}
        };
        d.outputs = { {"out", "Float", "Result (a * b) + c"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FMS";
        d.displayName = "Fused Multiply-Subtract";
        d.category = "Math & Comparators";
        d.standard = "Math / Arithmetic";
        d.summary = "Fused multiply-subtract: (a * b) - c";
        d.detailedDescription = "Computes (a * b) - c with high precision and optimal instruction pipeline utilization.";
        d.formulaOrTiming = "out = (a * b) - c";
        d.inputs = {
            {"a", "Float", "Multiplicand A"},
            {"b", "Float", "Multiplicand B"},
            {"c", "Float", "Subtrahend C"}
        };
        d.outputs = { {"out", "Float", "Result (a * b) - c"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }
}

