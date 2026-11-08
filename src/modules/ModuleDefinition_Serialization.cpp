#include "stdafx.h"
#include "ModuleDefinition.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QUuid>
#include <QtCore/QDateTime>

// =============================================================================
// ModuleDefinition Serialization, Cloning, and Schema Validation
// =============================================================================

ModuleDefinition* ModuleDefinition::clone(const QString& newName) const
{
    ModuleDefinition* copy = new ModuleDefinition();
    copy->m_moduleId = QUuid::createUuid().toString();
    copy->m_moduleName = newName.isEmpty() ? m_moduleName + " (Copy)" : newName;
    copy->m_description = m_description;
    copy->m_version = m_version;
    copy->m_internalGraph = m_internalGraph;
    copy->m_inputPins = m_inputPins;
    copy->m_outputPins = m_outputPins;

    // Clone custom parameters
    for (VariableDefinition* p : parameters()) {
        if (p) {
            copy->addParameter(p->name(), p->dataType(), p->defaultValue(), p->description());
        }
    }

    // Clone internal module variables and calculations
    for (VariableDefinition* v : moduleVariables()) {
        if (v) {
            copy->addModuleVariable(v->name(), v->dataType(), v->defaultValue(), v->description(), v->expression());
        }
    }

    return copy;
}

QJsonObject ModuleDefinition::toJson() const
{
    QJsonObject json;
    
    // Basic properties
    json["moduleId"] = m_moduleId;
    json["moduleName"] = m_moduleName;
    json["description"] = m_description;
    json["version"] = m_version;
    json["created"] = m_created.toString(Qt::ISODate);
    json["modified"] = m_modified.toString(Qt::ISODate);
    
    // Internal graph
    json["internalGraph"] = m_internalGraph;
    
    // Custom Module Parameters
    QJsonArray paramsArray;
    for (VariableDefinition* p : parameters()) {
        if (p) {
            paramsArray.append(p->toJson());
        }
    }
    json["parameters"] = paramsArray;

    // Module Internal Variables and Calculations
    QJsonArray varsArray;
    for (VariableDefinition* v : moduleVariables()) {
        if (v) {
            varsArray.append(v->toJson());
        }
    }
    json["variables"] = varsArray;

    // Input pins
    QJsonArray inputPinsArray;
    for (const ModulePin& pin : m_inputPins) {
        QJsonObject pinObject;
        pinObject["name"] = pin.name;
        pinObject["dataType"] = static_cast<int>(pin.dataType);
        pinObject["connectedToInternalNodeId"] = pin.connectedToInternalNodeId;
        pinObject["connectedToInternalPinName"] = pin.connectedToInternalPinName;
        inputPinsArray.append(pinObject);
    }
    json["inputPins"] = inputPinsArray;
    
    // Output pins
    QJsonArray outputPinsArray;
    for (const ModulePin& pin : m_outputPins) {
        QJsonObject pinObject;
        pinObject["name"] = pin.name;
        pinObject["dataType"] = static_cast<int>(pin.dataType);
        pinObject["connectedToInternalNodeId"] = pin.connectedToInternalNodeId;
        pinObject["connectedToInternalPinName"] = pin.connectedToInternalPinName;
        outputPinsArray.append(pinObject);
    }
    json["outputPins"] = outputPinsArray;
    
    return json;
}

ModuleDefinition* ModuleDefinition::fromJson(const QJsonObject& json, QObject* parent)
{
    if (json.isEmpty()) {
        return nullptr;
    }
    
    ModuleDefinition* module = new ModuleDefinition(parent);
    
    // Basic properties
    module->m_moduleId = json["moduleId"].toString();
    module->m_moduleName = json["moduleName"].toString();
    module->m_description = json["description"].toString();
    module->m_version = json["version"].toString();
    
    // Dates
    module->m_created = QDateTime::fromString(json["created"].toString(), Qt::ISODate);
    module->m_modified = QDateTime::fromString(json["modified"].toString(), Qt::ISODate);
    
    // Internal graph
    module->m_internalGraph = json["internalGraph"].toObject();

    // Custom Module Parameters
    if (json.contains("parameters")) {
        QJsonArray paramsArray = json["parameters"].toArray();
        for (const QJsonValue& value : paramsArray) {
            VariableDefinition* param = VariableDefinition::fromJson(value.toObject(), module);
            if (param) {
                param->setScope(VariableScope::ModuleParameter);
                param->setScopeTarget(module->m_moduleId);
                param->setIsParameter(true);
                if (VariableManager::instance()) {
                    VariableManager::instance()->registerVariable(param);
                }
            }
        }
    }

    // Module Internal Variables and Calculations
    if (json.contains("variables")) {
        QJsonArray varsArray = json["variables"].toArray();
        for (const QJsonValue& value : varsArray) {
            VariableDefinition* var = VariableDefinition::fromJson(value.toObject(), module);
            if (var) {
                var->setScope(VariableScope::Module);
                var->setScopeTarget(module->m_moduleId);
                var->setIsParameter(false);
                if (VariableManager::instance()) {
                    VariableManager::instance()->registerVariable(var);
                }
            }
        }
    }
    
    // Input pins
    QJsonArray inputPinsArray = json["inputPins"].toArray();
    module->m_inputPins.clear();
    for (const QJsonValue& value : inputPinsArray) {
        QJsonObject pinObject = value.toObject();
        ModulePin pin;
        pin.name = pinObject["name"].toString();
        pin.dataType = static_cast<DataType>(pinObject["dataType"].toInt());
        pin.connectedToInternalNodeId = pinObject["connectedToInternalNodeId"].toString();
        pin.connectedToInternalPinName = pinObject["connectedToInternalPinName"].toString();
        module->m_inputPins.append(pin);
    }
    
    // Output pins
    QJsonArray outputPinsArray = json["outputPins"].toArray();
    module->m_outputPins.clear();
    for (const QJsonValue& value : outputPinsArray) {
        QJsonObject pinObject = value.toObject();
        ModulePin pin;
        pin.name = pinObject["name"].toString();
        pin.dataType = static_cast<DataType>(pinObject["dataType"].toInt());
        pin.connectedToInternalNodeId = pinObject["connectedToInternalNodeId"].toString();
        pin.connectedToInternalPinName = pinObject["connectedToInternalPinName"].toString();
        module->m_outputPins.append(pin);
    }
    
    return module;
}

bool ModuleDefinition::isValid() const
{
    return !m_moduleId.isEmpty() && 
           !m_moduleName.isEmpty();
}

QStringList ModuleDefinition::validationErrors() const
{
    QStringList errors;
    
    if (m_moduleId.isEmpty()) {
        errors.append("Module ID is empty");
    }
    
    if (m_moduleName.isEmpty()) {
        errors.append("Module name is empty");
    }
    
    // Check for duplicate pin names
    QStringList pinNames;
    for (const ModulePin& pin : m_inputPins) {
        if (pinNames.contains(pin.name)) {
            errors.append(QString("Duplicate input pin name: %1").arg(pin.name));
        }
        pinNames.append(pin.name);
    }
    
    pinNames.clear();
    for (const ModulePin& pin : m_outputPins) {
        if (pinNames.contains(pin.name)) {
            errors.append(QString("Duplicate output pin name: %1").arg(pin.name));
        }
        pinNames.append(pin.name);
    }
    
    return errors;
}
