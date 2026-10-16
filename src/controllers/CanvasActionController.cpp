#include "stdafx.h"
#include "CanvasActionController.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/NodeGraphicsScene.h"

CanvasActionController::CanvasActionController(QObject* parent)
    : QObject(parent)
{
}

void CanvasActionController::zoomIn(NodeGraphicsView* view)
{
    if (view) {
        view->scale(1.2, 1.2);
    }
}

void CanvasActionController::zoomOut(NodeGraphicsView* view)
{
    if (view) {
        view->scale(1.0 / 1.2, 1.0 / 1.2);
    }
}

void CanvasActionController::zoomFit(NodeGraphicsView* view, NodeGraphicsScene* scene)
{
    if (view && scene) {
        view->fitInView(scene->itemsBoundingRect(), Qt::KeepAspectRatio);
    }
}

void CanvasActionController::setGridVisible(const QList<NodeGraphicsView*>& views, bool visible)
{
    for (auto* v : views) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setGridVisible(visible);
            }
        }
    }
}

void CanvasActionController::setSnapToGrid(const QList<NodeGraphicsView*>& views, bool snap)
{
    for (auto* v : views) {
        if (v && v->scene()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
                sc->setSnapToGrid(snap);
            }
        }
    }
}

void CanvasActionController::alignLeft(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
    }
}

void CanvasActionController::alignRight(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::Right);
    }
}

void CanvasActionController::alignTop(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
    }
}

void CanvasActionController::alignBottom(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::Bottom);
    }
}

void CanvasActionController::alignCenterH(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterHorizontal);
    }
}

void CanvasActionController::alignCenterV(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterVertical);
    }
}

void CanvasActionController::distributeH(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
    }
}

void CanvasActionController::distributeV(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
    }
}

void CanvasActionController::snapSelectedToGrid(NodeGraphicsScene* scene)
{
    if (scene) {
        scene->snapSelectedNodesToGrid();
    }
}
