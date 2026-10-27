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

void NodeBase::setProperty(const QString& name, const QVariant& value)
{
    if (value.typeId() == QMetaType::QString) {
        QString str = value.toString().trimmed();
        if ((str.startsWith('@') || str.startsWith('$')) && str.length() > 1) {
            m_propertyVariables[name] = str.mid(1);
        } else {
            m_propertyVariables.remove(name);
        }
    } else {
        m_propertyVariables.remove(name);
    }

    m_properties[name] = value;
    emit propertyChanged(name, value);
}

QVariant NodeBase::getProperty(const QString& name, const QVariant& defaultValue) const
{
    // 1. Check explicit binding
    if (m_propertyVariables.contains(name)) {
        QString varName = m_propertyVariables.value(name).trimmed();
        if (varName.startsWith('@') || varName.startsWith('$')) {
            varName = varName.mid(1);
        }
        if (VariableManager* vm = VariableManager::instance()) {
            if (VariableDefinition* def = vm->getVariableByName(varName)) {
                QVariant val = def->currentValue();
                if (!val.isValid() || (val.typeId() == QMetaType::QString && val.toString().isEmpty())) {
                    val = def->defaultValue();
                }
                if (val.isValid()) return val;
            }
        }
    }

    // 2. Check if literal property is a variable reference (e.g. "@SETPOINT")
    QVariant rawVal = m_properties.value(name);
    if (rawVal.isValid() && rawVal.typeId() == QMetaType::QString) {
        QString str = rawVal.toString().trimmed();
        if ((str.startsWith('@') || str.startsWith('$')) && str.length() > 1) {
            QString varName = str.mid(1);
            if (VariableManager* vm = VariableManager::instance()) {
                if (VariableDefinition* def = vm->getVariableByName(varName)) {
                    QVariant val = def->currentValue();
                    if (!val.isValid() || (val.typeId() == QMetaType::QString && val.toString().isEmpty())) {
                        val = def->defaultValue();
                    }
                    if (val.isValid()) return val;
                }
            }
        }
    }

    return rawVal.isValid() ? rawVal : defaultValue;
}

void NodeBase::setPropertyVariable(const QString& propertyName, const QString& variableName)
{
    QString vName = variableName.trimmed();
    if (vName.startsWith('@') || vName.startsWith('$')) {
        vName = vName.mid(1);
    }
    if (vName.isEmpty()) {
        m_propertyVariables.remove(propertyName);
    } else {
        m_propertyVariables[propertyName] = vName;
        m_properties[propertyName] = "@" + vName;
    }
    emit propertyChanged(propertyName, getProperty(propertyName));
}

void NodeBase::clearPropertyVariable(const QString& propertyName)
{
    m_propertyVariables.remove(propertyName);
    QVariant cur = m_properties.value(propertyName);
    if (cur.typeId() == QMetaType::QString) {
        QString s = cur.toString().trimmed();
        if (s.startsWith('@') || s.startsWith('$')) {
            QString vName = s.mid(1);
            QVariant resolved;
            if (VariableManager* vm = VariableManager::instance()) {
                if (VariableDefinition* def = vm->getVariableByName(vName)) {
                    resolved = def->currentValue();
                    if (!resolved.isValid() || (resolved.typeId() == QMetaType::QString && resolved.toString().isEmpty())) {
                        resolved = def->defaultValue();
                    }
                }
            }
            if (resolved.isValid()) {
                m_properties[propertyName] = resolved;
            } else {
                m_properties.remove(propertyName);
            }
        }
    }
    emit propertyChanged(propertyName, getProperty(propertyName));
}

bool NodeBase::hasPropertyVariable(const QString& propertyName) const
{
    if (m_propertyVariables.contains(propertyName)) return true;
    QVariant v = m_properties.value(propertyName);
    if (v.typeId() == QMetaType::QString) {
        QString s = v.toString().trimmed();
        return (s.startsWith('@') || s.startsWith('$')) && s.length() > 1;
    }
    return false;
}

QString NodeBase::getPropertyVariable(const QString& propertyName) const
{
    if (m_propertyVariables.contains(propertyName)) {
        return m_propertyVariables.value(propertyName);
    }
    QVariant v = m_properties.value(propertyName);
    if (v.typeId() == QMetaType::QString) {
        QString s = v.toString().trimmed();
        if ((s.startsWith('@') || s.startsWith('$')) && s.length() > 1) {
            return s.mid(1);
        }
    }
    return QString();
}

void NodeBase::setPropertyVariableBindings(const QMap<QString, QString>& bindings)
{
    m_propertyVariables = bindings;
}

bool NodeBase::isSerEnabled() const
{
    return getProperty("ser", false).toBool() || getProperty("serEnabled", false).toBool();
}

void NodeBase::setSerEnabled(bool enabled)
{
    setProperty("ser", enabled);
    setProperty("serEnabled", enabled);
    update();
}

QString NodeBase::serTrigger() const
{
    QString t = getProperty("serTrigger").toString().trimmed();
    if (t.isEmpty()) t = getProperty("ser_trigger", "rising").toString().trimmed();
    return t.isEmpty() ? "rising" : t.toLower();
}

void NodeBase::setSerTrigger(const QString& trigger)
{
    QString t = trigger.toLower().trimmed();
    setProperty("serTrigger", t);
    setProperty("ser_trigger", t);
    update();
}

bool NodeBase::isEventRecEnabled() const
{
    return eventRecLevelsMask() != 0 || getProperty("eventRecEnabled", false).toBool() || getProperty("event_rec_enabled", false).toBool();
}

void NodeBase::setEventRecEnabled(bool enabled)
{
    if (!enabled) {
        setEventRecLevelsMask(0);
    } else {
        if (eventRecLevelsMask() == 0) {
            setEventRecLevelsMask(1); // default level 1
        }
    }
}

uint8_t NodeBase::eventRecLevelsMask() const
{
    if (m_properties.contains("event_rec_levels_mask")) {
        return static_cast<uint8_t>(m_properties["event_rec_levels_mask"].toUInt());
    }
    if (getProperty("eventRecEnabled", false).toBool() || getProperty("event_rec_enabled", false).toBool()) {
        int lvl = getProperty("eventRecLevel", 1).toInt();
        if (lvl >= 1 && lvl <= 3) return static_cast<uint8_t>(1 << (lvl - 1));
        return 1;
    }
    return 0;
}

void NodeBase::setEventRecLevelsMask(uint8_t mask)
{
    setProperty("event_rec_levels_mask", mask);
    setProperty("eventRecEnabled", mask != 0);
    setProperty("event_rec_enabled", mask != 0);
    for (int l = 1; l <= 3; ++l) {
        if (mask & (1 << (l - 1))) {
            setProperty("eventRecLevel", l);
            break;
        }
    }
    update();
}

bool NodeBase::isEventRecEnabledForLevel(int level) const
{
    if (level < 1 || level > 3) return false;
    return (eventRecLevelsMask() & (1 << (level - 1))) != 0;
}

void NodeBase::setEventRecLevelEnabled(int level, bool enabled)
{
    if (level < 1 || level > 3) return;
    uint8_t mask = eventRecLevelsMask();
    if (enabled) {
        mask |= static_cast<uint8_t>(1 << (level - 1));
    } else {
        mask &= static_cast<uint8_t>(~(1 << (level - 1)));
    }
    setEventRecLevelsMask(mask);
}

QList<int> NodeBase::eventRecLevels() const
{
    QList<int> res;
    uint8_t mask = eventRecLevelsMask();
    for (int l = 1; l <= 3; ++l) {
        if (mask & (1 << (l - 1))) res.append(l);
    }
    return res;
}

int NodeBase::eventRecLevel() const
{
    QList<int> lvls = eventRecLevels();
    if (!lvls.isEmpty()) return lvls.first();
    return getProperty("eventRecLevel", 1).toInt();
}

void NodeBase::setEventRecLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    setEventRecLevelsMask(static_cast<uint8_t>(1 << (level - 1)));
}

bool NodeBase::isEventRecTrigger() const
{
    return getProperty("eventRecTrigger", false).toBool() || getProperty("event_rec_trigger", false).toBool();
}

void NodeBase::setEventRecTrigger(bool trigger)
{
    setProperty("eventRecTrigger", trigger);
    setProperty("event_rec_trigger", trigger);
    update();
}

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

bool NodeBase::isBooleanGate() const
{
    QString t = m_nodeType.toUpper();
    return t == "AND" || t == "OR" || t == "XOR" || t == "NAND" || t == "NOR";
}

bool NodeBase::isArithmeticOp() const
{
    QString t = m_nodeType.toUpper();
    return t == "ADD" || t == "SUBTRACT" || t == "SUB" ||
           t == "MULTIPLY" || t == "MUL" ||
           t == "DIVIDE" || t == "DIV" ||
           t == "MIN" || t == "MAX";
}

bool NodeBase::isComparator() const
{
    QString t = m_nodeType.toUpper();
    return t.startsWith("CMP_") || t == "CMP" || t == "COMPARE";
}

void NodeBase::switchOperation(const QString& targetType)
{
    QString t = targetType.toUpper();
    if (m_nodeType.toUpper() == t) return;

    m_nodeType = targetType;
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (t == "AND") { setTitle("AND"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "OR") { setTitle("OR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "XOR") { setTitle("XOR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "NAND") { setTitle("NAND"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "NOR") { setTitle("NOR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "ADD") { setTitle("ADD (+)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "SUBTRACT" || t == "SUB") { m_nodeType = "SUBTRACT"; setTitle("SUB (-)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MULTIPLY" || t == "MUL") { m_nodeType = "MULTIPLY"; setTitle("MUL (*)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "DIVIDE" || t == "DIV") { m_nodeType = "DIVIDE"; setTitle("DIV (/)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MIN") { setTitle("MIN"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MAX") { setTitle("MAX"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_GT") { setTitle("CMP (>)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_LT") { setTitle("CMP (<)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_GE") { setTitle("CMP (>=)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_LE") { setTitle("CMP (<=)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_EQ") { setTitle("CMP (==)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_NE") { setTitle("CMP (!=)"); setBackgroundColor(theme.surfaceBg); }
    else { setTitle(targetType); }

    setToolTip(HelpManager::generateRichTooltip(m_nodeType));
    update();
    if (scene()) scene()->update();
    emit propertyChanged("nodeType", m_nodeType);
}

DataType NodeBase::arithmeticDataType() const
{
    if (!m_inputPins.isEmpty()) {
        return m_inputPins.first()->dataType();
    }
    if (!m_outputPins.isEmpty()) {
        return m_outputPins.first()->dataType();
    }
    return DataType::Float;
}

void NodeBase::setArithmeticDataType(DataType dt)
{
    for (NodePin* pin : m_inputPins) {
        if (pin) pin->setDataType(dt);
    }
    for (NodePin* pin : m_outputPins) {
        if (pin) pin->setDataType(dt);
    }
    setProperty("dataType", static_cast<int>(dt));
    update();
    if (scene()) scene()->update();
    emit propertyChanged("dataType", static_cast<int>(dt));
}

void NodeBase::syncConfiguration()
{
    if (isArithmeticOp()) {
        if (m_properties.contains("dataType")) {
            setArithmeticDataType(static_cast<DataType>(m_properties["dataType"].toInt()));
        }
    } else if (isBooleanGate()) {
        if (m_properties.contains("input_count")) {
            int count = m_properties["input_count"].toInt();
            if (count >= 2 && count <= 32 && count != m_inputPins.size()) {
                setGateInputCount(count);
            }
        }
    }
}

int NodeBase::gateInputCount() const
{
    if (m_properties.contains("input_count")) {
        return m_properties["input_count"].toInt();
    }
    return m_inputPins.size();
}

void NodeBase::setGateInputCount(int count)
{
    count = qBound(2, count, 32);
    if (!isBooleanGate()) {
        return;
    }
    int current = m_inputPins.size();
    if (count > current) {
        for (int k = current; k < count; ++k) {
            QString name = (k < 26) ? QString(QChar('A' + k)) : QString("In%1").arg(k);
            addInputPin(name, DataType::Boolean);
        }
    } else if (count < current) {
        while (m_inputPins.size() > count) {
            NodePin* pin = m_inputPins.takeLast();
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
        updateNodeSize();
        layoutPins();
    }
    setProperty("input_count", count);
    update();
    if (scene()) scene()->update();
    emit propertyChanged("input_count", count);
}

// Note: serializeToJson extracted to NodeBase_Serialization.cpp
