#include "stdafx.h"
#include "IoPinPages.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QApplication>

PinPage::PinPage(PinKind kind, QWidget* parent)
    : QWidget(parent)
    , m_kind(kind)
    , m_note(new QLabel(this))
    , m_table(new QTableWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    layout->setContentsMargins(6, 6, 6, 6);

    m_note->setProperty("role", "muted");
    m_note->setWordWrap(true);
    layout->addWidget(m_note);

    QStringList titles{tr("Pin"), tr("Name from the Board"), tr("Your Name")};
    if (kind == PinKind::DigitalInput) titles << tr("Debounce");
    m_table->setColumnCount(static_cast<int>(titles.size()));
    m_table->setHorizontalHeaderLabels(titles);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(YourNameColumn, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    layout->addWidget(m_table, 1);
    layout->addStretch();
}

void PinPage::populate(const BoardProfile& profile)
{
    const int count = profile.pinCount(m_kind);
    const bool output = m_kind == PinKind::DigitalOutput || m_kind == PinKind::AnalogOutput;
    const bool analog = m_kind == PinKind::AnalogInput || m_kind == PinKind::AnalogOutput;
    m_note->setText(count > 0 ? tr("The elements show the name from the board. Where you write your own, they show yours.")
                              : tr("%1 has no %2 %3.").arg(profile.name(), analog ? tr("analog") : tr("digital"), output ? tr("outputs") : tr("inputs")));
    m_table->setVisible(count > 0);
    m_table->setRowCount(0);
    m_table->setRowCount(qMax(0, count));

    for (int i = 0; i < count; ++i) {
        const PinInfo pin = profile.getPinInfo(BoardProfile::pinAddress(m_kind, i));
        QString label = BoardProfile::pinLabel(m_kind, i);
        // Made-up pins of the simulator and of boards that only told their numbers
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_") && !pin.pin.startsWith("SIM_")) label += QString(" (%1)").arg(pin.pin);

        const auto fixed = [&](Column column, const QString& text) {
            auto* item = new QTableWidgetItem(text);
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            item->setToolTip(pin.desc);
            m_table->setItem(i, column, item);
        };
        fixed(PinColumn, label);
        fixed(BoardNameColumn, pin.boardAlias);
        m_table->setItem(i, YourNameColumn, new QTableWidgetItem(pin.alias == pin.boardAlias ? QString() : pin.alias));

        if (m_kind == PinKind::DigitalInput) {
            auto* debounce = new QSpinBox();
            debounce->setRange(0, 1000);
            debounce->setSuffix(" ms");
            debounce->setValue(pin.debounceMs);
            m_table->setCellWidget(i, DebounceColumn, debounce);
        }
    }
}

void PinPage::save(BoardProfile& profile)
{
    // Take over a name that is still being typed
    if (QWidget* editor = QApplication::focusWidget()) editor->clearFocus();
    m_table->setCurrentCell(-1, -1);

    for (int i = 0; i < m_table->rowCount(); ++i) {
        const QString address = BoardProfile::pinAddress(m_kind, i);
        const QTableWidgetItem* name = m_table->item(i, YourNameColumn);
        profile.setPinAlias(address, name ? name->text().trimmed() : QString());
        if (auto* debounce = qobject_cast<QSpinBox*>(m_table->cellWidget(i, DebounceColumn))) profile.setPinDebounce(address, debounce->value());
    }
}
