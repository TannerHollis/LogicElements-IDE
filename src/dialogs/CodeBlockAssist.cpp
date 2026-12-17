#include "stdafx.h"
#include "CodeBlockAssist.h"
#include "CodeBlockHighlighter.h"
#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"
#include <QtGui/QHelpEvent>
#include <QtGui/QScreen>
#include <QtGui/QTextBlock>
#include <QtGui/QTextDocument>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QToolTip>
#include <algorithm>
#include <utility>

namespace {

constexpr int kRowsShown = 9;
constexpr int kKind = Qt::UserRole;
constexpr int kDetail = Qt::UserRole + 1;

/// A letter that tells what a row is, and its color.
std::pair<QString, QColor> glyph(Hdl::SymbolKind kind)
{
    const CodeColors c = CodeColors::of(ThemeManager::instance()->currentTheme());
    switch (kind) {
    case Hdl::SymbolKind::Input: return {"i", c.port};
    case Hdl::SymbolKind::Output: return {"o", c.port};
    case Hdl::SymbolKind::Variable: return {"v", c.variable};
    case Hdl::SymbolKind::Register: return {"r", c.number};
    case Hdl::SymbolKind::Parameter: return {"a", c.number};
    case Hdl::SymbolKind::Function:
    case Hdl::SymbolKind::Builtin: return {"f", c.function};
    case Hdl::SymbolKind::Keyword: return {"k", c.keyword};
    case Hdl::SymbolKind::Type: return {"t", c.type};
    case Hdl::SymbolKind::Member: return {"m", c.function};
    default: return {"w", c.port};
    }
}

class RowPainter : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
    {
        return {100, option.fontMetrics.height() + 6};
    }

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const ThemeColors& t = ThemeManager::instance()->currentTheme();
        const bool selected = option.state & QStyle::State_Selected;
        p->save();
        if (selected) p->fillRect(option.rect, t.selectionBg);
        const auto [letter, color] = glyph(static_cast<Hdl::SymbolKind>(index.data(kKind).toInt()));
        QRect r = option.rect.adjusted(8, 0, -8, 0);
        p->setFont(option.font);
        p->setPen(selected ? t.onSelection() : color);
        p->drawText(r, Qt::AlignVCenter | Qt::AlignLeft, letter);
        r.setLeft(r.left() + 20);
        p->setPen(selected ? t.onSelection() : t.textPrimary);
        const QString text = option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, r.width());
        p->drawText(r, Qt::AlignVCenter | Qt::AlignLeft, text);
        r.setLeft(r.left() + option.fontMetrics.horizontalAdvance(text) + 16);
        p->setPen(selected ? t.onSelection() : t.textSecondary);
        p->drawText(r, Qt::AlignVCenter | Qt::AlignRight,
                    option.fontMetrics.elidedText(index.data(kDetail).toString(), Qt::ElideRight, r.width()));
        p->restore();
    }
};

bool inWord(QChar c) { return c.isLetterOrNumber() || c == '_'; }

/// "float clamp(value, low, high)", with one of the parameters in bold.
QString signature(const Hdl::Symbol& f, int bold = -1)
{
    QStringList parameters;
    for (int i = 0; i < f.parameters.size(); ++i) {
        const QString text = f.parameters[i].toHtmlEscaped();
        parameters << (i == bold ? "<b>" + text + "</b>" : text);
    }
    return QStringLiteral("%1 %2(%3)").arg(f.type.toHtmlEscaped(), f.name.toHtmlEscaped(), parameters.join(", "));
}

} // namespace

CodeBlockAssist::CodeBlockAssist(CodeBlockTextEdit* edit, std::function<Hdl::Context()> context)
    : QObject(edit)
    , m_edit(edit)
    , m_context(std::move(context))
    // Windows of their own, so that a small editor doesn't cut them off. They never take the keyboard.
    , m_list(new QFrame(edit, Qt::ToolTip | Qt::FramelessWindowHint))
    , m_rows(new QListWidget)
    , m_doc(new QLabel)
    , m_hint(new QLabel(edit, Qt::ToolTip | Qt::FramelessWindowHint))
{
    for (QWidget* w : {static_cast<QWidget*>(m_list), static_cast<QWidget*>(m_hint)}) {
        w->setObjectName("assist");
        w->setAttribute(Qt::WA_ShowWithoutActivating);
        w->setFocusPolicy(Qt::NoFocus);
        w->hide();
    }
    m_rows->setFocusPolicy(Qt::NoFocus);
    m_rows->setFrameShape(QFrame::NoFrame);
    m_rows->setUniformItemSizes(true);
    m_rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rows->setItemDelegate(new RowPainter(m_rows));
    m_doc->setWordWrap(true);
    m_doc->setTextFormat(Qt::RichText);
    m_doc->setContentsMargins(8, 6, 8, 6);
    m_hint->setWordWrap(true);
    m_hint->setTextFormat(Qt::RichText);
    m_hint->setContentsMargins(8, 5, 8, 5);
    auto* layout = new QVBoxLayout(m_list);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    layout->addWidget(m_rows);
    layout->addWidget(m_doc);

    m_edit->installEventFilter(this);
    m_edit->viewport()->installEventFilter(this);
    m_edit->viewport()->setMouseTracking(true);
    connect(m_rows, &QListWidget::currentRowChanged, this, &CodeBlockAssist::describe);
    connect(m_rows, &QListWidget::itemClicked, this, &CodeBlockAssist::accept);
    connect(m_edit, &QPlainTextEdit::textChanged, this, [this] {
        // The editor may still move the cursor, for example between a new pair of brackets.
        if (std::exchange(m_typed, false)) QTimer::singleShot(0, this, &CodeBlockAssist::afterTyping);
    });
    connect(m_edit, &QPlainTextEdit::cursorPositionChanged, this, &CodeBlockAssist::afterMoving);
    connect(m_edit->verticalScrollBar(), &QScrollBar::valueChanged, this, &CodeBlockAssist::hide);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &CodeBlockAssist::restyle);
    restyle();
}

void CodeBlockAssist::restyle()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    const QString style = QStringLiteral("QFrame#assist, QLabel#assist { background-color: %1; color: %2; border: 1px solid %3; }"
                                         "QListWidget { background-color: %1; border: none; outline: none; }"
                                         "QFrame#assist QLabel { color: %4; border: none; border-top: 1px solid %3; }")
                              .arg(t.surfaceBg.name(), t.textPrimary.name(), t.borderColor.name(), t.textSecondary.name());
    m_list->setStyleSheet(style);
    m_hint->setStyleSheet(style);
}

void CodeBlockAssist::hide()
{
    m_hinting = false;
    m_list->hide();
    m_hint->hide();
}

bool CodeBlockAssist::listVisible() const { return m_list->isVisible(); }

QStringList CodeBlockAssist::listed() const
{
    QStringList all;
    for (int i = 0; m_list->isVisible() && i < m_rows->count(); ++i) all << m_rows->item(i)->text();
    return all;
}

QString CodeBlockAssist::hintText() const { return m_hint->isVisible() ? m_hint->text() : QString(); }

// --- Completion -------------------------------------------------------------

void CodeBlockAssist::afterTyping()
{
    const QTextCursor c = m_edit->textCursor();
    const QString before = c.block().text().left(c.positionInBlock());
    qsizetype word = before.size();
    while (word > 0 && inWord(before[word - 1])) --word;
    const bool typing = word < before.size() && !before[word].isDigit();
    if (typing || before.endsWith('.')) complete();
    else m_list->hide();
    if (std::exchange(m_wantsHint, false)) hint();
}

void CodeBlockAssist::afterMoving()
{
    if (m_list->isVisible()) {
        const QTextCursor c = m_edit->textCursor();
        if (c.position() < m_start || c.block() != m_edit->document()->findBlock(m_start)) m_list->hide();
    }
    if (m_hinting) hint();
}

void CodeBlockAssist::complete(bool forced)
{
    const int cursor = m_edit->textCursor().position();
    const QString code = m_edit->toPlainText();
    const Hdl::Completions found = Hdl::complete(code, cursor, m_context(), forced);
    const QString typed = code.mid(found.start, cursor - found.start);
    // When the only choice is there already, nothing is left to choose.
    if (found.items.isEmpty() || m_edit->isReadOnly() || (found.items.size() == 1 && found.items[0].name == typed)) {
        m_list->hide();
        return;
    }
    m_items = found.items;
    m_start = found.start;

    const QSignalBlocker quiet(m_rows);
    m_rows->clear();
    m_rows->setFont(m_edit->font());
    const QFontMetrics metrics(m_rows->font());
    int widest = 0;
    int exact = 0;
    for (const Hdl::Symbol& s : std::as_const(m_items)) {
        auto* row = new QListWidgetItem(s.name, m_rows);
        row->setData(kKind, static_cast<int>(s.kind));
        row->setData(kDetail, s.detail());
        if (s.name == typed) exact = m_rows->count() - 1;
        widest = std::max(widest, metrics.horizontalAdvance(s.name + s.detail()) + 16);
    }
    m_rows->setCurrentRow(exact);
    const int shown = std::min(m_rows->count(), kRowsShown);
    m_rows->setFixedHeight(shown * m_rows->sizeHintForRow(0));
    m_list->setFixedWidth(std::clamp(widest + 60, 280, 560));
    m_list->show();
    m_list->raise();
    describe();
}

/// Show the description of the selected row below the list.
void CodeBlockAssist::describe()
{
    const int row = m_rows->currentRow();
    if (row < 0 || row >= m_items.size()) return;
    const QString doc = m_items[row].doc.toHtmlEscaped();
    m_doc->setText(doc);
    m_doc->setVisible(!doc.isEmpty());
    if (!doc.isEmpty()) m_doc->setFixedHeight(m_doc->heightForWidth(m_list->width() - 2));
    fitList();
}

void CodeBlockAssist::accept()
{
    const int row = m_rows->currentRow();
    if (!m_list->isVisible() || row < 0 || row >= m_items.size()) return;
    const Hdl::Symbol item = m_items[row];
    m_list->hide();
    QTextCursor c = m_edit->textCursor();
    const int end = c.position();
    c.setPosition(m_start);
    c.setPosition(end, QTextCursor::KeepAnchor);
    const bool call = item.isFunction() && m_edit->document()->characterAt(end) != '(';
    c.insertText(call ? item.name + "()" : item.name);
    if (call && !item.parameters.isEmpty()) c.movePosition(QTextCursor::Left);
    m_edit->setTextCursor(c);
    m_edit->setFocus();
    if (call && !item.parameters.isEmpty()) hint();
}

void CodeBlockAssist::moveRow(int rows)
{
    m_rows->setCurrentRow(std::clamp(m_rows->currentRow() + rows, 0, m_rows->count() - 1));
}

// --- Hints, help, and definitions -------------------------------------------

void CodeBlockAssist::hint()
{
    const int cursor = m_edit->textCursor().position();
    const Hdl::CallHint call = Hdl::callAt(m_edit->toPlainText(), cursor, m_context());
    m_hinting = call.valid;
    if (!call.valid) {
        m_hint->hide();
        return;
    }
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QString shown = signature(call.function, call.argument);
    if (!call.function.doc.isEmpty()) {
        shown += QStringLiteral("<br><span style=\"color:%1\">%2</span>").arg(t.textSecondary.name(), call.function.doc.toHtmlEscaped());
    }
    m_hint->setText(shown);
    QTextDocument plain;
    plain.setDefaultFont(m_hint->font());
    plain.setHtml(shown);
    m_hint->setFixedWidth(std::min(static_cast<int>(plain.idealWidth()) + 24, 620));
    m_hint->setFixedHeight(m_hint->heightForWidth(m_hint->width()));
    putBeside(m_hint, cursor, true);
    m_hint->show();
    m_hint->raise();
}

QString CodeBlockAssist::helpAt(int position) const
{
    if (const QString problem = m_edit->problemAt(position); !problem.isEmpty()) return problem.toHtmlEscaped();
    const QString code = m_edit->toPlainText();
    const Hdl::Token word = Hdl::wordAt(code, position);
    Hdl::Symbol s;
    if (word.text.isEmpty()) return {};
    if (word.from > 0 && code[word.from - 1] == '.') {
        for (const Hdl::Symbol& member : Hdl::complete(code, word.from, m_context()).items) {
            if (member.name == word.text) return QStringLiteral("<p>float .%1</p><p>%2</p>").arg(member.name, member.doc);
        }
        return {};
    }
    if (!Hdl::lookUp(code, word.from, word.text, m_context(), &s)) return {};
    QString title = s.isFunction() ? signature(s) : (s.name + ": " + s.detail()).toHtmlEscaped();
    if (s.kind == Hdl::SymbolKind::Keyword || s.kind == Hdl::SymbolKind::Type) title = s.name;
    QString shown = "<p style=\"white-space:pre\">" + title + "</p>";
    if (!s.doc.isEmpty()) shown += "<p>" + s.doc.toHtmlEscaped() + "</p>";
    return shown;
}

bool CodeBlockAssist::goToDefinition(int position)
{
    const QString code = m_edit->toPlainText();
    const Hdl::Token word = Hdl::wordAt(code, position);
    Hdl::Symbol s;
    if (word.text.isEmpty() || !Hdl::lookUp(code, word.from, word.text, m_context(), &s) || s.declaredAt < 0) return false;
    QTextCursor c(m_edit->document());
    c.setPosition(s.declaredAt);
    c.setPosition(s.declaredAt + static_cast<int>(s.name.size()), QTextCursor::KeepAnchor);
    m_edit->setTextCursor(c);
    m_edit->ensureCursorVisible();
    return true;
}

// --- Events -----------------------------------------------------------------

void CodeBlockAssist::fitList()
{
    m_list->setFixedHeight(m_rows->height() + (m_doc->isHidden() ? 0 : m_doc->height()) + 2);
    putBeside(m_list, m_start, false);
}

void CodeBlockAssist::putBeside(QWidget* popup, int position, bool above) const
{
    QTextCursor c(m_edit->document());
    c.setPosition(std::clamp(position, 0, m_edit->document()->characterCount() - 1));
    const QRect r = m_edit->cursorRect(c);
    const QRect screen = m_edit->screen()->availableGeometry();
    const QPoint below = m_edit->viewport()->mapToGlobal(r.bottomLeft()) + QPoint(0, 3);
    const QPoint over = m_edit->viewport()->mapToGlobal(r.topLeft()) - QPoint(0, popup->height() + 3);
    const bool up = above ? over.y() >= screen.top() : below.y() + popup->height() > screen.bottom();
    QPoint p = up ? over : below;
    p.setX(std::clamp(p.x(), screen.left(), std::max(screen.left(), screen.right() - popup->width())));
    popup->move(p);
}

bool CodeBlockAssist::handleKey(QKeyEvent* key)
{
    const bool ctrl = key->modifiers() & Qt::ControlModifier;
    const bool shift = key->modifiers() & Qt::ShiftModifier;
    const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
    if (ctrl && key->key() == Qt::Key_Space) {
        if (shift) hint();
        else complete(true);
        return true;
    }
    if (key->key() == Qt::Key_F12) {
        goToDefinition(m_edit->textCursor().position());
        return true;
    }
    if (m_list->isVisible() && !ctrl) {
        switch (key->key()) {
        case Qt::Key_Down: moveRow(1); return true;
        case Qt::Key_Up: moveRow(-1); return true;
        case Qt::Key_PageDown: moveRow(kRowsShown - 1); return true;
        case Qt::Key_PageUp: moveRow(1 - kRowsShown); return true;
        case Qt::Key_Escape: m_list->hide(); return true;
        case Qt::Key_Tab: accept(); return true;
        case Qt::Key_Return:
        case Qt::Key_Enter: {
            if (shift) break;
            // When the word is complete already, Enter means a new line.
            const QString typed = m_edit->toPlainText().mid(m_start, m_edit->textCursor().position() - m_start);
            if (m_rows->currentItem() && m_rows->currentItem()->text() == typed) break;
            accept();
            return true;
        }
        default: break;
        }
    }
    if (m_hint->isVisible() && key->key() == Qt::Key_Escape) {
        m_hinting = false;
        m_hint->hide();
        return true;
    }
    if (key->text() == "(" || key->text() == ",") m_wantsHint = true;
    if (enter) hide();
    const bool character = !key->text().isEmpty() && key->text()[0].isPrint() && !ctrl;
    m_typed = !m_edit->isReadOnly() && !enter && key->key() != Qt::Key_Tab
              && (character || (key->key() == Qt::Key_Backspace && m_list->isVisible()));
    return false;
}

bool CodeBlockAssist::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::ShortcutOverride: {
        const auto* key = static_cast<QKeyEvent*>(event);
        const bool popup = m_list->isVisible() || m_hint->isVisible();
        if (watched == m_edit
            && (key->key() == Qt::Key_F12 || (popup && key->key() == Qt::Key_Escape)
                || (key->key() == Qt::Key_Space && key->modifiers() & Qt::ControlModifier))) {
            event->accept();
            return true;
        }
        break;
    }
    case QEvent::KeyPress:
        if (watched == m_edit && handleKey(static_cast<QKeyEvent*>(event))) return true;
        break;
    case QEvent::FocusOut:
    case QEvent::Hide:
    case QEvent::Resize:
        if (watched == m_edit) hide();
        break;
    case QEvent::MouseButtonPress: {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (watched != m_edit->viewport()) break;
        hide();
        if (mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::ControlModifier) {
            const QTextCursor c = m_edit->cursorForPosition(mouse->pos());
            m_edit->setTextCursor(c);
            goToDefinition(c.position());
            return true;
        }
        break;
    }
    case QEvent::ToolTip: {
        if (watched != m_edit->viewport()) break;
        const auto* help = static_cast<QHelpEvent*>(event);
        const QTextCursor c = m_edit->cursorForPosition(help->pos());
        const QRect r = m_edit->cursorRect(c);
        const bool onText = std::abs(help->pos().x() - r.x()) < 20 && r.top() <= help->pos().y() && help->pos().y() <= r.bottom();
        const QString text = onText ? helpAt(c.position()) : QString();
        if (text.isEmpty()) QToolTip::hideText();
        else QToolTip::showText(help->globalPos(), text, m_edit->viewport());
        return true;
    }
    default: break;
    }
    return QObject::eventFilter(watched, event);
}
