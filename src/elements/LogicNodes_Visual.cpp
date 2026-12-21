#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>

// =============================================================================
// Visual Organization Elements (Regions)
// =============================================================================

RegionNode::RegionNode(QGraphicsItem* parent)
    : NodeBase("REGION", parent)
{
    setZValue(-10.0);
    setProperty("width", 320.0);
    setProperty("height", 200.0);
    setProperty("subtitle", QString("Region"));
    m_title = "Region";
    updateNodeSize();
}

QString RegionNode::subtitle() const
{
    QString sub = getProperty("subtitle").toString().trimmed();
    return sub.isEmpty() ? m_title : sub;
}

void RegionNode::setSubtitle(const QString& sub)
{
    QString clean = sub.trimmed().isEmpty() ? QString("Region") : sub.trimmed();
    setProperty("subtitle", clean);
    NodeBase::setTitle(clean);
}

QString RegionNode::note() const
{
    return getProperty("note").toString();
}

void RegionNode::setNote(const QString& text)
{
    setProperty("note", text);
    update();
}

void RegionNode::setTitle(const QString& title)
{
    QString clean = title.trimmed().isEmpty() ? QString("Region") : title.trimmed();
    setProperty("subtitle", clean);
    NodeBase::setTitle(clean);
}

qreal RegionNode::regionWidth() const
{
    return qMax(140.0, getProperty("width", 320.0).toDouble());
}

void RegionNode::setRegionWidth(qreal w)
{
    setProperty("width", qMax(140.0, w));
    updateNodeSize();
}

qreal RegionNode::regionHeight() const
{
    return qMax(100.0, getProperty("height", 200.0).toDouble());
}

void RegionNode::setRegionHeight(qreal h)
{
    setProperty("height", qMax(100.0, h));
    updateNodeSize();
}

void RegionNode::setRegionSize(qreal w, qreal h)
{
    setProperty("width", qMax(140.0, w));
    setProperty("height", qMax(100.0, h));
    updateNodeSize();
}

void RegionNode::syncConfiguration()
{
    QString sub = getProperty("subtitle").toString().trimmed();
    if (!sub.isEmpty() && sub != m_title) {
        m_title = sub;
    }
    updateNodeSize();
}

void RegionNode::updateNodeSize()
{
    QSizeF newSize(regionWidth(), regionHeight());
    if (m_nodeSize != newSize) {
        prepareGeometryChange();
        m_nodeSize = newSize;
        update();
    }
}

QRectF RegionNode::boundingRect() const
{
    return QRectF(0, 0, regionWidth(), regionHeight());
}

QPainterPath RegionNode::shape() const
{
    // Hollow shape: top header bar (28px), 6px perimeter border, and 18x18 bottom-right resize grip.
    // This allows clicks inside the region interior to pass through to inner circuit elements and wires.
    QRectF r = boundingRect();
    QPainterPath p;
    p.setFillRule(Qt::WindingFill);
    // Header bar
    p.addRect(QRectF(0, 0, r.width(), 28.0));
    // Left border
    p.addRect(QRectF(0, 28.0, 6.0, qMax(0.0, r.height() - 28.0)));
    // Right border
    p.addRect(QRectF(qMax(0.0, r.width() - 6.0), 28.0, 6.0, qMax(0.0, r.height() - 28.0)));
    // Bottom border
    p.addRect(QRectF(0, qMax(0.0, r.height() - 6.0), r.width(), 6.0));
    // Bottom-right resize grip
    p.addRect(QRectF(qMax(0.0, r.width() - 18.0), qMax(0.0, r.height() - 18.0), 18.0, 18.0));
    return p.simplified();
}

bool RegionNode::isInResizeGrip(const QPointF& localPos) const
{
    QRectF r = boundingRect();
    QRectF grip(r.width() - 18.0, r.height() - 18.0, 18.0, 18.0);
    return grip.contains(localPos);
}

void RegionNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)

    QRectF rect = boundingRect();
    const auto& theme = ThemeManager::instance()->currentTheme();

    painter->save();

    // Subtle translucent body fill
    QColor bodyFill = theme.surfaceVariantBg;
    bodyFill.setAlpha(theme.isDark ? 45 : 60);
    painter->setBrush(QBrush(bodyFill));

    QColor borderCol = isSelected() ? theme.primaryAccent : theme.borderColor;
    QPen borderPen(borderCol, isSelected() ? 2.0 : 1.5, isSelected() ? Qt::SolidLine : Qt::DashLine);
    painter->setPen(borderPen);
    painter->drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    // Header band for the top-left subtitle
    constexpr qreal headerH = 28.0;
    QRectF headerRect(1.0, 1.0, rect.width() - 2.0, headerH);
    QColor headerFill = theme.surfaceVariantBg;
    headerFill.setAlpha(theme.isDark ? 190 : 210);
    painter->setBrush(QBrush(headerFill));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(headerRect, 7, 7);

    // Subtle divider line below header
    painter->setPen(QPen(borderCol, 1.0));
    painter->drawLine(QPointF(1.0, headerH), QPointF(rect.width() - 1.0, headerH));

    // Top-left subtitle text
    painter->setPen(QPen(theme.textPrimary));
    painter->setFont(QFont("Segoe UI", 9, QFont::Bold));
    QRectF textRect(12.0, 0.0, rect.width() - 24.0, headerH);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, subtitle());

    // Note, up from the foot, clear of the resize grip. A region that is too small shows its first lines.
    if (const QString text = note().trimmed(); !text.isEmpty()) {
        painter->setPen(QPen(theme.textPrimary));
        painter->setFont(QFont("Segoe UI", 9));
        const QRectF room = rect.adjusted(14.0, headerH + 8.0, -24.0, -12.0);
        constexpr int flags = Qt::AlignLeft | Qt::TextWordWrap;
        const qreal height = painter->boundingRect(room, flags, text).height();
        painter->setClipRect(room, Qt::IntersectClip);
        painter->drawText(room.adjusted(0.0, qMax(0.0, room.height() - height), 0.0, 0.0), flags, text);
        painter->setClipping(false);
    }

    // Bottom-right resize grip lines
    painter->setPen(QPen(theme.textSecondary, 1.2));
    qreal rx = rect.width() - 5.0;
    qreal ry = rect.height() - 5.0;
    painter->drawLine(QPointF(rx - 8.0, ry), QPointF(rx, ry - 8.0));
    painter->drawLine(QPointF(rx - 4.0, ry), QPointF(rx, ry - 4.0));

    painter->restore();
}

void RegionNode::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isInResizeGrip(event->pos())) {
        m_resizing = true;
        m_resizeStartMouseScene = event->scenePos();
        m_resizeStartSize = QSizeF(regionWidth(), regionHeight());
        setSelected(true);
        event->accept();
        return;
    }
    NodeBase::mousePressEvent(event);
}

void RegionNode::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing) {
        QPointF delta = event->scenePos() - m_resizeStartMouseScene;
        qreal newW = qMax(140.0, m_resizeStartSize.width() + delta.x());
        qreal newH = qMax(100.0, m_resizeStartSize.height() + delta.y());
        if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
            if (ngs->snapToGrid() && ngs->gridSize() > 0) {
                int gs = ngs->gridSize();
                newW = qRound(newW / gs) * gs;
                newH = qRound(newH / gs) * gs;
            }
        }
        setRegionSize(newW, newH);
        event->accept();
        return;
    }
    NodeBase::mouseMoveEvent(event);
}

void RegionNode::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing && event->button() == Qt::LeftButton) {
        m_resizing = false;
        emit propertyChanged("width", regionWidth());
        emit propertyChanged("height", regionHeight());
        event->accept();
        return;
    }
    NodeBase::mouseReleaseEvent(event);
}

void RegionNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    bool ok = false;
    QString newSub = QInputDialog::getText(nullptr, "Edit Region Subtitle",
                                           "Region Subtitle:", QLineEdit::Normal,
                                           subtitle(), &ok);
    if (ok && !newSub.trimmed().isEmpty()) {
        setSubtitle(newSub.trimmed());
    }
    event->accept();
}

void RegionNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    setSelected(true);
    QMenu menu;
    QAction* editSubAct = menu.addAction("Edit Region Subtitle...");
    menu.addSeparator();
    QAction* deleteAct = menu.addAction("Delete Region");
    menu.addSeparator();
    QAction* propsAct = menu.addAction("Properties");

    QAction* chosen = menu.exec(event->screenPos());
    if (chosen == editSubAct) {
        bool ok = false;
        QString newSub = QInputDialog::getText(nullptr, "Edit Region Subtitle",
                                               "Region Subtitle:", QLineEdit::Normal,
                                               subtitle(), &ok);
        if (ok && !newSub.trimmed().isEmpty()) {
            setSubtitle(newSub.trimmed());
        }
    } else if (chosen == deleteAct) {
        emit deleteRequested();
    } else if (chosen == propsAct) {
        emit propertiesRequested();
    }
    event->accept();
}

