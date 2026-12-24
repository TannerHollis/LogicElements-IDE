#include "stdafx.h"
#include "ClipboardManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeFactory.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../models/ProjectModel.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonArray>
#include <QtCore/QUuid>
#include <QtCore/QDebug>

ClipboardManager* ClipboardManager::s_instance = nullptr;

ClipboardManager::ClipboardManager(QObject* parent)
    : QObject(parent)
{
    clear();
}

ClipboardManager::~ClipboardManager()
{
}

ClipboardManager* ClipboardManager::instance()
{
    if (!s_instance) {
        s_instance = new ClipboardManager();
    }
    return s_instance;
}

void ClipboardManager::copy(QList<NodeBase*> nodes, NodeGraphicsScene* scene)
{
    if (nodes.isEmpty() || !scene) {
        return;
    }
    
    // Clear previous clipboard data
    clear();
    
    // Serialize nodes
    for (NodeBase* node : nodes) {
        QJsonObject nodeData = serializeNode(node);
        m_clipboardData.nodeData.append(nodeData);
    }
    
    // Serialize internal connections (connections between selected nodes)
    QList<NodeConnection*> internalConnections;
    QList<QGraphicsItem*> allItems = scene->items();
    
    for (QGraphicsItem* item : allItems) {
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        if (connection && connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            // Check if both nodes are in selection
            if (nodes.contains(startNode) && nodes.contains(endNode)) {
                QJsonObject connectionData = serializeConnection(connection);
                m_clipboardData.connectionData.append(connectionData);
            }
        }
    }
    
    // Store original center for paste positioning
    m_clipboardData.originalCenter = calculateCenter(nodes);
    m_clipboardData.timestamp = QDateTime::currentDateTime();
    
    qDebug() << "Copied" << nodes.size() << "nodes and" << m_clipboardData.connectionData.size() << "connections";
    
    emit clipboardChanged();
}

void ClipboardManager::cut(QList<NodeBase*> nodes, NodeGraphicsScene* scene)
{
    // Copy first, then mark nodes for deletion
    copy(nodes, scene);
    
    // Mark nodes for deletion (they will be deleted after paste or when clipboard is cleared)
    // This is handled by the scene's cutSelection method
}

QList<NodeBase*> ClipboardManager::paste(NodeGraphicsScene* scene, QPointF position)
{
    if (!hasData() || !scene) {
        return QList<NodeBase*>();
    }

    if (!scene->isInModuleEditMode() && containsPortNodes()) {
        qWarning() << "Cannot paste PortInput or PortOutput nodes outside of a module.";
        return QList<NodeBase*>();
    }
    
    QList<NodeBase*> pastedNodes;
    QMap<QString, NodeBase*> nodeIdMap; // Map old IDs to new nodes
    
    // Deserialize and create nodes
    for (const QJsonObject& nodeData : m_clipboardData.nodeData) {
        NodeBase* newNode = deserializeNode(nodeData, scene->projectModel());
        if (newNode) {
            // Calculate offset from original center to paste position
            QPointF originalPos = QPointF(nodeData["position"]["x"].toDouble(), nodeData["position"]["y"].toDouble());
            QPointF offset = position - m_clipboardData.originalCenter;
            newNode->setPos(originalPos + offset);
            
            // Assign a newly generated unique UUID so pasted nodes do not duplicate IDs
            QString oldId = nodeData["id"].toString();
            QString newId = QUuid::createUuid().toString();
            newNode->setNodeId(newId);

            // Add to scene
            scene->addNode(newNode);
            pastedNodes.append(newNode);
            
            // Store mapping for connection reconstruction
            nodeIdMap[oldId] = newNode;
            
            qDebug() << "Pasted node:" << newNode->nodeType() << "at position:" << newNode->pos();
        }
    }
    
    // Deserialize and recreate connections
    for (const QJsonObject& connectionData : m_clipboardData.connectionData) {
        QString startNodeId = connectionData["startNodeId"].toString();
        QString startPinName = connectionData["startPinName"].toString();
        QString endNodeId = connectionData["endNodeId"].toString();
        QString endPinName = connectionData["endPinName"].toString();
        
        NodeBase* startNode = nodeIdMap.value(startNodeId);
        NodeBase* endNode = nodeIdMap.value(endNodeId);
        
        if (startNode && endNode) {
            // Find the pins by name
            NodePin* startPin = startNode->getPinByName(startPinName, PinType::Output);
            NodePin* endPin = endNode->getPinByName(endPinName, PinType::Input);
            
            if (startPin && endPin && startPin->canConnectTo(endPin)) {
                NodeConnection* connection = new NodeConnection(startPin, endPin);
                scene->addConnection(connection);
                qDebug() << "Pasted connection:" << startPinName << "->" << endPinName;
            }
        }
    }
    
    qDebug() << "Pasted" << pastedNodes.size() << "nodes and" << m_clipboardData.connectionData.size() << "connections";
    
    return pastedNodes;
}

bool ClipboardManager::hasData() const
{
    return !m_clipboardData.nodeData.isEmpty();
}

bool ClipboardManager::containsPortNodes() const
{
    for (const QJsonObject& nodeData : m_clipboardData.nodeData) {
        QString type = nodeData["type"].toString();
        if (NodeFactory::isPortNodeType(type)) {
            return true;
        }
    }
    return false;
}

void ClipboardManager::clear()
{
    m_clipboardData.nodeData.clear();
    m_clipboardData.connectionData.clear();
    m_clipboardData.originalCenter = QPointF();
    m_clipboardData.timestamp = QDateTime();
    
    emit clipboardChanged();
}

QJsonObject ClipboardManager::serializeNode(NodeBase* node) const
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

    // Module-specific data
    if (const auto* modNode = qobject_cast<const ModuleNode*>(node)) {
        QString modId = modNode->definition() ? modNode->definition()->moduleId() : modNode->referencedModuleId();
        nodeObject["module_id"] = modId;
        if (!modNode->instanceOverrides().isEmpty()) {
            nodeObject["instance_overrides"] = QJsonObject::fromVariantMap(modNode->instanceOverrides());
        }
        if (modNode->definition()) {
            nodeObject["module_definition"] = modNode->definition()->toJson();
            nodeObject["module_name"] = modNode->definition()->moduleName();
        }
    }
    
    // Properties
    QVariantMap properties = node->properties();
    QJsonObject propertiesObject;
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        propertiesObject[it.key()] = QJsonValue::fromVariant(it.value());
    }
    nodeObject["properties"] = propertiesObject;
    
    // Pins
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
    
    nodeObject["pins"] = pinsArray;
    
    return nodeObject;
}

NodeBase* ClipboardManager::deserializeNode(const QJsonObject& nodeData, ProjectModel* project) const
{
    if (nodeData.isEmpty()) {
        return nullptr;
    }
    
    QString nodeType = nodeData["type"].toString();
    if (nodeType.isEmpty()) {
        qWarning() << "Node type is empty in clipboard data";
        return nullptr;
    }
    
    // Create node using factory
    NodeFactory* factory = NodeFactory::instance();
    NodeBase* node = factory->createNode(nodeType);
    
    if (!node) {
        qWarning() << "Failed to create node of type:" << nodeType;
        return nullptr;
    }
    if (project) node->setVariables(project->variables()); // the pins can depend on them

    if (auto* modNode = qobject_cast<ModuleNode*>(node)) {
        QString modId = nodeData["module_id"].toString();
        if (modId.isEmpty() && nodeData.contains("properties") && nodeData["properties"].toObject().contains("module_id")) {
            modId = nodeData["properties"].toObject()["module_id"].toString();
        }
        modNode->setReferencedModuleId(modId);

        ModuleDefinition* def = nullptr;
        if (project && !modId.isEmpty()) {
            def = project->getModule(modId);
        }
        if (!def && nodeData.contains("module_definition") && project) {
            def = ModuleDefinition::fromJson(nodeData["module_definition"].toObject(), project);
            if (def) {
                project->addModule(def);
            }
        }
        if (def) {
            modNode->setDefinition(def);
        }
        if (nodeData.contains("instance_overrides") && nodeData["instance_overrides"].isObject()) {
            modNode->setInstanceOverrides(nodeData["instance_overrides"].toObject().toVariantMap());
        }
    }
    
    // Set node properties
    node->setNodeId(nodeData["id"].toString());
    
    // Set position (will be adjusted during paste)
    QJsonObject position = nodeData["position"].toObject();
    qreal x = position["x"].toDouble();
    qreal y = position["y"].toDouble();
    node->setPos(x, y);
    
    // Set properties
    QJsonObject properties = nodeData["properties"].toObject();
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        node->setProperty(it.key(), it.value().toVariant());
    }
    
    // Synchronize node-specific configuration from properties
    node->syncConfiguration();

    // Restore pin data types from serialized pins
    if (nodeData.contains("pins")) {
        QJsonArray pinsArray = nodeData["pins"].toArray();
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
    if (nodeData.contains("title") && !nodeData["title"].toString().isEmpty()) {
        node->setTitle(nodeData["title"].toString());
    }
    
    return node;
}

QJsonObject ClipboardManager::serializeConnection(NodeConnection* connection) const
{
    if (!connection || !connection->startPin() || !connection->endPin()) {
        return QJsonObject();
    }
    
    QJsonObject connectionObject;
    
    NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
    NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
    
    if (startNode && endNode) {
        connectionObject["startNodeId"] = startNode->nodeId();
        connectionObject["startPinName"] = connection->startPin()->name();
        connectionObject["endNodeId"] = endNode->nodeId();
        connectionObject["endPinName"] = connection->endPin()->name();
    }
    
    return connectionObject;
}

NodeConnection* ClipboardManager::deserializeConnection(const QJsonObject& connectionData, NodeGraphicsScene* scene) const
{
    Q_UNUSED(scene)
    // This method is not used directly - connections are recreated during paste
    // when we have access to the new node instances
    return nullptr;
}

QPointF ClipboardManager::calculateCenter(const QList<NodeBase*>& nodes) const
{
    if (nodes.isEmpty()) {
        return QPointF();
    }
    
    QPointF total = QPointF();
    for (NodeBase* node : nodes) {
        total += node->pos();
    }
    
    return total / nodes.size();
}






