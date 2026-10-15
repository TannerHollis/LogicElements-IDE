#include "stdafx.h"
#include "ModuleDefinition.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"
#include "../elements/PortNodes.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonArray>
#include <QtCore/QUuid>
#include <QtCore/QDebug>
#include <algorithm>

ModuleDefinition::ModuleDefinition(QObject* parent)
    : QObject(parent)
    , m_moduleId(QUuid::createUuid().toString())
    , m_moduleName("New Module")
    , m_description("")
    , m_version("1.0")
    , m_graph(nullptr)
    , m_created(QDateTime::currentDateTime())
    , m_modified(QDateTime::currentDateTime())
{
}

ModuleDefinition::ModuleDefinition(const QString& moduleId, const QString& moduleName, QObject* parent)
    : QObject(parent)
    , m_moduleId(moduleId)
    , m_moduleName(moduleName)
    , m_description("")
    , m_version("1.0")
    , m_graph(nullptr)
    , m_created(QDateTime::currentDateTime())
    , m_modified(QDateTime::currentDateTime())
{
}

ModuleDefinition::~ModuleDefinition()
{
    if (VariableManager* vm = VariableManager::instance()) {
        for (VariableDefinition* p : vm->getVariablesForScope(VariableScope::ModuleParameter, m_moduleId)) {
            vm->unregisterVariable(p->variableId());
        }
        for (VariableDefinition* m : vm->getVariablesForScope(VariableScope::Module, m_moduleId)) {
            vm->unregisterVariable(m->variableId());
        }
    }
}

void ModuleDefinition::setGraph(NodeGraph* graph)
{
    if (m_graph == graph) return;
    m_graph = graph;
    if (m_graph) {
        syncFromGraph(m_graph);
    }
}

void ModuleDefinition::syncFromGraph(NodeGraph* graph)
{
    if (!graph) return;

    struct IndexedPin {
        ModulePin pin;
        qreal y;
        qreal x;
    };
    QList<IndexedPin> inPinsList;
    QList<IndexedPin> outPinsList;

    for (NodeBase* node : graph->nodes()) {
        if (!node) continue;
        qreal ny = node->pos().y();
        qreal nx = node->pos().x();

        if (auto* pinIn = qobject_cast<PortInputNode*>(node)) {
            QString pName = pinIn->portName().trimmed();
            if (pName.isEmpty()) pName = pinIn->title();
            inPinsList.append({ ModulePin(pName, pinIn->portDataType(), pinIn->nodeId(), "out"), ny, nx });
        } else if (node->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0) {
            QString pName = node->getProperty("port_name").toString().trimmed();
            if (pName.isEmpty()) pName = node->title();
            DataType dt = static_cast<DataType>(node->getProperty("data_type", static_cast<int>(DataType::Boolean)).toInt());
            inPinsList.append({ ModulePin(pName, dt, node->nodeId(), "out"), ny, nx });
        } else if (auto* pinOut = qobject_cast<PortOutputNode*>(node)) {
            QString pName = pinOut->portName().trimmed();
            if (pName.isEmpty()) pName = pinOut->title();
            outPinsList.append({ ModulePin(pName, pinOut->portDataType(), pinOut->nodeId(), "in"), ny, nx });
        } else if (node->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0) {
            QString pName = node->getProperty("port_name").toString().trimmed();
            if (pName.isEmpty()) pName = node->title();
            DataType dt = static_cast<DataType>(node->getProperty("data_type", static_cast<int>(DataType::Boolean)).toInt());
            outPinsList.append({ ModulePin(pName, dt, node->nodeId(), "in"), ny, nx });
        }
    }

    // Sort pins strictly by verticality (y ascending; top to bottom). Tie-break by x ascending.
    auto sortByVerticality = [](const IndexedPin& a, const IndexedPin& b) {
        if (qAbs(a.y - b.y) > 0.001) {
            return a.y < b.y;
        }
        return a.x < b.x;
    };
    std::sort(inPinsList.begin(), inPinsList.end(), sortByVerticality);
    std::sort(outPinsList.begin(), outPinsList.end(), sortByVerticality);

    QList<ModulePin> newInPins;
    for (const auto& item : inPinsList) newInPins.append(item.pin);

    QList<ModulePin> newOutPins;
    for (const auto& item : outPinsList) newOutPins.append(item.pin);

    bool pinsDifferent = (newInPins.size() != m_inputPins.size()) || (newOutPins.size() != m_outputPins.size());
    if (!pinsDifferent) {
        for (int i = 0; i < newInPins.size(); ++i) {
            if (newInPins[i].name != m_inputPins[i].name || newInPins[i].dataType != m_inputPins[i].dataType) {
                pinsDifferent = true;
                break;
            }
        }
        if (!pinsDifferent) {
            for (int i = 0; i < newOutPins.size(); ++i) {
                if (newOutPins[i].name != m_outputPins[i].name || newOutPins[i].dataType != m_outputPins[i].dataType) {
                    pinsDifferent = true;
                    break;
                }
            }
        }
    }

    m_inputPins = newInPins;
    m_outputPins = newOutPins;

    // Serialize internal graph structure
    JsonSerializer serializer;
    m_internalGraph = serializer.serializeGraph(graph);

    if (pinsDifferent) {
        emit pinsChanged();
    }
    updateModified();
}

QList<VariableDefinition*> ModuleDefinition::parameters() const
{
    if (VariableManager* vm = VariableManager::instance()) {
        return vm->getVariablesForScope(VariableScope::ModuleParameter, m_moduleId);
    }
    return QList<VariableDefinition*>();
}

VariableDefinition* ModuleDefinition::addParameter(const QString& name, DataType type, const QVariant& defaultValue, const QString& description)
{
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return nullptr;

    VariableManager* vm = VariableManager::instance();
    if (!vm) return nullptr;

    // Check if parameter already exists
    VariableDefinition* existing = getParameter(trimmed);
    if (existing) {
        existing->setDataType(type);
        existing->setDefaultValue(defaultValue);
        existing->setCurrentValue(defaultValue);
        existing->setDescription(description);
        emit parametersChanged();
        updateModified();
        return existing;
    }

    QString id = QUuid::createUuid().toString();
    VariableDefinition* param = new VariableDefinition(id, trimmed, this);
    param->setScope(VariableScope::ModuleParameter);
    param->setScopeTarget(m_moduleId);
    param->setIsParameter(true);
    param->setDataType(type);
    param->setDefaultValue(defaultValue);
    param->setCurrentValue(defaultValue);
    param->setDescription(description);

    vm->registerVariable(param);
    emit parametersChanged();
    updateModified();
    return param;
}

void ModuleDefinition::removeParameter(const QString& name)
{
    VariableDefinition* p = getParameter(name);
    if (p && VariableManager::instance()) {
        VariableManager::instance()->unregisterVariable(p->variableId());
        emit parametersChanged();
        updateModified();
    }
}

bool ModuleDefinition::hasParameter(const QString& name) const
{
    return getParameter(name) != nullptr;
}

VariableDefinition* ModuleDefinition::getParameter(const QString& name) const
{
    for (VariableDefinition* p : parameters()) {
        if (p && p->name().compare(name, Qt::CaseInsensitive) == 0) {
            return p;
        }
    }
    return nullptr;
}

QList<VariableDefinition*> ModuleDefinition::moduleVariables() const
{
    if (VariableManager* vm = VariableManager::instance()) {
        return vm->getVariablesForScope(VariableScope::Module, m_moduleId);
    }
    return QList<VariableDefinition*>();
}

VariableDefinition* ModuleDefinition::addModuleVariable(const QString& name, DataType type, const QVariant& defaultValue, const QString& description, const QString& expression)
{
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return nullptr;

    VariableManager* vm = VariableManager::instance();
    if (!vm) return nullptr;

    VariableDefinition* existing = getModuleVariable(trimmed);
    if (existing) {
        existing->setDataType(type);
        existing->setDefaultValue(defaultValue);
        existing->setCurrentValue(defaultValue);
        existing->setDescription(description);
        if (!expression.isEmpty()) existing->setExpression(expression);
        emit moduleChanged();
        updateModified();
        return existing;
    }

    QString id = QUuid::createUuid().toString();
    VariableDefinition* var = new VariableDefinition(id, trimmed, this);
    var->setScope(VariableScope::Module);
    var->setScopeTarget(m_moduleId);
    var->setIsParameter(false);
    var->setDataType(type);
    var->setDefaultValue(defaultValue);
    var->setCurrentValue(defaultValue);
    var->setDescription(description);
    if (!expression.isEmpty()) var->setExpression(expression);
    vm->registerVariable(var);

    emit moduleChanged();
    updateModified();
    return var;
}

bool ModuleDefinition::hasModuleVariable(const QString& name) const
{
    return getModuleVariable(name) != nullptr;
}

VariableDefinition* ModuleDefinition::getModuleVariable(const QString& name) const
{
    for (VariableDefinition* v : moduleVariables()) {
        if (v && v->name().compare(name, Qt::CaseInsensitive) == 0) {
            return v;
        }
    }
    return nullptr;
}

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

void ModuleDefinition::updateModified()
{
    m_modified = QDateTime::currentDateTime();
    emit moduleChanged();
}
