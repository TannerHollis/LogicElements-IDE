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
