#include "stdafx.h"
#include "NodeGraphicsScene.h"
#include "SelectionManager.h"
#include "ConnectionManager.h"
#include "GridRenderer.h"
#include "EventHandler.h"
#include "ModuleCanvasCoordinator.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeFactory.h"
#include "../elements/LogicNodes.h"
#include "../utils/Logger.h"
#include "../styles/ThemeManager.h"
#include "OverlayMode.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneDragDropEvent>
#include <QtWidgets/QApplication>
#include <QtGui/QKeyEvent>
#include <QtCore/QMimeData>
#include <QtCore/QLineF>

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

    if (m_moduleCoordinator) {
        m_moduleCoordinator->syncEditingModuleFromGraph();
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
    if (m_moduleCoordinator) {
        m_moduleCoordinator->syncEditingModuleFromGraph();
    }
}
