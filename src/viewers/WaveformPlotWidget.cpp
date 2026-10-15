#include "stdafx.h"
#include "WaveformPlotWidget.h"

#include <QtWidgets/QColorDialog>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtCore/QMimeData>
#include <QtCore/QJsonArray>

namespace LogicElements {

QJsonObject EventSignalData::toJson() const
{
    QJsonObject obj;
    obj["name"] = name;
    obj["address"] = address;
    obj["alias"] = alias;
    obj["is_digital"] = isDigital;

    QJsonArray tsArr;
    for (qint64 t : timestampsUs) {
        tsArr.append(t);
    }
    obj["timestamps_us"] = tsArr;

    QJsonArray valArr;
    for (float v : values) {
        valArr.append(static_cast<double>(v));
    }
    obj["values"] = valArr;
    return obj;
}

EventSignalData EventSignalData::fromJson(const QJsonObject& obj)
{
    EventSignalData sig;
    sig.name = obj.value("name").toString();
    sig.address = obj.value("address").toString();
    sig.alias = obj.value("alias").toString();
    sig.isDigital = obj.value("is_digital").toBool(true);

    QJsonArray tsArr = obj.value("timestamps_us").toArray();
    for (const auto& v : tsArr) {
        sig.timestampsUs.append(v.toVariant().toLongLong());
    }

    QJsonArray valArr = obj.value("values").toArray();
    for (const auto& v : valArr) {
        sig.values.append(static_cast<float>(v.toDouble()));
    }
    return sig;
}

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
        painter.setPen(QColor("#7E7E8E"));
        QString timeStr = QString("%1%2 ms").arg(relMs >= 0 ? "+" : "").arg(QString::number(relMs, 'f', 1));
        painter.drawText(QRectF(x - 35, plotRect.bottom() + 6, 70, 18), Qt::AlignCenter, timeStr);
    }

    // Trigger line marker (T=0)
    if (m_triggerTimeUs >= minTimeUs && m_triggerTimeUs <= maxTimeUs) {
        double trigX = timeToX(m_triggerTimeUs);
        painter.setPen(QPen(QColor("#FF5252"), 2, Qt::DashLine));
        painter.drawLine(QPointF(trigX, plotRect.top()), QPointF(trigX, plotRect.bottom()));

        // Trigger banner label
        painter.fillRect(QRectF(trigX - 28, plotRect.top() - 1, 56, 14), QColor("#FF5252"));
        painter.setPen(QColor("#FFFFFF"));
        painter.setFont(QFont("Segoe UI", 7, QFont::Bold));
        painter.drawText(QRectF(trigX - 28, plotRect.top() - 1, 56, 14), Qt::AlignCenter, "TRIG (T=0)");
    }

    // Divide plot into horizontal signal lanes
    int laneCount = visibleSignals.size();
    double laneHeight = plotRect.height() / laneCount;

    QString hoverText;

    for (int i = 0; i < laneCount; ++i) {
        const QString& addr = visibleSignals.at(i);
        if (!m_signals.contains(addr)) continue;
        const EventSignalData& sig = m_signals.value(addr);
        QColor traceColor = m_colors.value(addr, QColor("#00E5FF"));

        double laneTop = plotRect.top() + i * laneHeight;
        double laneBottom = laneTop + laneHeight;

        // Lane separator line
        painter.setPen(QPen(QColor("#2A2A35"), 1, Qt::SolidLine));
        painter.drawLine(QPointF(plotRect.left(), laneBottom), QPointF(plotRect.right(), laneBottom));

        // Signal name label in left margin
        painter.setPen(traceColor);
        painter.setFont(QFont("Segoe UI", 9, QFont::Bold));
        QString labelStr = sig.alias.isEmpty() ? sig.address : sig.alias;
        painter.drawText(QRectF(6, laneTop + 4, marginLeft - 12, 18), Qt::AlignLeft | Qt::AlignVCenter, labelStr);

        painter.setFont(QFont("Segoe UI", 7));
        painter.setPen(QColor("#808090"));
        painter.drawText(QRectF(6, laneTop + 22, marginLeft - 12, 14), Qt::AlignLeft | Qt::AlignVCenter, sig.address);

        if (sig.timestampsUs.isEmpty() || sig.values.isEmpty()) continue;

        if (sig.isDigital) {
            // Digital Square Wave
            double yHigh = laneTop + laneHeight * 0.22;
            double yLow = laneTop + laneHeight * 0.78;

            QPainterPath path;
            QPainterPath fillPath;

            double firstX = timeToX(sig.timestampsUs.first());
            double firstY = sig.values.first() > 0.5f ? yHigh : yLow;
            path.moveTo(firstX, firstY);
            fillPath.moveTo(firstX, yLow);
            fillPath.lineTo(firstX, firstY);

            for (int s = 1; s < sig.timestampsUs.size(); ++s) {
                double prevX = timeToX(sig.timestampsUs.at(s - 1));
                double currX = timeToX(sig.timestampsUs.at(s));
                double prevY = sig.values.at(s - 1) > 0.5f ? yHigh : yLow;
                double currY = sig.values.at(s) > 0.5f ? yHigh : yLow;

                path.lineTo(currX, prevY);
                path.lineTo(currX, currY);

                fillPath.lineTo(currX, prevY);
                fillPath.lineTo(currX, currY);
            }

            double lastX = timeToX(sig.timestampsUs.last());
            fillPath.lineTo(lastX, yLow);
            fillPath.closeSubpath();

            // Translucent fill
            QColor fillColor = traceColor;
            fillColor.setAlpha(35);
            painter.fillPath(fillPath, fillColor);

            // Outline stroke
            painter.setPen(QPen(traceColor, 2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            painter.drawPath(path);

            // Digital Level Indicators
            painter.setPen(QColor("#666675"));
            painter.setFont(QFont("Segoe UI", 7));
            painter.drawText(QRectF(marginLeft - 24, yHigh - 7, 20, 14), Qt::AlignRight, "1");
            painter.drawText(QRectF(marginLeft - 24, yLow - 7, 20, 14), Qt::AlignRight, "0");

        } else {
            // Analog Waveform Curve
            float minVal = sig.values.first();
            float maxVal = sig.values.first();
            for (float v : sig.values) {
                if (v < minVal) minVal = v;
                if (v > maxVal) maxVal = v;
            }
            if (qFuzzyCompare(minVal, maxVal)) {
                minVal -= 1.0f;
                maxVal += 1.0f;
            }
            double valSpan = maxVal - minVal;

            auto valToY = [&](float v) -> double {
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

// =============================================================================
// WaveformPlotWidget Implementation
// =============================================================================

WaveformPlotWidget::WaveformPlotWidget(int plotIndex, QWidget* parent)
    : QWidget(parent)
    , m_plotIndex(plotIndex)
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(3);

    // Header bar (Title + Close Button)
    auto* headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(4, 2, 4, 2);

    m_titleLabel = new QLabel(QString("Graph Plot %1").arg(m_plotIndex), this);
    m_titleLabel->setStyleSheet("font-weight: bold; color: #E0E0E0; font-size: 11px;");
    headerLayout->addWidget(m_titleLabel);

    headerLayout->addStretch();

    m_closeBtn = new QPushButton("X", this);
    m_closeBtn->setFixedSize(20, 20);
    m_closeBtn->setToolTip("Remove this graph display");
    m_closeBtn->setStyleSheet(
        "QPushButton { background-color: transparent; color: #888899; border: none; font-weight: bold; font-size: 11px; }"
        "QPushButton:hover { background-color: #D32F2F; color: #FFFFFF; border-radius: 2px; }"
    );
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() {
        emit removePlotRequested(this);
    });
    headerLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(headerLayout);

    // Legend container
    m_legendContainer = new QWidget(this);
    m_legendContainer->setStyleSheet("background-color: #202024; border-radius: 3px;");
    m_legendLayout = new QHBoxLayout(m_legendContainer);
    m_legendLayout->setContentsMargins(6, 3, 6, 3);
    m_legendLayout->setSpacing(8);
    mainLayout->addWidget(m_legendContainer);

    // Canvas
    m_canvas = new WaveformCanvas(this);
    connect(m_canvas, &WaveformCanvas::signalDropped, this, [this](const QString& addr) {
        addSignal(addr);
    });
    mainLayout->addWidget(m_canvas, 1);

    setStyleSheet(
        "WaveformPlotWidget { background-color: #1F1F23; border: 1px solid #33333C; border-radius: 4px; }"
    );

    updateLegend();
}

void WaveformPlotWidget::setPlotTitle(const QString& title)
{
    if (m_titleLabel) {
        m_titleLabel->setText(title);
    }
}

QString WaveformPlotWidget::plotTitle() const
{
    return m_titleLabel ? m_titleLabel->text() : QString();
}

void WaveformPlotWidget::setAvailableSignals(const QList<EventSignalData>& allSignals, qint64 triggerTimeUs)
{
    m_allSignals.clear();
    for (const auto& sig : allSignals) {
        m_allSignals.insert(sig.address, sig);
    }
    m_triggerTimeUs = triggerTimeUs;
    syncCanvas();
}

QColor WaveformPlotWidget::defaultColorForIndex(int idx) const
{
    static const QVector<QColor> palette = {
        QColor("#00E5FF"), // Cyan
        QColor("#FFEA00"), // Yellow
        QColor("#00E676"), // Emerald Green
        QColor("#FF9100"), // Orange
        QColor("#F50057"), // Magenta
        QColor("#AEEA00"), // Lime
        QColor("#D500F9"), // Purple
        QColor("#40C4FF")  // Light Blue
    };
    return palette.at(idx % palette.size());
}

void WaveformPlotWidget::addSignal(const QString& address, const QColor& color, bool visible)
{
    if (address.isEmpty() || m_activeAddresses.contains(address)) return;

    m_activeAddresses.append(address);
    m_colors[address] = color.isValid() ? color : defaultColorForIndex(m_activeAddresses.size() - 1);
    m_visibility[address] = visible;

    updateLegend();
    syncCanvas();
    emit signalAdded(address);
    emit plotStateChanged();
}

void WaveformPlotWidget::removeSignal(const QString& address)
{
    if (!m_activeAddresses.contains(address)) return;

    m_activeAddresses.removeAll(address);
    m_colors.remove(address);
    m_visibility.remove(address);

    updateLegend();
    syncCanvas();
    emit signalRemoved(address);
    emit plotStateChanged();
}

bool WaveformPlotWidget::hasSignal(const QString& address) const
{
    return m_activeAddresses.contains(address);
}

void WaveformPlotWidget::clearPlotSignals()
{
    m_activeAddresses.clear();
    m_colors.clear();
    m_visibility.clear();
    updateLegend();
    syncCanvas();
    emit plotStateChanged();
}

QColor WaveformPlotWidget::signalColor(const QString& address) const
{
    return m_colors.value(address, QColor("#00E5FF"));
}

void WaveformPlotWidget::setSignalColor(const QString& address, const QColor& color)
{
    if (m_activeAddresses.contains(address) && color.isValid()) {
        m_colors[address] = color;
        updateLegend();
        syncCanvas();
        emit plotStateChanged();
    }
}

bool WaveformPlotWidget::isSignalVisible(const QString& address) const
{
    return m_visibility.value(address, true);
}

void WaveformPlotWidget::setSignalVisible(const QString& address, bool visible)
{
    if (m_activeAddresses.contains(address)) {
        m_visibility[address] = visible;
        updateLegend();
        syncCanvas();
        emit plotStateChanged();
    }
}

void WaveformPlotWidget::syncCanvas()
{
    if (m_canvas) {
        m_canvas->setSignals(m_allSignals, m_activeAddresses, m_colors, m_visibility, m_triggerTimeUs);
    }
}

void WaveformPlotWidget::updateLegend()
{
    // Clear old legend chips
    QLayoutItem* item;
    while ((item = m_legendLayout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }

    if (m_activeAddresses.isEmpty()) {
        auto* emptyLabel = new QLabel("Legend: No signals plotted (Drag & drop signals here)", m_legendContainer);
        emptyLabel->setStyleSheet("color: #7E7E8E; font-size: 10px; font-style: italic;");
        m_legendLayout->addWidget(emptyLabel);
        m_legendLayout->addStretch();
        return;
    }

    auto* legendTitle = new QLabel("Legend:", m_legendContainer);
    legendTitle->setStyleSheet("color: #A0A0B0; font-size: 10px; font-weight: bold;");
    m_legendLayout->addWidget(legendTitle);

    for (const QString& addr : m_activeAddresses) {
        QString displayName = addr;
        if (m_allSignals.contains(addr)) {
            const auto& sig = m_allSignals.value(addr);
            displayName = sig.alias.isEmpty() ? sig.address : QString("%1 (%2)").arg(sig.alias, sig.address);
        }

        QColor col = signalColor(addr);
        bool vis = isSignalVisible(addr);

        // Chip widget
        auto* chip = new QWidget(m_legendContainer);
        chip->setStyleSheet("background-color: #2B2B32; border: 1px solid #3D3D48; border-radius: 3px;");
        auto* chipLayout = new QHBoxLayout(chip);
        chipLayout->setContentsMargins(4, 2, 4, 2);
        chipLayout->setSpacing(5);

        // Color Picker Swatch Button
        auto* colorBtn = new QPushButton(chip);
        colorBtn->setFixedSize(14, 14);
        colorBtn->setToolTip("Click to choose signal trace color");
        colorBtn->setStyleSheet(QString("background-color: %1; border: 1px solid #FFFFFF; border-radius: 2px;").arg(col.name()));
        connect(colorBtn, &QPushButton::clicked, this, [this, addr]() {
            onColorPickerClicked(addr);
        });
        chipLayout->addWidget(colorBtn);

        // Visibility Toggle Button (Eye / Hide)
        auto* visBtn = new QPushButton(vis ? "Visible" : "Hidden", chip);
        visBtn->setCheckable(true);
        visBtn->setChecked(vis);
        visBtn->setToolTip(vis ? "Click to hide signal waveform" : "Click to show signal waveform");
        visBtn->setStyleSheet(
            QString("QPushButton { font-size: 9px; padding: 1px 4px; border: none; background-color: %1; color: %2; border-radius: 2px; }")
            .arg(vis ? "#0E639C" : "#454550", vis ? "#FFFFFF" : "#AAAAAA")
        );
        connect(visBtn, &QPushButton::clicked, this, [this, addr]() {
            onToggleVisibilityClicked(addr);
        });
        chipLayout->addWidget(visBtn);

        // Signal Name
        auto* nameLabel = new QLabel(displayName, chip);
        nameLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 10px;").arg(vis ? col.name() : "#777788"));
        chipLayout->addWidget(nameLabel);

        // Remove (X) Button
        auto* removeBtn = new QPushButton("x", chip);
        removeBtn->setFixedSize(14, 14);
        removeBtn->setToolTip("Remove signal from this graph");
        removeBtn->setStyleSheet(
            "QPushButton { background-color: transparent; color: #888899; border: none; font-weight: bold; font-size: 9px; }"
            "QPushButton:hover { background-color: #D32F2F; color: #FFFFFF; border-radius: 2px; }"
        );
        connect(removeBtn, &QPushButton::clicked, this, [this, addr]() {
            removeSignal(addr);
        });
        chipLayout->addWidget(removeBtn);

        m_legendLayout->addWidget(chip);
    }

    m_legendLayout->addStretch();
}

void WaveformPlotWidget::onColorPickerClicked(const QString& address)
{
    QColor curr = signalColor(address);
    QColor picked = QColorDialog::getColor(curr, this, QString("Choose Color for %1").arg(address));
    if (picked.isValid()) {
        setSignalColor(address, picked);
    }
}

void WaveformPlotWidget::onToggleVisibilityClicked(const QString& address)
{
    setSignalVisible(address, !isSignalVisible(address));
}

QJsonObject WaveformPlotWidget::saveState() const
{
    QJsonObject obj;
    obj["title"] = plotTitle();

    QJsonArray signalsArr;
    QJsonObject colorsObj;
    QJsonObject visObj;

    for (const QString& addr : m_activeAddresses) {
        signalsArr.append(addr);
        colorsObj[addr] = signalColor(addr).name();
        visObj[addr] = isSignalVisible(addr);
    }

    obj["signals"] = signalsArr;
    obj["colors"] = colorsObj;
    obj["visibility"] = visObj;
    return obj;
}

void WaveformPlotWidget::restoreState(const QJsonObject& obj)
{
    clearPlotSignals();
    setPlotTitle(obj.value("title").toString(QString("Graph Plot %1").arg(m_plotIndex)));

    QJsonObject colorsObj = obj.value("colors").toObject();
    QJsonObject visObj = obj.value("visibility").toObject();
    QJsonArray signalsArr = obj.value("signals").toArray();

    for (const auto& v : signalsArr) {
        QString addr = v.toString();
        QColor col = colorsObj.contains(addr) ? QColor(colorsObj.value(addr).toString()) : QColor();
        bool vis = visObj.contains(addr) ? visObj.value(addr).toBool(true) : true;
        addSignal(addr, col, vis);
    }
}

} // namespace LogicElements
