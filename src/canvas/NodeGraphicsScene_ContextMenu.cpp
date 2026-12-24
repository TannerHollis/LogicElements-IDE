#include "stdafx.h"
#include "NodeGraphicsScene.h"
#include "CanvasAlignmentUtils.h"
#include "GridRenderer.h"
#include "SelectionManager.h"
#include "ConnectionManager.h"
#include "ModuleCanvasCoordinator.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../clipboard/ClipboardManager.h"
#include "../modules/ModuleDefinition.h"
#include "../utils/Logger.h"
#include "OverlayMode.h"
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QMenu>
#include <QtGui/QCursor>

void NodeGraphicsScene::alignSelectedNodes(AlignType type)
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.size() < 2) return;

    emit beforeStateModified();
    qreal sz = m_gridRenderer ? static_cast<qreal>(m_gridRenderer->gridSize()) : 20.0;
    CanvasAlignmentUtils::alignNodes(nodes, static_cast<CanvasAlignmentUtils::AlignType>(type), m_snapToGrid, sz);
    update();
    emit stateModified("Align Nodes");
}

void NodeGraphicsScene::distributeSelectedNodes(DistributeType type)
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.size() < 3) return;

    emit beforeStateModified();
    qreal sz = m_gridRenderer ? static_cast<qreal>(m_gridRenderer->gridSize()) : 20.0;
    CanvasAlignmentUtils::distributeNodes(nodes, static_cast<CanvasAlignmentUtils::DistributeType>(type), m_snapToGrid, sz);
    update();
    emit stateModified("Distribute Nodes");
}

void NodeGraphicsScene::snapSelectedNodesToGrid()
{
    QList<NodeBase*> nodes = selectedNodes();
    if (nodes.isEmpty()) return;

    emit beforeStateModified();
    qreal sz = m_gridRenderer ? static_cast<qreal>(m_gridRenderer->gridSize()) : 20.0;
    CanvasAlignmentUtils::snapNodes(nodes, sz);
    update();
    emit stateModified("Snap Nodes to Grid");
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
