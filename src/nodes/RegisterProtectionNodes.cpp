#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerProtectionNodes()
{
    // =========================================================================
    // Protection & Control Relays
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

    registerNode("DIRECTIONAL_67")
        .name("Fault Direction (67)")
        .category("Protection & Control")
        .description("Tells whether a fault is in front of or behind the relay, from an impedance or an angle")
        .tags({"protection", "relay", "directional", "67", "32", "forward", "reverse", "polarizing"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DirectionalNode(parent); })
        .build();

    registerNode("RECLOSE_79")
        .name("Reclosing Relay (79)")
        .category("Protection & Control")
        .description("Closes a breaker again after a trip, with up to eight shots, then goes to lockout")
        .tags({"protection", "relay", "reclose", "recloser", "autoreclose", "79", "shot", "lockout", "breaker"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RecloseNode(parent); })
        .build();

    registerNode("BREAKER_FAILURE_50BF")
        .name("Breaker Failure (50BF)")
        .category("Protection & Control")
        .description("Trips the breakers around one that got a trip and didn't open in time")
        .tags({"protection", "relay", "breaker failure", "50bf", "bf", "backup", "retrip", "breaker"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BreakerFailureNode(parent); })
        .build();

    registerNode("DISTANCE_21")
        .name("Distance (21)")
        .category("Protection & Control")
        .description("One distance zone for a line: all six fault loops, with mho circles, quadrilaterals, or both")
        .tags({"protection", "relay", "distance", "21", "impedance", "mho", "quadrilateral", "quad", "zone", "line", "k0"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DistanceNode(parent); })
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
}
