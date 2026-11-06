#include "stdafx.h"
#include "VariablePanel.h"
#include "VariableTableWidget.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableEvaluator.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QApplication>
#include <QtGui/QClipboard>
#include <QtCore/QUuid>

void VariablePanel::onCellChanged(int row, int col)
{
    if (m_isPopulating || !m_tableWidget) return;
    if (col == 1 || col == 3) return; // Col 1 is Type combo, Col 3 is Result

    VariableDefinition* vd = getVariableForRow(row);
    if (!vd) return;

    QTableWidgetItem* item = m_tableWidget->item(row, col);
    QString text = item ? item->text().trimmed() : QString();
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (col == 0) {
        // Variable Name
        if (!text.isEmpty() && text != vd->name()) {
            if (!VariableEvaluator::isValidIdentifier(text)) {
                m_isPopulating = true;
                item->setText(vd->name());
                m_isPopulating = false;
                QMessageBox::warning(this, "Invalid Variable Name",
                    QString("'%1' is not a valid variable identifier. Must start with a letter/underscore and contain only letters, numbers, or underscores.").arg(text));
                return;
            }
            if (!VariableManager::instance()->isVariableNameAvailable(text, vd->scope(), vd->scopeTarget(), vd->variableId())) {
                m_isPopulating = true;
                item->setText(vd->name());
                m_isPopulating = false;
                QMessageBox::warning(this, "Duplicate Variable Name",
                    QString("Variable name '%1' is already in use in this scope.").arg(text));
                return;
            }

            QString oldName = vd->name();
            vd->setName(text);

            if (vd->scope() == VariableScope::ModuleParameter || vd->isParameter()) {
                if (auto* mod = ModuleManager::instance()->getModule(vd->scopeTarget())) {
                    emit mod->parametersChanged();
                }
            }

            item->setForeground(theme.textPrimary);
        }
    } else if (col == 2) {
        // Expression / Value
        vd->setDefaultValue(text);
        if (item) item->setForeground(theme.textPrimary);
    } else if (col == 4) {
        // Description
        vd->setDescription(text);
    }

    // Save and re-evaluate
    VariableManager::instance()->scheduleSaveVariables();
    updateRowResults();

    emit variableEditRequested(vd);
}

void VariablePanel::onCurrentCellChanged(int currentRow, int /*currentColumn*/, int /*prevRow*/, int /*prevCol*/)
{
    if (m_deleteButton) {
        m_deleteButton->setEnabled(currentRow >= 0);
    }
}

void VariablePanel::onAddVariable()
{
    VariableManager* manager = VariableManager::instance();
    if (!manager) return;

    int filterIdx = m_scopeCombo ? m_scopeCombo->currentIndex() : 0;
    VariableScope newScope = VariableScope::Project;
    QString newTarget;

    if (filterIdx == 1) { // Forced Project
        newScope = VariableScope::Project;
    } else if (filterIdx == 2) { // Forced Circuit
        newScope = VariableScope::Circuit;
        newTarget = !m_activeCircuit.isEmpty() ? m_activeCircuit : "Main";
    } else if (filterIdx == 3) { // Forced Module
        newScope = VariableScope::Module;
        newTarget = !m_activeModuleId.isEmpty() ? m_activeModuleId : "";
    } else { // Auto (0) or All (4)
        if (!m_activeModuleId.isEmpty()) {
            newScope = VariableScope::Module;
            newTarget = m_activeModuleId;
        } else if (!m_activeCircuit.isEmpty()) {
            newScope = VariableScope::Circuit;
            newTarget = m_activeCircuit;
        } else {
            newScope = VariableScope::Project;
        }
    }

    int idx = 1;
    while (!manager->isVariableNameAvailable(QString("VAR_%1").arg(idx), newScope, newTarget))
        ++idx;

    QString varName = QString("VAR_%1").arg(idx);
    QString varId   = QUuid::createUuid().toString();

    VariableDefinition* vd = new VariableDefinition(varId, varName, manager);
    vd->setScope(newScope);
    vd->setScopeTarget(newTarget);
    vd->setDataType(DataType::Float);
    vd->setDefaultValue("0.0");
    vd->setCurrentValue(0.0);
    vd->setDescription(newScope == VariableScope::Project ? "Project variable" :
                       newScope == VariableScope::Circuit ? "Circuit variable" : "Module variable");

    m_isPopulating = true;
    manager->registerVariable(vd);
    manager->scheduleSaveVariables();
    m_isPopulating = false;

    refreshVariables();

    // Select the new row and open the Name item for immediate editing
    for (int i = 0; i < m_tableWidget->rowCount(); ++i) {
        QTableWidgetItem* item = m_tableWidget->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == varId) {
            m_tableWidget->selectRow(i);
            m_tableWidget->editItem(item);
            break;
        }
    }
}

void VariablePanel::onAddParameter()
{
    VariableManager* manager = VariableManager::instance();
    if (!manager || m_activeModuleId.isEmpty()) return;

    QString newTarget = m_activeModuleId;
    VariableScope newScope = VariableScope::ModuleParameter;

    int idx = 1;
    while (!manager->isVariableNameAvailable(QString("PARAM_%1").arg(idx), newScope, newTarget))
        ++idx;

    QString paramName = QString("PARAM_%1").arg(idx);
    QString paramId   = QUuid::createUuid().toString();

    VariableDefinition* vd = new VariableDefinition(paramId, paramName, manager);
    vd->setScope(newScope);
    vd->setScopeTarget(newTarget);
    vd->setIsParameter(true);
    vd->setDataType(DataType::Float);
    vd->setDefaultValue("0.0");
    vd->setCurrentValue(0.0);
    vd->setDescription("Module parameter");

    m_isPopulating = true;
    manager->registerVariable(vd);
    manager->scheduleSaveVariables();
    m_isPopulating = false;

    if (auto* mod = ModuleManager::instance()->getModule(m_activeModuleId)) {
        emit mod->parametersChanged();
    }

    refreshVariables();

    // Select the new row and open the Name item for immediate editing
    for (int i = 0; i < m_tableWidget->rowCount(); ++i) {
        QTableWidgetItem* item = m_tableWidget->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == paramId) {
            m_tableWidget->selectRow(i);
            m_tableWidget->editItem(item);
            break;
        }
    }
}

void VariablePanel::onDeleteVariable()
{
    if (!m_tableWidget) return;
    int curRow = m_tableWidget->currentRow();
    if (curRow < 0) return;

    VariableDefinition* vd = getVariableForRow(curRow);
    if (!vd) return;

    int ret = QMessageBox::question(this, "Delete Variable",
        QString("Delete variable '%1'?").arg(vd->name()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    m_isPopulating = true;
    VariableManager::instance()->unregisterVariable(vd->variableId());
    VariableManager::instance()->scheduleSaveVariables();
    m_isPopulating = false;
    refreshVariables();
}

void VariablePanel::onTableDoubleClicked(int row, int col)
{
    if (col == 3) {
        // Double-clicking Result copies evaluated value to clipboard
        QTableWidgetItem* it = m_tableWidget->item(row, col);
        if (it) {
            QApplication::clipboard()->setText(it->text());
        }
    }
}

void VariablePanel::onSearchTextChanged(const QString& text)
{
    if (!m_tableWidget) return;
    QString query = text.trimmed().toLower();

    for (int r = 0; r < m_tableWidget->rowCount(); ++r) {
        bool match = query.isEmpty();
        if (!match) {
            for (int c = 0; c < m_tableWidget->columnCount(); ++c) {
                QTableWidgetItem* it = m_tableWidget->item(r, c);
                if (it && it->text().toLower().contains(query)) {
                    match = true;
                    break;
                }
            }
        }
        m_tableWidget->setRowHidden(r, !match);
    }
}
