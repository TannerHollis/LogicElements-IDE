#pragma once

#include "../settings/AppSettings.h"
#include <QtCore/QLineF>
#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QObject>
#include <QtGui/QPen>
#include <QtCore/QRectF>

class QGraphicsScene;
class QPainter;

/**
 * @brief Manages grid rendering and snapping for NodeGraphicsScene
 * 
 * This class handles all grid-related functionality, including drawing the grid,
 * calculating snap positions, and managing grid properties. Extracted from
 * NodeGraphicsScene to reduce complexity and improve maintainability.
 */
class GridRenderer : public QObject
{
    Q_OBJECT

public:
    explicit GridRenderer(QGraphicsScene* scene, QObject* parent = nullptr);
    virtual ~GridRenderer() = default;
    
    // Grid visibility and properties
    void setGridVisible(bool visible);
    bool isGridVisible() const { return m_gridVisible; }
    
    void setGridSize(int size);
    int gridSize() const { return m_gridSize; }
    
    void setSnapToGrid(bool snap);
    bool snapToGrid() const { return m_snapToGrid; }

    using GridStyle = AppSettings::GridStyle;
    void setGridStyle(GridStyle style);
    GridStyle gridStyle() const { return m_gridStyle; }
    
    // Grid rendering
    void drawGrid(QPainter* painter, const QRectF& rect);
    
    // Grid snapping
    QPointF snapToGrid(const QPointF& point) const;
    QRectF snapRectToGrid(const QRectF& rect) const;
    
    // Grid calculations
    QPointF getGridPosition(const QPointF& point) const;
    QPointF getNearestGridPoint(const QPointF& point) const;
    QList<QLineF> calculateGridLines(const QRectF& rect) const;
    
    // Grid styling
    void setGridPen(const QPen& pen);
    QPen gridPen() const { return m_gridPen; }
    
    // Utility methods
    bool isOnGrid(const QPointF& point) const;
    QPointF getGridOffset(const QPointF& point) const;

signals:
    void gridPropertiesChanged();

private:
    QGraphicsScene* m_scene;
    
    // Grid properties
    bool m_gridVisible;
    int m_gridSize;
    bool m_snapToGrid;
    GridStyle m_gridStyle;
    QPen m_gridPen;
    
    // Grid calculations
    QPointF calculateSnapPosition(const QPointF& point) const;
    QList<QLineF> generateVerticalLines(const QRectF& rect) const;
    QList<QLineF> generateHorizontalLines(const QRectF& rect) const;
    void optimizeGridLines(QList<QLineF>& lines) const;
};





