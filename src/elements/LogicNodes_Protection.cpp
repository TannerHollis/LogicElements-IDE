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
    addOutputPin("Pickup", DataType::Boolean);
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
    setProperty("harmonic", 1);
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
    setProperty("harmonic", 1);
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

    for (const auto& [key, value] : moreSettings()) setProperty(key, value);
    setProperty("more_pins", false);
    syncConfiguration();
}

bool Diff87Node::hasMorePins() const
{
    return getProperty("more_pins").toBool();
}

QList<QPair<QString, QVariant>> Diff87Node::moreSettings()
{
    return {{"u87p", 0.0}, {"slope_from", "Pickup"}, {"restraint_mode", "Sum"},
            {"harmonics", "Block"}, {"second_ratio", 0.15}, {"fourth_ratio", 0.15}, {"fifth_ratio", 0.35}};
}

void Diff87Node::syncConfiguration()
{
    using Pins = QList<QPair<QString, DataType>>;
    Pins inputs, outputs{{"Trip", DataType::Boolean}};
    const int count = qBound(2, inputCount(), 30);
    for (int k = 0; k < count; ++k) inputs.append({k < 26 ? QString(QChar('A' + k)) : QString("In_%1").arg(k), DataType::Complex});
    if (hasMorePins()) {
        inputs += Pins{{"Second", DataType::Complex}, {"Fourth", DataType::Complex}, {"Fifth", DataType::Complex},
                       {"Enable", DataType::Boolean}, {"Block", DataType::Boolean}};
        outputs += Pins{{"Restrained", DataType::Boolean}, {"Unrestrained", DataType::Boolean}, {"Blocked", DataType::Boolean},
                        {"Operate", DataType::Float}, {"Restraint", DataType::Float}};
    }

    // Pins that stay keep their wires
    auto match = [this](QList<NodePin*>& pins, const Pins& wanted, bool input) {
        QList<NodePin*> old = pins;
        pins.clear();
        for (const auto& [name, type] : wanted) {
            const auto same = std::find_if(old.begin(), old.end(), [&name = name](const NodePin* pin) { return pin->name() == name; });
            if (same != old.end()) {
                pins.append(*same);
                old.erase(same);
            } else if (input) {
                addInputPin(name, type);
            } else {
                addOutputPin(name, type);
            }
        }
        for (NodePin* pin : old) {
            if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto wires = pin->connections();
                for (NodeConnection* wire : wires) sheet->removeConnection(wire);
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    };
    match(m_inputPins, inputs, true);
    match(m_outputPins, outputs, false);
    updateNodeSize();
    layoutPins();
    update();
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
        syncConfiguration();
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

DirectionalNode::DirectionalNode(QGraphicsItem* parent)
    : NodeBase("DIRECTIONAL_67", parent)
{
    addInputPin("V", DataType::Complex);
    addInputPin("I", DataType::Complex);
    addInputPin("Enable", DataType::Boolean);
    addInputPin("Restraint", DataType::Complex);
    addOutputPin("Forward", DataType::Boolean);
    addOutputPin("Reverse", DataType::Boolean);
    addOutputPin("Measured", DataType::Float);
    setTitle("67 Direction");
    setProperty("method", "Impedance");
    setProperty("angle", 60.0);
    setProperty("z_forward", 0.0);
    setProperty("margin", 0.25);
    setProperty("sector", 90.0);
    setProperty("min_current", 0.1);
    setProperty("min_voltage", 1.0);
    setProperty("restraint_ratio", 0.0);
    setProperty("memory_time", 0.1);
    setProperty("without_voltage", "Neither");
    setBackgroundColor(QColor(198, 40, 40));
}

bool DirectionalNode::usesAngle() const
{
    return getProperty("method").toString().compare("Angle", Qt::CaseInsensitive) == 0;
}

QStringList DirectionalNode::settings()
{
    return {"method", "angle", "z_forward", "z_reverse", "margin", "sector", "min_current", "min_current_reverse",
            "min_voltage", "restraint_ratio", "memory_time", "without_voltage"};
}

RecloseNode::RecloseNode(QGraphicsItem* parent)
    : NodeBase("RECLOSE_79", parent)
{
    for (const char* name : {"Start", "Closed", "Enable", "Block", "Pause", "Permit", "Advance", "Reset"}) addInputPin(name, DataType::Boolean);
    addInputPin("Dead_Time", DataType::Float);
    for (const char* name : {"Close", "Ready", "Cycle", "Lockout", "Success"}) addOutputPin(name, DataType::Boolean);
    for (const char* name : {"Shot", "State", "Reason"}) addOutputPin(name, DataType::Integer);
    addOutputPin("Time_Left", DataType::Float);
    setTitle("79 Reclosing");
    setProperty("shots", 2);
    setProperty("open_time_1", 0.5);
    setProperty("open_time_2", 10.0);
    setProperty("reset_time", 30.0);
    setProperty("lockout_reset_time", 10.0);
    setProperty("close_time", 1.0);
    setProperty("permit_timeout", 10.0);
    setProperty("trip_timeout", 1.0);
    setProperty("close_mode", "Until closed");
    setProperty("open_time_from", "Breaker open");
    setProperty("opened_without_start", "Lockout");
    setProperty("power_up", "Lockout");
    setBackgroundColor(QColor(198, 40, 40));
}

QString RecloseNode::openTimeKey(int shot)
{
    return QString("open_time_%1").arg(shot);
}

QStringList RecloseNode::settings()
{
    QStringList keys{"shots", "reset_time", "lockout_reset_time", "close_time", "permit_timeout", "trip_timeout",
                     "close_mode", "open_time_from", "opened_without_start", "power_up"};
    for (int shot = 1; shot <= MaxShots; ++shot) keys << openTimeKey(shot);
    return keys;
}

BreakerFailureNode::BreakerFailureNode(QGraphicsItem* parent)
    : NodeBase("BREAKER_FAILURE_50BF", parent)
{
    addInputPin("Start", DataType::Boolean);
    for (const char* name : {"A", "B", "C"}) addInputPin(name, DataType::Complex);
    for (const char* name : {"Closed", "Enable", "Reset"}) addInputPin(name, DataType::Boolean);
    for (const char* name : {"Trip", "Retrip", "Timing", "Flowing"}) addOutputPin(name, DataType::Boolean);
    addOutputPin("Time_Left", DataType::Float);
    setTitle("50BF Breaker Failure");
    setProperty("check", "Current");
    setProperty("pickup", 0.5);
    setProperty("ground_pickup", 0.0);
    setProperty("trip_time", 0.2);
    setProperty("retrip_time", 0.0);
    setProperty("hold_time", 0.1);
    setProperty("seal_in", false);
    setProperty("reset_mode", "Breaker open");
    setBackgroundColor(QColor(198, 40, 40));
}

QStringList BreakerFailureNode::settings()
{
    return {"check", "pickup", "ground_pickup", "trip_time", "retrip_time", "hold_time", "seal_in", "reset_mode"};
}

DistanceNode::DistanceNode(QGraphicsItem* parent)
    : NodeBase("DISTANCE_21", parent)
{
    for (const char* name : {"VA", "VB", "VC", "IA", "IB", "IC"}) addInputPin(name, DataType::Complex);
    for (const char* name : {"Enable", "Block", "Phase_Permit", "Ground_Permit"}) addInputPin(name, DataType::Boolean);
    for (const char* name : {"Trip", "Phase", "Ground", "AG", "BG", "CG", "AB", "BC", "CA", "Polarized"}) addOutputPin(name, DataType::Boolean);
    setTitle("21 Distance");
    // The compiler's defaults: SEL's for a 5 A relay
    setProperty("direction", "Forward");
    setProperty("line_angle", 84.0);
    setProperty("shape_phase", "Mho");
    setProperty("shape_ground", "Mho");
    setProperty("reach_phase", 6.24);
    setProperty("reach_ground", 6.24);
    setProperty("resistance_phase", 6.24);
    setProperty("resistance_ground", 12.48);
    setProperty("k0", 0.726);
    setProperty("k0_angle", -3.69);
    setProperty("tilt", -3.0);
    setProperty("quad_polarizing", "Negative sequence");
    setProperty("min_current_phase", 0.5);
    setProperty("min_current_ground", 0.5);
    setProperty("min_voltage", 1.0);
    setProperty("memory_time", 0.25);
    setBackgroundColor(QColor(198, 40, 40));
}

QStringList DistanceNode::settings()
{
    return {"direction", "line_angle", "shape_phase", "shape_ground", "reach_phase", "reach_ground", "resistance_phase", "resistance_ground",
            "k0", "k0_angle", "tilt", "quad_polarizing", "min_current_phase", "min_current_ground", "min_voltage", "memory_time"};
}

QStringList DistanceNode::words()
{
    return {"direction", "shape_phase", "shape_ground", "quad_polarizing"};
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

