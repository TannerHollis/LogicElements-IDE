#include "stdafx.h"
#include "CanvasAlignmentUtils.h"
#include "../nodes/NodeBase.h"
#include <algorithm>
#include <limits>
#include <cmath>

namespace CanvasAlignmentUtils {

QPointF snapPointToGrid(const QPointF& pos, qreal gridSize)
{
    if (gridSize <= 0.0) return pos;
    qreal x = std::round(pos.x() / gridSize) * gridSize;
    qreal y = std::round(pos.y() / gridSize) * gridSize;
    return QPointF(x, y);
}

void alignNodes(const QList<NodeBase*>& nodes, AlignType type, bool snapToGrid, qreal gridSize)
{
    if (nodes.size() < 2) return;

    qreal minLeft = (std::numeric_limits<qreal>::max)();
    qreal maxRight = (std::numeric_limits<qreal>::lowest)();
    qreal minTop = (std::numeric_limits<qreal>::max)();
    qreal maxBottom = (std::numeric_limits<qreal>::lowest)();

    for (NodeBase* node : nodes) {
        if (!node) continue;
        QRectF br = node->boundingRect();
        QPointF p = node->pos();
        if (p.x() < minLeft) minLeft = p.x();
        if (p.x() + br.width() > maxRight) maxRight = p.x() + br.width();
        if (p.y() < minTop) minTop = p.y();
        if (p.y() + br.height() > maxBottom) maxBottom = p.y() + br.height();
    }

    qreal centerH = (minLeft + maxRight) / 2.0;
    qreal centerV = (minTop + maxBottom) / 2.0;

    for (NodeBase* node : nodes) {
        if (!node) continue;
        QRectF br = node->boundingRect();
        QPointF targetPos = node->pos();

        switch (type) {
        case AlignType::Left:
            targetPos.setX(minLeft);
            break;
        case AlignType::Right:
            targetPos.setX(maxRight - br.width());
            break;
        case AlignType::Top:
            targetPos.setY(minTop);
            break;
        case AlignType::Bottom:
            targetPos.setY(maxBottom - br.height());
            break;
        case AlignType::CenterHorizontal:
            targetPos.setX(centerH - br.width() / 2.0);
            break;
        case AlignType::CenterVertical:
            targetPos.setY(centerV - br.height() / 2.0);
            break;
        }

        if (snapToGrid) {
            targetPos = snapPointToGrid(targetPos, gridSize);
        }

        node->setPos(targetPos);
    }
}

void distributeNodes(QList<NodeBase*> nodes, DistributeType type, bool snapToGrid, qreal gridSize)
{
    // Filter out null nodes
    QList<NodeBase*> validNodes;
    for (NodeBase* n : nodes) {
        if (n) validNodes.append(n);
    }
    if (validNodes.size() < 3) return;

    if (type == DistributeType::Horizontal) {
        std::sort(validNodes.begin(), validNodes.end(), [](NodeBase* a, NodeBase* b) {
            return a->pos().x() < b->pos().x();
        });

        NodeBase* first = validNodes.first();
        NodeBase* last = validNodes.last();

        qreal firstRight = first->pos().x() + first->boundingRect().width();
        qreal lastLeft = last->pos().x();

        qreal intermediateWidths = 0.0;
        for (int i = 1; i < validNodes.size() - 1; ++i) {
            intermediateWidths += validNodes[i]->boundingRect().width();
        }

        qreal totalSpace = lastLeft - firstRight;
        int gaps = validNodes.size() - 1;

        if (totalSpace - intermediateWidths > 0) {
            qreal gap = (totalSpace - intermediateWidths) / gaps;
            qreal curX = firstRight + gap;
            for (int i = 1; i < validNodes.size() - 1; ++i) {
                QPointF pos = validNodes[i]->pos();
                pos.setX(curX);
                if (snapToGrid) pos = snapPointToGrid(pos, gridSize);
                validNodes[i]->setPos(pos);
                curX += validNodes[i]->boundingRect().width() + gap;
            }
        } else {
            qreal firstCenter = first->pos().x() + first->boundingRect().width() / 2.0;
            qreal lastCenter = last->pos().x() + last->boundingRect().width() / 2.0;
            qreal step = (lastCenter - firstCenter) / gaps;
            for (int i = 1; i < validNodes.size() - 1; ++i) {
                qreal targetCenter = firstCenter + i * step;
                QPointF pos = validNodes[i]->pos();
                pos.setX(targetCenter - validNodes[i]->boundingRect().width() / 2.0);
                if (snapToGrid) pos = snapPointToGrid(pos, gridSize);
                validNodes[i]->setPos(pos);
            }
        }
    } else { // Vertical
        std::sort(validNodes.begin(), validNodes.end(), [](NodeBase* a, NodeBase* b) {
            return a->pos().y() < b->pos().y();
        });

        NodeBase* first = validNodes.first();
        NodeBase* last = validNodes.last();

        qreal firstBottom = first->pos().y() + first->boundingRect().height();
        qreal lastTop = last->pos().y();

        qreal intermediateHeights = 0.0;
        for (int i = 1; i < validNodes.size() - 1; ++i) {
            intermediateHeights += validNodes[i]->boundingRect().height();
        }

        qreal totalSpace = lastTop - firstBottom;
        int gaps = validNodes.size() - 1;

        if (totalSpace - intermediateHeights > 0) {
            qreal gap = (totalSpace - intermediateHeights) / gaps;
            qreal curY = firstBottom + gap;
            for (int i = 1; i < validNodes.size() - 1; ++i) {
                QPointF pos = validNodes[i]->pos();
                pos.setY(curY);
                if (snapToGrid) pos = snapPointToGrid(pos, gridSize);
                validNodes[i]->setPos(pos);
                curY += validNodes[i]->boundingRect().height() + gap;
            }
        } else {
            qreal firstCenter = first->pos().y() + first->boundingRect().height() / 2.0;
            qreal lastCenter = last->pos().y() + last->boundingRect().height() / 2.0;
            qreal step = (lastCenter - firstCenter) / gaps;
            for (int i = 1; i < validNodes.size() - 1; ++i) {
                qreal targetCenter = firstCenter + i * step;
                QPointF pos = validNodes[i]->pos();
                pos.setY(targetCenter - validNodes[i]->boundingRect().height() / 2.0);
                if (snapToGrid) pos = snapPointToGrid(pos, gridSize);
                validNodes[i]->setPos(pos);
            }
        }
    }
}

void snapNodes(const QList<NodeBase*>& nodes, qreal gridSize)
{
    for (NodeBase* node : nodes) {
        if (!node) continue;
        node->setPos(snapPointToGrid(node->pos(), gridSize));
    }
}

} // namespace CanvasAlignmentUtils
