#include "stdafx.h"
#include "ModuleCanvasCoordinator.h"
#include "NodeGraphicsScene.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QMap>
#include <QtCore/QDebug>

ModuleCanvasCoordinator::ModuleCanvasCoordinator(NodeGraphicsScene* scene, QObject* parent)
    : QObject(parent ? parent : scene)
    , m_scene(scene)
{
}

void ModuleCanvasCoordinator::setModuleEditMode(bool editMode, ModuleDefinition* module)
{
    m_moduleEditMode = editMode;
    m_editingModule = module;
    if (m_scene) {
        m_scene->invalidate(m_scene->sceneRect(), QGraphicsScene::BackgroundLayer);
    }
}

void ModuleCanvasCoordinator::enterModuleEditMode(ModuleDefinition* module)
{
    if (!module || !m_scene) {
        return;
    }
    
    m_moduleEditMode = true;
    m_editingModule = module;
    
    // Clear the current scene
    m_scene->clear();
    
    // Load the module's internal graph
    loadModuleContent(module);
    
    qDebug() << "Entered module edit mode for:" << module->moduleName();
}

void ModuleCanvasCoordinator::exitModuleEditMode()
{
    if (!m_moduleEditMode || !m_scene) {
        return;
    }
    
    // Save the current scene content back to the module
    if (m_editingModule) {
        saveModuleContent(m_editingModule);
        ModuleManager::instance()->saveModule(m_editingModule);
    }
    
    m_moduleEditMode = false;
    m_editingModule = nullptr;
    
    // Clear the scene
    m_scene->clear();
    
    qDebug() << "Exited module edit mode";
}

void ModuleCanvasCoordinator::loadModuleContent(ModuleDefinition* module)
{
    if (!module || !m_scene) {
        return;
    }
    
    // Load the internal graph
    QJsonObject internalGraph = module->internalGraph();
    QJsonArray nodesArray = internalGraph["nodes"].toArray();
    QJsonArray connectionsArray = internalGraph["connections"].toArray();
    
    // Create nodes
    QMap<QString, NodeBase*> nodeMap;
    for (const QJsonValue& value : nodesArray) {
        QJsonObject nodeObject = value.toObject();
        QString nodeType = nodeObject["type"].toString();
        QString nodeId = nodeObject["id"].toString();
        
        // Create node using factory
        NodeFactory* factory = NodeFactory::instance();
        NodeBase* node = factory->createNode(nodeType);
        
        if (node) {
            // Set properties
            node->setNodeId(nodeId);
            node->setTitle(nodeObject["title"].toString());
            
            // Set position
            QJsonObject position = nodeObject["position"].toObject();
            qreal x = position["x"].toDouble();
            qreal y = position["y"].toDouble();
            node->setPos(x, y);
            
            // Set properties
            QJsonObject properties = nodeObject["properties"].toObject();
            for (auto it = properties.begin(); it != properties.end(); ++it) {
                node->setProperty(it.key(), it.value().toVariant());
            }
            
            // Add to scene
            m_scene->addNode(node);
            nodeMap[nodeId] = node;
            
            qDebug() << "Loaded node:" << nodeType << "with ID:" << nodeId;
        }
    }
    
    // Create connections
    for (const QJsonValue& value : connectionsArray) {
        QJsonObject connectionObject = value.toObject();
        QString startNodeId = connectionObject["startNodeId"].toString();
        QString startPinName = connectionObject["startPinName"].toString();
        QString endNodeId = connectionObject["endNodeId"].toString();
        QString endPinName = connectionObject["endPinName"].toString();
        
        NodeBase* startNode = nodeMap.value(startNodeId);
        NodeBase* endNode = nodeMap.value(endNodeId);
        
        if (startNode && endNode) {
            // Find the pins by name
            NodePin* startPin = startNode->getPinByName(startPinName, PinType::Output);
            NodePin* endPin = endNode->getPinByName(endPinName, PinType::Input);
            
            if (startPin && endPin && startPin->canConnectTo(endPin)) {
                NodeConnection* connection = new NodeConnection(startPin, endPin);
                m_scene->addConnection(connection);
                qDebug() << "Loaded connection:" << startPinName << "->" << endPinName;
            }
        }
    }
    
    qDebug() << "Loaded module content with" << nodeMap.size() << "nodes and" << connectionsArray.size() << "connections";
}

void ModuleCanvasCoordinator::saveModuleContent(ModuleDefinition* module)
{
    if (!module || !m_scene) {
        return;
    }
    
    // Serialize the current scene content
    QJsonObject internalGraph;
    QJsonArray nodesArray;
    QJsonArray connectionsArray;
    
    // Get all nodes in the scene
    QList<QGraphicsItem*> allItems = m_scene->items();
    QList<NodeBase*> nodes;
    QList<NodeConnection*> connections;
    
    for (QGraphicsItem* item : allItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        
        if (node) {
            nodes.append(node);
        } else if (connection) {
            connections.append(connection);
        }
    }
    
    // Serialize nodes
    for (NodeBase* node : nodes) {
        QJsonObject nodeObject;
        nodeObject["id"] = node->nodeId();
        nodeObject["type"] = node->nodeType();
        nodeObject["title"] = node->title();
        
        // Position
        QJsonObject position;
        position["x"] = node->pos().x();
        position["y"] = node->pos().y();
        nodeObject["position"] = position;
        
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
        nodesArray.append(nodeObject);
    }
    
    // Serialize connections
    for (NodeConnection* connection : connections) {
        if (connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            if (startNode && endNode) {
                QJsonObject connectionObject;
                connectionObject["startNodeId"] = startNode->nodeId();
                connectionObject["startPinName"] = connection->startPin()->name();
                connectionObject["endNodeId"] = endNode->nodeId();
                connectionObject["endPinName"] = connection->endPin()->name();
                connectionsArray.append(connectionObject);
            }
        }
    }
    
    internalGraph["nodes"] = nodesArray;
    internalGraph["connections"] = connectionsArray;
    
    // Update the module definition
    module->setInternalGraph(internalGraph);
    
    qDebug() << "Saved module content with" << nodes.size() << "nodes and" << connections.size() << "connections";
}

void ModuleCanvasCoordinator::handleModuleBoundaryNode(NodeBase* node)
{
    if (!node || !m_editingModule) {
        return;
    }
    
    QString nodeType = node->nodeType();
    
    // Check if this is an Input or Output node
    if (nodeType == "Input") {
        QList<NodePin*> outputPins = node->outputPins();
        if (!outputPins.isEmpty()) {
            NodePin* outputPin = outputPins.first();
            
            ModuleDefinition::ModulePin modulePin;
            modulePin.name = node->title().isEmpty() ? "Input" : node->title();
            modulePin.dataType = outputPin->dataType();
            modulePin.connectedToInternalNodeId = node->nodeId();
            modulePin.connectedToInternalPinName = outputPin->name();
            
            m_editingModule->addInputPin(modulePin);
            
            qDebug() << "Added module input pin:" << modulePin.name;
        }
    }
    else if (nodeType == "Output") {
        QList<NodePin*> inputPins = node->inputPins();
        if (!inputPins.isEmpty()) {
            NodePin* inputPin = inputPins.first();
            
            ModuleDefinition::ModulePin modulePin;
            modulePin.name = node->title().isEmpty() ? "Output" : node->title();
            modulePin.dataType = inputPin->dataType();
            modulePin.connectedToInternalNodeId = node->nodeId();
            modulePin.connectedToInternalPinName = inputPin->name();
            
            m_editingModule->addOutputPin(modulePin);
            
            qDebug() << "Added module output pin:" << modulePin.name;
        }
    }
}

void ModuleCanvasCoordinator::handleModuleBoundaryNodeRemoval(NodeBase* node)
{
    if (!node || !m_editingModule) {
        return;
    }
    
    QString nodeType = node->nodeType();
    
    if (nodeType == "Input") {
        QList<ModuleDefinition::ModulePin> inputPins = m_editingModule->inputPins();
        for (int i = 0; i < inputPins.size(); ++i) {
            if (inputPins[i].connectedToInternalNodeId == node->nodeId()) {
                m_editingModule->removeInputPin(i);
                qDebug() << "Removed module input pin:" << inputPins[i].name;
                break;
            }
        }
    }
    else if (nodeType == "Output") {
        QList<ModuleDefinition::ModulePin> outputPins = m_editingModule->outputPins();
        for (int i = 0; i < outputPins.size(); ++i) {
            if (outputPins[i].connectedToInternalNodeId == node->nodeId()) {
                m_editingModule->removeOutputPin(i);
                qDebug() << "Removed module output pin:" << outputPins[i].name;
                break;
            }
        }
    }
}

void ModuleCanvasCoordinator::syncEditingModuleFromGraph()
{
    if (m_editingModule && m_editingModule->graph()) {
        m_editingModule->syncFromGraph(m_editingModule->graph());
    }
}
