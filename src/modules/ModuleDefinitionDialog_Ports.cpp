#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "ModuleDefinition.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QComboBox>
#include <tuple>

// ============================================================================
// Boundary Port & Parameter Table Operations
// ============================================================================

void ModuleDefinitionDialog::addInputRow(const QString& name, DataType dt, const QString& nodeId)
{
    int row = m_inputsTable->rowCount();
    m_inputsTable->insertRow(row);

    QTableWidgetItem* nameItem = new QTableWidgetItem(name);
    nameItem->setData(Qt::UserRole, nodeId);
    m_inputsTable->setItem(row, 0, nameItem);

    QComboBox* combo = new QComboBox();
    combo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    combo->addItem("Integer", static_cast<int>(DataType::Integer));
    combo->addItem("Float", static_cast<int>(DataType::Float));
    combo->addItem("Complex", static_cast<int>(DataType::Complex));
    int idx = combo->findData(static_cast<int>(dt));
    if (idx >= 0) combo->setCurrentIndex(idx);
    combo->setStyleSheet("background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; padding: 2px 4px;");
    m_inputsTable->setCellWidget(row, 1, combo);
}

void ModuleDefinitionDialog::addOutputRow(const QString& name, DataType dt, const QString& nodeId)
{
    int row = m_outputsTable->rowCount();
    m_outputsTable->insertRow(row);

    QTableWidgetItem* nameItem = new QTableWidgetItem(name);
    nameItem->setData(Qt::UserRole, nodeId);
    m_outputsTable->setItem(row, 0, nameItem);

    QComboBox* combo = new QComboBox();
    combo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    combo->addItem("Integer", static_cast<int>(DataType::Integer));
    combo->addItem("Float", static_cast<int>(DataType::Float));
    combo->addItem("Complex", static_cast<int>(DataType::Complex));
    int idx = combo->findData(static_cast<int>(dt));
    if (idx >= 0) combo->setCurrentIndex(idx);
    combo->setStyleSheet("background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; padding: 2px 4px;");
    m_outputsTable->setCellWidget(row, 1, combo);
}

void ModuleDefinitionDialog::addParameterRow(const QString& name, DataType dt, const QString& defaultValue, const QString& description, const QString& paramId)
{
    int row = m_paramsTable->rowCount();
    m_paramsTable->insertRow(row);

    QTableWidgetItem* nameItem = new QTableWidgetItem(name);
    nameItem->setData(Qt::UserRole, paramId);
    m_paramsTable->setItem(row, 0, nameItem);

    QComboBox* combo = new QComboBox();
    combo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    combo->addItem("Integer", static_cast<int>(DataType::Integer));
    combo->addItem("Float", static_cast<int>(DataType::Float));
    combo->addItem("String", static_cast<int>(DataType::String));
    combo->addItem("Complex", static_cast<int>(DataType::Complex));
    int idx = combo->findData(static_cast<int>(dt));
    if (idx >= 0) combo->setCurrentIndex(idx);
    combo->setStyleSheet("background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; padding: 2px 4px;");
    m_paramsTable->setCellWidget(row, 1, combo);

    QTableWidgetItem* valItem = new QTableWidgetItem(defaultValue);
    m_paramsTable->setItem(row, 2, valItem);

    QTableWidgetItem* descItem = new QTableWidgetItem(description);
    m_paramsTable->setItem(row, 3, descItem);
}

void ModuleDefinitionDialog::moveTableRow(QTableWidget* table, int row, bool up)
{
    int targetRow = up ? row - 1 : row + 1;
    if (row < 0 || targetRow < 0 || targetRow >= table->rowCount()) return;

    auto getRowData = [table](int r) {
        QString name = table->item(r, 0) ? table->item(r, 0)->text() : "";
        QVariant uData = table->item(r, 0) ? table->item(r, 0)->data(Qt::UserRole) : QVariant();
        int dtData = 0;
        if (QComboBox* cb = qobject_cast<QComboBox*>(table->cellWidget(r, 1))) {
            dtData = cb->currentData().toInt();
        }
        return std::make_tuple(name, uData, dtData);
    };

    auto data1 = getRowData(row);
    auto data2 = getRowData(targetRow);

    auto applyRowData = [table](int r, const std::tuple<QString, QVariant, int>& data) {
        if (!table->item(r, 0)) table->setItem(r, 0, new QTableWidgetItem());
        table->item(r, 0)->setText(std::get<0>(data));
        table->item(r, 0)->setData(Qt::UserRole, std::get<1>(data));
        if (QComboBox* cb = qobject_cast<QComboBox*>(table->cellWidget(r, 1))) {
            int idx = cb->findData(std::get<2>(data));
            if (idx >= 0) cb->setCurrentIndex(idx);
        }
    };

    applyRowData(row, data2);
    applyRowData(targetRow, data1);
    table->selectRow(targetRow);
}

void ModuleDefinitionDialog::onAddInput()
{
    int count = m_inputsTable->rowCount() + 1;
    QString baseName = QString("in_%1").arg(count);
    addInputRow(baseName, DataType::Boolean);
    m_inputsTable->selectRow(m_inputsTable->rowCount() - 1);
}

void ModuleDefinitionDialog::onDeleteInput()
{
    int row = m_inputsTable->currentRow();
    if (row >= 0 && row < m_inputsTable->rowCount()) {
        m_inputsTable->removeRow(row);
    }
}

void ModuleDefinitionDialog::onMoveInputUp()
{
    int row = m_inputsTable->currentRow();
    if (row > 0) {
        moveTableRow(m_inputsTable, row, true);
    }
}

void ModuleDefinitionDialog::onMoveInputDown()
{
    int row = m_inputsTable->currentRow();
    if (row >= 0 && row < m_inputsTable->rowCount() - 1) {
        moveTableRow(m_inputsTable, row, false);
    }
}

void ModuleDefinitionDialog::onAddOutput()
{
    int count = m_outputsTable->rowCount() + 1;
    QString baseName = QString("out_%1").arg(count);
    addOutputRow(baseName, DataType::Boolean);
    m_outputsTable->selectRow(m_outputsTable->rowCount() - 1);
}

void ModuleDefinitionDialog::onDeleteOutput()
{
    int row = m_outputsTable->currentRow();
    if (row >= 0 && row < m_outputsTable->rowCount()) {
        m_outputsTable->removeRow(row);
    }
}

void ModuleDefinitionDialog::onMoveOutputUp()
{
    int row = m_outputsTable->currentRow();
    if (row > 0) {
        moveTableRow(m_outputsTable, row, true);
    }
}

void ModuleDefinitionDialog::onMoveOutputDown()
{
    int row = m_outputsTable->currentRow();
    if (row >= 0 && row < m_outputsTable->rowCount() - 1) {
        moveTableRow(m_outputsTable, row, false);
    }
}

void ModuleDefinitionDialog::onAddParameter()
{
    int count = m_paramsTable->rowCount() + 1;
    QString baseName = QString("PARAM_%1").arg(count);
    addParameterRow(baseName, DataType::Float, "0", "");
    m_paramsTable->selectRow(m_paramsTable->rowCount() - 1);
}

void ModuleDefinitionDialog::onDeleteParameter()
{
    int row = m_paramsTable->currentRow();
    if (row >= 0 && row < m_paramsTable->rowCount()) {
        m_paramsTable->removeRow(row);
    }
}
