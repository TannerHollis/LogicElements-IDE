#include "stdafx.h"
#include "ModuleDefinitionDialog.h"
#include "ModuleDefinition.h"
#include "../variables/VariableDefinition.h"

#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QPushButton>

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

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(12);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(makeGeneralTab(), "General && I/O Ports");
    m_tabs->addTab(makeParametersTab(), "Parameters");
    mainLayout->addWidget(m_tabs);

    QHBoxLayout* dlgBtnLayout = new QHBoxLayout();
    dlgBtnLayout->addStretch();
    QPushButton* cancelBtn = new QPushButton("Cancel", this);
    QPushButton* okBtn = new QPushButton("OK", this);
    okBtn->setDefault(true);
    okBtn->setProperty("primary", true);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &ModuleDefinitionDialog::onAccept);

    dlgBtnLayout->addWidget(cancelBtn);
    dlgBtnLayout->addWidget(okBtn);
    mainLayout->addLayout(dlgBtnLayout);
}

QGroupBox* ModuleDefinitionDialog::makeInfoGroup()
{
    QGroupBox* infoGroup = new QGroupBox("Module Information");
    QFormLayout* infoLayout = new QFormLayout(infoGroup);
    infoLayout->setSpacing(8);
    infoLayout->setContentsMargins(10, 12, 10, 10);

    m_idEdit = new QLineEdit(infoGroup);
    m_idEdit->setReadOnly(true);

    m_nameEdit = new QLineEdit(infoGroup);
    m_descriptionEdit = new QTextEdit(infoGroup);
    m_descriptionEdit->setMaximumHeight(55);

    infoLayout->addRow("Module ID:", m_idEdit);
    infoLayout->addRow("Module Name:", m_nameEdit);
    infoLayout->addRow("Description:", m_descriptionEdit);
    return infoGroup;
}

QWidget* ModuleDefinitionDialog::makeGeneralTab()
{
    QWidget* generalTab = new QWidget();
    QVBoxLayout* generalTabLayout = new QVBoxLayout(generalTab);
    generalTabLayout->setContentsMargins(10, 10, 10, 10);
    generalTabLayout->setSpacing(12);
    generalTabLayout->addWidget(makeInfoGroup());

    QHBoxLayout* portsLayout = new QHBoxLayout();
    portsLayout->setSpacing(10);
    portsLayout->addWidget(makePinGroup("Boundary Inputs", "Input Name", "in", m_inputsTable));
    portsLayout->addWidget(makePinGroup("Boundary Outputs", "Output Name", "out", m_outputsTable));
    generalTabLayout->addLayout(portsLayout);
    return generalTab;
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
        addPinRow(m_inputsTable, pin.name, pin.dataType, pin.connectedToInternalNodeId);
    }

    // Load outputs
    m_outputsTable->setRowCount(0);
    for (const auto& pin : m_definition->outputPins()) {
        addPinRow(m_outputsTable, pin.name, pin.dataType, pin.connectedToInternalNodeId);
    }

    // Load parameters
    m_paramsTable->setRowCount(0);
    for (VariableDefinition* param : m_definition->parameters()) {
        if (param) {
            addParameterRow(param->name(), param->dataType(), param->defaultValue().toString(), param->description(), param->variableId());
        }
    }
}

// The tables of pins and parameters are in ModuleDefinitionDialog_Ports.cpp.

void ModuleDefinitionDialog::onAccept()
{
    if (validateAndSave()) {
        accept();
    }
}

// Note: validateAndSave is implemented in ModuleDefinitionDialog_Validation.cpp.

