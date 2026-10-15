#include "stdafx.h"
#include "NodeConnection.h"
#include "NodePin.h"
#include "NodeBase.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/NodeGraph.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtCore/QDebug>

NodeConnection::NodeConnection(NodePin* startPin, NodePin* endPin, QGraphicsItem* parent)
    : QGraphicsPathItem(parent)
    , m_startPin(startPin)
    , m_endPin(endPin)
    , m_width(DEFAULT_WIDTH)
    , m_hovered(false)
    , m_selected(false)
    , m_signalActive(false)
{
    if (!startPin || !endPin) {
        qWarning() << "NodeConnection: Invalid pins provided";
        return;
    }
    
    setupConnection();
}

void NodeConnection::setSignalActive(bool active)
{
    if (m_signalActive != active) {
        m_signalActive = active;
        update();
    }
}

NodeConnection::~NodeConnection()
{
    // Auto-unregister from all graphs tracking this connection
    QList<NodeGraph*> graphs = m_registeredGraphs;
    m_registeredGraphs.clear();
    for (NodeGraph* g : graphs) {
        if (g) {
            g->removeConnection(this);
        }
    }

    if (m_startPin) {
        m_startPin->removeConnection(this);
        m_startPin = nullptr;
    }
    if (m_endPin) {
        m_endPin->removeConnection(this);
        m_endPin = nullptr;
    }
}

void NodeConnection::registerGraph(NodeGraph* graph)
{
    if (graph && !m_registeredGraphs.contains(graph)) {
        m_registeredGraphs.append(graph);
    }
}

void NodeConnection::unregisterGraph(NodeGraph* graph)
{
    m_registeredGraphs.removeAll(graph);
}

void NodeConnection::setColor(const QColor& color)
{
    m_color = color;
    update();
}

void NodeConnection::setWidth(qreal width)
{
    m_width = qMax(1.0, width);
    update();
}

void NodeConnection::updateColor()
{
    m_color = getDefaultColor();
    update();
}

void NodeConnection::removePin(NodePin* pin)
{
    if (pin == m_startPin) {
        m_startPin = nullptr;
    } else if (pin == m_endPin) {
        m_endPin = nullptr;
    }
}

void NodeConnection::updatePath()
{
    if (!m_startPin || !m_endPin) {
        return;
    }
    
    QPainterPath path = createConnectionPath();
    setPath(path);
}

bool NodeConnection::isValid() const
{
    bool hasPins = m_startPin && m_endPin;
    
    if (!hasPins) {
        return false;
    }
    
    // Check basic compatibility without using canConnectTo (which checks for existing connections)
    bool compatibleTypes = m_startPin->pinType() != m_endPin->pinType(); // Different types (input/output)
    bool compatibleDataTypes = isDataTypeCompatible(m_startPin->dataType(), m_endPin->dataType());
    
    return compatibleTypes && compatibleDataTypes;
}

QRectF NodeConnection::boundingRect() const
{
    QRectF rect = path().boundingRect();
    qreal margin = qMax(m_width, HOVER_WIDTH) / 2.0 + 2.0;
    return rect.adjusted(-margin, -margin, margin, margin);
}

QPainterPath NodeConnection::shape() const
{
    QPainterPathStroker stroker;
    stroker.setWidth(qMax(m_width, HOVER_WIDTH));
    return stroker.createStroke(path());
}

void NodeConnection::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)
    
    if (!isValid()) {
        return;
    }
    
    // Debug: Check if path is empty
    QPainterPath currentPath = path();
    if (currentPath.isEmpty()) {
        updatePath();
        currentPath = path();
    }
    
    if (currentPath.isEmpty()) {
        return;
    }
    
    // Determine pen properties based on state
    const auto& theme = ThemeManager::instance()->currentTheme();
    qreal currentWidth = m_width;
    QColor currentColor = getDefaultColor();
    
    if (m_signalActive) {
        currentColor = theme.wireActive;
        currentWidth = 3.5;
    } else if (m_selected) {
        currentWidth = SELECTED_WIDTH;
        currentColor = theme.primaryAccent;
    } else if (m_hovered) {
        currentWidth = HOVER_WIDTH;
        currentColor = currentColor.lighter(120);
    }
    
    // Draw connection line
    painter->setPen(QPen(currentColor, currentWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(currentPath);
}

QVariant NodeConnection::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == QGraphicsItem::ItemSelectedHasChanged) {
        m_selected = value.toBool();
        update();
        
        // Notify the scene about selection change
        if (scene()) {
            NodeGraphicsScene* graphicsScene = qobject_cast<NodeGraphicsScene*>(scene());
            if (graphicsScene) {
                graphicsScene->updateSelection();
            }
        }
    }
    
    return QGraphicsPathItem::itemChange(change, value);
}

void NodeConnection::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = true;
    update();
    QGraphicsPathItem::hoverEnterEvent(event);
}

void NodeConnection::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = false;
    update();
    QGraphicsPathItem::hoverLeaveEvent(event);
}

void NodeConnection::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    qDebug() << "=== NodeConnection::mousePressEvent ===";
    qDebug() << "Button:" << event->button() << "Modifiers:" << event->modifiers();
    qDebug() << "Scene position:" << event->scenePos();
    qDebug() << "Currently selected:" << isSelected();
    
    if (event->button() == Qt::LeftButton) {
        qDebug() << "Left button pressed - setting connection as selected";
        setSelected(true);
        
        // Ensure the view has focus so it can receive key events
        if (scene()) {
            QGraphicsView* view = scene()->views().first();
            if (view) {
                view->setFocus();
            }
        }
        
        event->accept();
    } else {
        QGraphicsPathItem::mousePressEvent(event);
    }
}

void NodeConnection::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Select this connection when right-clicking
    setSelected(true);
    
    // Ensure the view has focus so it can receive key events
    if (scene()) {
        QGraphicsView* view = scene()->views().first();
        if (view) {
            view->setFocus();
        }
    }
    
    // Create context menu
    QMenu contextMenu;
    
    // Add delete action
    QAction* deleteAction = contextMenu.addAction("Delete Connection");
    
    // Show context menu
    QAction* selectedAction = contextMenu.exec(event->screenPos());
    
    if (selectedAction == deleteAction) {
        // Delete this connection
        if (scene()) {
            scene()->removeItem(this);
            delete this;
        }
    }
    
    event->accept();
}

void NodeConnection::setupConnection()
{
    if (!m_startPin || !m_endPin) {
        return;
    }
    
    // Add this connection to both pins
    m_startPin->addConnection(this);
    m_endPin->addConnection(this);
    
    // Set visual properties
    m_color = getDefaultColor();
    setPen(QPen(m_color, m_width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    setBrush(Qt::NoBrush);
    
    // Enable hover events, selection, and context menu
    setAcceptHoverEvents(true);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemIsFocusable, true);
    
    // Set z-order (connections behind nodes)
    setZValue(-1);
    
    // Create initial path
    updatePath();
}

QPainterPath NodeConnection::createConnectionPath() const
{
    if (!m_startPin || !m_endPin) {
        return QPainterPath();
    }
    
    QPointF startPos = m_startPin->getConnectionPoint();
    QPointF endPos = m_endPin->getConnectionPoint();
    
    // Calculate tangents based on pin TYPE (output=right, input=left)
    QPointF startTangent = (m_startPin->pinType() == PinType::Output) 
        ? QPointF(1, 0)   // Output: rightward
        : QPointF(-1, 0); // Input: leftward
        
    QPointF endTangent = (m_endPin->pinType() == PinType::Output) 
        ? QPointF(1, 0)   // Output: rightward
        : QPointF(-1, 0); // Input: leftward
    
    // Control point offset based on distance
    QPointF direction = endPos - startPos;
    qreal distance = qSqrt(direction.x() * direction.x() + direction.y() * direction.y());
    qreal controlOffset = qMin(distance * 0.5, 100.0);
    
    // Calculate control points using proper tangents
    QPointF control1 = startPos + startTangent * controlOffset;
    QPointF control2 = endPos + endTangent * controlOffset;
    
    // Create bezier curve
    QPainterPath path;
    path.moveTo(startPos);
    path.cubicTo(control1, control2, endPos);
    
    return path;
}

QColor NodeConnection::getDefaultColor() const
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    if (m_startPin && m_endPin) {
        // Use the configurable data type color of the pins from ThemeManager
        switch (m_startPin->dataType()) {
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
    
    return theme.textSecondary;
}

bool NodeConnection::isDataTypeCompatible(DataType from, DataType to) const
{
    // All data types are compatible with each other for now
    // This could be made more restrictive if needed
    return true;
}

