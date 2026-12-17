#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "CodeBlockHighlighter.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTabWidget>

void CodeBlockEditorDialog::addPortRow(QTableWidget* table, const QString& name, const QString& type)
{
    const int row = table->rowCount();
    table->insertRow(row);

    auto* combo = new QComboBox(table);
    combo->addItems({"float", "int", "bool", "complex"});
    // A type that isn't in the list, such as float[4], must not be replaced by the first one that is.
    if (combo->findText(type) < 0) combo->addItem(type);
    combo->setCurrentText(type);
    connect(combo, &QComboBox::currentTextChanged, this, &CodeBlockEditorDialog::portsChanged);
    table->setCellWidget(row, 1, combo);
    table->setItem(row, 0, new QTableWidgetItem(name));
}

void CodeBlockEditorDialog::populateIo(const QVariantList& inputs, const QVariantList& outputs)
{
    const auto fill = [this](QTableWidget* table, const QVariantList& ports) {
        table->setRowCount(0);
        for (const auto& item : ports) {
            const QVariantMap m = item.toMap();
            const QString type = m.value("type").toString().toLower();
            addPortRow(table, m.value("name").toString(), type.isEmpty() ? QStringLiteral("float") : type);
        }
    };
    fill(m_inputsTable, inputs);
    fill(m_outputsTable, outputs);
}

void CodeBlockEditorDialog::portsChanged()
{
    QStringList names;
    for (const auto& list : {inputs(), outputs()}) {
        for (const auto& item : list) names << item.toMap().value("name").toString();
    }
    if (m_highlighter) m_highlighter->setPorts(names);
    m_checkTimer.start();
}

Hdl::Context CodeBlockEditorDialog::codeContext() const
{
    Hdl::Context context;
    const auto add = [&context](const QVariantList& ports, Hdl::SymbolKind kind) {
        for (const auto& item : ports) {
            const QVariantMap m = item.toMap();
            context.symbols << Hdl::external(kind, m.value("name").toString(), m.value("type").toString());
        }
    };
    add(outputs(), Hdl::SymbolKind::Output);
    add(inputs(), Hdl::SymbolKind::Input);
    if (VariableManager::instance()) {
        for (const VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(m_activeCircuit, m_activeModule)) {
            if (!vd || vd->name().trimmed().isEmpty()) continue;
            static const QHash<DataType, QString> types = {
                {DataType::Boolean, "bool"}, {DataType::Integer, "int"}, {DataType::Float, "float"}, {DataType::Complex, "complex"}};
            QString doc = tr("A constant of the project, now %1.").arg(
                VariableManager::instance()->resolveVariableValue(vd->name(), m_activeCircuit, m_activeModule).toString());
            if (!vd->description().isEmpty()) doc = vd->description() + " " + doc;
            context.symbols << Hdl::external(Hdl::SymbolKind::Variable, vd->name(), types.value(vd->dataType(), "float"), doc);
        }
    }
    return context;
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
            nameItem->setForeground(CodeColors::of(t).variable);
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
    addPortRow(m_inputsTable, QString("in_%1").arg(m_inputsTable->rowCount()), "float");
}

void CodeBlockEditorDialog::onRemoveInput()
{
    const int row = m_inputsTable->currentRow();
    m_inputsTable->removeRow(row >= 0 ? row : m_inputsTable->rowCount() - 1);
    portsChanged();
}

void CodeBlockEditorDialog::onAddOutput()
{
    addPortRow(m_outputsTable, QString("out_%1").arg(m_outputsTable->rowCount()), "float");
}

void CodeBlockEditorDialog::onRemoveOutput()
{
    const int row = m_outputsTable->currentRow();
    m_outputsTable->removeRow(row >= 0 ? row : m_outputsTable->rowCount() - 1);
    portsChanged();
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
