#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerLogicNodes()
{
    // =========================================================================
    // 2. Combinational Logic
    // =========================================================================







    // =========================================================================
    // 3. Latches & Triggers
    // =========================================================================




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
