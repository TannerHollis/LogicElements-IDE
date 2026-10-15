#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "ModuleDefinition.h"
#include "../models/NodeGraph.h"
#include "../elements/PortNodes.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../serialization/JsonSerializer.h"

#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>

ModuleDefinitionDialog::ModuleDefinitionDialog(ModuleDefinition* definition, QWidget* parent)
    : QDialog(parent)
    , m_definition(definition)
    , m_tabs(nullptr)
    , m_idEdit(nullptr)
    , m_nameEdit(nullptr)
    , m_descriptionEdit(nullptr)
    , m_inputsTable(nullptr)
    , m_outputsTable(nullptr)
    , m_paramsTable(nullptr)
{
    setupUI();
    loadFromDefinition();
}

ModuleDefinitionDialog::~ModuleDefinitionDialog()
{
}

void ModuleDefinitionDialog::setCurrentTab(int index)
{
    if (m_tabs && index >= 0 && index < m_tabs->count()) {
        m_tabs->setCurrentIndex(index);
    }
}

void ModuleDefinitionDialog::setupUI()
{
    setWindowTitle(QString("Module Editor - %1").arg(m_definition ? m_definition->moduleName() : "Module"));
    resize(720, 560);
    setModal(true);

    setStyleSheet(
        "QDialog {"
        "  background-color: #1e1e1e;"
        "  color: #cccccc;"
        "}"
        "QTabWidget::pane {"
        "  border: 1px solid #3c3c3c;"
        "  background-color: #1e1e1e;"
        "}"
        "QTabBar::tab {"
        "  background-color: #2d2d30;"
        "  color: #999999;"
        "  padding: 8px 16px;"
        "  margin-right: 2px;"
        "  border-top-left-radius: 4px;"
        "  border-top-right-radius: 4px;"
        "}"
        "QTabBar::tab:selected {"
        "  background-color: #1e1e1e;"
        "  color: #ffffff;"
        "  border-top: 2px solid #007acc;"
        "}"
        "QGroupBox {"
        "  color: #e0e0e0;"
        "  font-weight: bold;"
        "  border: 1px solid #3c3c3c;"
        "  border-radius: 4px;"
        "  margin-top: 10px;"
        "  padding-top: 10px;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: margin;"
        "  left: 10px;"
        "  padding: 0 4px;"
        "}"
        "QLabel {"
        "  color: #cccccc;"
        "}"
        "QLineEdit, QTextEdit {"
        "  background-color: #252526;"
        "  color: #ffffff;"
        "  border: 1px solid #3e3e42;"
        "  border-radius: 3px;"
        "  padding: 4px;"
        "}"
        "QLineEdit:focus, QTextEdit:focus {"
        "  border: 1px solid #007acc;"
        "}"
        "QTableWidget {"
        "  background-color: #252526;"
        "  color: #e0e0e0;"
        "  gridline-color: #333333;"
        "  border: 1px solid #3c3c3c;"
        "  border-radius: 3px;"
        "  selection-background-color: #094771;"
        "  selection-color: #ffffff;"
        "}"
        "QHeaderView::section {"
        "  background-color: #2d2d30;"
        "  color: #cccccc;"
        "  padding: 4px;"
        "  border: 1px solid #3c3c3c;"
        "  font-weight: bold;"
        "}"
        "QPushButton {"
        "  background-color: #333337;"
        "  color: #ffffff;"
        "  border: 1px solid #3e3e42;"
        "  border-radius: 3px;"
        "  padding: 4px 12px;"
        "  min-height: 20px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #3e3e42;"
        "  border-color: #007acc;"
        "}"
        "QPushButton:pressed {"
        "  background-color: #007acc;"
        "}"
    );

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(12);

    m_tabs = new QTabWidget(this);

    // ==========================================
    // TAB 1: General & Boundary Ports
    // ==========================================
    QWidget* generalTab = new QWidget(m_tabs);
    QVBoxLayout* generalTabLayout = new QVBoxLayout(generalTab);
    generalTabLayout->setContentsMargins(10, 10, 10, 10);
    generalTabLayout->setSpacing(12);

    // Module Info Group
    QGroupBox* infoGroup = new QGroupBox("Module Information", generalTab);
    QFormLayout* infoLayout = new QFormLayout(infoGroup);
    infoLayout->setSpacing(8);
    infoLayout->setContentsMargins(10, 12, 10, 10);

    m_idEdit = new QLineEdit(infoGroup);
    m_idEdit->setReadOnly(true);
    m_idEdit->setStyleSheet("background-color: #1e1e1e; color: #888888; border: 1px solid #333333; padding: 4px;");

    m_nameEdit = new QLineEdit(infoGroup);
    m_descriptionEdit = new QTextEdit(infoGroup);
    m_descriptionEdit->setMaximumHeight(55);

    infoLayout->addRow("Module ID:", m_idEdit);
    infoLayout->addRow("Module Name:", m_nameEdit);
    infoLayout->addRow("Description:", m_descriptionEdit);
    generalTabLayout->addWidget(infoGroup);

    // Ports Group (Inputs & Outputs side by side)
    QHBoxLayout* portsLayout = new QHBoxLayout();
    portsLayout->setSpacing(10);

    // Boundary Inputs
    QGroupBox* inGroup = new QGroupBox("Boundary Inputs", generalTab);
    QVBoxLayout* inLayout = new QVBoxLayout(inGroup);
    inLayout->setContentsMargins(8, 12, 8, 8);
    inLayout->setSpacing(6);

    m_inputsTable = new QTableWidget(inGroup);
    m_inputsTable->setColumnCount(2);
    m_inputsTable->setHorizontalHeaderLabels(QStringList() << "Input Name" << "Type");
    m_inputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_inputsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_inputsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_inputsTable->verticalHeader()->setVisible(false);
    inLayout->addWidget(m_inputsTable);

    QHBoxLayout* inBtnLayout = new QHBoxLayout();
    inBtnLayout->setSpacing(4);
    QPushButton* addInBtn = new QPushButton("+ Add", inGroup);
    QPushButton* delInBtn = new QPushButton("- Delete", inGroup);
    QPushButton* upInBtn = new QPushButton("▲ Up", inGroup);
    QPushButton* dnInBtn = new QPushButton("▼ Down", inGroup);
    inBtnLayout->addWidget(addInBtn);
    inBtnLayout->addWidget(delInBtn);
    inBtnLayout->addWidget(upInBtn);
    inBtnLayout->addWidget(dnInBtn);
    inLayout->addLayout(inBtnLayout);

    connect(addInBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onAddInput);
    connect(delInBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onDeleteInput);
    connect(upInBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onMoveInputUp);
    connect(dnInBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onMoveInputDown);

    portsLayout->addWidget(inGroup);

    // Boundary Outputs
    QGroupBox* outGroup = new QGroupBox("Boundary Outputs", generalTab);
    QVBoxLayout* outLayout = new QVBoxLayout(outGroup);
    outLayout->setContentsMargins(8, 12, 8, 8);
    outLayout->setSpacing(6);

    m_outputsTable = new QTableWidget(outGroup);
    m_outputsTable->setColumnCount(2);
    m_outputsTable->setHorizontalHeaderLabels(QStringList() << "Output Name" << "Type");
    m_outputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_outputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_outputsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_outputsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_outputsTable->verticalHeader()->setVisible(false);
    outLayout->addWidget(m_outputsTable);

    QHBoxLayout* outBtnLayout = new QHBoxLayout();
    outBtnLayout->setSpacing(4);
    QPushButton* addOutBtn = new QPushButton("+ Add", outGroup);
    QPushButton* delOutBtn = new QPushButton("- Delete", outGroup);
    QPushButton* upOutBtn = new QPushButton("▲ Up", outGroup);
    QPushButton* dnOutBtn = new QPushButton("▼ Down", outGroup);
    outBtnLayout->addWidget(addOutBtn);
    outBtnLayout->addWidget(delOutBtn);
    outBtnLayout->addWidget(upOutBtn);
    outBtnLayout->addWidget(dnOutBtn);
    outLayout->addLayout(outBtnLayout);

    connect(addOutBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onAddOutput);
    connect(delOutBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onDeleteOutput);
    connect(upOutBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onMoveOutputUp);
    connect(dnOutBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onMoveOutputDown);

    portsLayout->addWidget(outGroup);
    generalTabLayout->addLayout(portsLayout);

    m_tabs->addTab(generalTab, "General && I/O Ports");

    // ==========================================
    // TAB 2: Parameters
    // ==========================================
    QWidget* paramsTab = new QWidget(m_tabs);
    QVBoxLayout* paramsTabLayout = new QVBoxLayout(paramsTab);
    paramsTabLayout->setContentsMargins(10, 10, 10, 10);
    paramsTabLayout->setSpacing(8);

    QLabel* paramsHint = new QLabel(
        "Define customizable module parameters that can be overridden on individual module instances "
        "or referenced in internal circuit expressions.", paramsTab);
    paramsHint->setWordWrap(true);
    paramsHint->setStyleSheet("color: #aaaaaa; font-size: 11px; margin-bottom: 4px;");
    paramsTabLayout->addWidget(paramsHint);

    m_paramsTable = new QTableWidget(paramsTab);
    m_paramsTable->setColumnCount(4);
    m_paramsTable->setHorizontalHeaderLabels(QStringList() << "Parameter Name" << "Type" << "Default Value / Expression" << "Description");
    m_paramsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_paramsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_paramsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Interactive);
    m_paramsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_paramsTable->setColumnWidth(0, 140);
    m_paramsTable->setColumnWidth(2, 160);
    m_paramsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_paramsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_paramsTable->verticalHeader()->setVisible(false);
    paramsTabLayout->addWidget(m_paramsTable);

    QHBoxLayout* paramsBtnLayout = new QHBoxLayout();
    paramsBtnLayout->setSpacing(6);
    QPushButton* addParamBtn = new QPushButton("+ Add Parameter", paramsTab);
    QPushButton* delParamBtn = new QPushButton("- Delete Parameter", paramsTab);
    paramsBtnLayout->addWidget(addParamBtn);
    paramsBtnLayout->addWidget(delParamBtn);
    paramsBtnLayout->addStretch();
    paramsTabLayout->addLayout(paramsBtnLayout);

    connect(addParamBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onAddParameter);
    connect(delParamBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onDeleteParameter);

    m_tabs->addTab(paramsTab, "Parameters");

    mainLayout->addWidget(m_tabs);

    // Dialog Buttons
    QHBoxLayout* dlgBtnLayout = new QHBoxLayout();
    dlgBtnLayout->addStretch();
    QPushButton* cancelBtn = new QPushButton("Cancel", this);
    QPushButton* okBtn = new QPushButton("OK", this);
    okBtn->setDefault(true);
    okBtn->setStyleSheet("background-color: #007acc; color: #ffffff; font-weight: bold; padding: 6px 18px;");

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onAccept);

    dlgBtnLayout->addWidget(cancelBtn);
    dlgBtnLayout->addWidget(okBtn);
    mainLayout->addLayout(dlgBtnLayout);
}

void ModuleDefinitionDialog::loadFromDefinition()
{
    if (!m_definition) return;

    m_idEdit->setText(m_definition->moduleId());
    m_nameEdit->setText(m_definition->moduleName());
    m_descriptionEdit->setPlainText(m_definition->description());

    // Load inputs
    m_inputsTable->setRowCount(0);
    for (const auto& pin : m_definition->inputPins()) {
        addInputRow(pin.name, pin.dataType, pin.connectedToInternalNodeId);
    }

    // Load outputs
    m_outputsTable->setRowCount(0);
    for (const auto& pin : m_definition->outputPins()) {
        addOutputRow(pin.name, pin.dataType, pin.connectedToInternalNodeId);
    }

    // Load parameters
    m_paramsTable->setRowCount(0);
    for (VariableDefinition* param : m_definition->parameters()) {
        if (param) {
            addParameterRow(param->name(), param->dataType(), param->defaultValue().toString(), param->description(), param->variableId());
        }
    }
}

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

void ModuleDefinitionDialog::onAccept()
{
    if (validateAndSave()) {
        accept();
    }
}

bool ModuleDefinitionDialog::validateAndSave()
{
    if (!m_definition) return false;

    QString modName = m_nameEdit->text().trimmed();
    if (modName.isEmpty()) {
        QMessageBox::warning(this, "Validation Error", "Module name cannot be empty.");
        m_tabs->setCurrentIndex(0);
        m_nameEdit->setFocus();
        return false;
    }

    // Validate inputs
    QSet<QString> seenInNames;
    struct PinRowData {
        QString name;
        DataType dt;
        QString nodeId;
    };
    QList<PinRowData> inPins;
    for (int r = 0; r < m_inputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_inputsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Input pin in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        if (seenInNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate input pin name '%1'.").arg(name));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        seenInNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_inputsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Boolean;
        QString nodeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        inPins.append({name, dt, nodeId});
    }

    // Validate outputs
    QSet<QString> seenOutNames;
    QList<PinRowData> outPins;
    for (int r = 0; r < m_outputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_outputsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Output pin in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        if (seenOutNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate output pin name '%1'.").arg(name));
            m_tabs->setCurrentIndex(0);
            return false;
        }
        seenOutNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_outputsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Boolean;
        QString nodeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        outPins.append({name, dt, nodeId});
    }

    // Validate parameters
    QSet<QString> seenParamNames;
    struct ParamRowData {
        QString name;
        DataType dt;
        QString defaultValue;
        QString description;
    };
    QList<ParamRowData> params;
    static QRegularExpression identRegex("^[a-zA-Z_][a-zA-Z0-9_]*$");
    for (int r = 0; r < m_paramsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_paramsTable->item(r, 0);
        QString name = nameItem ? nameItem->text().trimmed() : QString();
        if (name.isEmpty()) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter in row %1 has an empty name.").arg(r + 1));
            m_tabs->setCurrentIndex(1);
            return false;
        }
        if (!identRegex.match(name).hasMatch()) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter name '%1' is invalid. Must start with a letter or underscore and contain only alphanumeric characters and underscores.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }
        if (seenParamNames.contains(name.toLower())) {
            QMessageBox::warning(this, "Validation Error", QString("Duplicate parameter name '%1'.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }

        QString excludeId = nameItem ? nameItem->data(Qt::UserRole).toString() : QString();
        if (excludeId.isEmpty()) {
            if (VariableDefinition* existingParam = m_definition->getParameter(name)) {
                excludeId = existingParam->variableId();
            }
        }
        if (!VariableManager::instance()->isVariableNameAvailable(name, VariableScope::ModuleParameter, m_definition->moduleId(), excludeId)) {
            QMessageBox::warning(this, "Validation Error", QString("Parameter name '%1' collides with an existing variable or parameter in the project or scope.").arg(name));
            m_tabs->setCurrentIndex(1);
            return false;
        }

        seenParamNames.insert(name.toLower());
        QComboBox* combo = qobject_cast<QComboBox*>(m_paramsTable->cellWidget(r, 1));
        DataType dt = combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Float;
        QTableWidgetItem* valItem = m_paramsTable->item(r, 2);
        QString valStr = valItem ? valItem->text().trimmed() : QString();
        QTableWidgetItem* descItem = m_paramsTable->item(r, 3);
        QString descStr = descItem ? descItem->text().trimmed() : QString();
        params.append({name, dt, valStr, descStr});
    }

    // Update metadata
    m_definition->setModuleName(modName);
    m_definition->setDescription(m_descriptionEdit->toPlainText().trimmed());

    // Update parameters
    QList<VariableDefinition*> existingParams = m_definition->parameters();
    for (VariableDefinition* p : existingParams) {
        if (!seenParamNames.contains(p->name().toLower())) {
            m_definition->removeParameter(p->name());
        }
    }
    for (const auto& p : params) {
        QVariant typedVal = p.defaultValue;
        if (p.dt == DataType::Boolean) {
            typedVal = (p.defaultValue.compare("true", Qt::CaseInsensitive) == 0 || p.defaultValue == "1");
        } else if (p.dt == DataType::Integer) {
            bool ok = false;
            int iv = p.defaultValue.toInt(&ok);
            if (ok) typedVal = iv;
        } else if (p.dt == DataType::Float) {
            bool ok = false;
            double dv = p.defaultValue.toDouble(&ok);
            if (ok) typedVal = dv;
        }
        m_definition->addParameter(p.name, p.dt, typedVal, p.description);
    }
    if (VariableManager* vm = VariableManager::instance()) {
        vm->scheduleSaveVariables();
    }

    // Synchronize boundary pins with Graph
    NodeGraph* modGraph = m_definition->graph();
    if (!modGraph) {
        modGraph = new NodeGraph(m_definition->moduleName(), m_definition);
        if (!m_definition->internalGraph().isEmpty()) {
            JsonSerializer serializer;
            serializer.deserializeGraph(modGraph, m_definition->internalGraph());
        }
        m_definition->setGraph(modGraph);
    }

    // If graph has no nodes yet but pins existed, populate initial port nodes
    if (modGraph->nodes().isEmpty()) {
        qreal initialInY = 50.0;
        for (const auto& pin : m_definition->inputPins()) {
            PortInputNode* pinIn = new PortInputNode();
            pinIn->setPortName(pin.name);
            pinIn->setPortDataType(pin.dataType);
            pinIn->setPos(40.0, initialInY);
            modGraph->addNode(pinIn);
            initialInY += 90.0;
        }
        qreal initialOutY = 50.0;
        for (const auto& pin : m_definition->outputPins()) {
            PortOutputNode* pinOut = new PortOutputNode();
            pinOut->setPortName(pin.name);
            pinOut->setPortDataType(pin.dataType);
            pinOut->setPos(500.0, initialOutY);
            modGraph->addNode(pinOut);
            initialOutY += 90.0;
        }
    }

    // Check if graph is currently open in an active NodeGraphicsScene
    QGraphicsScene* openScene = nullptr;
    for (NodeBase* n : modGraph->nodes()) {
        if (n && n->scene()) {
            openScene = n->scene();
            break;
        }
    }

    // Match and update PortInputNodes
    QList<PortInputNode*> existingInNodes;
    for (NodeBase* n : modGraph->nodes()) {
        if (auto* pinIn = qobject_cast<PortInputNode*>(n)) {
            existingInNodes.append(pinIn);
        }
    }

    QSet<PortInputNode*> retainedInNodes;
    qreal inY = 50.0;
    for (const auto& p : inPins) {
        PortInputNode* targetNode = nullptr;
        if (!p.nodeId.isEmpty()) {
            for (PortInputNode* inNode : existingInNodes) {
                if (inNode->nodeId() == p.nodeId) {
                    targetNode = inNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            for (PortInputNode* inNode : existingInNodes) {
                if (!retainedInNodes.contains(inNode) && inNode->portName().compare(p.name, Qt::CaseInsensitive) == 0) {
                    targetNode = inNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            targetNode = new PortInputNode();
            targetNode->setPos(40.0, inY);
            modGraph->addNode(targetNode);
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->addNode(targetNode);
                } else {
                    openScene->addItem(targetNode);
                }
            }
        } else {
            targetNode->setPos(targetNode->pos().x(), inY);
        }

        targetNode->setPortName(p.name);
        targetNode->setPortDataType(p.dt);
        retainedInNodes.insert(targetNode);
        inY += 90.0;
    }

    // Remove obsolete input port nodes
    for (PortInputNode* inNode : existingInNodes) {
        if (!retainedInNodes.contains(inNode)) {
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->removeNode(inNode);
                } else {
                    openScene->removeItem(inNode);
                }
            }
            modGraph->removeNode(inNode);
            delete inNode;
        }
    }

    // Match and update PortOutputNodes
    QList<PortOutputNode*> existingOutNodes;
    for (NodeBase* n : modGraph->nodes()) {
        if (auto* pinOut = qobject_cast<PortOutputNode*>(n)) {
            existingOutNodes.append(pinOut);
        }
    }

    QSet<PortOutputNode*> retainedOutNodes;
    qreal outY = 50.0;
    for (const auto& p : outPins) {
        PortOutputNode* targetNode = nullptr;
        if (!p.nodeId.isEmpty()) {
            for (PortOutputNode* outNode : existingOutNodes) {
                if (outNode->nodeId() == p.nodeId) {
                    targetNode = outNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            for (PortOutputNode* outNode : existingOutNodes) {
                if (!retainedOutNodes.contains(outNode) && outNode->portName().compare(p.name, Qt::CaseInsensitive) == 0) {
                    targetNode = outNode;
                    break;
                }
            }
        }
        if (!targetNode) {
            targetNode = new PortOutputNode();
            targetNode->setPos(500.0, outY);
            modGraph->addNode(targetNode);
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->addNode(targetNode);
                } else {
                    openScene->addItem(targetNode);
                }
            }
        } else {
            targetNode->setPos(targetNode->pos().x(), outY);
        }

        targetNode->setPortName(p.name);
        targetNode->setPortDataType(p.dt);
        retainedOutNodes.insert(targetNode);
        outY += 90.0;
    }

    // Remove obsolete output port nodes
    for (PortOutputNode* outNode : existingOutNodes) {
        if (!retainedOutNodes.contains(outNode)) {
            if (openScene) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(openScene)) {
                    ngs->removeNode(outNode);
                } else {
                    openScene->removeItem(outNode);
                }
            }
            modGraph->removeNode(outNode);
            delete outNode;
        }
    }

    // Sync definition from graph (sorts vertically, updates pin lists, serializes internal graph, emits pinsChanged)
    m_definition->syncFromGraph(modGraph);
    emit m_definition->moduleChanged();

    return true;
}
