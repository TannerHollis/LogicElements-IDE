#include "stdafx.h"
#include "NodeGraphicsScene.h"
#include "GridRenderer.h"
#include "../styles/ThemeManager.h"
#include "../settings/AppSettings.h"
#include <QtGui/QPainter>
#include <QtGui/QPaintEngine>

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

QPointF NodeGraphicsScene::snapToGrid(const QPointF& point) const
{
    return m_gridRenderer->snapToGrid(point);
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
