#include "stdafx.h"
#include "DspPlotWidget.h"
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QMouseEvent>
#include <QtCore/QtMath>
#include <cmath>
#include <algorithm>

namespace LogicElements {

DspPlotWidget::DspPlotWidget(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void DspPlotWidget::clearPlot()
{
    m_mode = DspPlotMode::Empty;
    m_curvePoints.clear();
    m_transferPoints.clear();
    m_targetStepPoints.clear();
    m_firCoeffs.clear();
    m_infoText.clear();
    m_ocPickup = 1.0;
    m_ocTimeDial = 1.0;
    m_diffO87p = 0.30;
    m_distReach = 10.0;
    update();
}


// Note: Frequency response, step response, and transfer curve mathematical simulations
// are implemented in DspPlotWidget_Compute.cpp.


void DspPlotWidget::mouseMoveEvent(QMouseEvent* event)
{
    m_hoverPos = event->pos();
    m_hasHover = true;
    update();
    QWidget::mouseMoveEvent(event);
}

void DspPlotWidget::leaveEvent(QEvent* event)
{
    m_hasHover = false;
    update();
    QWidget::leaveEvent(event);
}

void DspPlotWidget::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRect r = rect();
    p.fillRect(r, QColor(30, 30, 30)); // Dark VS Code background

    if (m_mode == DspPlotMode::Empty) {
        p.setPen(QColor(120, 120, 120));
        p.drawText(r, Qt::AlignCenter, "No Filter Data");
        return;
    }

    // Top banner for info text
    QRect infoRect = r.adjusted(6, 4, -6, -r.height() + 20);
    p.setFont(QFont("Segoe UI", 8, QFont::Bold));
    p.setPen(QColor(220, 220, 220));
    p.drawText(infoRect, Qt::AlignLeft | Qt::AlignVCenter, m_infoText);

    // Plot body rect
    QRect plotRect = r.adjusted(28, 22, -10, -20);
    p.fillRect(plotRect, QColor(22, 22, 22));
    p.setPen(QPen(QColor(55, 55, 55), 1));
    p.drawRect(plotRect);

    if (m_mode == DspPlotMode::FirFrequencyResponse || m_mode == DspPlotMode::BiquadFrequencyResponse) {
        if (m_showStemPlot && !m_firCoeffs.isEmpty()) {
            paintStemPlot(p, plotRect);
        } else {
            paintFrequencyResponse(p, plotRect);
        }
    } else if (m_mode == DspPlotMode::TransferCurve) {
        paintTransferCurve(p, plotRect);
    } else if (m_mode == DspPlotMode::StepResponse) {
        paintStepResponse(p, plotRect);
    } else if (m_mode == DspPlotMode::OvercurrentTcc) {
        paintOvercurrentTcc(p, plotRect);
    } else if (m_mode == DspPlotMode::Diff87Restraint) {
        paintDiff87Restraint(p, plotRect);
    } else if (m_mode == DspPlotMode::Dist21Mho) {
        paintDist21Mho(p, plotRect);
    } else if (m_mode == DspPlotMode::DistanceZone) {
        paintDistanceZone(p, plotRect);
    }
}

void DspPlotWidget::paintFrequencyResponse(QPainter& p, const QRect& r)
{
    if (m_curvePoints.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));

    // Horizontal grid lines (dB)
    QVector<double> dbLines = {0.0, -20.0, -40.0, -60.0};
    double yMin = -60.0, yMax = 10.0;

    auto toY = [&](double db) -> double {
        return r.bottom() - (db - yMin) / (yMax - yMin) * r.height();
    };
    auto toX = [&](double f) -> double {
        double nyq = m_sampleRateHz / 2.0;
        return r.left() + (f / (nyq > 0 ? nyq : 500.0)) * r.width();
    };

    p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    for (double db : dbLines) {
        double py = toY(db);
        if (py >= r.top() && py <= r.bottom()) {
            p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
            p.setPen(QColor(110, 110, 110));
            p.drawText(QRect(2, (int)py - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number((int)db));
            p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
        }
    }

    // -3 dB reference line (gold dotted)
    double py3db = toY(-3.0);
    p.setPen(QPen(QColor(220, 180, 80, 120), 1, Qt::DotLine));
    p.drawLine(QPointF(r.left(), py3db), QPointF(r.right(), py3db));

    // Vertical Nyquist marker
    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(r.right() - 40, r.bottom() + 3, 40, 14), Qt::AlignRight, QString("%1k").arg((m_sampleRateHz / 2000.0), 0, 'f', 1));
    p.drawText(QRect(r.left(), r.bottom() + 3, 30, 14), Qt::AlignLeft, "0 Hz");

    // Optional Cutoff marker
    if (m_cutoffMarkerHz > 0.0) {
        double px = toX(m_cutoffMarkerHz);
        if (px >= r.left() && px <= r.right()) {
            p.setPen(QPen(QColor(230, 80, 80, 180), 1, Qt::DashLine));
            p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
        }
    }

    // Curve
    QPainterPath path;
    for (int i = 0; i < m_curvePoints.size(); ++i) {
        double px = toX(m_curvePoints[i].x());
        double py = toY(m_curvePoints[i].y());
        if (i == 0) path.moveTo(px, py);
        else path.lineTo(px, py);
    }

    p.setPen(QPen(QColor(78, 201, 176), 2)); // Cyan/Teal
    p.drawPath(path);

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double nyq = m_sampleRateHz / 2.0;
        double frac = (double)(m_hoverPos.x() - r.left()) / r.width();
        double hF = frac * nyq;
        int idx = qBound(0, (int)(frac * (m_curvePoints.size() - 1)), m_curvePoints.size() - 1);
        double hDb = m_curvePoints[idx].y();

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());

        QString tip = QString("%1 Hz: %2 dB").arg(hF, 0, 'f', 0).arg(hDb, 0, 'f', 1);
        p.setPen(QColor(255, 255, 255));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 120, 14), Qt::AlignLeft, tip);
    }
}

void DspPlotWidget::paintTransferCurve(QPainter& p, const QRect& r)
{
    if (m_transferPoints.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));

    double xMin = m_transferPoints.first().x();
    double xMax = m_transferPoints.last().x();
    double yMin = m_transferPoints.first().y();
    double yMax = m_transferPoints.first().y();

    for (const auto& pt : m_transferPoints) {
        if (pt.x() < xMin) xMin = pt.x();
        if (pt.x() > xMax) xMax = pt.x();
        if (pt.y() < yMin) yMin = pt.y();
        if (pt.y() > yMax) yMax = pt.y();
    }
    if (std::abs(xMax - xMin) < 1e-4) { xMin -= 1.0; xMax += 1.0; }
    if (std::abs(yMax - yMin) < 1e-4) { yMin -= 1.0; yMax += 1.0; }

    auto toX = [&](double x) -> double {
        return r.left() + (x - xMin) / (xMax - xMin) * r.width();
    };
    auto toY = [&](double y) -> double {
        return r.bottom() - (y - yMin) / (yMax - yMin) * r.height();
    };

    // Center crosshairs if 0 is inside range
    if (xMin < 0.0 && xMax > 0.0) {
        double px0 = toX(0.0);
        p.setPen(QPen(QColor(50, 50, 50), 1, Qt::DashLine));
        p.drawLine(QPointF(px0, r.top()), QPointF(px0, r.bottom()));
    }
    if (yMin < 0.0 && yMax > 0.0) {
        double py0 = toY(0.0);
        p.setPen(QPen(QColor(50, 50, 50), 1, Qt::DashLine));
        p.drawLine(QPointF(r.left(), py0), QPointF(r.right(), py0));
    }

    // Transfer curve
    QPainterPath path;
    for (int i = 0; i < m_transferPoints.size(); ++i) {
        double px = toX(m_transferPoints[i].x());
        double py = toY(m_transferPoints[i].y());
        if (i == 0) path.moveTo(px, py);
        else path.lineTo(px, py);
    }
    p.setPen(QPen(QColor(78, 201, 176), 2));
    p.drawPath(path);

    // Draw vertex dots for LUT points
    if (m_transferPoints.size() <= 20) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(220, 220, 170));
        for (const auto& pt : m_transferPoints) {
            double px = toX(pt.x());
            double py = toY(pt.y());
            p.drawEllipse(QPointF(px, py), 3.0, 3.0);
        }
    }

    // Min/Max labels
    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(2, r.top() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(yMax, 'g', 3));
    p.drawText(QRect(2, r.bottom() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(yMin, 'g', 3));
    p.drawText(QRect(r.left(), r.bottom() + 3, 50, 14), Qt::AlignLeft, QString::number(xMin, 'g', 3));
    p.drawText(QRect(r.right() - 50, r.bottom() + 3, 50, 14), Qt::AlignRight, QString::number(xMax, 'g', 3));
}

void DspPlotWidget::paintStepResponse(QPainter& p, const QRect& r)
{
    if (m_transferPoints.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));

    double xMin = m_transferPoints.first().x();
    double xMax = m_transferPoints.last().x();
    double yMin = 0.0;
    double yMax = 1.2;

    for (const auto& pt : m_transferPoints) {
        if (pt.y() > yMax) yMax = pt.y() * 1.1;
        if (pt.y() < yMin) yMin = pt.y() * 1.1;
    }

    auto toX = [&](double x) -> double {
        return r.left() + (x - xMin) / (xMax - xMin) * r.width();
    };
    auto toY = [&](double y) -> double {
        return r.bottom() - (y - yMin) / (yMax - yMin) * r.height();
    };

    // Target reference line
    if (!m_targetStepPoints.isEmpty()) {
        QPainterPath tgtPath;
        for (int i = 0; i < m_targetStepPoints.size(); ++i) {
            double px = toX(m_targetStepPoints[i].x());
            double py = toY(m_targetStepPoints[i].y());
            if (i == 0) tgtPath.moveTo(px, py);
            else tgtPath.lineTo(px, py);
        }
        p.setPen(QPen(QColor(220, 180, 80, 150), 1, Qt::DashLine));
        p.drawPath(tgtPath);
    }

    // Response curve
    QPainterPath respPath;
    for (int i = 0; i < m_transferPoints.size(); ++i) {
        double px = toX(m_transferPoints[i].x());
        double py = toY(m_transferPoints[i].y());
        if (i == 0) respPath.moveTo(px, py);
        else respPath.lineTo(px, py);
    }
    p.setPen(QPen(QColor(78, 201, 176), 2));
    p.drawPath(respPath);

    // Labels
    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(2, r.top() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(yMax, 'g', 3));
    p.drawText(QRect(2, r.bottom() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(yMin, 'g', 3));
    p.drawText(QRect(r.left(), r.bottom() + 3, 50, 14), Qt::AlignLeft, "0");
    p.drawText(QRect(r.right() - 50, r.bottom() + 3, 50, 14), Qt::AlignRight, QString::number(xMax, 'g', 3));
}

void DspPlotWidget::paintStemPlot(QPainter& p, const QRect& r)
{
    if (m_firCoeffs.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));
    int N = m_firCoeffs.size();

    double maxVal = 1e-4;
    for (double c : m_firCoeffs) {
        if (std::abs(c) > maxVal) maxVal = std::abs(c);
    }
    maxVal *= 1.15;

    double y0 = r.top() + r.height() / 2.0;

    // Zero baseline
    p.setPen(QPen(QColor(60, 60, 60), 1, Qt::DashLine));
    p.drawLine(QPointF(r.left(), y0), QPointF(r.right(), y0));

    // Stems
    double dx = (double)r.width() / (N > 1 ? (N - 1) : 1);
    p.setPen(QPen(QColor(78, 201, 176), 1.5));
    p.setBrush(QColor(220, 220, 170));

    for (int i = 0; i < N; ++i) {
        double px = r.left() + i * dx;
        double py = y0 - (m_firCoeffs[i] / maxVal) * (r.height() / 2.0);

        p.setPen(QPen(QColor(78, 201, 176), 1.5));
        p.drawLine(QPointF(px, y0), QPointF(px, py));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(px, py), 2.5, 2.5);
    }

    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(2, r.top() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString("+%1").arg(maxVal, 0, 'g', 2));
    p.drawText(QRect(2, r.bottom() - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString("-%1").arg(maxVal, 0, 'g', 2));
}

// Note: Protection relay visualizations (ANSI 51 Overcurrent TCC, ANSI 87 Differential Restraint,
// and ANSI 21 Distance Mho impedance characteristics) are implemented in DspPlotWidget_Protection.cpp.

} // namespace LogicElements
