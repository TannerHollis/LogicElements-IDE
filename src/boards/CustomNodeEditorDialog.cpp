#include "stdafx.h"
#include "CustomNodeEditorDialog.h"
#include "../styles/ThemeColors.h"
#include "../widgets/Messages.h"
#include "../widgets/Tables.h"
#include "le_opcode_defs.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QFileDialog>
#include <functional>
#include <utility>

namespace {

QComboBox* makeCombo(const QStringList& choices, const QString& current)
{
    auto* combo = new QComboBox();
    combo->addItems(choices);
    combo->setCurrentText(current);
    return combo;
}

/** Adds a row for a pin, and gives its number */
int addPinRow(QTableWidget* table, const QString& name, DataType type)
{
    const int row = table->rowCount();
    table->insertRow(row);
    table->setItem(row, 0, new QTableWidgetItem(name));
    auto* types = new QComboBox();
    for (const auto& [text, value] : {std::pair("Boolean", DataType::Boolean), std::pair("Float", DataType::Float), std::pair("Integer", DataType::Integer),
                                      std::pair("Signal", DataType::Signal), std::pair("Complex", DataType::Complex)}) {
        types->addItem(text, static_cast<int>(value));
    }
    types->setCurrentIndex(qMax(0, types->findData(static_cast<int>(type))));
    table->setCellWidget(row, 1, types);
    return row;
}

void addInputRow(QTableWidget* table, const QString& name, DataType type, const QString& defaultValue)
{
    table->setItem(addPinRow(table, name, type), 2, new QTableWidgetItem(defaultValue));
}

void addPropertyRow(QTableWidget* table, const QString& key, const QString& label, const QString& type, const QString& value)
{
    const int row = table->rowCount();
    table->insertRow(row);
    table->setItem(row, 0, new QTableWidgetItem(key));
    table->setItem(row, 1, new QTableWidgetItem(label));
    table->setCellWidget(row, 2, makeCombo({"string", "int", "float", "bool", "enum"}, type));
    table->setItem(row, 3, new QTableWidgetItem(value));
}

QString cellText(const QTableWidget* table, int row, int column)
{
    const QTableWidgetItem* item = table->item(row, column);
    return item ? item->text().trimmed() : QString();
}

/** What a cell with choices says, or nothing if it isn't one */
QString choice(const QTableWidget* table, int row, int column)
{
    const auto* combo = qobject_cast<QComboBox*>(table->cellWidget(row, column));
    return combo ? combo->currentText() : QString();
}

DataType pinType(const QTableWidget* table, int row)
{
    const auto* combo = qobject_cast<QComboBox*>(table->cellWidget(row, 1));
    return combo ? static_cast<DataType>(combo->currentData().toInt()) : DataType::Boolean;
}

/** The pins of a table, without the rows that have no name */
QList<CustomPinDef> pinsIn(const QTableWidget* table, PinType direction)
{
    QList<CustomPinDef> pins;
    for (int row = 0; row < table->rowCount(); ++row) {
        CustomPinDef pin;
        pin.name = cellText(table, row, 0);
        if (pin.name.isEmpty()) continue;
        pin.direction = direction;
        pin.dataType = pinType(table, row);
        const QTableWidgetItem* value = table->item(row, 2); // outputs don't have this column
        if (value && !value->text().isEmpty()) pin.defaultValue = value->text().trimmed();
        pins.append(pin);
    }
    return pins;
}

QList<CustomPropertyDef> propertiesIn(const QTableWidget* table)
{
    QList<CustomPropertyDef> properties;
    for (int row = 0; row < table->rowCount(); ++row) {
        CustomPropertyDef prop;
        prop.key = cellText(table, row, 0);
        if (prop.key.isEmpty()) continue;
        prop.label = cellText(table, row, 1);
        prop.type = choice(table, row, 2);
        const QString value = cellText(table, row, 3);
        if (prop.type == "enum") {
            prop.enumOptions = value.split(',', Qt::SkipEmptyParts);
            for (QString& opt : prop.enumOptions) opt = opt.trimmed();
            if (!prop.enumOptions.isEmpty()) prop.defaultValue = prop.enumOptions.first();
        } else {
            prop.defaultValue = value;
        }
        properties.append(prop);
    }
    return properties;
}

/** Puts a table into the layout, with a button below it that adds a row and one that removes the current row */
void addTableWithButtons(QVBoxLayout* layout, QTableWidget* table, const QString& what, std::function<void()> addRow)
{
    layout->addWidget(table);
    auto* add = new QPushButton("+ Add " + what);
    auto* remove = new QPushButton("- Remove " + what);
    QObject::connect(add, &QPushButton::clicked, table, std::move(addRow));
    QObject::connect(remove, &QPushButton::clicked, table, [table] { removeCurrentRow(table); });
    auto* buttons = new QHBoxLayout();
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addStretch();
    layout->addLayout(buttons);
}

} // namespace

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
    tabs->addTab(makeGeneralTab(), "General && Hardware");
    tabs->addTab(makePinsTab(), "Pins");
    tabs->addTab(makePropertiesTab(), "Properties");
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

QWidget* CustomNodeEditorDialog::makeGeneralTab()
{
    QWidget* genTab = new QWidget();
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

    genLayout->addWidget(makeExecutionGroup());
    genLayout->addStretch();
    return genTab;
}

QGroupBox* CustomNodeEditorDialog::makeExecutionGroup()
{
    QGroupBox* execBox = new QGroupBox("Hardware Execution && BSP Bindings");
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
    return execBox;
}

QWidget* CustomNodeEditorDialog::makePinsTab()
{
    QWidget* pinsTab = new QWidget();
    QVBoxLayout* pinsLayout = new QVBoxLayout(pinsTab);

    QGroupBox* inGroup = new QGroupBox("Input Pins", pinsTab);
    m_inputsTable = makeTable({{"Pin Name"}, {"Data Type", QHeaderView::ResizeToContents}, {"Default Value", QHeaderView::ResizeToContents}}, inGroup);
    addTableWithButtons(new QVBoxLayout(inGroup), m_inputsTable, "Input Pin", [table = m_inputsTable] {
        addInputRow(table, QString("In%1").arg(table->rowCount()), DataType::Boolean, "");
    });
    pinsLayout->addWidget(inGroup);

    QGroupBox* outGroup = new QGroupBox("Output Pins", pinsTab);
    m_outputsTable = makeTable({{"Pin Name"}, {"Data Type", QHeaderView::ResizeToContents}}, outGroup);
    addTableWithButtons(new QVBoxLayout(outGroup), m_outputsTable, "Output Pin", [table = m_outputsTable] {
        addPinRow(table, QString("Out%1").arg(table->rowCount()), DataType::Boolean);
    });
    pinsLayout->addWidget(outGroup);
    return pinsTab;
}

QWidget* CustomNodeEditorDialog::makePropertiesTab()
{
    QWidget* propsTab = new QWidget();
    QVBoxLayout* propsLayout = new QVBoxLayout(propsTab);
    QLabel* propsNote = new QLabel("Properties shown in the Inspector when this custom node is selected:", propsTab);
    propsNote->setProperty("role", "muted");
    propsLayout->addWidget(propsNote);

    m_propertiesTable = makeTable({{"Property Key", QHeaderView::ResizeToContents}, {"Label"}, {"Type", QHeaderView::ResizeToContents}, {"Default / Options"}}, propsTab);
    addTableWithButtons(propsLayout, m_propertiesTable, "Property", [table = m_propertiesTable] {
        const int number = table->rowCount();
        addPropertyRow(table, QString("prop_%1").arg(number), QString("Property %1").arg(number), "string", "");
    });
    return propsTab;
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

    m_inputsTable->setRowCount(0);
    for (const auto& pin : m_definition.inputs) addInputRow(m_inputsTable, pin.name, pin.dataType, pin.defaultValue.toString());

    m_outputsTable->setRowCount(0);
    for (const auto& pin : m_definition.outputs) addPinRow(m_outputsTable, pin.name, pin.dataType);

    m_propertiesTable->setRowCount(0);
    for (const auto& prop : m_definition.properties) {
        const bool hasOptions = prop.type == "enum" && !prop.enumOptions.isEmpty();
        addPropertyRow(m_propertiesTable, prop.key, prop.label, prop.type, hasOptions ? prop.enumOptions.join(", ") : prop.defaultValue.toString());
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

    m_definition.inputs = pinsIn(m_inputsTable, PinType::Input);
    m_definition.outputs = pinsIn(m_outputsTable, PinType::Output);
    m_definition.properties = propertiesIn(m_propertiesTable);
}

void CustomNodeEditorDialog::accept()
{
    saveToDefinition();
    if (!m_definition.isValid()) {
        Messages::warn(this, "Validation Error", m_definition.validationErrors().join("\n"));
        return;
    }
    QDialog::accept();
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
            Messages::warn(this, "Import Failed", "Failed to parse valid custom node definition from JSON.");
        }
    }
}

void CustomNodeEditorDialog::onExportJson()
{
    saveToDefinition();
    if (!m_definition.isValid()) {
        Messages::warn(this, "Validation Error", m_definition.validationErrors().join("\n"));
        return;
    }
    QString file = QFileDialog::getSaveFileName(this, "Export Custom Node Definition", QString("%1.json").arg(m_definition.typeId), "Node JSON (*.json)");
    if (!file.isEmpty()) {
        if (m_definition.saveToFile(file)) {
            Messages::inform(this, "Export Complete", QString("Exported node definition to:\n%1").arg(file));
        }
    }
}
