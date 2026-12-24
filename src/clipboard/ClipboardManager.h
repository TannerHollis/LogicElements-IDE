#pragma once

#include <QtCore/QDateTime>
#include <QtWidgets/QGraphicsItem>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointF>

class NodeGraphicsScene;
class NodeBase;
class NodeConnection;
class ProjectModel;

class ClipboardManager : public QObject
{
    Q_OBJECT

public:
    static ClipboardManager* instance();
    
    // Project model association
    void setProjectModel(ProjectModel* model) { m_projectModel = model; }
    ProjectModel* projectModel() const { return m_projectModel; }
    
    // Clipboard operations
    void copy(QList<NodeBase*> nodes, NodeGraphicsScene* scene);
    void cut(QList<NodeBase*> nodes, NodeGraphicsScene* scene);
    QList<NodeBase*> paste(NodeGraphicsScene* scene, QPointF position);
    
    // Clipboard state
    bool hasData() const;
    bool containsPortNodes() const;
    void clear();
    
    // Clipboard data access
    QPointF getOriginalCenter() const { return m_clipboardData.originalCenter; }
    int getNodeCount() const { return m_clipboardData.nodeData.size(); }

signals:
    void clipboardChanged();

private:
    explicit ClipboardManager(QObject* parent = nullptr);
    ~ClipboardManager();
    
    struct ClipboardData {
        QList<QJsonObject> nodeData;           // serialized node data
        QList<QJsonObject> connectionData;     // connection info
        QPointF originalCenter;                // for paste positioning
        QDateTime timestamp;
    };
    
    ClipboardData m_clipboardData;
    static ClipboardManager* s_instance;
    ProjectModel* m_projectModel = nullptr;
    
    // Helper methods
    QJsonObject serializeNode(NodeBase* node) const;
    NodeBase* deserializeNode(const QJsonObject& nodeData, QGraphicsItem* parent = nullptr) const;
    QJsonObject serializeConnection(NodeConnection* connection) const;
    NodeConnection* deserializeConnection(const QJsonObject& connectionData, NodeGraphicsScene* scene) const;
    QPointF calculateCenter(const QList<NodeBase*>& nodes) const;
};






