#include "stdafx.h"
#include "HistoryPanel.h"
#include "../settings/AppSettings.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QDate>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>
#include <algorithm>

namespace {
constexpr int Number = Qt::UserRole; // of the line in m_places
}

HistoryPanel::HistoryPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("history");
    m_tree->setHeaderLabels({tr("Step"), tr("Time"), tr("Author")});
    m_tree->setRootIsDecorated(false);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
        const bool isOnlyOne = m_tree->selectedItems().size() == 1; // more are chosen to compare them
        if (isOnlyOne && !placeOf(item).isMark()) goTo(placeOf(item));
    });
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) { goTo(placeOf(item)); });
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &HistoryPanel::updateButtons);
    layout->addWidget(m_tree, 1);

    m_note = new QLineEdit(this);
    m_note->setPlaceholderText(tr("Note for the selected save"));
    connect(m_note, &QLineEdit::editingFinished, this, &HistoryPanel::takeNote);
    layout->addWidget(m_note);

    auto* buttons = new QHBoxLayout;
    m_goBtn = new QPushButton(tr("Go There"), this);
    m_goBtn->setToolTip(tr("Bring the project back to the selected line. Undo leads back"));
    connect(m_goBtn, &QPushButton::clicked, this, [this] { goTo(selectedPlaces().value(0)); });
    m_compareBtn = new QPushButton(tr("Compare"), this);
    m_compareBtn->setToolTip(tr("List what changed between the two selected lines, or from the selected one until now"));
    connect(m_compareBtn, &QPushButton::clicked, this, [this] { emit compareRequested(selectedPlaces()); });
    buttons->addWidget(m_goBtn);
    buttons->addWidget(m_compareBtn);
    layout->addLayout(buttons);

    m_hint = new QLabel(tr("Nobody is named as the author yet. Your name is in the options, under General & Storage."), this);
    m_hint->setWordWrap(true);
    setRole(m_hint, "muted small");
    layout->addWidget(m_hint);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { showHistory(m_history); });
    updateButtons();
}

void HistoryPanel::showHistory(const ProjectHistory& history)
{
    m_history = history;
    m_isStale = true;
    if (isVisible()) fill();
}

void HistoryPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_isStale) fill();
}

void HistoryPanel::fill()
{
    const QList<HistoryPlace> selected = selectedPlaces();
    const QSignalBlocker quiet(m_tree);
    m_tree->clear();
    m_places = m_history.timeline();
    m_isStale = false;
    // A state can have a line for its step and one for each save of it. The first of them is the present one
    const auto present = std::find_if(m_places.cbegin(), m_places.cend(), [this](const HistoryPlace& place) { return m_history.indexOf(place) == m_history.index(); });
    QTreeWidgetItem* presentLine = nullptr;
    for (qsizetype i = m_places.size() - 1; i >= 0; --i) {
        const bool isPresent = present != m_places.cend() && *present == m_places[i];
        QTreeWidgetItem* line = addLine(m_places[i], isPresent);
        line->setData(0, Number, int(i));
        if (isPresent) presentLine = line;
    }
    select(selected);
    if (presentLine) m_tree->scrollToItem(presentLine);
    m_hint->setVisible(AppSettings::userName().isEmpty());
    updateButtons();
}

QTreeWidgetItem* HistoryPanel::addLine(const HistoryPlace& place, bool isPresent)
{
    const QDateTime time = m_history.timeOf(place);
    const bool isToday = time.date() == QDate::currentDate();
    auto* line = new QTreeWidgetItem(m_tree, {m_history.titleOf(place), time.toString(isToday ? "hh:mm" : "yyyy-MM-dd hh:mm"), m_history.authorOf(place)});

    QStringList tip{line->text(0)};
    if (time.isValid()) tip << time.toString("yyyy-MM-dd hh:mm:ss");
    if (!line->text(2).isEmpty()) tip << line->text(2);
    if (place.isMark()) line->setIcon(0, themedIcon("save"));
    const bool isUndone = !place.isMark() && place.index > m_history.index();
    if (isUndone) tip << tr("Undone. Redo leads there, until you change something");

    QFont font = m_tree->font();
    font.setBold(isPresent);
    font.setItalic(isUndone);
    for (int column = 0; column < 3; ++column) {
        line->setFont(column, font);
        line->setToolTip(column, tip.join('\n'));
        if (isUndone) line->setForeground(column, QColor(ThemeManager::instance()->currentTheme().textSecondary));
    }
    return line;
}

HistoryPlace HistoryPanel::placeOf(const QTreeWidgetItem* item) const
{
    return m_places.value(item->data(0, Number).toInt());
}

QList<HistoryPlace> HistoryPanel::selectedPlaces() const
{
    QList<int> lines;
    for (const QTreeWidgetItem* item : m_tree->selectedItems()) lines.append(item->data(0, Number).toInt());
    std::sort(lines.begin(), lines.end());
    QList<HistoryPlace> places;
    for (int line : lines) places.append(m_places.value(line));
    return places;
}

void HistoryPanel::select(const QList<HistoryPlace>& places)
{
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = m_tree->topLevelItem(i);
        item->setSelected(places.contains(placeOf(item)));
    }
}

void HistoryPanel::goTo(const HistoryPlace& place)
{
    // Later, because the list is filled again then, and the click isn't over yet
    QTimer::singleShot(0, this, [this, place] { emit goToRequested(place); });
}

void HistoryPanel::takeNote()
{
    const QList<HistoryPlace> places = selectedPlaces();
    if (places.size() != 1 || !places.first().isMark()) return;
    const int mark = places.first().index;
    const QString note = m_note->text().trimmed();
    if (note != m_history.marks().at(mark).note) emit noteChanged(mark, note);
}

void HistoryPanel::updateButtons()
{
    const QList<HistoryPlace> places = selectedPlaces();
    const bool isMark = places.size() == 1 && places.first().isMark();
    m_note->setEnabled(isMark);
    m_note->setText(isMark ? m_history.marks().at(places.first().index).note : QString());
    m_goBtn->setEnabled(places.size() == 1);
    m_compareBtn->setEnabled(places.size() == 1 || places.size() == 2);
}
