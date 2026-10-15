#include "stdafx.h"
#include "DataTypeManageable.h"
#include "../../nodes/NodeBase.h"
#include "../../nodes/NodePin.h"
#include "../../utils/Logger.h"

DataTypeManageable::DataTypeManageable(NodeBase* node)
    : m_node(node)
    , m_dataType(DataType::Boolean)
{
    if (!m_node) {
        LOG_ERROR(LogCategory::Nodes, "DataTypeManageable created with null node");
    }
}

QString DataTypeManageable::getDataTypeString() const
{
    return dataTypeToString(m_dataType);
}

void DataTypeManageable::setDataType(DataType dataType)
{
    if (m_dataType != dataType) {
        DataType oldDataType = m_dataType;
        m_dataType = dataType;
        
        LOG_DEBUG_F(LogCategory::Nodes, "Data type changed from %s to %s", 
                    dataTypeToString(oldDataType).toLocal8Bit().constData(),
                    dataTypeToString(dataType).toLocal8Bit().constData());
        
        updateAllPinsDataType(dataType);
        updateNodeTitle();
        updateDataTypeProperty();
        
        // Notify the owning node about the data type change
        if (m_node) {
            m_node->setProperty("dataType", static_cast<int>(dataType));
        }
        
        // Call the callback if it's set
        if (m_dataTypeChangeCallback) {
            m_dataTypeChangeCallback(dataType);
        }
    }
}

void DataTypeManageable::updatePinDataType(DataType newDataType)
{
    if (!m_node) return;
    
    // Update all input pins
    for (NodePin* pin : m_node->inputPins()) {
        pin->setDataType(newDataType);
    }
    
    // Update all output pins
    for (NodePin* pin : m_node->outputPins()) {
        pin->setDataType(newDataType);
    }
}

void DataTypeManageable::addInputPin(const QString& name, DataType dataType)
{
    if (m_node) {
        m_node->addInputPin(name, dataType);
    }
}

void DataTypeManageable::addOutputPin(const QString& name, DataType dataType)
{
    if (m_node) {
        m_node->addOutputPin(name, dataType);
    }
}

void DataTypeManageable::updateDataTypeProperty()
{
    if (m_node) {
        m_node->setProperty("dataType", static_cast<int>(m_dataType));
    }
}

void DataTypeManageable::onDataTypePropertyChanged()
{
    if (!m_node) return;
    
    QVariant dataTypeVariant = m_node->property("dataType");
    if (dataTypeVariant.isValid()) {
        int dataTypeInt = dataTypeVariant.toInt();
        DataType newDataType = static_cast<DataType>(dataTypeInt);
        
        if (newDataType != m_dataType) {
            setDataType(newDataType);
        }
    }
}

QString DataTypeManageable::dataTypeToString(DataType dataType) const
{
    switch (dataType) {
        case DataType::Boolean: return "Boolean";
        case DataType::Integer: return "Integer";
        case DataType::Float: return "Float";
        case DataType::String: return "String";
        case DataType::Complex: return "Complex";
        default: return "Unknown";
    }
}

DataType DataTypeManageable::stringToDataType(const QString& str) const
{
    if (str == "Boolean") return DataType::Boolean;
    if (str == "Integer") return DataType::Integer;
    if (str == "Float") return DataType::Float;
    if (str == "String") return DataType::String;
    if (str == "Complex") return DataType::Complex;
    return DataType::Boolean; // Default fallback
}

QStringList DataTypeManageable::getAvailableDataTypes() const
{
    return QStringList() << "Boolean" << "Integer" << "Float" << "String" << "Complex";
}

void DataTypeManageable::updateAllPinsDataType(DataType newDataType)
{
    updatePinDataType(newDataType);
}

void DataTypeManageable::updateNodeTitle()
{
    if (!m_node) return;
    
    QString baseTitle = m_node->nodeType();
    QString dataTypeStr = dataTypeToString(m_dataType);
    
    // Update title to include data type for clarity
    QString newTitle = QString("%1 (%2)").arg(baseTitle).arg(dataTypeStr);
    m_node->setTitle(newTitle);
}





