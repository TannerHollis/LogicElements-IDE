#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerComplexNodes()
{
    // =========================================================================
    // Complex Math & Phasors
    // =========================================================================
    registerNode("CADD")
        .name("Complex Add (CADD)")
        .category("Complex Math & Phasors")
        .description("Complex addition: Out = A + B")
        .tags({"math", "complex", "add", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CAddNode(parent); })
        .build();

    registerNode("CSUB")
        .name("Complex Subtract (CSUB)")
        .category("Complex Math & Phasors")
        .description("Complex subtraction: Out = A - B")
        .tags({"math", "complex", "sub", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CSubNode(parent); })
        .build();

    registerNode("CMUL")
        .name("Complex Multiply (CMUL)")
        .category("Complex Math & Phasors")
        .description("Complex multiplication: Out = A * B")
        .tags({"math", "complex", "mul", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(3)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CMulNode(parent); })
        .build();

    registerNode("CDIV")
        .name("Complex Divide (CDIV)")
        .category("Complex Math & Phasors")
        .description("Complex division: Out = A / B")
        .tags({"math", "complex", "div", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(4)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CDivNode(parent); })
        .build();

    registerNode("COMPLEX2POLAR")
        .name("Complex to Polar")
        .category("Complex Math & Phasors")
        .description("Converts complex phasor to magnitude and angle floats")
        .tags({"complex", "polar", "conversion", "magnitude", "angle"})
        .color(QColor(230, 81, 0))
        .priority(5)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Complex2PolarNode(parent); })
        .build();

    registerNode("COMPLEX2RECT")
        .name("Complex to Rect")
        .category("Complex Math & Phasors")
        .description("Converts complex phasor to real and imaginary floats")
        .tags({"complex", "rect", "conversion", "real", "imag"})
        .color(QColor(230, 81, 0))
        .priority(6)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Complex2RectNode(parent); })
        .build();

    registerNode("RECT2COMPLEX")
        .name("Rect to Complex")
        .category("Complex Math & Phasors")
        .description("Constructs complex phasor from real and imaginary floats")
        .tags({"rect", "complex", "conversion", "real", "imag"})
        .color(QColor(230, 81, 0))
        .priority(7)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Rect2ComplexNode(parent); })
        .build();

    registerNode("POLAR2COMPLEX")
        .name("Polar to Complex")
        .category("Complex Math & Phasors")
        .description("Constructs complex phasor from magnitude and angle floats")
        .tags({"polar", "complex", "conversion", "magnitude", "angle"})
        .color(QColor(230, 81, 0))
        .priority(8)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Polar2ComplexNode(parent); })
        .build();

    registerNode("RECT2POLAR")
        .name("Rect to Polar")
        .category("Complex Math & Phasors")
        .description("Converts rectangular coordinates (Real, Imag) to polar (Mag, Ang)")
        .tags({"rect", "polar", "conversion", "coordinates"})
        .color(QColor(230, 81, 0))
        .priority(9)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Rect2PolarNode(parent); })
        .build();

    registerNode("POLAR2RECT")
        .name("Polar to Rect")
        .category("Complex Math & Phasors")
        .description("Converts polar coordinates (Mag, Ang) to rectangular (Real, Imag)")
        .tags({"polar", "rect", "conversion", "coordinates"})
        .color(QColor(230, 81, 0))
        .priority(10)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Polar2RectNode(parent); })
        .build();

    registerNode("PHASOR_SHIFT")
        .name("Phasor Shift")
        .category("Complex Math & Phasors")
        .description("Phase angle rotation of rectangular coordinate phasor by Delta radians")
        .tags({"phasor", "shift", "rotation", "angle"})
        .color(QColor(230, 81, 0))
        .priority(11)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PhasorShiftNode(parent); })
        .build();
}
