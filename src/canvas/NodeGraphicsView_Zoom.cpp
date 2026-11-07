#include "stdafx.h"
#include "NodeGraphicsView.h"
#include "NodeGraphicsScene.h"

void NodeGraphicsView::zoomIn()
{
    updateZoom(m_currentZoom + m_zoomStep);
}

void NodeGraphicsView::zoomOut()
{
    updateZoom(m_currentZoom - m_zoomStep);
}

void NodeGraphicsView::zoomFit()
{
    if (!scene()) return;
    
    QRectF sceneRect = scene()->itemsBoundingRect();
    if (sceneRect.isEmpty()) {
        sceneRect = QRectF(-200, -150, 400, 300);
    } else {
        sceneRect = sceneRect.adjusted(-60, -60, 60, 60);
    }
    
    fitInView(sceneRect, Qt::KeepAspectRatio);
    if (transform().m11() > 1.2) {
        resetTransform();
        scale(1.0, 1.0);
        centerOn(sceneRect.center());
    }
    m_currentZoom = transform().m11();
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::zoomToSelection()
{
    if (!scene()) return;
    
    QList<QGraphicsItem*> selectedItems = scene()->selectedItems();
    if (selectedItems.isEmpty()) {
        zoomFit();
        return;
    }
    
    QRectF selectionRect;
    for (QGraphicsItem* item : selectedItems) {
        selectionRect = selectionRect.united(item->boundingRect());
    }
    
    fitInView(selectionRect, Qt::KeepAspectRatio);
    m_currentZoom = transform().m11();
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::resetZoom()
{
    updateZoom(1.0);
}

void NodeGraphicsView::panTo(const QPointF& position)
{
    centerOn(position);
    emit panChanged(mapToScene(viewport()->rect().center()));
}

void NodeGraphicsView::centerOnContent()
{
    if (!scene()) return;
    
    QRectF sceneRect = scene()->itemsBoundingRect();
    if (!sceneRect.isEmpty()) {
        centerOn(sceneRect.center());
    }
}

void NodeGraphicsView::setGridVisible(bool visible)
{
    m_gridVisible = visible;
    NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(this->scene());
    if (scene) {
        scene->setGridVisible(visible);
    }
}

bool NodeGraphicsView::isGridVisible() const
{
    return m_gridVisible;
}

void NodeGraphicsView::setSnapToGrid(bool snap)
{
    m_snapToGrid = snap;
    NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(this->scene());
    if (scene) {
        scene->setSnapToGrid(snap);
    }
}

bool NodeGraphicsView::snapToGrid() const
{
    return m_snapToGrid;
}

QPointF NodeGraphicsView::currentPan() const
{
    return mapToScene(viewport()->rect().center());
}

void NodeGraphicsView::updateZoom(qreal zoom)
{
    zoom = qBound(m_minZoom, zoom, m_maxZoom);
    
    if (qAbs(zoom - m_currentZoom) < 0.001) {
        return;
    }
    
    m_currentZoom = zoom;
    setTransform(QTransform::fromScale(zoom, zoom));
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::updatePan(const QPointF& pan)
{
    emit panChanged(pan);
}
