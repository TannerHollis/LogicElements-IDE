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
    , m_variables(new VariableManager(this))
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
    , m_variables(new VariableManager(this))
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
    for (const VariableDefinition* variable : parametersAndVariables()) m_variables->unregisterVariable(variable->variableId());
}

void ModuleDefinition::setModuleId(const QString& id)
{
    for (VariableDefinition* variable : parametersAndVariables()) variable->setScopeTarget(id);
    m_moduleId = id;
}

VariableManager* ModuleDefinition::variables() const
{
    return m_variables;
}

void ModuleDefinition::setVariables(VariableManager* variables)
{
    if (!variables || variables == m_variables) return;
    for (const VariableDefinition* variable : parametersAndVariables()) variables->registerVariable(m_variables->takeVariable(variable->variableId()));
    if (m_variables && m_variables->parent() == this) delete m_variables.data(); // it was only for the time without a project
    m_variables = variables;
    if (m_graph) m_graph->setVariables(variables);
}

/** In the order they were made */
QList<VariableDefinition*> ModuleDefinition::parametersAndVariables() const
{
    QList<VariableDefinition*> own = m_variables ? m_variables->getAllVariables() : QList<VariableDefinition*>();
    own.removeIf([this](const VariableDefinition* variable) {
        const bool ofModule = variable->scope() == VariableScope::ModuleParameter || variable->scope() == VariableScope::Module;
        return !ofModule || variable->scopeTarget().compare(m_moduleId, Qt::CaseInsensitive) != 0;
    });
    return own;
}

void ModuleDefinition::setGraph(NodeGraph* graph)
{
    if (m_graph == graph) return;
    m_graph = graph;
    if (m_graph) {
        m_graph->setVariables(m_variables);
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
    return m_variables ? m_variables->getVariablesForScope(VariableScope::ModuleParameter, m_moduleId) : QList<VariableDefinition*>();
}

VariableDefinition* ModuleDefinition::addParameter(const QString& name, DataType type, const QVariant& defaultValue, const QString& description)
{
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return nullptr;

    if (!m_variables) return nullptr;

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

    m_variables->registerVariable(param);
    emit parametersChanged();
    updateModified();
    return param;
}

void ModuleDefinition::removeParameter(const QString& name)
{
    VariableDefinition* p = getParameter(name);
    if (p) {
        m_variables->unregisterVariable(p->variableId());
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
    return m_variables ? m_variables->getVariablesForScope(VariableScope::Module, m_moduleId) : QList<VariableDefinition*>();
}

VariableDefinition* ModuleDefinition::addModuleVariable(const QString& name, DataType type, const QVariant& defaultValue, const QString& description, const QString& expression)
{
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return nullptr;

    if (!m_variables) return nullptr;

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
    m_variables->registerVariable(var);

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

// Note: Module serialization, cloning, JSON round-tripping, and schema validation
// are implemented in ModuleDefinition_Serialization.cpp.

void ModuleDefinition::updateModified()
{
    m_modified = QDateTime::currentDateTime();
    emit moduleChanged();
}
