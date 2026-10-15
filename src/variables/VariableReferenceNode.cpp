#include "stdafx.h"
#include "VariableReferenceNode.h"
#include "VariableDefinition.h"
#include "VariableManager.h"
#include "../nodes/NodePin.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtCore/QDebug>

VariableReferenceNode::VariableReferenceNode(QGraphicsItem* parent)
    : NodeBase("VariableRef", parent)
    , m_definition(nullptr)
{
    setTitle("Variable Reference");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
}

VariableReferenceNode::VariableReferenceNode(VariableDefinition* definition, QGraphicsItem* parent)
    : NodeBase("VariableRef", parent)
    , m_definition(definition)
{
    setTitle("Variable Reference");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
    
    if (m_definition) {
        loadFromDefinition();
        connect(m_definition, &VariableDefinition::variableChanged, this, &VariableReferenceNode::onVariableChanged);
        connect(m_definition, &VariableDefinition::valueChanged, this, &VariableReferenceNode::onValueChanged);
    }
}

VariableReferenceNode::~VariableReferenceNode()
{
}

void VariableReferenceNode::setDefinition(VariableDefinition* definition)
{
    if (m_definition == definition) {
        return;
    }
    
    if (m_definition) {
        disconnect(m_definition, &VariableDefinition::variableChanged, this, &VariableReferenceNode::onVariableChanged);
        disconnect(m_definition, &VariableDefinition::valueChanged, this, &VariableReferenceNode::onValueChanged);
    }
    
    m_definition = definition;
    
    if (m_definition) {
        loadFromDefinition();
        connect(m_definition, &VariableDefinition::variableChanged, this, &VariableReferenceNode::onVariableChanged);
        connect(m_definition, &VariableDefinition::valueChanged, this, &VariableReferenceNode::onValueChanged);
    }
}

void VariableReferenceNode::setupNode()
{
    // Call parent setup
    NodeBase::setupNode();
    
    // Variable reference-specific setup
    updateNodeAppearance();
}

void VariableReferenceNode::processInputs()
{
    // Reference nodes don't process inputs, they just output the variable value
}

void VariableReferenceNode::updateOutputs()
{
    if (!m_definition) {
        return;
    }
    
    // Output the current variable value
    QVariant currentValue = m_definition->currentValue();
    setProperty("outputValue", currentValue);
    
    qDebug() << "Variable reference" << m_definition->name() << "output:" << currentValue;
}

bool VariableReferenceNode::validateConnections() const
{
    // Call parent validation
    if (!NodeBase::validateConnections()) {
        return false;
    }
    
    // Additional variable reference-specific validation
    if (!m_definition) {
        return false;
    }
    
    return true;
}

void VariableReferenceNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Ensure this node is selected when right-clicking
    if (!isSelected()) {
        setSelected(true);
    }
    
    // Create context menu
    QMenu contextMenu;
    
    // Add variable reference-specific actions
    QAction* changeVariableAction = contextMenu.addAction("Change Variable");
    
    contextMenu.addSeparator();
    
    // Add standard node actions
    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    QAction* deleteAction = contextMenu.addAction("Delete");
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");
    
    // Connect variable reference-specific actions
    connect(changeVariableAction, &QAction::triggered, this, [this]() {
        changeVariable();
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

void VariableReferenceNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    // Call parent paint method first
    NodeBase::paint(painter, option, widget);
    
    // Draw variable reference indicator in the top-right corner
    const auto& theme = ThemeManager::instance()->currentTheme();
    QRectF rect = boundingRect();
    QRectF indicatorRect(rect.width() - 20, 5, 15, 15);
    
    // Set indicator color based on theme data type colors
    QColor indicatorColor;
    DataType dataType = m_definition ? m_definition->dataType() : DataType::Float;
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

void VariableReferenceNode::onVariableChanged()
{
    // Reload from definition when it changes
    loadFromDefinition();
    update();
}

void VariableReferenceNode::onValueChanged(const QVariant& newValue)
{
    // Update node properties when variable value changes
    setProperty("outputValue", newValue);
    update();
}

void VariableReferenceNode::loadFromDefinition()
{
    if (!m_definition) {
        return;
    }
    
    // Set node title to variable name
    setTitle(m_definition->name() + " Ref");
    
    // Clear existing pins
    qDeleteAll(m_inputPins);
    qDeleteAll(m_outputPins);
    m_inputPins.clear();
    m_outputPins.clear();
    
    // Reference nodes only have output pins
    addOutputPin("Output", m_definition->dataType());
    
    // Update node size and layout
    updateNodeSize();
    layoutPins();
    
    qDebug() << "Loaded variable reference:" << m_definition->name();
}

void VariableReferenceNode::updatePinDataType()
{
    if (!m_definition) {
        return;
    }
    
    // Update all pins to match the variable's data type
    for (NodePin* pin : m_outputPins) {
        pin->setDataType(m_definition->dataType());
    }
}

void VariableReferenceNode::updateNodeAppearance()
{
    if (!m_definition) {
        return;
    }
    
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
}

QString VariableReferenceNode::getDataTypeString(DataType dataType) const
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

void VariableReferenceNode::changeVariable()
{
    // TODO: Implement variable selection dialog
    qDebug() << "Change variable requested";
}






