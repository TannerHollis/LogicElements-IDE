#include "stdafx.h"
#include "Tables.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>

QTableWidget* makeTable(const QList<TableColumn>& columns, QWidget* parent)
{
    auto* table = new QTableWidget(0, static_cast<int>(columns.size()), parent);
    for (int i = 0; i < columns.size(); ++i) {
        table->setHorizontalHeaderItem(i, new QTableWidgetItem(columns[i].title));
        table->horizontalHeader()->setSectionResizeMode(i, columns[i].width);
    }
    return table;
}

QTableWidget* makeReadOnlyTable(const QStringList& titles, QWidget* parent)
{
    auto* table = new QTableWidget(0, static_cast<int>(titles.size()), parent);
    table->setHorizontalHeaderLabels(titles);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    return table;
}

void showRows(QTableWidget* table, const QList<QStringList>& rows, int leftColumn)
{
    table->setRowCount(0);
    table->setRowCount(static_cast<int>(rows.size()));
    for (int row = 0; row < rows.size(); ++row) {
        for (int column = 0; column < rows[row].size(); ++column) {
            auto* item = new QTableWidgetItem(rows[row][column]);
            if (column != leftColumn) item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, column, item);
        }
    }
}

void removeCurrentRow(QTableWidget* table)
{
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
}
