#include "stdafx.h"
#include "ModuleNode.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtGui/QPainter>
#include <QtGui/QFontMetrics>

void ModuleNode::setCustomSize(qreal width, qreal height)
{
    QSizeF minSz = minimumSize();
    qreal effectiveW = qMax(minSz.width(), width);
    qreal effectiveH = qMax(minSz.height(), height);

    setProperty("width", effectiveW);
    setProperty("height", effectiveH);
    updateNodeSize();
}

void ModuleNode::resetToMinimumSize()
{
    setProperty("width", QVariant());
    setProperty("height", QVariant());
    updateNodeSize();
}

void ModuleNode::updateNodeSize()
{
    QSizeF minSz = minimumSize();
    qreal w = customWidth();
    qreal h = customHeight();

    qreal finalW = qMax(minSz.width(), w);
    qreal finalH = qMax(minSz.height(), h);

    QSizeF newSize(finalW, finalH);
    if (m_nodeSize != newSize) {
        prepareGeometryChange();
        m_nodeSize = newSize;
        layoutPins();
        update();
    }
}

bool ModuleNode::isInResizeGrip(const QPointF& localPos) const
{
    QRectF r = boundingRect();
    QRectF grip(r.width() - 18.0, r.height() - 18.0, 18.0, 18.0);
    return grip.contains(localPos);
}

void ModuleNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    event->accept();
    editModule();
}

void ModuleNode::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isInResizeGrip(event->pos())) {
        m_resizing = true;
        m_resizeStartMouseScene = event->scenePos();
        m_resizeStartSize = m_nodeSize;
        setSelected(true);
        event->accept();
        return;
    }
    NodeBase::mousePressEvent(event);
}

void ModuleNode::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing) {
        QPointF delta = event->scenePos() - m_resizeStartMouseScene;
        QSizeF minSz = minimumSize();
        qreal newW = qMax(minSz.width(), m_resizeStartSize.width() + delta.x());
        qreal newH = qMax(minSz.height(), m_resizeStartSize.height() + delta.y());
        if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
            if (ngs->snapToGrid() && ngs->gridSize() > 0) {
                int gs = ngs->gridSize();
                newW = qRound(newW / gs) * gs;
                newH = qRound(newH / gs) * gs;
                newW = qMax(minSz.width(), newW);
                newH = qMax(minSz.height(), newH);
            }
        }
        setCustomSize(newW, newH);
        event->accept();
        return;
    }
    NodeBase::mouseMoveEvent(event);
}

void ModuleNode::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing && event->button() == Qt::LeftButton) {
        m_resizing = false;
        if (isInResizeGrip(event->pos())) {
            setCursor(Qt::SizeFDiagCursor);
        } else {
            unsetCursor();
        }
        emit propertyChanged("width", m_nodeSize.width());
        emit propertyChanged("height", m_nodeSize.height());
        event->accept();
        return;
    }
    NodeBase::mouseReleaseEvent(event);
}

void ModuleNode::hoverMoveEvent(QGraphicsSceneHoverEvent* event)
{
    if (isInResizeGrip(event->pos())) {
        setCursor(Qt::SizeFDiagCursor);
    } else if (!m_resizing) {
        unsetCursor();
    }
    NodeBase::hoverMoveEvent(event);
}

void ModuleNode::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    if (!m_resizing) {
        unsetCursor();
    }
    NodeBase::hoverLeaveEvent(event);
}

void ModuleNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    QMenu menu;
    int linkedCount = getLinkedInstanceCount();
    
    QAction* editorAct = menu.addAction("Module Editor...");
    QAction* editCircAct = menu.addAction(linkedCount > 1 ? QString("Edit Circuit (%1 linked)...").arg(linkedCount) : "Edit Circuit");
    QAction* makeUniqueAct = menu.addAction("Make Unique");
    menu.addSeparator();
    QAction* unpackAct = menu.addAction("Unpack Module to Canvas");

    QAction* selected = menu.exec(event->screenPos());
    if (selected == editorAct) {
        openModuleEditorDialog();
    } else if (selected == editCircAct) {
        editModule();
    } else if (selected == makeUniqueAct) {
        makeUnique();
    } else if (selected == unpackAct) {
        emit unpackRequested(this);
    }
}

void ModuleNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    NodeBase::paint(painter, option, widget);
    
    QRectF rect = boundingRect();
    int linkedCount = getLinkedInstanceCount();
    const auto& theme = ThemeManager::instance()->currentTheme();

    painter->save();
    if (linkedCount > 1) {
        // Draw Linked badge using theme tokens
        QString badgeText = QString("LINKED: %1").arg(linkedCount);
        QFont font("Segoe UI", 7, QFont::Bold);
        painter->setFont(font);
        QFontMetrics fm(font);
        int textW = fm.horizontalAdvance(badgeText);
        QRectF badgeRect(rect.width() - textW - 12, 4, textW + 8, 14);

        painter->setBrush(QBrush(theme.surfaceVariantBg));
        painter->setPen(QPen(theme.primaryAccent, 1));
        painter->drawRoundedRect(badgeRect, 3, 3);

        painter->setPen(theme.primaryAccent);
        painter->drawText(badgeRect, Qt::AlignCenter, badgeText);
    } else {
        // Draw module badge using theme tokens
        QRectF badgeRect(rect.width() - 36, 4, 30, 14);
        painter->setBrush(QBrush(theme.surfaceVariantBg));
        painter->setPen(QPen(theme.borderColor, 1));
        painter->drawRoundedRect(badgeRect, 3, 3);

        painter->setFont(QFont("Segoe UI", 7, QFont::Bold));
        painter->setPen(theme.textSecondary);
        painter->drawText(badgeRect, Qt::AlignCenter, "MOD");
    }

    // Draw diagonal resize grip lines in the bottom-right corner
    QColor gripCol = theme.textSecondary;
    gripCol.setAlpha(theme.isDark ? 100 : 130);
    painter->setPen(QPen(gripCol, 1.2, Qt::SolidLine, Qt::RoundCap));
    qreal rx = rect.width() - 5.0;
    qreal ry = rect.height() - 5.0;
    painter->drawLine(QPointF(rx - 10.0, ry), QPointF(rx, ry - 10.0));
    painter->drawLine(QPointF(rx - 6.0, ry), QPointF(rx, ry - 6.0));
    painter->drawLine(QPointF(rx - 2.0, ry), QPointF(rx, ry - 2.0));

    painter->restore();
}
