#pragma once

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QRectF>

class NodeBase;

namespace CanvasAlignmentUtils {

enum class AlignType {
    Left,
    Right,
    Top,
    Bottom,
    CenterHorizontal,
    CenterVertical
};

enum class DistributeType {
    Horizontal,
    Vertical
};

QPointF snapPointToGrid(const QPointF& pos, qreal gridSize = 20.0);
void alignNodes(const QList<NodeBase*>& nodes, AlignType type, bool snapToGrid = false, qreal gridSize = 20.0);
void distributeNodes(QList<NodeBase*> nodes, DistributeType type, bool snapToGrid = false, qreal gridSize = 20.0);
void snapNodes(const QList<NodeBase*>& nodes, qreal gridSize = 20.0);

} // namespace CanvasAlignmentUtils
