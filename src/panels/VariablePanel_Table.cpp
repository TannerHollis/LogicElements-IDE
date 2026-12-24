#include "stdafx.h"
#include "VariablePanel.h"
#include "VariableOrder.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableEvaluator.h"
#include "../styles/ThemeManager.h"
#include "../utils/LogLevel.h"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTableWidget>
#include <QtGui/QFont>
#include <QtCore/QMap>
#include <QtCore/QDebug>

namespace {

QString scopeText(const VariableDefinition& vd)
{
    if (vd.scope() == VariableScope::Circuit) {
        return QString("[Circuit Scope: %1]").arg(vd.scopeTarget().isEmpty() ? "Current Circuit" : vd.scopeTarget());
    }
    if (vd.scope() == VariableScope::Module) return QString("[Module Scope: %1]").arg(vd.scopeTarget());
    if (vd.scope() == VariableScope::ModuleParameter) return QString("[Module Parameter: %1]").arg(vd.scopeTarget());
    return "[Project Scope]";
}

} // namespace

VariableDefinition* VariablePanel::getVariableForRow(int row) const
{
    if (!m_tableWidget || row < 0 || row >= m_tableWidget->rowCount()) return nullptr;
    QTableWidgetItem* varItem = m_tableWidget->item(row, 0);
    if (!varItem) return nullptr;
    QString varId = varItem->data(Qt::UserRole).toString();
    return VariableManager::instance() ? VariableManager::instance()->getVariable(varId) : nullptr;
}

QList<VariableDefinition*> VariablePanel::variablesInScope() const
{
    VariableManager* vm = VariableManager::instance();
    if (!vm) return {};

    switch (m_scopeCombo ? m_scopeCombo->currentIndex() : 0) {
    case 0: // Auto Scope (Project + Active Circuit or Module)
        return vm->getVisibleVariables(m_activeCircuit, m_activeModuleId);
    case 1: // Project Scope
        return vm->getVariablesForScope(VariableScope::Project);
    case 2: // Circuit Scope
        return vm->getVariablesForScope(VariableScope::Circuit, m_activeCircuit);
    case 3: { // Module Scope (Module + ModuleParameter)
        QList<VariableDefinition*> vars = vm->getVariablesForScope(VariableScope::Module, m_activeModuleId);
        vars.append(vm->getVariablesForScope(VariableScope::ModuleParameter, m_activeModuleId));
        return vars;
    }
    case 4: // All Scopes
    default:
        return vm->getAllVariables();
    }
}

void VariablePanel::populateTable()
{
    m_isPopulating = true;
    m_tableWidget->setRowCount(0);

    VariableManager* vm = VariableManager::instance();
    if (!vm) {
        m_isPopulating = false;
        return;
    }

    const QList<VariableDefinition*> vars = inTableOrder(variablesInScope());
    m_tableWidget->setRowCount(vars.size());
    const QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    for (int r = 0; r < vars.size(); ++r) {
        fillRow(r, vars[r], evalResults.value(vars[r]->name()));
    }

    m_isPopulating = false;

    // Apply search filter if active
    if (m_searchEdit && !m_searchEdit->text().isEmpty()) {
        onSearchTextChanged(m_searchEdit->text());
    }

    if (m_deleteButton) {
        m_deleteButton->setEnabled(m_tableWidget->currentRow() >= 0);
    }
}

void VariablePanel::fillRow(int row, VariableDefinition* vd, const VariableEvalResult& result)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    const QString scopeTooltip = scopeText(*vd);
    const auto addText = [this, row, &scopeTooltip](int column, const QString& text, const QColor& color) {
        QTableWidgetItem* item = new QTableWidgetItem(text);
        item->setForeground(color);
        item->setToolTip(scopeTooltip);
        m_tableWidget->setItem(row, column, item);
        return item;
    };

    QTableWidgetItem* nameItem = addText(0, vd->name(), theme.textPrimary);
    nameItem->setData(Qt::UserRole, vd->variableId());
    nameItem->setFont(QFont("Consolas", 10, QFont::Bold));

    m_tableWidget->setCellWidget(row, 1, makeTypeCombo(vd));

    // A number, or a formula such as "Z_Line * 1.20"
    addText(2, vd->defaultValue().toString(), theme.textPrimary)->setFont(QFont("Consolas", 10));

    QTableWidgetItem* resultItem = new QTableWidgetItem();
    resultItem->setFont(QFont("Consolas", 10, QFont::Bold));
    resultItem->setFlags(resultItem->flags() & ~Qt::ItemIsEditable);
    showResult(resultItem, *vd, result);
    m_tableWidget->setItem(row, 3, resultItem);

    addText(4, vd->description(), theme.textSecondary);
}

QComboBox* VariablePanel::makeTypeCombo(VariableDefinition* vd)
{
    QComboBox* typeCombo = new QComboBox(m_tableWidget);
    typeCombo->addItem("Bool", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Int", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("String", static_cast<int>(DataType::String));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
    int typeIdx = typeCombo->findData(static_cast<int>(vd->dataType()));
    if (typeIdx >= 0) typeCombo->setCurrentIndex(typeIdx);
    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, vd, typeCombo](int index) {
        if (!m_isPopulating && vd && index >= 0) {
            vd->setDataType(static_cast<DataType>(typeCombo->itemData(index).toInt()));
            VariableManager::instance()->scheduleSaveVariables();
            updateRowResults();
        }
    });
    return typeCombo;
}

void VariablePanel::showResult(QTableWidgetItem* item, const VariableDefinition& vd, const VariableEvalResult& res)
{
    if (res.isValid) {
        QString display = res.displayResult.isEmpty() ? vd.currentValue().toString() : res.displayResult;
        item->setText(display);
        item->setForeground(ThemeManager::instance()->currentTheme().textPrimary);
        QString fullNum = QString::number(res.numericValue, 'g', 12);
        item->setToolTip(QString("Evaluated: %1 (Full: %2)\nDouble-click to copy").arg(display, fullNum));
    } else {
        QString display = res.displayResult.isEmpty() ? "#ERR" : res.displayResult;
        if (display.startsWith("#ERR")) {
            display = "#ERR";
        }
        item->setText(display);
        item->setForeground(QColor("#f44336"));
        QString errorMsg = res.errorMessage.isEmpty() ? display : res.errorMessage;
        item->setToolTip(errorMsg);
        emit logMessageRequested(QString("Variable '%1' evaluation error: %2").arg(vd.name(), errorMsg), LogLevel::Warning);
        qWarning() << QString("Variable '%1' evaluation error: %2").arg(vd.name(), errorMsg);
    }
}

void VariablePanel::refreshVariables()
{
    m_refreshTimer->stop();
    populateTable();
}

void VariablePanel::updateRowResults()
{
    VariableManager* vm = VariableManager::instance();
    if (!vm || !m_tableWidget) return;

    const QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    m_isPopulating = true;
    for (int r = 0; r < m_tableWidget->rowCount(); ++r) {
        if (const VariableDefinition* vd = getVariableForRow(r)) {
            showResult(m_tableWidget->item(r, 3), *vd, evalResults.value(vd->name()));
        }
    }
    m_isPopulating = false;
}
