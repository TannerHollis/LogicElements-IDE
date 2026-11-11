#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerMathNodes()
{
    // =========================================================================
    // 5. Float Math & Comparators
    // =========================================================================
    registerNode("ADD")
        .name("Add (+)")
        .category("Math & Comparators")
        .description("Floating point addition: Out = A + B")
        .tags({"math", "float", "add", "plus"})
        .color(QColor(0, 150, 136))
        .priority(40)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AddNode(parent); })
        .build();

    registerNode("SUB")
        .name("Subtract (-)")
        .category("Math & Comparators")
        .description("Floating point subtraction: Out = A - B")
        .tags({"math", "float", "sub", "minus"})
        .color(QColor(0, 150, 136))
        .priority(41)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SubtractNode(parent); })
        .build();

    registerNode("MUL")
        .name("Multiply (*)")
        .category("Math & Comparators")
        .description("Floating point multiplication: Out = A * B")
        .tags({"math", "float", "mul", "times"})
        .color(QColor(0, 150, 136))
        .priority(42)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MultiplyNode(parent); })
        .build();

    registerNode("DIV")
        .name("Divide (/)")
        .category("Math & Comparators")
        .description("Floating point division: Out = A / B")
        .tags({"math", "float", "div", "divide"})
        .color(QColor(0, 150, 136))
        .priority(43)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DivideNode(parent); })
        .build();

    registerNode("NEG")
        .name("Negate (-x)")
        .category("Math & Comparators")
        .description("Invert numeric sign: Out = -In")
        .tags({"math", "float", "negate"})
        .color(QColor(0, 150, 136))
        .priority(44)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NegNode(parent); })
        .build();

    registerNode("ABS")
        .name("Absolute Value (|x|)")
        .category("Math & Comparators")
        .description("Magnitude of value: Out = fabsf(In)")
        .tags({"math", "float", "abs"})
        .color(QColor(0, 150, 136))
        .priority(45)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AbsNode(parent); })
        .build();

    registerNode("MIN")
        .name("Minimum")
        .category("Math & Comparators")
        .description("Select minimum value: Out = fminf(A, B)")
        .tags({"math", "float", "min"})
        .color(QColor(0, 150, 136))
        .priority(46)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MinNode(parent); })
        .build();

    registerNode("MAX")
        .name("Maximum")
        .category("Math & Comparators")
        .description("Select maximum value: Out = fmaxf(A, B)")
        .tags({"math", "float", "max"})
        .color(QColor(0, 150, 136))
        .priority(47)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MaxNode(parent); })
        .build();

    registerNode("CLAMP")
        .name("Clamp (Min..Max)")
        .category("Math & Comparators")
        .description("Restricts input value within Min and Max boundaries")
        .tags({"math", "float", "clamp", "limit"})
        .color(QColor(0, 150, 136))
        .priority(48)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ClampNode(parent); })
        .build();

    registerNode("SCALE")
        .name("Linear Scale")
        .category("Math & Comparators")
        .description("Maps input from [InMin..InMax] to [OutMin..OutMax]")
        .tags({"math", "float", "scale", "map"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ScaleNode(parent); })
        .build();

    registerNode("SQRT")
        .name("Square Root (√x)")
        .category("Math & Comparators")
        .description("Computes the principal square root of an input value: Out = sqrt(In)")
        .tags({"math", "float", "sqrt", "root", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SqrtNode(parent); })
        .build();

    registerNode("POW")
        .name("Power (xʸ)")
        .category("Math & Comparators")
        .description("Calculates base raised to power exponent: Out = pow(Base, Exp)")
        .tags({"math", "float", "pow", "power", "exponent", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PowNode(parent); })
        .build();

    registerNode("EXP")
        .name("Exponential (eˣ)")
        .category("Math & Comparators")
        .description("Computes the natural exponential function: Out = exp(In)")
        .tags({"math", "float", "exp", "exponential", "euler", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ExpNode(parent); })
        .build();

    registerNode("LOG")
        .name("Natural Logarithm (ln)")
        .category("Math & Comparators")
        .description("Computes the natural (base-e) logarithm: Out = ln(In)")
        .tags({"math", "float", "log", "ln", "logarithm", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LogNode(parent); })
        .build();

    registerNode("LOG10")
        .name("Common Logarithm (log₁₀)")
        .category("Math & Comparators")
        .description("Computes the common (base-10) logarithm: Out = log10(In)")
        .tags({"math", "float", "log10", "logarithm", "decibel", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Log10Node(parent); })
        .build();

    registerNode("SIN")
        .name("Sine (SIN)")
        .category("Math & Comparators")
        .description("Computes trigonometric sine of angle in radians: Out = sin(In)")
        .tags({"math", "trig", "sine", "sin", "trigonometry", "radians", "wave"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SinNode(parent); })
        .build();

    registerNode("COS")
        .name("Cosine (COS)")
        .category("Math & Comparators")
        .description("Computes trigonometric cosine of angle in radians: Out = cos(In)")
        .tags({"math", "trig", "cosine", "cos", "trigonometry", "radians", "wave"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CosNode(parent); })
        .build();

    registerNode("TAN")
        .name("Tangent (TAN)")
        .category("Math & Comparators")
        .description("Computes trigonometric tangent of angle in radians: Out = tan(In)")
        .tags({"math", "trig", "tangent", "tan", "trigonometry", "radians"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TanNode(parent); })
        .build();

    registerNode("ASIN")
        .name("Arcsine (ASIN)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric sine: Out = asin(In) in radians [-π/2, π/2]")
        .tags({"math", "trig", "asin", "arcsin", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AsinNode(parent); })
        .build();

    registerNode("ACOS")
        .name("Arccosine (ACOS)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric cosine: Out = acos(In) in radians [0, π]")
        .tags({"math", "trig", "acos", "arccos", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AcosNode(parent); })
        .build();

    registerNode("ATAN")
        .name("Arctangent (ATAN)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric tangent: Out = atan(In) in radians [-π/2, π/2]")
        .tags({"math", "trig", "atan", "arctan", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AtanNode(parent); })
        .build();

    registerNode("ATAN2")
        .name("Four-Quadrant Arctangent (ATAN2)")
        .category("Math & Comparators")
        .description("Computes four-quadrant arctangent of Y and X coordinates: Out = atan2(Y, X)")
        .tags({"math", "trig", "atan2", "angle", "phase", "trigonometry"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Atan2Node(parent); })
        .build();

    registerNode("FMA")
        .name("Fused Multiply-Add (FMA)")
        .category("Math & Comparators")
        .description("Computes fused multiply-accumulate with single rounding: Out = (A * B) + C")
        .tags({"math", "fma", "mac", "multiply", "add", "dsp", "fast"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FmaNode(parent); })
        .build();

    registerNode("FMS")
        .name("Fused Multiply-Subtract (FMS)")
        .category("Math & Comparators")
        .description("Computes fused multiply-subtract with single rounding: Out = C - (A * B)")
        .tags({"math", "fms", "multiply", "subtract", "dsp", "fast"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FmsNode(parent); })
        .build();

    registerNode("CMP_GT")
        .name("Greater Than (>)")
        .category("Math & Comparators")
        .description("Comparison: Out = A > B")
        .tags({"compare", "gt", "greater", "boolean"})
        .color(QColor(92, 107, 115))
        .priority(50)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpGtNode(parent); })
        .build();

    registerNode("CMP_LT")
        .name("Less Than (<)")
        .category("Math & Comparators")
        .description("Comparison: Out = A < B")
        .tags({"compare", "lt", "less", "boolean"})
        .color(QColor(92, 107, 115))
        .priority(51)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpLtNode(parent); })
        .build();

    registerNode("CMP_GE")
        .name("Greater Equal (>=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A >= B")
        .tags({"compare", "ge", "greater", "equal"})
        .color(QColor(92, 107, 115))
        .priority(52)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpGeNode(parent); })
        .build();

    registerNode("CMP_LE")
        .name("Less Equal (<=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A <= B")
        .tags({"compare", "le", "less", "equal"})
        .color(QColor(92, 107, 115))
        .priority(53)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpLeNode(parent); })
        .build();

    registerNode("CMP_EQ")
        .name("Equal (==)")
        .category("Math & Comparators")
        .description("Comparison: Out = A == B")
        .tags({"compare", "eq", "equal"})
        .color(QColor(92, 107, 115))
        .priority(54)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpEqNode(parent); })
        .build();

    registerNode("CMP_NE")
        .name("Not Equal (!=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A != B")
        .tags({"compare", "ne", "notequal"})
        .color(QColor(92, 107, 115))
        .priority(55)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpNeNode(parent); })
        .build();
}

// Note: Complex Math & Phasor elements (CADD, CSUB, CMUL, CDIV, COMPLEX2POLAR, COMPLEX2RECT,
// RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT) are registered in RegisterComplexNodes.cpp.
