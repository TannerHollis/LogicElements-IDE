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

// =============================================================================
// Protection & Control Relays
// =============================================================================

PidNode::PidNode(QGraphicsItem* parent)
    : NodeBase("PID", parent)
{
    addInputPin("SP", DataType::Float);
    addInputPin("PV", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("PID Loop");
    setProperty("kp", 1.0);
    setProperty("ki", 0.1);
    setProperty("kd", 0.05);
    setProperty("sample_time_ms", 100);
    setProperty("min_output", 0.0);
    setProperty("max_output", 100.0);
    setBackgroundColor(QColor(0, 150, 136)); // Teal (DSP)
}

double PidNode::kp() const
{
    QVariant v = getProperty("kp");
    return v.isValid() ? v.toDouble() : 1.0;
}

void PidNode::setKp(double val)
{
    setProperty("kp", val);
}

double PidNode::ki() const
{
    QVariant v = getProperty("ki");
    return v.isValid() ? v.toDouble() : 0.1;
}

void PidNode::setKi(double val)
{
    setProperty("ki", val);
}

double PidNode::kd() const
{
    QVariant v = getProperty("kd");
    return v.isValid() ? v.toDouble() : 0.05;
}

void PidNode::setKd(double val)
{
    setProperty("kd", val);
}

int PidNode::sampleTimeMs() const
{
    QVariant v = getProperty("sample_time_ms");
    return v.isValid() ? v.toInt() : 100;
}

void PidNode::setSampleTimeMs(int ms)
{
    setProperty("sample_time_ms", ms);
}

double PidNode::minOutput() const
{
    QVariant v = getProperty("min_output");
    return v.isValid() ? v.toDouble() : 0.0;
}

void PidNode::setMinOutput(double val)
{
    setProperty("min_output", val);
}

double PidNode::maxOutput() const
{
    QVariant v = getProperty("max_output");
    return v.isValid() ? v.toDouble() : 100.0;
}

void PidNode::setMaxOutput(double val)
{
    setProperty("max_output", val);
}

OvercurrentNode::OvercurrentNode(QGraphicsItem* parent)
    : NodeBase("OVERCURRENT_51", parent)
{
    addInputPin("Current", DataType::Complex);
    addInputPin("Enable", DataType::Boolean);
    addOutputPin("Trip", DataType::Boolean);
    setTitle("51 Overcurrent");
    setProperty("pickup", 1.0);
    setProperty("time_dial", 1.0);
    setProperty("curve_type", "IEC Very Inverse");
    setProperty("param_a", 13.5);
    setProperty("param_b", 0.0);
    setProperty("param_p", 1.0);
    setProperty("reset_time_s", 0.0);
    setBackgroundColor(QColor(198, 40, 40));
}

double OvercurrentNode::pickup() const
{
    QVariant v = getProperty("pickup");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setPickup(double val)
{
    setProperty("pickup", val);
}

double OvercurrentNode::timeDial() const
{
    QVariant v = getProperty("time_dial");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setTimeDial(double val)
{
    setProperty("time_dial", val);
}

QString OvercurrentNode::curveType() const
{
    QVariant v = getProperty("curve_type");
    return v.isValid() ? v.toString() : "IEC Very Inverse";
}

void OvercurrentNode::setCurveType(const QString& curve)
{
    setProperty("curve_type", curve);
}

double OvercurrentNode::paramA() const
{
    QVariant v = getProperty("param_a");
    return v.isValid() ? v.toDouble() : 13.5;
}

void OvercurrentNode::setParamA(double val)
{
    setProperty("param_a", val);
}

double OvercurrentNode::paramB() const
{
    QVariant v = getProperty("param_b");
    return v.isValid() ? v.toDouble() : 0.0;
}

void OvercurrentNode::setParamB(double val)
{
    setProperty("param_b", val);
}

double OvercurrentNode::paramP() const
{
    QVariant v = getProperty("param_p");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setParamP(double val)
{
    setProperty("param_p", val);
}

double OvercurrentNode::resetTimeS() const
{
    QVariant v = getProperty("reset_time_s");
    return v.isValid() ? v.toDouble() : 0.0;
}

void OvercurrentNode::setResetTimeS(double val)
{
    setProperty("reset_time_s", val);
}

Phasor1PNode::Phasor1PNode(QGraphicsItem* parent)
    : NodeBase("PHASOR_1P", parent)
{
    addInputPin("Sample", DataType::Float);
    addInputPin("Sync", DataType::Complex);
    addInputPin("Freq", DataType::Float);
    addOutputPin("Phasor", DataType::Complex);
    setTitle("Phasor 1P");
    setProperty("samples_per_cycle", 16);
    setProperty("self_sync", false);
    setBackgroundColor(QColor(198, 40, 40));
}

int Phasor1PNode::samplesPerCycle() const
{
    QVariant v = getProperty("samples_per_cycle");
    return v.isValid() ? v.toInt() : 16;
}

void Phasor1PNode::setSamplesPerCycle(int spc)
{
    setProperty("samples_per_cycle", spc);
}

bool Phasor1PNode::selfSync() const
{
    QVariant v = getProperty("self_sync");
    return v.isValid() ? v.toBool() : false;
}

void Phasor1PNode::setSelfSync(bool self)
{
    setProperty("self_sync", self);
}

Phasor3PNode::Phasor3PNode(QGraphicsItem* parent)
    : NodeBase("PHASOR_3P", parent)
{
    addInputPin("Sa", DataType::Float);
    addInputPin("Sb", DataType::Float);
    addInputPin("Sc", DataType::Float);
    addInputPin("Sync", DataType::Complex);
    addInputPin("Freq", DataType::Float);
    addOutputPin("Pa", DataType::Complex);
    addOutputPin("Pb", DataType::Complex);
    addOutputPin("Pc", DataType::Complex);
    setTitle("Phasor 3P");
    setProperty("samples_per_cycle", 16);
    setProperty("self_sync", false);
    setBackgroundColor(QColor(198, 40, 40));
}

int Phasor3PNode::samplesPerCycle() const
{
    QVariant v = getProperty("samples_per_cycle");
    return v.isValid() ? v.toInt() : 16;
}

void Phasor3PNode::setSamplesPerCycle(int spc)
{
    setProperty("samples_per_cycle", spc);
}

bool Phasor3PNode::selfSync() const
{
    QVariant v = getProperty("self_sync");
    return v.isValid() ? v.toBool() : false;
}

void Phasor3PNode::setSelfSync(bool self)
{
    setProperty("self_sync", self);
}

FreqEstNode::FreqEstNode(QGraphicsItem* parent)
    : NodeBase("FREQ_EST", parent)
{
    addInputPin("Sample", DataType::Float);
    addOutputPin("Freq", DataType::Float);
    addOutputPin("Lock", DataType::Boolean);
    setTitle("81 Frequency");
    setProperty("nominal_freq_hz", 60.0);
    setProperty("hysteresis", 0.05);
    setProperty("min_freq_hz", 45.0);
    setProperty("max_freq_hz", 75.0);
    setProperty("filter_alpha", 0.1);
    setBackgroundColor(QColor(198, 40, 40));
}

double FreqEstNode::nominalFreqHz() const
{
    QVariant v = getProperty("nominal_freq_hz");
    return v.isValid() ? v.toDouble() : 60.0;
}

void FreqEstNode::setNominalFreqHz(double val)
{
    setProperty("nominal_freq_hz", val);
}

double FreqEstNode::hysteresis() const
{
    QVariant v = getProperty("hysteresis");
    return v.isValid() ? v.toDouble() : 0.05;
}

void FreqEstNode::setHysteresis(double val)
{
    setProperty("hysteresis", val);
}

double FreqEstNode::minFreqHz() const
{
    QVariant v = getProperty("min_freq_hz");
    return v.isValid() ? v.toDouble() : 45.0;
}

void FreqEstNode::setMinFreqHz(double val)
{
    setProperty("min_freq_hz", val);
}

double FreqEstNode::maxFreqHz() const
{
    QVariant v = getProperty("max_freq_hz");
    return v.isValid() ? v.toDouble() : 75.0;
}

void FreqEstNode::setMaxFreqHz(double val)
{
    setProperty("max_freq_hz", val);
}

double FreqEstNode::filterAlpha() const
{
    QVariant v = getProperty("filter_alpha");
    return v.isValid() ? v.toDouble() : 0.1;
}

void FreqEstNode::setFilterAlpha(double val)
{
    setProperty("filter_alpha", val);
}

SymCompNode::SymCompNode(QGraphicsItem* parent)
    : NodeBase("SYM_COMP", parent)
{
    addInputPin("Ia", DataType::Complex);
    addInputPin("Ib", DataType::Complex);
    addInputPin("Ic", DataType::Complex);
    addOutputPin("I1", DataType::Complex);
    addOutputPin("I2", DataType::Complex);
    addOutputPin("I0", DataType::Complex);
    setTitle("Sym Components");
    setBackgroundColor(QColor(198, 40, 40));
}

Diff87Node::Diff87Node(QGraphicsItem* parent)
    : NodeBase("DIFF_87", parent)
{
    setTitle("87 Differential");
    setProperty("input_count", 2);
    setProperty("o87p", 0.30);
    setProperty("slp1", 0.25);
    setProperty("irs1", 1.50);
    setProperty("slp2", 0.60);
    // Backwards-compat aliases
    setProperty("pickup", 0.30);
    setProperty("slope1", 0.25);
    setProperty("slope2", 0.60);
    setBackgroundColor(QColor(198, 40, 40));

    rebuildInputPins(2);
    addOutputPin("Trip", DataType::Boolean);
}

void Diff87Node::rebuildInputPins(int count)
{
    if (count < 2) count = 2;
    if (count > 30) count = 30;

    for (NodePin* pin : m_inputPins) {
        if (pin) {
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    }
    m_inputPins.clear();

    for (int k = 0; k < count; ++k) {
        QString pinName;
        if (k < 26) {
            pinName = QString(QChar('A' + k));
        } else {
            pinName = QString("In%1").arg(k);
        }
        addInputPin(pinName, DataType::Complex);
    }
}

int Diff87Node::inputCount() const
{
    QVariant v = getProperty("input_count");
    return v.isValid() ? v.toInt() : 2;
}

void Diff87Node::setInputCount(int count)
{
    if (count < 2) count = 2;
    if (count > 30) count = 30;
    if (inputCount() != count) {
        setProperty("input_count", count);
        rebuildInputPins(count);
    }
}

double Diff87Node::o87p() const
{
    QVariant v = getProperty("o87p");
    if (v.isValid()) return v.toDouble();
    v = getProperty("pickup");
    return v.isValid() ? v.toDouble() : 0.30;
}

void Diff87Node::setO87p(double val)
{
    setProperty("o87p", val);
    setProperty("pickup", val);
}

double Diff87Node::slp1() const
{
    QVariant v = getProperty("slp1");
    if (v.isValid()) return v.toDouble();
    v = getProperty("slope1");
    return v.isValid() ? v.toDouble() : 0.25;
}

void Diff87Node::setSlp1(double val)
{
    setProperty("slp1", val);
    setProperty("slope1", val);
}

double Diff87Node::irs1() const
{
    QVariant v = getProperty("irs1");
    return v.isValid() ? v.toDouble() : 1.50;
}

void Diff87Node::setIrs1(double val)
{
    setProperty("irs1", val);
}

double Diff87Node::slp2() const
{
    QVariant v = getProperty("slp2");
    if (v.isValid()) return v.toDouble();
    v = getProperty("slope2");
    return v.isValid() ? v.toDouble() : 0.60;
}

void Diff87Node::setSlp2(double val)
{
    setProperty("slp2", val);
    setProperty("slope2", val);
}

Dist21Node::Dist21Node(QGraphicsItem* parent)
    : NodeBase("DIST_21", parent)
{
    addInputPin("V", DataType::Complex);
    addInputPin("I", DataType::Complex);
    addInputPin("Offset_On", DataType::Boolean);
    addOutputPin("Trip", DataType::Boolean);
    setTitle("21 Distance Zone");
    setProperty("reach", 10.0);
    setProperty("line_angle", 75.0);
    setProperty("offset", 0.0);
    setProperty("offset_angle", 75.0);
    setProperty("prefault_v_threshold", 0.5);
    setProperty("prefault_duration_ms", 80);
    // Backwards-compat
    setProperty("angle", 75.0);
    setProperty("delay_ms", 80);
    setBackgroundColor(QColor(198, 40, 40));
}

double Dist21Node::reach() const
{
    QVariant v = getProperty("reach");
    return v.isValid() ? v.toDouble() : 10.0;
}

void Dist21Node::setReach(double val)
{
    setProperty("reach", val);
}

double Dist21Node::lineAngle() const
{
    QVariant v = getProperty("line_angle");
    if (v.isValid()) return v.toDouble();
    v = getProperty("angle");
    return v.isValid() ? v.toDouble() : 75.0;
}

void Dist21Node::setLineAngle(double val)
{
    setProperty("line_angle", val);
    setProperty("angle", val);
}

double Dist21Node::offset() const
{
    QVariant v = getProperty("offset");
    return v.isValid() ? v.toDouble() : 0.0;
}

void Dist21Node::setOffset(double val)
{
    setProperty("offset", val);
}

double Dist21Node::offsetAngle() const
{
    QVariant v = getProperty("offset_angle");
    return v.isValid() ? v.toDouble() : 75.0;
}

void Dist21Node::setOffsetAngle(double val)
{
    setProperty("offset_angle", val);
}

double Dist21Node::prefaultVThreshold() const
{
    QVariant v = getProperty("prefault_v_threshold");
    return v.isValid() ? v.toDouble() : 0.5;
}

void Dist21Node::setPrefaultVThreshold(double val)
{
    setProperty("prefault_v_threshold", val);
}

int Dist21Node::prefaultDurationMs() const
{
    QVariant v = getProperty("prefault_duration_ms");
    if (v.isValid()) return v.toInt();
    v = getProperty("delay_ms");
    return v.isValid() ? v.toInt() : 80;
}

void Dist21Node::setPrefaultDurationMs(int ms)
{
    setProperty("prefault_duration_ms", ms);
    setProperty("delay_ms", ms);
}

PhaseCompNode::PhaseCompNode(QGraphicsItem* parent)
    : NodeBase("PHASE_COMP", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addInputPin("C", DataType::Complex);
    addOutputPin("A", DataType::Complex);
    addOutputPin("B", DataType::Complex);
    addOutputPin("C", DataType::Complex);
    setTitle("87T Phase Comp");
    setProperty("compensation", 6);
    setBackgroundColor(QColor(198, 40, 40));
}

int PhaseCompNode::compensation() const
{
    QVariant v = getProperty("compensation");
    return v.isValid() ? v.toInt() : 6;
}

void PhaseCompNode::setCompensation(int comp)
{
    setProperty("compensation", comp);
}


// =============================================================================
// Serial Bus Elements
// =============================================================================

I2CNode::I2CNode(QGraphicsItem* parent)
    : NodeBase("I2C", parent)
{
    addInputPin("Trigger", DataType::Boolean);
    addOutputPin("Status", DataType::Boolean);
    addOutputPin("Data", DataType::Float);
    setTitle("I2C Master");
    setProperty("dev_addr", "0x48");
    setProperty("reg", 0);
    setProperty("speed", "100 kHz (Standard)");
    setProperty("poll_rate_ms", 100);
    setBackgroundColor(QColor(0, 137, 123)); // Dark Cyan
}

QString I2CNode::devAddr() const
{
    return getProperty("dev_addr").toString();
}

void I2CNode::setDevAddr(const QString& addr)
{
    setProperty("dev_addr", addr);
}

int I2CNode::reg() const
{
    return getProperty("reg").toInt();
}

void I2CNode::setReg(int r)
{
    setProperty("reg", r);
}

QString I2CNode::speed() const
{
    return getProperty("speed").toString();
}

void I2CNode::setSpeed(const QString& spd)
{
    setProperty("speed", spd);
}

int I2CNode::pollRateMs() const
{
    return getProperty("poll_rate_ms").toInt();
}

void I2CNode::setPollRateMs(int ms)
{
    setProperty("poll_rate_ms", ms);
}

SpiNode::SpiNode(QGraphicsItem* parent)
    : NodeBase("SPI", parent)
{
    addInputPin("Trigger", DataType::Boolean);
    addOutputPin("Status", DataType::Boolean);
    addOutputPin("Data", DataType::Float);
    setTitle("SPI Master");
    setProperty("cs_pin", 10);
    setProperty("speed", "4 MHz");
    setProperty("mode", 0);
    setProperty("poll_rate_ms", 0);
    setBackgroundColor(QColor(0, 137, 123));
}

int SpiNode::csPin() const
{
    return getProperty("cs_pin").toInt();
}

void SpiNode::setCsPin(int pin)
{
    setProperty("cs_pin", pin);
}

QString SpiNode::speed() const
{
    return getProperty("speed").toString();
}

void SpiNode::setSpeed(const QString& spd)
{
    setProperty("speed", spd);
}

int SpiNode::mode() const
{
    return getProperty("mode").toInt();
}

void SpiNode::setMode(int m)
{
    setProperty("mode", m);
}

int SpiNode::pollRateMs() const
{
    return getProperty("poll_rate_ms").toInt();
}

void SpiNode::setPollRateMs(int ms)
{
    setProperty("poll_rate_ms", ms);
}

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

void FirFilterNode::designFilter(double sampleRateHz)
{
    if (sampleRateHz <= 0.0) sampleRateHz = 1000.0;
    int N = taps();
    if (N < 2) N = 2;
    if (N > 128) N = 128;

    QString fType = filterType().toLower();
    QString wType = windowType().toLower();

    // Highpass and Bandstop symmetric FIR filters mathematically require an odd number of taps (Type I)
    // to avoid an inherent zero at Nyquist.
    if ((fType.contains("high") || fType.contains("stop") || fType.contains("notch")) && (N % 2 == 0)) {
        if (N < 127) N += 1;
        else N -= 1;
        setTaps(N);
    }

    QVector<double> h(N, 0.0);

    if (fType.contains("moving") || fType.contains("average")) {
        double val = 1.0 / N;
        for (int i = 0; i < N; ++i) h[i] = val;
        setParsedCoefficients(h);
        return;
    }

    double fc1 = qBound(0.001, cutoffHz() / sampleRateHz, 0.499);
    double fc2 = qBound(0.001, cutoff2Hz() / sampleRateHz, 0.499);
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

    setParsedCoefficients(h);
}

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

