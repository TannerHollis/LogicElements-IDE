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
#include "../settings/AppSettings.h"
#include <algorithm>
#include <utility>

// Note: CodeBlockHighlighter implementation is in CodeBlockHighlighter.cpp.

// =============================================================================
// CodeBlockTextEdit: Smart Indentation & Code Formatting
// =============================================================================

CodeBlockTextEdit::CodeBlockTextEdit(QWidget* parent)
    : QPlainTextEdit(parent)
{
    m_lineNumberArea = new LineNumberArea(this);
    setObjectName("code");
    setLineWrapMode(QPlainTextEdit::NoWrap);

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
    // 14px on the left, for the dot that marks a problem, and 10px on the right
    return 24 + digitWidth * qMax(digits, 2);
}

void CodeBlockTextEdit::updateLineNumberAreaWidth(int /* newBlockCount */)
{
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
    updateGutterPlace();
}

void CodeBlockTextEdit::updateGutterPlace()
{
    const QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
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
    updateGutterPlace();
}

void CodeBlockTextEdit::applyTheme(const ThemeColors& theme)
{
    QString editorBg = theme.surfaceBg.isValid() ? theme.surfaceBg.name() : (theme.isDark ? "#1E1E24" : "#F8F9FA");
    QString editorFg = theme.textPrimary.isValid() ? theme.textPrimary.name() : (theme.isDark ? "#ECEFF1" : "#212121");
    QString selBg = theme.selectionBg.isValid() ? theme.selectionBg.name() : theme.primaryAccent.name();
    QString selFg = theme.onSelection().name();

    setStyleSheet(QString(
        "QPlainTextEdit {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: none;"
        "  padding: 0px;"
        "  font-family: 'Cascadia Mono', Consolas, monospace;"
        "  selection-background-color: %3;"
        "  selection-color: %4;"
        "}"
    ).arg(editorBg, editorFg, selBg, selFg));

    highlightCurrentLine();
    if (m_lineNumberArea) {
        m_lineNumberArea->update();
    }
}

void CodeBlockTextEdit::highlightCurrentLine()
{
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    const CodeColors colors = CodeColors::of(theme);
    QList<QTextEdit::ExtraSelection> extraSelections;

    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(colors.currentLine);
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        extraSelections.append(selection);
    }

    const int cursor = textCursor().position();
    for (const int at : {cursor, cursor - 1}) {
        const int other = matchingBracket(at);
        if (other < 0) continue;
        for (const int p : {at, other}) {
            QTextEdit::ExtraSelection bracket;
            bracket.format.setBackground(colors.bracket);
            bracket.cursor = QTextCursor(document());
            bracket.cursor.setPosition(p);
            bracket.cursor.setPosition(p + 1, QTextCursor::KeepAnchor);
            extraSelections.append(bracket);
        }
        break;
    }
    for (const Mark& m : std::as_const(m_marks)) {
        if (!isShown(m)) continue;
        QTextEdit::ExtraSelection mark;
        mark.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        mark.format.setUnderlineColor(m.isError ? theme.error() : theme.warning());
        mark.cursor = m.where;
        extraSelections.append(mark);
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

    QColor gutterBg = t.surfaceBg;
    QColor lineNumFg = t.textSecondary.isValid() ? t.textSecondary : (t.isDark ? QColor("#5C6370") : QColor("#9E9E9E"));
    QColor currLineNumFg = t.textPrimary;
    lineNumFg.setAlphaF(0.7f);

    painter.fillRect(event->rect(), gutterBg);

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    int currentBlockNum = textCursor().blockNumber();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const auto mark = std::find_if(m_marks.begin(), m_marks.end(), [this, &block](const Mark& m) {
                return isShown(m) && block.contains(m.where.selectionStart());
            });
            if (mark != m_marks.end()) {
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setPen(Qt::NoPen);
                painter.setBrush(mark->isError ? t.error() : t.warning());
                painter.drawEllipse(QPointF(9.0, top + 0.5 * fontMetrics().height()), 3.0, 3.0);
            }
            QString number = QString::number(blockNumber + 1);
            painter.setPen(blockNumber == currentBlockNum ? currLineNumFg : lineNumFg);
            painter.setFont(font());
            painter.drawText(0, top, m_lineNumberArea->width() - 10, fontMetrics().height(),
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

bool CodeBlockTextEdit::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        // These mean something here that differs from their meaning in the rest of the window.
        const auto* key = static_cast<QKeyEvent*>(event);
        const bool ctrl = key->modifiers() & Qt::ControlModifier;
        const bool mine = key->key() == Qt::Key_F3 || key->key() == Qt::Key_F8 || key->key() == Qt::Key_Escape
                          || (ctrl && (key->key() == Qt::Key_F || key->key() == Qt::Key_H || key->key() == Qt::Key_G || key->key() == Qt::Key_Slash));
        if (mine) {
            event->accept();
            return true;
        }
    }
    return QPlainTextEdit::event(event);
}

void CodeBlockTextEdit::wheelEvent(QWheelEvent* event)
{
    if (!(event->modifiers() & Qt::ControlModifier)) {
        QPlainTextEdit::wheelEvent(event);
        return;
    }
    QFont f = font();
    f.setPointSizeF(std::clamp(f.pointSizeF() + (event->angleDelta().y() > 0 ? 1.0 : -1.0), 6.0, 32.0));
    setFont(f);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
    AppSettings::setValue("codeEditor/fontSize", f.pointSizeF());
    event->accept();
}

void CodeBlockTextEdit::keyPressEvent(QKeyEvent* e)
{
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    const bool shift = e->modifiers() & Qt::ShiftModifier;
    if (ctrl && !(e->modifiers() & Qt::AltModifier)) {
        switch (e->key()) {
        case Qt::Key_F: emit findRequested(false); return;
        case Qt::Key_H: emit findRequested(true); return;
        case Qt::Key_G: emit goToLineRequested(); return;
        case Qt::Key_Slash: toggleComment(); return;
        default: break;
        }
    }
    if (shift && (e->modifiers() & Qt::AltModifier) && e->key() == Qt::Key_F) {
        emit formatRequested();
        return;
    }
    // Escape stays here. In a dialog it would throw the code away.
    if (e->key() == Qt::Key_Escape) { emit escapePressed(); return; }
    if (e->key() == Qt::Key_F3) { emit findNextRequested(shift); return; }
    if (e->key() == Qt::Key_F8) { nextProblem(); return; }
    if (isReadOnly()) {
        QPlainTextEdit::keyPressEvent(e);
        return;
    }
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
// Problems, brackets, comments, and layout
// =============================================================================

void CodeBlockTextEdit::setProblems(const QVector<Hdl::Problem>& problems)
{
    m_marks.clear();
    const int last = document()->characterCount() - 1;
    for (const Hdl::Problem& p : problems) {
        if (p.to <= p.from) continue;
        Mark mark{QTextCursor(document()), p.text, p.isError};
        mark.where.setPosition(std::clamp(p.from, 0, last));
        mark.where.setPosition(std::clamp(p.to, 0, last), QTextCursor::KeepAnchor);
        m_marks.append(mark);
    }
    highlightCurrentLine();
}

bool CodeBlockTextEdit::isShown(const Mark& mark) const
{
    const int at = textCursor().position();
    return mark.where.hasSelection() && (at < mark.where.selectionStart() || at > mark.where.selectionEnd());
}

QString CodeBlockTextEdit::problemAt(int position) const
{
    for (const Mark& m : m_marks) {
        if (m.where.hasSelection() && m.where.selectionStart() <= position && position <= m.where.selectionEnd()) return m.text;
    }
    return {};
}

void CodeBlockTextEdit::nextProblem()
{
    const int at = textCursor().position();
    int first = -1;
    int next = -1;
    for (const Mark& m : std::as_const(m_marks)) {
        const int start = m.where.selectionStart();
        if (first < 0 || start < first) first = start;
        if (start > at && (next < 0 || start < next)) next = start;
    }
    if (first < 0) return;
    QTextCursor c(document());
    c.setPosition(next < 0 ? first : next);
    setTextCursor(c);
    ensureCursorVisible();
}

int CodeBlockTextEdit::matchingBracket(int position) const
{
    constexpr int reach = 50000; // characters to search
    const QString opening = QStringLiteral("([{");
    const QString closing = QStringLiteral(")]}");
    const int end = document()->characterCount();
    if (position < 0 || position >= end) return -1;
    const QChar ch = document()->characterAt(position);
    const bool forward = opening.contains(ch);
    const qsizetype kind = forward ? opening.indexOf(ch) : closing.indexOf(ch);
    if (kind < 0) return -1;
    const QChar other = forward ? closing[kind] : opening[kind];
    int depth = 0;
    for (int i = position, n = 0; i >= 0 && i < end && n < reach; i += forward ? 1 : -1, ++n) {
        const QChar c = document()->characterAt(i);
        if (c == ch) ++depth;
        else if (c == other && --depth == 0) return i;
    }
    return -1;
}

void CodeBlockTextEdit::goToLine(int line)
{
    QTextCursor c(document()->findBlockByNumber(std::clamp(line, 1, blockCount()) - 1));
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    setTextCursor(c);
    centerCursor();
}

void CodeBlockTextEdit::toggleComment()
{
    if (isReadOnly()) return;
    QTextCursor edit = textCursor();
    const int first = document()->findBlock(edit.selectionStart()).blockNumber();
    const QTextBlock endBlock = document()->findBlock(edit.selectionEnd());
    // A selection that ends at the start of a line does not include that line.
    const bool beyond = edit.hasSelection() && endBlock.blockNumber() > first && edit.selectionEnd() == endBlock.position();
    const int last = endBlock.blockNumber() - (beyond ? 1 : 0);

    const auto indentOf = [](const QString& text) {
        int n = 0;
        while (n < text.size() && text[n].isSpace()) ++n;
        return n;
    };
    int depth = -1;
    bool all = true;
    for (int b = first; b <= last; ++b) {
        const QString text = document()->findBlockByNumber(b).text();
        if (text.trimmed().isEmpty()) continue;
        depth = depth < 0 ? indentOf(text) : std::min(depth, indentOf(text));
        all = all && text.trimmed().startsWith("//");
    }
    if (depth < 0) return;
    edit.beginEditBlock();
    for (int b = first; b <= last; ++b) {
        const QTextBlock block = document()->findBlockByNumber(b);
        const QString text = block.text();
        if (text.trimmed().isEmpty()) continue;
        QTextCursor line(block);
        if (all) {
            const int at = indentOf(text);
            line.setPosition(block.position() + at);
            const int length = text.mid(at + 2).startsWith(' ') ? 3 : 2;
            line.setPosition(block.position() + at + length, QTextCursor::KeepAnchor);
            line.removeSelectedText();
        } else {
            line.setPosition(block.position() + depth);
            line.insertText("// ");
        }
    }
    edit.endEditBlock();
}

bool CodeBlockTextEdit::formatCode(QString* error)
{
    QString problem;
    const QString before = toPlainText();
    const QString after = Hdl::format(before, &problem);
    if (error) *error = problem;
    if (!problem.isEmpty() || isReadOnly()) return false;
    if (after == before) return true;

    // Only white space differs, so the cursor belongs after as many other characters as before.
    const auto countInk = [](QStringView text) {
        return std::count_if(text.begin(), text.end(), [](QChar ch) { return !ch.isSpace(); });
    };
    const int cursor = textCursor().position();
    auto ink = countInk(QStringView(before).left(cursor));
    int at = 0;
    while (at < after.size() && ink > 0) {
        if (!after[at++].isSpace()) --ink;
    }
    if (cursor == before.size()) at = static_cast<int>(after.size());

    const int scroll = verticalScrollBar()->value();
    QTextCursor edit(document());
    edit.select(QTextCursor::Document);
    edit.insertText(after);
    QTextCursor c(document());
    c.setPosition(at);
    setTextCursor(c);
    verticalScrollBar()->setValue(scroll);
    ensureCursorVisible();
    return true;
}
