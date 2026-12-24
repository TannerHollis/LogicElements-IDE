#include "stdafx.h"
#include "CustomNodeEditorDialog.h"
#include "../styles/ThemeColors.h"
#include "le_opcode_defs.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>

CustomNodeEditorDialog::CustomNodeEditorDialog(const CustomNodeDefinition& def, QWidget* parent)
    : QDialog(parent)
    , m_definition(def)
    , m_selectedColor(def.color.isValid() ? def.color : CustomNodeDefinition().color)
{
    setWindowTitle(def.typeId.isEmpty() ? "Board Designer: New Custom Node" : QString("Edit Custom Node - %1").arg(def.displayName));
    resize(700, 600);
    setupUI();
    loadFromDefinition();
}

void CustomNodeEditorDialog::setupUI()
{
    QVBoxLayout* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(10);

    QTabWidget* tabs = new QTabWidget(this);

    // =========================================================================
    // Tab 1: General & Appearance
    // =========================================================================
    QWidget* genTab = new QWidget(tabs);
    QVBoxLayout* genLayout = new QVBoxLayout(genTab);
    QFormLayout* form = new QFormLayout();
    form->setSpacing(8);

    m_typeIdEdit = new QLineEdit(genTab);
    m_typeIdEdit->setPlaceholderText("e.g. StepperDriver, Thermocouple, PWM_Out");
    form->addRow("Unique Type ID*:", m_typeIdEdit);

    m_displayNameEdit = new QLineEdit(genTab);
    m_displayNameEdit->setPlaceholderText("e.g. Stepper Driver");
    form->addRow("Display Name*:", m_displayNameEdit);

    m_categoryEdit = new QLineEdit(genTab);
    m_categoryEdit->setPlaceholderText("e.g. Board Peripherals, Motion, Sensors");
    form->addRow("Palette Category*:", m_categoryEdit);

    m_colorBtn = new QPushButton("Pick Color...", genTab);
    m_colorBtn->setStyleSheet(QString("background-color: %1; color: %2; font-weight: bold;").arg(m_selectedColor.name(), ThemeColors::inkOn(m_selectedColor).name()));
    connect(m_colorBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onChooseColor);
    form->addRow("Accent Color:", m_colorBtn);

    m_descriptionEdit = new QTextEdit(genTab);
    m_descriptionEdit->setMaximumHeight(80);
    m_descriptionEdit->setPlaceholderText("Description of node functionality and hardware peripherals used...");
    form->addRow("Description:", m_descriptionEdit);

    genLayout->addLayout(form);

    // Execution / Hardware Bindings Box
    QGroupBox* execBox = new QGroupBox("Hardware Execution && BSP Bindings", genTab);
    QFormLayout* execLayout = new QFormLayout(execBox);

    m_opcodeSpin = new QSpinBox(execBox);
    m_opcodeSpin->setRange(0, 255);
    m_opcodeSpin->setValue(LE_OP_EXT_CALL);
    m_opcodeSpin->setDisplayIntegerBase(16);
    m_opcodeSpin->setPrefix("0x");
    execLayout->addRow("Custom Opcode:", m_opcodeSpin);

    m_fnIdSpin = new QSpinBox(execBox);
    m_fnIdSpin->setRange(0, 127);
    m_fnIdSpin->setValue(0);
    execLayout->addRow("Function / Peripheral ID:", m_fnIdSpin);

    m_cFuncEdit = new QLineEdit(execBox);
    m_cFuncEdit->setPlaceholderText("e.g. bsp_stepper_step");
    execLayout->addRow("C Runtime Function:", m_cFuncEdit);

    m_cHeaderEdit = new QLineEdit(execBox);
    m_cHeaderEdit->setPlaceholderText("e.g. <bsp_stepper.h>");
    execLayout->addRow("C Include Header:", m_cHeaderEdit);

    genLayout->addWidget(execBox);
    genLayout->addStretch();
    tabs->addTab(genTab, "General && Hardware");

    // =========================================================================
    // Tab 2: Input & Output Pins
    // =========================================================================
    QWidget* pinsTab = new QWidget(tabs);
    QVBoxLayout* pinsLayout = new QVBoxLayout(pinsTab);

    // Inputs Group
    QGroupBox* inGroup = new QGroupBox("Input Pins", pinsTab);
    QVBoxLayout* inLayout = new QVBoxLayout(inGroup);
    m_inputsTable = new QTableWidget(inGroup);
    m_inputsTable->setColumnCount(3);
    m_inputsTable->setHorizontalHeaderLabels(QStringList() << "Pin Name" << "Data Type" << "Default Value");
    m_inputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    inLayout->addWidget(m_inputsTable);

    QHBoxLayout* inBtnRow = new QHBoxLayout();
    QPushButton* addInBtn = new QPushButton("+ Add Input Pin", inGroup);
    QPushButton* remInBtn = new QPushButton("- Remove Input Pin", inGroup);
    connect(addInBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onAddInputPin);
    connect(remInBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onRemoveInputPin);
    inBtnRow->addWidget(addInBtn);
    inBtnRow->addWidget(remInBtn);
    inBtnRow->addStretch();
    inLayout->addLayout(inBtnRow);
    pinsLayout->addWidget(inGroup);

    // Outputs Group
    QGroupBox* outGroup = new QGroupBox("Output Pins", pinsTab);
    QVBoxLayout* outLayout = new QVBoxLayout(outGroup);
    m_outputsTable = new QTableWidget(outGroup);
    m_outputsTable->setColumnCount(2);
    m_outputsTable->setHorizontalHeaderLabels(QStringList() << "Pin Name" << "Data Type");
    m_outputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_outputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    outLayout->addWidget(m_outputsTable);

    QHBoxLayout* outBtnRow = new QHBoxLayout();
    QPushButton* addOutBtn = new QPushButton("+ Add Output Pin", outGroup);
    QPushButton* remOutBtn = new QPushButton("- Remove Output Pin", outGroup);
    connect(addOutBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onAddOutputPin);
    connect(remOutBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onRemoveOutputPin);
    outBtnRow->addWidget(addOutBtn);
    outBtnRow->addWidget(remOutBtn);
    outBtnRow->addStretch();
    outLayout->addLayout(outBtnRow);
    pinsLayout->addWidget(outGroup);

    tabs->addTab(pinsTab, "Pins");

    // =========================================================================
    // Tab 3: Configurable Properties
    // =========================================================================
    QWidget* propsTab = new QWidget(tabs);
    QVBoxLayout* propsLayout = new QVBoxLayout(propsTab);
    QLabel* propsNote = new QLabel("Properties shown in the Inspector when this custom node is selected:", propsTab);
    propsNote->setProperty("role", "muted");
    propsLayout->addWidget(propsNote);

    m_propertiesTable = new QTableWidget(propsTab);
    m_propertiesTable->setColumnCount(4);
    m_propertiesTable->setHorizontalHeaderLabels(QStringList() << "Property Key" << "Label" << "Type" << "Default / Options");
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    propsLayout->addWidget(m_propertiesTable);

    QHBoxLayout* propBtnRow = new QHBoxLayout();
    QPushButton* addPropBtn = new QPushButton("+ Add Property", propsTab);
    QPushButton* remPropBtn = new QPushButton("- Remove Property", propsTab);
    connect(addPropBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onAddProperty);
    connect(remPropBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onRemoveProperty);
    propBtnRow->addWidget(addPropBtn);
    propBtnRow->addWidget(remPropBtn);
    propBtnRow->addStretch();
    propsLayout->addLayout(propBtnRow);

    tabs->addTab(propsTab, "Properties");

    rootLayout->addWidget(tabs);

    // Bottom Action Row: Import / Export JSON & Dialog Buttons
    QHBoxLayout* btmRow = new QHBoxLayout();
    QPushButton* importBtn = new QPushButton("Import JSON...", this);
    QPushButton* exportBtn = new QPushButton("Export JSON...", this);
    connect(importBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onImportJson);
    connect(exportBtn, &QPushButton::clicked, this, &CustomNodeEditorDialog::onExportJson);
    btmRow->addWidget(importBtn);
    btmRow->addWidget(exportBtn);
    btmRow->addStretch();

    QDialogButtonBox* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(btnBox, &QDialogButtonBox::accepted, this, &CustomNodeEditorDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    btmRow->addWidget(btnBox);
    rootLayout->addLayout(btmRow);
}

void CustomNodeEditorDialog::loadFromDefinition()
{
    m_typeIdEdit->setText(m_definition.typeId);
    m_displayNameEdit->setText(m_definition.displayName);
    m_categoryEdit->setText(m_definition.category);
    m_descriptionEdit->setPlainText(m_definition.description);
    if (m_definition.color.isValid()) {
        m_selectedColor = m_definition.color;
        m_colorBtn->setStyleSheet(QString("background-color: %1; color: %2; font-weight: bold;").arg(m_selectedColor.name(), ThemeColors::inkOn(m_selectedColor).name()));
    }
    m_opcodeSpin->setValue(m_definition.customOpcode);
    m_fnIdSpin->setValue(m_definition.functionId & 0x7F); // older definitions counted from 128
    m_cFuncEdit->setText(m_definition.cFunction);
    m_cHeaderEdit->setText(m_definition.cHeader);

    // Load Inputs
    m_inputsTable->setRowCount(0);
    for (const auto& inPin : m_definition.inputs) {
        int r = m_inputsTable->rowCount();
        m_inputsTable->insertRow(r);
        m_inputsTable->setItem(r, 0, new QTableWidgetItem(inPin.name));
        QComboBox* dtCombo = new QComboBox();
        dtCombo->addItems(QStringList() << "Boolean" << "Float" << "Integer" << "Signal" << "Complex");
        dtCombo->setCurrentText(dataTypeToString(inPin.dataType));
        m_inputsTable->setCellWidget(r, 1, dtCombo);
        m_inputsTable->setItem(r, 2, new QTableWidgetItem(inPin.defaultValue.toString()));
    }

    // Load Outputs
    m_outputsTable->setRowCount(0);
    for (const auto& outPin : m_definition.outputs) {
        int r = m_outputsTable->rowCount();
        m_outputsTable->insertRow(r);
        m_outputsTable->setItem(r, 0, new QTableWidgetItem(outPin.name));
        QComboBox* dtCombo = new QComboBox();
        dtCombo->addItems(QStringList() << "Boolean" << "Float" << "Integer" << "Signal" << "Complex");
        dtCombo->setCurrentText(dataTypeToString(outPin.dataType));
        m_outputsTable->setCellWidget(r, 1, dtCombo);
    }

    // Load Properties
    m_propertiesTable->setRowCount(0);
    for (const auto& prop : m_definition.properties) {
        int r = m_propertiesTable->rowCount();
        m_propertiesTable->insertRow(r);
        m_propertiesTable->setItem(r, 0, new QTableWidgetItem(prop.key));
        m_propertiesTable->setItem(r, 1, new QTableWidgetItem(prop.label));
        QComboBox* typeCombo = new QComboBox();
        typeCombo->addItems(QStringList() << "string" << "int" << "float" << "bool" << "enum");
        typeCombo->setCurrentText(prop.type);
        m_propertiesTable->setCellWidget(r, 2, typeCombo);

        QString optVal = prop.defaultValue.toString();
        if (prop.type == "enum" && !prop.enumOptions.isEmpty()) {
            optVal = prop.enumOptions.join(", ");
        }
        m_propertiesTable->setItem(r, 3, new QTableWidgetItem(optVal));
    }
}

void CustomNodeEditorDialog::saveToDefinition()
{
    m_definition.typeId = m_typeIdEdit->text().trimmed();
    m_definition.displayName = m_displayNameEdit->text().trimmed();
    m_definition.category = m_categoryEdit->text().trimmed();
    m_definition.description = m_descriptionEdit->toPlainText().trimmed();
    m_definition.color = m_selectedColor;
    m_definition.customOpcode = static_cast<quint8>(m_opcodeSpin->value());
    m_definition.functionId = static_cast<quint8>(m_fnIdSpin->value());
    m_definition.cFunction = m_cFuncEdit->text().trimmed();
    m_definition.cHeader = m_cHeaderEdit->text().trimmed();

    // Inputs
    m_definition.inputs.clear();
    for (int r = 0; r < m_inputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_inputsTable->item(r, 0);
        if (!nameItem || nameItem->text().trimmed().isEmpty()) continue;
        QComboBox* dtCombo = qobject_cast<QComboBox*>(m_inputsTable->cellWidget(r, 1));
        QTableWidgetItem* valItem = m_inputsTable->item(r, 2);

        DataType dt = DataType::Boolean;
        if (dtCombo) {
            QString s = dtCombo->currentText();
            if (s == "Float") dt = DataType::Float;
            else if (s == "Integer") dt = DataType::Integer;
            else if (s == "Signal") dt = DataType::Signal;
            else if (s == "Complex") dt = DataType::Complex;
        }

        CustomPinDef pin;
        pin.name = nameItem->text().trimmed();
        pin.direction = PinType::Input;
        pin.dataType = dt;
        if (valItem && !valItem->text().isEmpty()) {
            pin.defaultValue = valItem->text().trimmed();
        }
        m_definition.inputs.append(pin);
    }

    // Outputs
    m_definition.outputs.clear();
    for (int r = 0; r < m_outputsTable->rowCount(); ++r) {
        QTableWidgetItem* nameItem = m_outputsTable->item(r, 0);
        if (!nameItem || nameItem->text().trimmed().isEmpty()) continue;
        QComboBox* dtCombo = qobject_cast<QComboBox*>(m_outputsTable->cellWidget(r, 1));

        DataType dt = DataType::Boolean;
        if (dtCombo) {
            QString s = dtCombo->currentText();
            if (s == "Float") dt = DataType::Float;
            else if (s == "Integer") dt = DataType::Integer;
            else if (s == "Signal") dt = DataType::Signal;
            else if (s == "Complex") dt = DataType::Complex;
        }

        CustomPinDef pin;
        pin.name = nameItem->text().trimmed();
        pin.direction = PinType::Output;
        pin.dataType = dt;
        m_definition.outputs.append(pin);
    }

    // Properties
    m_definition.properties.clear();
    for (int r = 0; r < m_propertiesTable->rowCount(); ++r) {
        QTableWidgetItem* keyItem = m_propertiesTable->item(r, 0);
        if (!keyItem || keyItem->text().trimmed().isEmpty()) continue;
        QTableWidgetItem* labelItem = m_propertiesTable->item(r, 1);
        QComboBox* typeCombo = qobject_cast<QComboBox*>(m_propertiesTable->cellWidget(r, 2));
        QTableWidgetItem* valItem = m_propertiesTable->item(r, 3);

        CustomPropertyDef prop;
        prop.key = keyItem->text().trimmed();
        prop.label = labelItem ? labelItem->text().trimmed() : prop.key;
        prop.type = typeCombo ? typeCombo->currentText() : "string";

        if (prop.type == "enum" && valItem) {
            prop.enumOptions = valItem->text().split(',', Qt::SkipEmptyParts);
            for (QString& opt : prop.enumOptions) opt = opt.trimmed();
            if (!prop.enumOptions.isEmpty()) prop.defaultValue = prop.enumOptions.first();
        } else if (valItem) {
            prop.defaultValue = valItem->text().trimmed();
        }
        m_definition.properties.append(prop);
    }
}

void CustomNodeEditorDialog::accept()
{
    saveToDefinition();
    if (!m_definition.isValid()) {
        QMessageBox::warning(this, "Validation Error", m_definition.validationErrors().join("\n"));
        return;
    }
    QDialog::accept();
}

void CustomNodeEditorDialog::onAddInputPin()
{
    int r = m_inputsTable->rowCount();
    m_inputsTable->insertRow(r);
    m_inputsTable->setItem(r, 0, new QTableWidgetItem(QString("In%1").arg(r)));
    QComboBox* dtCombo = new QComboBox();
    dtCombo->addItems(QStringList() << "Boolean" << "Float" << "Integer" << "Signal" << "Complex");
    m_inputsTable->setCellWidget(r, 1, dtCombo);
    m_inputsTable->setItem(r, 2, new QTableWidgetItem(""));
}

void CustomNodeEditorDialog::onRemoveInputPin()
{
    int r = m_inputsTable->currentRow();
    if (r >= 0) m_inputsTable->removeRow(r);
}

void CustomNodeEditorDialog::onAddOutputPin()
{
    int r = m_outputsTable->rowCount();
    m_outputsTable->insertRow(r);
    m_outputsTable->setItem(r, 0, new QTableWidgetItem(QString("Out%1").arg(r)));
    QComboBox* dtCombo = new QComboBox();
    dtCombo->addItems(QStringList() << "Boolean" << "Float" << "Integer" << "Signal" << "Complex");
    m_outputsTable->setCellWidget(r, 1, dtCombo);
}

void CustomNodeEditorDialog::onRemoveOutputPin()
{
    int r = m_outputsTable->currentRow();
    if (r >= 0) m_outputsTable->removeRow(r);
}

void CustomNodeEditorDialog::onAddProperty()
{
    int r = m_propertiesTable->rowCount();
    m_propertiesTable->insertRow(r);
    m_propertiesTable->setItem(r, 0, new QTableWidgetItem(QString("prop_%1").arg(r)));
    m_propertiesTable->setItem(r, 1, new QTableWidgetItem(QString("Property %1").arg(r)));
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItems(QStringList() << "string" << "int" << "float" << "bool" << "enum");
    m_propertiesTable->setCellWidget(r, 2, typeCombo);
    m_propertiesTable->setItem(r, 3, new QTableWidgetItem(""));
}

void CustomNodeEditorDialog::onRemoveProperty()
{
    int r = m_propertiesTable->currentRow();
    if (r >= 0) m_propertiesTable->removeRow(r);
}

void CustomNodeEditorDialog::onChooseColor()
{
    QColor c = QColorDialog::getColor(m_selectedColor, this, "Select Node Accent Color");
    if (c.isValid()) {
        m_selectedColor = c;
        m_colorBtn->setStyleSheet(QString("background-color: %1; color: %2; font-weight: bold;").arg(m_selectedColor.name(), ThemeColors::inkOn(m_selectedColor).name()));
    }
}

void CustomNodeEditorDialog::onImportJson()
{
    QString file = QFileDialog::getOpenFileName(this, "Import Custom Node Definition", "", "Node JSON (*.json)");
    if (!file.isEmpty()) {
        bool ok = false;
        CustomNodeDefinition d = CustomNodeDefinition::loadFromFile(file, &ok);
        if (ok && d.isValid()) {
            m_definition = d;
            loadFromDefinition();
        } else {
            QMessageBox::warning(this, "Import Failed", "Failed to parse valid custom node definition from JSON.");
        }
    }
}

void CustomNodeEditorDialog::onExportJson()
{
    saveToDefinition();
    if (!m_definition.isValid()) {
        QMessageBox::warning(this, "Validation Error", m_definition.validationErrors().join("\n"));
        return;
    }
    QString file = QFileDialog::getSaveFileName(this, "Export Custom Node Definition", QString("%1.json").arg(m_definition.typeId), "Node JSON (*.json)");
    if (!file.isEmpty()) {
        if (m_definition.saveToFile(file)) {
            QMessageBox::information(this, "Export Complete", QString("Exported node definition to:\n%1").arg(file));
        }
    }
}
