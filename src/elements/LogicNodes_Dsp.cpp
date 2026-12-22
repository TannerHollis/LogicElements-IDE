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

// =============================================================================
// Advanced DSP & Filtering
// =============================================================================

// =============================================================================
// Data Processing Elements
// =============================================================================

