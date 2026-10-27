#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include "../Common.h"
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QFont>
#include <QtGui/QFontMetrics>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtWidgets/QWidget>

static void drawElementWatermark(QPainter* painter, const QRectF& bodyRect, const QString& nodeType, const ThemeColors& theme)
{
    if (bodyRect.width() < 24 || bodyRect.height() * 0.45 < 8) return;
    
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    
    // Very faint watermark: ~7-9% opacity
    QColor wmColor = theme.textPrimary;
    wmColor.setAlpha(theme.isDark ? 22 : 18);
    QPen pen(wmColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    
    qreal cx = bodyRect.center().x();
    qreal cy = bodyRect.center().y();
    qreal maxW = qMin(bodyRect.width() * 0.45, 38.0);
    qreal maxH = qMin(bodyRect.height() * 0.45, 26.0);
    qreal x0 = cx - maxW * 0.5;
    qreal y0 = cy - maxH * 0.5;
    qreal x1 = cx + maxW * 0.5;
    qreal y1 = cy + maxH * 0.5;
    
    QString type = nodeType.trimmed().toUpper();
    
    if (type == "OR" || type == "NOR") {
        qreal right = (type == "NOR") ? x1 - 5 : x1;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.quadTo(x0 + maxW * 0.25, cy, x0, y1);
        path.quadTo(x0 + maxW * 0.65, y1, right, cy);
        path.quadTo(x0 + maxW * 0.65, y0, x0, y0);
        painter->drawPath(path);
        if (type == "NOR") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "AND" || type == "NAND") {
        qreal right = (type == "NAND") ? x1 - 5 : x1;
        qreal straightW = (right - x0) * 0.5;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x0 + straightW, y1);
        path.arcTo(QRectF(x0, y0, right - x0, maxH), -90, 180);
        path.lineTo(x0, y0);
        painter->drawPath(path);
        if (type == "NAND") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "XOR" || type == "XNOR") {
        qreal right = (type == "XNOR") ? x1 - 5 : x1;
        QPainterPath backArc;
        backArc.moveTo(x0, y0);
        backArc.quadTo(x0 + maxW * 0.22, cy, x0, y1);
        painter->drawPath(backArc);
        
        qreal offX = maxW * 0.16;
        QPainterPath body;
        body.moveTo(x0 + offX, y0);
        body.quadTo(x0 + offX + maxW * 0.22, cy, x0 + offX, y1);
        body.quadTo(x0 + offX + maxW * 0.55, y1, right, cy);
        body.quadTo(x0 + offX + maxW * 0.55, y0, x0 + offX, y0);
        painter->drawPath(body);
        if (type == "XNOR") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "NOT" || type == "BUFFER") {
        qreal right = (type == "NOT") ? x1 - 5 : x1;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(right, cy);
        path.closeSubpath();
        painter->drawPath(path);
        if (type == "NOT") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "MUX") {
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x1, cy + maxH * 0.25);
        path.lineTo(x1, cy - maxH * 0.25);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type == "DEMUX") {
        QPainterPath path;
        path.moveTo(x0, cy - maxH * 0.25);
        path.lineTo(x0, cy + maxH * 0.25);
        path.lineTo(x1, y1);
        path.lineTo(x1, y0);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type == "TON" || type == "TOF" || type == "TP" || type.contains("TIMER")) {
        qreal r = qMin(maxW, maxH) * 0.45;
        painter->drawEllipse(QPointF(cx, cy), r, r);
        painter->drawLine(QPointF(cx, cy), QPointF(cx, cy - r * 0.65));
        painter->drawLine(QPointF(cx, cy), QPointF(cx + r * 0.5, cy));
    } else if (type == "CTU" || type == "CTD" || type == "CTUD" || type.contains("COUNTER")) {
        QPainterPath path;
        path.moveTo(x0, y1);
        path.lineTo(x0 + maxW * 0.33, y1);
        path.lineTo(x0 + maxW * 0.33, cy);
        path.lineTo(x0 + maxW * 0.66, cy);
        path.lineTo(x0 + maxW * 0.66, y0);
        path.lineTo(x1, y0);
        painter->drawPath(path);
    } else if (type.contains("REGISTER") || type.contains("LATCH") || type.contains("FLIP_FLOP") || type == "DFF") {
        qreal boxW = qMin(bodyRect.width() * 0.34, 26.0);
        qreal boxH = qMin(bodyRect.height() * 0.48, 30.0);
        qreal bx0 = cx - boxW * 0.5;
        qreal by0 = cy - boxH * 0.5 + 3.0;
        QRectF box(bx0, by0, boxW, boxH);
        painter->drawRoundedRect(box, 3.0, 3.0);

        // Dynamic clock input indicator: symmetrical wedge on the flat left edge
        qreal clkY = by0 + boxH * 0.62;
        qreal clkHalfH = qMin(boxH * 0.14, 4.0);
        qreal clkDepth = qMin(boxW * 0.22, 5.0);

        QPainterPath clk;
        clk.moveTo(bx0, clkY - clkHalfH);
        clk.lineTo(bx0 + clkDepth, clkY);
        clk.lineTo(bx0, clkY + clkHalfH);
        painter->drawPath(clk);
    } else if (type == "SIN" || type == "COS" || type == "TAN" || type == "ASIN" || 
               type == "ACOS" || type == "ATAN" || type == "ATAN2" || type.contains("PHASOR") || type == "FREQ_EST") {
        QPainterPath wave;
        wave.moveTo(x0, cy);
        wave.cubicTo(x0 + maxW * 0.25, y0, x0 + maxW * 0.25, y0, cx, cy);
        wave.cubicTo(x0 + maxW * 0.75, y1, x0 + maxW * 0.75, y1, x1, cy);
        painter->drawPath(wave);
    } else if (type == "LPF" || type == "BIQUAD" || type == "FIR_FILTER") {
        QPainterPath filt;
        filt.moveTo(x0, y0 + maxH * 0.2);
        filt.lineTo(cx, y0 + maxH * 0.2);
        filt.quadTo(x0 + maxW * 0.75, y0 + maxH * 0.2, x1, y1);
        painter->drawPath(filt);
    } else if (type.contains("INPUT") || type == "PORTINPUT") {
        QPainterPath arr;
        arr.moveTo(x0, cy);
        arr.lineTo(x1, cy);
        arr.moveTo(x1 - 5, cy - 4);
        arr.lineTo(x1, cy);
        arr.lineTo(x1 - 5, cy + 4);
        painter->drawPath(arr);
    } else if (type.contains("OUTPUT") || type == "PORTOUTPUT") {
        QPainterPath arr;
        arr.moveTo(x0, cy);
        arr.lineTo(x1, cy);
        arr.moveTo(x1 - 5, cy - 4);
        arr.lineTo(x1, cy);
        arr.lineTo(x1 - 5, cy + 4);
        painter->drawPath(arr);
    } else {
        QString sym;
        if (type == "ADD" || type == "CADD") sym = "+";
        else if (type == "SUB" || type == "CSUB") sym = "−";
        else if (type == "MUL" || type == "CMUL") sym = "×";
        else if (type == "DIV" || type == "CDIV") sym = "÷";
        else if (type == "MOD") sym = "%";
        else if (type == "SQRT") sym = "√";
        else if (type == "POW") sym = "xʸ";
        else if (type == "EXP") sym = "eˣ";
        else if (type == "LOG" || type == "LOG10") sym = "log";
        else if (type == "ABS") sym = "|x|";
        else if (type == "NEG") sym = "±";
        else if (type == "CMP_EQ") sym = "==";
        else if (type == "CMP_NE") sym = "!=";
        else if (type == "CMP_GT") sym = ">";
        else if (type == "CMP_LT") sym = "<";
        else if (type == "CMP_GE") sym = "≥";
        else if (type == "CMP_LE") sym = "≤";
        else if (type == "CODEBLOCK" || type == "CODE_BLOCK" || type == "HDL_BLOCK" || type == "HDLBLOCK") sym = "{ ; }";
        else if (type == "MODULE" || type == "CUSTOM") sym = "[ IC ]";
        
        if (!sym.isEmpty()) {
            QFont symFont("Segoe UI", (sym.length() > 2) ? 10 : 15, QFont::Bold);
            painter->setFont(symFont);
            QRectF textRect(x0 - 8, y0 - 4, maxW + 16, maxH + 8);
            painter->drawText(textRect, Qt::AlignCenter, sym);
        }
    }
    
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
    
    // Draw optional faint element watermark
    if (AppSettings::showElementWatermarks()) {
        QRectF bodyRect(0, m_titleHeight, rect.width(), rect.height() - m_titleHeight);
        drawElementWatermark(painter, bodyRect, m_nodeType, theme);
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
