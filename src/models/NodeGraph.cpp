#include "stdafx.h"
#include "NodeGraph.h"
#include "ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../variables/VariableManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include <QtCore/QUuid>
#include <QtCore/QDebug>

NodeGraph::NodeGraph(const QString& name, QObject* parent)
    : QObject(parent)
    , m_name(name)
{
}

NodeGraph::NodeGraph(const QString& name, ProjectModel* project)
    : NodeGraph(name, static_cast<QObject*>(project))
{
    if (project) setVariables(project->variables());
}

NodeGraph::NodeGraph(const QString& name, ModuleDefinition* module)
    : NodeGraph(name, static_cast<QObject*>(module))
{
    if (module) setVariables(module->variables());
}

VariableManager* NodeGraph::variables() const
{
    return m_variables;
}

void NodeGraph::setVariables(VariableManager* variables)
{
    m_variables = variables;
    for (NodeBase* node : nodes()) node->setVariables(variables);
}

NodeGraph::~NodeGraph()
{
    // Unregister all connections and prevent re-entrant modification during destruction
    QList<NodeConnection*> connectionsToDelete;
    for (NodeConnection* connection : m_connections) {
        if (connection) {
            connection->unregisterGraph(this);
            if (!connection->scene()) {
                connectionsToDelete.append(connection);
            }
        }
    }
    m_connections.clear();

    QList<NodeBase*> nodesToDelete;
    for (const auto& p : m_nodes) {
        if (!p.isNull()) {
            p->disconnect(this);
            if (p->graph() == this) {
                p->setGraph(nullptr);
            }
            if (!p->scene()) {
                nodesToDelete.append(p.data());
            }
        }
    }
    m_nodes.clear();

    qDeleteAll(connectionsToDelete);
    qDeleteAll(nodesToDelete);
}

void NodeGraph::setName(const QString& name)
{
    if (m_name != name) {
        m_name = name;
        emit graphChanged();
    }
}

QList<NodeBase*> NodeGraph::nodes() const
{
    QList<NodeBase*> result;
    for (const auto& p : m_nodes) {
        if (!p.isNull()) {
            result.append(p.data());
        }
    }
    return result;
}

void NodeGraph::addNode(NodeBase* node)
{
    if (!node) return;
    for (const auto& p : m_nodes) {
        if (p.data() == node) return;
    }
    
    // Ensure node ID is non-empty and strictly unique within this graph
    if (node->nodeId().trimmed().isEmpty()) {
        node->setNodeId(QUuid::createUuid().toString());
    } else {
        for (const auto& p : m_nodes) {
            if (!p.isNull() && p.data() != node && p->nodeId() == node->nodeId()) {
                node->setNodeId(QUuid::createUuid().toString());
                break;
            }
        }
    }

    node->setGraph(this);
    m_nodes.append(node);
    connect(node, &NodeBase::propertyChanged, this, &NodeGraph::graphChanged);
    connect(node, &QObject::destroyed, this, [this, node]() {
        removeNode(node);
    });
    emit nodeAdded(node);
    emit graphChanged();
}

/** Whether two lists have the same items. The order is only the one they are drawn in */
template <typename T>
static bool sameItems(const QList<T*>& a, const QList<T*>& b)
{
    return QSet<T*>(a.begin(), a.end()) == QSet<T*>(b.begin(), b.end());
}

void NodeGraph::setNodes(const QList<NodeBase*>& nodes)
{
    const QList<NodeBase*> before = this->nodes();
    for (const auto& p : m_nodes) {
        if (!p.isNull()) {
            p->disconnect(this);
            if (p->graph() == this) {
                p->setGraph(nullptr);
            }
        }
    }
    m_nodes.clear();
    for (NodeBase* node : nodes) {
        if (node) {
            node->setGraph(this);
            if (node->nodeId().trimmed().isEmpty()) {
                node->setNodeId(QUuid::createUuid().toString());
            } else {
                for (const auto& p : m_nodes) {
                    if (!p.isNull() && p.data() != node && p->nodeId() == node->nodeId()) {
                        node->setNodeId(QUuid::createUuid().toString());
                        break;
                    }
                }
            }
            m_nodes.append(node);
            connect(node, &NodeBase::propertyChanged, this, &NodeGraph::graphChanged);
            connect(node, &QObject::destroyed, this, [this, node]() {
                removeNode(node);
            });
        }
    }
    if (!sameItems(before, this->nodes())) emit graphChanged();
}

void NodeGraph::setConnections(const QList<NodeConnection*>& connections)
{
    const QList<NodeConnection*> before = m_connections;
    for (NodeConnection* c : m_connections) {
        if (c) c->unregisterGraph(this);
    }
    m_connections.clear();
    for (NodeConnection* c : connections) {
        if (c) {
            m_connections.append(c);
            c->registerGraph(this);
        }
    }
    if (!sameItems(before, m_connections)) emit graphChanged();
}

void NodeGraph::removeNode(NodeBase* node)
{
    if (!node) {
        return;
    }
    
    // Remove all connections involving this node
    QList<NodeConnection*> connectionsToRemove;
    for (NodeConnection* connection : m_connections) {
        if (!connection) continue;
        if (connection->startPin() && connection->startPin()->parentItem() == node) {
            connectionsToRemove.append(connection);
        } else if (connection->endPin() && connection->endPin()->parentItem() == node) {
            connectionsToRemove.append(connection);
        }
    }
    
    for (NodeConnection* connection : connectionsToRemove) {
        removeConnection(connection);
    }
    
    bool found = false;
    for (int i = m_nodes.size() - 1; i >= 0; --i) {
        if (m_nodes[i].isNull() || m_nodes[i].data() == node) {
            m_nodes.removeAt(i);
            found = true;
        }
    }
    
    if (found) {
        if (node && node->graph() == this) {
            node->setGraph(nullptr);
        }
        emit nodeRemoved(node);
        emit graphChanged();
    }
}

void NodeGraph::removeNode(const QString& nodeId)
{
    NodeBase* node = getNode(nodeId);
    if (node) {
        removeNode(node);
    }
}

NodeBase* NodeGraph::getNode(const QString& nodeId) const
{
    for (const auto& p : m_nodes) {
        if (!p.isNull() && p->nodeId() == nodeId) {
            return p.data();
        }
    }
    return nullptr;
}

QStringList NodeGraph::nodeIds() const
{
    QStringList ids;
    for (const auto& p : m_nodes) {
        if (!p.isNull()) {
            ids.append(p->nodeId());
        }
    }
    return ids;
}

void NodeGraph::addConnection(NodeConnection* connection)
{
    if (!connection || m_connections.contains(connection)) {
        return;
    }
    
    m_connections.append(connection);
    connection->registerGraph(this);
    emit connectionAdded(connection);
    emit graphChanged();
}

void NodeGraph::removeConnection(NodeConnection* connection)
{
    if (!connection || !m_connections.contains(connection)) {
        return;
    }
    
    connection->unregisterGraph(this);
    m_connections.removeAll(connection);
    emit connectionRemoved(connection);
    emit graphChanged();
}

void NodeGraph::removeConnection(const QString& fromNodeId, const QString& fromPinName, 
                                const QString& toNodeId, const QString& toPinName)
{
    for (NodeConnection* connection : m_connections) {
        if (connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            if (startNode && endNode &&
                startNode->nodeId() == fromNodeId &&
                endNode->nodeId() == toNodeId &&
                connection->startPin()->name() == fromPinName &&
                connection->endPin()->name() == toPinName) {
                removeConnection(connection);
                break;
            }
        }
    }
}

QVariantMap NodeGraph::toVariantMap() const
{
    QVariantMap data;
    data["name"] = m_name;
    
    // Serialize nodes
    QVariantList nodesData;
    for (NodeBase* node : nodes()) {
        QVariantMap nodeData;
        nodeData["id"] = node->nodeId();
        nodeData["type"] = node->nodeType();
        nodeData["position"] = QVariantMap{
            {"x", node->pos().x()},
            {"y", node->pos().y()}
        };
        nodeData["properties"] = node->properties();
        nodesData.append(nodeData);
    }
    data["nodes"] = nodesData;
    
    // Serialize connections
    QVariantList connectionsData;
    for (NodeConnection* connection : m_connections) {
        if (connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            if (startNode && endNode) {
                QVariantMap connectionData;
                connectionData["fromNodeId"] = startNode->nodeId();
                connectionData["fromPinName"] = connection->startPin()->name();
                connectionData["toNodeId"] = endNode->nodeId();
                connectionData["toPinName"] = connection->endPin()->name();
                connectionsData.append(connectionData);
            }
        }
    }
    data["connections"] = connectionsData;
    
    return data;
}

void NodeGraph::fromVariantMap(const QVariantMap& data)
{
    m_name = data.value("name", "Untitled Graph").toString();
    
    // Clear existing data
    for (NodeConnection* c : m_connections) {
        if (c) c->unregisterGraph(this);
    }
    qDeleteAll(m_connections);
    m_connections.clear();

    for (const auto& p : m_nodes) {
        if (!p.isNull()) {
            p->disconnect(this);
            delete p.data();
        }
    }
    m_nodes.clear();
    
    // Load nodes
    QVariantList nodesData = data.value("nodes").toList();
    for (const QVariant& nodeVariant : nodesData) {
        QVariantMap nodeData = nodeVariant.toMap();
        
        // TODO: Create node using NodeFactory
        // For now, we'll just store the data
        qDebug() << "Loading node:" << nodeData.value("type").toString();
    }
    
    // Load connections
    QVariantList connectionsData = data.value("connections").toList();
    for (const QVariant& connectionVariant : connectionsData) {
        QVariantMap connectionData = connectionVariant.toMap();
        
        // TODO: Create connections after nodes are loaded
        qDebug() << "Loading connection:" << connectionData.value("fromNodeId").toString() 
                 << "->" << connectionData.value("toNodeId").toString();
    }
    
    emit graphChanged();
}

bool NodeGraph::validate() const
{
    return getValidationErrors().isEmpty();
}

QStringList NodeGraph::getValidationErrors() const
{
    QStringList errors;
    
    // Check for duplicate node IDs
    QStringList nodeIds;
    for (NodeBase* node : nodes()) {
        QString id = node->nodeId();
        if (nodeIds.contains(id)) {
            errors.append(QString("Duplicate node ID: %1").arg(id));
        } else {
            nodeIds.append(id);
        }
    }
    
    // Check for invalid connections
    for (NodeConnection* connection : m_connections) {
        if (!connection->isValid()) {
            errors.append("Invalid connection found");
        }
    }
    
    // Check for orphaned connections
    for (NodeConnection* connection : m_connections) {
        if (!connection->startPin() || !connection->endPin()) {
            errors.append("Orphaned connection found");
        }
    }
    
    return errors;
}
