#include "stdafx.h"
#include "GridRenderer.h"
#include "NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include "../utils/Logger.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QGraphicsScene>
#include <QtGui/QPainter>

// QSet needs it for the lines of the grid
template<>
struct std::hash<QLineF>
{
    size_t operator()(const QLineF& line) const noexcept { return qHashMulti(0, line.x1(), line.y1(), line.x2(), line.y2()); }
};

GridRenderer::GridRenderer(QGraphicsScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_gridVisible(true)
    , m_gridSize(20)
    , m_snapToGrid(true)
    , m_gridStyle(AppSettings::gridStyle())
    , m_gridPen(QPen(ThemeManager::instance()->currentTheme().gridMinor, 1, Qt::SolidLine))
{
    if (!m_scene) {
        LOG_ERROR(LogCategory::Scene, "GridRenderer created with null scene");
    }
}

void GridRenderer::setGridStyle(GridStyle style)
{
    if (m_gridStyle != style) {
        m_gridStyle = style;
        if (m_scene) {
            m_scene->invalidate(m_scene->sceneRect(), QGraphicsScene::BackgroundLayer);
            m_scene->update();
        }
        emit gridPropertiesChanged();
    }
}

void GridRenderer::setGridVisible(bool visible)
{
    if (m_gridVisible != visible) {
        m_gridVisible = visible;
        LOG_DEBUG_F(LogCategory::Scene, "Grid visibility changed to: %s", 
                    visible ? "true" : "false");
        
        if (m_scene) {
            m_scene->invalidate(m_scene->sceneRect(), QGraphicsScene::BackgroundLayer);
            m_scene->update();
        }
        
        emit gridPropertiesChanged();
    }
}

void GridRenderer::setGridSize(int size)
{
    int newSize = qMax(10, size);
    if (m_gridSize != newSize) {
        m_gridSize = newSize;
        LOG_DEBUG_F(LogCategory::Scene, "Grid size changed to: %d", newSize);
        
        if (m_scene) {
            m_scene->invalidate(m_scene->sceneRect(), QGraphicsScene::BackgroundLayer);
            m_scene->update();
        }
        
        emit gridPropertiesChanged();
    }
}

void GridRenderer::setSnapToGrid(bool snap)
{
    if (m_snapToGrid != snap) {
        m_snapToGrid = snap;
        LOG_DEBUG_F(LogCategory::Scene, "Snap to grid changed to: %s", 
                    snap ? "true" : "false");
        emit gridPropertiesChanged();
    }
}

void GridRenderer::drawGrid(QPainter* painter, const QRectF& rect)
{
    if (!m_gridVisible || !painter || !painter->isActive() || !painter->paintEngine() || !painter->paintEngine()->isActive()) return;
    if (rect.isEmpty() || !rect.isValid()) return;
    
    auto* ngScene = qobject_cast<NodeGraphicsScene*>(m_scene);
    bool inModuleEdit = ngScene && ngScene->isInModuleEditMode();
    
    const auto& theme = ThemeManager::instance()->currentTheme();
    QColor minorColor = inModuleEdit ? theme.gridMinor.lighter(130) : theme.gridMinor;
    QColor majorColor = inModuleEdit ? theme.gridMajor.lighter(130) : theme.gridMajor;
    QColor dotColor   = inModuleEdit ? theme.primaryAccent : theme.gridDot;
    
    QPen minorPen(minorColor, 1.0, Qt::SolidLine);
    minorPen.setCosmetic(true);
    QPen majorPen(majorColor, 1.2, Qt::SolidLine);
    majorPen.setCosmetic(true);
    QPen dotPen(dotColor, 2.0, Qt::SolidLine);
    dotPen.setCosmetic(true);
    
    int gridSize = m_gridSize;
    if (gridSize <= 0) gridSize = 20;

    // Scale-adaptive grid step: adapt stepFactor when zooming out
    // so dots and lines remain comfortably spaced in screen coordinates (>= 14 screen pixels)
    // and never become overcrowded, blurry, or dropped by an arbitrary ceiling.
    qreal scale = 1.0;
    if (painter && painter->transform().m11() > 0.001) {
        scale = painter->transform().m11();
    }

    int stepFactor = 1;
    while (gridSize * stepFactor * scale < 14.0) {
        stepFactor *= 2;
    }
    int effectiveGridSize = gridSize * stepFactor;
    int majorStep = effectiveGridSize * 5;
    
    int startX = qFloor(rect.left() / effectiveGridSize) * effectiveGridSize;
    int endX = qCeil(rect.right() / effectiveGridSize) * effectiveGridSize;
    int startY = qFloor(rect.top() / effectiveGridSize) * effectiveGridSize;
    int endY = qCeil(rect.bottom() / effectiveGridSize) * effectiveGridSize;
    
    int numX = ((endX - startX) / effectiveGridSize) + 1;
    int numY = ((endY - startY) / effectiveGridSize) + 1;
    if (numX <= 0 || numY <= 0) return;

    if (m_gridStyle == GridStyle::Lines || m_gridStyle == GridStyle::LinesAndPoints) {
        QList<QLineF> minorLines;
        QList<QLineF> majorLines;
        minorLines.reserve(numX + numY);
        majorLines.reserve((numX + numY) / 5 + 4);
        
        for (int x = startX; x <= endX; x += effectiveGridSize) {
            int modVal = std::abs(x) % majorStep;
            if (modVal == 0) {
                majorLines.append(QLineF(x, rect.top(), x, rect.bottom()));
            } else {
                minorLines.append(QLineF(x, rect.top(), x, rect.bottom()));
            }
        }
        
        for (int y = startY; y <= endY; y += effectiveGridSize) {
            int modVal = std::abs(y) % majorStep;
            if (modVal == 0) {
                majorLines.append(QLineF(rect.left(), y, rect.right(), y));
            } else {
                minorLines.append(QLineF(rect.left(), y, rect.right(), y));
            }
        }

        painter->setPen(minorPen);
        painter->drawLines(minorLines);
        
        painter->setPen(majorPen);
        painter->drawLines(majorLines);
    }

    if (m_gridStyle == GridStyle::Points || m_gridStyle == GridStyle::LinesAndPoints) {
        // Draw crisp intersection dots at grid intersections for modern CAD look
        int totalDots = numX * numY;
        if (totalDots > 0) {
            QList<QPointF> dots;
            dots.reserve(totalDots);
            for (int x = startX; x <= endX; x += effectiveGridSize) {
                for (int y = startY; y <= endY; y += effectiveGridSize) {
                    dots.append(QPointF(x, y));
                }
            }
            painter->setPen(dotPen);
            painter->drawPoints(dots.constData(), static_cast<int>(dots.size()));
        }
    }
}

QPointF GridRenderer::snapToGrid(const QPointF& point) const
{
    if (!m_snapToGrid) {
        return point;
    }
    
    return calculateSnapPosition(point);
}

QRectF GridRenderer::snapRectToGrid(const QRectF& rect) const
{
    if (!m_snapToGrid) {
        return rect;
    }
    
    QPointF topLeft = snapToGrid(rect.topLeft());
    QPointF bottomRight = snapToGrid(rect.bottomRight());
    
    return QRectF(topLeft, bottomRight);
}

QPointF GridRenderer::getGridPosition(const QPointF& point) const
{
    return QPointF(
        qRound(point.x() / m_gridSize) * m_gridSize,
        qRound(point.y() / m_gridSize) * m_gridSize
    );
}

QPointF GridRenderer::getNearestGridPoint(const QPointF& point) const
{
    return getGridPosition(point);
}

QList<QLineF> GridRenderer::calculateGridLines(const QRectF& rect) const
{
    QList<QLineF> lines;
    
    // Add vertical lines
    lines.append(generateVerticalLines(rect));
    
    // Add horizontal lines
    lines.append(generateHorizontalLines(rect));
    
    // Optimize lines for better performance
    optimizeGridLines(lines);
    
    return lines;
}

void GridRenderer::setGridPen(const QPen& pen)
{
    if (m_gridPen != pen) {
        m_gridPen = pen;
        LOG_DEBUG(LogCategory::Scene, "Grid pen changed");
        
        if (m_scene) {
            m_scene->invalidate(m_scene->sceneRect(), QGraphicsScene::BackgroundLayer);
        }
        
        emit gridPropertiesChanged();
    }
}

bool GridRenderer::isOnGrid(const QPointF& point) const
{
    QPointF gridPos = getGridPosition(point);
    return qAbs(point.x() - gridPos.x()) < 0.1 && qAbs(point.y() - gridPos.y()) < 0.1;
}

QPointF GridRenderer::getGridOffset(const QPointF& point) const
{
    QPointF gridPos = getGridPosition(point);
    return point - gridPos;
}

QPointF GridRenderer::calculateSnapPosition(const QPointF& point) const
{
    return QPointF(
        qRound(point.x() / m_gridSize) * m_gridSize,
        qRound(point.y() / m_gridSize) * m_gridSize
    );
}

QList<QLineF> GridRenderer::generateVerticalLines(const QRectF& rect) const
{
    QList<QLineF> lines;
    
    int startX = qFloor(rect.left() / m_gridSize) * m_gridSize;
    int endX = qCeil(rect.right() / m_gridSize) * m_gridSize;
    
    for (int x = startX; x <= endX; x += m_gridSize) {
        lines.append(QLineF(x, rect.top(), x, rect.bottom()));
    }
    
    return lines;
}

QList<QLineF> GridRenderer::generateHorizontalLines(const QRectF& rect) const
{
    QList<QLineF> lines;
    
    int startY = qFloor(rect.top() / m_gridSize) * m_gridSize;
    int endY = qCeil(rect.bottom() / m_gridSize) * m_gridSize;
    
    for (int y = startY; y <= endY; y += m_gridSize) {
        lines.append(QLineF(rect.left(), y, rect.right(), y));
    }
    
    return lines;
}

void GridRenderer::optimizeGridLines(QList<QLineF>& lines) const
{
    // Remove duplicate lines and optimize for rendering
    // This is a simple optimization - in a more complex system,
    // we might want to merge adjacent lines or use other techniques
    
    QSet<QLineF> uniqueLines;
    for (const QLineF& line : lines) {
        uniqueLines.insert(line);
    }
    
    lines = uniqueLines.values();
}





