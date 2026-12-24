#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include "../styles/ThemeManager.h"

struct ElementDocInfo;

/**
 * @brief High-performance Markdown to rich HTML renderer and documentation formatter.
 *
 * Encapsulates:
 * - GitHub Flavored Markdown (GFM) headings, lists, tables, blockquotes, and code blocks
 * - GitHub alert blocks ([!NOTE], [!TIP], [!IMPORTANT], [!WARNING], [!CAUTION])
 * - ASCII/Mermaid flowchart diagram rendering
 * - LaTeX math symbol substitutions
 * - Theme-aware HTML styling matching active CAD color palettes
 * - High-density rich HTML tooltip generation for canvas elements
 */
class MarkdownRenderer
{
public:
    // Markdown-to-HTML conversion with theme-aware styling and anchor support
    static QString toRichHtml(const QString& markdown, const ThemeColors& theme);

    // Formatted element documentation page generator
    static QString renderElementHtml(const ElementDocInfo& info, const ThemeColors& theme);
    static QString renderElementHtml(const ElementDocInfo& info);

    // High-density rich tooltip generator for element cards
    static QString renderRichTooltip(const ElementDocInfo& info);

private:
    class HtmlWriter;

    static QString processInline(QString text, const ThemeColors& theme);
    static QStringList makeSlugs(const QString& text);
    static QString renderMermaidDiagram(const QStringList& mLines, const ThemeColors& theme);
};
