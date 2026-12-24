#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "ModuleDefinition.h"
#include "ModuleForm.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTabWidget>

namespace {

QString cellText(const QTableWidget* table, int row, int column)
{
    const QTableWidgetItem* item = table->item(row, column);
    return item ? item->text().trimmed() : QString();
}

/** The ID that the row of a pin or parameter keeps beside its name */
QString rowId(const QTableWidget* table, int row)
{
    const QTableWidgetItem* item = table->item(row, 0);
    return item ? item->data(Qt::UserRole).toString() : QString();
}

DataType rowType(const QTableWidget* table, int row, DataType otherwise)
{
    const auto* combo = qobject_cast<QComboBox*>(table->cellWidget(row, 1));
    return combo ? static_cast<DataType>(combo->currentData().toInt()) : otherwise;
}

QList<ModuleForm::Pin> pinsIn(const QTableWidget* table)
{
    QList<ModuleForm::Pin> pins;
    for (int row = 0; row < table->rowCount(); ++row) {
        pins.append({cellText(table, row, 0), rowType(table, row, DataType::Boolean), rowId(table, row)});
    }
    return pins;
}

QList<ModuleForm::Parameter> parametersIn(const QTableWidget* table)
{
    QList<ModuleForm::Parameter> parameters;
    for (int row = 0; row < table->rowCount(); ++row) {
        parameters.append({cellText(table, row, 0), rowType(table, row, DataType::Float), cellText(table, row, 2), cellText(table, row, 3), rowId(table, row)});
    }
    return parameters;
}

} // namespace

ModuleForm ModuleDefinitionDialog::form() const
{
    ModuleForm form;
    form.name = m_nameEdit->text().trimmed();
    form.description = m_descriptionEdit->toPlainText().trimmed();
    form.inputs = pinsIn(m_inputsTable);
    form.outputs = pinsIn(m_outputsTable);
    form.parameters = parametersIn(m_paramsTable);
    return form;
}

void ModuleDefinitionDialog::showProblem(const ModuleFormProblem& problem)
{
    QMessageBox::warning(this, "Validation Error", problem.message);
    m_tabs->setCurrentIndex(problem.part == ModuleFormProblem::Part::Parameters ? 1 : 0);
    if (problem.part == ModuleFormProblem::Part::Name) m_nameEdit->setFocus();
}

bool ModuleDefinitionDialog::validateAndSave()
{
    if (!m_definition) return false;

    const auto isTaken = [this](const ModuleForm::Parameter& parameter) {
        const VariableDefinition* existing = m_definition->getParameter(parameter.name);
        const QString excludeId = parameter.variableId.isEmpty() && existing ? existing->variableId() : parameter.variableId;
        return !VariableManager::instance()->isVariableNameAvailable(parameter.name, VariableScope::ModuleParameter, m_definition->moduleId(), excludeId);
    };
    const ModuleForm entered = form();
    const QList<ModuleFormProblem> problems = checkModuleForm(entered, isTaken);
    if (!problems.isEmpty()) {
        showProblem(problems.first());
        return false;
    }

    applyModuleForm(entered, *m_definition);
    if (VariableManager* vm = VariableManager::instance()) {
        vm->scheduleSaveVariables();
    }
    return true;
}
