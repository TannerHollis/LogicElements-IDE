#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtWidgets/QGraphicsPathItem>

class NodeBase;
class NodePin;
class NodeConnection;
class QGraphicsScene;
class QGraphicsSceneMouseEvent;

/**
 * @brief Manages connection drawing and creation for NodeGraphicsScene
 * 
 * This class handles all connection-related logic, including temporary connection
 * line drawing, connection validation, and connection creation. Extracted from
 * NodeGraphicsScene to reduce complexity and improve maintainability.
 */
class ConnectionManager : public QObject
{
    Q_OBJECT

public:
    explicit ConnectionManager(QGraphicsScene* scene, QObject* parent = nullptr);
    virtual ~ConnectionManager();
    
    // Connection drawing state
    bool isDrawingConnection() const { return m_drawingConnection; }
    NodePin* connectionStartPin() const { return m_connectionStartPin; }
    NodeBase* connectionStartNode() const { return m_connectionStartNode; }
    
    // Connection operations
    void startConnection(NodeBase* node, NodePin* pin);
    void updateConnection(const QPointF& scenePos);
    void finishConnection(const QPointF& scenePos);
    void cancelConnection();
    
    // Connection management
    void addConnection(NodeConnection* connection);
    void removeConnection(NodeConnection* connection);
    QList<NodeConnection*> getConnections() const;
    
    // Pin highlighting
    void setHighlightedPin(NodePin* pin);
    NodePin* highlightedPin() const { return m_highlightedPin; }
    void clearPinHighlighting();
    
    // Utility methods
    NodePin* findPinAtPosition(const QPointF& scenePos) const;
    NodePin* findTargetPin(const QPointF& scenePos) const;
    bool canCreateConnection(NodePin* startPin, NodePin* endPin) const;
    void replaceExistingConnection(NodePin* inputPin, NodePin* outputPin);

signals:
    void connectionStarted(NodeBase* node, NodePin* pin);
    void connectionFinished(NodePin* startPin, NodePin* endPin);
    void connectionCancelled();
    void connectionCreated(NodeConnection* connection);
    void connectionRemoved(NodeConnection* connection);

private:
    QGraphicsScene* m_scene;
    
    // Connection drawing state
    bool m_drawingConnection;
    NodePin* m_connectionStartPin;
    NodeBase* m_connectionStartNode;
    NodePin* m_highlightedPin;
    QPointF m_connectionEndPoint;
    QGraphicsPathItem* m_tempConnectionLine;
    
    // Connection tracking
    QList<NodeConnection*> m_connections;
    
    void createTemporaryLine();
    void updateTemporaryLine(const QPointF& endPos);
    void removeTemporaryLine();
    void cleanupConnectionState();
};





