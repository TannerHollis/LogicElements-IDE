#include "stdafx.h"
#include "ConnectionManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../styles/ThemeManager.h"
#include "../utils/Logger.h"
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsPathItem>
#include <QtGui/QPainterPath>
#include <QtWidgets/QGraphicsSceneMouseEvent>

ConnectionManager::ConnectionManager(QGraphicsScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_drawingConnection(false)
    , m_connectionStartPin(nullptr)
    , m_connectionStartNode(nullptr)
    , m_highlightedPin(nullptr)
    , m_tempConnectionLine(nullptr)
{
    if (!m_scene) {
        LOG_ERROR(LogCategory::Connections, "ConnectionManager created with null scene");
    }
}

ConnectionManager::~ConnectionManager()
{
    removeTemporaryLine();
    m_connections.clear();
}

void ConnectionManager::startConnection(NodeBase* node, NodePin* pin)
{
    if (!pin || !m_scene) return;
    
    // If already drawing a connection, try to complete or cancel
    if (m_drawingConnection) {
        if (pin == m_connectionStartPin) {
            cancelConnection();
            return;
        }
        if (m_connectionStartPin && m_connectionStartPin->canConnectTo(pin)) {
            finishConnection(pin->getConnectionPoint());
            return;
        } else {
            cancelConnection();
            // Fall through to start a new connection from this pin
        }
    }
    
    if (!node) {
        node = dynamic_cast<NodeBase*>(pin->parentItem());
    }
    
    LOG_DEBUG_F(LogCategory::Connections, "Starting connection from node: %s pin: %s", 
                node ? node->nodeType().toLocal8Bit().constData() : "unknown",
                pin->name().toLocal8Bit().constData());
    
    m_drawingConnection = true;
    m_connectionStartPin = pin;
    m_connectionStartNode = node;
    
    createTemporaryLine();
    updateTemporaryLine(pin->getConnectionPoint());
    emit connectionStarted(node, pin);
}

void ConnectionManager::updateConnection(const QPointF& scenePos)
{
    if (!m_drawingConnection || !m_tempConnectionLine || !m_connectionStartPin) return;
    
    m_connectionEndPoint = scenePos;
    
    // Check for target pin near cursor to snap line and highlight
    NodePin* targetPin = findTargetPin(scenePos);
    if (targetPin) {
        setHighlightedPin(targetPin);
        updateTemporaryLine(targetPin->getConnectionPoint());
    } else {
        clearPinHighlighting();
        updateTemporaryLine(scenePos);
    }
}

void ConnectionManager::finishConnection(const QPointF& scenePos)
{
    if (!m_drawingConnection || !m_connectionStartPin) {
        cleanupConnectionState();
        return;
    }
    
    LOG_DEBUG_F(LogCategory::Connections, "Finishing connection at scene position: (%f, %f)", 
                scenePos.x(), scenePos.y());
    
    NodePin* targetPin = findTargetPin(scenePos);
    if (!targetPin && m_highlightedPin) {
        targetPin = m_highlightedPin;
    }
    
    if (targetPin && m_connectionStartPin->canConnectTo(targetPin)) {
        LOG_DEBUG_F(LogCategory::Connections, "Creating connection: %s -> %s", 
                    m_connectionStartPin->name().toLocal8Bit().constData(),
                    targetPin->name().toLocal8Bit().constData());
        
        // Normalize pins: startPin is ALWAYS Output, endPin is ALWAYS Input
        NodePin* outPin = (m_connectionStartPin->pinType() == PinType::Output) ? m_connectionStartPin : targetPin;
        NodePin* inPin = (m_connectionStartPin->pinType() == PinType::Input) ? m_connectionStartPin : targetPin;
        
        // Handle existing connections on input pins (replace them)
        if (inPin->isConnected()) {
            replaceExistingConnection(inPin, outPin);
        }
        
        // Create new connection
        NodeConnection* connection = new NodeConnection(outPin, inPin);
        addConnection(connection);
        
        emit connectionFinished(outPin, inPin);
    } else {
        LOG_DEBUG(LogCategory::Connections, "Connection cancelled - no valid target pin");
        emit connectionCancelled();
    }
    
    cleanupConnectionState();
}

void ConnectionManager::cancelConnection()
{
    if (!m_drawingConnection) return;
    
    LOG_DEBUG(LogCategory::Connections, "Connection cancelled");
    cleanupConnectionState();
    emit connectionCancelled();
}

void ConnectionManager::addConnection(NodeConnection* connection)
{
    if (!connection || !m_scene) return;
    
    LOG_DEBUG_F(LogCategory::Connections, "Adding connection to scene");
    
    if (connection->scene() != m_scene) {
        m_scene->addItem(connection);
    }
    if (!m_connections.contains(connection)) {
        m_connections.append(connection);
    }
    
    // Add connection to pins
    if (connection->startPin()) {
        connection->startPin()->addConnection(connection);
    }
    if (connection->endPin()) {
        connection->endPin()->addConnection(connection);
    }
    
    emit connectionCreated(connection);
}

void ConnectionManager::removeConnection(NodeConnection* connection)
{
    if (!connection || !m_scene) return;
    
    LOG_DEBUG_F(LogCategory::Connections, "Removing connection from scene");
    
    // Remove from pins
    if (connection->startPin()) {
        connection->startPin()->removeConnection(connection);
    }
    if (connection->endPin()) {
        connection->endPin()->removeConnection(connection);
    }
    
    // Remove from scene
    if (connection->scene() == m_scene) {
        m_scene->removeItem(connection);
    }
    m_connections.removeAll(connection);
    
    emit connectionRemoved(connection);
    delete connection;
}

QList<NodeConnection*> ConnectionManager::getConnections() const
{
    return m_connections;
}

void ConnectionManager::setHighlightedPin(NodePin* pin)
{
    if (m_highlightedPin != pin) {
        if (m_highlightedPin) {
            m_highlightedPin->setHighlighted(false);
        }
        
        m_highlightedPin = pin;
        
        if (m_highlightedPin) {
            m_highlightedPin->setHighlighted(true);
        }
    }
}

void ConnectionManager::clearPinHighlighting()
{
    if (m_highlightedPin) {
        m_highlightedPin->setHighlighted(false);
        m_highlightedPin = nullptr;
    }
}

NodePin* ConnectionManager::findPinAtPosition(const QPointF& scenePos) const
{
    if (!m_scene) return nullptr;
    
    // First try exact point
    QList<QGraphicsItem*> itemsAtPos = m_scene->items(scenePos);
    for (QGraphicsItem* item : itemsAtPos) {
        NodePin* pin = dynamic_cast<NodePin*>(item);
        if (pin) return pin;
    }
    
    // Radius search (18 pixels tolerance)
    constexpr qreal TOLERANCE = 18.0;
    QRectF searchRect(scenePos.x() - TOLERANCE, scenePos.y() - TOLERANCE, 
                     TOLERANCE * 2.0, TOLERANCE * 2.0);
    QList<QGraphicsItem*> itemsNear = m_scene->items(searchRect);
    NodePin* closestPin = nullptr;
    qreal closestDist = TOLERANCE + 1.0;
    
    for (QGraphicsItem* item : itemsNear) {
        NodePin* pin = dynamic_cast<NodePin*>(item);
        if (pin) {
            qreal dist = QLineF(scenePos, pin->getConnectionPoint()).length();
            if (dist < closestDist) {
                closestDist = dist;
                closestPin = pin;
            }
        }
    }
    
    return closestPin;
}

bool ConnectionManager::canCreateConnection(NodePin* startPin, NodePin* endPin) const
{
    if (!startPin || !endPin) return false;
    
    return startPin->canConnectTo(endPin);
}

void ConnectionManager::replaceExistingConnection(NodePin* inputPin, NodePin* outputPin)
{
    Q_UNUSED(outputPin);
    if (!inputPin) return;
    
    LOG_DEBUG(LogCategory::Connections, "Replacing existing connection to input pin");
    
    QList<NodeConnection*> conns = inputPin->connections();
    QSet<NodeConnection*> seen;
    for (NodeConnection* existingConnection : conns) {
        if (existingConnection && !seen.contains(existingConnection)) {
            seen.insert(existingConnection);
            removeConnection(existingConnection);
        }
    }
}

void ConnectionManager::createTemporaryLine()
{
    if (!m_scene || !m_connectionStartPin) return;
    
    removeTemporaryLine();
    
    m_tempConnectionLine = new QGraphicsPathItem();
    QColor col = m_connectionStartPin->color();
    if (!col.isValid() || col.alpha() == 0) col = ThemeManager::instance()->currentTheme().info();
    QPen pen(col, 2.5, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
    m_tempConnectionLine->setPen(pen);
    m_tempConnectionLine->setBrush(Qt::NoBrush);
    m_tempConnectionLine->setZValue(100);
    m_scene->addItem(m_tempConnectionLine);
}

void ConnectionManager::updateTemporaryLine(const QPointF& endPos)
{
    if (!m_tempConnectionLine || !m_connectionStartPin) return;
    
    QPointF startPos = m_connectionStartPin->getConnectionPoint();
    
    QPointF startTangent = (m_connectionStartPin->pinType() == PinType::Output) 
        ? QPointF(1, 0) : QPointF(-1, 0);
    
    QPointF direction = endPos - startPos;
    qreal distance = qSqrt(direction.x() * direction.x() + direction.y() * direction.y());
    qreal controlOffset = qMin(distance * 0.5, 100.0);
    
    QPointF control1 = startPos + startTangent * controlOffset;
    
    QPointF endTangent = -startTangent;
    if (m_highlightedPin) {
        endTangent = (m_highlightedPin->pinType() == PinType::Output) ? QPointF(1, 0) : QPointF(-1, 0);
    }
    QPointF control2 = endPos + endTangent * controlOffset;
    
    QPainterPath path;
    path.moveTo(startPos);
    path.cubicTo(control1, control2, endPos);
    
    m_tempConnectionLine->setPath(path);
}

void ConnectionManager::removeTemporaryLine()
{
    if (m_tempConnectionLine && m_scene) {
        m_scene->removeItem(m_tempConnectionLine);
        delete m_tempConnectionLine;
        m_tempConnectionLine = nullptr;
    }
}

NodePin* ConnectionManager::findTargetPin(const QPointF& scenePos) const
{
    if (!m_scene || !m_connectionStartPin) return nullptr;
    
    // First try exact point
    QList<QGraphicsItem*> itemsAtPos = m_scene->items(scenePos);
    for (QGraphicsItem* item : itemsAtPos) {
        NodePin* pin = dynamic_cast<NodePin*>(item);
        if (pin && pin != m_connectionStartPin && m_connectionStartPin->canConnectTo(pin)) {
            return pin;
        }
    }
    
    // Radius search (22 pixels tolerance)
    constexpr qreal TOLERANCE = 22.0;
    QRectF searchRect(scenePos.x() - TOLERANCE, scenePos.y() - TOLERANCE, 
                     TOLERANCE * 2.0, TOLERANCE * 2.0);
    QList<QGraphicsItem*> itemsNear = m_scene->items(searchRect);
    
    NodePin* closestPin = nullptr;
    qreal closestDist = TOLERANCE + 1.0;
    
    for (QGraphicsItem* item : itemsNear) {
        NodePin* pin = dynamic_cast<NodePin*>(item);
        if (pin && pin != m_connectionStartPin) {
            if (m_connectionStartPin->canConnectTo(pin)) {
                qreal dist = QLineF(scenePos, pin->getConnectionPoint()).length();
                if (dist < closestDist) {
                    closestDist = dist;
                    closestPin = pin;
                }
            }
        }
    }
    
    return closestPin;
}

void ConnectionManager::cleanupConnectionState()
{
    removeTemporaryLine();
    clearPinHighlighting();
    
    m_drawingConnection = false;
    m_connectionStartPin = nullptr;
    m_connectionStartNode = nullptr;
    m_connectionEndPoint = QPointF();
}





