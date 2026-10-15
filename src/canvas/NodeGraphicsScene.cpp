#include "stdafx.h"
#include "NodeGraphicsScene.h"
#include "SelectionManager.h"
#include "ConnectionManager.h"
#include "GridRenderer.h"
#include "EventHandler.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../clipboard/ClipboardManager.h"
#include "../modules/ModuleCreationDialog.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeFactory.h"
#include "../elements/LogicNodes.h"
#include "../utils/Logger.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsLineItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>
#include <QtGui/QCursor>

NodeGraphicsScene::NodeGraphicsScene(QObject* parent)
    : QGraphicsScene(parent)
    , m_eventHandler(new EventHandler(this, this))
    , m_gridRenderer(new GridRenderer(this, this))
    , m_connectionManager(new ConnectionManager(this, this))
    , m_selectionManager(new SelectionManager(this, this))
    , m_moduleEditMode(false)
    , m_editingModule(nullptr)
    , m_gridVisible(true)
    , m_gridSize(20)
    , m_snapToGrid(true)
{
    // Set scene properties
    setSceneRect(-10000, -10000, 20000, 20000);
    
    // Configure update behavior to prevent ghosting
    setItemIndexMethod(QGraphicsScene::NoIndex); // Disable indexing for better performance
    setBspTreeDepth(0); // Disable BSP tree
    
    // Enable selection
    setSelectionArea(QPainterPath());
    
    // Explicit background brush ensures QGraphicsView invokes scene drawBackground
    setBackgroundBrush(ThemeManager::instance()->currentTheme().canvasBg);
    
    // Connect selection manager signals
    connect(m_selectionManager, &SelectionManager::selectionChanged, this, &NodeGraphicsScene::selectionChanged);
    connect(m_selectionManager, &SelectionManager::nodeSelected, this, &NodeGraphicsScene::nodeSelected);
    connect(m_selectionManager, &SelectionManager::nodeDeselected, this, &NodeGraphicsScene::nodeDeselected);
    
    // Connect connection manager signals
    connect(m_connectionManager, &ConnectionManager::connectionStarted, this, &NodeGraphicsScene::connectionStarted);
    connect(m_connectionManager, &ConnectionManager::connectionFinished, this, &NodeGraphicsScene::connectionFinished);
    connect(m_connectionManager, &ConnectionManager::connectionCancelled, this, &NodeGraphicsScene::connectionCancelled);
    connect(m_connectionManager, &ConnectionManager::connectionCreated, this, &NodeGraphicsScene::connectionCreated);
    connect(m_connectionManager, &ConnectionManager::connectionRemoved, this, &NodeGraphicsScene::connectionRemoved);
    connect(m_connectionManager, &ConnectionManager::connectionStarted, this, [this]() {
        emit beforeStateModified();
    });
    connect(m_connectionManager, &ConnectionManager::connectionCreated, this, [this](NodeConnection*) {
        emit stateModified("Create Connection");
    });
    connect(m_connectionManager, &ConnectionManager::connectionRemoved, this, [this](NodeConnection*) {
        emit stateModified("Remove Connection");
    });
    
    // Connect grid renderer signals
    connect(m_gridRenderer, &GridRenderer::gridPropertiesChanged, this, [this]() {
        invalidate(sceneRect(), QGraphicsScene::BackgroundLayer);
    });
    
    // Connect event handler signals
    connect(m_eventHandler, &EventHandler::nodeClicked, this, &NodeGraphicsScene::onNodeClicked);
    connect(m_eventHandler, &EventHandler::nodeDoubleClicked, this, &NodeGraphicsScene::onNodeDoubleClicked);
    connect(m_eventHandler, &EventHandler::connectionClicked, this, &NodeGraphicsScene::onConnectionClicked);
    connect(m_eventHandler, &EventHandler::pinClickedByEventHandler, this, &NodeGraphicsScene::onPinClicked);
    connect(m_eventHandler, &EventHandler::emptyAreaClicked, this, &NodeGraphicsScene::onEmptyAreaClicked);
    connect(m_eventHandler, &EventHandler::mouseMoved, this, &NodeGraphicsScene::onMouseMoved);
    connect(m_eventHandler, &EventHandler::dragStarted, this, &NodeGraphicsScene::onDragStarted);
    connect(m_eventHandler, &EventHandler::dragMoved, this, &NodeGraphicsScene::onDragMoved);
    connect(m_eventHandler, &EventHandler::dragEnded, this, &NodeGraphicsScene::onDragEnded);
}

NodeGraphicsScene::~NodeGraphicsScene()
{
    // Remove all top-level items so QGraphicsScene destructor does not delete items
    // whose lifetime is managed by NodeGraph / ProjectModel.
    const auto itemList = items();
    for (QGraphicsItem* it : itemList) {
        if (it && !it->parentItem()) {
            removeItem(it);
        }
    }
}

bool NodeGraphicsScene::isDrawingConnection() const
{
    return m_connectionManager && m_connectionManager->isDrawingConnection();
}

void NodeGraphicsScene::setGridVisible(bool visible)
{
    m_gridVisible = visible;
    m_gridRenderer->setGridVisible(visible);
    invalidate(sceneRect(), QGraphicsScene::BackgroundLayer);
    update();
}

void NodeGraphicsScene::setGridSize(int size)
{
    m_gridSize = size;
    m_gridRenderer->setGridSize(size);
    invalidate(sceneRect(), QGraphicsScene::BackgroundLayer);
    update();
}

void NodeGraphicsScene::setSnapToGrid(bool snap)
{
    m_snapToGrid = snap;
    m_gridRenderer->setSnapToGrid(snap);
}

void NodeGraphicsScene::setGridStyle(AppSettings::GridStyle style)
{
    if (m_gridRenderer) {
        m_gridRenderer->setGridStyle(style);
    }
}

AppSettings::GridStyle NodeGraphicsScene::gridStyle() const
{
    return m_gridRenderer ? m_gridRenderer->gridStyle() : AppSettings::GridStyle::Lines;
}

void NodeGraphicsScene::setOverlayMode(OverlayMode mode)
{
    if (m_overlayMode != mode) {
        m_overlayMode = mode;
        emit overlayModeChanged(mode);
        update();
    }
}

void NodeGraphicsScene::setEventRecorderLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    if (m_eventRecorderLevel != level) {
        m_eventRecorderLevel = level;
        emit eventRecorderLevelChanged(level);
        update();
    }
}

void NodeGraphicsScene::addNode(NodeBase* node)
{
    if (node) {
        LOG_DEBUG_F(LogCategory::Scene, "NodeGraphicsScene::addNode called for: %s", 
                    node->nodeType().toLocal8Bit().constData());
        LOG_DEBUG(LogCategory::Scene, "Adding node to scene...");
        addItem(node);
        LOG_DEBUG(LogCategory::Scene, "Node added to scene, connecting signals...");
        connect(node, &NodeBase::selectionChanged, this, &NodeGraphicsScene::updateSelection);
        
        // If we're in module edit mode and this is an Input/Output node, make it a module boundary pin
        if (m_moduleEditMode && m_editingModule) {
            handleModuleBoundaryNode(node);
        }
        
        // Connect node signals for connection handling
        connect(node, &NodeBase::connectionStarted, this, &NodeGraphicsScene::onConnectionStarted);
        connect(node, &NodeBase::connectionFinished, this, &NodeGraphicsScene::onConnectionFinished);
        connect(node, &NodeBase::connectionCancelled, this, &NodeGraphicsScene::onConnectionCancelled);
        
        // Connect clipboard signals
        connect(node, &NodeBase::copyRequested, this, &NodeGraphicsScene::copySelection);
        connect(node, &NodeBase::cutRequested, this, &NodeGraphicsScene::cutSelection);
        connect(node, &NodeBase::deleteRequested, this, [this, node]() {
            if (node) {
                if (node->isSelected()) {
                    node->setSelected(false);
                }
                removeNode(node);
                delete node;
            }
        });
        connect(node, &NodeBase::createModuleRequested, this, [this]() {
            createModuleFromSelection();
        });
        connect(node, &NodeBase::createRegionRequested, this, [this, node]() {
            emit createRegionRequested(node ? node->pos() : QPointF(0, 0));
        });
        connect(node, &NodeBase::tagNavigationRequested, this, &NodeGraphicsScene::navigateToNodeRequested);
        
        // Explicitly add pins to scene if they're not already there
        for (NodePin* pin : node->inputPins()) {
            qDebug() << "Checking input pin:" << pin->name() << "scene:" << pin->scene();
            if (!pin->scene()) {
                qDebug() << "Adding input pin to scene:" << pin->name();
                addItem(pin);
            }
        }
        for (NodePin* pin : node->outputPins()) {
            qDebug() << "Checking output pin:" << pin->name() << "scene:" << pin->scene();
            if (!pin->scene()) {
                qDebug() << "Adding output pin to scene:" << pin->name();
                addItem(pin);
            }
        }
        
        // Invalidate the area where the node was added
        invalidate(node->boundingRect().translated(node->pos()));
        
        qDebug() << "Node added to scene. Total items:" << items().size();
    }
}

void NodeGraphicsScene::removeNode(NodeBase* node)
{
    if (node) {
        qDebug() << "=== NodeGraphicsScene::removeNode ===";
        qDebug() << "Removing node:" << node->nodeType() << "ID:" << node->nodeId();
        
        // Ensure the node is cleanly deselected prior to removal
        if (node->isSelected()) {
            node->setSelected(false);
        }
        if (m_selectionManager) {
            m_selectionManager->deselectNode(node);
        }

        // If we're in module edit mode and this is an Input/Output node, remove it from module pins
        if (m_moduleEditMode && m_editingModule) {
            qDebug() << "In module edit mode, handling boundary node removal...";
            handleModuleBoundaryNodeRemoval(node);
            qDebug() << "Boundary node removal handled";
        }
        
        qDebug() << "Disconnecting selection changed signal...";
        disconnect(node, &NodeBase::selectionChanged, this, &NodeGraphicsScene::updateSelection);
        qDebug() << "Selection signal disconnected";
        
        // Check for connections that need to be removed
        qDebug() << "Checking for connections to remove...";
        QList<NodeConnection*> connectionsToRemove;
        
        // Find all connections involving this node
        QList<QGraphicsItem*> allItems = items();
        for (QGraphicsItem* item : allItems) {
            NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
            if (connection) {
                NodeBase* startNode = (connection->startPin() && connection->startPin()->parentItem()) 
                                      ? dynamic_cast<NodeBase*>(connection->startPin()->parentItem()) : nullptr;
                NodeBase* endNode = (connection->endPin() && connection->endPin()->parentItem()) 
                                    ? dynamic_cast<NodeBase*>(connection->endPin()->parentItem()) : nullptr;
                if (startNode == node || endNode == node) {
                    connectionsToRemove.append(connection);
                }
            }
        }
        
        qDebug() << "Found" << connectionsToRemove.size() << "connections to remove";
        for (NodeConnection* connection : connectionsToRemove) {
            qDebug() << "Removing connection...";
            removeConnection(connection);
            qDebug() << "Connection removed";
        }
        
        qDebug() << "Removing item from scene...";
        removeItem(node);
        emit nodeRemoved(node);
        qDebug() << "Item removed from scene successfully";
    } else {
        qDebug() << "removeNode called with null node!";
    }
}

void NodeGraphicsScene::addConnection(NodeConnection* connection)
{
    m_connectionManager->addConnection(connection);
}

void NodeGraphicsScene::removeConnection(NodeConnection* connection)
{
    m_connectionManager->removeConnection(connection);
}

QList<NodeBase*> NodeGraphicsScene::selectedNodes() const
{
    return m_selectionManager->selectedNodes();
}

QList<NodeConnection*> NodeGraphicsScene::selectedConnections() const
{
    return m_selectionManager->selectedConnections();
}

void NodeGraphicsScene::clearSelection()
{
    m_selectionManager->clearSelection();
}

QPointF NodeGraphicsScene::snapToGrid(const QPointF& point) const
{
    return m_gridRenderer->snapToGrid(point);
}

void NodeGraphicsScene::alignSelectedNodes(AlignType type)
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.size() < 2) return;

    emit beforeStateModified();

    qreal minLeft = (std::numeric_limits<qreal>::max)();
    qreal maxRight = (std::numeric_limits<qreal>::lowest)();
    qreal minTop = (std::numeric_limits<qreal>::max)();
    qreal maxBottom = (std::numeric_limits<qreal>::lowest)();

    for (NodeBase* node : nodes) {
        QRectF br = node->boundingRect();
        QPointF p = node->pos();
        if (p.x() < minLeft) minLeft = p.x();
        if (p.x() + br.width() > maxRight) maxRight = p.x() + br.width();
        if (p.y() < minTop) minTop = p.y();
        if (p.y() + br.height() > maxBottom) maxBottom = p.y() + br.height();
    }

    qreal centerH = (minLeft + maxRight) / 2.0;
    qreal centerV = (minTop + maxBottom) / 2.0;

    for (NodeBase* node : nodes) {
        QRectF br = node->boundingRect();
        QPointF targetPos = node->pos();

        switch (type) {
        case AlignType::Left:
            targetPos.setX(minLeft);
            break;
        case AlignType::Right:
            targetPos.setX(maxRight - br.width());
            break;
        case AlignType::Top:
            targetPos.setY(minTop);
            break;
        case AlignType::Bottom:
            targetPos.setY(maxBottom - br.height());
            break;
        case AlignType::CenterHorizontal:
            targetPos.setX(centerH - br.width() / 2.0);
            break;
        case AlignType::CenterVertical:
            targetPos.setY(centerV - br.height() / 2.0);
            break;
        }

        if (m_snapToGrid) {
            targetPos = snapToGrid(targetPos);
        }

        node->setPos(targetPos);
    }
    update();
    emit stateModified("Align Nodes");
}

void NodeGraphicsScene::distributeSelectedNodes(DistributeType type)
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.size() < 3) return;

    emit beforeStateModified();

    if (type == DistributeType::Horizontal) {
        std::sort(nodes.begin(), nodes.end(), [](NodeBase* a, NodeBase* b) {
            return a->pos().x() < b->pos().x();
        });

        NodeBase* first = nodes.first();
        NodeBase* last = nodes.last();

        qreal firstRight = first->pos().x() + first->boundingRect().width();
        qreal lastLeft = last->pos().x();

        qreal intermediateWidths = 0.0;
        for (int i = 1; i < nodes.size() - 1; ++i) {
            intermediateWidths += nodes[i]->boundingRect().width();
        }

        qreal totalSpace = lastLeft - firstRight;
        int gaps = nodes.size() - 1;

        if (totalSpace - intermediateWidths > 0) {
            qreal gap = (totalSpace - intermediateWidths) / gaps;
            qreal curX = firstRight + gap;
            for (int i = 1; i < nodes.size() - 1; ++i) {
                QPointF pos = nodes[i]->pos();
                pos.setX(curX);
                if (m_snapToGrid) pos = snapToGrid(pos);
                nodes[i]->setPos(pos);
                curX += nodes[i]->boundingRect().width() + gap;
            }
        } else {
            qreal firstCenter = first->pos().x() + first->boundingRect().width() / 2.0;
            qreal lastCenter = last->pos().x() + last->boundingRect().width() / 2.0;
            qreal step = (lastCenter - firstCenter) / gaps;
            for (int i = 1; i < nodes.size() - 1; ++i) {
                qreal targetCenter = firstCenter + i * step;
                QPointF pos = nodes[i]->pos();
                pos.setX(targetCenter - nodes[i]->boundingRect().width() / 2.0);
                if (m_snapToGrid) pos = snapToGrid(pos);
                nodes[i]->setPos(pos);
            }
        }
    } else { // Vertical
        std::sort(nodes.begin(), nodes.end(), [](NodeBase* a, NodeBase* b) {
            return a->pos().y() < b->pos().y();
        });

        NodeBase* first = nodes.first();
        NodeBase* last = nodes.last();

        qreal firstBottom = first->pos().y() + first->boundingRect().height();
        qreal lastTop = last->pos().y();

        qreal intermediateHeights = 0.0;
        for (int i = 1; i < nodes.size() - 1; ++i) {
            intermediateHeights += nodes[i]->boundingRect().height();
        }

        qreal totalSpace = lastTop - firstBottom;
        int gaps = nodes.size() - 1;

        if (totalSpace - intermediateHeights > 0) {
            qreal gap = (totalSpace - intermediateHeights) / gaps;
            qreal curY = firstBottom + gap;
            for (int i = 1; i < nodes.size() - 1; ++i) {
                QPointF pos = nodes[i]->pos();
                pos.setY(curY);
                if (m_snapToGrid) pos = snapToGrid(pos);
                nodes[i]->setPos(pos);
                curY += nodes[i]->boundingRect().height() + gap;
            }
        } else {
            qreal firstCenter = first->pos().y() + first->boundingRect().height() / 2.0;
            qreal lastCenter = last->pos().y() + last->boundingRect().height() / 2.0;
            qreal step = (lastCenter - firstCenter) / gaps;
            for (int i = 1; i < nodes.size() - 1; ++i) {
                qreal targetCenter = firstCenter + i * step;
                QPointF pos = nodes[i]->pos();
                pos.setY(targetCenter - nodes[i]->boundingRect().height() / 2.0);
                if (m_snapToGrid) pos = snapToGrid(pos);
                nodes[i]->setPos(pos);
            }
        }
    }
    update();
    emit stateModified("Distribute Nodes");
}

void NodeGraphicsScene::snapSelectedNodesToGrid()
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.isEmpty()) return;

    emit beforeStateModified();
    for (NodeBase* node : nodes) {
        if (m_gridRenderer) {
            node->setPos(m_gridRenderer->getGridPosition(node->pos()));
        } else {
            node->setPos(snapToGrid(node->pos()));
        }
    }
    update();
    emit stateModified("Snap Nodes to Grid");
}

QRectF NodeGraphicsScene::getContentBounds() const
{
    QRectF bounds;
    for (QGraphicsItem* item : items()) {
        if (item->isVisible()) {
            bounds = bounds.united(item->boundingRect());
        }
    }
    return bounds;
}

void NodeGraphicsScene::drawBackground(QPainter* painter, const QRectF& rect)
{
    if (!painter || !painter->isActive() || !painter->paintEngine() || !painter->paintEngine()->isActive()) {
        return;
    }
    if (rect.isEmpty() || !rect.isValid()) {
        return;
    }

    // Clear the background completely to prevent ghosting
    const auto& theme = ThemeManager::instance()->currentTheme();
    if (m_moduleEditMode) {
        painter->fillRect(rect, theme.isDark ? theme.canvasBg.darker(120) : QColor(240, 235, 245));
    } else {
        painter->fillRect(rect, theme.canvasBg);
    }
    
    // Draw grid using GridRenderer
    if (m_gridRenderer) {
        m_gridRenderer->drawGrid(painter, rect);
    }
}

void NodeGraphicsScene::applyTheme(const QColor& canvasBg)
{
    setBackgroundBrush(canvasBg);
    invalidate(sceneRect(), QGraphicsScene::BackgroundLayer);
    update();
}

void NodeGraphicsScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        QGraphicsItem* item = itemAt(event->scenePos(), QTransform());
        if (item && (dynamic_cast<NodeBase*>(item) || (item->parentItem() && dynamic_cast<NodeBase*>(item->parentItem())))) {
            emit beforeStateModified();
        }
    }

    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        if (event->button() == Qt::RightButton) {
            m_connectionManager->cancelConnection();
            event->accept();
            return;
        } else if (event->button() == Qt::LeftButton) {
            NodePin* pin = m_connectionManager->findPinAtPosition(event->scenePos());
            if (pin) {
                if (pin == m_connectionManager->connectionStartPin()) {
                    m_connectionManager->cancelConnection();
                    event->accept();
                    return;
                } else if (m_connectionManager->canCreateConnection(m_connectionManager->connectionStartPin(), pin)) {
                    m_connectionManager->finishConnection(pin->getConnectionPoint());
                    event->accept();
                    return;
                }
            } else {
                m_connectionManager->cancelConnection();
            }
        }
    }
    m_eventHandler->handleMousePress(event);
    QGraphicsScene::mousePressEvent(event);
}

void NodeGraphicsScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->updateConnection(event->scenePos());
    }
    m_eventHandler->handleMouseMove(event);
    QGraphicsScene::mouseMoveEvent(event);
}

void NodeGraphicsScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    m_eventHandler->handleMouseRelease(event);
    QGraphicsScene::mouseReleaseEvent(event);

    emit stateModified("Move Item");

    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        if (m_connectionManager->connectionStartPin()) {
            qreal dist = QLineF(m_connectionManager->connectionStartPin()->getConnectionPoint(), event->scenePos()).length();
            if (dist > 14.0) {
                NodePin* targetPin = m_connectionManager->findTargetPin(event->scenePos());
                if (!targetPin && m_connectionManager->highlightedPin()) {
                    targetPin = m_connectionManager->highlightedPin();
                }
                if (targetPin && m_connectionManager->connectionStartPin()->canConnectTo(targetPin)) {
                    m_connectionManager->finishConnection(targetPin->getConnectionPoint());
                } else {
                    m_connectionManager->cancelConnection();
                }
            }
        }
    }

    if (m_moduleEditMode && m_editingModule && m_editingModule->graph()) {
        m_editingModule->syncFromGraph(m_editingModule->graph());
    }
}

void NodeGraphicsScene::keyPressEvent(QKeyEvent* event)
{
    if (m_overlayMode != OverlayMode::Normal) {
        if (event->key() == Qt::Key_Escape && m_connectionManager && m_connectionManager->isDrawingConnection()) {
            m_connectionManager->cancelConnection();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
            event->accept();
            return;
        }
        if (event->modifiers() & Qt::ControlModifier) {
            if (event->key() == Qt::Key_X || event->key() == Qt::Key_V) {
                event->accept();
                return;
            }
            if (event->key() == Qt::Key_C) {
                copySelection();
                event->accept();
                return;
            }
        }
        QGraphicsScene::keyPressEvent(event);
        return;
    }

    if (event->key() == Qt::Key_Escape && m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->cancelConnection();
        event->accept();
        return;
    }

    if (event->modifiers() & Qt::ControlModifier) {
        switch (event->key()) {
        case Qt::Key_C:
            copySelection();
            event->accept();
            return;
        case Qt::Key_X:
            cutSelection();
            event->accept();
            return;
        case Qt::Key_V:
            pasteAtPosition(currentCursorScenePosition());
            event->accept();
            return;
        }
    }
    
    if (event->key() == Qt::Key_Delete) {
        LOG_DEBUG_F(LogCategory::Events, "Delete key pressed, selected items: %d", selectedItems().size());
        
        QList<QGraphicsItem*> itemsToDelete = this->selectedItems();
        if (itemsToDelete.isEmpty()) return;

        emit beforeStateModified();
        clearSelection();
        
        QList<NodeConnection*> connectionsToDelete;
        QList<NodeBase*> nodesToDelete;
        for (QGraphicsItem* item : itemsToDelete) {
            if (NodeConnection* conn = dynamic_cast<NodeConnection*>(item)) {
                if (!connectionsToDelete.contains(conn)) {
                    connectionsToDelete.append(conn);
                }
            } else if (NodeBase* node = dynamic_cast<NodeBase*>(item)) {
                if (!nodesToDelete.contains(node)) {
                    nodesToDelete.append(node);
                }
            }
        }
        
        // Delete connections first (removeConnection already deletes the connection)
        for (NodeConnection* conn : connectionsToDelete) {
            if (conn->scene() == this) {
                qDebug() << "Deleting connection";
                removeConnection(conn);
            }
        }
        
        // Delete nodes second
        for (NodeBase* node : nodesToDelete) {
            if (node->scene() == this) {
                qDebug() << "Deleting node:" << node->nodeType();
                removeNode(node);
                delete node;
            }
        }
        emit stateModified("Delete");
        return;
    }
    
    QGraphicsScene::keyPressEvent(event);
}

void NodeGraphicsScene::updateSelection()
{
    m_selectionManager->updateSelection();
    emit selectionChanged();
}

void NodeGraphicsScene::dragEnterEvent(QGraphicsSceneDragDropEvent* event)
{
    if (m_overlayMode != OverlayMode::Normal) {
        event->ignore();
        return;
    }
    if (event->mimeData()->hasFormat("application/x-nodetype")) {
        QString nodeType = QString::fromUtf8(event->mimeData()->data("application/x-nodetype"));
        if (!m_moduleEditMode && NodeFactory::isPortNodeType(nodeType)) {
            event->ignore();
            return;
        }
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void NodeGraphicsScene::dragMoveEvent(QGraphicsSceneDragDropEvent* event)
{
    if (m_overlayMode != OverlayMode::Normal) {
        event->ignore();
        return;
    }
    if (event->mimeData()->hasFormat("application/x-nodetype")) {
        QString nodeType = QString::fromUtf8(event->mimeData()->data("application/x-nodetype"));
        if (!m_moduleEditMode && NodeFactory::isPortNodeType(nodeType)) {
            event->ignore();
            return;
        }
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void NodeGraphicsScene::dropEvent(QGraphicsSceneDragDropEvent* event)
{
    if (m_overlayMode != OverlayMode::Normal) {
        event->ignore();
        return;
    }
    if (event->mimeData()->hasFormat("application/x-nodetype")) {
        QString nodeType = QString::fromUtf8(event->mimeData()->data("application/x-nodetype"));
        if (!m_moduleEditMode && NodeFactory::isPortNodeType(nodeType)) {
            event->ignore();
            return;
        }
        QPointF position = event->scenePos();
        
        // Snap to grid if enabled
        if (m_snapToGrid) {
            position = snapToGrid(position);
        }
        
        // Emit signal to create node
        emit nodeRequested(nodeType, position);
        
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void NodeGraphicsScene::onConnectionStarted(NodeBase* node, NodePin* pin)
{
    if (m_overlayMode != OverlayMode::Normal) return;
    m_connectionManager->startConnection(node, pin);
}

void NodeGraphicsScene::onConnectionFinished(NodePin* startPin, NodePin* endPin)
{
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        if (endPin) {
            m_connectionManager->finishConnection(endPin->getConnectionPoint());
        } else {
            m_connectionManager->cancelConnection();
        }
    }
}

void NodeGraphicsScene::onConnectionCancelled()
{
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->cancelConnection();
    }
}

void NodeGraphicsScene::clearPinHighlighting()
{
    m_connectionManager->clearPinHighlighting();
}

void NodeGraphicsScene::copySelection()
{
    QList<NodeBase*> nodes = selectedNodes();
    if (!nodes.isEmpty()) {
        ClipboardManager::instance()->copy(nodes, this);
        qDebug() << "Copied" << nodes.size() << "nodes to clipboard";
    }
}

void NodeGraphicsScene::cutSelection()
{
    if (m_overlayMode != OverlayMode::Normal) return;
    QList<NodeBase*> nodes = selectedNodes();
    if (!nodes.isEmpty()) {
        emit beforeStateModified();
        ClipboardManager::instance()->cut(nodes, this);
        clearSelection();
        
        // Delete the nodes after copying
        for (NodeBase* node : nodes) {
            removeNode(node);
            delete node;
        }
        
        emit stateModified("Cut");
        qDebug() << "Cut" << nodes.size() << "nodes to clipboard";
    }
}

void NodeGraphicsScene::pasteAtPosition(const QPointF& position)
{
    if (m_overlayMode != OverlayMode::Normal) return;
    emit beforeStateModified();
    QList<NodeBase*> pastedNodes = ClipboardManager::instance()->paste(this, position);
    if (!pastedNodes.isEmpty()) {
        // Select the pasted nodes
        clearSelection();
        for (NodeBase* node : pastedNodes) {
            node->setSelected(true);
        }
        emit nodesPasted(pastedNodes);
        emit stateModified("Paste");
        qDebug() << "Pasted" << pastedNodes.size() << "nodes from clipboard";
    }
}

QPointF NodeGraphicsScene::currentCursorScenePosition() const
{
    QPoint globalPos = QCursor::pos();
    for (QGraphicsView* view : views()) {
        if (view && view->isVisible() && view->viewport()) {
            QPoint viewPos = view->mapFromGlobal(globalPos);
            if (view->viewport()->rect().contains(viewPos)) {
                return view->mapToScene(viewPos);
            }
        }
    }
    for (QGraphicsView* view : views()) {
        if (view && view->isVisible() && view->viewport()) {
            return view->mapToScene(view->viewport()->rect().center());
        }
    }
    return QPointF(0, 0);
}

bool NodeGraphicsScene::canPaste() const
{
    if (!ClipboardManager::instance()->hasData()) return false;
    if (!m_moduleEditMode && ClipboardManager::instance()->containsPortNodes()) {
        return false;
    }
    return true;
}

void NodeGraphicsScene::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    QGraphicsItem* item = itemAt(event->scenePos(), QTransform());
    
    if (item) {
        // If right-clicking on an item, send the event to the item
        // Qt will automatically call the item's contextMenuEvent if it's overridden
        QGraphicsScene::contextMenuEvent(event);
        return;
    }

    if (m_overlayMode != OverlayMode::Normal) {
        event->accept();
        return;
    }
    
    // Right-clicking on empty canvas
    QMenu contextMenu;
    
    if (m_moduleEditMode && m_editingModule) {
        QAction* modPropsAction = contextMenu.addAction("Module Properties & Parameters...");
        connect(modPropsAction, &QAction::triggered, this, [this]() {
            emit editModulePropertiesRequested(m_editingModule);
        });
        contextMenu.addSeparator();
    }

    QAction* pasteAction = contextMenu.addAction("Paste");
    pasteAction->setEnabled(canPaste());
    
    contextMenu.addSeparator();
    
    // Add Create Module / Create Region options
    QList<NodeBase*> selectedNodes = this->selectedNodes();
    if (!selectedNodes.isEmpty()) {
        QAction* createModuleAction = contextMenu.addAction("Create Module");
        connect(createModuleAction, &QAction::triggered, this, [this]() {
            createModuleFromSelection();
        });
    }
    QPointF clickScenePos = event->scenePos();
    QAction* createRegionAction = contextMenu.addAction("Create Region...");
    connect(createRegionAction, &QAction::triggered, this, [this, clickScenePos]() {
        emit createRegionRequested(clickScenePos);
    });
    contextMenu.addSeparator();

    if (selectedNodes.size() >= 2) {
        QMenu* alignMenu = contextMenu.addMenu("Align");
        QAction* aLeft = alignMenu->addAction("Align Left");
        QAction* aRight = alignMenu->addAction("Align Right");
        QAction* aTop = alignMenu->addAction("Align Top");
        QAction* aBottom = alignMenu->addAction("Align Bottom");
        alignMenu->addSeparator();
        QAction* aCenterH = alignMenu->addAction("Align Centers Horizontally");
        QAction* aCenterV = alignMenu->addAction("Align Centers Vertically");

        connect(aLeft, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::Left); });
        connect(aRight, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::Right); });
        connect(aTop, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::Top); });
        connect(aBottom, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::Bottom); });
        connect(aCenterH, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::CenterHorizontal); });
        connect(aCenterV, &QAction::triggered, this, [this]() { alignSelectedNodes(AlignType::CenterVertical); });

        if (selectedNodes.size() >= 3) {
            QMenu* distMenu = contextMenu.addMenu("Distribute");
            QAction* dH = distMenu->addAction("Distribute Horizontally");
            QAction* dV = distMenu->addAction("Distribute Vertically");
            connect(dH, &QAction::triggered, this, [this]() { distributeSelectedNodes(DistributeType::Horizontal); });
            connect(dV, &QAction::triggered, this, [this]() { distributeSelectedNodes(DistributeType::Vertical); });
        }

        QAction* snapAction = contextMenu.addAction("Snap Selection to Grid");
        connect(snapAction, &QAction::triggered, this, [this]() { snapSelectedNodesToGrid(); });
        contextMenu.addSeparator();
    }
    
    QAction* selectAllAction = contextMenu.addAction("Select All");
    QAction* clearSelectionAction = contextMenu.addAction("Clear Selection");
    clearSelectionAction->setEnabled(!selectedItems().isEmpty());
    
    // Connect actions
    connect(pasteAction, &QAction::triggered, this, [this, event]() {
        pasteAtPosition(event->scenePos());
    });
    
    connect(selectAllAction, &QAction::triggered, this, [this]() {
        // Select all nodes and connections
        for (QGraphicsItem* item : items()) {
            item->setSelected(true);
        }
    });
    
    connect(clearSelectionAction, &QAction::triggered, this, [this]() {
        clearSelection();
    });
    
    // Show context menu
    contextMenu.exec(event->screenPos());
    
    event->accept();
}

void NodeGraphicsScene::createModuleFromSelection()
{
    if (m_overlayMode != OverlayMode::Normal) return;
    emit createModuleRequested();
}

QPointF NodeGraphicsScene::calculateSelectionCenter(const QList<NodeBase*>& nodes) const
{
    if (nodes.isEmpty()) {
        return QPointF();
    }
    
    QPointF total = QPointF();
    for (NodeBase* node : nodes) {
        total += node->pos();
    }
    
    return total / nodes.size();
}

void NodeGraphicsScene::enterModuleEditMode(ModuleDefinition* module)
{
    if (!module) {
        return;
    }
    
    m_moduleEditMode = true;
    m_editingModule = module;
    
    // Clear the current scene
    clear();
    
    // Load the module's internal graph
    loadModuleContent(module);
    
    qDebug() << "Entered module edit mode for:" << module->moduleName();
}

void NodeGraphicsScene::exitModuleEditMode()
{
    if (!m_moduleEditMode) {
        return;
    }
    
    // Save the current scene content back to the module
    if (m_editingModule) {
        saveModuleContent(m_editingModule);
        ModuleManager::instance()->saveModule(m_editingModule);
    }
    
    m_moduleEditMode = false;
    m_editingModule = nullptr;
    
    // Clear the scene
    clear();
    
    qDebug() << "Exited module edit mode";
}

void NodeGraphicsScene::setModuleEditMode(bool editMode, ModuleDefinition* module)
{
    m_moduleEditMode = editMode;
    m_editingModule = module;
    invalidate(sceneRect(), QGraphicsScene::BackgroundLayer);
}

void NodeGraphicsScene::loadModuleContent(ModuleDefinition* module)
{
    if (!module) {
        return;
    }
    
    // Load the internal graph
    QJsonObject internalGraph = module->internalGraph();
    QJsonArray nodesArray = internalGraph["nodes"].toArray();
    QJsonArray connectionsArray = internalGraph["connections"].toArray();
    
    // Create nodes
    QMap<QString, NodeBase*> nodeMap;
    for (const QJsonValue& value : nodesArray) {
        QJsonObject nodeObject = value.toObject();
        QString nodeType = nodeObject["type"].toString();
        QString nodeId = nodeObject["id"].toString();
        
        // Create node using factory
        NodeFactory* factory = NodeFactory::instance();
        NodeBase* node = factory->createNode(nodeType);
        
        if (node) {
            // Set properties
            node->setNodeId(nodeId);
            node->setTitle(nodeObject["title"].toString());
            
            // Set position
            QJsonObject position = nodeObject["position"].toObject();
            qreal x = position["x"].toDouble();
            qreal y = position["y"].toDouble();
            node->setPos(x, y);
            
            // Set properties
            QJsonObject properties = nodeObject["properties"].toObject();
            for (auto it = properties.begin(); it != properties.end(); ++it) {
                node->setProperty(it.key(), it.value().toVariant());
            }
            
            // Add to scene
            addNode(node);
            nodeMap[nodeId] = node;
            
            qDebug() << "Loaded node:" << nodeType << "with ID:" << nodeId;
        }
    }
    
    // Create connections
    for (const QJsonValue& value : connectionsArray) {
        QJsonObject connectionObject = value.toObject();
        QString startNodeId = connectionObject["startNodeId"].toString();
        QString startPinName = connectionObject["startPinName"].toString();
        QString endNodeId = connectionObject["endNodeId"].toString();
        QString endPinName = connectionObject["endPinName"].toString();
        
        NodeBase* startNode = nodeMap.value(startNodeId);
        NodeBase* endNode = nodeMap.value(endNodeId);
        
        if (startNode && endNode) {
            // Find the pins by name
            NodePin* startPin = startNode->getPinByName(startPinName, PinType::Output);
            NodePin* endPin = endNode->getPinByName(endPinName, PinType::Input);
            
            if (startPin && endPin && startPin->canConnectTo(endPin)) {
                NodeConnection* connection = new NodeConnection(startPin, endPin);
                addConnection(connection);
                qDebug() << "Loaded connection:" << startPinName << "->" << endPinName;
            }
        }
    }
    
    qDebug() << "Loaded module content with" << nodeMap.size() << "nodes and" << connectionsArray.size() << "connections";
}

void NodeGraphicsScene::saveModuleContent(ModuleDefinition* module)
{
    if (!module) {
        return;
    }
    
    // Serialize the current scene content
    QJsonObject internalGraph;
    QJsonArray nodesArray;
    QJsonArray connectionsArray;
    
    // Get all nodes in the scene
    QList<QGraphicsItem*> allItems = items();
    QList<NodeBase*> nodes;
    QList<NodeConnection*> connections;
    
    for (QGraphicsItem* item : allItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        
        if (node) {
            nodes.append(node);
        } else if (connection) {
            connections.append(connection);
        }
    }
    
    // Serialize nodes
    for (NodeBase* node : nodes) {
        QJsonObject nodeObject;
        nodeObject["id"] = node->nodeId();
        nodeObject["type"] = node->nodeType();
        nodeObject["title"] = node->title();
        
        // Position
        QJsonObject position;
        position["x"] = node->pos().x();
        position["y"] = node->pos().y();
        nodeObject["position"] = position;
        
        // Properties
        QVariantMap properties = node->properties();
        QJsonObject propertiesObject;
        for (auto it = properties.begin(); it != properties.end(); ++it) {
            propertiesObject[it.key()] = QJsonValue::fromVariant(it.value());
        }
        nodeObject["properties"] = propertiesObject;
        
        // Pins
        QJsonArray pinsArray;
        
        // Input pins
        for (NodePin* pin : node->inputPins()) {
            QJsonObject pinObject;
            pinObject["name"] = pin->name();
            pinObject["type"] = "input";
            pinObject["dataType"] = static_cast<int>(pin->dataType());
            pinsArray.append(pinObject);
        }
        
        // Output pins
        for (NodePin* pin : node->outputPins()) {
            QJsonObject pinObject;
            pinObject["name"] = pin->name();
            pinObject["type"] = "output";
            pinObject["dataType"] = static_cast<int>(pin->dataType());
            pinsArray.append(pinObject);
        }
        
        nodeObject["pins"] = pinsArray;
        nodesArray.append(nodeObject);
    }
    
    // Serialize connections
    for (NodeConnection* connection : connections) {
        if (connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            if (startNode && endNode) {
                QJsonObject connectionObject;
                connectionObject["startNodeId"] = startNode->nodeId();
                connectionObject["startPinName"] = connection->startPin()->name();
                connectionObject["endNodeId"] = endNode->nodeId();
                connectionObject["endPinName"] = connection->endPin()->name();
                connectionsArray.append(connectionObject);
            }
        }
    }
    
    internalGraph["nodes"] = nodesArray;
    internalGraph["connections"] = connectionsArray;
    
    // Update the module definition
    module->setInternalGraph(internalGraph);
    
    qDebug() << "Saved module content with" << nodes.size() << "nodes and" << connections.size() << "connections";
}

void NodeGraphicsScene::handleModuleBoundaryNode(NodeBase* node)
{
    if (!node || !m_editingModule) {
        return;
    }
    
    QString nodeType = node->nodeType();
    
    // Check if this is an Input or Output node
    if (nodeType == "Input") {
        // This is an input node - add it as a module input pin
        // Get the output pin of the Input node (since Input nodes have one output)
        QList<NodePin*> outputPins = node->outputPins();
        if (!outputPins.isEmpty()) {
            NodePin* outputPin = outputPins.first();
            
            // Create a module input pin definition
            ModuleDefinition::ModulePin modulePin;
            modulePin.name = node->title().isEmpty() ? "Input" : node->title();
            modulePin.dataType = outputPin->dataType();
            modulePin.connectedToInternalNodeId = node->nodeId();
            modulePin.connectedToInternalPinName = outputPin->name();
            
            // Add to module definition
            m_editingModule->addInputPin(modulePin);
            
            qDebug() << "Added module input pin:" << modulePin.name;
        }
    }
    else if (nodeType == "Output") {
        // This is an output node - add it as a module output pin
        // Get the input pin of the Output node (since Output nodes have one input)
        QList<NodePin*> inputPins = node->inputPins();
        if (!inputPins.isEmpty()) {
            NodePin* inputPin = inputPins.first();
            
            // Create a module output pin definition
            ModuleDefinition::ModulePin modulePin;
            modulePin.name = node->title().isEmpty() ? "Output" : node->title();
            modulePin.dataType = inputPin->dataType();
            modulePin.connectedToInternalNodeId = node->nodeId();
            modulePin.connectedToInternalPinName = inputPin->name();
            
            // Add to module definition
            m_editingModule->addOutputPin(modulePin);
            
            qDebug() << "Added module output pin:" << modulePin.name;
        }
    }
}

void NodeGraphicsScene::handleModuleBoundaryNodeRemoval(NodeBase* node)
{
    if (!node || !m_editingModule) {
        return;
    }
    
    QString nodeType = node->nodeType();
    
    // Check if this is an Input or Output node
    if (nodeType == "Input") {
        // Remove the corresponding module input pin
        QString nodeTitle = node->title().isEmpty() ? "Input" : node->title();
        
        // Find and remove the module input pin that corresponds to this node
        QList<ModuleDefinition::ModulePin> inputPins = m_editingModule->inputPins();
        for (int i = 0; i < inputPins.size(); ++i) {
            if (inputPins[i].connectedToInternalNodeId == node->nodeId()) {
                m_editingModule->removeInputPin(i);
                qDebug() << "Removed module input pin:" << inputPins[i].name;
                break;
            }
        }
    }
    else if (nodeType == "Output") {
        // Remove the corresponding module output pin
        QString nodeTitle = node->title().isEmpty() ? "Output" : node->title();
        
        // Find and remove the module output pin that corresponds to this node
        QList<ModuleDefinition::ModulePin> outputPins = m_editingModule->outputPins();
        for (int i = 0; i < outputPins.size(); ++i) {
            if (outputPins[i].connectedToInternalNodeId == node->nodeId()) {
                m_editingModule->removeOutputPin(i);
                qDebug() << "Removed module output pin:" << outputPins[i].name;
                break;
            }
        }
    }
}

// Event handler slot implementations
void NodeGraphicsScene::onNodeClicked(NodeBase* node, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::LeftButton) {
        if (m_overlayMode == OverlayMode::SER) {
            // SER is applicable to boolean registers and digital I/O
            bool isBoolReg = (qobject_cast<BoolRegisterNode*>(node) != nullptr) ||
                             (node->nodeType().compare("BoolRegister", Qt::CaseInsensitive) == 0);
            bool isPort = (node->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0) ||
                          (node->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0);
            bool isPortBool = false;
            if (isPort) {
                if (!node->outputPins().isEmpty() && node->outputPins().first()->dataType() == DataType::Boolean) isPortBool = true;
                if (!node->inputPins().isEmpty() && node->inputPins().first()->dataType() == DataType::Boolean) isPortBool = true;
            }
            bool isDigitalIO = (node->nodeType().compare("DigitalOutput", Qt::CaseInsensitive) == 0) ||
                               (node->nodeType().compare("Output", Qt::CaseInsensitive) == 0) ||
                               (node->nodeType().compare("DigitalInput", Qt::CaseInsensitive) == 0) ||
                               (node->nodeType().compare("Input", Qt::CaseInsensitive) == 0) ||
                               isPortBool;
            if (isBoolReg || isDigitalIO) {
                if (!node->isSerEnabled()) {
                    node->setSerEnabled(true);
                    node->setSerTrigger("rising");
                } else {
                    QString cur = node->serTrigger().toLower();
                    if (cur == "rising") {
                        node->setSerTrigger("falling");
                    } else if (cur == "falling") {
                        node->setSerTrigger("both");
                    } else { // "both" -> Off
                        node->setSerEnabled(false);
                    }
                }
                node->update();
                update();
            }
        } else if (m_overlayMode == OverlayMode::EventRecorderLevel1 ||
                   m_overlayMode == OverlayMode::EventRecorderLevel2 ||
                   m_overlayMode == OverlayMode::EventRecorderLevel3) {
            // Event recorder monitored channels: only registers allowed (any type: Bool, Int, Float, Complex)
            bool isReg = (qobject_cast<BoolRegisterNode*>(node) != nullptr) ||
                         (qobject_cast<IntRegisterNode*>(node) != nullptr) ||
                         (qobject_cast<FloatRegisterNode*>(node) != nullptr) ||
                         (qobject_cast<ComplexRegisterNode*>(node) != nullptr) ||
                         (node->nodeType().compare("BoolRegister", Qt::CaseInsensitive) == 0) ||
                         (node->nodeType().compare("IntRegister", Qt::CaseInsensitive) == 0) ||
                         (node->nodeType().compare("FloatRegister", Qt::CaseInsensitive) == 0) ||
                         (node->nodeType().compare("ComplexRegister", Qt::CaseInsensitive) == 0);

            if (isReg) {
                int targetLvl = (m_overlayMode == OverlayMode::EventRecorderLevel2) ? 2 :
                                ((m_overlayMode == OverlayMode::EventRecorderLevel3) ? 3 : 1);
                bool cur = node->isEventRecEnabledForLevel(targetLvl);
                node->setEventRecLevelEnabled(targetLvl, !cur);
                node->update();
                update();
            }
        }

        if (modifiers.testFlag(Qt::ControlModifier)) {
            node->setSelected(!node->isSelected());
        } else {
            clearSelection();
            node->setSelected(true);
        }
        updateSelection();
    }
}

void NodeGraphicsScene::onNodeDoubleClicked(NodeBase* node)
{
    LOG_DEBUG_F(LogCategory::Events, "Node double-clicked: %s", 
                node ? node->nodeType().toLocal8Bit().constData() : "null");
    if (node) {
        emit nodeDoubleClicked(node);
    }
}

void NodeGraphicsScene::onConnectionClicked(NodeConnection* connection, Qt::MouseButton button)
{
    if (button == Qt::LeftButton) {
        if (QApplication::keyboardModifiers().testFlag(Qt::ControlModifier)) {
            connection->setSelected(!connection->isSelected());
        } else {
            clearSelection();
            connection->setSelected(true);
        }
        updateSelection();
    }
}

void NodeGraphicsScene::onPinClicked(NodePin* pin, Qt::MouseButton button)
{
    Q_UNUSED(button);
    if (!pin) return;
    LOG_DEBUG_F(LogCategory::Events, "Pin clicked: %s", 
                pin->name().toLocal8Bit().constData());
}

void NodeGraphicsScene::onEmptyAreaClicked(QPointF scenePos, Qt::MouseButton button)
{
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->cancelConnection();
        return;
    }
    if (button == Qt::LeftButton && !QApplication::keyboardModifiers().testFlag(Qt::ControlModifier)) {
        clearSelection();
    }
}

void NodeGraphicsScene::onMouseMoved(QPointF scenePos, Qt::KeyboardModifiers modifiers)
{
    Q_UNUSED(modifiers)
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->updateConnection(scenePos);
    }
}

void NodeGraphicsScene::onDragStarted(QPointF scenePos)
{
    LOG_DEBUG_F(LogCategory::Events, "Drag started at: %s", 
                QString("(%1, %2)").arg(scenePos.x()).arg(scenePos.y()).toLocal8Bit().constData());
}

void NodeGraphicsScene::onDragMoved(QPointF scenePos)
{
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->updateConnection(scenePos);
    }
}

void NodeGraphicsScene::onDragEnded(QPointF scenePos)
{
    LOG_DEBUG_F(LogCategory::Events, "Drag ended at: %s", 
                QString("(%1, %2)").arg(scenePos.x()).arg(scenePos.y()).toLocal8Bit().constData());
    if (m_connectionManager && m_connectionManager->isDrawingConnection()) {
        m_connectionManager->finishConnection(scenePos);
    }
    if (m_moduleEditMode && m_editingModule && m_editingModule->graph()) {
        m_editingModule->syncFromGraph(m_editingModule->graph());
    }
}
