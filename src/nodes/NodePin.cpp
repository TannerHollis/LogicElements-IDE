#include "stdafx.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "NodeBase.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/ConnectionManager.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtGui/QPainter>
#include <QtCore/QDebug>

NodePin::NodePin(const QString& name, PinType type, DataType dataType, QGraphicsItem* parent)
    : QObject(nullptr)
    , QGraphicsItem(parent)
    , m_name(name)
    , m_pinType(type)
    , m_dataType(dataType)
    , m_hovered(false)
    , m_selected(false)
    , m_highlighted(false)
    , m_signalActive(false)
{
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setZValue(10);  // Put pins above nodes
    setAcceptHoverEvents(true);
    
    m_color = getDefaultColor();
    updateVisualState();
}

void NodePin::setSignalActive(bool active)
{
    if (m_signalActive != active) {
        m_signalActive = active;
        for (auto* conn : m_connections) {
            if (conn) conn->setSignalActive(active);
        }
        update();
    }
}

NodeBase* NodePin::parentNode() const
{
    return dynamic_cast<NodeBase*>(parentItem());
}

NodePin::~NodePin()
{
    // Notify all connections that this pin is being destroyed
    QList<NodeConnection*> conns = m_connections;
    m_connections.clear();
    for (NodeConnection* connection : conns) {
        if (connection) {
            connection->removePin(this);
        }
    }
}

void NodePin::setColor(const QColor& color)
{
    m_color = color;
    update();
}

void NodePin::setDataType(DataType dataType)
{
    if (m_dataType != dataType) {
        m_dataType = dataType;
        updateVisualState();
        for (NodeConnection* conn : m_connections) {
            if (conn) {
                conn->updateColor();
            }
        }
        update();
        emit dataTypeChanged(dataType);
    }
}

void NodePin::setHovered(bool hovered)
{
    if (m_hovered != hovered) {
        m_hovered = hovered;
        update();
    }
}

void NodePin::setHighlighted(bool highlighted)
{
    if (m_highlighted != highlighted) {
        m_highlighted = highlighted;
        update();
    }
}

bool NodePin::canConnectTo(const NodePin* other) const
{
    if (!other) {
        return false;
    }
    
    // Can't connect to self
    if (other == this) {
        return false;
    }
    
    // Can't connect same pin types (input to input, output to output)
    if (m_pinType == other->m_pinType) {
        return false;
    }

    // Can't connect pins of the same node
    if (parentItem() && other->parentItem() && parentItem() == other->parentItem()) {
        return false;
    }
    
    // Check data type compatibility
    if (!isDataTypeCompatible(m_dataType, other->m_dataType)) {
        return false;
    }

    // Check if identical connection already exists between these two pins
    for (NodeConnection* conn : m_connections) {
        if (!conn) continue;
        if ((conn->startPin() == this && conn->endPin() == other) ||
            (conn->startPin() == other && conn->endPin() == this)) {
            return false;
        }
    }
    
    return true;
}

void NodePin::addConnection(NodeConnection* connection)
{
    if (connection && !m_connections.contains(connection)) {
        m_connections.append(connection);
        updateVisualState();
    }
}

void NodePin::removeConnection(NodeConnection* connection)
{
    if (!connection) return;
    m_connections.removeAll(connection);
    updateVisualState();
}

QRectF NodePin::boundingRect() const
{
    const qreal r = PIN_HOVER_RADIUS + 6.0; // 14.0px radius gives 28x28px box
    if (m_name.isEmpty()) {
        return QRectF(-r, -r, r * 2.0, r * 2.0);
    }

    QFont font("Arial", 8);
    QFontMetrics fm(font);
    qreal textWidth = fm.horizontalAdvance(m_name);
    qreal textHeight = fm.height();
    qreal halfH = qMax(r, textHeight / 2.0 + 2.0);
    const qreal textSpacing = 8.0;

    if (m_pinType == PinType::Input) {
        return QRectF(-r, -halfH, r + PIN_RADIUS + textSpacing + textWidth + 4.0, halfH * 2.0);
    } else {
        qreal totalLeft = PIN_RADIUS + textSpacing + textWidth + 4.0;
        return QRectF(-totalLeft, -halfH, totalLeft + r, halfH * 2.0);
    }
}

QPainterPath NodePin::shape() const
{
    QPainterPath path;
    const qreal r = PIN_HOVER_RADIUS + 6.0; // 14.0px radius circle for easy clicking and dragging
    path.addEllipse(-r, -r, r * 2.0, r * 2.0);
    return path;
}

void NodePin::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)
    
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    qreal radius = (m_hovered || m_highlighted) ? PIN_HOVER_RADIUS : PIN_RADIUS;
    
    // Use proper pin color based on data type and active signal state
    QColor baseColor = getDefaultColor();
    QColor pinColor = m_signalActive ? theme.wireActive : baseColor;
    painter->setBrush(QBrush(pinColor));
    painter->setPen(QPen(m_signalActive ? theme.wireActive.lighter(120) : theme.borderColor.lighter(130), m_signalActive ? 2 : 1));
    
    if (m_pinType == PinType::Input) {
        // Input pins are circles
        painter->drawEllipse(QRectF(-radius, -radius, radius * 2, radius * 2));
    } else {
        // Output pins are squares
        painter->drawRect(QRectF(-radius, -radius, radius * 2, radius * 2));
    }
    
    // Draw connection indicator
    if (isConnected()) {
        painter->setBrush(QBrush(QColor(255, 255, 255, 160)));
        painter->setPen(Qt::NoPen);
        qreal innerRadius = radius * 0.55;
        if (m_pinType == PinType::Input) {
            painter->drawEllipse(QRectF(-innerRadius, -innerRadius, innerRadius * 2, innerRadius * 2));
        } else {
            painter->drawRect(QRectF(-innerRadius, -innerRadius, innerRadius * 2, innerRadius * 2));
        }
    }
    
    // Draw hover / highlight effect
    if (m_hovered || m_highlighted) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(theme.primaryAccent, 3));
        
        if (m_pinType == PinType::Input) {
            painter->drawEllipse(QRectF(-radius, -radius, radius * 2, radius * 2));
        } else {
            painter->drawRect(QRectF(-radius, -radius, radius * 2, radius * 2));
        }
    }
    
    // Draw pin name inside the node with symmetric margins on both input and output
    if (!m_name.isEmpty()) {
        painter->setPen(QPen(theme.textPrimary, 1));
        QFont font("Segoe UI", 8);
        painter->setFont(font);
        QFontMetrics fm(font);
        qreal textWidth = fm.horizontalAdvance(m_name);
        qreal textHeight = fm.height();
        const qreal textSpacing = 8.0;

        QRectF textRect;
        if (m_pinType == PinType::Input) {
            textRect = QRectF(PIN_RADIUS + textSpacing, -textHeight / 2.0, textWidth + 2.0, textHeight);
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, m_name);
        } else {
            textRect = QRectF(-PIN_RADIUS - textSpacing - textWidth - 2.0, -textHeight / 2.0, textWidth + 2.0, textHeight);
            painter->drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, m_name);
        }
    }
}

QVariant NodePin::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == QGraphicsItem::ItemPositionHasChanged) {
        // Store old position for invalidation
        QPointF oldPos = pos();
        
        // Notify connections that pin position changed
        for (NodeConnection* connection : m_connections) {
            connection->updatePath();
        }
        
        // Invalidate the old and new areas with margin
        if (scene()) {
            QRectF oldRect = boundingRect();
            oldRect.adjust(-3, -3, 3, 3); // Increased margin
            oldRect.moveTopLeft(oldPos);
            scene()->invalidate(oldRect);
            
            QRectF newRect = boundingRect();
            newRect.adjust(-3, -3, 3, 3); // Increased margin
            newRect.moveTopLeft(value.toPointF());
            scene()->invalidate(newRect);
            
            // Force immediate update
            scene()->update();
        }
    }
    
    return QGraphicsItem::itemChange(change, value);
}

QPointF NodePin::getConnectionPoint() const
{
    return mapToScene(QPointF(0, 0));
}

QPointF NodePin::getConnectionPoint(const QPointF& direction) const
{
    QPointF center = mapToScene(QPointF(0, 0));
    qreal radius = PIN_RADIUS;
    
    // Calculate point on edge of pin in given direction
    qreal length = qSqrt(direction.x() * direction.x() + direction.y() * direction.y());
    if (length > 0) {
        QPointF normalized = direction / length;
        return center + normalized * radius;
    }
    
    return center;
}

void NodePin::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
        if (nodeScene && nodeScene->isDrawingConnection()) {
            ConnectionManager* cm = nodeScene->connectionManager();
            if (cm->connectionStartPin() == this) {
                cm->cancelConnection();
            } else if (cm->connectionStartPin()->canConnectTo(this)) {
                cm->finishConnection(getConnectionPoint());
            } else {
                cm->cancelConnection();
                NodeBase* parentNode = dynamic_cast<NodeBase*>(parentItem());
                cm->startConnection(parentNode, this);
            }
            event->accept();
            return;
        }

        NodeBase* parentNode = dynamic_cast<NodeBase*>(parentItem());
        if (nodeScene) {
            nodeScene->connectionManager()->startConnection(parentNode, this);
        } else if (parentNode) {
            emit pinClicked(this, event);
        }
        event->accept();
        return;
    }

    QGraphicsItem::mousePressEvent(event);
}

void NodePin::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    if (nodeScene && nodeScene->isDrawingConnection()) {
        nodeScene->connectionManager()->updateConnection(event->scenePos());
        event->accept();
        return;
    }
    QGraphicsItem::mouseMoveEvent(event);
}

void NodePin::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    if (nodeScene && nodeScene->isDrawingConnection()) {
        ConnectionManager* cm = nodeScene->connectionManager();
        if (cm && cm->connectionStartPin()) {
            NodePin* targetPin = cm->findTargetPin(event->scenePos());
            if (!targetPin && cm->highlightedPin()) {
                targetPin = cm->highlightedPin();
            }
            if (targetPin && targetPin != cm->connectionStartPin() && cm->connectionStartPin()->canConnectTo(targetPin)) {
                cm->finishConnection(targetPin->getConnectionPoint());
            } else {
                qreal dist = QLineF(cm->connectionStartPin()->getConnectionPoint(), event->scenePos()).length();
                if (dist > 14.0) {
                    cm->cancelConnection();
                }
            }
        }
        event->accept();
        return;
    }
    QGraphicsItem::mouseReleaseEvent(event);
}

void NodePin::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = true;
    updateVisualState();
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void NodePin::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = false;
    updateVisualState();
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}

void NodePin::updateVisualState()
{
    // Update color based on data type
    m_color = getDefaultColor();
    
    // Update tooltip
    QString tooltip = QString("%1 (%2)").arg(m_name).arg(
        m_pinType == PinType::Input ? "Input" : "Output");
    setToolTip(tooltip);
}

QColor NodePin::getDefaultColor() const
{
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    switch (m_dataType) {
    case DataType::Boolean:
        return theme.pinBool;
    case DataType::Integer:
        return theme.pinInt;
    case DataType::Float:
        return theme.pinFloat;
    case DataType::Complex:
        return theme.pinComplex;
    case DataType::String:
    case DataType::Signal:
    default:
        return theme.textSecondary;
    }
}

bool NodePin::isDataTypeCompatible(DataType from, DataType to) const
{
    // Strict type checking - only same types can connect
    return from == to;
}
