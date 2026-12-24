#pragma once

#include "../../circuit/DataType.h"
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <functional>

class NodeBase;

/**
 * @brief Trait class for nodes that can manage their data type
 * 
 * This trait encapsulates data type switching logic and provides common
 * functionality for nodes that need to change their data type dynamically.
 * Used by composition rather than inheritance to avoid diamond inheritance issues.
 */
class DataTypeManageable
{
public:
    explicit DataTypeManageable(NodeBase* node);
    virtual ~DataTypeManageable() = default;
    
    // Data type management
    QString getDataTypeString() const;
    void setDataType(DataType dataType);
    DataType getDataType() const { return m_dataType; }
    
    // Callback for data type changes (to be implemented by owning node)
    void setDataTypeChangeCallback(std::function<void(DataType)> callback) { m_dataTypeChangeCallback = callback; }
    
    // Pin management
    void updatePinDataType(DataType newDataType);
    void addInputPin(const QString& name, DataType dataType);
    void addOutputPin(const QString& name, DataType dataType);
    
    // Property management
    void updateDataTypeProperty();
    void onDataTypePropertyChanged();
    
    // Utility methods
    QString dataTypeToString(DataType dataType) const;
    DataType stringToDataType(const QString& str) const;
    QStringList getAvailableDataTypes() const;
    
private:
    NodeBase* m_node;
    DataType m_dataType;
    std::function<void(DataType)> m_dataTypeChangeCallback;
    
    void updateAllPinsDataType(DataType newDataType);
    void updateNodeTitle();
};





