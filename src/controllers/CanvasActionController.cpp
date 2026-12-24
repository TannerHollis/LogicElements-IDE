#include "stdafx.h"
#include "CanvasActionController.h"
#include "IdeActions.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/PerformanceBannerWidget.h"
#include <QtGui/QAction>

CanvasActionController::CanvasActionController(QWidget* window, SheetController* sheets, const IdeActions& actions, QObject* parent)
    : QObject(parent)
    , m_sheets(sheets)
    , m_actions(actions)
    , m_performanceBanner(new PerformanceBannerWidget(window))
{
    m_performanceBanner->setVisible(false);
}

void CanvasActionController::attach(NodeGraphicsView* view)
{
    connect(view, &NodeGraphicsView::lowFpsDetected, this, &CanvasActionController::onLowFpsDetected);
    view->setHardwareAcceleration(AppSettings::hardwareAccelerationEnabled(), AppSettings::msaaSamples());
    if (auto* scene = qobject_cast<NodeGraphicsScene*>(view->scene())) {
        applyGridSettings(scene);
        scene->setSnapToGrid(m_actions.snapToGrid->isChecked());
    }
}

// --- The canvas in front

void CanvasActionController::zoomIn()
{
    if (NodeGraphicsView* view = m_sheets->currentView()) view->scale(1.2, 1.2);
}

void CanvasActionController::zoomOut()
{
    if (NodeGraphicsView* view = m_sheets->currentView()) view->scale(1.0 / 1.2, 1.0 / 1.2);
}

void CanvasActionController::zoomFit()
{
    NodeGraphicsView* view = m_sheets->currentView();
    if (view && view->scene()) view->fitInView(view->scene()->itemsBoundingRect(), Qt::KeepAspectRatio);
}

void CanvasActionController::align(NodeGraphicsScene::AlignType how)
{
    if (NodeGraphicsScene* scene = m_sheets->currentScene()) scene->alignSelectedNodes(how);
}

void CanvasActionController::distribute(NodeGraphicsScene::DistributeType how)
{
    if (NodeGraphicsScene* scene = m_sheets->currentScene()) scene->distributeSelectedNodes(how);
}

void CanvasActionController::snapSelectedToGrid()
{
    if (NodeGraphicsScene* scene = m_sheets->currentScene()) scene->snapSelectedNodesToGrid();
}

// --- Every canvas

void CanvasActionController::applyGridVisible()
{
    for (NodeGraphicsScene* scene : m_sheets->scenes()) scene->setGridVisible(m_actions.showGrid->isChecked());
}

void CanvasActionController::applySnapToGrid()
{
    for (NodeGraphicsScene* scene : m_sheets->scenes()) scene->setSnapToGrid(m_actions.snapToGrid->isChecked());
}

void CanvasActionController::setGridStyle(AppSettings::GridStyle style)
{
    AppSettings::setGridStyle(style);
    applyGridSettings();
    m_actions.gridLines->setChecked(style == AppSettings::GridStyle::Lines);
    m_actions.gridPoints->setChecked(style == AppSettings::GridStyle::Points);
    m_actions.gridBoth->setChecked(style == AppSettings::GridStyle::LinesAndPoints);
}

void CanvasActionController::applyGridSettings()
{
    for (NodeGraphicsScene* scene : m_sheets->scenes()) applyGridSettings(scene);
}

void CanvasActionController::applyGridSettings(NodeGraphicsScene* scene) const
{
    scene->setGridStyle(AppSettings::gridStyle());
    scene->setGridSize(AppSettings::gridStepSize());
    scene->setGridVisible(m_actions.showGrid->isChecked());
}

void CanvasActionController::applyHardwareAcceleration()
{
    const bool enabled = AppSettings::hardwareAccelerationEnabled();
    if (enabled) m_performanceBanner->hideBanner();
    for (NodeGraphicsView* view : m_sheets->views()) view->setHardwareAcceleration(enabled, AppSettings::msaaSamples());
}

void CanvasActionController::onLowFpsDetected(double fps)
{
    // Strictly only when hardware acceleration is disabled
    if (AppSettings::hardwareAccelerationEnabled() || AppSettings::suppressLowFpsPrompt() || !AppSettings::lowFpsPromptEnabled()) return;
    m_performanceBanner->showBanner(fps);
}
