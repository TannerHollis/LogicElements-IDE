#include "stdafx.h"
#include "DspPlotWidget.h"
#include <QtCore/QtMath>
#include <cmath>
#include <algorithm>

namespace LogicElements {

// =============================================================================
// DSP Plot Mathematical Signal Response & Simulation Computations
// =============================================================================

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

} // namespace LogicElements
