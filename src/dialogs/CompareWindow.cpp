#include "stdafx.h"
#include "CompareWindow.h"
#include "../settings/AppSettings.h"
#include "../styles/ThemeManager.h"
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTreeWidget>

namespace {
constexpr int Number = Qt::UserRole; // of the line in m_shown
}

CompareWindow::CompareWindow(std::function<ProjectSnapshot()> openProject, QWidget* parent)
    : QDialog(parent), m_openProject(std::move(openProject))
{
    setObjectName("compareWindow");
    setWindowTitle(tr("Compare Projects"));
    setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setModal(false);
    resize(980, 620);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(8);

    auto* top = new QHBoxLayout;
    m_summary = new QLabel(this);
    m_summary->setTextFormat(Qt::RichText);
    top->addWidget(m_summary, 1);
    m_againBtn = new QPushButton(themedIcon("refresh"), tr("Compare Again"), this);
    m_againBtn->setToolTip(tr("Look at the open project again, with the changes that you made since"));
    connect(m_againBtn, &QPushButton::clicked, this, &CompareWindow::compareAgain);
    top->addWidget(m_againBtn);
    auto* other = new QPushButton(themedIcon("open"), tr("Other File..."), this);
    other->setToolTip(tr("Compare the open project with another file"));
    connect(other, &QPushButton::clicked, this, &CompareWindow::otherFileRequested);
    top->addWidget(other);
    layout->addLayout(top);

    auto* filters = new QHBoxLayout;
    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Find an element, setting, value, or sheet"));
    m_filter->setClearButtonEnabled(true);
    connect(m_filter, &QLineEdit::textChanged, this, &CompareWindow::applyFilter);
    filters->addWidget(m_filter, 1);
    m_all = new QCheckBox(tr("Names, notes, and positions too"), this);
    m_all->setToolTip(tr("Also show what doesn't change the relay"));
    connect(m_all, &QCheckBox::toggled, this, &CompareWindow::fill);
    filters->addWidget(m_all);
    layout->addLayout(filters);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("differences");
    m_tree->setColumnCount(5);
    m_tree->setAlternatingRowColors(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setExpandsOnDoubleClick(true);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
        if (m_tree->selectedItems().size() <= 1) jumpTo(item); // a second one is chosen to pair them
    });
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) { jumpTo(item); });
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &CompareWindow::updateButtons);
    layout->addWidget(m_tree, 1);

    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    layout->addWidget(m_note);

    auto* bottom = new QHBoxLayout;
    m_pairBtn = new QPushButton(tr("Pair"), this);
    m_pairBtn->setToolTip(tr("Select an element that only this project has, and with Ctrl one that only the other has: they are the same element"));
    connect(m_pairBtn, &QPushButton::clicked, this, &CompareWindow::pairSelected);
    bottom->addWidget(m_pairBtn);
    m_separateBtn = new QPushButton(tr("Separate"), this);
    m_separateBtn->setToolTip(tr("The two elements of this line aren't the same one"));
    connect(m_separateBtn, &QPushButton::clicked, this, &CompareWindow::separateSelected);
    bottom->addWidget(m_separateBtn);
    m_forgetBtn = new QPushButton(tr("Forget Corrections"), this);
    m_forgetBtn->setToolTip(tr("Match the elements by themselves again"));
    connect(m_forgetBtn, &QPushButton::clicked, this, [this] {
        m_corrections.clear();
        compareAgain();
    });
    bottom->addWidget(m_forgetBtn);
    bottom->addStretch(1);
    m_exportBtn = new QPushButton(themedIcon("export_action"), tr("Export..."), this);
    m_exportBtn->setToolTip(tr("Save the list as a PDF report, or as a CSV table for Excel"));
    connect(m_exportBtn, &QPushButton::clicked, this, &CompareWindow::exportReport);
    bottom->addWidget(m_exportBtn);
    auto* close = new QPushButton(tr("Close"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    bottom->addWidget(close);
    layout->addLayout(bottom);

    // Enter in the search field must not press one of them
    for (QPushButton* button : findChildren<QPushButton*>()) button->setAutoDefault(false);
}

bool CompareWindow::showsAll() const { return m_all->isChecked(); }

void CompareWindow::compareWith(const ProjectSnapshot& other)
{
    m_inHistory = false;
    m_right = other;
    m_corrections.clear();
    m_filter->clear();
    compareAgain();
}

void CompareWindow::compareStates(const ProjectSnapshot& before, const ProjectSnapshot& after)
{
    m_inHistory = true;
    m_left = before;
    m_right = after;
    m_corrections.clear();
    m_filter->clear();
    compare();
}

void CompareWindow::compareAgain()
{
    if (!m_inHistory) m_left = m_openProject();
    compare();
}

void CompareWindow::compare()
{
    m_againBtn->setVisible(!m_inHistory); // two states of the history stay what they are
    m_comparison = ProjectComparison(m_left, m_right, m_corrections);
    fill();
}

void CompareWindow::markOutdated()
{
    if (m_right.isValid() && !m_inHistory) say(tr("The open project has changed since. Compare Again brings the list up to date."));
}

void CompareWindow::say(const QString& text) { m_note->setText(text); }

void CompareWindow::fill()
{
    const int scrolled = m_tree->verticalScrollBar()->value();
    m_tree->clear();
    m_shown.clear();
    m_tree->setHeaderLabels({tr("Element"), tr("Setting"), m_comparison.leftName(), m_comparison.rightName(), tr("Sheet")});
    const auto show = [this](QTreeWidgetItem* parent, const Difference& d) {
        auto* item = new QTreeWidgetItem(parent, {d.what, d.setting, d.left, d.right, d.sheet});
        item->setData(0, Number, int(m_shown.size()));
        for (int column = 0; column < 5; ++column) item->setToolTip(column, item->text(column));
        m_shown.append(d);
        return item;
    };
    for (const DifferenceGroup& group : m_comparison.groups(showsAll())) {
        auto* heading = new QTreeWidgetItem(m_tree, {tr("%1 (%2)").arg(group.title).arg(group.items.size())});
        QFont bold = heading->font(0);
        bold.setBold(true);
        heading->setFont(0, bold);
        heading->setFirstColumnSpanned(true);
        for (const Difference& d : group.items) {
            QTreeWidgetItem* item = show(heading, d);
            for (const Difference& detail : d.details) show(item, detail);
        }
        heading->setExpanded(true);
    }

    const int count = m_comparison.count(showsAll()), hidden = m_comparison.count(true) - count;
    const QString differences = count == 0 ? tr("no differences") : count == 1 ? tr("1 difference") : tr("%1 differences").arg(count);
    m_summary->setText(QString("<b>%1</b> &harr; <b>%2</b> &nbsp;&nbsp; %3").arg(m_comparison.leftName().toHtmlEscaped(), m_comparison.rightName().toHtmlEscaped(), differences));
    say(hidden > 0 ? tr("%1 more in names, notes, and positions, which don't change the relay.").arg(hidden) : QString());

    m_tree->resizeColumnToContents(0);
    m_tree->setColumnWidth(0, qBound(180, m_tree->columnWidth(0), 300));
    m_tree->setColumnWidth(1, 200);
    m_tree->setColumnWidth(2, 210);
    m_tree->setColumnWidth(3, 210);
    applyFilter();
    updateButtons();
    m_tree->verticalScrollBar()->setValue(scrolled);
}

void CompareWindow::applyFilter()
{
    const QString wanted = m_filter->text().trimmed();
    const auto has = [&](const QTreeWidgetItem* item) {
        for (int column = 0; column < 5; ++column) {
            if (item->text(column).contains(wanted, Qt::CaseInsensitive)) return true;
        }
        return false;
    };
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g) {
        QTreeWidgetItem* group = m_tree->topLevelItem(g);
        bool any = false;
        for (int i = 0; i < group->childCount(); ++i) {
            QTreeWidgetItem* item = group->child(i);
            bool found = wanted.isEmpty() || has(item);
            for (int k = 0; !found && k < item->childCount(); ++k) found = has(item->child(k));
            item->setHidden(!found);
            any = any || found;
        }
        group->setHidden(!any);
    }
}

// --- Elements -------------------------------------------------------------------------------------------------------

QList<Difference> CompareWindow::selectedDifferences() const
{
    QList<Difference> selected;
    for (const QTreeWidgetItem* item : m_tree->selectedItems()) {
        const QVariant number = item->data(0, Number);
        if (number.isValid()) selected.append(m_shown.value(number.toInt()));
    }
    return selected;
}

void CompareWindow::jumpTo(QTreeWidgetItem* item)
{
    const QVariant number = item ? item->data(0, Number) : QVariant();
    if (!number.isValid()) return;
    const Difference d = m_shown.value(number.toInt());
    if (!d.leftId.isEmpty()) emit elementClicked(d.moduleId, d.leftId);
    else if (!d.rightId.isEmpty() && m_inHistory) emit elementClicked(d.moduleId, d.rightId);
    else if (!d.rightId.isEmpty()) say(tr("%1 is only in %2, so there is nothing to jump to.").arg(d.what, m_comparison.rightName()));
}

/** The one that only this project has first. False if the lines aren't one of each */
static bool oneOfEach(const QList<Difference>& selected, Difference* left, Difference* right)
{
    if (selected.size() != 2) return false;
    const int first = selected[0].leftId.isEmpty() ? 1 : 0;
    *left = selected[first];
    *right = selected[1 - first];
    return !left->leftId.isEmpty() && left->rightId.isEmpty() && right->leftId.isEmpty() && !right->rightId.isEmpty() && left->moduleId == right->moduleId;
}

void CompareWindow::updateButtons()
{
    const QList<Difference> selected = selectedDifferences();
    Difference left, right;
    m_pairBtn->setEnabled(oneOfEach(selected, &left, &right));
    m_separateBtn->setEnabled(selected.size() == 1 && !selected.first().leftId.isEmpty() && !selected.first().rightId.isEmpty());
    m_forgetBtn->setEnabled(!m_corrections.isEmpty());
    m_exportBtn->setEnabled(m_right.isValid());
}

void CompareWindow::pairSelected()
{
    Difference left, right;
    if (!oneOfEach(selectedDifferences(), &left, &right)) return;
    const auto typeOf = [](const ProjectSnapshot& project, const QString& id) {
        const auto find = [&](const SnapshotCircuit& circuit) {
            for (const SnapshotElement& e : circuit.elements) {
                if (e.nodeId() == id) return e.nodeType();
            }
            return QString();
        };
        QString type = find(project.circuit);
        for (const SnapshotModule& module : project.modules) {
            if (type.isEmpty()) type = find(module.circuit);
        }
        return type;
    };
    if (typeOf(m_left, left.leftId) != typeOf(m_right, right.rightId)) {
        say(tr("%1 and %2 are different kinds of elements, so their settings can't be compared.").arg(left.what, right.what));
        return;
    }
    m_corrections.pair(left.moduleId, left.leftId, right.rightId);
    compareAgain();
}

void CompareWindow::separateSelected()
{
    const QList<Difference> selected = selectedDifferences();
    if (selected.size() != 1 || selected.first().leftId.isEmpty() || selected.first().rightId.isEmpty()) return;
    m_corrections.separate(selected.first().moduleId, selected.first().leftId, selected.first().rightId);
    compareAgain();
}

// --- Export ---------------------------------------------------------------------------------------------------------

bool CompareWindow::saveReport(const QString& path)
{
    const ComparisonReport report(m_comparison, {m_left.name, m_left.file, m_left.modified}, {m_right.name, m_right.file, m_right.modified}, showsAll());
    QString error;
    const bool saved = path.endsWith(".csv", Qt::CaseInsensitive) ? report.saveCsv(path, &error) : report.savePdf(path, &error);
    say(saved ? tr("Saved %1.").arg(QDir::toNativeSeparators(path)) : tr("%1 can't be written: %2").arg(QDir::toNativeSeparators(path), error));
    return saved;
}

void CompareWindow::exportReport()
{
    const QString name = tr("%1 and %2").arg(m_comparison.leftName(), m_comparison.rightName()).remove(QRegularExpression("[\\\\/:*?\"<>|]"));
    const QString pdf = tr("PDF report (*.pdf)"), csv = tr("CSV table for Excel (*.csv)");
    QString chosen;
    QString path = QFileDialog::getSaveFileName(this, tr("Export the Comparison"), QDir(AppSettings::lastSaveLocation()).filePath(name + ".pdf"), pdf + ";;" + csv, &chosen);
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += chosen == csv ? ".csv" : ".pdf";
    saveReport(path);
}
