#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "CodeBlockHighlighter.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTabWidget>

void CodeBlockEditorDialog::populateIo(const QVariantList& inputs, const QVariantList& outputs)
{
    m_inputsTable->setRowCount(0);
    for (const auto& item : inputs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString();
        QString type = m.value("type").toString().toLower();
        if (type.isEmpty()) type = "float";
        int row = m_inputsTable->rowCount();
        m_inputsTable->insertRow(row);
        m_inputsTable->setItem(row, 0, new QTableWidgetItem(name));

        auto* combo = new QComboBox(m_inputsTable);
        combo->addItems({"float", "int", "bool", "complex"});
        combo->setCurrentText(type);
        m_inputsTable->setCellWidget(row, 1, combo);
    }

    m_outputsTable->setRowCount(0);
    for (const auto& item : outputs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString();
        QString type = m.value("type").toString().toLower();
        if (type.isEmpty()) type = "float";
        int row = m_outputsTable->rowCount();
        m_outputsTable->insertRow(row);
        m_outputsTable->setItem(row, 0, new QTableWidgetItem(name));

        auto* combo = new QComboBox(m_outputsTable);
        combo->addItems({"float", "int", "bool", "complex"});
        combo->setCurrentText(type);
        m_outputsTable->setCellWidget(row, 1, combo);
    }
}

void CodeBlockEditorDialog::populateVariables()
{
    m_variablesTable->setRowCount(0);

    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QStringList inScopeVarNames;
    if (VariableManager::instance()) {
        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables(m_activeCircuit, m_activeModule);
        for (VariableDefinition* vd : vars) {
            if (!vd || vd->name().trimmed().isEmpty()) continue;
            QString vName = vd->name().trimmed();
            inScopeVarNames.append(vName);

            int row = m_variablesTable->rowCount();
            m_variablesTable->insertRow(row);

            // Column 0: Name
            auto* nameItem = new QTableWidgetItem(vName);
            nameItem->setFont(QFont(font().family(), font().pointSize(), QFont::Bold));
            nameItem->setForeground(t.isDark ? QColor(179, 136, 255) : QColor(106, 27, 154));
            m_variablesTable->setItem(row, 0, nameItem);

            // Column 1: Scope
            QString scopeStr = variableScopeToString(vd->scope());
            if (!vd->scopeTarget().isEmpty()) {
                scopeStr += QString(" (%1)").arg(vd->scopeTarget());
            }
            m_variablesTable->setItem(row, 1, new QTableWidgetItem(scopeStr));

            // Column 2: Data Type
            m_variablesTable->setItem(row, 2, new QTableWidgetItem(dataTypeToString(vd->dataType())));

            // Column 3: Value / Expression
            QVariant val = VariableManager::instance()->resolveVariableValue(vName, m_activeCircuit, m_activeModule);
            QString valStr = val.isValid() ? val.toString() : vd->expression();
            m_variablesTable->setItem(row, 3, new QTableWidgetItem(valStr));
        }
    }

    if (m_leftTabs) {
        m_leftTabs->setTabText(1, QString(tr("Scoped Variables (%1)")).arg(inScopeVarNames.size()));
    }

    if (m_highlighter) {
        m_highlighter->setScopedVariables(inScopeVarNames);
    }
}

void CodeBlockEditorDialog::onVariableSearchFilter(const QString& filter)
{
    QString needle = filter.trimmed().toLower();
    for (int r = 0; r < m_variablesTable->rowCount(); ++r) {
        bool match = false;
        for (int c = 0; c < m_variablesTable->columnCount(); ++c) {
            auto* item = m_variablesTable->item(r, c);
            if (item && item->text().toLower().contains(needle)) {
                match = true;
                break;
            }
        }
        m_variablesTable->setRowHidden(r, !match);
    }
}

void CodeBlockEditorDialog::onAddInput()
{
    int row = m_inputsTable->rowCount();
    m_inputsTable->insertRow(row);
    m_inputsTable->setItem(row, 0, new QTableWidgetItem(QString("in_%1").arg(row)));

    auto* combo = new QComboBox(m_inputsTable);
    combo->addItems({"float", "int", "bool", "complex"});
    m_inputsTable->setCellWidget(row, 1, combo);
}

void CodeBlockEditorDialog::onRemoveInput()
{
    int row = m_inputsTable->currentRow();
    if (row >= 0) {
        m_inputsTable->removeRow(row);
    } else if (m_inputsTable->rowCount() > 0) {
        m_inputsTable->removeRow(m_inputsTable->rowCount() - 1);
    }
}

void CodeBlockEditorDialog::onAddOutput()
{
    int row = m_outputsTable->rowCount();
    m_outputsTable->insertRow(row);
    m_outputsTable->setItem(row, 0, new QTableWidgetItem(QString("out_%1").arg(row)));

    auto* combo = new QComboBox(m_outputsTable);
    combo->addItems({"float", "int", "bool", "complex"});
    m_outputsTable->setCellWidget(row, 1, combo);
}

void CodeBlockEditorDialog::onRemoveOutput()
{
    int row = m_outputsTable->currentRow();
    if (row >= 0) {
        m_outputsTable->removeRow(row);
    } else if (m_outputsTable->rowCount() > 0) {
        m_outputsTable->removeRow(m_outputsTable->rowCount() - 1);
    }
}

QVariantList CodeBlockEditorDialog::inputs() const
{
    QVariantList list;
    if (!m_inputsTable) return list;
    for (int r = 0; r < m_inputsTable->rowCount(); ++r) {
        auto* nameItem = m_inputsTable->item(r, 0);
        auto* typeCombo = qobject_cast<QComboBox*>(m_inputsTable->cellWidget(r, 1));
        if (nameItem && typeCombo) {
            QString name = nameItem->text().trimmed();
            QString type = typeCombo->currentText();
            if (!name.isEmpty()) {
                list.append(QVariantMap{{"name", name}, {"type", type}});
            }
        }
    }
    return list;
}

QVariantList CodeBlockEditorDialog::outputs() const
{
    QVariantList list;
    if (!m_outputsTable) return list;
    for (int r = 0; r < m_outputsTable->rowCount(); ++r) {
        auto* nameItem = m_outputsTable->item(r, 0);
        auto* typeCombo = qobject_cast<QComboBox*>(m_outputsTable->cellWidget(r, 1));
        if (nameItem && typeCombo) {
            QString name = nameItem->text().trimmed();
            QString type = typeCombo->currentText();
            if (!name.isEmpty()) {
                list.append(QVariantMap{{"name", name}, {"type", type}});
            }
        }
    }
    return list;
}
