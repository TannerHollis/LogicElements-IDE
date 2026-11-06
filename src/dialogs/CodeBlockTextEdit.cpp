#include "stdafx.h"
#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"
#include <QtGui/QPainter>
#include <QtGui/QTextBlock>
#include <QtGui/QTextCursor>
#include <QtGui/QKeyEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QResizeEvent>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QScrollBar>
#include "CodeBlockHighlighter.h"

// Note: CodeBlockHighlighter implementation is in CodeBlockHighlighter.cpp.

// =============================================================================
// CodeBlockTextEdit: Smart Indentation & Code Formatting
// =============================================================================

CodeBlockTextEdit::CodeBlockTextEdit(QWidget* parent)
    : QPlainTextEdit(parent)
{
    m_lineNumberArea = new LineNumberArea(this);

    connect(this, &CodeBlockTextEdit::blockCountChanged, this, &CodeBlockTextEdit::updateLineNumberAreaWidth);
    connect(this, &CodeBlockTextEdit::updateRequest, this, &CodeBlockTextEdit::updateLineNumberArea);
    connect(this, &CodeBlockTextEdit::cursorPositionChanged, this, &CodeBlockTextEdit::highlightCurrentLine);

    updateLineNumberAreaWidth(0);
    highlightCurrentLine();
}

void CodeBlockTextEdit::setFont(const QFont& font)
{
    QPlainTextEdit::setFont(font);
    updateLineNumberAreaWidth(0);
}

int CodeBlockTextEdit::lineNumberAreaWidth() const
{
    int digits = 1;
    int max = qMax(1, blockCount());
    while (max >= 10) {
        max /= 10;
        digits++;
    }
    int digitWidth = fontMetrics().horizontalAdvance(QLatin1Char('9'));
    // 20px padding (12px on left, 8px on right before separator)
    return 20 + digitWidth * qMax(digits, 2);
}

void CodeBlockTextEdit::updateLineNumberAreaWidth(int /* newBlockCount */)
{
    setViewportMargins(lineNumberAreaWidth() + 4, 0, 0, 0);
}

void CodeBlockTextEdit::updateLineNumberArea(const QRect& rect, int dy)
{
    if (dy) {
        m_lineNumberArea->scroll(0, dy);
    } else {
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    }

    if (rect.contains(viewport()->rect())) {
        updateLineNumberAreaWidth(0);
    }
}

void CodeBlockTextEdit::resizeEvent(QResizeEvent* event)
{
    QPlainTextEdit::resizeEvent(event);

    QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void CodeBlockTextEdit::applyTheme(const ThemeColors& theme)
{
    QString editorBg = theme.surfaceBg.isValid() ? theme.surfaceBg.name() : (theme.isDark ? "#1E1E24" : "#F8F9FA");
    QString editorFg = theme.textPrimary.isValid() ? theme.textPrimary.name() : (theme.isDark ? "#ECEFF1" : "#212121");
    QString borderCol = theme.borderColor.isValid() ? theme.borderColor.name() : (theme.isDark ? "#2D2D35" : "#D0D0D5");
    QString selBg = theme.selectionBg.isValid() ? theme.selectionBg.name() : theme.primaryAccent.name();
    QString selFg = theme.isDark ? "#FFFFFF" : "#000000";

    setStyleSheet(QString(
        "QPlainTextEdit {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 4px;"
        "  padding: 0px;"
        "  selection-background-color: %4;"
        "  selection-color: %5;"
        "}"
    ).arg(editorBg, editorFg, borderCol, selBg, selFg));

    highlightCurrentLine();
    if (m_lineNumberArea) {
        m_lineNumberArea->update();
    }
}

void CodeBlockTextEdit::highlightCurrentLine()
{
    QList<QTextEdit::ExtraSelection> extraSelections;

    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        const ThemeColors& t = ThemeManager::instance()->currentTheme();
        QColor lineColor = t.isDark ? QColor(255, 255, 255, 10) : QColor(0, 0, 0, 8);
        if (t.id == "matrix") {
            lineColor = QColor(0, 255, 102, 22);
        } else if (t.id == "cyberpunk") {
            lineColor = QColor(255, 0, 127, 22);
        } else if (t.id == "nordic_frost") {
            lineColor = QColor(136, 192, 208, 22);
        }

        selection.format.setBackground(lineColor);
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        extraSelections.append(selection);
    }

    setExtraSelections(extraSelections);
    if (m_lineNumberArea) {
        m_lineNumberArea->update();
    }
}

void CodeBlockTextEdit::lineNumberAreaPaintEvent(QPaintEvent* event)
{
    QPainter painter(m_lineNumberArea);
    const ThemeColors& t = ThemeManager::instance()->currentTheme();

    QColor gutterBg = t.isDark ? (t.windowBg.isValid() ? t.windowBg : QColor("#18181D"))
                               : (t.surfaceVariantBg.isValid() ? t.surfaceVariantBg : QColor("#F0F0F3"));
    QColor lineNumFg = t.textSecondary.isValid() ? t.textSecondary : (t.isDark ? QColor("#5C6370") : QColor("#9E9E9E"));
    QColor currLineNumFg = t.primaryAccent.isValid() ? t.primaryAccent : (t.isDark ? QColor("#ECEFF1") : QColor("#212121"));
    QColor borderColor = t.borderColor.isValid() ? t.borderColor : (t.isDark ? QColor("#2D2D35") : QColor("#D0D0D5"));

    painter.fillRect(event->rect(), gutterBg);

    // Right dividing border line separating gutter from code
    painter.setPen(borderColor);
    painter.drawLine(m_lineNumberArea->width() - 1, event->rect().top(),
                     m_lineNumberArea->width() - 1, event->rect().bottom());

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    int currentBlockNum = textCursor().blockNumber();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            QString number = QString::number(blockNumber + 1);
            if (blockNumber == currentBlockNum) {
                painter.setPen(currLineNumFg);
                QFont f = font();
                f.setBold(true);
                painter.setFont(f);
            } else {
                painter.setPen(lineNumFg);
                painter.setFont(font());
            }
            painter.drawText(0, top, m_lineNumberArea->width() - 8, fontMetrics().height(),
                             Qt::AlignRight | Qt::AlignVCenter, number);
        }

        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void CodeBlockTextEdit::lineNumberAreaMousePressEvent(QMouseEvent* event)
{
    QTextBlock block = firstVisibleBlock();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    int y = event->pos().y();
    while (block.isValid()) {
        if (y >= top && y <= bottom) {
            QTextCursor cursor(block);
            cursor.movePosition(QTextCursor::StartOfBlock);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            setTextCursor(cursor);
            break;
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
    }
}

void CodeBlockTextEdit::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        handleReturn();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Tab) {
        handleTab();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Backtab) {
        handleBacktab();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Backspace) {
        if (handleBackspace()) {
            e->accept();
            return;
        }
    }
    if (handleTypeThrough(e)) {
        e->accept();
        return;
    }
    if (e->text() == "}") {
        if (handleClosingBrace()) {
            e->accept();
            return;
        }
    }
    if (handleAutoClose(e)) {
        e->accept();
        return;
    }

    QPlainTextEdit::keyPressEvent(e);
}

bool CodeBlockTextEdit::handleAutoClose(QKeyEvent* e)
{
    QString txt = e->text();
    if (txt.isEmpty()) return false;
    QChar ch = txt.at(0);

    QChar openChar;
    QChar closeChar;

    if (ch == '(') { openChar = '('; closeChar = ')'; }
    else if (ch == '[') { openChar = '['; closeChar = ']'; }
    else if (ch == '{') { openChar = '{'; closeChar = '}'; }
    else if (ch == '"') { openChar = '"'; closeChar = '"'; }
    else if (ch == '\'') { openChar = '\''; closeChar = '\''; }
    else {
        return false;
    }

    QTextCursor c = textCursor();

    // 1. Wrap selection if active
    if (c.hasSelection()) {
        int selStart = c.selectionStart();
        int selEnd = c.selectionEnd();
        QString selectedText = c.selectedText();

        c.beginEditBlock();
        c.insertText(QString(openChar) + selectedText + QString(closeChar));
        c.endEditBlock();

        c.setPosition(selStart + 1);
        c.setPosition(selEnd + 1, QTextCursor::KeepAnchor);
        setTextCursor(c);
        return true;
    }

    // 2. Check character right after cursor
    QTextBlock block = c.block();
    int posInBlock = c.positionInBlock();
    QString lineText = block.text();
    QChar charAfter = (posInBlock < lineText.length()) ? lineText.at(posInBlock) : QChar();

    // For quotes, if cursor is already directly before that quote, step over
    if ((ch == '"' || ch == '\'') && charAfter == ch) {
        c.movePosition(QTextCursor::Right);
        setTextCursor(c);
        return true;
    }

    // Only auto-close if at end of line, followed by whitespace, or closing delimiter/punctuation
    bool canAutoClose = charAfter.isNull() ||
                        charAfter.isSpace() ||
                        charAfter == ')' ||
                        charAfter == ']' ||
                        charAfter == '}' ||
                        charAfter == ';' ||
                        charAfter == ',' ||
                        charAfter == ':';

    if (!canAutoClose) {
        return false;
    }

    c.beginEditBlock();
    c.insertText(QString(openChar) + QString(closeChar));
    c.endEditBlock();
    c.movePosition(QTextCursor::Left);
    setTextCursor(c);
    return true;
}

bool CodeBlockTextEdit::handleTypeThrough(QKeyEvent* e)
{
    QString txt = e->text();
    if (txt.isEmpty()) return false;
    QChar ch = txt.at(0);

    if (ch != ')' && ch != ']' && ch != '}') {
        return false;
    }

    QTextCursor c = textCursor();
    if (c.hasSelection()) return false;

    QTextBlock block = c.block();
    int posInBlock = c.positionInBlock();
    QString lineText = block.text();

    if (posInBlock < lineText.length() && lineText.at(posInBlock) == ch) {
        c.movePosition(QTextCursor::Right);
        setTextCursor(c);
        return true;
    }

    return false;
}

bool CodeBlockTextEdit::handleBackspace()
{
    QTextCursor c = textCursor();
    if (c.hasSelection()) return false;

    QTextBlock block = c.block();
    int posInBlock = c.positionInBlock();
    QString lineText = block.text();

    // 1. Matched delimiter pair deletion: () [] {} "" ''
    if (posInBlock > 0 && posInBlock < lineText.length()) {
        QChar charBefore = lineText.at(posInBlock - 1);
        QChar charAfter = lineText.at(posInBlock);

        bool isPair = (charBefore == '(' && charAfter == ')') ||
                      (charBefore == '[' && charAfter == ']') ||
                      (charBefore == '{' && charAfter == '}') ||
                      (charBefore == '"' && charAfter == '"') ||
                      (charBefore == '\'' && charAfter == '\'');

        if (isPair) {
            c.beginEditBlock();
            c.deleteChar();         // Delete closing delimiter
            c.deletePreviousChar(); // Delete opening delimiter
            c.endEditBlock();
            setTextCursor(c);
            return true;
        }
    }

    // 2. Indentation backspace: if preceded only by whitespace up to 4 spaces
    QString textBeforeCursor = lineText.left(posInBlock);
    if (!textBeforeCursor.isEmpty() && textBeforeCursor.trimmed().isEmpty()) {
        int spacesToDelete = textBeforeCursor.length() % 4;
        if (spacesToDelete == 0) spacesToDelete = 4;
        c.beginEditBlock();
        for (int i = 0; i < spacesToDelete; ++i) {
            c.deletePreviousChar();
        }
        c.endEditBlock();
        setTextCursor(c);
        return true;
    }

    return false;
}

void CodeBlockTextEdit::handleReturn()
{
    QTextCursor c = textCursor();
    c.beginEditBlock();

    if (c.hasSelection()) {
        c.removeSelectedText();
    }

    QTextBlock currentBlock = c.block();
    QString lineText = currentBlock.text();
    int posInBlock = c.positionInBlock();

    QString textBeforeCursor = lineText.left(posInBlock);
    QString textAfterCursor = lineText.mid(posInBlock);

    QString baseIndent;
    for (QChar ch : textBeforeCursor) {
        if (ch == ' ' || ch == '\t') {
            baseIndent += ch;
        } else {
            break;
        }
    }

    QString trimmedBefore = textBeforeCursor.trimmed();
    QString trimmedAfter = textAfterCursor.trimmed();

    if (trimmedBefore.endsWith('{') && trimmedAfter.startsWith('}')) {
        QString extraIndent = baseIndent + "    ";
        c.insertText("\n" + extraIndent + "\n" + baseIndent);
        c.movePosition(QTextCursor::PreviousBlock);
        c.movePosition(QTextCursor::EndOfBlock);
    } else {
        QString newIndent = baseIndent;
        if (trimmedBefore.endsWith('{')) {
            newIndent += "    ";
        }
        c.insertText("\n" + newIndent);
    }

    c.endEditBlock();
    setTextCursor(c);
    ensureCursorVisible();
}

void CodeBlockTextEdit::handleTab()
{
    QTextCursor c = textCursor();
    if (c.hasSelection()) {
        int start = c.selectionStart();
        int end = c.selectionEnd();

        QTextCursor startCursor(document());
        startCursor.setPosition(start);
        int startBlock = startCursor.blockNumber();

        QTextCursor endCursor(document());
        endCursor.setPosition(end);
        int endBlock = endCursor.blockNumber();

        c.beginEditBlock();
        for (int b = startBlock; b <= endBlock; ++b) {
            QTextBlock block = document()->findBlockByNumber(b);
            if (block.isValid()) {
                QTextCursor blockCursor(block);
                blockCursor.insertText("    ");
            }
        }
        c.endEditBlock();
    } else {
        int posInBlock = c.positionInBlock();
        int spacesNeeded = 4 - (posInBlock % 4);
        if (spacesNeeded <= 0) spacesNeeded = 4;
        c.insertText(QString(spacesNeeded, ' '));
        setTextCursor(c);
    }
}

void CodeBlockTextEdit::handleBacktab()
{
    QTextCursor c = textCursor();
    int start = c.selectionStart();
    int end = c.selectionEnd();

    QTextCursor startCursor(document());
    startCursor.setPosition(start);
    int startBlock = startCursor.blockNumber();

    QTextCursor endCursor(document());
    endCursor.setPosition(end);
    int endBlock = endCursor.blockNumber();

    c.beginEditBlock();
    for (int b = startBlock; b <= endBlock; ++b) {
        QTextBlock block = document()->findBlockByNumber(b);
        if (block.isValid()) {
            QString text = block.text();
            int spacesToRemove = 0;
            while (spacesToRemove < 4 && spacesToRemove < text.length() && text.at(spacesToRemove) == ' ') {
                spacesToRemove++;
            }
            if (spacesToRemove > 0) {
                QTextCursor blockCursor(block);
                for (int i = 0; i < spacesToRemove; ++i) {
                    blockCursor.deleteChar();
                }
            } else if (!text.isEmpty() && text.at(0) == '\t') {
                QTextCursor blockCursor(block);
                blockCursor.deleteChar();
            }
        }
    }
    c.endEditBlock();
}

bool CodeBlockTextEdit::handleClosingBrace()
{
    QTextCursor c = textCursor();
    QString textBeforeCursor = c.block().text().left(c.positionInBlock());
    if (!textBeforeCursor.isEmpty() && textBeforeCursor.trimmed().isEmpty()) {
        if (textBeforeCursor.endsWith("    ")) {
            c.beginEditBlock();
            for (int i = 0; i < 4; ++i) {
                c.deletePreviousChar();
            }
            c.insertText("}");
            c.endEditBlock();
            setTextCursor(c);
            return true;
        } else if (textBeforeCursor.endsWith('\t')) {
            c.beginEditBlock();
            c.deletePreviousChar();
            c.insertText("}");
            c.endEditBlock();
            setTextCursor(c);
            return true;
        }
    }
    return false;
}

// =============================================================================
// CodeBlockEditorDialog
// =============================================================================
