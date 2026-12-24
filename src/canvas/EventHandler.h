#pragma once

#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QObject>
#include <QtCore/QTimer>
#include <QtCore/QPointF>
#include <QtCore/QElapsedTimer>
#include <QtWidgets/QGraphicsSceneMouseEvent>

class NodeBase;
class NodePin;
class NodeConnection;
class QGraphicsScene;
class QGraphicsItem;

/**
 * @brief Optimized event handler for NodeGraphicsScene
 * 
 * This class handles mouse events efficiently by reducing redundant processing,
 * implementing event throttling, and optimizing hit testing. Extracted from
 * NodeGraphicsScene to improve performance and reduce complexity.
 */
class EventHandler : public QObject
{
    Q_OBJECT

public:
    explicit EventHandler(QGraphicsScene* scene, QObject* parent = nullptr);
    virtual ~EventHandler() = default;
    
    // Event processing
    void handleMousePress(QGraphicsSceneMouseEvent* event);
    void handleMouseMove(QGraphicsSceneMouseEvent* event);
    void handleMouseRelease(QGraphicsSceneMouseEvent* event);
    void handleMouseDoubleClick(QGraphicsSceneMouseEvent* event);
    
    // Event throttling
    void setThrottleInterval(int intervalMs);
    int throttleInterval() const { return m_throttleInterval; }
    
    // Event filtering
    void setEventFilter(const QString& eventType, bool enabled);
    bool isEventFiltered(const QString& eventType) const;
    
    // Performance monitoring
    int getEventCount() const { return m_eventCount; }
    double getAverageEventTime() const;
    void resetPerformanceStats();

signals:
    void nodeClicked(NodeBase* node, Qt::MouseButton button, Qt::KeyboardModifiers modifiers);
    void nodeDoubleClicked(NodeBase* node);
    void connectionClicked(NodeConnection* connection, Qt::MouseButton button);
    void pinClickedByEventHandler(NodePin* pin, Qt::MouseButton button);
    void emptyAreaClicked(QPointF scenePos, Qt::MouseButton button);
    void mouseMoved(QPointF scenePos, Qt::KeyboardModifiers modifiers);
    void dragStarted(QPointF scenePos);
    void dragMoved(QPointF scenePos);
    void dragEnded(QPointF scenePos);

private:
    QGraphicsScene* m_scene;
    
    // Event throttling
    int m_throttleInterval;
    QTimer* m_throttleTimer;
    QGraphicsSceneMouseEvent* m_pendingEvent;
    
    // Event filtering
    QSet<QString> m_filteredEvents;
    
    // Performance monitoring
    int m_eventCount;
    QElapsedTimer m_performanceTimer;
    QList<qint64> m_eventTimes;
    static const int MAX_SAMPLES = 100;
    
    // Drag state
    bool m_dragActive;
    QPointF m_dragStartPos;
    QPointF m_lastMousePos;
    
    // Helper methods
    bool shouldThrottleEvent() const;
    void processPendingEvent();
    void recordEventTime(qint64 timeMs);
    void emitNodeEvent(NodeBase* node, Qt::MouseButton button, Qt::KeyboardModifiers modifiers);
    void emitConnectionEvent(NodeConnection* connection, Qt::MouseButton button);
    void emitPinEvent(NodePin* pin, Qt::MouseButton button);
    void emitEmptyAreaEvent(QPointF scenePos, Qt::MouseButton button);
    void updateDragState(QGraphicsSceneMouseEvent* event);
};





