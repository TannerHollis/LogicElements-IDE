#include "stdafx.h"
#include "EventHandler.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../utils/Logger.h"
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtCore/QTimer>

EventHandler::EventHandler(QGraphicsScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_throttleInterval(16) // ~60fps
    , m_throttleTimer(new QTimer(this))
    , m_pendingEvent(nullptr)
    , m_hitTestingCacheEnabled(true)
    , m_eventCount(0)
    , m_dragActive(false)
{
    if (!m_scene) {
        LOG_ERROR(LogCategory::Events, "EventHandler created with null scene");
    }
    
    // Configure throttle timer
    m_throttleTimer->setSingleShot(true);
    connect(m_throttleTimer, &QTimer::timeout, this, &EventHandler::processPendingEvent);
    
    // Start performance timer
    m_performanceTimer.start();
}

void EventHandler::handleMousePress(QGraphicsSceneMouseEvent* event)
{
    QElapsedTimer eventTimer;
    eventTimer.start();
    
    LOG_DEBUG_F(LogCategory::Events, "EventHandler::handleMousePress - Button: %d ScenePos: (%f, %f)", 
                static_cast<int>(event->button()),
                event->scenePos().x(), event->scenePos().y());
    
    // Optimized hit testing
    QGraphicsItem* item = optimizedHitTest(event->scenePos());
    
    if (item) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        NodePin* pin = dynamic_cast<NodePin*>(item);
        
        if (node) {
            emitNodeEvent(node, event->button(), event->modifiers());
        } else if (connection) {
            emitConnectionEvent(connection, event->button());
        } else if (pin) {
            emitPinEvent(pin, event->button());
        }
    } else {
        emitEmptyAreaEvent(event->scenePos(), event->button());
    }
    
    // Update drag state
    updateDragState(event);
    
    // Record performance
    recordEventTime(eventTimer.elapsed());
}

void EventHandler::handleMouseMove(QGraphicsSceneMouseEvent* event)
{
    // Update drag state immediately for zero-latency dragging
    updateDragState(event);
    
    // Emit mouse move signal
    emit mouseMoved(event->scenePos(), event->modifiers());
}

void EventHandler::handleMouseRelease(QGraphicsSceneMouseEvent* event)
{
    QElapsedTimer eventTimer;
    eventTimer.start();
    
    LOG_DEBUG_F(LogCategory::Events, "EventHandler::handleMouseRelease - Button: %d ScenePos: (%f, %f)", 
                static_cast<int>(event->button()),
                event->scenePos().x(), event->scenePos().y());
    
    // Update drag state
    updateDragState(event);
    
    // Emit drag end if drag was active
    if (m_dragActive) {
        emit dragEnded(event->scenePos());
        m_dragActive = false;
    }
    
    // Record performance
    recordEventTime(eventTimer.elapsed());
}

void EventHandler::handleMouseDoubleClick(QGraphicsSceneMouseEvent* event)
{
    QElapsedTimer eventTimer;
    eventTimer.start();
    
    LOG_DEBUG_F(LogCategory::Events, "EventHandler::handleMouseDoubleClick - ScenePos: (%f, %f)", 
                event->scenePos().x(), event->scenePos().y());
    
    // Optimized hit testing
    QGraphicsItem* item = optimizedHitTest(event->scenePos());
    
    if (item) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        if (node) {
            emit nodeDoubleClicked(node);
        }
    }
    
    // Record performance
    recordEventTime(eventTimer.elapsed());
}

void EventHandler::setThrottleInterval(int intervalMs)
{
    m_throttleInterval = qMax(1, intervalMs);
    LOG_DEBUG_F(LogCategory::Events, "Event throttle interval set to: %d ms", m_throttleInterval);
}

void EventHandler::setEventFilter(const QString& eventType, bool enabled)
{
    if (enabled) {
        m_filteredEvents.insert(eventType);
    } else {
        m_filteredEvents.remove(eventType);
    }
    
    LOG_DEBUG_F(LogCategory::Events, "Event filter for %s: %s", 
                eventType.toLocal8Bit().constData(),
                enabled ? "enabled" : "disabled");
}

bool EventHandler::isEventFiltered(const QString& eventType) const
{
    return m_filteredEvents.contains(eventType);
}

double EventHandler::getAverageEventTime() const
{
    if (m_eventTimes.isEmpty()) {
        return 0.0;
    }
    
    qint64 total = 0;
    for (qint64 time : m_eventTimes) {
        total += time;
    }
    
    return static_cast<double>(total) / m_eventTimes.size();
}

void EventHandler::resetPerformanceStats()
{
    m_eventCount = 0;
    m_eventTimes.clear();
    m_performanceTimer.restart();
    LOG_DEBUG(LogCategory::Events, "Performance stats reset");
}

QGraphicsItem* EventHandler::optimizedHitTest(const QPointF& scenePos)
{
    // Check cache first
    if (m_hitTestingCacheEnabled) {
        QGraphicsItem* cachedItem = getCachedHitTest(scenePos);
        if (cachedItem) {
            return cachedItem;
        }
    }
    
    // Perform actual hit test
    QGraphicsItem* item = m_scene->itemAt(scenePos, QTransform());
    
    // Update cache
    if (m_hitTestingCacheEnabled) {
        updateHitTestCache(scenePos, item);
    }
    
    return item;
}

void EventHandler::updateHitTestCache(const QPointF& scenePos, QGraphicsItem* item)
{
    // Round position to reduce cache size
    QPointF roundedPos(qRound(scenePos.x()), qRound(scenePos.y()));
    m_hitTestCache[roundedPos] = item;
    
    // Clear old cache entries periodically
    if (m_cacheTimer.elapsed() > CACHE_DURATION_MS) {
        clearHitTestCache();
        m_cacheTimer.restart();
    }
}

QGraphicsItem* EventHandler::getCachedHitTest(const QPointF& scenePos)
{
    QPointF roundedPos(qRound(scenePos.x()), qRound(scenePos.y()));
    return m_hitTestCache.value(roundedPos, nullptr);
}

void EventHandler::clearHitTestCache()
{
    m_hitTestCache.clear();
}

bool EventHandler::shouldThrottleEvent() const
{
    return m_throttleTimer->isActive();
}

void EventHandler::processPendingEvent()
{
    if (!m_pendingEvent) {
        return;
    }
    
    // Process the pending event
    handleMouseMove(m_pendingEvent);
    
    delete m_pendingEvent;
    m_pendingEvent = nullptr;
}

void EventHandler::recordEventTime(qint64 timeMs)
{
    m_eventCount++;
    m_eventTimes.append(timeMs);
    
    // Keep only recent samples
    if (m_eventTimes.size() > MAX_SAMPLES) {
        m_eventTimes.removeFirst();
    }
}

void EventHandler::emitNodeEvent(NodeBase* node, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    LOG_DEBUG_F(LogCategory::Events, "Node clicked: %s Button: %d Modifiers: %d", 
                node->nodeType().toLocal8Bit().constData(),
                static_cast<int>(button),
                static_cast<int>(modifiers));
    
    emit nodeClicked(node, button, modifiers);
}

void EventHandler::emitConnectionEvent(NodeConnection* connection, Qt::MouseButton button)
{
    LOG_DEBUG_F(LogCategory::Events, "Connection clicked Button: %d", static_cast<int>(button));
    emit connectionClicked(connection, button);
}

void EventHandler::emitPinEvent(NodePin* pin, Qt::MouseButton button)
{
    LOG_DEBUG_F(LogCategory::Events, "Pin clicked: %s Button: %d", 
                pin->name().toLocal8Bit().constData(),
                static_cast<int>(button));
    
    emit pinClickedByEventHandler(pin, button);
}

void EventHandler::emitEmptyAreaEvent(QPointF scenePos, Qt::MouseButton button)
{
    LOG_DEBUG_F(LogCategory::Events, "Empty area clicked at: (%f, %f) Button: %d", 
                scenePos.x(), scenePos.y(),
                static_cast<int>(button));
    
    emit emptyAreaClicked(scenePos, button);
}

void EventHandler::updateDragState(QGraphicsSceneMouseEvent* event)
{
    QPointF currentPos = event->scenePos();
    
    if (event->buttons() & Qt::LeftButton) {
        if (!m_dragActive) {
            // Start drag
            m_dragActive = true;
            m_dragStartPos = currentPos;
            emit dragStarted(currentPos);
        } else {
            // Continue drag
            emit dragMoved(currentPos);
        }
        m_lastMousePos = currentPos;
    } else {
        if (m_dragActive) {
            // End drag
            m_dragActive = false;
            emit dragEnded(currentPos);
        }
    }
}





