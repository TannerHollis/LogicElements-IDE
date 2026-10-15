#include "stdafx.h"
#include "ModuleEditChoiceDialog.h"
#include "ModuleDefinition.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QGroupBox>

ModuleEditChoiceDialog::ModuleEditChoiceDialog(ModuleDefinition* module, int instanceCount, QWidget* parent)
    : QDialog(parent)
    , m_module(module)
    , m_instanceCount(instanceCount)
    , m_editAllRadio(nullptr)
    , m_breakLinkRadio(nullptr)
    , m_newModuleNameEdit(nullptr)
    , m_nameLabel(nullptr)
{
    setupUI();
}

ModuleEditChoiceDialog::~ModuleEditChoiceDialog()
{
}

void ModuleEditChoiceDialog::setupUI()
{
    setWindowTitle(QString("Edit Module: %1").arg(m_module ? m_module->moduleName() : "Module"));
    setModal(true);
    resize(520, 320);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    // Header explanation
    QLabel* headerLabel = new QLabel(
        QString("<b>This module has %1 linked instances</b> in your project.<br>"
                "Choose how you want to apply your changes:").arg(m_instanceCount),
        this);
    headerLabel->setStyleSheet("font-size: 13px; color: #E0E0E0;");
    headerLabel->setWordWrap(true);
    mainLayout->addWidget(headerLabel);

    // Options Group Box
    QGroupBox* optionsGroup = new QGroupBox("Editing Scope", this);
    QVBoxLayout* optionsLayout = new QVBoxLayout(optionsGroup);
    optionsLayout->setSpacing(12);

    // Option 1: Edit All Linked
    m_editAllRadio = new QRadioButton(
        QString("Edit All Linked Instances (Recommended)\n"
                "Modifies the shared definition. All %1 instances across the project will update automatically.").arg(m_instanceCount),
        optionsGroup);
    m_editAllRadio->setChecked(true);
    m_editAllRadio->setStyleSheet("font-weight: bold; color: #FFFFFF;");
    optionsLayout->addWidget(m_editAllRadio);

    // Option 2: Break Link & Fork
    m_breakLinkRadio = new QRadioButton(
        "Break Link & Edit This Instance Only\n"
        "Creates an independent copy of this module for this instance only. Other instances remain unchanged.",
        optionsGroup);
    m_breakLinkRadio->setStyleSheet("font-weight: bold; color: #FFFFFF;");
    optionsLayout->addWidget(m_breakLinkRadio);

    // Name field for fork
    QHBoxLayout* nameLayout = new QHBoxLayout();
    m_nameLabel = new QLabel("New Module Name:", optionsGroup);
    m_nameLabel->setEnabled(false);
    m_nameLabel->setStyleSheet("margin-left: 24px; color: #CCCCCC;");
    nameLayout->addWidget(m_nameLabel);

    QString defaultForkName = (m_module ? m_module->moduleName() : "Module") + " (Copy)";
    m_newModuleNameEdit = new QLineEdit(defaultForkName, optionsGroup);
    m_newModuleNameEdit->setEnabled(false);
    m_newModuleNameEdit->setStyleSheet("QLineEdit:disabled { background-color: #2D2D30; color: #777777; }");
    nameLayout->addWidget(m_newModuleNameEdit);

    optionsLayout->addLayout(nameLayout);
    mainLayout->addWidget(optionsGroup);

    connect(m_editAllRadio, &QRadioButton::toggled, this, &ModuleEditChoiceDialog::onSelectionChanged);
    connect(m_breakLinkRadio, &QRadioButton::toggled, this, &ModuleEditChoiceDialog::onSelectionChanged);

    // Buttons
    QHBoxLayout* btnLayout = new QHBoxLayout();
    btnLayout->addStretch();

    QPushButton* cancelBtn = new QPushButton("Cancel", this);
    QPushButton* proceedBtn = new QPushButton("Proceed to Editor", this);
    proceedBtn->setDefault(true);
    proceedBtn->setStyleSheet("background-color: #007ACC; color: #FFFFFF; font-weight: bold; padding: 6px 16px;");

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(proceedBtn, &QPushButton::clicked, this, &QDialog::accept);

    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(proceedBtn);
    mainLayout->addLayout(btnLayout);
}

void ModuleEditChoiceDialog::onSelectionChanged()
{
    bool isFork = m_breakLinkRadio->isChecked();
    m_nameLabel->setEnabled(isFork);
    m_newModuleNameEdit->setEnabled(isFork);
    if (isFork) {
        m_newModuleNameEdit->setFocus();
        m_newModuleNameEdit->selectAll();
    }
}

ModuleEditChoiceDialog::Choice ModuleEditChoiceDialog::choice() const
{
    return m_breakLinkRadio->isChecked() ? Choice::BreakLinkAndFork : Choice::EditAllLinked;
}

QString ModuleEditChoiceDialog::newModuleName() const
{
    QString n = m_newModuleNameEdit->text().trimmed();
    if (n.isEmpty() && m_module) {
        return m_module->moduleName() + " (Copy)";
    }
    return n;
}
