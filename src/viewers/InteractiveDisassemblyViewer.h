#pragma once

#include <QtWidgets/QTextBrowser>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QList>
#include <QtCore/QUrl>
#include "../styles/ThemeManager.h"

/**
 * Character span within the document representing a highlighted register token.
 */
struct DisasmHighlightRange {
    int start;
    int end;
};

/**
 * @class InteractiveDisassemblyViewer
 * @brief An interactive, themed viewer for compiled PLC bytecode disassembly.
 *
 * Extends QTextBrowser to render syntax-colored bytecode disassembly with
 * real-time register cross-highlighting and hardware pin alias resolution.
 * When the user hovers over any register token (e.g. `%B[0]`, `%DIN[1]`),
 * all occurrences of that register across the entire disassembly listing
 * are highlighted with an accent backdrop, and a tooltip displays the
 * corresponding board pin alias (e.g. `MOTOR_RUN`).
 *
 * Thread Safety:
 * This class inherits from QWidget and must only be accessed from the
 * main GUI thread.
 */
class InteractiveDisassemblyViewer : public QTextBrowser
{
    Q_OBJECT

public:
    /**
     * Constructs an InteractiveDisassemblyViewer with standard monospace styling.
     *
     * @param parent Optional parent widget ownership.
     */
    explicit InteractiveDisassemblyViewer(QWidget* parent = nullptr);
    ~InteractiveDisassemblyViewer() override = default;

    /**
     * Loads raw disassembly text and pin alias mappings, rendering interactive HTML.
     *
     * @param rawDisasmText Multi-line plain text disassembly output from le_compiler.
     * @param pinAliases Mapping of register strings (e.g., "%B[0]") to human-readable names.
     */
    void setDisassembly(const QString& rawDisasmText, const QMap<QString, QString>& pinAliases = {});

    /**
     * Returns the underlying unformatted disassembly text.
     */
    QString rawDisassembly() const { return m_rawText; }

    /**
     * Returns the cached map of register names to their character highlight spans.
     */
    const QMap<QString, QList<DisasmHighlightRange>>& highlightRanges() const { return m_highlightRanges; }

    /**
     * Returns the register name currently hovered by the mouse, or an empty string.
     */
    QString activeHoveredRegister() const { return m_activeHoveredReg; }

    /**
     * Compatibility override for QTextEdit/QTextBrowser::setPlainText.
     * Internally forwards to setDisassembly() preserving current alias mappings.
     *
     * @param text Multi-line plain text disassembly.
     */
    void setPlainText(const QString& text);

public slots:
    /**
     * Re-renders the document applying colors from the active application theme.
     *
     * @param theme Theme colors structure containing palette backgrounds and accents.
     */
    void applyTheme(const ThemeColors& theme);

    /**
     * Slot triggered when the mouse enters or leaves an anchor in the document.
     *
     * @param link The anchor URL under the cursor (format `reg:<regName>`), or empty when left.
     */
    void onAnchorHighlighted(const QUrl& link);

private:
    /**
     * Converts plain text disassembly into themed, anchor-wrapped HTML.
     */
    QString formatDisassemblyHtml(const QString& rawText, const ThemeColors& theme);

    /**
     * Parses the current QTextDocument to populate character index positions for all registers.
     */
    void buildHighlightCache();

    /**
     * Resolves the hardware alias for a register from local aliases or active board profiles.
     */
    QString resolveAlias(const QString& reg) const;

    /**
     * Highlights all document occurrences of the specified register using QTextEdit::ExtraSelection.
     */
    void highlightRegister(const QString& reg);

    QString m_rawText;
    QMap<QString, QString> m_aliases;
    QMap<QString, QList<DisasmHighlightRange>> m_highlightRanges;
    ThemeColors m_currentTheme;
    QString m_activeHoveredReg;
};

