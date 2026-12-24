#pragma once

#include "../circuit/DataType.h"
#include <QtCore/QDateTime>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>

enum class VariableScope
{
    Project,          // Global project scope (public / visible everywhere)
    Circuit,          // Per-circuit sheet scope (visible in that circuit sheet and child modules)
    Module,           // Module internal scope
    ModuleParameter   // Module custom parameter (configurable per instance on ModuleNode)
};

inline QString variableScopeToString(VariableScope scope)
{
    switch (scope) {
        case VariableScope::Project:         return "Project";
        case VariableScope::Circuit:         return "Circuit";
        case VariableScope::Module:          return "Module";
        case VariableScope::ModuleParameter: return "ModuleParameter";
        default:                             return "Unknown";
    }
}

class VariableDefinition : public QObject
{
    Q_OBJECT

public:
    explicit VariableDefinition(QObject* parent = nullptr);
    explicit VariableDefinition(const QString& variableId, const QString& name, QObject* parent = nullptr);
    ~VariableDefinition();

    // Variable identification
    QString variableId() const { return m_variableId; }
    void setVariableId(const QString& id) { m_variableId = id; }
    
    QString name() const { return m_name; }
    void setName(const QString& name) { m_name = name; }
    
    QString description() const { return m_description; }
    void setDescription(const QString& description) { m_description = description; }

    // Scoping
    VariableScope scope() const { return m_scope; }
    void setScope(VariableScope scope) { m_scope = scope; }

    QString scopeTarget() const { return m_scopeTarget; }
    void setScopeTarget(const QString& target) { m_scopeTarget = target; }

    bool isParameter() const { return m_isParameter || m_scope == VariableScope::ModuleParameter; }
    void setIsParameter(bool param) { m_isParameter = param; if (param && m_scope != VariableScope::ModuleParameter) m_scope = VariableScope::ModuleParameter; }
    
    // Data type and value
    DataType dataType() const { return m_dataType; }
    void setDataType(DataType dataType) { m_dataType = dataType; }
    
    QVariant defaultValue() const { return m_defaultValue; }
    void setDefaultValue(const QVariant& value) { m_defaultValue = value; }
    
    QVariant currentValue() const { return m_currentValue; }
    void setCurrentValue(const QVariant& value) { m_currentValue = value; }
    
    // Formula / Expression and Evaluated Value helpers
    QString expression() const { return m_defaultValue.toString(); }
    void setExpression(const QString& expr) { m_defaultValue = expr; }
    QVariant evaluatedValue() const { return m_currentValue; }
    void setEvaluatedValue(const QVariant& value) { m_currentValue = value; }
    
    // Metadata
    QDateTime created() const { return m_created; }
    void setCreated(const QDateTime& created) { m_created = created; }
    
    QDateTime modified() const { return m_modified; }
    void setModified(const QDateTime& modified) { m_modified = modified; }
    
    QString version() const { return m_version; }
    void setVersion(const QString& version) { m_version = version; }
    
    // Serialization
    QJsonObject toJson() const;
    static VariableDefinition* fromJson(const QJsonObject& json, QObject* parent = nullptr);
    
    // Validation
    bool isValid() const;
    QStringList validationErrors() const;

signals:
    void variableChanged();
    void valueChanged(const QVariant& newValue);

private:
    void updateModified();

    QString m_variableId;
    QString m_name;
    QString m_description;
    QString m_version;
    
    VariableScope m_scope = VariableScope::Project;
    QString m_scopeTarget;
    bool m_isParameter = false;

    DataType m_dataType;
    QVariant m_defaultValue;
    QVariant m_currentValue;
    
    QDateTime m_created;
    QDateTime m_modified;
};






