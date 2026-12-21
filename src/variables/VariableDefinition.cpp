#include "stdafx.h"
#include "VariableDefinition.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonArray>
#include <QtCore/QUuid>
#include <QtCore/QDebug>

VariableDefinition::VariableDefinition(QObject* parent)
    : QObject(parent)
    , m_variableId(QUuid::createUuid().toString())
    , m_name("NewVariable")
    , m_description("")
    , m_version("1.0")
    , m_dataType(DataType::Float)
    , m_defaultValue(0.0)
    , m_currentValue(0.0)
    , m_created(QDateTime::currentDateTime())
    , m_modified(QDateTime::currentDateTime())
{
}

VariableDefinition::VariableDefinition(const QString& variableId, const QString& name, QObject* parent)
    : QObject(parent)
    , m_variableId(variableId)
    , m_name(name)
    , m_description("")
    , m_version("1.0")
    , m_dataType(DataType::Float)
    , m_defaultValue(0.0)
    , m_currentValue(0.0)
    , m_created(QDateTime::currentDateTime())
    , m_modified(QDateTime::currentDateTime())
{
}

VariableDefinition::~VariableDefinition()
{
}

QJsonObject VariableDefinition::toJson() const
{
    QJsonObject json;
    
    // Basic properties
    json["variableId"] = m_variableId;
    json["name"] = m_name;
    json["description"] = m_description;
    json["version"] = m_version;
    json["created"] = m_created.toString(Qt::ISODate);
    json["modified"] = m_modified.toString(Qt::ISODate);

    // Scoping
    json["scope"] = variableScopeToString(m_scope);
    json["scope_int"] = static_cast<int>(m_scope);
    json["scopeTarget"] = m_scopeTarget;
    json["scope_target"] = m_scopeTarget;
    json["isParameter"] = isParameter();
    json["is_parameter"] = isParameter();
    
    // Data type and values
    json["dataType"] = static_cast<int>(m_dataType);
    json["defaultValue"] = QJsonValue::fromVariant(m_defaultValue);
    json["currentValue"] = QJsonValue::fromVariant(m_currentValue);
    
    return json;
}

VariableDefinition* VariableDefinition::fromJson(const QJsonObject& json, QObject* parent)
{
    if (json.isEmpty()) {
        return nullptr;
    }
    
    VariableDefinition* variable = new VariableDefinition(parent);
    
    // Basic properties
    variable->m_variableId = json["variableId"].toString();
    variable->m_name = json["name"].toString();
    variable->m_description = json["description"].toString();
    variable->m_version = json["version"].toString();

    // Scoping
    if (json.contains("scope")) {
        if (json["scope"].isString()) {
            QString scStr = json["scope"].toString();
            if (scStr == "Project") variable->m_scope = VariableScope::Project;
            else if (scStr == "Circuit") variable->m_scope = VariableScope::Circuit;
            else if (scStr == "Module") variable->m_scope = VariableScope::Module;
            else if (scStr == "ModuleParameter") variable->m_scope = VariableScope::ModuleParameter;
        } else {
            variable->m_scope = static_cast<VariableScope>(json["scope"].toInt());
        }
    } else if (json.contains("scope_int")) {
        variable->m_scope = static_cast<VariableScope>(json["scope_int"].toInt());
    }

    if (json.contains("scopeTarget")) {
        variable->m_scopeTarget = json["scopeTarget"].toString();
    } else if (json.contains("scope_target")) {
        variable->m_scopeTarget = json["scope_target"].toString();
    }

    if (json.contains("isParameter")) {
        variable->m_isParameter = json["isParameter"].toBool();
    } else if (json.contains("is_parameter")) {
        variable->m_isParameter = json["is_parameter"].toBool();
    }
    if (variable->m_isParameter && variable->m_scope != VariableScope::ModuleParameter) {
        variable->m_scope = VariableScope::ModuleParameter;
    }
    
    // Dates
    variable->m_created = QDateTime::fromString(json["created"].toString(), Qt::ISODate);
    variable->m_modified = QDateTime::fromString(json["modified"].toString(), Qt::ISODate);
    
    // Data type and values
    variable->m_dataType = static_cast<DataType>(json["dataType"].toInt());
    variable->m_defaultValue = json["defaultValue"].toVariant();
    variable->m_currentValue = json["currentValue"].toVariant();
    
    return variable;
}

bool VariableDefinition::isValid() const
{
    return !m_variableId.isEmpty() && 
           !m_name.isEmpty() && 
           !m_name.contains(" ") &&
           (m_name.at(0).isLetter() || m_name.at(0) == '_'); // settings such as _51P1P
}

QStringList VariableDefinition::validationErrors() const
{
    QStringList errors;
    
    if (m_variableId.isEmpty()) {
        errors.append("Variable ID is empty");
    }
    
    if (m_name.isEmpty()) {
        errors.append("Variable name is empty");
    }
    
    if (m_name.contains(" ")) {
        errors.append("Variable name cannot contain spaces");
    }
    
    if (!m_name.isEmpty() && !m_name.at(0).isLetter() && m_name.at(0) != '_') {
        errors.append("Variable name must start with a letter or an underscore");
    }
    
    return errors;
}

void VariableDefinition::updateModified()
{
    m_modified = QDateTime::currentDateTime();
    emit variableChanged();
}






