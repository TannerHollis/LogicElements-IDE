#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"
#include "../elements/CodeBlockNode.h"

void NodeFactory::registerDspNodes()
{
    // =========================================================================
    // 6. Protection & Control Relays
    // =========================================================================
    registerNode("OVERCURRENT_51")
        .name("Inverse Overcurrent (51)")
        .category("Protection & Control")
        .description("ANSI/IEEE 51 inverse-time complex phasor overcurrent trip element")
        .tags({"protection", "relay", "overcurrent", "51", "trip", "directional"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new OvercurrentNode(parent); })
        .build();

    registerNode("PHASOR_1P")
        .name("1P Phasor Extraction")
        .category("Protection & Control")
        .description("DFT sliding window phasor magnitude and angle extraction")
        .tags({"protection", "phasor", "dft", "rms", "angle"})
        .color(QColor(198, 40, 40))
        .priority(62)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Phasor1PNode(parent); })
        .build();

    registerNode("PHASOR_3P")
        .name("3P Phasor Extraction")
        .category("Protection & Control")
        .description("Three-phase DFT sliding window dynamic phasor extractor")
        .tags({"protection", "phasor", "3-phase", "dft", "rms", "angle"})
        .color(QColor(198, 40, 40))
        .priority(62)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Phasor3PNode(parent); })
        .build();

    registerNode("FREQ_EST")
        .name("Frequency Estimator (81)")
        .category("Protection & Control")
        .description("ANSI 81 fundamental frequency tracker with hysteresis and zero-crossing interpolation")
        .tags({"protection", "frequency", "estimator", "81", "zero-crossing"})
        .color(QColor(198, 40, 40))
        .priority(66)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FreqEstNode(parent); })
        .build();

    registerNode("SYM_COMP")
        .name("Symmetrical Components")
        .category("Protection & Control")
        .description("Fortescue transformation yielding Positive, Negative, and Zero sequence")
        .tags({"protection", "symmetrical", "fortescue", "sequence"})
        .color(QColor(198, 40, 40))
        .priority(63)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SymCompNode(parent); })
        .build();

    registerNode("DIFF_87")
        .name("Percentage Differential (87)")
        .category("Protection & Control")
        .description("SEL-style dual-slope percentage restrained differential element")
        .tags({"protection", "differential", "87", "transformer", "bus"})
        .color(QColor(198, 40, 40))
        .priority(64)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Diff87Node(parent); })
        .build();

    registerNode("DIST_21")
        .name("Distance Relay (21)")
        .category("Protection & Control")
        .description("Mho transmission line impedance zone protection with directional security")
        .tags({"protection", "distance", "21", "mho", "impedance"})
        .color(QColor(198, 40, 40))
        .priority(65)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Dist21Node(parent); })
        .build();

    registerNode("PHASE_COMP")
        .name("Phase Compensation (87T)")
        .category("Protection & Control")
        .description("ANSI 87T 3-phase transformer phase-shift compensation matrix M(k)")
        .tags({"protection", "transformer", "phase", "compensation", "87t"})
        .color(QColor(198, 40, 40))
        .priority(66)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PhaseCompNode(parent); })
        .build();

    // =========================================================================
    // 8. Digital Signal Processing (DSP & Filtering)
    // =========================================================================
    registerNode("LPF")
        .name("Low-Pass Filter (LPF)")
        .category("DSP & Filtering")
        .description("Single-pole exponential moving average (EWMA) digital low-pass filter")
        .tags({"dsp", "filter", "lpf", "ewma", "analog", "smooth", "adc"})
        .color(QColor(0, 150, 136))
        .priority(80)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LpfNode(parent); })
        .build();

    registerNode("BIQUAD")
        .name("Biquad IIR Filter")
        .category("DSP & Filtering")
        .description("2nd-order Direct Form II Biquad IIR filter (Butterworth, Notch, Bandpass)")
        .tags({"dsp", "filter", "biquad", "iir", "notch", "butterworth", "second-order"})
        .color(QColor(0, 150, 136))
        .priority(81)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BiquadNode(parent); })
        .build();

    registerNode("FIR_FILTER")
        .name("FIR Filter")
        .category("DSP & Filtering")
        .description("Variable-length Finite Impulse Response filter with windowed-sinc synthesis")
        .tags({"dsp", "filter", "fir", "convolution", "taps", "window", "sinc", "lowpass", "bandpass"})
        .color(QColor(0, 150, 136))
        .priority(82)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FirFilterNode(parent); })
        .build();

    registerNode("MOVING_AVG")
        .name("Moving Average")
        .category("DSP & Filtering")
        .description("N-tap sliding window finite impulse boxcar averaging filter")
        .tags({"dsp", "filter", "moving_avg", "average", "window", "fir", "smooth"})
        .color(QColor(0, 150, 136))
        .priority(82)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MovingAvgNode(parent); })
        .build();

    registerNode("RATE_LIMITER")
        .name("Rate Limiter (Slew)")
        .category("DSP & Filtering")
        .description("Limits maximum rising and falling rate-of-change per scan cycle")
        .tags({"dsp", "filter", "rate", "limiter", "slew", "ramp", "softstart"})
        .color(QColor(0, 150, 136))
        .priority(83)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RateLimiterNode(parent); })
        .build();

    registerNode("DEADBAND")
        .name("Deadband Filter")
        .category("DSP & Filtering")
        .description("Suppresses sensor noise and jitter within a configurable threshold band")
        .tags({"dsp", "filter", "deadband", "threshold", "noise", "hysteresis", "center"})
        .color(QColor(0, 150, 136))
        .priority(84)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DeadbandNode(parent); })
        .build();

    registerNode("WASHOUT")
        .name("Washout Filter")
        .category("DSP & Filtering")
        .description("High-pass derivative filter blocking DC while transmitting fast transients")
        .tags({"dsp", "filter", "washout", "highpass", "derivative", "transient"})
        .color(QColor(0, 150, 136))
        .priority(85)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new WashoutNode(parent); })
        .build();

    registerNode("PEAK_DETECTOR")
        .name("Peak Detector (Envelope)")
        .category("DSP & Filtering")
        .description("Tracks signal peak envelope with instantaneous attack and exponential decay")
        .tags({"dsp", "filter", "peak", "envelope", "detector", "decay", "amplitude"})
        .color(QColor(0, 150, 136))
        .priority(86)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PeakDetectorNode(parent); })
        .build();

    registerNode("RMS")
        .name("True RMS Meter")
        .category("DSP & Filtering")
        .description("Computes true root-mean-square magnitude over a sliding sample window")
        .tags({"dsp", "filter", "rms", "truerms", "ac", "power", "vibration", "meter"})
        .color(QColor(0, 150, 136))
        .priority(87)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RmsNode(parent); })
        .build();

    registerNode("MEDIAN_FILTER")
        .name("Median Filter")
        .category("DSP & Filtering")
        .description("Non-linear rank-order filter for spike, glitch, and impulse noise rejection")
        .tags({"dsp", "filter", "median", "spike", "glitch", "noise", "rank"})
        .color(QColor(0, 150, 136))
        .priority(88)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MedianFilterNode(parent); })
        .build();

    registerNode("DERIVATIVE")
        .name("Filtered Derivative")
        .category("DSP & Filtering")
        .description("Computes smoothed numerical rate of change (dx/dt) with low-pass roll-off")
        .tags({"dsp", "filter", "derivative", "rate", "slope", "dxdt", "velocity"})
        .color(QColor(0, 150, 136))
        .priority(89)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DerivativeNode(parent); })
        .build();

    registerNode("ZERO_CROSSING")
        .name("Zero Crossing Detector")
        .category("DSP & Filtering")
        .description("Frequency and period counter detecting bipolar waveform transitions with hysteresis")
        .tags({"dsp", "filter", "zero_crossing", "frequency", "counter", "tachometer", "period", "hz"})
        .color(QColor(0, 150, 136))
        .priority(90)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ZeroCrossingNode(parent); })
        .build();

    registerNode("PID")
        .name("PID Controller")
        .category("DSP & Filtering")
        .description("Proportional-Integral-Derivative closed loop feedback controller")
        .tags({"dsp", "control", "pid", "feedback", "analog"})
        .color(QColor(0, 150, 136))
        .priority(91)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PidNode(parent); })
        .build();

    // =========================================================================
    // 9. Data Processing
    // =========================================================================
    registerNode("LUT_1D")
        .name("1D Lookup Table")
        .category("Data Processing")
        .description("Piecewise linear interpolation table for non-linear sensor curves and calibration")
        .tags({"data", "table", "lut", "interpolation", "linear", "calibration", "curve"})
        .color(QColor(69, 90, 100))
        .priority(91)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Lut1DNode(parent); })
        .build();

    registerNode("TOTALIZER")
        .name("Rate Totalizer")
        .category("Data Processing")
        .description("High-precision trapezoidal numerical integrator for volume, flow, and energy accumulation")
        .tags({"data", "totalizer", "integrator", "flow", "energy", "accumulation", "kwh", "gallons"})
        .color(QColor(69, 90, 100))
        .priority(92)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TotalizerNode(parent); })
        .build();

    registerNode("MIN_MAX_HOLD")
        .name("Min / Max Peak Hold")
        .category("Data Processing")
        .description("Captures and holds running minimum, maximum, or span across scan cycles with reset")
        .tags({"data", "min", "max", "hold", "span", "peak", "envelope", "tracking"})
        .color(QColor(69, 90, 100))
        .priority(93)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MinMaxHoldNode(parent); })
        .build();

    // =========================================================================
    // Embedded Code
    // =========================================================================
    registerNode("HDL_BLOCK")
        .name("HDL Block")
        .category("Embedded Code")
        .description("Hardware description language block synthesizing deterministically to logic gates, arithmetic, MUX, and state registers (wire/reg)")
        .tags({"hdl", "wire", "reg", "verilog", "code", "block", "c-style", "algorithm", "embedded", "hardware", "deterministic"})
        .color(QColor(40, 53, 147))
        .priority(99)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CodeBlockNode(parent, "HDL_BLOCK"); })
        .build();

    // Backward-compatible alias for legacy projects
    registerNode("CODE_BLOCK")
        .name("Code Block (HDL)")
        .category("Embedded Code")
        .description("Legacy alias for HDL Block, synthesizing deterministically to hardware logic and registers")
        .tags({"code", "c", "c-style", "hdl", "script", "algorithm", "embedded", "block"})
        .color(QColor(40, 53, 147))
        .priority(100)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CodeBlockNode(parent, "CODE_BLOCK"); })
        .build();
}
