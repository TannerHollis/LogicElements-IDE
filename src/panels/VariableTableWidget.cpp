#include "stdafx.h"
#include "VariableTableWidget.h"
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QApplication>
#include <QtGui/QClipboard>
#include <QtCore/QRegularExpression>

// ============================================================================
//  VariableTableWidget
// ============================================================================

VariableTableWidget::VariableTableWidget(QWidget* parent)
    : QTableWidget(parent)
{
    setColumnCount(5);
    setHorizontalHeaderLabels(QStringList() << "Name" << "Type" << "Expression / Value" << "Result" << "Description");

    verticalHeader()->setVisible(false);
    verticalHeader()->setDefaultSectionSize(26);

    horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(1, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(3, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);

    setColumnWidth(0, 68);  // Name
    setColumnWidth(1, 62);  // Type
    // Col 2 (Expression / Value) stretches dynamically
    setColumnWidth(3, 62);  // Result is compact (gives room to other columns)
    // Col 4 (Description) stretches dynamically

    setShowGrid(true);
    setGridStyle(Qt::SolidLine);
    setAlternatingRowColors(false);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setSelectionBehavior(QAbstractItemView::SelectItems);
    setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
}

void VariableTableWidget::copyToClipboard()
{
    QItemSelectionModel* selModel = selectionModel();
    if (!selModel || !selModel->hasSelection()) return;

    QModelIndexList selected = selModel->selectedIndexes();
    if (selected.isEmpty()) return;

    int minRow = selected.first().row();
    int maxRow = selected.first().row();
    int minCol = selected.first().column();
    int maxCol = selected.first().column();

    for (const QModelIndex& idx : selected) {
        if (idx.row() < minRow) minRow = idx.row();
        if (idx.row() > maxRow) maxRow = idx.row();
        if (idx.column() < minCol) minCol = idx.column();
        if (idx.column() > maxCol) maxCol = idx.column();
    }

    QString tsv;
    for (int r = minRow; r <= maxRow; ++r) {
        QStringList rowCells;
        for (int c = minCol; c <= maxCol; ++c) {
            if (c == 1) {
                QComboBox* cb = qobject_cast<QComboBox*>(cellWidget(r, 1));
                rowCells.append(cb ? cb->currentText() : QString());
            } else {
                QTableWidgetItem* it = item(r, c);
                rowCells.append(it ? it->text() : QString());
            }
        }
        tsv.append(rowCells.join("\t") + "\n");
    }

    QApplication::clipboard()->setText(tsv);
}

void VariableTableWidget::pasteFromClipboard()
{
    QString text = QApplication::clipboard()->text();
    if (text.isEmpty()) return;

    int startRow = currentRow();
    int startCol = currentColumn();
    if (startRow < 0) startRow = 0;
    if (startCol < 0) startCol = 0;

    QStringList lines = text.split(QRegularExpression("[\r\n]+"), Qt::SkipEmptyParts);
    if (lines.isEmpty()) return;

    for (int r = 0; r < lines.size(); ++r) {
        int targetRow = startRow + r;
        if (targetRow >= rowCount()) {
            emit cellNavigationRequested(targetRow, 0); // trigger add row
        }
        QStringList cells = lines[r].split('\t');
        for (int c = 0; c < cells.size(); ++c) {
            int targetCol = startCol + c;
            if (targetCol >= columnCount()) break;
            if (targetCol == 1) {
                // Type column: update combo box if match
                QComboBox* cb = qobject_cast<QComboBox*>(cellWidget(targetRow, 1));
                if (cb) {
                    int idx = cb->findText(cells[c].trimmed(), Qt::MatchFixedString | Qt::MatchCaseSensitive);
                    if (idx >= 0) cb->setCurrentIndex(idx);
                }
                continue;
            }
            if (targetCol == 3) continue; // Result column is auto-calculated

            QTableWidgetItem* it = item(targetRow, targetCol);
            if (it && !(it->flags() & Qt::ItemIsEditable)) continue;

            if (!it) {
                it = new QTableWidgetItem();
                setItem(targetRow, targetCol, it);
            }
            it->setText(cells[c].trimmed());
        }
    }
}

void VariableTableWidget::keyPressEvent(QKeyEvent* event)
{
    // If a cell is actively being edited, let the editor delegate process the key cleanly (Enter commits, Esc cancels, typing works)
    if (state() == QAbstractItemView::EditingState) {
        QTableWidget::keyPressEvent(event);
        return;
    }

    if (event->matches(QKeySequence::Copy)) {
        copyToClipboard();
        event->accept();
        return;
    }

    if (event->matches(QKeySequence::Paste)) {
        pasteFromClipboard();
        event->accept();
        return;
    }

    int curRow = currentRow();
    int curCol = currentColumn();

    // Excel Enter key: move down (or append row at end)
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (event->modifiers() & Qt::ShiftModifier) {
            // Shift+Enter: move up
            if (curRow > 0) {
                setCurrentCell(curRow - 1, curCol);
            }
        } else {
            // Enter: move down
            if (curRow + 1 < rowCount()) {
                setCurrentCell(curRow + 1, curCol);
            } else {
                // If on last row, append a new row automatically (Excel data entry pattern)
                emit cellNavigationRequested(curRow + 1, curCol);
            }
        }
        event->accept();
        return;
    }

    // Excel Tab key: move right, wrapping to next row (skipping read-only Result col 3)
    if (event->key() == Qt::Key_Tab) {
        if (curCol < columnCount() - 1) {
            int nextCol = curCol + 1;
            if (nextCol == 3) nextCol = 4; // Skip read-only Result column
            setCurrentCell(curRow, nextCol);
        } else {
            // Wrap to first column of next row
            if (curRow + 1 < rowCount()) {
                setCurrentCell(curRow + 1, 0);
            } else {
                emit cellNavigationRequested(curRow + 1, 0);
            }
        }
        event->accept();
        return;
    }

    // Excel Shift+Tab: move left (skipping read-only Result col 3)
    if (event->key() == Qt::Key_Backtab) {
        if (curCol > 0) {
            int prevCol = curCol - 1;
            if (prevCol == 3) prevCol = 2; // Skip read-only Result column
            setCurrentCell(curRow, prevCol);
        } else if (curRow > 0) {
            setCurrentCell(curRow - 1, columnCount() - 1);
        }
        event->accept();
        return;
    }

    // Delete key: clear cell contents or delete row
    if (event->key() == Qt::Key_Delete) {
        QModelIndexList selected = selectionModel()->selectedIndexes();
        if (!selected.isEmpty()) {
            bool allColsSelectedInRow = true;
            for (int c = 0; c < columnCount(); ++c) {
                if (!selectionModel()->isSelected(model()->index(curRow, c))) {
                    allColsSelectedInRow = false;
                    break;
                }
            }
            if (allColsSelectedInRow && selected.size() >= columnCount()) {
                emit deleteSelectedRequested();
                event->accept();
                return;
            }

            for (const QModelIndex& idx : selected) {
                if (idx.column() != 1 && idx.column() != 3) { // Skip Type combo and Result column
                    QTableWidgetItem* it = item(idx.row(), idx.column());
                    if (it && (it->flags() & Qt::ItemIsEditable)) {
                        it->setText("");
                    }
                }
            }
            event->accept();
            return;
        }
    }

    // F2: edit current cell
    if (event->key() == Qt::Key_F2) {
        if (curRow >= 0 && curCol >= 0 && curCol != 1 && curCol != 3) {
            edit(currentIndex());
            event->accept();
            return;
        }
    }

    QTableWidget::keyPressEvent(event);
}
