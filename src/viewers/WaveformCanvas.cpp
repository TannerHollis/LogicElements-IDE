#include "stdafx.h"
#include "WaveformCanvas.h"
#include "../styles/ThemeColors.h"

#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtCore/QMimeData>
#include <QtGui/QFontMetrics>
#include <QtGui/QPainterPath>
#include <algorithm>
#include <climits>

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

// =============================================================================
// Painting
// =============================================================================

namespace {

constexpr double kLeft = 85.0; // room for the names of the signals
constexpr double kRight = 20.0;
constexpr double kTop = 15.0;
constexpr double kBottom = 30.0; // room for the times

QFont plotFont(int size, bool bold = false) { return QFont("Segoe UI", size, bold ? QFont::Bold : -1); }

QString signedMs(double ms, int decimals) { return QString("%1%2 ms").arg(ms >= 0 ? "+" : "", QString::number(ms, 'f', decimals)); }

QString nameOf(const EventSignalData& signal) { return signal.alias.isEmpty() ? signal.address : signal.alias; }

/// What the signal was at this time, as text: the closest sample.
QString valueAt(const EventSignalData& signal, qint64 timeUs)
{
    int best = 0;
    qint64 bestDistance = LLONG_MAX;
    for (int s = 0; s < signal.timestampsUs.size(); ++s) {
        const qint64 distance = qAbs(signal.timestampsUs.at(s) - timeUs);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = s;
        }
    }
    if (best >= signal.values.size()) return QString();
    const double value = signal.values.at(best);
    if (signal.isDigital) return value > 0.5 ? "1 (High)" : "0 (Low)";
    return QString::number(value, 'f', 2);
}

} // namespace

double WaveformCanvas::Frame::toX(qint64 timeUs) const
{
    return area.left() + (static_cast<double>(timeUs - minUs) / (maxUs - minUs)) * area.width();
}

qint64 WaveformCanvas::Frame::toTime(double x) const
{
    return minUs + static_cast<qint64>((x - area.left()) / area.width() * (maxUs - minUs));
}

void WaveformCanvas::paintEvent(QPaintEvent*)
{
    const PlotColors colors = ThemeColors::plot();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), colors.background);
    painter.setPen(colors.frame);
    painter.drawRect(rect().adjusted(0, 0, -1, -1));

    if (m_activeAddresses.isEmpty()) {
        painter.setPen(QPen(colors.frame.lighter(125), 1, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(14, 14, -14, -14), 6, 6);
        drawMessage(painter, "Drag signals from the left panel onto this graph to view waveform");
        return;
    }
    const QStringList shown = visibleAddresses();
    if (shown.isEmpty()) {
        drawMessage(painter, "All signals in this graph are hidden. Toggle visibility in the legend above.");
        return;
    }
    const Frame frame = frameFor(shown);
    if (frame.area.width() <= 10 || frame.area.height() <= 10) return;

    drawTimeGrid(painter, frame);
    drawTrigger(painter, frame);

    // One lane for each signal, from top to bottom
    const double laneHeight = frame.area.height() / shown.size();
    for (int i = 0; i < shown.size(); ++i) {
        const QRectF lane(frame.area.left(), frame.area.top() + i * laneHeight, frame.area.width(), laneHeight);
        if (i > 0) {
            painter.setPen(QPen(colors.grid, 1, Qt::DashLine));
            painter.drawLine(lane.topLeft(), lane.topRight());
        }
        drawSignal(painter, frame, lane, shown.at(i));
    }

    if (m_hasHover && m_mousePos.x() >= frame.area.left() && m_mousePos.x() <= frame.area.right()) {
        drawCursor(painter, frame, shown);
    }
}

QStringList WaveformCanvas::visibleAddresses() const
{
    QStringList shown;
    for (const QString& address : m_activeAddresses) if (m_visibility.value(address, true)) shown.append(address);
    return shown;
}

/// The part of the canvas for the curves, and the time from its left to its right side.
WaveformCanvas::Frame WaveformCanvas::frameFor(const QStringList& addresses) const
{
    Frame frame;
    frame.area = QRectF(kLeft, kTop, width() - kLeft - kRight, height() - kTop - kBottom);
    frame.minUs = LLONG_MAX;
    frame.maxUs = LLONG_MIN;
    for (const QString& address : addresses) {
        for (const qint64 t : m_signals.value(address).timestampsUs) {
            frame.minUs = qMin(frame.minUs, t);
            frame.maxUs = qMax(frame.maxUs, t);
        }
    }
    if (frame.minUs >= frame.maxUs) {
        frame.minUs = m_triggerTimeUs - 10000;
        frame.maxUs = m_triggerTimeUs + 30000;
    }
    return frame;
}

void WaveformCanvas::drawMessage(QPainter& painter, const QString& text) const
{
    painter.setPen(ThemeColors::plot().label);
    painter.setFont(plotFont(10));
    painter.drawText(rect(), Qt::AlignCenter, text);
}

void WaveformCanvas::drawTimeGrid(QPainter& painter, const Frame& frame) const
{
    constexpr int kDivisions = 8;
    const PlotColors colors = ThemeColors::plot();
    painter.setFont(plotFont(8));
    for (int d = 0; d <= kDivisions; ++d) {
        const double x = frame.area.left() + d * frame.area.width() / kDivisions;
        const qint64 timeUs = frame.minUs + static_cast<qint64>(d * (frame.maxUs - frame.minUs) / kDivisions);
        painter.setPen(QPen(colors.grid, 1, Qt::DotLine));
        painter.drawLine(QPointF(x, frame.area.top()), QPointF(x, frame.area.bottom()));
        painter.setPen(colors.label);
        painter.drawText(QRectF(x - 30, frame.area.bottom() + 4, 60, 20), Qt::AlignCenter, signedMs((timeUs - m_triggerTimeUs) / 1000.0, 1));
    }
}

void WaveformCanvas::drawTrigger(QPainter& painter, const Frame& frame) const
{
    const double x = frame.toX(m_triggerTimeUs);
    if (x < frame.area.left() || x > frame.area.right()) return;

    const QColor color = ThemeColors::fill(Tone::Error);
    painter.setPen(QPen(color, 1.5, Qt::DashLine));
    painter.drawLine(QPointF(x, frame.area.top()), QPointF(x, frame.area.bottom()));

    const QRectF badge(x - 18, frame.area.top() - 12, 36, 12);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(badge, 2, 2);
    painter.setPen(ThemeColors::inkOn(color));
    painter.setFont(plotFont(7, true));
    painter.drawText(badge, Qt::AlignCenter, "TRIG");
}

void WaveformCanvas::drawSignal(QPainter& painter, const Frame& frame, const QRectF& lane, const QString& address) const
{
    const EventSignalData signal = m_signals.value(address);
    const QColor color = m_colors.value(address, PlotColors::trace(0));

    painter.setPen(color);
    painter.setFont(plotFont(8, true));
    painter.drawText(QRectF(8, lane.center().y() - 10, kLeft - 16, 20), Qt::AlignRight | Qt::AlignVCenter, nameOf(signal));

    if (signal.timestampsUs.isEmpty() || signal.values.isEmpty()) return;
    if (signal.isDigital) drawDigital(painter, frame, lane, signal, color);
    else drawAnalog(painter, frame, lane, signal, color);
}

/// Steps between two levels, filled below, and held up to the right side.
void WaveformCanvas::drawDigital(QPainter& painter, const Frame& frame, const QRectF& lane, const EventSignalData& signal, const QColor& color) const
{
    const double high = lane.top() + lane.height() * 0.22;
    const double low = lane.top() + lane.height() * 0.78;
    const auto levelOf = [&](int sample) { return signal.values.at(sample) > 0.5 ? high : low; };

    QPainterPath line(QPointF(frame.toX(signal.timestampsUs.first()), levelOf(0)));
    for (int s = 1; s < signal.timestampsUs.size(); ++s) {
        const double x = frame.toX(signal.timestampsUs.at(s));
        line.lineTo(x, levelOf(s - 1));
        if (levelOf(s) != levelOf(s - 1)) line.lineTo(x, levelOf(s));
    }
    line.lineTo(frame.area.right(), levelOf(signal.values.size() - 1));

    QPainterPath below = line;
    below.lineTo(frame.area.right(), low);
    below.lineTo(frame.toX(signal.timestampsUs.first()), low);
    below.closeSubpath();

    painter.setBrush(faded(color, 35));
    painter.setPen(Qt::NoPen);
    painter.drawPath(below);
    painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(line);

    painter.setPen(ThemeColors::plot().label);
    painter.setFont(plotFont(7));
    painter.drawText(QRectF(kLeft - 24, high - 7, 20, 14), Qt::AlignRight, "1");
    painter.drawText(QRectF(kLeft - 24, low - 7, 20, 14), Qt::AlignRight, "0");
}

/// A curve that fills its lane, with its lowest and its highest value next to it.
void WaveformCanvas::drawAnalog(QPainter& painter, const Frame& frame, const QRectF& lane, const EventSignalData& signal, const QColor& color) const
{
    const auto [lowest, highest] = std::minmax_element(signal.values.cbegin(), signal.values.cend());
    double minValue = *lowest, maxValue = *highest;
    if (qFuzzyCompare(minValue, maxValue)) {
        minValue -= 1.0;
        maxValue += 1.0;
    }
    const auto toY = [&](double value) { return (lane.bottom() - 8) - (value - minValue) / (maxValue - minValue) * (lane.height() - 16); };

    QPainterPath line(QPointF(frame.toX(signal.timestampsUs.first()), toY(signal.values.first())));
    for (int s = 1; s < signal.timestampsUs.size(); ++s) line.lineTo(frame.toX(signal.timestampsUs.at(s)), toY(signal.values.at(s)));
    painter.setPen(QPen(color, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(line);

    painter.setPen(ThemeColors::plot().label);
    painter.setFont(plotFont(7));
    painter.drawText(QRectF(kLeft - 44, lane.top() + 2, 40, 12), Qt::AlignRight, QString::number(maxValue, 'f', 1));
    painter.drawText(QRectF(kLeft - 44, lane.bottom() - 14, 40, 12), Qt::AlignRight, QString::number(minValue, 'f', 1));
}

/// A line at the mouse, and a box with the time and the values there.
void WaveformCanvas::drawCursor(QPainter& painter, const Frame& frame, const QStringList& addresses) const
{
    const PlotColors colors = ThemeColors::plot();
    const double x = m_mousePos.x();
    painter.setPen(QPen(colors.crosshair, 1, Qt::DashLine));
    painter.drawLine(QPointF(x, frame.area.top()), QPointF(x, frame.area.bottom()));

    const qint64 timeUs = frame.toTime(x);
    QStringList lines = {"t = " + signedMs((timeUs - m_triggerTimeUs) / 1000.0, 2)};
    for (const QString& address : addresses) {
        const EventSignalData signal = m_signals.value(address);
        const QString value = valueAt(signal, timeUs);
        if (!value.isEmpty()) lines << QString("%1: %2").arg(nameOf(signal), value);
    }

    painter.setFont(plotFont(8));
    const QFontMetrics metrics = painter.fontMetrics();
    int boxWidth = 100;
    for (const QString& line : lines) boxWidth = qMax(boxWidth, metrics.horizontalAdvance(line) + 16);
    const int boxHeight = lines.size() * 16 + 10;
    const double boxX = x + 10 + boxWidth > width() - 10 ? x - boxWidth - 10 : x + 10;
    const double boxY = qMax(frame.area.top(), qMin(double(m_mousePos.y()), frame.area.bottom() - boxHeight));
    const QRectF box(boxX, boxY, boxWidth, boxHeight);
    painter.setPen(colors.frame);
    painter.setBrush(faded(colors.surround, 230));
    painter.drawRoundedRect(box, 4, 4);
    painter.setPen(colors.ink);
    painter.drawText(box.adjusted(8, 5, -8, -5), Qt::AlignLeft | Qt::AlignTop, lines.join('\n'));
}

} // namespace LogicElements
