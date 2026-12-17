#pragma once

#include <QtWidgets/QPlainTextEdit>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QTextBlock>
#include <QtGui/QResizeEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QMouseEvent>
#include "../styles/ThemeManager.h"
#include "CodeBlockHighlighter.h"
#include "HdlLanguage.h"

class LineNumberArea;

/**
 * @class CodeBlockTextEdit
 * @brief Plain text editor with line numbering, smart auto-indentation and delimiter handling for C code blocks.
 *
 * It also underlines problems, marks the bracket that pairs with the one at the cursor, comments lines out, and formats the
 * code. CodeBlockAssist adds completion, and CodeBlockFindBar adds search.
 */
class CodeBlockTextEdit : public QPlainTextEdit
{
    Q_OBJECT
    friend class LineNumberArea;
public:
    explicit CodeBlockTextEdit(QWidget* parent = nullptr);
    ~CodeBlockTextEdit() override = default;

    void applyTheme(const ThemeColors& theme);

    void lineNumberAreaPaintEvent(QPaintEvent* event);
    void lineNumberAreaMousePressEvent(QMouseEvent* event);
    int lineNumberAreaWidth() const;

    void setFont(const QFont& font);
    void handleReturn();
    void handleTab();
    void handleBacktab();
    bool handleClosingBrace();
    bool handleAutoClose(QKeyEvent* e);
    bool handleTypeThrough(QKeyEvent* e);
    bool handleBackspace();

    /// Underline problems and mark their lines in the gutter. The marks move with the text.
    void setProblems(const QVector<Hdl::Problem>& problems);
    /// What is wrong at a position, or nothing.
    QString problemAt(int position) const;
    /// Move to the next problem, going round at the end.
    void nextProblem();
    /// Put // before every selected line, or take it away if they all have one.
    void toggleComment();
    /// Lay out the code again, in one undo step. If that isn't possible, nothing changes and `error` says why.
    bool formatCode(QString* error = nullptr);
    /// Select a line, counting from 1, and scroll to it.
    void goToLine(int line);
    /// Position of the bracket that pairs with the one at `position`, or -1.
    int matchingBracket(int position) const;

signals:
    void findRequested(bool replace);
    void findNextRequested(bool backward);
    void goToLineRequested();
    void escapePressed();
    void formatRequested();

protected:
    bool event(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* e) override;

private slots:
    void updateLineNumberAreaWidth(int newBlockCount = 0);
    void highlightCurrentLine();
    void updateLineNumberArea(const QRect& rect, int dy);

private:
    struct Mark
    {
        QTextCursor where;
        QString text;
        bool isError;
    };
    /// Nothing is marked while the cursor is on it: it may not be finished.
    bool isShown(const Mark& mark) const;
    void updateGutterPlace();

    LineNumberArea* m_lineNumberArea{nullptr};
    QVector<Mark> m_marks;
};

/**
 * @class LineNumberArea
 * @brief Gutter widget displaying line numbers on the left of CodeBlockTextEdit.
 */
class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(CodeBlockTextEdit* editor)
        : QWidget(editor), m_editor(editor) {}

    QSize sizeHint() const override {
        return QSize(m_editor ? m_editor->lineNumberAreaWidth() : 0, 0);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        if (m_editor) m_editor->lineNumberAreaPaintEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (m_editor) m_editor->lineNumberAreaMousePressEvent(event);
        QWidget::mousePressEvent(event);
    }

private:
    CodeBlockTextEdit* m_editor{nullptr};
};

using HdlBlockHighlighter = CodeBlockHighlighter;
using HdlBlockTextEdit = CodeBlockTextEdit;
