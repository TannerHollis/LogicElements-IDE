#include "stdafx.h"
#include "SelectionManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../utils/Logger.h"
#include <QtWidgets/QGraphicsScene>

SelectionManager::SelectionManager(QGraphicsScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
{
    if (!m_scene) {
        LOG_ERROR(LogCategory::Scene, "SelectionManager created with null scene");
    }
}

void SelectionManager::updateSelection()
{
    if (!m_scene) return;
    
    // Get currently selected items from Qt's selection system
    QList<QGraphicsItem*> selectedItems = m_scene->selectedItems();
    QList<NodeBase*> selectedNodes;
    QList<NodeConnection*> selectedConnections;

    for (QGraphicsItem* item : selectedItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);

        if (node) {
            selectedNodes.append(node);
        } else if (connection) {
            selectedConnections.append(connection);
        }
    }

    // Update our internal tracking
    m_selectedNodes = selectedNodes;
    m_selectedConnections = selectedConnections;

    LOG_DEBUG_F(LogCategory::Scene, "Selection updated: %d nodes, %d connections", 
                selectedNodes.size(), selectedConnections.size());

    emitSelectionSignals();
}

void SelectionManager::clearSelection()
{
    LOG_DEBUG_F(LogCategory::Scene, "Clearing selection: %d nodes, %d connections", 
                m_selectedNodes.size(), m_selectedConnections.size());
    
    if (m_scene) {
        m_scene->clearSelection();
    }
    
    clearInternalSelection();
    emitSelectionSignals();
}

void SelectionManager::selectAll()
{
    if (!m_scene) return;
    
    LOG_DEBUG(LogCategory::Scene, "Selecting all items");
    
    // Select all nodes and connections
    for (QGraphicsItem* item : m_scene->items()) {
        item->setSelected(true);
    }
    
    updateSelection();
}

void SelectionManager::selectNode(NodeBase* node)
{
    if (!node) return;
    
    if (!isNodeSelected(node)) {
        node->setSelected(true);
        updateSelection();
    }
}

void SelectionManager::selectConnection(NodeConnection* connection)
{
    if (!connection) return;
    
    if (!isConnectionSelected(connection)) {
        connection->setSelected(true);
        updateSelection();
    }
}

void SelectionManager::deselectNode(NodeBase* node)
{
    if (!node) return;
    
    if (isNodeSelected(node)) {
        node->setSelected(false);
        updateSelection();
    }
}

void SelectionManager::deselectConnection(NodeConnection* connection)
{
    if (!connection) return;
    
    if (isConnectionSelected(connection)) {
        connection->setSelected(false);
        updateSelection();
    }
}

bool SelectionManager::isNodeSelected(NodeBase* node) const
{
    return m_selectedNodes.contains(node);
}

bool SelectionManager::isConnectionSelected(NodeConnection* connection) const
{
    return m_selectedConnections.contains(connection);
}

void SelectionManager::toggleNodeSelection(NodeBase* node)
{
    if (!node) return;
    
    if (isNodeSelected(node)) {
        deselectNode(node);
    } else {
        selectNode(node);
    }
}

void SelectionManager::toggleConnectionSelection(NodeConnection* connection)
{
    if (!connection) return;
    
    if (isConnectionSelected(connection)) {
        deselectConnection(connection);
    } else {
        selectConnection(connection);
    }
}

void SelectionManager::selectOnlyNode(NodeBase* node)
{
    if (!node) return;
    
    clearSelection();
    selectNode(node);
}

void SelectionManager::selectOnlyConnection(NodeConnection* connection)
{
    if (!connection) return;
    
    clearSelection();
    selectConnection(connection);
}

void SelectionManager::logSelectionState() const
{
    LOG_DEBUG_F(LogCategory::Scene, "Selection state: %d nodes, %d connections", 
                m_selectedNodes.size(), m_selectedConnections.size());
    
    for (NodeBase* node : m_selectedNodes) {
        LOG_DEBUG_F(LogCategory::Scene, "  Selected node: %s", 
                    node->nodeType().toLocal8Bit().constData());
    }
    
    for (NodeConnection* connection : m_selectedConnections) {
        LOG_DEBUG(LogCategory::Scene, "  Selected connection");
    }
}

void SelectionManager::emitSelectionSignals()
{
    emit selectionChanged();
    
    if (m_selectedNodes.size() == 1) {
        emit nodeSelected(m_selectedNodes.first());
    } else {
        emit nodeDeselected(nullptr);
    }
    
    if (m_selectedConnections.size() == 1) {
        emit connectionSelected(m_selectedConnections.first());
    } else {
        emit connectionDeselected(nullptr);
    }
}

void SelectionManager::clearInternalSelection()
{
    m_selectedNodes.clear();
    m_selectedConnections.clear();
}





