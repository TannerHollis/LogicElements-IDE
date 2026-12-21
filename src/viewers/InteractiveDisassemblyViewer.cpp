#include "stdafx.h"
#include "InteractiveDisassemblyViewer.h"
#include "../boards/BoardProfile.h"
#include <QtCore/QRegularExpression>
#include <QtGui/QTextCursor>
#include <QtGui/QTextCharFormat>
#include <QtWidgets/QScrollBar>

InteractiveDisassemblyViewer::InteractiveDisassemblyViewer(QWidget* parent)
    : QTextBrowser(parent)
{
    setReadOnly(true);
    setOpenLinks(false);
    setOpenExternalLinks(false);

    QFont font("Consolas", 10);
    font.setStyleHint(QFont::Monospace);
    setFont(font);
    setPlaceholderText(tr("Compiled .lebin bytecode disassembly will appear here."));

    connect(this, &QTextBrowser::highlighted, this, &InteractiveDisassemblyViewer::onAnchorHighlighted);

    m_currentTheme = ThemeManager::instance()->currentTheme();
    applyTheme(m_currentTheme);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged,
            this, &InteractiveDisassemblyViewer::applyTheme);
}

void InteractiveDisassemblyViewer::setPlainText(const QString& text)
{
    setDisassembly(text, m_aliases);
}

void InteractiveDisassemblyViewer::setDisassembly(const QString& rawDisasmText, const QMap<QString, QString>& pinAliases)
{
    m_rawText = rawDisasmText;
    m_aliases = pinAliases;
    m_activeHoveredReg.clear();
    setExtraSelections({});
    setToolTip(QString());

    if (rawDisasmText.isEmpty()) {
        clear();
        m_highlightRanges.clear();
        return;
    }

    int scrollVal = verticalScrollBar() ? verticalScrollBar()->value() : 0;
    setHtml(formatDisassemblyHtml(rawDisasmText, m_currentTheme));
    buildHighlightCache();
    if (verticalScrollBar()) {
        verticalScrollBar()->setValue(scrollVal);
    }
}

void InteractiveDisassemblyViewer::applyTheme(const ThemeColors& theme)
{
    m_currentTheme = theme;

    QString bgCol = theme.surfaceBg.name();
    QString fgCol = theme.textPrimary.name();
    QString borderCol = theme.borderColor.name();

    setStyleSheet(QString(
        "QTextBrowser {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"
    ).arg(bgCol, fgCol, borderCol));

    if (!m_rawText.isEmpty()) {
        int scrollVal = verticalScrollBar() ? verticalScrollBar()->value() : 0;
        setHtml(formatDisassemblyHtml(m_rawText, theme));
        buildHighlightCache();
        if (verticalScrollBar()) {
            verticalScrollBar()->setValue(scrollVal);
        }
    }
}

void InteractiveDisassemblyViewer::onAnchorHighlighted(const QUrl& link)
{
    QString href = QUrl::fromPercentEncoding(link.toEncoded());
    if (href.isEmpty() && !link.isEmpty()) {
        href = link.toString(QUrl::FullyDecoded);
    }
    if (href.isEmpty() || href == "reg:") {
        m_activeHoveredReg.clear();
        setExtraSelections({});
        setToolTip(QString());
        return;
    }

    if (href.startsWith("reg:")) {
        QString reg = href.mid(4);
        m_activeHoveredReg = reg;

        QString alias = resolveAlias(reg);
        if (!alias.isEmpty()) {
            setToolTip(alias);
        } else {
            setToolTip(QString());
        }

        highlightRegister(reg);
    }
}

void InteractiveDisassemblyViewer::highlightRegister(const QString& reg)
{
    const auto& ranges = m_highlightRanges.value(reg);
    if (ranges.isEmpty()) {
        setExtraSelections({});
        return;
    }

    QList<QTextEdit::ExtraSelection> selections;
    QColor hlBg;
    QColor hlFg;
    if (m_currentTheme.isDark) {
        hlBg = QColor(40, 85, 140); // High-contrast VS Code / Visual Studio token highlight blue
        hlFg = QColor(255, 255, 255);
    } else {
        hlBg = QColor(195, 222, 250); // Crisp sky blue highlight
        hlFg = QColor(10, 20, 40);
    }

    for (const auto& r : ranges) {
        QTextEdit::ExtraSelection sel;
        sel.cursor = QTextCursor(document());
        sel.cursor.setPosition(r.start);
        sel.cursor.setPosition(r.end, QTextCursor::KeepAnchor);
        sel.format.setBackground(hlBg);
        sel.format.setForeground(hlFg);
        sel.format.setFontWeight(QFont::Bold);
        sel.format.setUnderlineStyle(QTextCharFormat::NoUnderline);
        selections.append(sel);
    }

    setExtraSelections(selections);
}

void InteractiveDisassemblyViewer::buildHighlightCache()
{
    m_highlightRanges.clear();
    QTextDocument* doc = document();
    if (!doc) return;

    QString plain = doc->toPlainText();
    static const QRegularExpression regRe(R"((%[A-Z0-9_]+\[\d+\]|%[A-Z0-9_]+|T_[A-Z0-9_]+\[\d+\]|DIN\[\d+\]|DOUT\[\d+\]|AIN\[\d+\]|AOUT\[\d+\]))");
    QRegularExpressionMatchIterator it = regRe.globalMatch(plain);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        QString reg = m.captured(1);
        m_highlightRanges[reg].append({static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedEnd())});
    }
}

QString InteractiveDisassemblyViewer::resolveAlias(const QString& reg) const
{
    if (reg.isEmpty()) return QString();

    // 1. Direct match in aliases map
    if (m_aliases.contains(reg) && !m_aliases.value(reg).isEmpty()) {
        return m_aliases.value(reg);
    }

    // 2. Normalized address (e.g. %DIN[0] -> %DIN0)
    QString norm = BoardProfile::normalizeAddressKey(reg);
    if (m_aliases.contains(norm) && !m_aliases.value(norm).isEmpty()) {
        return m_aliases.value(norm);
    }

    // 3. Extract index for common register patterns
    static const QRegularExpression idxRe(R"((%[A-Z_]+|T_[A-Z_]+|[A-Z_]+)\[(\d+)\])");
    auto m = idxRe.match(reg);
    if (m.hasMatch()) {
        QString prefix = m.captured(1).toUpper();
        QString idxStr = m.captured(2);

        QStringList candidates;
        if (prefix == "%DIN" || prefix == "DIN") {
            candidates << ("%DIN" + idxStr)
                       << ("P_IN" + idxStr)
                       << ("DIN" + idxStr)
                       << idxStr;
        } else if (prefix == "%DOUT" || prefix == "DOUT") {
            candidates << ("%DOUT" + idxStr)
                       << ("P_OUT" + idxStr)
                       << ("DOUT" + idxStr)
                       << idxStr;
        } else if (prefix == "%AIN" || prefix == "AIN") {
            candidates << ("%AIN" + idxStr)
                       << ("AIN" + idxStr)
                       << ("P_AIN" + idxStr)
                       << idxStr;
        } else if (prefix == "%AOUT" || prefix == "AOUT") {
            candidates << ("%AOUT" + idxStr)
                       << ("AOUT" + idxStr)
                       << ("P_AOUT" + idxStr)
                       << idxStr;
        } else if (prefix == "%B") {
            candidates << ("%B" + idxStr)
                       << ("BOOL" + idxStr)
                       << idxStr;
        } else if (prefix == "%N") {
            candidates << ("%N" + idxStr)
                       << ("INT" + idxStr)
                       << idxStr;
        } else if (prefix == "%F") {
            candidates << ("%F" + idxStr)
                       << ("FLOAT" + idxStr)
                       << idxStr;
        }

        for (const QString& cand : candidates) {
            if (m_aliases.contains(cand) && !m_aliases.value(cand).isEmpty()) {
                return m_aliases.value(cand);
            }
            QString normCand = BoardProfile::normalizeAddressKey(cand);
            if (m_aliases.contains(normCand) && !m_aliases.value(normCand).isEmpty()) {
                return m_aliases.value(normCand);
            }
        }
    }

    return QString();
}

QString InteractiveDisassemblyViewer::formatDisassemblyHtml(const QString& rawText, const ThemeColors& theme)
{
    if (rawText.isEmpty()) return QString();

    QStringList lines = rawText.split('\n');
    QStringList htmlLines;

    QString textCol = theme.textPrimary.name();
    QString mutedCol = theme.textSecondary.name();
    QString borderCol = theme.borderColor.name();

    static const QRegularExpression instLineRe(R"(^(\[\d{4}\])(\s+)(\S+)(.*)$)");
    static const QRegularExpression regRe(R"((%[A-Z0-9_]+\[\d+\]|%[A-Z0-9_]+|T_[A-Z0-9_]+\[\d+\]|DIN\[\d+\]|DOUT\[\d+\]|AIN\[\d+\]|AOUT\[\d+\]))");

    for (const QString& line : lines) {
        if (line.startsWith("---") || line.startsWith("===")) {
            htmlLines.append(QString("<span style=\"color: %1;\">%2</span>").arg(borderCol, line.toHtmlEscaped()));
            continue;
        }

        if (line.startsWith("INDEX   OPCODE")) {
            htmlLines.append(QString("<span style=\"color: %1; font-weight: bold;\">%2</span>").arg(mutedCol, line.toHtmlEscaped()));
            continue;
        }

        auto instMatch = instLineRe.match(line);
        if (instMatch.hasMatch()) {
            QString idxPart = instMatch.captured(1);
            QString sp1 = instMatch.captured(2);
            QString opcode = instMatch.captured(3);
            QString rest = instMatch.captured(4);

            QString restHtml;
            int lastPos = 0;
            auto it = regRe.globalMatch(rest);
            while (it.hasNext()) {
                auto m = it.next();
                restHtml.append(rest.mid(lastPos, m.capturedStart() - lastPos).toHtmlEscaped());
                QString reg = m.captured(1);
                QString alias = resolveAlias(reg);
                QString titleAttr = alias.isEmpty() ? QString() : QString(" title=\"%1\"").arg(alias.toHtmlEscaped());

                // Registers appear as normal plain text until hovered
                restHtml.append(QString("<a href=\"reg:%1\"%2 style=\"color: %3; text-decoration: none; font-weight: normal;\">%4</a>")
                    .arg(reg, titleAttr, textCol, reg.toHtmlEscaped()));
                lastPos = m.capturedEnd();
            }
            restHtml.append(rest.mid(lastPos).toHtmlEscaped());

            // Opcode rendered as normal plain text (no special color or bolding)
            QString lineHtml = QString("<span style=\"color: %1;\">%2</span>%3<span style=\"color: %4;\">%5</span>%6")
                .arg(mutedCol, idxPart.toHtmlEscaped(), sp1.toHtmlEscaped(), textCol, opcode.toHtmlEscaped(), restHtml);
            htmlLines.append(lineHtml);
            continue;
        }

        // Header, timing, CRC lines
        QString otherHtml;
        int lastPos = 0;
        auto it = regRe.globalMatch(line);
        while (it.hasNext()) {
            auto m = it.next();
            otherHtml.append(line.mid(lastPos, m.capturedStart() - lastPos).toHtmlEscaped());
            QString reg = m.captured(1);
            QString alias = resolveAlias(reg);
            QString titleAttr = alias.isEmpty() ? QString() : QString(" title=\"%1\"").arg(alias.toHtmlEscaped());
            otherHtml.append(QString("<a href=\"reg:%1\"%2 style=\"color: %3; text-decoration: none; font-weight: normal;\">%4</a>")
                .arg(reg, titleAttr, textCol, reg.toHtmlEscaped()));
            lastPos = m.capturedEnd();
        }
        otherHtml.append(line.mid(lastPos).toHtmlEscaped());
        htmlLines.append(otherHtml);
    }

    QString body = htmlLines.join("\n");
    return QString("<pre style=\"font-family: 'Consolas', 'Cascadia Code', 'Courier New', monospace; font-size: 11px; margin: 4px; color: %1;\">%2</pre>")
        .arg(textCol, body);
}
