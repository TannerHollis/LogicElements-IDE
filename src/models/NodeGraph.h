#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantMap>
#include <QtCore/QPointer>

class NodeBase;
class NodeConnection;
class ProjectModel;
class ModuleDefinition;
class VariableManager;

class NodeGraph : public QObject
{
    Q_OBJECT

public:
    explicit NodeGraph(const QString& name, QObject* parent = nullptr);
    /** A page of a project, or the circuit of a module. It belongs to it and has its variables */
    NodeGraph(const QString& name, ProjectModel* project);
    NodeGraph(const QString& name, ModuleDefinition* module);
    ~NodeGraph();

    // Graph properties
    QString name() const { return m_name; }
    void setName(const QString& name);

    /** The variables that its elements can use. nullptr if it isn't in a project */
    VariableManager* variables() const;
    void setVariables(VariableManager* variables);
    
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
    QPointer<VariableManager> m_variables;
    QList<QPointer<NodeBase>> m_nodes;
    QList<NodeConnection*> m_connections;
};
