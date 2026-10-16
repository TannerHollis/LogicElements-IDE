#include "stdafx.h"
#include "MemoryPages.h"
#include "../../models/ProjectModel.h"
#include "../../models/NodeGraph.h"
#include "../../elements/LogicNodes.h"
#include "../../variables/VariableManager.h"
#include "../../variables/VariableDefinition.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMessageBox>
#include <QtCore/QUuid>

// =============================================================================
// RegistersPage
// =============================================================================

RegistersPage::RegistersPage(QWidget* parent)
    : QWidget(parent)
    , m_registersTable(nullptr)
{
    setupUI();
}

void RegistersPage::setupUI()
{
    QVBoxLayout* regsLayout = new QVBoxLayout(this);
    regsLayout->setSpacing(8);
    regsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* regsNote = new QLabel("View all internal registers placed across project sheets and assign custom names:", this);
    regsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    regsLayout->addWidget(regsNote);

    m_registersTable = new QTableWidget(this);
    m_registersTable->setColumnCount(5);
    m_registersTable->setHorizontalHeaderLabels(QStringList() << "Type" << "Register ID" << "Assigned Name" << "Mode / Initial Value" << "Sheet");
    m_registersTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_registersTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_registersTable->verticalHeader()->setVisible(false);
    m_registersTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                   "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    regsLayout->addWidget(m_registersTable, 1);
}

void RegistersPage::populateRegistersTable(ProjectModel* model)
{
    if (!m_registersTable) return;
    m_registersTable->setRowCount(0);

    struct RegRow {
        QString type;
        QString regId;
        QString name;
        QString detail;
        QString sheet;
        NodeBase* node;
    };
    QList<RegRow> rows;

    if (model) {
        for (NodeGraph* graph : model->graphs()) {
            if (!graph) continue;
            QString sheetName = graph->name();
            for (NodeBase* node : graph->nodes()) {
                if (!node) continue;
                if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
                    QString id = breg->address();
                    if (id.startsWith("%M", Qt::CaseInsensitive)) {
                        id = QString("Bool Reg %1").arg(id.mid(2));
                    }
                    rows.append({ "Boolean", id, breg->alias(), breg->registerMode(), sheetName, node });
                } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
                    QString id = QString("Int Reg %1").arg(ireg->address());
                    rows.append({ "Integer", id, ireg->alias(), QString("Val: %1").arg(ireg->initialValue()), sheetName, node });
                } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
                    QString id = freg->address();
                    if (id.startsWith("%R", Qt::CaseInsensitive)) {
                        id = QString("Float Reg %1").arg(id.mid(2));
                    } else {
                        id = QString("Float Reg %1").arg(id);
                    }
                    rows.append({ "Float", id, freg->alias(), QString("Val: %1").arg(freg->initialValue()), sheetName, node });
                }
            }
        }
    }

    m_registersTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];

        QTableWidgetItem* typeItem = new QTableWidgetItem(r.type);
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setTextAlignment(Qt::AlignCenter);
        m_registersTable->setItem(i, 0, typeItem);

        QTableWidgetItem* idItem = new QTableWidgetItem(r.regId);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        idItem->setTextAlignment(Qt::AlignCenter);
        m_registersTable->setItem(i, 1, idItem);

        QTableWidgetItem* nameItem = new QTableWidgetItem(r.name);
        nameItem->setData(Qt::UserRole, QVariant::fromValue(static_cast<void*>(r.node)));
        m_registersTable->setItem(i, 2, nameItem);

        QTableWidgetItem* detailItem = new QTableWidgetItem(r.detail);
        detailItem->setFlags(detailItem->flags() & ~Qt::ItemIsEditable);
        m_registersTable->setItem(i, 3, detailItem);

        QTableWidgetItem* sheetItem = new QTableWidgetItem(r.sheet);
        sheetItem->setFlags(sheetItem->flags() & ~Qt::ItemIsEditable);
        m_registersTable->setItem(i, 4, sheetItem);
    }
}

void RegistersPage::saveRegisterSettings()
{
    if (!m_registersTable) return;
    for (int i = 0; i < m_registersTable->rowCount(); ++i) {
        QTableWidgetItem* nameItem = m_registersTable->item(i, 2);
        if (!nameItem) continue;
        NodeBase* node = static_cast<NodeBase*>(nameItem->data(Qt::UserRole).value<void*>());
        if (!node) continue;
        QString newName = nameItem->text().trimmed();
        if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
            breg->setAlias(newName);
            breg->update();
        } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
            ireg->setAlias(newName);
            ireg->update();
        } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
            freg->setAlias(newName);
            freg->update();
        }
    }
}

// =============================================================================
// VariablesPage
// =============================================================================

VariablesPage::VariablesPage(QWidget* parent)
    : QWidget(parent)
    , m_variablesTable(nullptr)
{
    setupUI();
}

void VariablesPage::setupUI()
{
    QVBoxLayout* varsLayout = new QVBoxLayout(this);
    varsLayout->setSpacing(8);
    varsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* varsNote = new QLabel("Global project variables used for logic evaluation and canvas placement:", this);
    varsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    varsLayout->addWidget(varsNote);

    m_variablesTable = new QTableWidget(this);
    m_variablesTable->setColumnCount(4);
    m_variablesTable->setHorizontalHeaderLabels(QStringList() << "Variable Name" << "Data Type" << "Default Value" << "Description");
    m_variablesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_variablesTable->verticalHeader()->setVisible(false);
    m_variablesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_variablesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_variablesTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                    "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    varsLayout->addWidget(m_variablesTable, 1);

    QHBoxLayout* varBtnRow = new QHBoxLayout();
    QPushButton* addVarBtn = new QPushButton("+ Add Variable", this);
    QPushButton* removeVarBtn = new QPushButton("- Remove Variable", this);
    connect(addVarBtn, &QPushButton::clicked, this, &VariablesPage::onAddVariableClicked);
    connect(removeVarBtn, &QPushButton::clicked, this, &VariablesPage::onRemoveVariableClicked);
    varBtnRow->addWidget(addVarBtn);
    varBtnRow->addWidget(removeVarBtn);
    varBtnRow->addStretch();
    varsLayout->addLayout(varBtnRow);
}

void VariablesPage::populateVariablesTable()
{
    if (!m_variablesTable) return;
    m_variablesTable->setRowCount(0);

    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    QList<VariableDefinition*> vars = vm->getVariablesForScope(VariableScope::Project);
    m_variablesTable->setRowCount(vars.size());

    for (int i = 0; i < vars.size(); ++i) {
        VariableDefinition* v = vars[i];
        if (!v) continue;

        // Col 0: Variable Name (editable)
        QTableWidgetItem* nameItem = new QTableWidgetItem(v->name());
        nameItem->setData(Qt::UserRole, v->variableId());
        nameItem->setFont(QFont("Consolas", 10));
        m_variablesTable->setItem(i, 0, nameItem);

        // Col 1: Data Type (ComboBox)
        QComboBox* typeCombo = new QComboBox(m_variablesTable);
        typeCombo->addItem("Bool", static_cast<int>(DataType::Boolean));
        typeCombo->addItem("Int", static_cast<int>(DataType::Integer));
        typeCombo->addItem("Float", static_cast<int>(DataType::Float));
        typeCombo->addItem("String", static_cast<int>(DataType::String));
        typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
        int typeIdx = typeCombo->findData(static_cast<int>(v->dataType()));
        if (typeIdx >= 0) typeCombo->setCurrentIndex(typeIdx);
        typeCombo->setStyleSheet("QComboBox { background-color: #1e1e1e; color: #ffffff; border: 1px solid #3e3e42; padding: 1px 3px; font-size: 11px; }");
        m_variablesTable->setCellWidget(i, 1, typeCombo);

        // Col 2: Default Value (editable)
        QTableWidgetItem* defItem = new QTableWidgetItem(v->defaultValue().toString());
        defItem->setFont(QFont("Consolas", 10));
        m_variablesTable->setItem(i, 2, defItem);

        // Col 3: Description (editable)
        QTableWidgetItem* descItem = new QTableWidgetItem(v->description());
        m_variablesTable->setItem(i, 3, descItem);
    }
}

void VariablesPage::saveVariableSettings()
{
    if (!m_variablesTable) return;
    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    for (int i = 0; i < m_variablesTable->rowCount(); ++i) {
        QTableWidgetItem* nameItem = m_variablesTable->item(i, 0);
        if (!nameItem) continue;
        QString varId = nameItem->data(Qt::UserRole).toString();
        VariableDefinition* v = vm->getVariable(varId);
        if (!v) continue;

        QString newName = nameItem->text().trimmed();
        if (!newName.isEmpty() && newName != v->name()) {
            if (vm->isVariableNameAvailable(newName, VariableScope::Project, "", varId)) {
                v->setName(newName);
            }
        }

        QComboBox* typeCombo = qobject_cast<QComboBox*>(m_variablesTable->cellWidget(i, 1));
        if (typeCombo) {
            v->setDataType(static_cast<DataType>(typeCombo->currentData().toInt()));
        }

        QTableWidgetItem* defItem = m_variablesTable->item(i, 2);
        if (defItem) {
            v->setDefaultValue(defItem->text().trimmed());
        }

        QTableWidgetItem* descItem = m_variablesTable->item(i, 3);
        if (descItem) {
            v->setDescription(descItem->text().trimmed());
        }
    }

    vm->saveVariables();
}

void VariablesPage::onAddVariableClicked()
{
    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    int counter = 1;
    QString baseName = "new_var_%1";
    QString varName = baseName.arg(counter);
    while (!vm->isVariableNameAvailable(varName, VariableScope::Project)) {
        counter++;
        varName = baseName.arg(counter);
    }

    QString varId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    VariableDefinition* newVar = new VariableDefinition(varId, varName, vm);
    newVar->setScope(VariableScope::Project);
    newVar->setDataType(DataType::Boolean);
    newVar->setDefaultValue(false);
    newVar->setDescription("Global project variable");

    vm->registerVariable(newVar);
    populateVariablesTable();

    for (int i = 0; i < m_variablesTable->rowCount(); ++i) {
        QTableWidgetItem* item = m_variablesTable->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == varId) {
            m_variablesTable->selectRow(i);
            m_variablesTable->editItem(item);
            break;
        }
    }
}

void VariablesPage::onRemoveVariableClicked()
{
    if (!m_variablesTable) return;
    int currentRow = m_variablesTable->currentRow();
    if (currentRow < 0 || currentRow >= m_variablesTable->rowCount()) return;

    QTableWidgetItem* item = m_variablesTable->item(currentRow, 0);
    if (!item) return;

    QString varId = item->data(Qt::UserRole).toString();
    QString varName = item->text();

    if (isVisible()) {
        int ret = QMessageBox::question(
            this, "Remove Variable",
            QString("Are you sure you want to remove variable '%1'?").arg(varName),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ret != QMessageBox::Yes) {
            return;
        }
    }

    VariableManager::instance()->unregisterVariable(varId);
    VariableManager::instance()->saveVariables();
    populateVariablesTable();
}

// =============================================================================
// TagsPage
// =============================================================================

TagsPage::TagsPage(QWidget* parent)
    : QWidget(parent)
    , m_tagsTable(nullptr)
{
    setupUI();
}

void TagsPage::setupUI()
{
    QVBoxLayout* tagsLayout = new QVBoxLayout(this);
    tagsLayout->setSpacing(8);
    tagsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* tagsNote = new QLabel("Cross-sheet communication tags used across project sheets:", this);
    tagsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    tagsLayout->addWidget(tagsNote);

    m_tagsTable = new QTableWidget(this);
    m_tagsTable->setColumnCount(5);
    m_tagsTable->setHorizontalHeaderLabels(QStringList() << "Tag Name" << "Data Type" << "Role" << "Sheets Used" << "Status");
    m_tagsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_tagsTable->verticalHeader()->setVisible(false);
    m_tagsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    tagsLayout->addWidget(m_tagsTable, 1);
}

void TagsPage::populateTagsTable(ProjectModel* model)
{
    if (!m_tagsTable) return;
    m_tagsTable->setRowCount(0);

    struct TagStats {
        DataType dataType = DataType::Boolean;
        int senders = 0;
        int receivers = 0;
        QSet<QString> sheets;
    };
    QMap<QString, TagStats> tagMap;

    if (model) {
        for (NodeGraph* graph : model->graphs()) {
            if (!graph) continue;
            QString sheetName = graph->name();
            for (NodeBase* node : graph->nodes()) {
                if (auto* tag = qobject_cast<TagNode*>(node)) {
                    QString name = tag->tagName().trimmed();
                    if (name.isEmpty()) name = tag->title();
                    TagStats& s = tagMap[name];
                    s.dataType = tag->tagDataType();
                    s.sheets.insert(sheetName);
                    if (tag->isSender()) s.senders++;
                    else s.receivers++;
                }
            }
        }
    }

    m_tagsTable->setRowCount(tagMap.size());
    int row = 0;
    for (auto it = tagMap.begin(); it != tagMap.end(); ++it, ++row) {
        const QString& name = it.key();
        const TagStats& s = it.value();

        QTableWidgetItem* nameItem = new QTableWidgetItem(name);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 0, nameItem);

        QString dtStr = "Boolean";
        if (s.dataType == DataType::Integer) dtStr = "Integer";
        else if (s.dataType == DataType::Float) dtStr = "Float";
        QTableWidgetItem* dtItem = new QTableWidgetItem(dtStr);
        dtItem->setFlags(dtItem->flags() & ~Qt::ItemIsEditable);
        dtItem->setTextAlignment(Qt::AlignCenter);
        m_tagsTable->setItem(row, 1, dtItem);

        QString roleStr = QString("%1 Sender%2, %3 Receiver%4")
                              .arg(s.senders).arg(s.senders == 1 ? "" : "s")
                              .arg(s.receivers).arg(s.receivers == 1 ? "" : "s");
        QTableWidgetItem* roleItem = new QTableWidgetItem(roleStr);
        roleItem->setFlags(roleItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 2, roleItem);

        QString sheetsStr = QStringList(s.sheets.values()).join(", ");
        QTableWidgetItem* sheetsItem = new QTableWidgetItem(sheetsStr);
        sheetsItem->setFlags(sheetsItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 3, sheetsItem);

        QString statusStr = (s.senders > 0 && s.receivers > 0) ? "Linked" : (s.senders == 0 ? "No Sender" : "No Receiver");
        QTableWidgetItem* statusItem = new QTableWidgetItem(statusStr);
        statusItem->setFlags(statusItem->flags() & ~Qt::ItemIsEditable);
        statusItem->setTextAlignment(Qt::AlignCenter);
        if (statusStr == "Linked") {
            statusItem->setForeground(QBrush(QColor("#81c784")));
        } else {
            statusItem->setForeground(QBrush(QColor("#ffb74d")));
        }
        m_tagsTable->setItem(row, 4, statusItem);
    }
}
