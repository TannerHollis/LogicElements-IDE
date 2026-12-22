#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"
#include "../elements/CodeBlockNode.h"

void NodeFactory::registerDspNodes()
{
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
