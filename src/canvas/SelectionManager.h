#pragma once

#include "../Common.h"
#include <QtCore/QObject>
#include <QtCore/QList>

class NodeBase;
class NodeConnection;
class QGraphicsScene;

/**
 * @brief Manages selection state for NodeGraphicsScene
 * 
 * This class handles all selection-related logic, including tracking selected
 * nodes and connections, managing selection changes, and providing selection
 * query methods. Extracted from NodeGraphicsScene to reduce complexity.
 */
class SelectionManager : public QObject
{
    Q_OBJECT

public:
    explicit SelectionManager(QGraphicsScene* scene, QObject* parent = nullptr);
    virtual ~SelectionManager() = default;
    
    // Selection management
    void updateSelection();
    void clearSelection();
    void selectAll();
    
    // Selection queries
    QList<NodeBase*> selectedNodes() const { return m_selectedNodes; }
    QList<NodeConnection*> selectedConnections() const { return m_selectedConnections; }
    int selectedNodeCount() const { return m_selectedNodes.size(); }
    int selectedConnectionCount() const { return m_selectedConnections.size(); }
    int totalSelectedCount() const { return m_selectedNodes.size() + m_selectedConnections.size(); }
    
    // Individual selection
    void selectNode(NodeBase* node);
    void selectConnection(NodeConnection* connection);
    void deselectNode(NodeBase* node);
    void deselectConnection(NodeConnection* connection);
    
    // Selection state queries
    bool isNodeSelected(NodeBase* node) const;
    bool isConnectionSelected(NodeConnection* connection) const;
    bool hasSelection() const { return !m_selectedNodes.isEmpty() || !m_selectedConnections.isEmpty(); }
    bool hasSingleSelection() const { return totalSelectedCount() == 1; }
    bool hasMultipleSelection() const { return totalSelectedCount() > 1; }
    
    // Selection operations
    void toggleNodeSelection(NodeBase* node);
    void toggleConnectionSelection(NodeConnection* connection);
    void selectOnlyNode(NodeBase* node);
    void selectOnlyConnection(NodeConnection* connection);
    
    // Utility methods
    void logSelectionState() const;

signals:
    void selectionChanged();
    void nodeSelected(NodeBase* node);
    void nodeDeselected(NodeBase* node);
    void connectionSelected(NodeConnection* connection);
    void connectionDeselected(NodeConnection* connection);

private:
    QGraphicsScene* m_scene;
    QList<NodeBase*> m_selectedNodes;
    QList<NodeConnection*> m_selectedConnections;
    
    void emitSelectionSignals();
    void clearInternalSelection();
};





