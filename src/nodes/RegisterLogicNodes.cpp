#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerLogicNodes()
{
    // =========================================================================
    // 2. Combinational Logic
    // =========================================================================
    registerNode("AND")
        .name("AND Gate")
        .category("Combinational Logic")
        .description("Logical AND: Out = A && B")
        .tags({"logic", "gate", "boolean", "and"})
        .color(QColor(30, 136, 229))
        .priority(10)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AndNode(parent); })
        .build();

    registerNode("OR")
        .name("OR Gate")
        .category("Combinational Logic")
        .description("Logical OR: Out = A || B")
        .tags({"logic", "gate", "boolean", "or"})
        .color(QColor(30, 136, 229))
        .priority(11)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new OrNode(parent); })
        .build();

    registerNode("NOT")
        .name("NOT Gate")
        .category("Combinational Logic")
        .description("Logical NOT inverter: Out = !In")
        .tags({"logic", "gate", "boolean", "not", "inverter"})
        .color(QColor(30, 136, 229))
        .priority(12)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NotNode(parent); })
        .build();

    registerNode("XOR")
        .name("XOR Gate")
        .category("Combinational Logic")
        .description("Logical Exclusive-OR: Out = A ^ B")
        .tags({"logic", "gate", "boolean", "xor"})
        .color(QColor(30, 136, 229))
        .priority(13)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new XorNode(parent); })
        .build();

    registerNode("NAND")
        .name("NAND Gate")
        .category("Combinational Logic")
        .description("Logical NAND: Out = !(A && B)")
        .tags({"logic", "gate", "boolean", "nand"})
        .color(QColor(30, 136, 229))
        .priority(14)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NandNode(parent); })
        .build();

    registerNode("NOR")
        .name("NOR Gate")
        .category("Combinational Logic")
        .description("Logical NOR: Out = !(A || B)")
        .tags({"logic", "gate", "boolean", "nor"})
        .color(QColor(30, 136, 229))
        .priority(15)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NorNode(parent); })
        .build();

    registerNode("MUX")
        .name("Multiplexer (MUX)")
        .category("Combinational Logic")
        .description("Digital 2-to-1 Multiplexer: Out = Sel ? B : A")
        .tags({"logic", "multiplexer", "mux", "select"})
        .color(QColor(30, 136, 229))
        .priority(16)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MuxNode(parent); })
        .build();

    // =========================================================================
    // 3. Latches & Triggers
    // =========================================================================
    registerNode("RTRIG")
        .name("Rising Edge (RTRIG)")
        .category("Latches & Triggers")
        .description("Generates single-cycle pulse on 0 -> 1 low-to-high transition")
        .tags({"edge", "pulse", "rising", "rtrig", "trigger"})
        .color(QColor(142, 36, 170))
        .priority(20)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RTrigNode(parent); })
        .build();

    registerNode("FTRIG")
        .name("Falling Edge (FTRIG)")
        .category("Latches & Triggers")
        .description("Generates single-cycle pulse on 1 -> 0 high-to-low transition")
        .tags({"edge", "pulse", "falling", "ftrig", "trigger"})
        .color(QColor(142, 36, 170))
        .priority(21)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FTrigNode(parent); })
        .build();

    registerNode("EVENT_REC_TRIG")
        .name("Event Recorder Trigger")
        .category("Latches & Triggers")
        .description("Trigger block activating Multi-Level Event Recorder capture on configured edge condition")
        .tags({"event", "recorder", "trigger", "oscillography", "capture", "fault"})
        .color(QColor(0, 150, 136))
        .priority(22)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new EventRecTriggerNode(parent); })
        .build();

    registerNode("Latch")
        .name("Latch (SR / RS)")
        .category("Latches & Triggers")
        .description("Set-Reset bistable multivibrator with configurable Reset or Set dominance")
        .tags({"latch", "flipflop", "sr", "rs", "memory", "bistable", "set", "reset"})
        .color(QColor(142, 36, 170))
        .priority(22)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LatchNode(parent); })
        .build();

    // =========================================================================
    // 4. Timers and Counters
    // =========================================================================
    registerNode("TON")
        .name("On-Delay Timer (TON)")
        .category("Timers & Counters")
        .description("Delays turning on output for preset duration PT after input activates")
        .tags({"timer", "ton", "delay", "time", "clock"})
        .color(QColor(239, 108, 0))
        .priority(30)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TonNode(parent); })
        .build();

    registerNode("TOF")
        .name("Off-Delay Timer (TOF)")
        .category("Timers & Counters")
        .description("Holds output high for preset duration PT after input deactivates")
        .tags({"timer", "tof", "offdelay", "time", "clock"})
        .color(QColor(239, 108, 0))
        .priority(31)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TofNode(parent); })
        .build();

    registerNode("TP")
        .name("Pulse Timer (TP)")
        .category("Timers & Counters")
        .description("Generates fixed duration pulse PT when triggered")
        .tags({"timer", "tp", "pulse", "monostable"})
        .color(QColor(239, 108, 0))
        .priority(32)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TpNode(parent); })
        .build();

    registerNode("CTU")
        .name("Count Up (CTU)")
        .category("Timers & Counters")
        .description("Increments accumulator on rising edge of CU up to PV")
        .tags({"counter", "ctu", "up", "count"})
        .color(QColor(239, 108, 0))
        .priority(33)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtuNode(parent); })
        .build();

    registerNode("CTD")
        .name("Count Down (CTD)")
        .category("Timers & Counters")
        .description("Decrements accumulator on rising edge of CD down from PV")
        .tags({"counter", "ctd", "down", "count"})
        .color(QColor(239, 108, 0))
        .priority(34)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtdNode(parent); })
        .build();

    registerNode("CTUD")
        .name("Count Up/Down (CTUD)")
        .category("Timers & Counters")
        .description("Bidirectional up/down counter with both CU and CD inputs")
        .tags({"counter", "ctud", "updown", "count"})
        .color(QColor(239, 108, 0))
        .priority(35)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtudNode(parent); })
        .build();
}
