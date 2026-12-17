#include "stdafx.h"
#include "CodeBlockFindBar.h"
#include "CodeBlockTextEdit.h"
#include <QtGui/QIntValidator>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

CodeBlockFindBar::CodeBlockFindBar(CodeBlockTextEdit* editor, QWidget* parent)
    : QFrame(parent)
    , m_editor(editor)
    , m_find(new QLineEdit)
    , m_replace(new QLineEdit)
    , m_line(new QLineEdit)
    , m_matchCase(new QToolButton)
    , m_wholeWord(new QToolButton)
    , m_count(new QLabel)
    , m_findRow(new QWidget)
    , m_replaceRow(new QWidget)
    , m_lineRow(new QWidget)
{
    setObjectName("bar");
    const auto button = [this](const QString& text, const QString& tip, auto slot) {
        auto* b = new QPushButton(text);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        b->setAutoDefault(false); // Enter in a dialog would press it
        connect(b, &QPushButton::clicked, this, slot);
        return b;
    };
    const auto small = [](QToolButton* b, const QString& text, const QString& tip) {
        b->setText(text);
        b->setToolTip(tip);
        b->setProperty("tool", true);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };
    const auto smallButton = [this, small](const QString& text, const QString& tip, auto slot) {
        auto* b = small(new QToolButton, text, tip);
        connect(b, &QToolButton::clicked, this, slot);
        return b;
    };
    const auto row = [](QWidget* holder, std::initializer_list<QWidget*> widgets) {
        auto* layout = new QHBoxLayout(holder);
        layout->setContentsMargins(0, 0, 0, 0);
        for (QWidget* w : widgets) layout->addWidget(w, qobject_cast<QLineEdit*>(w) ? 1 : 0);
    };
    small(m_matchCase, "Aa", tr("Match case"))->setCheckable(true);
    small(m_wholeWord, tr("Word"), tr("Match whole words only"))->setCheckable(true);
    m_find->setPlaceholderText(tr("Find"));
    m_replace->setPlaceholderText(tr("Replace with"));
    m_line->setPlaceholderText(tr("Go to line"));
    m_line->setValidator(new QIntValidator(1, 10000000, m_line));
    m_count->setProperty("role", "muted");
    const auto go = [this] {
        m_editor->goToLine(m_line->text().toInt());
        leave();
    };
    row(m_findRow, {m_find, m_count, m_matchCase, m_wholeWord,
                    smallButton(QChar(0x2191), tr("Previous match (Shift+F3)"), [this] { findNext(true); }),
                    smallButton(QChar(0x2193), tr("Next match (F3)"), [this] { findNext(); }),
                    smallButton(QChar(0x2715), tr("Close (Esc)"), [this] { leave(); })});
    row(m_replaceRow, {m_replace, button(tr("Replace"), tr("Replace this match"), [this] { replaceOne(); }),
                       button(tr("Replace All"), tr("Replace every match"), [this] { replaceAll(); })});
    row(m_lineRow, {m_line, button(tr("Go"), tr("Go to this line"), go)});
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 6, 8, 6);
    layout->setSpacing(6);
    for (QWidget* w : {m_findRow, m_replaceRow, m_lineRow}) layout->addWidget(w);

    connect(m_find, &QLineEdit::textEdited, this, [this] {
        // Look again from the start of the current match, so it stays put while it still fits.
        QTextCursor c = m_editor->textCursor();
        c.setPosition(c.selectionStart());
        m_editor->setTextCursor(c);
        findNext();
        updateCount();
    });
    for (QToolButton* box : {m_matchCase, m_wholeWord}) connect(box, &QToolButton::toggled, this, &CodeBlockFindBar::updateCount);
    connect(m_editor, &QPlainTextEdit::textChanged, this, [this] {
        if (isVisible()) updateCount();
    });
    connect(m_editor, &CodeBlockTextEdit::findRequested, this, [this](bool replace) { open(replace ? Mode::Replace : Mode::Find); });
    connect(m_editor, &CodeBlockTextEdit::goToLineRequested, this, [this] { open(Mode::Line); });
    connect(m_editor, &CodeBlockTextEdit::findNextRequested, this, &CodeBlockFindBar::findNext);
    connect(m_editor, &CodeBlockTextEdit::escapePressed, this, &QWidget::hide);
    for (QLineEdit* edit : {m_find, m_replace, m_line}) edit->installEventFilter(this);
    hide();
}

void CodeBlockFindBar::open(Mode mode)
{
    m_findRow->setVisible(mode != Mode::Line);
    m_replaceRow->setVisible(mode == Mode::Replace);
    m_lineRow->setVisible(mode == Mode::Line);
    show();
    if (mode == Mode::Line) {
        m_line->setText(QString::number(m_editor->textCursor().blockNumber() + 1));
        m_line->setFocus();
        m_line->selectAll();
        return;
    }
    const QString selected = m_editor->textCursor().selectedText();
    if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator)) m_find->setText(selected);
    m_find->setFocus();
    m_find->selectAll();
    updateCount();
}

void CodeBlockFindBar::leave()
{
    hide();
    m_editor->setFocus();
}

QTextDocument::FindFlags CodeBlockFindBar::flags(bool backward) const
{
    QTextDocument::FindFlags f;
    f.setFlag(QTextDocument::FindBackward, backward);
    f.setFlag(QTextDocument::FindCaseSensitively, m_matchCase->isChecked());
    f.setFlag(QTextDocument::FindWholeWords, m_wholeWord->isChecked());
    return f;
}

void CodeBlockFindBar::findNext(bool backward)
{
    if (m_find->text().isEmpty()) return;
    const QTextDocument* doc = m_editor->document();
    QTextCursor found = doc->find(m_find->text(), m_editor->textCursor(), flags(backward));
    if (found.isNull()) { // go round
        QTextCursor edge(m_editor->document());
        edge.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        found = doc->find(m_find->text(), edge, flags(backward));
    }
    if (found.isNull()) return;
    m_editor->setTextCursor(found);
    m_editor->ensureCursorVisible();
}

void CodeBlockFindBar::updateCount()
{
    int n = 0;
    if (!m_find->text().isEmpty()) {
        QTextCursor c(m_editor->document());
        while (!(c = m_editor->document()->find(m_find->text(), c, flags())).isNull()) ++n;
    }
    m_count->setText(m_find->text().isEmpty() ? QString() : n == 0 ? tr("No matches") : n == 1 ? tr("1 match") : tr("%1 matches").arg(n));
}

bool CodeBlockFindBar::replaceOne()
{
    QTextCursor c = m_editor->textCursor();
    const auto sensitivity = m_matchCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const bool onMatch = !m_editor->isReadOnly() && !m_find->text().isEmpty()
                         && c.selectedText().compare(m_find->text(), sensitivity) == 0;
    if (onMatch) {
        c.insertText(m_replace->text());
        m_editor->setTextCursor(c);
    }
    findNext();
    return onMatch;
}

int CodeBlockFindBar::replaceAll()
{
    if (m_find->text().isEmpty() || m_editor->isReadOnly()) return 0;
    QTextCursor edit(m_editor->document());
    edit.beginEditBlock();
    int n = 0;
    QTextCursor c(m_editor->document());
    while (!(c = m_editor->document()->find(m_find->text(), c, flags())).isNull()) {
        c.insertText(m_replace->text());
        ++n;
    }
    edit.endEditBlock();
    return n;
}

bool CodeBlockFindBar::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) {
        auto* key = static_cast<QKeyEvent*>(event);
        const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
        const bool next = key->key() == Qt::Key_F3 || (enter && watched == m_find);
        if (key->key() == Qt::Key_Escape || next || enter) {
            // Handled here completely, so that Enter doesn't press OK in the dialog.
            event->accept();
            if (event->type() == QEvent::ShortcutOverride) return true;
            if (next) {
                findNext(key->modifiers() & Qt::ShiftModifier);
            } else if (enter && watched == m_replace) {
                replaceOne();
            } else {
                if (enter) m_editor->goToLine(m_line->text().toInt());
                leave();
            }
            return true;
        }
    }
    return QFrame::eventFilter(watched, event);
}
