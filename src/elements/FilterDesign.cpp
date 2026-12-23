#include "stdafx.h"
#include "FilterDesign.h"
#include "../nodes/NodeBase.h"
#include <QtCore/QRegularExpression>
#include <cmath>
#include <algorithm>
#include <QtCore/QVector>
#include <QtCore/QString>

QVector<double> FilterDesign::fir(const QString& filterType, const QString& windowType, int taps, double cutoffHz, double cutoff2Hz, double sampleRateHz)
{
    if (sampleRateHz <= 0.0) sampleRateHz = 1000.0;
    int N = qBound(2, taps, 128);

    const QString fType = filterType.toLower();
    const QString wType = windowType.toLower();

    // Highpass and Bandstop symmetric FIR filters mathematically require an odd number of taps (Type I)
    // to avoid an inherent zero at Nyquist.
    if ((fType.contains("high") || fType.contains("stop") || fType.contains("notch")) && (N % 2 == 0)) {
        if (N < 127) N += 1;
        else N -= 1;
    }

    QVector<double> h(N, 0.0);

    if (fType.contains("moving") || fType.contains("average")) {
        double val = 1.0 / N;
        for (int i = 0; i < N; ++i) h[i] = val;
        return h;
    }

    double fc1 = qBound(0.001, cutoffHz / sampleRateHz, 0.499);
    double fc2 = qBound(0.001, cutoff2Hz / sampleRateHz, 0.499);
    if (fc2 < fc1) std::swap(fc1, fc2);

    double M = (N - 1) / 2.0;
    constexpr double PI = 3.14159265358979323846;

    auto sinc = [PI](double x) -> double {
        if (std::abs(x) < 1e-9) return 1.0;
        return std::sin(PI * x) / (PI * x);
    };

    // Lowpass prototype or combination
    for (int n = 0; n < N; ++n) {
        double nm = n - M;
        if (fType.contains("high")) {
            // Highpass = delta[n-M] - Lowpass(fc1)
            double lp = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            double delta = (std::abs(nm) < 1e-9) ? 1.0 : 0.0;
            h[n] = delta - lp;
        } else if (fType.contains("bandpass") || fType.contains("band-pass")) {
            // Bandpass = Lowpass(fc2) - Lowpass(fc1)
            double lp2 = 2.0 * fc2 * sinc(2.0 * fc2 * nm);
            double lp1 = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            h[n] = lp2 - lp1;
        } else if (fType.contains("stop") || fType.contains("notch")) {
            // Bandstop = delta[n-M] - (Lowpass(fc2) - Lowpass(fc1))
            double lp2 = 2.0 * fc2 * sinc(2.0 * fc2 * nm);
            double lp1 = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            double delta = (std::abs(nm) < 1e-9) ? 1.0 : 0.0;
            h[n] = delta - (lp2 - lp1);
        } else {
            // Default: Lowpass
            h[n] = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
        }

        // Apply Window
        double w = 1.0;
        if (wType.contains("hann")) {
            w = 0.5 - 0.5 * std::cos(2.0 * PI * n / (N - 1));
        } else if (wType.contains("blackman")) {
            w = 0.42 - 0.5 * std::cos(2.0 * PI * n / (N - 1)) + 0.08 * std::cos(4.0 * PI * n / (N - 1));
        } else if (wType.contains("rect")) {
            w = 1.0;
        } else {
            // Default: Hamming
            w = 0.54 - 0.46 * std::cos(2.0 * PI * n / (N - 1));
        }
        h[n] *= w;
    }

    // Normalization
    if (fType.contains("high")) {
        // Normalize gain at Nyquist (frequency = pi, where (-1)^n)
        double sumNyquist = 0.0;
        for (int n = 0; n < N; ++n) {
            sumNyquist += h[n] * ((n % 2 == 0) ? 1.0 : -1.0);
        }
        if (std::abs(sumNyquist) > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= sumNyquist;
        }
    } else if (fType.contains("bandpass") || fType.contains("band-pass")) {
        // Normalize peak gain at center frequency (fc1 + fc2) / 2
        double centerFreq = (fc1 + fc2) / 2.0;
        double realSum = 0.0, imagSum = 0.0;
        for (int n = 0; n < N; ++n) {
            double angle = 2.0 * PI * centerFreq * n;
            realSum += h[n] * std::cos(angle);
            imagSum -= h[n] * std::sin(angle);
        }
        double mag = std::sqrt(realSum * realSum + imagSum * imagSum);
        if (mag > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= mag;
        }
    } else {
        // Lowpass or Bandstop: Normalize DC gain (sum = 1.0)
        double sum = 0.0;
        for (double v : h) sum += v;
        if (std::abs(sum) > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= sum;
        }
    }

    return h;
}

FilterDesign::Biquad FilterDesign::biquad(const QString& type, double fc, double Q, double gainDb, double sampleRateHz)
{
    if (sampleRateHz <= 0.0) sampleRateHz = 1000.0;

    constexpr double PI = 3.14159265358979323846;
    double w0 = 2.0 * PI * (fc / sampleRateHz);
    w0 = qBound(0.001, w0, PI - 0.001);

    double alpha = std::sin(w0) / (2.0 * (Q > 0.01 ? Q : 0.01));
    double cosW0 = std::cos(w0);

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

    if (type == "Lowpass") {
        b0 = (1.0 - cosW0) / 2.0;
        b1 = 1.0 - cosW0;
        b2 = (1.0 - cosW0) / 2.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Highpass") {
        b0 = (1.0 + cosW0) / 2.0;
        b1 = -(1.0 + cosW0);
        b2 = (1.0 + cosW0) / 2.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Bandpass") {
        b0 = alpha;
        b1 = 0.0;
        b2 = -alpha;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Notch") {
        b0 = 1.0;
        b1 = -2.0 * cosW0;
        b2 = 1.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Peaking EQ") {
        double A = std::pow(10.0, gainDb / 40.0);
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cosW0;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha / A;
    }

    b0 /= a0;
    b1 /= a0;
    b2 /= a0;
    a1 /= a0;
    a2 /= a0;

    return {b0, b1, b2, a1, a2};
}

// The settings of a FIR_FILTER or BIQUAD node

int FilterDesign::firTaps(const ElementData& node)
{
    const QVariant taps = node.getProperty("taps");
    return qBound(2, taps.isValid() ? taps.toInt() : 16, 128);
}

void FilterDesign::setFirTaps(NodeBase& node, int taps)
{
    node.setProperty("taps", qBound(2, taps, 128));
}

QVector<double> FilterDesign::firCoefficients(const ElementData& node)
{
    QVector<double> result;
    for (const QString& part : node.getProperty("coefficients").toString().split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts)) {
        bool ok = false;
        const double value = part.toDouble(&ok);
        if (ok) result.append(value);
    }
    if (result.isEmpty()) result = QVector<double>(firTaps(node), 1.0 / firTaps(node)); // no coefficients: an average
    return result;
}

QString FilterDesign::text(const QVector<double>& coefficients)
{
    QStringList list;
    list.reserve(coefficients.size());
    for (double c : coefficients) list.append(QString::number(c, 'g', 6));
    return list.join(", ");
}

void FilterDesign::setFirCoefficients(NodeBase& node, const QVector<double>& coefficients)
{
    node.setProperty("coefficients", text(coefficients));
    setFirTaps(node, int(coefficients.size()));
}

void FilterDesign::designFir(NodeBase& node, double sampleRateHz)
{
    setFirCoefficients(node, fir(node.getProperty("filter_type").toString(), node.getProperty("window_type").toString(), firTaps(node),
                                 node.getProperty("cutoff_hz", 100.0).toDouble(), node.getProperty("cutoff2_hz", 200.0).toDouble(), sampleRateHz));
}

void FilterDesign::designBiquad(NodeBase& node, double sampleRateHz)
{
    const QString type = node.getProperty("filter_type").toString();
    if (type == "Custom") return;
    const Biquad c = biquad(type, node.getProperty("design_hz", 100.0).toDouble(), node.getProperty("design_q", 0.7071).toDouble(),
                            node.getProperty("design_gain_db", 0.0).toDouble(), sampleRateHz);
    node.setProperty("b0", c.b0);
    node.setProperty("b1", c.b1);
    node.setProperty("b2", c.b2);
    node.setProperty("a1", c.a1);
    node.setProperty("a2", c.a2);
}
