#include "stdafx.h"
#include "WaveformCanvas.h"

#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtCore/QMimeData>
#include <QtGui/QFontMetrics>
#include <QtGui/QPainterPath>

namespace LogicElements {

// =============================================================================
// WaveformCanvas Implementation
// =============================================================================

WaveformCanvas::WaveformCanvas(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(180);
    setMouseTracking(true);
    setAcceptDrops(true);
}

void WaveformCanvas::setSignals(const QMap<QString, EventSignalData>& signalMap,
                                const QStringList& activeAddresses,
                                const QMap<QString, QColor>& colors,
                                const QMap<QString, bool>& visibility,
                                qint64 triggerTimeUs)
{
    m_signals = signalMap;
    m_activeAddresses = activeAddresses;
    m_colors = colors;
    m_visibility = visibility;
    m_triggerTimeUs = triggerTimeUs;
    update();
}

void WaveformCanvas::setHoverCursorUs(qint64 timeUs)
{
    m_hoverTimeUs = timeUs;
    update();
}

void WaveformCanvas::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasText() || event->mimeData()->hasFormat("application/x-logicelements-signal")) {
        event->acceptProposedAction();
    }
}

void WaveformCanvas::dragMoveEvent(QDragMoveEvent* event)
{
    event->acceptProposedAction();
}

void WaveformCanvas::dropEvent(QDropEvent* event)
{
    QString signalAddr;
    if (event->mimeData()->hasFormat("application/x-logicelements-signal")) {
        signalAddr = QString::fromUtf8(event->mimeData()->data("application/x-logicelements-signal"));
    } else if (event->mimeData()->hasText()) {
        signalAddr = event->mimeData()->text();
    }

    if (!signalAddr.isEmpty()) {
        emit signalDropped(signalAddr);
        event->acceptProposedAction();
    }
}

void WaveformCanvas::mouseMoveEvent(QMouseEvent* event)
{
    m_hasHover = true;
    m_mousePos = event->pos();
    update();
}

void WaveformCanvas::leaveEvent(QEvent* event)
{
    Q_UNUSED(event);
    m_hasHover = false;
    update();
}

void WaveformCanvas::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Dark canvas background
    painter.fillRect(rect(), QColor("#18181B"));
    painter.setPen(QColor("#2E2E38"));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));

    // If no signals are placed in this plot
    if (m_activeAddresses.isEmpty()) {
        painter.setPen(QPen(QColor("#454555"), 1, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(14, 14, -14, -14), 6, 6);

        painter.setPen(QColor("#8E8E9E"));
        painter.setFont(QFont("Segoe UI", 10));
        painter.drawText(rect(), Qt::AlignCenter, "Drag signals from the left panel onto this graph to view waveform");
        return;
    }

    // Filter to visible signals
    QStringList visibleSignals;
    for (const QString& addr : m_activeAddresses) {
        if (m_visibility.value(addr, true)) {
            visibleSignals.append(addr);
        }
    }

    if (visibleSignals.isEmpty()) {
        painter.setPen(QColor("#8E8E9E"));
        painter.setFont(QFont("Segoe UI", 10));
        painter.drawText(rect(), Qt::AlignCenter, "All signals in this graph are hidden. Toggle visibility in the legend above.");
        return;
    }

    // Determine time bounds
    qint64 minTimeUs = LLONG_MAX;
    qint64 maxTimeUs = LLONG_MIN;

    for (const QString& addr : visibleSignals) {
        if (m_signals.contains(addr)) {
            const auto& sig = m_signals.value(addr);
            for (qint64 t : sig.timestampsUs) {
                if (t < minTimeUs) minTimeUs = t;
                if (t > maxTimeUs) maxTimeUs = t;
            }
        }
    }

    if (minTimeUs >= maxTimeUs) {
        minTimeUs = m_triggerTimeUs - 10000;
        maxTimeUs = m_triggerTimeUs + 30000;
    }

    double marginLeft = 85.0;
    double marginRight = 20.0;
    double marginTop = 15.0;
    double marginBottom = 30.0;
    QRectF plotRect(marginLeft, marginTop, width() - marginLeft - marginRight, height() - marginTop - marginBottom);

    if (plotRect.width() <= 10 || plotRect.height() <= 10) return;

    auto timeToX = [&](qint64 tUs) -> double {
        return plotRect.left() + (static_cast<double>(tUs - minTimeUs) / (maxTimeUs - minTimeUs)) * plotRect.width();
    };

    // Draw vertical time grid lines and labels
    int numDivs = 8;
    painter.setFont(QFont("Segoe UI", 8));
    for (int d = 0; d <= numDivs; ++d) {
        double x = plotRect.left() + (d * plotRect.width() / numDivs);
        qint64 tUs = minTimeUs + static_cast<qint64>(d * (maxTimeUs - minTimeUs) / numDivs);
        double relMs = (tUs - m_triggerTimeUs) / 1000.0;

        // Grid line
        painter.setPen(QPen(QColor("#252530"), 1, Qt::DotLine));
        painter.drawLine(QPointF(x, plotRect.top()), QPointF(x, plotRect.bottom()));

        // Time label
        painter.setPen(QColor("#777788"));
        QString timeStr = QString("%1%2 ms").arg(relMs >= 0 ? "+" : "").arg(QString::number(relMs, 'f', 1));
        painter.drawText(QRectF(x - 30, plotRect.bottom() + 4, 60, 20), Qt::AlignCenter, timeStr);
    }

    // Trigger line (t = 0 ms / m_triggerTimeUs)
    double trigX = timeToX(m_triggerTimeUs);
    if (trigX >= plotRect.left() && trigX <= plotRect.right()) {
        painter.setPen(QPen(QColor("#E53935"), 1.5, Qt::DashLine));
        painter.drawLine(QPointF(trigX, plotRect.top()), QPointF(trigX, plotRect.bottom()));

        // Trigger Marker Badge
        QRectF trigBadge(trigX - 18, plotRect.top() - 12, 36, 12);
        painter.setBrush(QColor("#E53935"));
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(trigBadge, 2, 2);

        painter.setPen(QColor("#FFFFFF"));
        painter.setFont(QFont("Segoe UI", 7, QFont::Bold));
        painter.drawText(trigBadge, Qt::AlignCenter, "TRIG");
    }

    // Allocate vertical lanes for each visible signal
    int nSignals = visibleSignals.size();
    double laneHeight = plotRect.height() / nSignals;

    QString hoverText;

    for (int i = 0; i < nSignals; ++i) {
        const QString& addr = visibleSignals.at(i);
        const EventSignalData& sig = m_signals.value(addr);
        QColor traceColor = m_colors.value(addr, QColor("#4CAF50"));

        double laneTop = plotRect.top() + i * laneHeight;
        double laneBottom = laneTop + laneHeight;

        // Horizontal lane separator line
        if (i > 0) {
            painter.setPen(QPen(QColor("#282834"), 1, Qt::DashLine));
            painter.drawLine(QPointF(plotRect.left(), laneTop), QPointF(plotRect.right(), laneTop));
        }

        // Signal Name / Address label on the left margin
        painter.setPen(traceColor);
        painter.setFont(QFont("Segoe UI", 8, QFont::Bold));
        QString labelStr = sig.alias.isEmpty() ? sig.address : sig.alias;
        painter.drawText(QRectF(8, laneTop + (laneHeight / 2.0) - 10, marginLeft - 16, 20),
                         Qt::AlignRight | Qt::AlignVCenter, labelStr);

        if (sig.timestampsUs.isEmpty() || sig.values.isEmpty()) continue;

        if (sig.isDigital) {
            // Digital Square Waveform (Step / Staircase representation)
            double yHigh = laneTop + laneHeight * 0.22;
            double yLow = laneTop + laneHeight * 0.78;

            QPainterPath path;
            QPainterPath fillPath;

            double startX = timeToX(sig.timestampsUs.first());
            double startY = (sig.values.first() > 0.5f) ? yHigh : yLow;
            path.moveTo(startX, startY);
            fillPath.moveTo(startX, yLow);
            fillPath.lineTo(startX, startY);

            for (int s = 1; s < sig.timestampsUs.size(); ++s) {
                double prevY = (sig.values.at(s - 1) > 0.5f) ? yHigh : yLow;
                double currX = timeToX(sig.timestampsUs.at(s));
                double currY = (sig.values.at(s) > 0.5f) ? yHigh : yLow;

                // Step to current timestamp at previous level, then transition vertically
                path.lineTo(currX, prevY);
                fillPath.lineTo(currX, prevY);

                if (!qFuzzyCompare(prevY, currY)) {
                    path.lineTo(currX, currY);
                    fillPath.lineTo(currX, currY);
                }
            }

            // Extend to right edge
            double endX = plotRect.right();
            double lastY = (sig.values.last() > 0.5f) ? yHigh : yLow;
            path.lineTo(endX, lastY);
            fillPath.lineTo(endX, lastY);
            fillPath.lineTo(endX, yLow);
            fillPath.closeSubpath();

            // Semi-transparent fill under digital pulse
            QColor fillColor = traceColor;
            fillColor.setAlpha(35);
            painter.setBrush(fillColor);
            painter.setPen(Qt::NoPen);
            painter.drawPath(fillPath);

            // Outline stroke
            painter.setPen(QPen(traceColor, 2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(path);

            // Digital Level Indicators
            painter.setPen(QColor("#666675"));
            painter.setFont(QFont("Segoe UI", 7));
            painter.drawText(QRectF(marginLeft - 24, yHigh - 7, 20, 14), Qt::AlignRight, "1");
            painter.drawText(QRectF(marginLeft - 24, yLow - 7, 20, 14), Qt::AlignRight, "0");

        } else {
            // Analog Waveform Curve
            double minVal = sig.values.first();
            double maxVal = sig.values.first();
            for (double v : sig.values) {
                if (v < minVal) minVal = v;
                if (v > maxVal) maxVal = v;
            }
            if (qFuzzyCompare(minVal, maxVal)) {
                minVal -= 1.0;
                maxVal += 1.0;
            }
            double valSpan = maxVal - minVal;

            auto valToY = [&](double v) -> double {
                double norm = (v - minVal) / valSpan;
                return (laneBottom - 8) - norm * (laneHeight - 16);
            };

            QPainterPath path;
            double firstX = timeToX(sig.timestampsUs.first());
            double firstY = valToY(sig.values.first());
            path.moveTo(firstX, firstY);

            for (int s = 1; s < sig.timestampsUs.size(); ++s) {
                double currX = timeToX(sig.timestampsUs.at(s));
                double currY = valToY(sig.values.at(s));
                path.lineTo(currX, currY);
            }

            painter.setPen(QPen(traceColor, 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(path);

            // Min and Max scale readouts
            painter.setPen(QColor("#777788"));
            painter.setFont(QFont("Segoe UI", 7));
            painter.drawText(QRectF(marginLeft - 44, laneTop + 2, 40, 12), Qt::AlignRight, QString::number(maxVal, 'f', 1));
            painter.drawText(QRectF(marginLeft - 44, laneBottom - 14, 40, 12), Qt::AlignRight, QString::number(minVal, 'f', 1));
        }

        // Check value under cursor for hover readout
        if (m_hasHover && m_mousePos.x() >= plotRect.left() && m_mousePos.x() <= plotRect.right()) {
            double hoverRatio = (m_mousePos.x() - plotRect.left()) / plotRect.width();
            qint64 hoverTimeUs = minTimeUs + static_cast<qint64>(hoverRatio * (maxTimeUs - minTimeUs));

            // Find closest sample
            int bestIdx = 0;
            qint64 bestDiff = LLONG_MAX;
            for (int s = 0; s < sig.timestampsUs.size(); ++s) {
                qint64 diff = qAbs(sig.timestampsUs.at(s) - hoverTimeUs);
                if (diff < bestDiff) {
                    bestDiff = diff;
                    bestIdx = s;
                }
            }

            if (bestIdx < sig.values.size()) {
                QString valStr = sig.isDigital ? (sig.values.at(bestIdx) > 0.5f ? "1 (High)" : "0 (Low)") : QString::number(sig.values.at(bestIdx), 'f', 2);
                hoverText += QString("%1: %2\n").arg(labelStr, valStr);
            }
        }
    }

    // Crosshair hover cursor line and value tooltip
    if (m_hasHover && m_mousePos.x() >= plotRect.left() && m_mousePos.x() <= plotRect.right()) {
        double cursorX = m_mousePos.x();
        painter.setPen(QPen(QColor("#FFFFFF"), 1, Qt::DashLine));
        painter.drawLine(QPointF(cursorX, plotRect.top()), QPointF(cursorX, plotRect.bottom()));

        double hoverRatio = (cursorX - plotRect.left()) / plotRect.width();
        qint64 hoverTimeUs = minTimeUs + static_cast<qint64>(hoverRatio * (maxTimeUs - minTimeUs));
        double relMs = (hoverTimeUs - m_triggerTimeUs) / 1000.0;

        QString timeHeader = QString("t = %1%2 ms\n").arg(relMs >= 0 ? "+" : "").arg(QString::number(relMs, 'f', 2));
        QString fullTooltip = timeHeader + hoverText.trimmed();

        QFontMetrics fm(painter.font());
        QStringList lines = fullTooltip.split('\n');
        int maxW = 100;
        for (const auto& l : lines) maxW = qMax(maxW, fm.horizontalAdvance(l) + 16);
        int totalH = lines.size() * 16 + 10;

        double boxX = cursorX + 10;
        if (boxX + maxW > width() - 10) boxX = cursorX - maxW - 10;
        double boxY = qBound(plotRect.top(), static_cast<double>(m_mousePos.y()), plotRect.bottom() - totalH);

        QRectF tooltipRect(boxX, boxY, maxW, totalH);
        painter.setPen(QColor("#3E3E48"));
        painter.setBrush(QColor(30, 30, 35, 230));
        painter.drawRoundedRect(tooltipRect, 4, 4);

        painter.setPen(QColor("#FFFFFF"));
        painter.setFont(QFont("Segoe UI", 8));
        painter.drawText(tooltipRect.adjusted(8, 5, -8, -5), Qt::AlignLeft | Qt::AlignTop, fullTooltip);
    }
}

} // namespace LogicElements
