#pragma once

#include "../../circuit/DataType.h"
#include <QtCore/QString>
#include <QtCore/QVariant>

class NodeBase;

/**
 * @brief Trait class for nodes that can edit their value
 * 
 * This trait encapsulates value editing functionality for constant nodes
 * and other nodes that need to store and edit values. Provides a common
 * interface for value management across different node types.
 */
class ValueEditable
{
public:
    explicit ValueEditable(NodeBase* node);
    virtual ~ValueEditable() = default;
    
    // Value management
    QVariant getValue() const { return m_value; }
    void setValue(const QVariant& value);
    QString getValueString() const;
    void setValueString(const QString& valueStr);
    
    // Value editing
    bool canEditValue() const { return m_canEdit; }
    void setCanEdit(bool canEdit) { m_canEdit = canEdit; }
    
    // Data type aware value conversion
    QVariant convertValueToDataType(const QVariant& value, DataType dataType) const;
    QString formatValueForDisplay(const QVariant& value, DataType dataType) const;
    
    // Property management
    void updateValueProperty();
    void onValuePropertyChanged();
    
    // Validation
    bool isValidValue(const QVariant& value, DataType dataType) const;
    QString getValidationError(const QVariant& value, DataType dataType) const;
    
    // Signals (to be connected by the owning node)
    void valueChanged(const QVariant& newValue);
    
private:
    NodeBase* m_node;
    QVariant m_value;
    bool m_canEdit;
    
    QVariant parseValueFromString(const QString& str, DataType dataType) const;
    QString formatValueToString(const QVariant& value, DataType dataType) const;
};





