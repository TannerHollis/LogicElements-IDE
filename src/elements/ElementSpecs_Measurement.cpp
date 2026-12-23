#include "stdafx.h"
#include "ElementSpec.h"
#include "../nodes/NodeBase.h"
#include <tuple>

// Measurement, protection and control: PID, OVERCURRENT_51, PHASOR_1P, PHASOR_3P, FREQ_EST, SYM_COMP,
// DIFF_87, DIST_21, PHASE_COMP. Their plots are hooks of the inspector (PropertiesPanel_Protection.cpp).

namespace {

bool definiteTime(const ElementData& n)
{
    return n.getProperty("curve_type").toString().compare("Definite Time", Qt::CaseInsensitive) == 0;
}

/** DIFF_87 also has the pins for harmonics, enable, block, and the measured currents */
bool morePins(const ElementData& n)
{
    return n.getProperty("more_pins").toBool();
}

ElementSpec pid_()
{
    ElementSpec e;
    e.type = "PID";
    e.dsp = true;
    e.name = "PID Controller";
    e.title = "PID Loop";
    e.category = "DSP & Filtering";
    e.standard = "Control";
    e.summary = "Proportional-Integral-Derivative closed loop feedback controller";
    e.helpSummary = "Proportional-Integral-Derivative closed-loop feedback controller with anti-windup clamping";
    e.details = "Industrial PID feedback controller with configurable proportional (Kp), integral (Ki), and derivative (Kd) terms. Includes output limit clamping and integrator anti-windup protection.";
    e.formula = "u(t) = Kp * e(t) + Ki * integral(e(t) dt) + Kd * de(t)/dt\nClamped to: out_min <= u(t) <= out_max";
    e.tags = {"dsp", "control", "pid", "feedback", "analog"};
    e.color = QColor(0, 150, 136);
    e.priority = 91;
    e.aliases = {"LE_PID"};
    e.inputs = {{"SP", DataType::Float, "Target reference setpoint (SP)"},
                {"PV", DataType::Float, "Measured process feedback variable (PV)"}};
    e.outputs = {{"Out", DataType::Float, "Clamped control effort output variable (MV)"}};
    e.properties << qMakePair(QString("sample_time_ms"), QVariant(100)); // from older versions; the PID runs in every scan
    {
        SettingSpec s;
        s.key = "kp";
        s.label = "Kp (Proportional)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = -10000; s.high = 10000; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Proportional gain coefficient";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "ki";
        s.label = "Ki (Integral)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.1);
        s.low = -10000; s.high = 10000; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Integral gain coefficient";
        s.docDefault = "0.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "kd";
        s.label = "Kd (Derivative)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.05);
        s.low = -10000; s.high = 10000; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Derivative gain coefficient";
        s.docDefault = "0.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "min_output";
        s.label = "Min Output";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.json = "out_min";
        s.send = SettingSpec::Send::Always;
        s.help = "Minimum allowable control output clamp";
        s.oldKeys = {"out_min"};
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "max_output";
        s.label = "Max Output";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(100.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.json = "out_max";
        s.send = SettingSpec::Send::Always;
        s.help = "Maximum allowable control output clamp";
        s.oldKeys = {"out_max"};
        e.settings << s;
    }
    e.example = "{\n  \"name\": \"PID1\",\n  \"type\": \"PID\",\n  \"kp\": 2.5,\n  \"ki\": 0.1,\n  \"kd\": 0.05,\n  \"out_min\": 0.0,\n  \"out_max\": 100.0\n}";
    e.disasm = "[0000]  PID            FLOAT[0]     FLOAT[1]     -> T_FLOAT[0]";
    e.anchor = "pid";
    return e;
}

ElementSpec overcurrent_51_()
{
    ElementSpec e;
    e.type = "OVERCURRENT_51";
    e.name = "Inverse Overcurrent (51)";
    e.title = "51 Overcurrent";
    e.category = "Protection & Control";
    e.standard = "ANSI 51";
    e.summary = "ANSI/IEEE 51 inverse-time complex phasor overcurrent trip element";
    e.details = "IEC/IEEE inverse-time overcurrent element (ANSI 51). Evaluates complex phasor current magnitude against pickup threshold and integrates operate/reset time curves. Features directional enable gating: the enable input is AND'd with the pickup evaluation before the timing accumulator. Only an enabled element with per-unit current M > 1 accrues operate time; otherwise it cools along the reset curve and cannot trip.";
    e.formula = "t_operate = time_dial * (A / (M^p - 1) + B),   M = |i_c| / pickup  (for M > 1)\nt_reset   = time_dial * (4.6 / (1 - M^2))                          (for M < 1)\nTrip condition: Cumulative integral of (dt / t_operate) >= 1.0";
    e.tags = {"protection", "relay", "overcurrent", "51", "trip", "directional"};
    e.color = QColor(198, 40, 40);
    e.priority = 61;
    e.inputs = {{"Current", DataType::Complex, "Complex phasor input (i_c); magnitude drives inverse-time curve"},
                {"Enable", DataType::Boolean, "Directional / supervisory enable. When FALSE, cools along reset curve and never trips"}};
    e.outputs = {{"Trip", DataType::Boolean, "Trip command signal (TRUE when cumulative operate accumulator reaches 1.0)"},
                 {"Pickup", DataType::Boolean, "On as soon as the current is above the pickup and Enable is on, long before the trip"}};
    e.aliases = {"OVERCURRENT", "OC_51", "LE_OVERCURRENT", "LE_OVERCURRENT_51"};
    e.properties << qMakePair(QString("reset_time_s"), QVariant(0.0)); // from older versions; the curve says how it resets
    {
        SettingSpec s;
        s.key = "pickup";
        s.label = "Pickup Current";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = 0.01; s.high = 10000; s.decimals = 2;
        s.suffix = " A";
        s.send = SettingSpec::Send::Always;
        s.help = "Current pickup threshold in primary Amperes (|i_c| > pickup triggers timing)";
        s.docDefault = "5.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "time_dial";
        s.label = "Time Dial";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = 0.01; s.high = 100; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Time dial multiplier scaling operating and reset curves. With Definite Time, the delay in seconds, or 0 to trip at once";
        s.shown = [](const ElementData& n) { return !definiteTime(n); };
        e.settings << s;
    }
    {
        SettingSpec s; // the same, for Definite Time: a delay
        s.key = "time_dial";
        s.label = "Delay";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = 0.0; s.high = 100000; s.decimals = 3;
        s.suffix = " s";
        s.send = SettingSpec::Send::Always;
        s.shown = definiteTime;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "curve_type";
        s.label = "Curve Type";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("IEC Very Inverse"));
        s.choices = {"IEC Standard Inverse", "IEC Very Inverse", "IEC Extremely Inverse", "IEC Long-Time Inverse", "IEC Short-Time Inverse", "US Moderately Inverse", "US Inverse", "US Very Inverse", "US Extremely Inverse", "US Short-Time Inverse", "IEEE Moderately Inverse", "IEEE Very Inverse", "IEEE Extremely Inverse", "IEEE Short-Time Inverse", "IEEE Long-Time Inverse", "Definite Time", "Custom"};
        s.send = SettingSpec::Send::Never; // save: a custom curve goes as its coefficients
        s.changesRows = true;
        s.bindable = false;
        s.help = "Standard curve selection: IEC Standard, Very, Extremely, Long-Time, and Short-Time Inverse; US Moderately, plain, Very, Extremely, and Short-Time Inverse, which are the curves U1 to U5; IEEE Moderately, Very, Extremely, Short-Time, and Long-Time Inverse; Definite Time, which trips time_dial seconds after the pickup and resets at once; Custom";
        e.settings << s;
    }
    for (const auto& [key, label, value, low, high, help] : {std::tuple{"param_a", "Curve Coeff A", 13.5, 0.0001, 1000.0, "Custom curve parameter A (used when curve_type is Custom)"},
                                                            std::tuple{"param_b", "Curve Coeff B", 0.0, 0.0, 100.0, "Custom curve parameter B (used when curve_type is Custom)"},
                                                            std::tuple{"param_p", "Curve Exponent p", 1.0, 0.001, 10.0, "Custom curve exponent parameter p (used when curve_type is Custom)"}}) {
        SettingSpec s;
        s.key = key;
        s.label = label;
        s.value = value;
        s.low = low; s.high = high; s.decimals = 4;
        s.send = SettingSpec::Send::Never; // save sends them as curve_a, curve_b, curve_p
        s.help = help;
        s.shown = [](const ElementData& n) { return n.getProperty("curve_type").toString().compare("Custom", Qt::CaseInsensitive) == 0; };
        e.settings << s;
    }
    e.save = [](const ElementData& n, QJsonObject& el) {
        const QString curve = n.getProperty("curve_type", "IEC Very Inverse").toString();
        if (curve.compare("Custom", Qt::CaseInsensitive) == 0) { // coefficients win over the name of a curve
            el["curve_a"] = n.getProperty("param_a", 13.5).toDouble();
            el["curve_b"] = n.getProperty("param_b", 0.0).toDouble();
            el["curve_p"] = n.getProperty("param_p", 1.0).toDouble();
        } else {
            el["curve_type"] = curve.compare("IEC Standard Inverse", Qt::CaseInsensitive) == 0 ? "IEC Normal Inverse" : curve;
        }
    };
    e.anchor = "overcurrent--overcurrent_51";
    e.example = "{\n  \"name\": \"OC51_PhaseA\",\n  \"type\": \"OVERCURRENT_51\",\n  \"pickup\": 600.0,\n  \"time_dial\": 1.0,\n  \"curve_type\": \"IEC_VERY\"\n}";
    e.disasm = "[0000]  OVERCURRENT_51 BLK[0]  -> 2->1 [CMPLX[0] | T_BOOL[0] | T_BOOL[1]]";
    return e;
}

ElementSpec phasor_1p_()
{
    ElementSpec e;
    e.type = "PHASOR_1P";
    e.name = "1P Phasor Extraction";
    e.title = "Phasor 1P";
    e.category = "Protection & Control";
    e.standard = "DSP/Phasor";
    e.summary = "DFT sliding window phasor magnitude and angle extraction";
    e.helpSummary = "Dynamic DFT sliding window phasor magnitude and angle extraction with self-sync";
    e.details = "Extracts continuous fundamental frequency complex phasor (magnitude and phase angle) from raw instantaneous ADC voltage or current samples using a discrete Fourier transform sliding window. Supports dynamic frequency tracking via the Freq input and optional reference alignment.";
    e.formula = "X = (2/N) * sum( x[k] * exp(-j * 2*pi*k / N) ) for k = 0..N-1\nDFT window N is dynamically scaled by Freq input (N = Fs / Freq)";
    e.tags = {"protection", "phasor", "dft", "rms", "angle"};
    e.color = QColor(198, 40, 40);
    e.symbol = ElementSymbol::Wave;
    e.priority = 62;
    e.inputs = {{"Sample", DataType::Float, "Instantaneous input sample from ADC or signal generator"},
                {"Sync", DataType::Complex, "Optional reference phasor for phase alignment / sync"},
                {"Freq", DataType::Float, "Measured system frequency in Hz (dynamically scales DFT window)"}};
    e.outputs = {{"Phasor", DataType::Complex, "Extracted fundamental complex phasor"}};
    e.aliases = {"LE_PHASOR_1P"};
    e.properties << qMakePair(QString("samples_per_cycle"), QVariant(16)); // from older versions; the scan rate says it
    {
        SettingSpec s;
        s.key = "self_sync";
        s.label = "Self Sync";
        s.kind = SettingSpec::Kind::Check;
        s.value = QVariant(false);
        s.checkText = "Self-Referenced";
        s.help = "When true, output angle is 0-degree self-referenced; when false, referenced to Sync";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "harmonic";
        s.label = "Harmonic";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1);
        s.low = 1; s.high = 31; s.decimals = 0;
        s.help = "Which multiple of Freq to measure, such as 2 for the second harmonic. It needs more than two scans in each cycle of the harmonic: at 60 Hz, 300 scans per second for the second one, and 660 for the fifth";
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    e.anchor = "phasor_1p-variable-arity-block";
    return e;
}

ElementSpec phasor_3p_()
{
    ElementSpec e;
    e.type = "PHASOR_3P";
    e.name = "3P Phasor Extraction";
    e.title = "Phasor 3P";
    e.category = "Protection & Control";
    e.standard = "DFT / IEC 60255";
    e.summary = "Three-phase DFT sliding window dynamic phasor extractor";
    e.helpName = "Three-Phase Phasor";
    e.helpSummary = "Coordinated 3-phase complex phasor extractor with frequency synchronization";
    e.details = "Computes 3-phase complex phasors (Pa, Pb, Pc) simultaneously from 3 instantaneous phase samples with frequency tracking and shared reference alignment.";
    e.tags = {"protection", "phasor", "3-phase", "dft", "rms", "angle"};
    e.color = QColor(198, 40, 40);
    e.symbol = ElementSymbol::Wave;
    e.priority = 62;
    e.inputs = {{"Sa", DataType::Float, "Phase A instantaneous sample"},
                {"Sb", DataType::Float, "Phase B instantaneous sample"},
                {"Sc", DataType::Float, "Phase C instantaneous sample"},
                {"Sync", DataType::Complex, "Common reference phasor for 3-phase synchronization"},
                {"Freq", DataType::Float, "System frequency in Hz for dynamic DFT scaling"}};
    e.outputs = {{"Pa", DataType::Complex, "Phase A fundamental complex phasor"},
                 {"Pb", DataType::Complex, "Phase B fundamental complex phasor"},
                 {"Pc", DataType::Complex, "Phase C fundamental complex phasor"}};
    e.aliases = {"LE_PHASOR_3P"};
    e.properties << qMakePair(QString("samples_per_cycle"), QVariant(16)); // from older versions; the scan rate says it
    {
        SettingSpec s;
        s.key = "self_sync";
        s.label = "Self Sync";
        s.kind = SettingSpec::Kind::Check;
        s.value = QVariant(false);
        s.checkText = "Self-Referenced";
        s.help = "When true, output angles are 0-degree self-referenced; when false, referenced to Sync";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "harmonic";
        s.label = "Harmonic";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1);
        s.low = 1; s.high = 31; s.decimals = 0;
        s.help = "Which multiple of Freq to measure, such as 2 for the second harmonic. It needs more than two scans in each cycle of the harmonic: at 60 Hz, 300 scans per second for the second one, and 660 for the fifth";
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    e.anchor = "phasor_1p-variable-arity-block";
    return e;
}

ElementSpec freq_est_()
{
    ElementSpec e;
    e.type = "FREQ_EST";
    e.name = "Frequency Estimator (81)";
    e.title = "81 Frequency";
    e.category = "Protection & Control";
    e.standard = "Grid / 81";
    e.summary = "ANSI 81 fundamental frequency tracker with hysteresis and zero-crossing interpolation";
    e.helpName = "Frequency Estimator";
    e.helpSummary = "Power grid system frequency estimator from waveform zero crossings (ANSI 81)";
    e.details = "Measures power grid frequency by tracking waveform zero crossings with Schmitt-trigger hysteresis, sub-sample interpolation, and digital smoothing. Emits calculated system frequency in Hertz and a Lock validity flag.";
    e.tags = {"protection", "frequency", "estimator", "81", "zero-crossing"};
    e.color = QColor(198, 40, 40);
    e.symbol = ElementSymbol::Wave;
    e.priority = 66;
    e.aliases = {"LE_FREQ_EST", "FREQ_TRACKER", "ANSI_81"};
    e.inputs = {{"Sample", DataType::Float, "Input AC voltage or current waveform instantaneous sample"}};
    e.outputs = {{"Freq", DataType::Float, "Estimated system fundamental frequency in Hz"},
                 {"Lock", DataType::Boolean, "True when tracking is locked within valid bounds [min_freq, max_freq]"}};
    {
        SettingSpec s;
        s.key = "nominal_freq_hz";
        s.label = "Nominal Freq";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(60.0);
        s.low = 10; s.high = 1000; s.decimals = 2;
        s.suffix = " Hz";
        s.help = "Fallback center frequency on loss of signal (50.0 or 60.0 Hz)";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.05);
        s.low = 0.001; s.high = 10; s.decimals = 3;
        s.help = "Schmitt-trigger zero-crossing noise deadband threshold";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "min_freq_hz";
        s.label = "Min Freq";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(45.0);
        s.low = 10; s.high = 200; s.decimals = 2;
        s.suffix = " Hz";
        s.help = "Minimum valid frequency cutoff";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "max_freq_hz";
        s.label = "Max Freq";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(75.0);
        s.low = 10; s.high = 500; s.decimals = 2;
        s.suffix = " Hz";
        s.help = "Maximum valid frequency cutoff";
        s.docDefault = "65.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "filter_alpha";
        s.label = "Filter Alpha";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.1);
        s.low = 0.01; s.high = 1; s.decimals = 3;
        s.help = "Output smoothing filter factor (0.0 = unfiltered, 1.0 = heavy smoothing)";
        s.docDefault = "0.0";
        e.settings << s;
    }
    e.anchor = "freq_est-variable-arity-block-ansi-81";
    return e;
}

ElementSpec sym_comp_()
{
    ElementSpec e;
    e.type = "SYM_COMP";
    e.name = "Symmetrical Components";
    e.title = "Sym Components";
    e.category = "Protection & Control";
    e.standard = "Power / Fortescue";
    e.summary = "Fortescue transformation yielding Positive, Negative, and Zero sequence";
    e.helpSummary = "Fortescue symmetrical component sequence phasor decomposition (V1, V2, V0)";
    e.details = "Decomposes unbalanced 3-phase complex phasors into Positive Sequence (V1), Negative Sequence (V2), and Zero Sequence (V0) components.";
    e.formula = "V0 = (Va + Vb + Vc) / 3\nV1 = (Va + a*Vb + a^2*Vc) / 3   where a = exp(j*120 deg)\nV2 = (Va + a^2*Vb + a*Vc) / 3";
    e.tags = {"protection", "symmetrical", "fortescue", "sequence"};
    e.color = QColor(198, 40, 40);
    e.priority = 63;
    e.inputs = {{"Ia", DataType::Complex, "Phase A complex phasor"},
                {"Ib", DataType::Complex, "Phase B complex phasor"},
                {"Ic", DataType::Complex, "Phase C complex phasor"}};
    e.outputs = {{"I1", DataType::Complex, "Positive-sequence phasor"},
                 {"I2", DataType::Complex, "Negative-sequence phasor"},
                 {"I0", DataType::Complex, "Zero-sequence phasor"}};
    e.anchor = "sym_comp";
    return e;
}

ElementSpec diff_87_()
{
    ElementSpec e;
    e.type = "DIFF_87";
    e.name = "Percentage Differential (87)";
    e.title = "87 Differential";
    e.category = "Protection & Control";
    e.standard = "ANSI 87";
    e.summary = "SEL-style dual-slope percentage restrained differential element";
    e.helpName = "Differential Protection (87)";
    e.helpSummary = "Dual-slope percentage restrained differential protection relay element";
    e.details = "Adds the currents of all sides of a zone, each counted into the zone. In a healthy zone, the sum is close to 0. The element trips if the sum is above a limit that grows with the size of the currents, so that errors of the current transformers don't count as a fault. For a transformer, turn on More Pins in the inspector, and connect the harmonics of the sum: switching on a transformer draws a current that looks like a fault, but has a large second harmonic. Set Unrestrained above the largest such current, and faults above it trip whatever the harmonics are. Use one element for each phase. More Pins also has the inputs Enable and Block, and the measured currents. A program that uses any of this needs firmware built with the library of this version, or a newer one.";
    e.formula = "Operate   = |A + B + ...|\nRestraint = |A| + |B| + ...   (or half of it, the average, or the largest)\nLimit     = o87p + slp1 * Restraint                               up to irs1\nLimit     = o87p + slp1 * irs1 + slp2 * (Restraint - irs1)        above it\nIf the slope starts at zero, o87p is the lowest limit instead of a part of the sum.";
    e.tags = {"protection", "differential", "87", "transformer", "bus"};
    e.color = QColor(198, 40, 40);
    e.priority = 64;
    e.aliases = {"DIFF", "LE_DIFF_87"};
    // For the help page. The node's pins come from pinsOf
    e.inputs = {{"A", DataType::Complex, "Current of each side, counted into the zone. 2 to 30 of them", "A, B, ...", {}},
                {"Second", DataType::Complex, "Harmonics of the operate current. With More Pins", "Second, Fourth, Fifth", {}},
                {"Enable", DataType::Boolean, "FALSE: no trip, but it still measures. On if not connected. With More Pins"},
                {"Block", DataType::Boolean, "Holds back the restrained trip, but not the unrestrained one. With More Pins"}};
    e.outputs = {{"Trip", DataType::Boolean, "Restrained or unrestrained trip"},
                 {"Restrained", DataType::Boolean, "The operate current is above the limit, and nothing blocks. With More Pins"},
                 {"Unrestrained", DataType::Boolean, "The operate current is above u87p. With More Pins"},
                 {"Blocked", DataType::Boolean, "A harmonic blocks now. With More Pins"},
                 {"Operate", DataType::Float, "Operate current. With More Pins"},
                 {"Restraint", DataType::Float, "Restraint current. With More Pins"}};
    e.pinsOf = [](const ElementData& n, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs) {
        const int count = qBound(2, n.getProperty("input_count", 2).toInt(), 30);
        inputs.clear();
        outputs.clear();
        for (int k = 0; k < count; ++k) inputs.append({k < 26 ? QString(QChar('A' + k)) : QString("In_%1").arg(k), DataType::Complex});
        outputs.append({"Trip", DataType::Boolean});
        if (!morePins(n)) return;
        inputs << PinSpec{"Second", DataType::Complex} << PinSpec{"Fourth", DataType::Complex} << PinSpec{"Fifth", DataType::Complex}
               << PinSpec{"Enable", DataType::Boolean} << PinSpec{"Block", DataType::Boolean};
        outputs << PinSpec{"Restrained", DataType::Boolean} << PinSpec{"Unrestrained", DataType::Boolean} << PinSpec{"Blocked", DataType::Boolean}
                << PinSpec{"Operate", DataType::Float} << PinSpec{"Restraint", DataType::Float};
    };
    e.pinsFrom = {"input_count", "more_pins"};
    {
        SettingSpec s;
        s.key = "input_count";
        s.label = "Input Count (2..30)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(2);
        s.low = 2; s.high = 30; s.decimals = 0;
        s.send = SettingSpec::Send::Always;
        s.help = "Number of currents, 2 to 30";
        s.bindable = false; // it changes the pins
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "more_pins";
        s.label = "More Pins";
        s.kind = SettingSpec::Kind::Check;
        s.value = QVariant(false);
        s.checkText = "Harmonics, block, currents";
        s.send = SettingSpec::Send::Never;
        s.changesRows = true;
        s.bindable = false;
        s.help = "Adds the pins for harmonics, enable, block, and the measured currents, and the harmonic settings";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "o87p";
        s.label = "Pickup (O87P pu)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.3);
        s.low = 0.05; s.high = 5; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Lowest operate current that trips";
        s.step = 0.05;
        s.oldKeys = {"pickup"};
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "slp1";
        s.label = "Slope 1 (SLP1 pu)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.25);
        s.low = 0; s.high = 1; s.decimals = 2;
        s.oldKeys = {"slope1"};
        s.step = 0.05;
        s.send = SettingSpec::Send::Always;
        s.help = "First slope, as a part of the restraint current";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "irs1";
        s.label = "Knee Point (IRS1 pu)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.5);
        s.low = 0.5; s.high = 10; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Restraint current where the second slope begins";
        s.step = 0.1;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "slp2";
        s.label = "Slope 2 (SLP2 pu)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.6);
        s.low = 0; s.high = 1.5; s.decimals = 2;
        s.oldKeys = {"slope2"};
        s.step = 0.05;
        s.send = SettingSpec::Send::Always;
        s.help = "Second slope, for large currents that saturate the current transformers";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "slope_from";
        s.label = "Slope Starts At";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("Pickup"));
        s.choices = {"Pickup", "Zero"};
        s.help = "Where the first slope starts: Pickup (at o87p) or Zero";
        s.send = SettingSpec::Send::IfChanged; // so older firmware still takes the program
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "restraint_mode";
        s.label = "Restraint Current";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("Sum"));
        s.choices = {"Sum", "Half sum", "Average", "Largest"};
        s.help = "Restraint current: Sum, Half sum, Average, or Largest";
        s.send = SettingSpec::Send::IfChanged; // so older firmware still takes the program
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "u87p";
        s.label = "Unrestrained (U87P pu)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = 0; s.high = 1000; s.decimals = 3;
        s.special = "Off";
        s.help = "Pickup of the unrestrained trip. 0: off";
        s.send = SettingSpec::Send::IfChanged; // so older firmware still takes the program
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "harmonics";
        s.label = "2nd and 4th Harmonic";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("Block"));
        s.choices = {"Block", "Restrain"};
        s.send = SettingSpec::Send::IfChanged;
        s.sentWhen = morePins; // without the harmonic pins it has nothing to work with
        s.shown = morePins;
        s.help = "What the second and fourth harmonic do. Block: one above its ratio blocks the trip. Restrain: both raise the limit";
        e.settings << s;
    }
    for (const auto& [key, label, value, help] : {std::tuple{"second_ratio", "2nd Harmonic Ratio", 0.15, "Second harmonic, as a part of the operate current, that counts as inrush. 0: not used"},
                                                  std::tuple{"fourth_ratio", "4th Harmonic Ratio", 0.15, "The same for the fourth harmonic"},
                                                  std::tuple{"fifth_ratio", "5th Harmonic Ratio", 0.35, "The same for the fifth harmonic, which comes from too much voltage. It always blocks"}}) {
        SettingSpec s;
        s.key = key;
        s.label = label;
        s.value = value;
        s.low = 0; s.high = 10; s.decimals = 3;
        s.special = "Off";
        s.send = SettingSpec::Send::IfChanged;
        s.sentWhen = morePins;
        s.shown = morePins;
        s.help = help;
        e.settings << s;
    }
    e.anchor = "diff--diff_87-variable-arity-block-dynamic-n-input-dual-slope";
    return e;
}

ElementSpec dist_21_()
{
    ElementSpec e;
    e.type = "DIST_21";
    e.name = "Distance Relay (21)";
    e.title = "21 Distance Zone";
    e.category = "Protection & Control";
    e.standard = "ANSI 21";
    e.summary = "Mho transmission line impedance zone protection with directional security";
    e.helpSummary = "Mho impedance circle transmission line distance protection relay";
    e.details = "Calculates apparent impedance Z = V / I and operates if Z lies within the circular mho reach characteristic on the R-X complex impedance plane.";
    e.formula = "Apparent Z = V_c / I_c = R + jX\nMho circle: diameter from the origin to reach * exp(j * line_angle), shifted by offset * exp(j * offset_angle) while Offset_On.\nOperates if Z is inside the circle.";
    e.tags = {"protection", "distance", "21", "mho", "impedance"};
    e.color = QColor(198, 40, 40);
    e.priority = 65;
    e.aliases = {"LE_DIST_21"};
    e.inputs = {{"V", DataType::Complex, "Complex voltage phasor input (V_c)"},
                {"I", DataType::Complex, "Complex current phasor input (I_c)"},
                {"Offset_On", DataType::Boolean, "TRUE: the circle is shifted by the offset"}};
    e.outputs = {{"Trip", DataType::Boolean, "Distance zone trip command"}};
    {
        SettingSpec s;
        s.key = "reach";
        s.label = "Reach (Zone 1)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10.0);
        s.low = 0.1; s.high = 1000; s.decimals = 2;
        s.suffix = " Ohm";
        s.send = SettingSpec::Send::Always;
        s.help = "Impedance reach magnitude |Z| in Ohms primary/secondary";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "line_angle";
        s.label = "Line Angle";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(75.0);
        s.low = 0; s.high = 90; s.decimals = 2;
        s.suffix = " deg";
        s.send = SettingSpec::Send::Always;
        s.oldKeys = {"angle"};
        s.help = "Angle of the line impedance, and of the circle's diameter, in degrees";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "offset";
        s.label = "Offset";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -1000; s.high = 1000; s.decimals = 2;
        s.suffix = " Ohm";
        s.send = SettingSpec::Send::Always;
        s.help = "Reverse offset reach for directional mho lens";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "offset_angle";
        s.label = "Offset Angle";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(75.0);
        s.low = 0; s.high = 90; s.decimals = 2;
        s.suffix = " deg";
        s.send = SettingSpec::Send::Always;
        s.help = "Angle of the offset, in degrees";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "prefault_v_threshold";
        s.label = "Prefault V Thresh";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.5);
        s.low = 0; s.high = 2; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.step = 0.05;
        s.help = "Below this voltage magnitude, the voltage counts as collapsed by a fault, and the remembered one is used";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "prefault_duration_ms";
        s.label = "Prefault Duration";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(80);
        s.low = 0; s.high = 10000; s.decimals = 0;
        s.suffix = " ms";
        s.send = SettingSpec::Send::Always;
        s.oldKeys = {"delay_ms"};
        s.help = "How long the remembered voltage before the fault is used, in milliseconds";
        e.settings << s;
    }
    e.anchor = "dist_21---mho-distance-relay-with-prefault-voltage-memory";
    return e;
}

ElementSpec phase_comp_()
{
    ElementSpec e;
    e.type = "PHASE_COMP";
    e.name = "Phase Compensation (87T)";
    e.title = "87T Phase Comp";
    e.category = "Protection & Control";
    e.standard = "SEL Matrix";
    e.summary = "ANSI 87T 3-phase transformer phase-shift compensation matrix M(k)";
    e.helpName = "Phase Compensation";
    e.helpSummary = "Transformer vector group phase and zero-sequence compensation matrix";
    e.details = "Applies transformer vector group phase shifts (indices 1 to 12) to compensate for delta-wye winding angular shifts in differential protection.";
    e.tags = {"protection", "transformer", "phase", "compensation", "87t"};
    e.color = QColor(198, 40, 40);
    e.priority = 66;
    e.aliases = {"TRANSFORM_33", "TCOMP"};
    e.inputs = {{"A", DataType::Complex, "Phase A current of one winding"},
                {"B", DataType::Complex, "Phase B current"},
                {"C", DataType::Complex, "Phase C current"}};
    e.outputs = {{"A", DataType::Complex, "Compensated phase A current"},
                 {"B", DataType::Complex, "Compensated phase B current"},
                 {"C", DataType::Complex, "Compensated phase C current"}};
    {
        SettingSpec s;
        s.key = "compensation";
        s.label = "Compensation (1..12)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(6);
        s.low = 1; s.high = 12; s.decimals = 0;
        s.send = SettingSpec::Send::Always;
        s.help = "Compensation matrix index (1-12 matching SEL relay standards)";
        e.settings << s;
    }
    e.anchor = "phase_comp-variable-arity-block-3-in3-out-ansi-87t";
    return e;
}

} // namespace

void ElementSpecs::addMeasurement(QVector<ElementSpec>& specs)
{
    specs << pid_() << overcurrent_51_() << phasor_1p_() << phasor_3p_() << freq_est_() << sym_comp_() << diff_87_() << dist_21_() << phase_comp_();
}
