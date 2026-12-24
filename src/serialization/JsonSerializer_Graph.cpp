#include "stdafx.h"
#include "JsonSerializer.h"
#include "../boards/BoardProfile.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>

QJsonObject JsonSerializer::serializeGraph(const NodeGraph* graph) const
{
    if (!graph) {
        return QJsonObject();
    }
    
    QJsonObject graphObject;
    graphObject["name"] = graph->name();
    graphObject["nodes"] = serializeNodes(graph);
    graphObject["connections"] = serializeConnections(graph);
    
    return graphObject;
}

bool JsonSerializer::deserializeGraph(NodeGraph* graph, const QJsonObject& object)
{
    if (!graph || object.isEmpty()) {
        return false;
    }
    
    // Set graph name
    graph->setName(object["name"].toString());
    
    // Deserialize nodes
    QJsonArray nodesArray = object["nodes"].toArray();
    if (!deserializeNodes(graph, nodesArray)) {
        return false;
    }
    
    // Deserialize connections
    QJsonArray connectionsArray = object["connections"].toArray();
    if (!deserializeConnections(graph, connectionsArray)) {
        return false;
    }
    
    return true;
}

NodeGraph* JsonSerializer::graphOf(ModuleDefinition& module)
{
    if (NodeGraph* graph = module.graph()) return graph;
    auto* graph = new NodeGraph(module.moduleName(), &module);
    if (!module.internalGraph().isEmpty()) {
        JsonSerializer serializer;
        serializer.m_currentProject = qobject_cast<ProjectModel*>(module.parent()); // a module inside it has its pins from there
        serializer.deserializeGraph(graph, module.internalGraph());
    }
    module.setGraph(graph);
    return graph;
}

QJsonObject JsonSerializer::serializeNode(const NodeBase* node) const
{
    if (!node) {
        return QJsonObject();
    }
    
    QJsonObject nodeObject;
    nodeObject["id"] = node->nodeId();
    nodeObject["type"] = node->nodeType();
    nodeObject["title"] = node->title();
    
    // Position
    QJsonObject position;
    position["x"] = node->pos().x();
    position["y"] = node->pos().y();
    nodeObject["position"] = position;
    
    if (const auto* modNode = dynamic_cast<const ModuleNode*>(node)) {
        if (modNode->definition()) {
            nodeObject["module_id"] = modNode->definition()->moduleId();
        } else if (!modNode->referencedModuleId().isEmpty()) {
            nodeObject["module_id"] = modNode->referencedModuleId();
        }
        if (!modNode->instanceOverrides().isEmpty()) {
            nodeObject["instance_overrides"] = QJsonObject::fromVariantMap(modNode->instanceOverrides());
        }
    }

    // Properties
    nodeObject["properties"] = serializeNodeProperties(node);

    // Variable bindings
    QMap<QString, QString> varBindings = node->propertyVariableBindings();
    if (!varBindings.isEmpty()) {
        QJsonObject vbObj;
        for (auto it = varBindings.begin(); it != varBindings.end(); ++it) {
            vbObj[it.key()] = it.value();
        }
        nodeObject["variable_bindings"] = vbObj;
    }
    
    // Pins
    nodeObject["pins"] = serializeNodePins(node);
    
    return nodeObject;
}

NodeBase* JsonSerializer::deserializeNode(const QJsonObject& object, VariableManager* variables)
{
    if (object.isEmpty()) {
        return nullptr;
    }
    
    QString nodeType = object["type"].toString();
    if (nodeType.isEmpty()) {
        emit errorOccurred("Node type is empty");
        return nullptr;
    }
    
    // Create node using factory
    NodeFactory* factory = NodeFactory::instance();
    NodeBase* node = factory->createNode(nodeType);
    
    if (!node) {
        emit errorOccurred(QString("Failed to create node of type: %1").arg(nodeType));
        return nullptr;
    }
    node->setVariables(variables);

    if (auto* modNode = qobject_cast<ModuleNode*>(node)) {
        QString modId = object["module_id"].toString();
        if (modId.isEmpty() && object.contains("properties") && object["properties"].toObject().contains("module_id")) {
            modId = object["properties"].toObject()["module_id"].toString();
        }
        modNode->setReferencedModuleId(modId);
        if (object.contains("instance_overrides") && object["instance_overrides"].isObject()) {
            modNode->setInstanceOverrides(object["instance_overrides"].toObject().toVariantMap());
        }
        if (m_currentProject && !modId.isEmpty()) {
            ModuleDefinition* def = m_currentProject->getModule(modId);
            if (def) {
                modNode->setDefinition(def);
            }
        }
    }
    
    // Set node properties
    node->setNodeId(object["id"].toString());
    
    // Set position
    QJsonObject position = object["position"].toObject();
    qreal x = position["x"].toDouble();
    qreal y = position["y"].toDouble();
    node->setPos(x, y);
    
    // Set properties
    QJsonObject properties = object["properties"].toObject();
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        // Hardware pin electrical configurations belong strictly to the Board Profile (.leconfig),
        // not the circuit graph (.leproject). Exclude pin mode/debounce properties from digital I/O nodes.
        if (nodeType.compare("DigitalInput", Qt::CaseInsensitive) == 0 ||
            nodeType.compare("DigitalOutput", Qt::CaseInsensitive) == 0) {
            if (it.key() == "mode" || it.key() == "outputType" || it.key() == "debounceMs") {
                continue;
            }
        }
        // An older project has %I0, %Q0, %M0, %R0, or AIN0, and the library %DIN0, %DOUT0, %B0, %F0, and %AIN0
        const bool address = it.key() == "address" && it.value().isString();
        node->setProperty(it.key(), address ? QVariant(BoardProfile::normalizeAddressKey(it.value().toString())) : it.value().toVariant());
    }

    // Restore variable bindings
    if (object.contains("variable_bindings") && object["variable_bindings"].isObject()) {
        QJsonObject vbObj = object["variable_bindings"].toObject();
        for (auto it = vbObj.begin(); it != vbObj.end(); ++it) {
            node->setPropertyVariable(it.key(), it.value().toString());
        }
    }
    
    // Synchronize node-specific configuration from properties
    node->syncConfiguration();

    // Restore logic gate pin count if serialized pins exceed current pins
    if (node->isBooleanGate() && object.contains("pins")) {
        int serializedInputs = 0;
        const QJsonArray pinsArray = object["pins"].toArray();
        for (const QJsonValue& pinVal : pinsArray) {
            if (pinVal.toObject()["type"].toString() == "input") {
                serializedInputs++;
            }
        }
        if (serializedInputs >= 2 && serializedInputs <= 32 && serializedInputs != node->gateInputCount()) {
            node->setGateInputCount(serializedInputs);
        }
    }

    // Restore pin data types from serialized pins
    if (object.contains("pins")) {
        QJsonArray pinsArray = object["pins"].toArray();
        for (const QJsonValue& pinVal : pinsArray) {
            QJsonObject pinObj = pinVal.toObject();
            QString pinName = pinObj["name"].toString();
            QString pinType = pinObj["type"].toString();
            DataType dt = static_cast<DataType>(pinObj["dataType"].toInt());

            NodePin* pin = nullptr;
            if (pinType == "input") {
                pin = node->getPinByName(pinName, PinType::Input);
            } else if (pinType == "output") {
                pin = node->getPinByName(pinName, PinType::Output);
            }
            if (pin) {
                pin->setDataType(dt);
            }
        }
    }

    // Ensure serialized title is preserved after syncConfiguration
    if (object.contains("title") && !object["title"].toString().isEmpty()) {
        QString serializedTitle = object["title"].toString();
        QString al = node->getProperty("alias").toString().trimmed();
        if (!al.isEmpty()) {
            node->setTitle(al);
        } else {
            node->setTitle(serializedTitle);
        }
    }
    
    return node;
}

QJsonArray JsonSerializer::serializeGraphs(const ProjectModel* project) const
{
    QJsonArray graphsArray;
    
    for (NodeGraph* graph : project->graphs()) {
        graphsArray.append(serializeGraph(graph));
    }
    
    return graphsArray;
}

QJsonArray JsonSerializer::serializeNodes(const NodeGraph* graph) const
{
    QJsonArray nodesArray;
    
    for (NodeBase* node : graph->nodes()) {
        nodesArray.append(serializeNode(node));
    }
    
    return nodesArray;
}

QJsonArray JsonSerializer::serializeConnections(const NodeGraph* graph) const
{
    QJsonArray connectionsArray;
    if (!graph) return connectionsArray;
    
    for (NodeConnection* connection : graph->connections()) {
        if (connection && connection->startPin() && connection->endPin()) {
            NodeBase* src = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* dst = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            if (src && dst) {
                QJsonObject connectionObject;
                connectionObject["fromNodeId"] = src->nodeId();
                connectionObject["fromPinName"] = connection->startPin()->name();
                connectionObject["toNodeId"] = dst->nodeId();
                connectionObject["toPinName"] = connection->endPin()->name();
                connectionsArray.append(connectionObject);
            }
        }
    }
    
    return connectionsArray;
}

QJsonObject JsonSerializer::serializeNodeProperties(const NodeBase* node) const
{
    QJsonObject propertiesObject;
    if (!node) {
        return propertiesObject;
    }
    QVariantMap properties = node->properties();
    
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        // Hardware pin electrical configurations belong strictly to the Board Profile (.leconfig),
        // not the circuit graph (.leproject). Exclude pin mode/debounce properties from digital nodes.
        if (node->nodeType().compare("DigitalInput", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("Input", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("DigitalOutput", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("Output", Qt::CaseInsensitive) == 0) {
            if (it.key() == "mode" || it.key() == "outputType" || it.key() == "debounceMs") {
                continue;
            }
        }
        propertiesObject[it.key()] = QJsonValue::fromVariant(it.value());
    }
    
    return propertiesObject;
}

QJsonArray JsonSerializer::serializeNodePins(const NodeBase* node) const
{
    QJsonArray pinsArray;
    
    // Input pins
    for (NodePin* pin : node->inputPins()) {
        QJsonObject pinObject;
        pinObject["name"] = pin->name();
        pinObject["type"] = "input";
        pinObject["dataType"] = static_cast<int>(pin->dataType());
        pinsArray.append(pinObject);
    }
    
    // Output pins
    for (NodePin* pin : node->outputPins()) {
        QJsonObject pinObject;
        pinObject["name"] = pin->name();
        pinObject["type"] = "output";
        pinObject["dataType"] = static_cast<int>(pin->dataType());
        pinsArray.append(pinObject);
    }
    
    return pinsArray;
}

bool JsonSerializer::deserializeGraphs(ProjectModel* project, const QJsonArray& array)
{
    for (const QJsonValue& value : array) {
        QJsonObject graphObject = value.toObject();
        NodeGraph* graph = new NodeGraph("", project);
        
        if (!deserializeGraph(graph, graphObject)) {
            delete graph;
            return false;
        }
        
        project->addGraph(graph);
    }
    
    return true;
}

bool JsonSerializer::deserializeNodes(NodeGraph* graph, const QJsonArray& array)
{
    for (const QJsonValue& value : array) {
        QJsonObject nodeObject = value.toObject();
        NodeBase* node = deserializeNode(nodeObject, graph->variables());
        
        if (!node) {
            return false;
        }
        
        graph->addNode(node);
    }
    
    return true;
}

bool JsonSerializer::deserializeConnections(NodeGraph* graph, const QJsonArray& array) const
{
    if (!graph) return false;

    for (const QJsonValue& val : array) {
        QJsonObject obj = val.toObject();
        QString fromId = obj["fromNodeId"].toString();
        QString fromPin = obj["fromPinName"].toString();
        QString toId = obj["toNodeId"].toString();
        QString toPin = obj["toPinName"].toString();

        NodeBase* srcNode = graph->getNode(fromId);
        NodeBase* dstNode = graph->getNode(toId);
        if (srcNode && dstNode) {
            NodePin* pStart = srcNode->getPinByName(fromPin, PinType::Output);
            if (!pStart) pStart = srcNode->getPinByName(fromPin, PinType::Input);
            NodePin* pEnd = dstNode->getPinByName(toPin, PinType::Input);
            if (!pEnd) pEnd = dstNode->getPinByName(toPin, PinType::Output);

            if (pStart && pEnd) {
                NodeConnection* conn = new NodeConnection(pStart, pEnd);
                graph->addConnection(conn);
            }
        }
    }
    return true;
}
