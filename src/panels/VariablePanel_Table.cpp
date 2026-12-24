#include "stdafx.h"
#include "VariablePanel.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableEvaluator.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../styles/ThemeManager.h"
#include "../utils/LogLevel.h"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTableWidget>
#include <QtGui/QFont>
#include <QtCore/QMap>
#include <QtCore/QVector>
#include <QtCore/QSet>
#include <QtCore/QDebug>
#include <algorithm>
#include <vector>

// ---------------------------------------------------------------------------
VariableDefinition* VariablePanel::getVariableForRow(int row) const
{
    if (!m_tableWidget || row < 0 || row >= m_tableWidget->rowCount()) return nullptr;
    QTableWidgetItem* varItem = m_tableWidget->item(row, 0);
    if (!varItem) return nullptr;
    QString varId = varItem->data(Qt::UserRole).toString();
    return VariableManager::instance() ? VariableManager::instance()->getVariable(varId) : nullptr;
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

    int scopeFilter = m_scopeCombo ? m_scopeCombo->currentIndex() : 0;
    QList<VariableDefinition*> vars;
    switch (scopeFilter) {
    case 0: // Auto Scope (Project + Active Circuit or Module)
        vars = vm->getVisibleVariables(m_activeCircuit, m_activeModuleId);
        break;
    case 1: // Project Scope
        vars = vm->getVariablesForScope(VariableScope::Project);
        break;
    case 2: // Circuit Scope
        vars = vm->getVariablesForScope(VariableScope::Circuit, m_activeCircuit);
        break;
    case 3: { // Module Scope (Module + ModuleParameter)
        vars = vm->getVariablesForScope(VariableScope::Module, m_activeModuleId);
        vars.append(vm->getVariablesForScope(VariableScope::ModuleParameter, m_activeModuleId));
        break;
    }
    case 4: // All Scopes
    default:
        vars = vm->getAllVariables();
        break;
    }

    // Sort hierarchically: Project -> Circuit -> Parameters (ModuleParameter) -> Module variables
    // Within each scope group, sort topologically by dependency (A before B if B depends on A),
    // and preserve stable insertion order for independent variables so additions append to bottom.
    auto scopeRank = [](VariableScope s) -> int {
        switch (s) {
            case VariableScope::Project:         return 0;
            case VariableScope::Circuit:         return 1;
            case VariableScope::ModuleParameter: return 2;
            case VariableScope::Module:          return 3;
            default:                             return 4;
        }
    };

    QVector<QList<VariableDefinition*>> buckets(5);
    for (VariableDefinition* vd : vars) {
        if (!vd) continue;
        int rank = scopeRank(vd->scope());
        buckets[rank].append(vd);
    }

    vars.clear();

    for (int b = 0; b < buckets.size(); ++b) {
        QList<VariableDefinition*>& bucket = buckets[b];
        if (bucket.isEmpty()) continue;

        const int n = bucket.size();
        QMap<QString, int> nameToIndex;
        for (int i = 0; i < n; ++i) {
            nameToIndex[bucket[i]->name().toLower()] = i;
        }

        // Build adjacency graph: dependents[p] contains all nodes in this bucket that depend on p
        QVector<QVector<int>> dependents(n);
        QVector<int> inDegree(n, 0);

        for (int i = 0; i < n; ++i) {
            QSet<QString> rawDeps = VariableEvaluator::extractDependencies(bucket[i]->defaultValue().toString());
            QSet<int> uniquePrereqs;
            for (const QString& d : rawDeps) {
                auto it = nameToIndex.find(d.toLower());
                if (it != nameToIndex.end() && it.value() != i) {
                    uniquePrereqs.insert(it.value());
                }
            }
            inDegree[i] = uniquePrereqs.size();
            for (int p : uniquePrereqs) {
                dependents[p].append(i);
            }
        }

        // Available items: in-degree == 0, kept sorted by original index to preserve insertion order
        std::vector<int> available;
        for (int i = 0; i < n; ++i) {
            if (inDegree[i] == 0) {
                available.push_back(i);
            }
        }

        QList<VariableDefinition*> sortedBucket;
        while (!available.empty()) {
            int u = available.front();
            available.erase(available.begin());
            sortedBucket.append(bucket[u]);

            for (int v : dependents[u]) {
                inDegree[v]--;
                if (inDegree[v] == 0) {
                    auto it = std::lower_bound(available.begin(), available.end(), v);
                    available.insert(it, v);
                }
            }
        }

        // Fallback for circular dependencies: append any remaining nodes in original order
        for (int i = 0; i < n; ++i) {
            if (inDegree[i] > 0) {
                sortedBucket.append(bucket[i]);
            }
        }

        vars.append(sortedBucket);
    }

    m_tableWidget->setRowCount(vars.size());

    // Evaluate all variables topologically
    QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    const auto& theme = ThemeManager::instance()->currentTheme();

    for (int r = 0; r < vars.size(); ++r) {
        VariableDefinition* vd = vars[r];
        if (!vd) continue;

        // Col 0: Variable Name (Editable)
        QTableWidgetItem* nameItem = new QTableWidgetItem(vd->name());
        nameItem->setData(Qt::UserRole, vd->variableId());
        nameItem->setFont(QFont("Consolas", 10, QFont::Bold));

        QString scopeTooltip = "[Project Scope]";
        if (vd->scope() == VariableScope::Circuit) {
            scopeTooltip = QString("[Circuit Scope: %1]").arg(vd->scopeTarget().isEmpty() ? "Current Circuit" : vd->scopeTarget());
        } else if (vd->scope() == VariableScope::Module) {
            scopeTooltip = QString("[Module Scope: %1]").arg(vd->scopeTarget());
        } else if (vd->scope() == VariableScope::ModuleParameter) {
            scopeTooltip = QString("[Module Parameter: %1]").arg(vd->scopeTarget());
        }

        nameItem->setForeground(theme.textPrimary);
        nameItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 0, nameItem);

        // Col 1: Data Type (ComboBox)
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
        m_tableWidget->setCellWidget(r, 1, typeCombo);

        // Col 2: Expression / Value (Editable scalar or formula e.g. "5.0", "Z_Line * 1.20")
        QString expr = vd->defaultValue().toString();
        QTableWidgetItem* exprItem = new QTableWidgetItem(expr);
        exprItem->setFont(QFont("Consolas", 10));
        exprItem->setForeground(theme.textPrimary);
        exprItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 2, exprItem);

        // Col 3: Result (Evaluated result e.g. "6", or "#ERR", non-editable auto-calculated)
        VariableEvalResult res = evalResults.value(vd->name());
        QTableWidgetItem* resultItem = new QTableWidgetItem();
        resultItem->setFont(QFont("Consolas", 10, QFont::Bold));
        resultItem->setFlags(resultItem->flags() & ~Qt::ItemIsEditable); // Non-editable Result column

        if (res.isValid) {
            QString display = res.displayResult.isEmpty() ? vd->currentValue().toString() : res.displayResult;
            resultItem->setText(display);
            resultItem->setForeground(theme.textPrimary);
            QString fullNum = QString::number(res.numericValue, 'g', 12);
            resultItem->setToolTip(QString("Evaluated: %1 (Full: %2)\nDouble-click to copy").arg(display, fullNum));
        } else {
            QString display = res.displayResult.isEmpty() ? "#ERR" : res.displayResult;
            if (display.startsWith("#ERR")) {
                display = "#ERR";
            }
            resultItem->setText(display);
            resultItem->setForeground(theme.error());
            QString errorMsg = res.errorMessage.isEmpty() ? display : res.errorMessage;
            resultItem->setToolTip(errorMsg);
            emit logMessageRequested(QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg), LogLevel::Warning);
            qWarning() << QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg);
        }
        m_tableWidget->setItem(r, 3, resultItem);

        // Col 4: Description (Editable)
        QTableWidgetItem* descItem = new QTableWidgetItem(vd->description());
        descItem->setForeground(theme.textSecondary);
        descItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 4, descItem);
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

void VariablePanel::refreshVariables()
{
    m_refreshTimer->stop();
    populateTable();
}

void VariablePanel::updateRowResults()
{
    VariableManager* vm = VariableManager::instance();
    if (!vm || !m_tableWidget) return;

    QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    const auto& theme = ThemeManager::instance()->currentTheme();

    m_isPopulating = true;
    for (int r = 0; r < m_tableWidget->rowCount(); ++r) {
        VariableDefinition* vd = getVariableForRow(r);
        if (!vd) continue;

        VariableEvalResult res = evalResults.value(vd->name());
        QTableWidgetItem* resItem = m_tableWidget->item(r, 3);
        if (!resItem) {
            resItem = new QTableWidgetItem();
            resItem->setFont(QFont("Consolas", 10, QFont::Bold));
            resItem->setFlags(resItem->flags() & ~Qt::ItemIsEditable);
            m_tableWidget->setItem(r, 3, resItem);
        }

        if (res.isValid) {
            QString display = res.displayResult.isEmpty() ? vd->currentValue().toString() : res.displayResult;
            resItem->setText(display);
            resItem->setForeground(theme.textPrimary);
            QString fullNum = QString::number(res.numericValue, 'g', 12);
            resItem->setToolTip(QString("Evaluated: %1 (Full: %2)\nDouble-click to copy").arg(display, fullNum));
        } else {
            QString display = res.displayResult.isEmpty() ? "#ERR" : res.displayResult;
            if (display.startsWith("#ERR")) {
                display = "#ERR";
            }
            resItem->setText(display);
            resItem->setForeground(ThemeManager::instance()->currentTheme().error());
            QString errorMsg = res.errorMessage.isEmpty() ? display : res.errorMessage;
            resItem->setToolTip(errorMsg);
            emit logMessageRequested(QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg), LogLevel::Warning);
            qWarning() << QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg);
        }
    }
    m_isPopulating = false;
}
