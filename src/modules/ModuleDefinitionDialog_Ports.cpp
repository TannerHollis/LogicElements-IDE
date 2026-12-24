#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "../widgets/Tables.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <utility>

// The tables of pins and parameters: what they look like, and what their buttons do

namespace {

struct TypeChoice
{
    const char* label;
    DataType type;
};
const QList<TypeChoice> kPinTypes = {{"Boolean", DataType::Boolean}, {"Integer", DataType::Integer}, {"Float", DataType::Float}, {"Complex", DataType::Complex}};
const QList<TypeChoice> kParameterTypes = {{"Boolean", DataType::Boolean}, {"Integer", DataType::Integer}, {"Float", DataType::Float},
                                           {"String", DataType::String}, {"Complex", DataType::Complex}};

/** Adds a row with a name, which also keeps an ID, and a type. Gives its number. */
int addRow(QTableWidget* table, const QString& name, const QString& id, const QList<TypeChoice>& choices, DataType type)
{
    const int row = table->rowCount();
    table->insertRow(row);

    auto* nameItem = new QTableWidgetItem(name);
    nameItem->setData(Qt::UserRole, id);
    table->setItem(row, 0, nameItem);

    auto* combo = new QComboBox();
    for (const TypeChoice& choice : choices) combo->addItem(choice.label, static_cast<int>(choice.type));
    const int index = combo->findData(static_cast<int>(type));
    if (index >= 0) combo->setCurrentIndex(index);
    table->setCellWidget(row, 1, combo);
    return row;
}

void moveCurrentPin(QTableWidget* table, int by)
{
    const int from = table->currentRow();
    const int to = from + by;
    if (from < 0 || to < 0 || to >= table->rowCount()) return;

    QTableWidgetItem* moved = table->takeItem(from, 0);
    QTableWidgetItem* other = table->takeItem(to, 0);
    table->setItem(to, 0, moved);
    table->setItem(from, 0, other);
    // The combos stay in their rows, because a table deletes a cell widget that is replaced
    auto* fromCombo = qobject_cast<QComboBox*>(table->cellWidget(from, 1));
    auto* toCombo = qobject_cast<QComboBox*>(table->cellWidget(to, 1));
    if (fromCombo && toCombo) {
        const int index = fromCombo->currentIndex();
        fromCombo->setCurrentIndex(toCombo->currentIndex());
        toCombo->setCurrentIndex(index);
    }
    table->selectRow(to);
}

void selectWholeRows(QTableWidget* table)
{
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->setVisible(false);
}

} // namespace

QGroupBox* ModuleDefinitionDialog::makePinGroup(const QString& title, const QString& nameTitle, const QString& newName, QTableWidget*& table)
{
    auto* group = new QGroupBox(title);
    auto* layout = new QVBoxLayout(group);
    layout->setContentsMargins(8, 12, 8, 8);
    layout->setSpacing(6);

    table = makeTable({{nameTitle}, {"Type", QHeaderView::ResizeToContents}}, group);
    selectWholeRows(table);
    layout->addWidget(table);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(4);
    const auto addButton = [group, buttons](const QString& text, std::function<void()> clicked) {
        auto* button = new QPushButton(text, group);
        QObject::connect(button, &QPushButton::clicked, group, std::move(clicked));
        buttons->addWidget(button);
    };
    addButton("+ Add", [pins = table, newName] {
        addPinRow(pins, QString("%1_%2").arg(newName).arg(pins->rowCount() + 1), DataType::Boolean);
        pins->selectRow(pins->rowCount() - 1);
    });
    addButton("- Delete", [pins = table] { removeCurrentRow(pins); });
    addButton("▲ Up", [pins = table] { moveCurrentPin(pins, -1); });
    addButton("▼ Down", [pins = table] { moveCurrentPin(pins, 1); });
    layout->addLayout(buttons);
    return group;
}

QWidget* ModuleDefinitionDialog::makeParametersTab()
{
    auto* tab = new QWidget();
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto* hint = new QLabel(
        "Define customizable module parameters that can be overridden on individual module instances "
        "or referenced in internal circuit expressions.", tab);
    hint->setWordWrap(true);
    hint->setProperty("role", "muted");
    layout->addWidget(hint);

    m_paramsTable = makeTable({{"Parameter Name", QHeaderView::Interactive}, {"Type", QHeaderView::ResizeToContents},
                               {"Default Value / Expression", QHeaderView::Interactive}, {"Description"}}, tab);
    m_paramsTable->setColumnWidth(0, 140);
    m_paramsTable->setColumnWidth(2, 160);
    selectWholeRows(m_paramsTable);
    layout->addWidget(m_paramsTable);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(6);
    auto* add = new QPushButton("+ Add Parameter", tab);
    auto* remove = new QPushButton("- Delete Parameter", tab);
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addStretch();
    layout->addLayout(buttons);

    connect(add, &QPushButton::clicked, this, [this] {
        addParameterRow(QString("PARAM_%1").arg(m_paramsTable->rowCount() + 1), DataType::Float, "0", "");
        m_paramsTable->selectRow(m_paramsTable->rowCount() - 1);
    });
    connect(remove, &QPushButton::clicked, this, [this] { removeCurrentRow(m_paramsTable); });
    return tab;
}

void ModuleDefinitionDialog::addPinRow(QTableWidget* table, const QString& name, DataType dt, const QString& nodeId)
{
    addRow(table, name, nodeId, kPinTypes, dt);
}

void ModuleDefinitionDialog::addParameterRow(const QString& name, DataType dt, const QString& defaultValue, const QString& description, const QString& paramId)
{
    const int row = addRow(m_paramsTable, name, paramId, kParameterTypes, dt);
    m_paramsTable->setItem(row, 2, new QTableWidgetItem(defaultValue));
    m_paramsTable->setItem(row, 3, new QTableWidgetItem(description));
}
