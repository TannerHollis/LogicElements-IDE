#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include "../settings/AppSettings.h"
#include "../canvas/OverlayMode.h"
#include "../elements/ElementSpec.h"
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QFont>
#include <QtGui/QFontMetrics>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtWidgets/QWidget>

/** The faint drawing of an element's symbol in the body of its node */
static void drawSymbol(QPainter* painter, const QRectF& bodyRect, const ElementSymbol& symbol, const ThemeColors& theme)
{
    if (symbol.shape == ElementSymbol::None) return;
    if (bodyRect.width() < 24 || bodyRect.height() * 0.45 < 8) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QColor ink = theme.textPrimary;
    ink.setAlpha(theme.isDark ? 22 : 18);
    painter->setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);

    const qreal cx = bodyRect.center().x();
    const qreal cy = bodyRect.center().y();
    const qreal w = qMin(bodyRect.width() * 0.45, 38.0);
    const qreal h = qMin(bodyRect.height() * 0.45, 26.0);
    const qreal x0 = cx - w * 0.5, y0 = cy - h * 0.5;
    const qreal x1 = cx + w * 0.5, y1 = cy + h * 0.5;

    // A gate with a circle at its output ends short of it
    const bool inverted = symbol.shape == ElementSymbol::Nand || symbol.shape == ElementSymbol::Nor || symbol.shape == ElementSymbol::Not;
    const qreal right = inverted ? x1 - 5 : x1;

    QPainterPath path;
    switch (symbol.shape) {
    case ElementSymbol::Or:
    case ElementSymbol::Nor:
        path.moveTo(x0, y0);
        path.quadTo(x0 + w * 0.25, cy, x0, y1);
        path.quadTo(x0 + w * 0.65, y1, right, cy);
        path.quadTo(x0 + w * 0.65, y0, x0, y0);
        break;
    case ElementSymbol::And:
    case ElementSymbol::Nand:
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x0 + (right - x0) * 0.5, y1);
        path.arcTo(QRectF(x0, y0, right - x0, h), -90, 180);
        path.lineTo(x0, y0);
        break;
    case ElementSymbol::Xor: {
        path.moveTo(x0, y0);
        path.quadTo(x0 + w * 0.22, cy, x0, y1);
        const qreal back = x0 + w * 0.16;
        path.moveTo(back, y0);
        path.quadTo(back + w * 0.22, cy, back, y1);
        path.quadTo(back + w * 0.55, y1, right, cy);
        path.quadTo(back + w * 0.55, y0, back, y0);
        break;
    }
    case ElementSymbol::Not:
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(right, cy);
        path.closeSubpath();
        break;
    case ElementSymbol::Mux:
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x1, cy + h * 0.25);
        path.lineTo(x1, cy - h * 0.25);
        path.closeSubpath();
        break;
    case ElementSymbol::Clock: {
        const qreal r = qMin(w, h) * 0.45;
        painter->drawEllipse(QPointF(cx, cy), r, r);
        painter->drawLine(QPointF(cx, cy), QPointF(cx, cy - r * 0.65));
        painter->drawLine(QPointF(cx, cy), QPointF(cx + r * 0.5, cy));
        break;
    }
    case ElementSymbol::Counter:
        path.moveTo(x0, y1);
        path.lineTo(x0 + w * 0.33, y1);
        path.lineTo(x0 + w * 0.33, cy);
        path.lineTo(x0 + w * 0.66, cy);
        path.lineTo(x0 + w * 0.66, y0);
        path.lineTo(x1, y0);
        break;
    case ElementSymbol::Register: {
        // A box with the wedge of a clock input on its left edge
        const qreal boxW = qMin(bodyRect.width() * 0.34, 26.0);
        const qreal boxH = qMin(bodyRect.height() * 0.48, 30.0);
        const QRectF box(cx - boxW * 0.5, cy - boxH * 0.5 + 3.0, boxW, boxH);
        painter->drawRoundedRect(box, 3.0, 3.0);
        const qreal clkY = box.top() + boxH * 0.62;
        const qreal clkHalfH = qMin(boxH * 0.14, 4.0);
        path.moveTo(box.left(), clkY - clkHalfH);
        path.lineTo(box.left() + qMin(boxW * 0.22, 5.0), clkY);
        path.lineTo(box.left(), clkY + clkHalfH);
        break;
    }
    case ElementSymbol::Wave:
        path.moveTo(x0, cy);
        path.cubicTo(x0 + w * 0.25, y0, x0 + w * 0.25, y0, cx, cy);
        path.cubicTo(x0 + w * 0.75, y1, x0 + w * 0.75, y1, x1, cy);
        break;
    case ElementSymbol::Filter:
        path.moveTo(x0, y0 + h * 0.2);
        path.lineTo(cx, y0 + h * 0.2);
        path.quadTo(x0 + w * 0.75, y0 + h * 0.2, x1, y1);
        break;
    case ElementSymbol::Arrow:
        path.moveTo(x0, cy);
        path.lineTo(x1, cy);
        path.moveTo(x1 - 5, cy - 4);
        path.lineTo(x1, cy);
        path.lineTo(x1 - 5, cy + 4);
        break;
    case ElementSymbol::Text:
        painter->setFont(QFont("Segoe UI", symbol.text.length() > 2 ? 10 : 15, QFont::Bold));
        painter->drawText(QRectF(x0 - 8, y0 - 4, w + 16, h + 8), Qt::AlignCenter, symbol.text);
        break;
    case ElementSymbol::None:
        break;
    }
    painter->drawPath(path);
    if (inverted) painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);

    painter->restore();
}

void NodeBase::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)
    
    QRectF rect = boundingRect();
    const auto& theme = ThemeManager::instance()->currentTheme();
    
    // Draw background using neutral theme surface
    QColor bgColor = theme.surfaceBg;
    if (m_hovered) {
        bgColor = theme.isDark ? bgColor.lighter(112) : bgColor.darker(104);
    }
    if (m_selected) {
        bgColor = theme.isDark ? bgColor.lighter(118) : bgColor.darker(106);
    }
    
    QColor borderCol = m_selected ? theme.primaryAccent : (m_hovered ? theme.borderColor.lighter(130) : theme.borderColor);
    painter->setBrush(QBrush(bgColor));
    painter->setPen(QPen(borderCol, BORDER_WIDTH));
    painter->drawRoundedRect(rect, 8, 8);
    
    // The faint symbol of the element, if the view shows them
    if (AppSettings::showElementWatermarks()) {
        if (const ElementSpec* spec = ElementSpecs::find(m_nodeType))
            drawSymbol(painter, QRectF(0, m_titleHeight, rect.width(), rect.height() - m_titleHeight), spec->symbol, theme);
    }
    
    // Draw title bar using theme surfaceVariantBg
    QRectF titleRect(1, 1, rect.width() - 2, m_titleHeight - 1);
    painter->setBrush(QBrush(theme.surfaceVariantBg));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(titleRect, 7, 7);
    painter->drawLine(QPointF(1, m_titleHeight), QPointF(rect.width() - 1, m_titleHeight));
    
    // Draw title text
    painter->setPen(QPen(theme.textPrimary, 1));
    static const QFont s_titleFont("Segoe UI", 9, QFont::Bold);
    painter->setFont(s_titleFont);
    painter->drawText(titleRect, Qt::AlignCenter, m_title);
    
    // Draw selection highlight
    if (m_selected) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(theme.primaryAccent, 2.5));
        painter->drawRoundedRect(rect.adjusted(1, 1, -1, -1), 8, 8);
    }

    // Check layer / overlay modes from parent scene
    NodeGraphicsScene* nScene = qobject_cast<NodeGraphicsScene*>(scene());
    OverlayMode overlay = nScene ? nScene->overlayMode() : OverlayMode::Normal;

    if (overlay == OverlayMode::SER) {
        if (isSerEnabled()) {
            painter->save();
            painter->setBrush(Qt::NoBrush);
            // Distinct glowing amber highlight border
            QPen serPen(QColor(255, 170, 0), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(serPen);
            painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

            // Draw SER Badge
            QString edge = serTrigger();
            QString edgeText = (edge == "falling") ? "FALL" : (edge == "both" ? "BOTH" : "RISE");
            QString badge = QString("SER:%1").arg(edgeText);
            QFont badgeFont("Arial", 7, QFont::Bold);
            painter->setFont(badgeFont);
            QFontMetrics fm(badgeFont);
            int badgeW = fm.horizontalAdvance(badge) + 8;
            int badgeH = 15;
            QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

            painter->setBrush(QBrush(QColor(255, 170, 0)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(badgeRect, 3, 3);

            painter->setPen(QPen(QColor(0, 0, 0)));
            painter->drawText(badgeRect, Qt::AlignCenter, badge);
            painter->restore();
        } else {
            // De-emphasize non-SER nodes
            painter->save();
            painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(rect, 8, 8);
            painter->restore();
        }
    } else if (overlay == OverlayMode::EventRecorderLevel1 ||
               overlay == OverlayMode::EventRecorderLevel2 ||
               overlay == OverlayMode::EventRecorderLevel3) {
        int activeOverlayLevel = (overlay == OverlayMode::EventRecorderLevel1) ? 1 :
                                 ((overlay == OverlayMode::EventRecorderLevel2) ? 2 : 3);

        if (isEventRecTrigger()) {
            int trigLvl = getProperty("target_level", 0).toInt();
            bool applies = (trigLvl == 0 || trigLvl == activeOverlayLevel);
            if (applies) {
                painter->save();
                painter->setBrush(Qt::NoBrush);
                // Prominent glowing emerald trigger highlight
                QPen trigPen(QColor(0, 230, 118), 3.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                painter->setPen(trigPen);
                painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

                // Draw Trigger Badge
                QString badge = "REC TRIG";
                QFont badgeFont("Arial", 7, QFont::Bold);
                painter->setFont(badgeFont);
                QFontMetrics fm(badgeFont);
                int badgeW = fm.horizontalAdvance(badge) + 8;
                int badgeH = 15;
                QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

                painter->setBrush(QBrush(QColor(0, 230, 118)));
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(badgeRect, 3, 3);

                painter->setPen(QPen(QColor(0, 0, 0)));
                painter->drawText(badgeRect, Qt::AlignCenter, badge);
                painter->restore();
            } else {
                painter->save();
                painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(rect, 8, 8);
                painter->restore();
            }
        } else if (isEventRecEnabledForLevel(activeOverlayLevel)) {
            painter->save();
            painter->setBrush(Qt::NoBrush);
            // Prominent glowing purple/magenta channel highlight
            QPen recPen(QColor(186, 104, 200), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(recPen);
            painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

            // Draw Recording Level Badge showing all levels this register participates in
            QList<int> lvls = eventRecLevels();
            QStringList lvlStrs;
            for (int l : lvls) lvlStrs.append(QString("L%1").arg(l));
            QString badge = QString("REC %1").arg(lvlStrs.isEmpty() ? QString("L%1").arg(activeOverlayLevel) : lvlStrs.join(","));
            QFont badgeFont("Arial", 7, QFont::Bold);
            painter->setFont(badgeFont);
            QFontMetrics fm(badgeFont);
            int badgeW = fm.horizontalAdvance(badge) + 8;
            int badgeH = 15;
            QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

            painter->setBrush(QBrush(QColor(186, 104, 200)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(badgeRect, 3, 3);

            painter->setPen(QPen(QColor(255, 255, 255)));
            painter->drawText(badgeRect, Qt::AlignCenter, badge);
            painter->restore();
        } else {
            // De-emphasize non-Event-Recorder nodes for this level
            painter->save();
            painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(rect, 8, 8);
            painter->restore();
        }
    }
}
