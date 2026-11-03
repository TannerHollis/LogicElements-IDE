#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/ConnectionManager.h"
#include "../utils/Logger.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>
#include <QtCore/QUuid>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include "../boards/BoardProfile.h"
#include "../models/NodeGraph.h"
#include "../utils/HelpManager.h"

NodeBase::NodeBase(const QString& nodeType, QGraphicsItem* parent)
    : QObject(nullptr)
    , QGraphicsItem(parent)
    , m_nodeType(nodeType)
    , m_nodeId(QUuid::createUuid().toString())
    , m_title(nodeType)
    , m_hovered(false)
    , m_selected(false)
    , m_dragging(false)
    , m_titleHeight(TITLE_HEIGHT)
    , m_pinSpacing(PIN_SPACING)
    , m_drawingConnection(false)
    , m_connectionStartPin(nullptr)
{
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setAcceptHoverEvents(true);
    
    m_backgroundColor = getDefaultBackgroundColor();
    m_borderColor = getDefaultBorderColor();
    
    setupNode();
    updateNodeSize();
    layoutPins();
    
    // Set rich HTML tooltip with element title, pins, parameters and F1 hint
    setToolTip(HelpManager::generateRichTooltip(m_nodeType));
}

NodeBase::~NodeBase()
{
    // Remove all pins
    qDeleteAll(m_inputPins);
    qDeleteAll(m_outputPins);
    m_inputPins.clear();
    m_outputPins.clear();
}

void NodeBase::setBackgroundColor(const QColor& color)
{
    m_backgroundColor = color;
    update();
}

void NodeBase::setBorderColor(const QColor& color)
{
    m_borderColor = color;
    update();
}

void NodeBase::setTitle(const QString& title)
{
    m_title = title;
    updateNodeSize();
    layoutPins();
    update();
}

void NodeBase::addInputPin(const QString& name, DataType dataType)
{
    NodePin* pin = new NodePin(name, PinType::Input, dataType, this);
    m_inputPins.append(pin);
    
    // Connect pin signals
    connect(pin, &NodePin::pinClicked, this, &NodeBase::onPinClicked);
    connect(pin, &NodePin::dataTypeChanged, this, &NodeBase::onPinDataTypeChanged);
    
    updateNodeSize();
    layoutPins();
}

void NodeBase::addOutputPin(const QString& name, DataType dataType)
{
    NodePin* pin = new NodePin(name, PinType::Output, dataType, this);
    m_outputPins.append(pin);
    
    // Connect pin signals
    connect(pin, &NodePin::pinClicked, this, &NodeBase::onPinClicked);
    connect(pin, &NodePin::dataTypeChanged, this, &NodeBase::onPinDataTypeChanged);
    
    updateNodeSize();
    layoutPins();
}

void NodeBase::clearPins()
{
    for (NodePin* pin : m_inputPins) {
        if (pin) {
            if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto conns = pin->connections();
                for (NodeConnection* conn : conns) {
                    if (conn) ngs->removeConnection(conn);
                }
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    }
    m_inputPins.clear();

    for (NodePin* pin : m_outputPins) {
        if (pin) {
            if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto conns = pin->connections();
                for (NodeConnection* conn : conns) {
                    if (conn) ngs->removeConnection(conn);
                }
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    }
    m_outputPins.clear();
    updateNodeSize();
    layoutPins();
}

NodePin* NodeBase::getInputPin(const QString& name) const
{
    for (NodePin* pin : m_inputPins) {
        if (pin->name().compare(name, Qt::CaseInsensitive) == 0) {
            return pin;
        }
    }
    return nullptr;
}

NodePin* NodeBase::getOutputPin(const QString& name) const
{
    for (NodePin* pin : m_outputPins) {
        if (pin->name().compare(name, Qt::CaseInsensitive) == 0) {
            return pin;
        }
    }
    return nullptr;
}

NodePin* NodeBase::getPinByName(const QString& name, PinType pinType) const
{
    if (pinType == PinType::Input) {
        return getInputPin(name);
    } else {
        return getOutputPin(name);
    }
}

// Note: Property variables (@VAR binding) and SER/Event Recorder layer properties
// are implemented in NodeBase_Properties.cpp.

QRectF NodeBase::boundingRect() const
{
    return QRectF(0, 0, m_nodeSize.width(), m_nodeSize.height());
}

// NodeBase::paint() and drawElementWatermark() are implemented in NodeBase_Paint.cpp

QVariant NodeBase::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == QGraphicsItem::ItemPositionChange && scene()) {
        if (auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene())) {
            if (ngScene->snapToGrid()) {
                return ngScene->snapToGrid(value.toPointF());
            }
        }
        return value;
    }

    if (change == QGraphicsItem::ItemPositionHasChanged) {
        // Store old position for invalidation
        QPointF oldPos = pos();
        
        // Notify connections that node position changed
        for (NodePin* pin : m_inputPins) {
            for (NodeConnection* connection : pin->connections()) {
                connection->updatePath();
            }
        }
        for (NodePin* pin : m_outputPins) {
            for (NodeConnection* connection : pin->connections()) {
                connection->updatePath();
            }
        }
        
        // Invalidate the old and new areas with margin
        if (scene()) {
            QRectF oldRect = boundingRect();
            oldRect.adjust(-5, -5, 5, 5); // Increased margin
            oldRect.moveTopLeft(oldPos);
            scene()->update(oldRect);
            
            QRectF newRect = boundingRect();
            newRect.adjust(-5, -5, 5, 5); // Increased margin
            newRect.moveTopLeft(value.toPointF());
            scene()->update(newRect);
        }
    } else if (change == QGraphicsItem::ItemSelectedHasChanged) {
        m_selected = value.toBool();
        emit selectionChanged(this);
        
        // Repaint local bounding rect for selection changes
        if (scene()) {
            QRectF rect = boundingRect();
            rect.adjust(-5, -5, 5, 5); // Margin for selection border
            rect.moveTopLeft(pos());
            scene()->update(rect);
        }
        update();
    }
    
    return QGraphicsItem::itemChange(change, value);
}

QPointF NodeBase::getInputPinPosition(const QString& pinName) const
{
    NodePin* pin = getInputPin(pinName);
    if (pin) {
        return pin->pos();
    }
    return QPointF();
}

QPointF NodeBase::getOutputPinPosition(const QString& pinName) const
{
    NodePin* pin = getOutputPin(pinName);
    if (pin) {
        return pin->pos();
    }
    return QPointF();
}

bool NodeBase::validateConnections() const
{
    // Check if all required input pins are connected
    for (NodePin* pin : m_inputPins) {
        if (!pin->isConnected()) {
            // TODO: Check if pin is required
            // For now, assume all pins are optional
        }
    }
    
    return true;
}

void NodeBase::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    LOG_DEBUG_F(LogCategory::Events, "=== NodeBase::mousePressEvent ===");
    LOG_DEBUG_F(LogCategory::Events, "Node: %s Button: %d Modifiers: %d", 
                nodeType().toLocal8Bit().constData(), 
                static_cast<int>(event->button()), 
                static_cast<int>(event->modifiers()));
    LOG_DEBUG_F(LogCategory::Events, "Local position: %s Scene position: %s", 
                QString("(%1, %2)").arg(event->pos().x()).arg(event->pos().y()).toLocal8Bit().constData(),
                QString("(%1, %2)").arg(event->scenePos().x()).arg(event->scenePos().y()).toLocal8Bit().constData());
    LOG_DEBUG_F(LogCategory::Events, "Node position: %s Node selected: %s", 
                QString("(%1, %2)").arg(pos().x()).arg(pos().y()).toLocal8Bit().constData(),
                isSelected() ? "true" : "false");
    
    if (event->button() == Qt::LeftButton) {
        // Reset any previous connection state
        m_drawingConnection = false;
        m_connectionStartPin = nullptr;
        
        // Check if clicking on a pin
        NodePin* pin = getPinAtPosition(event->pos());
        if (pin) {
            NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
            if (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal) {
                // In overlay modes (SER, Event Recorder L1-L3), wire connection creation is prohibited
                event->accept();
                return;
            }
            if (nodeScene && nodeScene->isDrawingConnection()) {
                ConnectionManager* cm = nodeScene->connectionManager();
                if (cm->connectionStartPin() == pin) {
                    cm->cancelConnection();
                } else if (cm->connectionStartPin()->canConnectTo(pin)) {
                    cm->finishConnection(pin->getConnectionPoint());
                } else {
                    cm->cancelConnection();
                    cm->startConnection(this, pin);
                }
                event->accept();
                return;
            }
            
            LOG_DEBUG_F(LogCategory::Events, "Pin clicked: %s - Starting connection drawing", 
                        pin->name().toLocal8Bit().constData());
            m_drawingConnection = true;
            m_connectionStartPin = pin;
            if (nodeScene) {
                nodeScene->connectionManager()->startConnection(this, pin);
            } else {
                emit connectionStarted(this, pin);
            }
            event->accept();
            return;
        }
        
        LOG_DEBUG(LogCategory::Events, "Node body clicked - enabling dragging");
        // For node clicks, call parent mousePressEvent to enable dragging
        // The scene's selection logic will handle selection properly
        QGraphicsItem::mousePressEvent(event);
    } else {
        QGraphicsItem::mousePressEvent(event);
    }
}

void NodeBase::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    if (nodeScene && nodeScene->isDrawingConnection()) {
        nodeScene->connectionManager()->updateConnection(event->scenePos());
        event->accept();
        return;
    }
    
    if (m_drawingConnection) {
        event->accept();
    } else {
        QGraphicsItem::mouseMoveEvent(event);
    }
}

void NodeBase::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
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

void NodeBase::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = true;
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void NodeBase::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = false;
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}

void NodeBase::setupNode()
{
    // Override in derived classes to add specific pins and properties
}

void NodeBase::updateNodeSize()
{
    qreal width = MIN_WIDTH;
    qreal height = MIN_HEIGHT;
    
    // Calculate width based on title length
    QFontMetrics metrics(QFont("Arial", 10, QFont::Bold));
    qreal titleWidth = metrics.horizontalAdvance(m_title) + 24;
    width = qMax(width, titleWidth);
    
    // Calculate width based on pin labels so input and output text never overlap
    QFontMetrics pinFontMetrics(QFont("Arial", 8));
    qreal maxInWidth = 0;
    for (NodePin* pin : m_inputPins) {
        if (pin && !pin->name().isEmpty()) {
            maxInWidth = qMax(maxInWidth, static_cast<qreal>(pinFontMetrics.horizontalAdvance(pin->name())));
        }
    }
    qreal maxOutWidth = 0;
    for (NodePin* pin : m_outputPins) {
        if (pin && !pin->name().isEmpty()) {
            maxOutWidth = qMax(maxOutWidth, static_cast<qreal>(pinFontMetrics.horizontalAdvance(pin->name())));
        }
    }
    // Pin margin: PIN_RADIUS (6.0) + textSpacing (8.0) = 14.0 from left and right edges
    // Center gap between input and output text: 20.0
    qreal labelsWidth = 14.0 + maxInWidth + 20.0 + maxOutWidth + 14.0;
    width = qMax(width, labelsWidth);
    
    // Calculate height based on number of pins
    int maxPins = qMax(m_inputPins.size(), m_outputPins.size());
    qreal pinHeight = maxPins * m_pinSpacing;
    height = qMax(height, m_titleHeight + pinHeight + 20);
    
    QSizeF newSize(width, height);
    if (m_nodeSize != newSize) {
        prepareGeometryChange();
        m_nodeSize = newSize;
        layoutPins();
        update();
    }
}

void NodeBase::layoutPins()
{
    qreal pinY = m_titleHeight + 10;
    
    // Layout input pins on the left
    for (int i = 0; i < m_inputPins.size(); ++i) {
        NodePin* pin = m_inputPins[i];
        QPointF pinPos(0, pinY + i * m_pinSpacing);
        pin->setPos(pinPos);
        for (NodeConnection* conn : pin->connections()) {
            if (conn) conn->updatePath();
        }
    }
    
    // Layout output pins on the right
    for (int i = 0; i < m_outputPins.size(); ++i) {
        NodePin* pin = m_outputPins[i];
        QPointF pinPos(m_nodeSize.width(), pinY + i * m_pinSpacing);
        pin->setPos(pinPos);
        for (NodeConnection* conn : pin->connections()) {
            if (conn) conn->updatePath();
        }
    }
}

void NodeBase::updateVisualState()
{
    update();
}

NodePin* NodeBase::getPinAtPosition(const QPointF& position) const
{
    // Radial distance check centered exactly on each pin's local position (pin->pos())
    constexpr qreal HIT_TOLERANCE = 14.0;
    for (NodePin* pin : m_inputPins) {
        if (QLineF(position, pin->pos()).length() <= HIT_TOLERANCE) {
            return pin;
        }
    }
    for (NodePin* pin : m_outputPins) {
        if (QLineF(position, pin->pos()).length() <= HIT_TOLERANCE) {
            return pin;
        }
    }
    return nullptr;
}

// Note: contextMenuEvent extracted to NodeBase_ContextMenu.cpp

void NodeBase::onPinClicked(NodePin* pin, QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
        if (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal) {
            // In overlay modes (SER, Event Recorder L1-L3), connection drawing is prohibited
            return;
        }
        if (nodeScene && nodeScene->isDrawingConnection()) {
            ConnectionManager* cm = nodeScene->connectionManager();
            if (cm->connectionStartPin() == pin) {
                cm->cancelConnection();
            } else if (cm->connectionStartPin()->canConnectTo(pin)) {
                cm->finishConnection(pin->getConnectionPoint());
            } else {
                cm->cancelConnection();
                cm->startConnection(this, pin);
            }
            return;
        }

        m_drawingConnection = true;
        m_connectionStartPin = pin;
        LOG_DEBUG_F(LogCategory::Events, "Connection started from pin: %s", 
                    pin->name().toLocal8Bit().constData());
        if (nodeScene) {
            nodeScene->connectionManager()->startConnection(this, pin);
        } else {
            emit connectionStarted(this, pin);
        }
    }
}

void NodeBase::onPinDataTypeChanged(DataType newDataType)
{
    // Update connections when pin data type changes
    NodePin* pin = qobject_cast<NodePin*>(sender());
    if (pin) {
        LOG_DEBUG_F(LogCategory::Connections, "Pin data type changed to: %d checking connections...", 
                    static_cast<int>(newDataType));
        
        // Get a copy of connections to avoid modifying the list while iterating
        QList<NodeConnection*> connections = pin->connections();
        LOG_DEBUG_F(LogCategory::Connections, "Found %d connections to check", connections.size());
        
        for (NodeConnection* connection : connections) {
            if (!connection) continue;
            NodePin* otherPin = (connection->startPin() == pin) ? connection->endPin() : connection->startPin();
            
            if (otherPin) {
                LOG_DEBUG(LogCategory::Connections, "Checking connection compatibility...");
                // Check if the connection data type is still compatible
                if (!pin->isDataTypeCompatible(newDataType, otherPin->dataType())) {
                    LOG_WARNING(LogCategory::Connections, "Connection is no longer compatible, breaking it");
                    if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                        ngs->removeConnection(connection);
                    } else {
                        pin->removeConnection(connection);
                        otherPin->removeConnection(connection);
                        if (scene()) {
                            scene()->removeItem(connection);
                        }
                        delete connection;
                    }
                } else {
                    LOG_DEBUG(LogCategory::Connections, "Connection is still compatible, updating path and color");
                    connection->updateColor();
                    connection->updatePath();
                }
            }
        }
    }
}

QColor NodeBase::getDefaultBackgroundColor() const
{
    return ThemeManager::instance()->currentTheme().surfaceBg;
}

QColor NodeBase::getDefaultBorderColor() const
{
    return ThemeManager::instance()->currentTheme().borderColor;
}

// Note: Gate & arithmetic operation quick-switching, data types, arity,
// and syncConfiguration are implemented in NodeBase_Properties.cpp.

// Note: serializeToJson extracted to NodeBase_Serialization.cpp
