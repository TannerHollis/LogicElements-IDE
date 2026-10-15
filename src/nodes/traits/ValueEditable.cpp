#include "stdafx.h"
#include "ValueEditable.h"
#include "../NodeBase.h"
#include "../../utils/Logger.h"

ValueEditable::ValueEditable(NodeBase* node)
    : m_node(node)
    , m_value(false) // Default to boolean false
    , m_canEdit(true)
{
    if (!m_node) {
        LOG_ERROR(LogCategory::Nodes, "ValueEditable created with null node");
    }
}

void ValueEditable::setValue(const QVariant& value)
{
    if (m_value != value) {
        QVariant oldValue = m_value;
        m_value = value;
        
        LOG_DEBUG_F(LogCategory::Nodes, "Value changed from %s to %s", 
                    oldValue.toString().toLocal8Bit().constData(),
                    value.toString().toLocal8Bit().constData());
        
        updateValueProperty();
        emit valueChanged(value);
    }
}

QString ValueEditable::getValueString() const
{
    return m_value.toString();
}

void ValueEditable::setValueString(const QString& valueStr)
{
    if (!m_node) return;
    
    // Get the current data type from the node's property
    QVariant dataTypeVariant = m_node->property("dataType");
    DataType dataType = DataType::Boolean;
    if (dataTypeVariant.isValid()) {
        dataType = static_cast<DataType>(dataTypeVariant.toInt());
    }
    
    QVariant newValue = parseValueFromString(valueStr, dataType);
    if (isValidValue(newValue, dataType)) {
        setValue(newValue);
    } else {
        LOG_WARNING_F(LogCategory::Nodes, "Invalid value: %s for data type: %d", 
                      valueStr.toLocal8Bit().constData(), static_cast<int>(dataType));
    }
}

QVariant ValueEditable::convertValueToDataType(const QVariant& value, DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean:
            return value.toBool();
        case DataType::Integer:
            return value.toInt();
        case DataType::Float:
            return value.toDouble();
        case DataType::String:
            return value.toString();
        default:
            return value;
    }
}

QString ValueEditable::formatValueForDisplay(const QVariant& value, DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean:
            return value.toBool() ? "true" : "false";
        case DataType::Integer:
            return QString::number(value.toInt());
        case DataType::Float:
            return QString::number(value.toDouble(), 'f', 2);
        case DataType::String:
            return value.toString();
        default:
            return value.toString();
    }
}

void ValueEditable::updateValueProperty()
{
    if (m_node) {
        m_node->setProperty("value", m_value);
    }
}

void ValueEditable::onValuePropertyChanged()
{
    if (!m_node) return;
    
    QVariant valueVariant = m_node->property("value");
    if (valueVariant.isValid() && valueVariant != m_value) {
        setValue(valueVariant);
    }
}

bool ValueEditable::isValidValue(const QVariant& value, DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean:
            return value.canConvert<bool>();
        case DataType::Integer:
            return value.canConvert<int>();
        case DataType::Float:
            return value.canConvert<double>();
        case DataType::String:
            return value.canConvert<QString>();
        default:
            return true;
    }
}

QString ValueEditable::getValidationError(const QVariant& value, DataType dataType) const
{
    if (isValidValue(value, dataType)) {
        return QString();
    }
    
    switch (dataType) {
        case DataType::Boolean:
            return "Value must be true or false";
        case DataType::Integer:
            return "Value must be a valid integer";
        case DataType::Float:
            return "Value must be a valid number";
        case DataType::String:
            return "Value must be a valid string";
        default:
            return "Invalid value for data type";
    }
}

QVariant ValueEditable::parseValueFromString(const QString& str, DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean:
            return str.toLower() == "true" || str == "1";
        case DataType::Integer:
            return str.toInt();
        case DataType::Float:
            return str.toDouble();
        case DataType::String:
            return str;
        default:
            return str;
    }
}

QString ValueEditable::formatValueToString(const QVariant& value, DataType dataType) const
{
    return formatValueForDisplay(value, dataType);
}





