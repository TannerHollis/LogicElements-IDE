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

void DspPlotWidget::setFirData(const QVector<double>& coeffs, double sampleRateHz, double cutoffMarkerHz)
{
    m_mode = DspPlotMode::FirFrequencyResponse;
    m_firCoeffs = coeffs;
    m_sampleRateHz = sampleRateHz > 0.0 ? sampleRateHz : 1000.0;
    m_cutoffMarkerHz = cutoffMarkerHz;
    computeFirResponse(coeffs, m_sampleRateHz);
    update();
}

void DspPlotWidget::setBiquadData(double b0, double b1, double b2, double a1, double a2, double sampleRateHz, double cutoffMarkerHz)
{
    m_mode = DspPlotMode::BiquadFrequencyResponse;
    m_sampleRateHz = sampleRateHz > 0.0 ? sampleRateHz : 1000.0;
    m_cutoffMarkerHz = cutoffMarkerHz;
    m_firCoeffs.clear();
    computeBiquadResponse(b0, b1, b2, a1, a2, m_sampleRateHz);
    update();
}

void DspPlotWidget::setTransferCurveData(const QVector<QPointF>& points, const QString& xLabel, const QString& yLabel)
{
    m_mode = DspPlotMode::TransferCurve;
    m_transferPoints = points;
    m_xLabel = xLabel;
    m_yLabel = yLabel;
    m_infoText = QString("LUT (%1 points)").arg(points.size());
    update();
}

void DspPlotWidget::setDeadbandData(double threshold, double center)
{
    m_mode = DspPlotMode::TransferCurve;
    m_transferPoints.clear();
    double span = (std::abs(threshold) > 1e-4) ? std::abs(threshold) * 2.5 : 2.5;
    double xMin = center - span;
    double xMax = center + span;
    int numPts = 60;
    for (int i = 0; i <= numPts; ++i) {
        double x = xMin + (xMax - xMin) * (double)i / numPts;
        double diff = x - center;
        double y = center;
        if (diff > threshold) {
            y = center + (diff - threshold);
        } else if (diff < -threshold) {
            y = center + (diff + threshold);
        }
        m_transferPoints.append(QPointF(x, y));
    }
    m_xLabel = "In";
    m_yLabel = "Out";
    m_infoText = QString("Deadband: +/- %1").arg(threshold, 0, 'g', 4);
    update();
}

void DspPlotWidget::setRateLimiterData(double risingRate, double fallingRate)
{
    m_mode = DspPlotMode::StepResponse;
    m_transferPoints.clear();
    m_targetStepPoints.clear();

    double curY = 0.0;
    int steps = 50;
    double target = 10.0;
    for (int i = 0; i <= steps; ++i) {
        if (i == 25) target = 0.0; // drop step
        m_targetStepPoints.append(QPointF(i, target));

        if (target > curY) {
            curY = qMin(target, curY + risingRate);
        } else if (target < curY) {
            curY = qMax(target, curY - fallingRate);
        }
        m_transferPoints.append(QPointF(i, curY));
    }
    m_xLabel = "Scan Cycles";
    m_yLabel = "Amplitude";
    m_infoText = QString("Rise: +%1/cyc | Fall: -%2/cyc").arg(risingRate, 0, 'g', 3).arg(fallingRate, 0, 'g', 3);
    update();
}

void DspPlotWidget::setPidStepResponse(double kp, double ki, double kd, double tsSec, double outMin, double outMax)
{
    m_mode = DspPlotMode::StepResponse;
    computePidResponse(kp, ki, kd, tsSec, outMin, outMax);
    update();
}

void DspPlotWidget::setLpfStepResponse(double alpha, double sampleRateHz)
{
    m_mode = DspPlotMode::StepResponse;
    m_transferPoints.clear();
    m_targetStepPoints.clear();

    double clampedAlpha = qBound(0.0001, alpha, 1.0);
    double sr = sampleRateHz > 0 ? sampleRateHz : 1000.0;
    double fc = (-std::log(1.0 - qBound(0.0001, clampedAlpha, 0.9999)) / (2.0 * 3.141592653589793)) * sr;
    double tauMs = (1.0 / (2.0 * 3.141592653589793 * (fc > 0.01 ? fc : 0.01))) * 1000.0;

    double y = 0.0;
    int steps = 50;
    for (int i = 0; i <= steps; ++i) {
        m_targetStepPoints.append(QPointF(i, 1.0));
        y = (1.0 - clampedAlpha) * y + clampedAlpha * 1.0;
        m_transferPoints.append(QPointF(i, y));
    }
    m_xLabel = "Samples";
    m_yLabel = "Step";
    m_infoText = QString("Cutoff: %1 Hz | tau: %2 ms").arg(fc, 0, 'f', 1).arg(tauMs, 0, 'f', 1);
    update();
}

void DspPlotWidget::setWashoutStepResponse(double alpha, double sampleRateHz)
{
    m_mode = DspPlotMode::StepResponse;
    m_transferPoints.clear();
    m_targetStepPoints.clear();

    double clampedAlpha = qBound(0.0001, alpha, 1.0);
    double sr = sampleRateHz > 0 ? sampleRateHz : 1000.0;
    double fc = (-std::log(1.0 - qBound(0.0001, clampedAlpha, 0.9999)) / (2.0 * 3.141592653589793)) * sr;
    double tauMs = (1.0 / (2.0 * 3.141592653589793 * (fc > 0.01 ? fc : 0.01))) * 1000.0;

    double y = 1.0;
    int steps = 50;
    for (int i = 0; i <= steps; ++i) {
        m_targetStepPoints.append(QPointF(i, (i == 0 ? 1.0 : 0.0)));
        if (i > 0) y *= (1.0 - clampedAlpha);
        m_transferPoints.append(QPointF(i, y));
    }
    m_xLabel = "Samples";
    m_yLabel = "Impulse";
    m_infoText = QString("HP Cutoff: %1 Hz | tau: %2 ms").arg(fc, 0, 'f', 1).arg(tauMs, 0, 'f', 1);
    update();
}

void DspPlotWidget::computeFirResponse(const QVector<double>& coeffs, double sampleRateHz)
{
    m_curvePoints.clear();
    if (coeffs.isEmpty()) return;

    constexpr double PI = 3.14159265358979323846;
    double nyquist = sampleRateHz / 2.0;
    int numBins = 120;
    int N = coeffs.size();

    double cutoff3Db = -1.0;
    double maxMag = 1e-9;

    for (int i = 0; i < numBins; ++i) {
        double f = (double)i / (numBins - 1) * nyquist;
        double w = 2.0 * PI * f / sampleRateHz;

        double r = 0.0, im = 0.0;
        for (int n = 0; n < N; ++n) {
            double angle = w * n;
            r += coeffs[n] * std::cos(angle);
            im -= coeffs[n] * std::sin(angle);
        }
        double mag = std::sqrt(r * r + im * im);
        if (mag > maxMag) maxMag = mag;

        double db = 20.0 * std::log10(std::max(mag, 1e-5));
        db = qBound(-60.0, db, 12.0);
        m_curvePoints.append(QPointF(f, db));
    }

    // Find approximate -3dB point relative to max
    double refDb = 20.0 * std::log10(std::max(maxMag, 1e-5)) - 3.0;
    for (int i = 0; i < m_curvePoints.size() - 1; ++i) {
        if ((m_curvePoints[i].y() >= refDb && m_curvePoints[i+1].y() <= refDb) ||
            (m_curvePoints[i].y() <= refDb && m_curvePoints[i+1].y() >= refDb)) {
            cutoff3Db = m_curvePoints[i].x();
            break;
        }
    }

    if (cutoff3Db > 0.0) {
        m_infoText = QString("FIR %1 Taps | -3dB: %2 Hz").arg(N).arg(cutoff3Db, 0, 'f', 1);
    } else {
        m_infoText = QString("FIR %1 Taps | Fs: %2 Hz").arg(N).arg(sampleRateHz, 0, 'f', 0);
    }
}

void DspPlotWidget::computeBiquadResponse(double b0, double b1, double b2, double a1, double a2, double sampleRateHz)
{
    m_curvePoints.clear();
    constexpr double PI = 3.14159265358979323846;
    double nyquist = sampleRateHz / 2.0;
    int numBins = 120;

    double maxMag = 1e-9;
    double cutoff3Db = -1.0;

    for (int i = 0; i < numBins; ++i) {
        double f = (double)i / (numBins - 1) * nyquist;
        double w = 2.0 * PI * f / sampleRateHz;

        double numR = b0 + b1 * std::cos(w) + b2 * std::cos(2.0 * w);
        double numI = -b1 * std::sin(w) - b2 * std::sin(2.0 * w);

        double denR = 1.0 + a1 * std::cos(w) + a2 * std::cos(2.0 * w);
        double denI = -a1 * std::sin(w) - a2 * std::sin(2.0 * w);

        double numSq = numR * numR + numI * numI;
        double denSq = denR * denR + denI * denI;

        double mag = (denSq > 1e-12) ? std::sqrt(numSq / denSq) : 1e-6;
        if (mag > maxMag) maxMag = mag;

        double db = 20.0 * std::log10(std::max(mag, 1e-5));
        db = qBound(-60.0, db, 18.0);
        m_curvePoints.append(QPointF(f, db));
    }

    double refDb = 20.0 * std::log10(std::max(maxMag, 1e-5)) - 3.0;
    for (int i = 0; i < m_curvePoints.size() - 1; ++i) {
        if ((m_curvePoints[i].y() >= refDb && m_curvePoints[i+1].y() <= refDb) ||
            (m_curvePoints[i].y() <= refDb && m_curvePoints[i+1].y() >= refDb)) {
            cutoff3Db = m_curvePoints[i].x();
            break;
        }
    }

    if (cutoff3Db > 0.0) {
        m_infoText = QString("Biquad IIR | -3dB: %1 Hz").arg(cutoff3Db, 0, 'f', 1);
    } else {
        m_infoText = QString("Biquad IIR | Fs: %1 Hz").arg(sampleRateHz, 0, 'f', 0);
    }
}

void DspPlotWidget::computePidResponse(double kp, double ki, double kd, double tsSec, double outMin, double outMax)
{
    m_transferPoints.clear();
    m_targetStepPoints.clear();

    double dt = (tsSec > 0.0001 && tsSec <= 1.0) ? tsSec : 0.01;
    double simTime = 3.0;
    int numSteps = qMin(120, (int)(simTime / dt));

    // Simulated 2nd order plant: G(s) = wn^2 / (s^2 + 2*zeta*wn*s + wn^2)
    double wn = 8.0;
    double zeta = 0.5;

    double y = 0.0;
    double y_dot = 0.0;
    double integral = 0.0;
    double prevError = 1.0;
    double target = 1.0;

    double peakY = 0.0;
    double riseTime = -1.0;
    double settlingTime = -1.0;

    for (int i = 0; i <= numSteps; ++i) {
        double t = i * dt;
        m_targetStepPoints.append(QPointF(t, target));

        double error = target - y;
        integral += error * dt;
        double derivative = (error - prevError) / dt;
        prevError = error;

        double u = kp * error + ki * integral + kd * derivative;
        u = qBound(outMin, u, outMax);

        // Plant acceleration: y_ddot = wn^2 * (u - y) - 2 * zeta * wn * y_dot
        double y_ddot = wn * wn * (u - y) - 2.0 * zeta * wn * y_dot;
        y_dot += y_ddot * dt;
        y += y_dot * dt;

        if (std::isnan(y) || std::isinf(y)) y = 0.0;
        y = qBound(-5.0, y, 5.0);

        m_transferPoints.append(QPointF(t, y));

        if (y > peakY) peakY = y;
        if (riseTime < 0.0 && y >= 0.9 * target) riseTime = t;
        if (std::abs(y - target) > 0.05 * target) settlingTime = t;
    }

    double overshootPct = (peakY > target) ? ((peakY - target) / target) * 100.0 : 0.0;
    m_xLabel = "Time (s)";
    m_yLabel = "Output";
    m_infoText = QString("OS: %1% | Tr: %2s | Ts: %3s")
                     .arg(overshootPct, 0, 'f', 1)
                     .arg(riseTime > 0 ? QString::number(riseTime, 'f', 2) : "N/A")
                     .arg(settlingTime > 0 ? QString::number(settlingTime, 'f', 2) : ">3s");
}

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

void DspPlotWidget::setOvercurrentData(double pickup, double timeDial, const QString& curveType, double a, double b, double p)
{
    m_mode = DspPlotMode::OvercurrentTcc;
    m_ocPickup = (pickup > 0.001) ? pickup : 1.0;
    m_ocTimeDial = (timeDial > 0.001) ? timeDial : 1.0;
    m_ocCurveType = curveType;

    // Standard curve parameter mappings
    if (curveType.compare("IEC Standard Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.14; m_ocB = 0.0; m_ocP = 0.02;
    } else if (curveType.compare("IEC Very Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 13.5; m_ocB = 0.0; m_ocP = 1.0;
    } else if (curveType.compare("IEC Extremely Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 80.0; m_ocB = 0.0; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Moderately Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.0515; m_ocB = 0.114; m_ocP = 0.02;
    } else if (curveType.compare("IEEE Very Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 19.61; m_ocB = 0.491; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Extremely Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 28.2; m_ocB = 0.1217; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Short-Time Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.00342; m_ocB = 0.00262; m_ocP = 0.02;
    } else if (curveType.compare("IEEE Long-Time Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 5.95; m_ocB = 0.18; m_ocP = 2.0;
    } else {
        m_ocA = (a > 0.0) ? a : 0.14;
        m_ocB = (b >= 0.0) ? b : 0.0;
        m_ocP = (p > 0.0) ? p : 0.02;
    }

    m_curvePoints.clear();
    int numPts = 100;
    double logMMin = std::log10(1.05);
    double logMMax = std::log10(30.0);
    for (int i = 0; i < numPts; ++i) {
        double logM = logMMin + (logMMax - logMMin) * (double)i / (numPts - 1);
        double M = std::pow(10.0, logM);
        double denom = std::pow(M, m_ocP) - 1.0;
        if (denom > 1e-6) {
            double t = m_ocTimeDial * ((m_ocA / denom) + m_ocB);
            t = qBound(0.001, t, 1000.0);
            m_curvePoints.append(QPointF(M, t));
        }
    }

    m_infoText = QString("51 TCC | %1 | TD: %2 | Ip: %3 A")
        .arg(m_ocCurveType)
        .arg(m_ocTimeDial, 0, 'g', 3)
        .arg(m_ocPickup, 0, 'g', 4);
    update();
}

void DspPlotWidget::setDiff87Data(double o87p, double slp1, double slp2, double irs1)
{
    m_mode = DspPlotMode::Diff87Restraint;
    m_diffO87p = qMax(0.01, o87p);
    m_diffSlp1 = qMax(0.0, slp1);
    m_diffSlp2 = qMax(0.0, slp2);
    m_diffIrs1 = qMax(0.1, irs1);

    m_infoText = QString("87 Restraint | O87P: %1 pu | SLP1: %2% | SLP2: %3% | Knee: %4 pu")
        .arg(m_diffO87p, 0, 'g', 3)
        .arg(m_diffSlp1 * 100.0, 0, 'f', 0)
        .arg(m_diffSlp2 * 100.0, 0, 'f', 0)
        .arg(m_diffIrs1, 0, 'g', 3);
    update();
}

void DspPlotWidget::setDist21Data(double reach, double lineAngleDeg, double offset, double offsetAngleDeg)
{
    m_mode = DspPlotMode::Dist21Mho;
    m_distReach = qMax(0.1, reach);
    m_distLineAngle = lineAngleDeg;
    m_distOffset = offset;
    m_distOffsetAngle = offsetAngleDeg;

    m_infoText = QString("21 Distance | Reach: %1 Ohm | Ang: %2 deg | Off: %3 Ohm")
        .arg(m_distReach, 0, 'g', 4)
        .arg(m_distLineAngle, 0, 'f', 1)
        .arg(m_distOffset, 0, 'g', 3);
    update();
}

void DspPlotWidget::paintOvercurrentTcc(QPainter& p, const QRect& r)
{
    if (m_curvePoints.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));

    double logXMin = std::log10(1.0);
    double logXMax = std::log10(30.0);
    double logYMin = -2.0; // 0.01 s
    double logYMax = 2.0;  // 100.0 s

    auto toX = [&](double M) -> double {
        double lm = std::log10(qMax(1.0, M));
        return r.left() + (lm - logXMin) / (logXMax - logXMin) * r.width();
    };
    auto toY = [&](double t) -> double {
        double lt = std::log10(qBound(0.01, t, 100.0));
        return r.bottom() - (lt - logYMin) / (logYMax - logYMin) * r.height();
    };

    // Horizontal decade grid lines
    struct TLine { double t; const char* lbl; };
    TLine tLines[] = {
        {0.01, "0.01s"},
        {0.1,  "0.1s"},
        {1.0,  "1s"},
        {10.0, "10s"},
        {100.0,"100s"}
    };

    p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    for (const auto& tl : tLines) {
        double py = toY(tl.t);
        if (py >= r.top() && py <= r.bottom()) {
            p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
            p.setPen(QColor(110, 110, 110));
            p.drawText(QRect(2, (int)py - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, tl.lbl);
            p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
        }
    }

    // Vertical grid lines
    struct MLine { double m; const char* lbl; };
    MLine mLines[] = {
        {1.0, "1x"},
        {2.0, "2x"},
        {5.0, "5x"},
        {10.0, "10x"},
        {20.0, "20x"},
        {30.0, "30x"}
    };

    for (const auto& ml : mLines) {
        double px = toX(ml.m);
        if (px >= r.left() && px <= r.right()) {
            p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
            p.setPen(QColor(110, 110, 110));
            p.drawText(QRect((int)px - 15, r.bottom() + 3, 30, 14), Qt::AlignCenter, ml.lbl);
            p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
        }
    }

    // Pickup vertical line at 1x
    double px1 = toX(1.0);
    p.setPen(QPen(QColor(230, 80, 80, 140), 1, Qt::DotLine));
    p.drawLine(QPointF(px1, r.top()), QPointF(px1, r.bottom()));

    // TCC curve
    QPainterPath path;
    bool first = true;
    for (const QPointF& pt : m_curvePoints) {
        double px = toX(pt.x());
        double py = toY(pt.y());
        if (first) {
            path.moveTo(px, py);
            first = false;
        } else {
            path.lineTo(px, py);
        }
    }

    p.setPen(QPen(QColor(245, 166, 35), 2)); // Warm amber
    p.drawPath(path);

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double fracX = (double)(m_hoverPos.x() - r.left()) / r.width();
        double logM = logXMin + fracX * (logXMax - logXMin);
        double hM = std::pow(10.0, logM);
        double denom = std::pow(hM, m_ocP) - 1.0;
        double hT = (denom > 1e-6) ? m_ocTimeDial * ((m_ocA / denom) + m_ocB) : 999.0;
        double hI = hM * m_ocPickup;

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());

        QString tip = QString("%1x (%2 A): %3 s")
            .arg(hM, 0, 'f', 1)
            .arg(hI, 0, 'f', 1)
            .arg(hT, 0, 'f', 2);
        p.setPen(QColor(255, 255, 255));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

void DspPlotWidget::paintDiff87Restraint(QPainter& p, const QRect& r)
{
    p.setFont(QFont("Segoe UI", 7));

    double irstMax = qMax(3.5, m_diffIrs1 * 2.2);
    double iopTripMax = m_diffO87p + (irstMax < m_diffIrs1 ? m_diffSlp1 * irstMax : m_diffSlp1 * m_diffIrs1 + m_diffSlp2 * (irstMax - m_diffIrs1));
    double iopMax = qMax(2.5, iopTripMax * 1.25);

    auto toX = [&](double irst) -> double {
        return r.left() + qBound(0.0, irst / irstMax, 1.0) * r.width();
    };
    auto toY = [&](double iop) -> double {
        return r.bottom() - qBound(0.0, iop / iopMax, 1.0) * r.height();
    };

    // Draw Grid lines
    p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    for (int step = 1; step <= 4; ++step) {
        double irstVal = irstMax * step / 4.0;
        double px = toX(irstVal);
        p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
        p.setPen(QColor(110, 110, 110));
        p.drawText(QRect((int)px - 15, r.bottom() + 3, 30, 14), Qt::AlignCenter, QString::number(irstVal, 'f', 1));
        p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));

        double iopVal = iopMax * step / 4.0;
        double py = toY(iopVal);
        p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
        p.setPen(QColor(110, 110, 110));
        p.drawText(QRect(2, (int)py - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(iopVal, 'f', 1));
        p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    }

    // Characteristic inflection points
    double px0 = toX(0.0);
    double py0 = toY(m_diffO87p);
    double kneeIop = m_diffO87p + m_diffSlp1 * m_diffIrs1;
    double pxKnee = toX(m_diffIrs1);
    double pyKnee = toY(kneeIop);
    double pxEnd = toX(irstMax);
    double pyEnd = toY(iopTripMax);

    // Fill Trip Region (above boundary)
    QPolygonF tripPoly;
    tripPoly << QPointF(r.left(), r.top())
             << QPointF(r.right(), r.top())
             << QPointF(pxEnd, pyEnd)
             << QPointF(pxKnee, pyKnee)
             << QPointF(px0, py0)
             << QPointF(r.left(), py0);
    p.setBrush(QColor(230, 80, 80, 35)); // Soft red
    p.setPen(Qt::NoPen);
    p.drawPolygon(tripPoly);

    // Fill Restraint Region (below boundary)
    QPolygonF restPoly;
    restPoly << QPointF(px0, py0)
             << QPointF(pxKnee, pyKnee)
             << QPointF(pxEnd, pyEnd)
             << QPointF(r.right(), r.bottom())
             << QPointF(r.left(), r.bottom());
    p.setBrush(QColor(40, 160, 220, 20)); // Soft cyan
    p.drawPolygon(restPoly);

    // Draw Knee Point vertical dashed line
    p.setPen(QPen(QColor(180, 180, 80, 120), 1, Qt::DashLine));
    p.drawLine(QPointF(pxKnee, r.bottom()), QPointF(pxKnee, pyKnee));

    // Draw Characteristic Line
    p.setPen(QPen(QColor(230, 80, 80), 2));
    p.drawLine(QPointF(px0, py0), QPointF(pxKnee, pyKnee));
    p.drawLine(QPointF(pxKnee, pyKnee), QPointF(pxEnd, pyEnd));

    // Draw Knee Point Dot
    p.setBrush(QColor(255, 215, 0));
    p.setPen(QPen(QColor(40, 40, 40), 1));
    p.drawEllipse(QPointF(pxKnee, pyKnee), 3.5, 3.5);

    // Labels
    p.setPen(QColor(230, 80, 80, 200));
    p.drawText(QRect(r.left() + 8, r.top() + 6, 80, 14), Qt::AlignLeft, "TRIP ZONE");

    p.setPen(QColor(100, 200, 220, 180));
    p.drawText(QRect(r.right() - 95, r.bottom() - 16, 90, 14), Qt::AlignRight, "BLOCK ZONE");

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double hIrst = (double)(m_hoverPos.x() - r.left()) / r.width() * irstMax;
        double hIop = (double)(r.bottom() - m_hoverPos.y()) / r.height() * iopMax;
        double thresh = m_diffO87p + (hIrst < m_diffIrs1 ? m_diffSlp1 * hIrst : m_diffSlp1 * m_diffIrs1 + m_diffSlp2 * (hIrst - m_diffIrs1));
        bool trip = (hIop >= thresh);

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());
        p.drawLine(r.left(), m_hoverPos.y(), r.right(), m_hoverPos.y());

        QString tip = QString("Irst: %1 | Iop: %2 -> %3")
            .arg(hIrst, 0, 'f', 2)
            .arg(hIop, 0, 'f', 2)
            .arg(trip ? "TRIP" : "BLOCK");
        p.setPen(trip ? QColor(255, 100, 100) : QColor(100, 220, 150));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

void DspPlotWidget::paintDist21Mho(QPainter& p, const QRect& r)
{
    p.setFont(QFont("Segoe UI", 7));

    constexpr double DEG2RAD = 3.14159265358979323846 / 180.0;
    double thetaLine = m_distLineAngle * DEG2RAD;
    double zReachR = m_distReach * std::cos(thetaLine);
    double zReachX = m_distReach * std::sin(thetaLine);

    double thetaOff = m_distOffsetAngle * DEG2RAD;
    double zOffR = -m_distOffset * std::cos(thetaOff);
    double zOffX = -m_distOffset * std::sin(thetaOff);

    // Center and radius of Mho circle
    double cR = (zReachR + zOffR) / 2.0;
    double cX = (zReachX + zOffX) / 2.0;
    double rad = std::sqrt((zReachR - zOffR) * (zReachR - zOffR) + (zReachX - zOffX) * (zReachX - zOffX)) / 2.0;
    if (rad < 0.01) rad = 1.0;

    // View span centered around origin and circle
    double span = qMax(rad * 1.4, m_distReach * 0.7);
    double scale = qMin(r.width(), r.height()) / (2.0 * span * 1.15);

    // Origin (0,0) in pixel coords
    double px0 = r.center().x() - cR * 0.4 * scale;
    double py0 = r.center().y() + cX * 0.4 * scale;

    auto toScreen = [&](double R, double X) -> QPointF {
        return QPointF(px0 + R * scale, py0 - X * scale);
    };

    // Draw R and X axes
    p.setPen(QPen(QColor(60, 60, 60), 1, Qt::DashLine));
    p.drawLine(QPointF(r.left(), py0), QPointF(r.right(), py0)); // R axis
    p.drawLine(QPointF(px0, r.top()), QPointF(px0, r.bottom())); // X axis

    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(r.right() - 25, (int)py0 - 14, 22, 12), Qt::AlignRight, "+R");
    p.drawText(QRect((int)px0 + 3, r.top() + 2, 25, 12), Qt::AlignLeft, "+jX");

    // Line Impedance Vector (origin to Reach)
    QPointF pReach = toScreen(zReachR, zReachX);
    QPointF pOff = toScreen(zOffR, zOffX);
    QPointF pCenter = toScreen(cR, cX);
    double pixelRad = rad * scale;

    p.setPen(QPen(QColor(245, 166, 35, 180), 1.5, Qt::DashLine));
    p.drawLine(QPointF(px0, py0), pReach);

    // Mho Circle
    p.setBrush(QColor(78, 201, 176, 40)); // Translucent teal
    p.setPen(QPen(QColor(78, 201, 176), 2));
    p.drawEllipse(pCenter, pixelRad, pixelRad);

    // Dots at Origin, Reach, and Offset
    p.setBrush(QColor(245, 166, 35));
    p.setPen(Qt::NoPen);
    p.drawEllipse(pReach, 3.0, 3.0); // Reach tip

    p.setBrush(QColor(220, 220, 220));
    p.drawEllipse(QPointF(px0, py0), 2.5, 2.5); // Origin

    if (std::abs(m_distOffset) > 0.01) {
        p.setBrush(QColor(230, 80, 80));
        p.drawEllipse(pOff, 3.0, 3.0); // Offset tip
    }

    // Zone label
    p.setPen(QColor(78, 201, 176));
    p.drawText(QRect((int)pCenter.x() - 35, (int)pCenter.y() - 6, 70, 14), Qt::AlignCenter, "Zone 1");

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double hR = (m_hoverPos.x() - px0) / scale;
        double hX = (py0 - m_hoverPos.y()) / scale;
        double distFromCenter = std::sqrt((hR - cR) * (hR - cR) + (hX - cX) * (hX - cX));
        bool inside = (distFromCenter <= rad);

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());
        p.drawLine(r.left(), m_hoverPos.y(), r.right(), m_hoverPos.y());

        QString tip = QString("R:%1 X:%2 Ohm -> %3")
            .arg(hR, 0, 'f', 1)
            .arg(hX, 0, 'f', 1)
            .arg(inside ? "ZONE 1 TRIP" : "BLOCK");
        p.setPen(inside ? QColor(255, 100, 100) : QColor(100, 220, 150));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

} // namespace LogicElements
