#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantMap>
#include <QtCore/QPointer>

class NodeBase;
class NodeConnection;

class NodeGraph : public QObject
{
    Q_OBJECT

public:
    explicit NodeGraph(const QString& name, QObject* parent = nullptr);
    ~NodeGraph();

    // Graph properties
    QString name() const { return m_name; }
    void setName(const QString& name);
    
    // Node management
    void addNode(NodeBase* node);
    void removeNode(NodeBase* node);
    void removeNode(const QString& nodeId);
    NodeBase* getNode(const QString& nodeId) const;
    QList<NodeBase*> nodes() const;
    void setNodes(const QList<NodeBase*>& nodes);
    QStringList nodeIds() const;
    
    // Connection management
    void addConnection(NodeConnection* connection);
    void removeConnection(NodeConnection* connection);
    void removeConnection(const QString& fromNodeId, const QString& fromPinName, 
                         const QString& toNodeId, const QString& toPinName);
    QList<NodeConnection*> connections() const { return m_connections; }
    void setConnections(const QList<NodeConnection*>& connections);
    
    // Serialization
    QVariantMap toVariantMap() const;
    void fromVariantMap(const QVariantMap& data);
    
    // Validation
    bool validate() const;
    QStringList getValidationErrors() const;

signals:
    void nodeAdded(NodeBase* node);
    void nodeRemoved(NodeBase* node);
    void connectionAdded(NodeConnection* connection);
    void connectionRemoved(NodeConnection* connection);
    void graphChanged();

private:
    QString m_name;
    QList<QPointer<NodeBase>> m_nodes;
    QList<NodeConnection*> m_connections;
};
