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

// Note: Boundary port and parameter row operations (add, delete, move, reorder)
// are implemented in ModuleDefinitionDialog_Ports.cpp.

void ModuleDefinitionDialog::onAccept()
{
    if (validateAndSave()) {
        accept();
    }
}

// Note: validateAndSave is implemented in ModuleDefinitionDialog_Validation.cpp.

