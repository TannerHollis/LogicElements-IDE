#pragma once

#include <QtWidgets/QPlainTextEdit>
#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextCharFormat>
#include <QtCore/QRegularExpression>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QTextBlock>
#include <QtGui/QResizeEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QMouseEvent>
#include "../styles/ThemeManager.h"

class CodeBlockHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit CodeBlockHighlighter(QTextDocument* parent = nullptr, bool isDark = true);
    void setScopedVariables(const QStringList& varNames);
    void setDarkMode(bool isDark);
    void applyTheme(const ThemeColors& theme);

protected:
    void highlightBlock(const QString& text) override;

private:
    void setupRules();

    bool m_isDark{true};
    ThemeColors m_theme;
    QStringList m_scopedVars;
    struct HighlightingRule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<HighlightingRule> m_highlightingRules;
    QVector<HighlightingRule> m_variableRules;
    QTextCharFormat m_commentFormat;
};

class LineNumberArea;

/**
 * @class CodeBlockTextEdit
 * @brief Plain text editor with line numbering, smart auto-indentation and delimiter handling for C code blocks.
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

protected:
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* e) override;

private slots:
    void updateLineNumberAreaWidth(int newBlockCount = 0);
    void highlightCurrentLine();
    void updateLineNumberArea(const QRect& rect, int dy);

private:
    LineNumberArea* m_lineNumberArea{nullptr};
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
