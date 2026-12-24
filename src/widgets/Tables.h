#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QHeaderView>

class QTableWidget;
class QTableWidgetItem;
class QWidget;

struct TableColumn
{
    QString title;
    QHeaderView::ResizeMode width = QHeaderView::Stretch;
};

/** An empty table with these columns */
QTableWidget* makeTable(const QList<TableColumn>& columns, QWidget* parent);

/** An empty table that only shows rows of text, with columns of the same width */
QTableWidget* makeReadOnlyTable(const QStringList& titles, QWidget* parent);

/** Fills a table with rows of text, centered but for one column */
void showRows(QTableWidget* table, const QList<QStringList>& rows, int leftColumn = -1);

void removeCurrentRow(QTableWidget* table);
