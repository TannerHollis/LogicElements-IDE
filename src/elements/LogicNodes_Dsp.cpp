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
#include <cmath>

// =============================================================================
// Digital Signal Processing (DSP) & Filters
// =============================================================================

LpfNode::LpfNode(QGraphicsItem* parent)
    : NodeBase("LPF", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Low-Pass Filter");
    setProperty("alpha", 0.2);
    setBackgroundColor(QColor(0, 150, 136));
}

double LpfNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.2;
}

void LpfNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

BiquadNode::BiquadNode(QGraphicsItem* parent)
    : NodeBase("BIQUAD", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Biquad IIR Filter");
    setProperty("b0", 0.25);
    setProperty("b1", 0.5);
    setProperty("b2", 0.25);
    setProperty("a1", 0.0);
    setProperty("a2", 0.0);
    setProperty("filter_type", "Lowpass");
    setBackgroundColor(QColor(0, 150, 136));
}

double BiquadNode::b0() const
{
    QVariant v = getProperty("b0");
    return v.isValid() ? v.toDouble() : 0.25;
}

void BiquadNode::setB0(double v)
{
    setProperty("b0", v);
}

double BiquadNode::b1() const
{
    QVariant v = getProperty("b1");
    return v.isValid() ? v.toDouble() : 0.5;
}

void BiquadNode::setB1(double v)
{
    setProperty("b1", v);
}

double BiquadNode::b2() const
{
    QVariant v = getProperty("b2");
    return v.isValid() ? v.toDouble() : 0.25;
}

void BiquadNode::setB2(double v)
{
    setProperty("b2", v);
}

double BiquadNode::a1() const
{
    QVariant v = getProperty("a1");
    return v.isValid() ? v.toDouble() : 0.0;
}

void BiquadNode::setA1(double v)
{
    setProperty("a1", v);
}

double BiquadNode::a2() const
{
    QVariant v = getProperty("a2");
    return v.isValid() ? v.toDouble() : 0.0;
}

void BiquadNode::setA2(double v)
{
    setProperty("a2", v);
}

QString BiquadNode::filterType() const
{
    return getProperty("filter_type").toString();
}

void BiquadNode::setFilterType(const QString& type)
{
    setProperty("filter_type", type);
}

// -----------------------------------------------------------------------------
// FirFilterNode
// -----------------------------------------------------------------------------

FirFilterNode::FirFilterNode(QGraphicsItem* parent)
    : NodeBase("FIR_FILTER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("FIR Filter");
    setProperty("taps", 16);
    setProperty("filter_type", "Lowpass");
    setProperty("cutoff_hz", 100.0);
    setProperty("cutoff2_hz", 200.0);
    setProperty("window_type", "Hamming");
    setBackgroundColor(QColor(0, 150, 136));
    designFilter(1000.0);
}

int FirFilterNode::taps() const
{
    QVariant v = getProperty("taps");
    int val = v.isValid() ? v.toInt() : 16;
    return qBound(2, val, 128);
}

void FirFilterNode::setTaps(int count)
{
    setProperty("taps", qBound(2, count, 128));
}

QString FirFilterNode::coefficients() const
{
    return getProperty("coefficients").toString();
}

void FirFilterNode::setCoefficients(const QString& coeffs)
{
    setProperty("coefficients", coeffs);
}

QVector<double> FirFilterNode::parsedCoefficients() const
{
    QVector<double> result;
    QString s = coefficients();
    const QStringList parts = s.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
    for (const QString& p : parts) {
        bool ok = false;
        double val = p.toDouble(&ok);
        if (ok) result.append(val);
    }
    if (result.isEmpty()) {
        int n = taps();
        result.resize(n);
        double uniform = 1.0 / n;
        for (int i = 0; i < n; ++i) result[i] = uniform;
    }
    return result;
}

void FirFilterNode::setParsedCoefficients(const QVector<double>& coeffs)
{
    QStringList strList;
    strList.reserve(coeffs.size());
    for (double c : coeffs) {
        strList.append(QString::number(c, 'g', 6));
    }
    setCoefficients(strList.join(", "));
    setTaps(coeffs.size());
}

QString FirFilterNode::filterType() const
{
    return getProperty("filter_type").toString();
}

void FirFilterNode::setFilterType(const QString& type)
{
    setProperty("filter_type", type);
}

double FirFilterNode::cutoffHz() const
{
    QVariant v = getProperty("cutoff_hz");
    return v.isValid() ? v.toDouble() : 100.0;
}

void FirFilterNode::setCutoffHz(double hz)
{
    setProperty("cutoff_hz", hz);
}

double FirFilterNode::cutoff2Hz() const
{
    QVariant v = getProperty("cutoff2_hz");
    return v.isValid() ? v.toDouble() : 200.0;
}

void FirFilterNode::setCutoff2Hz(double hz)
{
    setProperty("cutoff2_hz", hz);
}

QString FirFilterNode::windowType() const
{
    return getProperty("window_type").toString();
}

void FirFilterNode::setWindowType(const QString& win)
{
    setProperty("window_type", win);
}

// Note: FirFilterNode::designFilter(double sampleRateHz) is implemented in FirFilter_Design.cpp.

MovingAvgNode::MovingAvgNode(QGraphicsItem* parent)
    : NodeBase("MOVING_AVG", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Moving Average");
    setProperty("window_size", 8);
    setBackgroundColor(QColor(0, 150, 136));
}

int MovingAvgNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 8;
}

void MovingAvgNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

RateLimiterNode::RateLimiterNode(QGraphicsItem* parent)
    : NodeBase("RATE_LIMITER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Rate Limiter");
    setProperty("rising_rate", 10.0);
    setProperty("falling_rate", 10.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double RateLimiterNode::risingRate() const
{
    QVariant v = getProperty("rising_rate");
    return v.isValid() ? v.toDouble() : 10.0;
}

void RateLimiterNode::setRisingRate(double r)
{
    setProperty("rising_rate", r);
}

double RateLimiterNode::fallingRate() const
{
    QVariant v = getProperty("falling_rate");
    return v.isValid() ? v.toDouble() : 10.0;
}

void RateLimiterNode::setFallingRate(double r)
{
    setProperty("falling_rate", r);
}

DeadbandNode::DeadbandNode(QGraphicsItem* parent)
    : NodeBase("DEADBAND", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Deadband");
    setProperty("threshold", 1.0);
    setProperty("center", 0.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double DeadbandNode::threshold() const
{
    QVariant v = getProperty("threshold");
    return v.isValid() ? v.toDouble() : 1.0;
}

void DeadbandNode::setThreshold(double t)
{
    setProperty("threshold", t);
}

double DeadbandNode::center() const
{
    QVariant v = getProperty("center");
    return v.isValid() ? v.toDouble() : 0.0;
}

void DeadbandNode::setCenter(double c)
{
    setProperty("center", c);
}

WashoutNode::WashoutNode(QGraphicsItem* parent)
    : NodeBase("WASHOUT", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Washout Filter");
    setProperty("alpha", 0.95);
    setBackgroundColor(QColor(0, 150, 136));
}

double WashoutNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.95;
}

void WashoutNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

PeakDetectorNode::PeakDetectorNode(QGraphicsItem* parent)
    : NodeBase("PEAK_DETECTOR", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Peak Detector");
    setProperty("decay_rate", 0.995);
    setBackgroundColor(QColor(0, 150, 136));
}

double PeakDetectorNode::decayRate() const
{
    QVariant v = getProperty("decay_rate");
    return v.isValid() ? v.toDouble() : 0.995;
}

void PeakDetectorNode::setDecayRate(double d)
{
    setProperty("decay_rate", d);
}

RmsNode::RmsNode(QGraphicsItem* parent)
    : NodeBase("RMS", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("True RMS Meter");
    setProperty("window_size", 16);
    setBackgroundColor(QColor(0, 150, 136));
}

int RmsNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 16;
}

void RmsNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

// =============================================================================
// Advanced DSP & Filtering
// =============================================================================

MedianFilterNode::MedianFilterNode(QGraphicsItem* parent)
    : NodeBase("MEDIAN_FILTER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Median Filter");
    setProperty("window_size", 5);
    setBackgroundColor(QColor(0, 150, 136));
}

int MedianFilterNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 5;
}

void MedianFilterNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

DerivativeNode::DerivativeNode(QGraphicsItem* parent)
    : NodeBase("DERIVATIVE", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Derivative");
    setProperty("alpha", 0.8);
    setProperty("gain", 1.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double DerivativeNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.8;
}

void DerivativeNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

double DerivativeNode::gain() const
{
    QVariant v = getProperty("gain");
    return v.isValid() ? v.toDouble() : 1.0;
}

void DerivativeNode::setGain(double g)
{
    setProperty("gain", g);
}

ZeroCrossingNode::ZeroCrossingNode(QGraphicsItem* parent)
    : NodeBase("ZERO_CROSSING", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Freq", DataType::Float);
    setTitle("Zero Crossing");
    setProperty("hysteresis", 0.05);
    setBackgroundColor(QColor(0, 150, 136));
}

double ZeroCrossingNode::hysteresis() const
{
    QVariant v = getProperty("hysteresis");
    return v.isValid() ? v.toDouble() : 0.05;
}

void ZeroCrossingNode::setHysteresis(double h)
{
    setProperty("hysteresis", h);
}

// =============================================================================
// Data Processing Elements
// =============================================================================

Lut1DNode::Lut1DNode(QGraphicsItem* parent)
    : NodeBase("LUT_1D", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("1D Lookup Table");
    setProperty("points", "0:0, 100:100");
    setBackgroundColor(QColor(69, 90, 100));
}

QString Lut1DNode::points() const
{
    QVariant v = getProperty("points");
    return v.isValid() ? v.toString() : QString("0:0, 100:100");
}

void Lut1DNode::setPoints(const QString& pts)
{
    setProperty("points", pts);
}

TotalizerNode::TotalizerNode(QGraphicsItem* parent)
    : NodeBase("TOTALIZER", parent)
{
    addInputPin("Rate", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Total", DataType::Float);
    setTitle("Totalizer");
    setProperty("time_base", 60.0);
    setProperty("time_base_sec", 60.0);
    setProperty("scale", 1.0);
    setProperty("scale_factor", 1.0);
    setProperty("max_limit", 0.0);
    setBackgroundColor(QColor(69, 90, 100));
}

double TotalizerNode::timeBase() const
{
    QVariant v = getProperty("time_base_sec");
    if (!v.isValid()) v = getProperty("time_base");
    return v.isValid() ? v.toDouble() : 60.0;
}

void TotalizerNode::setTimeBase(double tb)
{
    setProperty("time_base", tb);
    setProperty("time_base_sec", tb);
}

double TotalizerNode::scale() const
{
    QVariant v = getProperty("scale_factor");
    if (!v.isValid()) v = getProperty("scale");
    return v.isValid() ? v.toDouble() : 1.0;
}

void TotalizerNode::setScale(double s)
{
    setProperty("scale", s);
    setProperty("scale_factor", s);
}

double TotalizerNode::maxLimit() const
{
    QVariant v = getProperty("max_limit");
    return v.isValid() ? v.toDouble() : 0.0;
}

void TotalizerNode::setMaxLimit(double lim)
{
    setProperty("max_limit", lim);
}

MinMaxHoldNode::MinMaxHoldNode(QGraphicsItem* parent)
    : NodeBase("MIN_MAX_HOLD", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Out", DataType::Float);
    setTitle("Min/Max Hold");
    setProperty("mode", 0);
    setBackgroundColor(QColor(69, 90, 100));
}

int MinMaxHoldNode::mode() const
{
    QVariant v = getProperty("mode");
    return v.isValid() ? v.toInt() : 0;
}

void MinMaxHoldNode::setMode(int m)
{
    setProperty("mode", m);
}

