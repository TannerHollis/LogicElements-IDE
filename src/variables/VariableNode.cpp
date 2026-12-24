#include "stdafx.h"
#include "VariableNode.h"
#include "VariableDefinition.h"
#include "VariableManager.h"
#include "../nodes/NodePin.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QDebug>

VariableNode::VariableNode(QGraphicsItem* parent)
    : NodeBase("Variable", parent)
    , m_definition(nullptr)
    , m_isDefinitionNode(true)
{
    setTitle("Variable");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
}

VariableNode::VariableNode(VariableDefinition* definition, QGraphicsItem* parent)
    : NodeBase("Variable", parent)
    , m_definition(definition)
    , m_isDefinitionNode(true)
{
    setTitle("Variable");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
    
    if (m_definition) {
        loadFromDefinition();
        connect(m_definition, &VariableDefinition::variableChanged, this, &VariableNode::onVariableChanged);
        connect(m_definition, &VariableDefinition::valueChanged, this, &VariableNode::onValueChanged);
    }
}

VariableNode::~VariableNode()
{
}

void VariableNode::setDefinition(VariableDefinition* definition)
{
    if (m_definition == definition) {
        return;
    }
    
    if (m_definition) {
        disconnect(m_definition, &VariableDefinition::variableChanged, this, &VariableNode::onVariableChanged);
        disconnect(m_definition, &VariableDefinition::valueChanged, this, &VariableNode::onValueChanged);
    }
    
    m_definition = definition;
    
    if (m_definition) {
        loadFromDefinition();
        connect(m_definition, &VariableDefinition::variableChanged, this, &VariableNode::onVariableChanged);
        connect(m_definition, &VariableDefinition::valueChanged, this, &VariableNode::onValueChanged);
    }
}

DataType VariableNode::getVariableDataType() const
{
    return m_definition ? m_definition->dataType() : DataType::Float;
}

void VariableNode::setVariableDataType(DataType dataType)
{
    if (m_definition) {
        m_definition->setDataType(dataType);
        updatePinDataType();
        update();
    }
}

void VariableNode::setupNode()
{
    // Call parent setup
    NodeBase::setupNode();
    
    // Variable-specific setup
    updateNodeAppearance();
    
    // If no definition exists, create one
    if (!m_definition) {
        createNewVariable();
    }
}

void VariableNode::processInputs()
{
    if (!m_definition) {
        return;
    }
    
    // Get input value from the input pin
    NodePin* inputPin = getInputPin("Input");
    if (inputPin && inputPin->isConnected()) {
        // TODO: Get actual value from connected input
        // For now, just update the variable value
        QVariant inputValue = getProperty("inputValue");
        if (inputValue.isValid()) {
            m_definition->setCurrentValue(inputValue);
            if (VariableManager* known = variables()) known->setVariableValue(m_definition->variableId(), inputValue);
        }
    }
}

void VariableNode::updateOutputs()
{
    if (!m_definition) {
        return;
    }
    
    // Output the current variable value
    QVariant currentValue = m_definition->currentValue();
    setProperty("outputValue", currentValue);
    
    qDebug() << "Variable" << m_definition->name() << "output:" << currentValue;
}

bool VariableNode::validateConnections() const
{
    // Call parent validation
    if (!NodeBase::validateConnections()) {
        return false;
    }
    
    // Additional variable-specific validation
    if (!m_definition) {
        return false;
    }
    
    return true;
}

void VariableNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Ensure this node is selected when right-clicking
    if (!isSelected()) {
        setSelected(true);
    }
    
    // Create context menu
    QMenu contextMenu;
    
    // Add variable-specific actions
    QAction* renameAction = contextMenu.addAction("Rename Variable");
    QAction* setValueAction = contextMenu.addAction("Set Value");
    
    // Add data type submenu
    QMenu* dataTypeMenu = contextMenu.addMenu("Data Type");
    
    // Add data type actions
    QAction* booleanAction = dataTypeMenu->addAction("Boolean");
    QAction* integerAction = dataTypeMenu->addAction("Integer");
    QAction* floatAction = dataTypeMenu->addAction("Float");
    QAction* stringAction = dataTypeMenu->addAction("String");
    QAction* signalAction = dataTypeMenu->addAction("Signal");
    QAction* complexAction = dataTypeMenu->addAction("Complex");
    
    // Mark current data type as checked
    DataType currentDataType = getVariableDataType();
    switch (currentDataType) {
        case DataType::Boolean: booleanAction->setChecked(true); break;
        case DataType::Integer: integerAction->setChecked(true); break;
        case DataType::Float: floatAction->setChecked(true); break;
        case DataType::String: stringAction->setChecked(true); break;
        case DataType::Signal: signalAction->setChecked(true); break;
        case DataType::Complex: complexAction->setChecked(true); break;
    }
    
    contextMenu.addSeparator();
    
    // Add standard node actions
    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    QAction* deleteAction = contextMenu.addAction("Delete");
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");
    
    // Connect variable-specific actions
    connect(renameAction, &QAction::triggered, this, [this]() {
        renameVariable();
    });
    
    connect(setValueAction, &QAction::triggered, this, [this]() {
        setVariableValue();
    });
    
    // Connect data type actions
    connect(booleanAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::Boolean);
    });
    
    connect(integerAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::Integer);
    });
    
    connect(floatAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::Float);
    });
    
    connect(stringAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::String);
    });
    
    connect(signalAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::Signal);
    });

    connect(complexAction, &QAction::triggered, this, [this]() {
        setVariableDataType(DataType::Complex);
    });
    
    // Connect standard actions
    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(cutAction, &QAction::triggered, this, &NodeBase::cutRequested);
    connect(deleteAction, &QAction::triggered, this, &NodeBase::deleteRequested);
    connect(propertiesAction, &QAction::triggered, this, &NodeBase::propertiesRequested);
    
    // Show context menu
    contextMenu.exec(event->screenPos());
    
    event->accept();
}

void VariableNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    // Call parent paint method first
    NodeBase::paint(painter, option, widget);
    
    // Draw variable indicator in the top-right corner
    const auto& theme = ThemeManager::instance()->currentTheme();
    QRectF rect = boundingRect();
    QRectF indicatorRect(rect.width() - 20, 5, 15, 15);
    
    // Set indicator color based on theme data type colors
    QColor indicatorColor;
    DataType dataType = getVariableDataType();
    switch (dataType) {
        case DataType::Boolean: indicatorColor = theme.pinBool; break;
        case DataType::Integer: indicatorColor = theme.pinInt; break;
        case DataType::Float: indicatorColor = theme.pinFloat; break;
        case DataType::Complex: indicatorColor = theme.pinComplex; break;
        default: indicatorColor = theme.primaryAccent; break;
    }
    
    // Draw indicator circle
    painter->setPen(QPen(theme.borderColor, 1));
    painter->setBrush(QBrush(indicatorColor));
    painter->drawEllipse(indicatorRect);
    
    // Draw data type letter
    painter->setPen(QPen(QColor(255, 255, 255), 1));
    painter->setFont(QFont("Arial", 8, QFont::Bold));
    QString dataTypeLetter;
    switch (dataType) {
        case DataType::Boolean: dataTypeLetter = "B"; break;
        case DataType::Integer: dataTypeLetter = "I"; break;
        case DataType::Float: dataTypeLetter = "F"; break;
        case DataType::String: dataTypeLetter = "S"; break;
        case DataType::Signal: dataTypeLetter = "S"; break;
        case DataType::Complex: dataTypeLetter = "C"; break;
        default: dataTypeLetter = "?"; break;
    }
    painter->drawText(indicatorRect, Qt::AlignCenter, dataTypeLetter);
}

void VariableNode::onVariableChanged()
{
    // Reload from definition when it changes
    loadFromDefinition();
    update();
}

void VariableNode::onValueChanged(const QVariant& newValue)
{
    // Update node properties when variable value changes
    setProperty("outputValue", newValue);
    update();
}

void VariableNode::loadFromDefinition()
{
    if (!m_definition) {
        return;
    }
    
    // Set node title to variable name
    setTitle(m_definition->name());
    
    // Clear existing pins
    qDeleteAll(m_inputPins);
    qDeleteAll(m_outputPins);
    m_inputPins.clear();
    m_outputPins.clear();
    
    // Create pins based on whether this is a definition node or reference node
    if (m_isDefinitionNode) {
        // Definition node: has both input and output pins
        addInputPin("Input", m_definition->dataType());
        addOutputPin("Output", m_definition->dataType());
    } else {
        // Reference node: only has output pin
        addOutputPin("Output", m_definition->dataType());
    }
    
    // Update node size and layout
    updateNodeSize();
    layoutPins();
    
    qDebug() << "Loaded variable definition:" << m_definition->name();
}

void VariableNode::updatePinDataType()
{
    if (!m_definition) {
        return;
    }
    
    // Update all pins to match the variable's data type
    for (NodePin* pin : m_inputPins) {
        pin->setDataType(m_definition->dataType());
    }
    for (NodePin* pin : m_outputPins) {
        pin->setDataType(m_definition->dataType());
    }
}

void VariableNode::updateNodeAppearance()
{
    if (!m_definition) {
        return;
    }
    
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
}

QString VariableNode::getDataTypeString(DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean: return "Boolean";
        case DataType::Integer: return "Integer";
        case DataType::Float: return "Float";
        case DataType::String: return "String";
        case DataType::Signal: return "Signal";
        case DataType::Complex: return "Complex";
        default: return "Unknown";
    }
}

void VariableNode::createNewVariable()
{
    VariableManager* known = variables();
    if (!known) return;

    // Create a new variable definition
    QString name = "Variable" + QString::number(known->getAllVariables().size() + 1);
    
    VariableDefinition* newVariable = new VariableDefinition();
    newVariable->setName(name);
    newVariable->setDataType(DataType::Float);
    newVariable->setDefaultValue(0.0);
    newVariable->setCurrentValue(0.0);
    
    // Register with manager
    known->registerVariable(newVariable);
    
    // Set as this node's definition
    setDefinition(newVariable);
}

void VariableNode::renameVariable()
{
    if (!m_definition) {
        return;
    }
    
    QString currentName = m_definition->name();
    QString newName = QInputDialog::getText(nullptr, "Rename Variable", "Enter new variable name:", QLineEdit::Normal, currentName);
    
    if (!newName.isEmpty() && newName != currentName) {
        const VariableManager* known = variables();
        if (!known || known->isVariableNameAvailable(newName, m_definition->variableId())) {
            m_definition->setName(newName);
            setTitle(newName);
            update();
        } else {
            QMessageBox::warning(nullptr, "Invalid Name", "A variable with this name already exists.");
        }
    }
}

void VariableNode::setVariableValue()
{
    if (!m_definition) {
        return;
    }
    
    QVariant currentValue = m_definition->currentValue();
    QString valueText = currentValue.toString();
    
    QString newValueText = QInputDialog::getText(nullptr, "Set Variable Value", 
        QString("Enter value for %1:").arg(m_definition->name()), QLineEdit::Normal, valueText);
    
    if (!newValueText.isEmpty() && newValueText != valueText) {
        QVariant newValue = QVariant(newValueText);
        m_definition->setCurrentValue(newValue);
        if (VariableManager* known = variables()) known->setVariableValue(m_definition->variableId(), newValue);
    }
}
