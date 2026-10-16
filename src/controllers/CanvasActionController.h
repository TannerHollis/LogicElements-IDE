#pragma once

#include <QtCore/QObject>
#include <QtCore/QList>

class NodeGraphicsView;
class NodeGraphicsScene;

/**
 * @brief Controller that orchestrates canvas zooming, grid visibility/snapping,
 * alignment, and distribution commands for the active viewport and scene.
 */
class CanvasActionController : public QObject
{
    Q_OBJECT

public:
    explicit CanvasActionController(QObject* parent = nullptr);
    ~CanvasActionController() override = default;

    void zoomIn(NodeGraphicsView* view);
    void zoomOut(NodeGraphicsView* view);
    void zoomFit(NodeGraphicsView* view, NodeGraphicsScene* scene);

    void setGridVisible(const QList<NodeGraphicsView*>& views, bool visible);
    void setSnapToGrid(const QList<NodeGraphicsView*>& views, bool snap);

    void alignLeft(NodeGraphicsScene* scene);
    void alignRight(NodeGraphicsScene* scene);
    void alignTop(NodeGraphicsScene* scene);
    void alignBottom(NodeGraphicsScene* scene);
    void alignCenterH(NodeGraphicsScene* scene);
    void alignCenterV(NodeGraphicsScene* scene);

    void distributeH(NodeGraphicsScene* scene);
    void distributeV(NodeGraphicsScene* scene);
    void snapSelectedToGrid(NodeGraphicsScene* scene);
};
