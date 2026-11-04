#include "stdafx.h"
#include "NodeGraphicsScene.h"
#include "SelectionManager.h"
#include "ConnectionManager.h"
#include "GridRenderer.h"
#include "EventHandler.h"
#include "CanvasAlignmentUtils.h"
#include "ModuleCanvasCoordinator.h"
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
    , m_moduleCoordinator(new ModuleCanvasCoordinator(this, this))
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

bool NodeGraphicsScene::isInModuleEditMode() const
{
    return m_moduleCoordinator ? m_moduleCoordinator->isModuleEditMode() : m_moduleEditMode;
}

ModuleDefinition* NodeGraphicsScene::getEditingModule() const
{
    return m_moduleCoordinator ? m_moduleCoordinator->editingModule() : m_editingModule;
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

void NodeGraphicsScene::updateSelection()
{
    m_selectionManager->updateSelection();
    emit selectionChanged();
}

void NodeGraphicsScene::enterModuleEditMode(ModuleDefinition* module)
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->enterModuleEditMode(module);
    }
    m_moduleEditMode = isInModuleEditMode();
    m_editingModule = getEditingModule();
}

void NodeGraphicsScene::exitModuleEditMode()
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->exitModuleEditMode();
    }
    m_moduleEditMode = false;
    m_editingModule = nullptr;
}

void NodeGraphicsScene::setModuleEditMode(bool editMode, ModuleDefinition* module)
{
    m_moduleEditMode = editMode;
    m_editingModule = module;
    if (m_moduleCoordinator) {
        m_moduleCoordinator->setModuleEditMode(editMode, module);
    }
}

void NodeGraphicsScene::loadModuleContent(ModuleDefinition* module)
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->loadModuleContent(module);
    }
}

void NodeGraphicsScene::saveModuleContent(ModuleDefinition* module)
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->saveModuleContent(module);
    }
}

void NodeGraphicsScene::handleModuleBoundaryNode(NodeBase* node)
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->handleModuleBoundaryNode(node);
    }
}

void NodeGraphicsScene::handleModuleBoundaryNodeRemoval(NodeBase* node)
{
    if (m_moduleCoordinator) {
        m_moduleCoordinator->handleModuleBoundaryNodeRemoval(node);
    }
}

// Note: Alignment, distribution, and grid-snapping algorithms for selected nodes,
// along with clipboard copy/cut/paste and context menus, are implemented in NodeGraphicsScene_ContextMenu.cpp.

// Note: Mouse, keyboard, drag-and-drop, connection gesture routing, and SER/Event-recorder
// overlay interaction slots are implemented in NodeGraphicsScene_Events.cpp.
