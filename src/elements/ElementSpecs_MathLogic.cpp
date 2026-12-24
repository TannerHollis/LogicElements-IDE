#include "stdafx.h"
#include "ElementSpec.h"
#include "../compiler/ElementExpansion.h"

// Made from the IDE as it was, then kept by hand

namespace {

/** A gate has as many inputs as it says, 2 to 32. Without a number of its own, it keeps those it has */
void gatePins(const ElementData& gate, QVector<PinSpec>& inputs, QVector<PinSpec>&)
{
    const int count = gate.getRawProperty("input_count").toInt();
    if (count < 2 || count > 32) return;
    if (count < inputs.size()) inputs.resize(count);
    for (int k = static_cast<int>(inputs.size()); k < count; ++k) inputs.append({k < 26 ? QString(QChar('A' + k)) : QString("In%1").arg(k), DataType::Boolean});
}

/** Arithmetic works with one data type, on all its pins */
void arithmeticPins(const ElementData& element, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs)
{
    bool chosen = false;
    const auto type = static_cast<DataType>(element.getRawProperty("dataType").toInt(&chosen));
    if (!chosen) return;
    for (PinSpec& pin : inputs) pin.type = type;
    for (PinSpec& pin : outputs) pin.type = type;
}

/** The data type of all pins of an arithmetic element. The operation, which changes the element, is a row of its own */
SettingSpec arithmeticType()
{
    SettingSpec s;
    s.key = "dataType";
    s.label = "Data Type";
    s.kind = SettingSpec::Kind::Word;
    s.choices = {"Float (32-bit Floating Point)", "Integer (Whole Number)"};
    s.choiceValues = {static_cast<int>(DataType::Float), static_cast<int>(DataType::Integer)};
    s.value = static_cast<int>(DataType::Float);
    s.stored = false;
    s.send = SettingSpec::Send::Never; // the compiler goes by the pins
    s.changesRows = true;
    s.bindable = false;
    s.help = "Data type of the pins: Float or Integer";
    s.docDefault = "Float";
    s.through(&NodeBase::arithmeticDataType, &NodeBase::setArithmeticDataType);
    return s;
}

/** Turns the result of a gate around */
SettingSpec invertedOutput()
{
    SettingSpec s;
    s.key = "invertOut";
    s.label = "Invert Output";
    s.kind = SettingSpec::Kind::Check;
    s.checkText = "Invert Result";
    s.value = false;
    s.stored = false;
    s.send = SettingSpec::Send::Never; // the compiler gets the opposite gate
    s.help = "Turns the result around";
    return s;
}

SettingSpec inputCount()
{
    SettingSpec s;
    s.key = "input_count";
    s.label = "Input Count (2..16)";
    s.decimals = 0;
    s.low = 2;
    s.high = 16;
    s.value = 2;
    s.send = SettingSpec::Send::Never; // the compiler goes by the wires
    s.help = "Number of inputs";
    s.through(&NodeBase::gateInputCount, &NodeBase::setGateInputCount);
    return s;
}

ElementSpec add_()
{
    ElementSpec e;
    e.type = "ADD";
    e.name = "Add (+)";
    e.title = "ADD (+)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Floating point addition: Out = A + B";
    e.helpName = "Add (ADD)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Addition of two numeric operands (a + b)";
    e.tags = {"math", "float", "add", "plus"};
    e.color = QColor(0, 150, 136);
    e.symbol = "+";
    e.priority = 40;
    e.inputs = {{"A", DataType::Float, "First addend", {}, "Float/Int"},
                   {"B", DataType::Float, "Second addend", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Sum (a + b)", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec sub_()
{
    ElementSpec e;
    e.type = "SUB";
    e.nodeType = "SUBTRACT";
    e.name = "Subtract (-)";
    e.title = "SUB (-)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Floating point subtraction: Out = A - B";
    e.helpName = "Subtract (SUB)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Subtraction of two numeric operands (a - b)";
    e.tags = {"math", "float", "sub", "minus"};
    e.color = QColor(0, 150, 136);
    e.symbol = "−";
    e.priority = 41;
    e.inputs = {{"A", DataType::Float, "Minuend", {}, "Float/Int"},
                   {"B", DataType::Float, "Subtrahend", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Difference (a - b)", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec mul_()
{
    ElementSpec e;
    e.type = "MUL";
    e.nodeType = "MULTIPLY";
    e.name = "Multiply (*)";
    e.title = "MUL (*)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Floating point multiplication: Out = A * B";
    e.helpName = "Multiply (MUL)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Multiplication of two numeric operands (a * b)";
    e.tags = {"math", "float", "mul", "times"};
    e.color = QColor(0, 150, 136);
    e.symbol = "×";
    e.priority = 42;
    e.inputs = {{"A", DataType::Float, "Multiplicand", {}, "Float/Int"},
                   {"B", DataType::Float, "Multiplier", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Product (a * b)", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec div_()
{
    ElementSpec e;
    e.type = "DIV";
    e.nodeType = "DIVIDE";
    e.name = "Divide (/)";
    e.title = "DIV (/)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Floating point division: Out = A / B";
    e.helpName = "Divide (DIV)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Division of two numeric operands (a / b) with zero-division safeguard";
    e.tags = {"math", "float", "div", "divide"};
    e.color = QColor(0, 150, 136);
    e.symbol = "÷";
    e.priority = 43;
    e.inputs = {{"A", DataType::Float, "Numerator", {}, "Float/Int"},
                   {"B", DataType::Float, "Denominator", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Quotient (a / b)", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec min_()
{
    ElementSpec e;
    e.type = "MIN";
    e.name = "Minimum";
    e.title = "MIN";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Select minimum value: Out = fminf(A, B)";
    e.helpName = "Minimum (MIN)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Returns the smaller of two numeric operands";
    e.formula = "out = min(a, b)";
    e.tags = {"math", "float", "min"};
    e.color = QColor(0, 150, 136);
    e.priority = 46;
    e.inputs = {{"A", DataType::Float, "First operand", {}, "Float/Int"},
                   {"B", DataType::Float, "Second operand", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Minimum of a and b", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec max_()
{
    ElementSpec e;
    e.type = "MAX";
    e.name = "Maximum";
    e.title = "MAX";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Select maximum value: Out = fmaxf(A, B)";
    e.helpName = "Maximum (MAX)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Returns the larger of two numeric operands";
    e.formula = "out = max(a, b)";
    e.tags = {"math", "float", "max"};
    e.color = QColor(0, 150, 136);
    e.priority = 47;
    e.inputs = {{"A", DataType::Float, "First operand", {}, "Float/Int"},
                   {"B", DataType::Float, "Second operand", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Maximum of a and b", {}, "Float/Int"}};
    e.pinsOf = arithmeticPins;
    e.settings << arithmeticType();
    return e;
}

ElementSpec neg_()
{
    ElementSpec e;
    e.type = "NEG";
    e.name = "Negate (-x)";
    e.title = "NEG (-x)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Invert numeric sign: Out = -In";
    e.helpName = "Negate (NEG)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Arithmetic negation of a numeric value (unary minus)";
    e.formula = "out = -in";
    e.tags = {"math", "float", "negate"};
    e.color = QColor(0, 150, 136);
    e.symbol = "±";
    e.priority = 44;
    e.inputs = {{"In", DataType::Float, "Value to negate", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Negated result (-in)", {}, "Float/Int"}};
    return e;
}

ElementSpec abs_()
{
    ElementSpec e;
    e.type = "ABS";
    e.name = "Absolute Value (|x|)";
    e.title = "ABS (|x|)";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Magnitude of value: Out = fabsf(In)";
    e.helpName = "Absolute Value (ABS)";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Computes the absolute (unsigned magnitude) value of a numeric input";
    e.formula = "out = |in|";
    e.tags = {"math", "float", "abs"};
    e.color = QColor(0, 150, 136);
    e.symbol = "|x|";
    e.priority = 45;
    e.inputs = {{"In", DataType::Float, "Input value (positive or negative)", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Float, "Absolute magnitude of in", {}, "Float/Int"}};
    return e;
}

ElementSpec clamp_()
{
    ElementSpec e;
    e.type = "CLAMP";
    e.aliases = {"LE_CLAMP"};
    e.name = "Clamp (Min..Max)";
    e.title = "CLAMP";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Restricts input value within Min and Max boundaries";
    e.helpName = "Clamp / Limiter";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Restricts an input value within configurable lower and upper bounds";
    e.details = "A wired Min or Max pin wins over the limit in the inspector.";
    e.formula = "out = min(max(in, min_val), max_val)";
    e.tags = {"math", "float", "clamp", "limit"};
    e.color = QColor(0, 150, 136);
    e.priority = 48;
    e.expand = expandClamp;
    e.inputs = {{"In", DataType::Float, "Input value to bound"},
                   {"Min", DataType::Float, "Optional lower bound"},
                   {"Max", DataType::Float, "Optional upper bound"}};
    e.outputs = {{"Out", DataType::Float, "Clamped result"}};
    {
        SettingSpec s;
        s.key = "min_val";
        s.label = "Min Limit";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.json = "min";
        s.send = SettingSpec::Send::Always;
        s.help = "Lower clamping bound";
        s.docName = "min_val";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "max_val";
        s.label = "Max Limit";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(100.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.json = "max";
        s.send = SettingSpec::Send::Always;
        s.help = "Upper clamping bound";
        s.docName = "max_val";
        e.settings << s;
    }
    return e;
}

ElementSpec scale_()
{
    ElementSpec e;
    e.type = "SCALE";
    e.aliases = {"LE_SCALE"};
    e.name = "Linear Scale";
    e.title = "SCALE";
    e.category = "Math & Comparators";
    e.standard = "Math";
    e.summary = "Maps input from [InMin..InMax] to [OutMin..OutMax]";
    e.helpName = "Linear Scaler";
    e.helpCategory = "Arithmetic";
    e.helpSummary = "Linear interpolation mapping from [in_min, in_max] to [out_min, out_max]";
    e.details = "A wired range pin wins over the value in the inspector. With Clamp to Output Range, the result stays between out_min and out_max. If in_min and in_max are equal, the result is out_min.";
    e.formula = "out = out_min + (x - in_min) * (out_max - out_min) / (in_max - in_min)";
    e.tags = {"math", "float", "scale", "map"};
    e.color = QColor(0, 150, 136);
    e.priority = 49;
    e.expand = expandScale;
    e.inputs = {{"In", DataType::Float, "Input raw value to scale"},
                   {"InMin", DataType::Float, "Optional input range", "InMin, InMax", {}},
                   {"InMax", DataType::Float, {}},
                   {"OutMin", DataType::Float, "Optional output range", "OutMin, OutMax", {}},
                   {"OutMax", DataType::Float, {}}};
    e.outputs = {{"Out", DataType::Float, "Scaled engineering unit output"}};
    {
        SettingSpec s;
        s.key = "in_min";
        s.label = "In Min";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.help = "Input domain minimum (e.g. 0)";
        s.send = SettingSpec::Send::IfSet;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "in_max";
        s.label = "In Max";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(100.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.help = "Input domain maximum (e.g. 4095 for 12-bit ADC)";
        s.send = SettingSpec::Send::IfSet;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "out_min";
        s.label = "Out Min";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.help = "Output range minimum (e.g. 0.0 A)";
        s.send = SettingSpec::Send::IfSet;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "out_max";
        s.label = "Out Max";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1000.0);
        s.low = -1000000; s.high = 1000000; s.decimals = 2;
        s.help = "Output range maximum (e.g. 100.0 A)";
        s.send = SettingSpec::Send::IfSet;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "clamp";
        s.label = "Clamp";
        s.kind = SettingSpec::Kind::Check;
        s.value = true;
        s.stored = false;
        s.checkText = "Clamp to Output Range";
        s.send = SettingSpec::Send::Always;
        s.help = "Keeps the result within the output range";
        s.docDefault = "true";
        e.settings << s;
    }
    return e;
}

ElementSpec sqrt_()
{
    ElementSpec e;
    e.type = "SQRT";
    e.name = "Square Root (\xE2\x88\x9Ax)";
    e.title = "SQRT (\xC3\xA2\xCB\x86\xC5\xA1x)";
    e.category = "Math & Comparators";
    e.standard = "Math / Real";
    e.summary = "Computes the principal square root of an input value: Out = sqrt(In)";
    e.helpName = "Square Root";
    e.helpSummary = "Computes the square root of the input signal";
    e.details = "Calculates the positive square root of the real floating-point input. For negative inputs, returns NaN or 0 depending on runtime configuration.";
    e.formula = "out = sqrt(in)";
    e.tags = {"math", "float", "sqrt", "root", "algebra"};
    e.color = QColor(0, 150, 136);
    e.symbol = "√";
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Input value (>= 0)"}};
    e.outputs = {{"Out", DataType::Float, "Square root of input"}};
    return e;
}

ElementSpec sin_()
{
    ElementSpec e;
    e.type = "SIN";
    e.name = "Sine (SIN)";
    e.title = "SIN";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes trigonometric sine of angle in radians: Out = sin(In)";
    e.helpName = "Sine";
    e.helpSummary = "Trigonometric sine function";
    e.details = "Computes the sine of the input angle in radians.";
    e.formula = "out = sin(in)";
    e.tags = {"math", "trig", "sine", "sin", "trigonometry", "radians", "wave"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Angle in radians"}};
    e.outputs = {{"Out", DataType::Float, "Sine value in range [-1.0, 1.0]"}};
    return e;
}

ElementSpec cos_()
{
    ElementSpec e;
    e.type = "COS";
    e.name = "Cosine (COS)";
    e.title = "COS";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes trigonometric cosine of angle in radians: Out = cos(In)";
    e.helpName = "Cosine";
    e.helpSummary = "Trigonometric cosine function";
    e.details = "Computes the cosine of the input angle in radians.";
    e.formula = "out = cos(in)";
    e.tags = {"math", "trig", "cosine", "cos", "trigonometry", "radians", "wave"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Angle in radians"}};
    e.outputs = {{"Out", DataType::Float, "Cosine value in range [-1.0, 1.0]"}};
    return e;
}

ElementSpec tan_()
{
    ElementSpec e;
    e.type = "TAN";
    e.name = "Tangent (TAN)";
    e.title = "TAN";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes trigonometric tangent of angle in radians: Out = tan(In)";
    e.helpName = "Tangent";
    e.helpSummary = "Trigonometric tangent function";
    e.details = "Computes the tangent of the input angle in radians.";
    e.formula = "out = tan(in) = sin(in) / cos(in)";
    e.tags = {"math", "trig", "tangent", "tan", "trigonometry", "radians"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Angle in radians"}};
    e.outputs = {{"Out", DataType::Float, "Tangent value"}};
    return e;
}

ElementSpec asin_()
{
    ElementSpec e;
    e.type = "ASIN";
    e.name = "Arcsine (ASIN)";
    e.title = "ASIN";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes inverse trigonometric sine: Out = asin(In) in radians [-\xCF\x80/2, \xCF\x80/2]";
    e.helpName = "Arcsine";
    e.helpSummary = "Inverse trigonometric sine (arcsine)";
    e.details = "Computes the principal value of the arc sine of in, producing radians in [-pi/2, pi/2]. Input must be in [-1.0, 1.0].";
    e.formula = "out = asin(in)";
    e.tags = {"math", "trig", "asin", "arcsin", "trigonometry", "inverse"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Value in range [-1.0, 1.0]"}};
    e.outputs = {{"Out", DataType::Float, "Angle in radians [-pi/2, +pi/2]"}};
    return e;
}

ElementSpec acos_()
{
    ElementSpec e;
    e.type = "ACOS";
    e.name = "Arccosine (ACOS)";
    e.title = "ACOS";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes inverse trigonometric cosine: Out = acos(In) in radians [0, \xCF\x80]";
    e.helpName = "Arccosine";
    e.helpSummary = "Inverse trigonometric cosine (arccosine)";
    e.details = "Computes the principal value of the arc cosine of in, producing radians in [0, pi]. Input must be in [-1.0, 1.0].";
    e.formula = "out = acos(in)";
    e.tags = {"math", "trig", "acos", "arccos", "trigonometry", "inverse"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Value in range [-1.0, 1.0]"}};
    e.outputs = {{"Out", DataType::Float, "Angle in radians [0, pi]"}};
    return e;
}

ElementSpec atan_()
{
    ElementSpec e;
    e.type = "ATAN";
    e.name = "Arctangent (ATAN)";
    e.title = "ATAN";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes inverse trigonometric tangent: Out = atan(In) in radians [-\xCF\x80/2, \xCF\x80/2]";
    e.helpName = "Arctangent";
    e.helpSummary = "Inverse trigonometric tangent (arctangent)";
    e.details = "Computes the principal value of the arc tangent of in, producing radians in [-pi/2, pi/2].";
    e.formula = "out = atan(in)";
    e.tags = {"math", "trig", "atan", "arctan", "trigonometry", "inverse"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Input value"}};
    e.outputs = {{"Out", DataType::Float, "Angle in radians [-pi/2, +pi/2]"}};
    return e;
}

ElementSpec atan2_()
{
    ElementSpec e;
    e.type = "ATAN2";
    e.name = "Four-Quadrant Arctangent (ATAN2)";
    e.title = "ATAN2 (y, x)";
    e.category = "Math & Comparators";
    e.standard = "Trigonometry";
    e.summary = "Computes four-quadrant arctangent of Y and X coordinates: Out = atan2(Y, X)";
    e.helpName = "Arctangent (2-Argument)";
    e.helpSummary = "Four-quadrant inverse tangent atan2(y, x)";
    e.details = "Computes the four-quadrant angle in radians whose tangent is a / b, respecting the signs of both arguments to determine the correct quadrant in (-pi, pi]. Operand a corresponds to Y, b corresponds to X.";
    e.formula = "out = atan2(a, b) = atan2(y, x)";
    e.tags = {"math", "trig", "atan2", "angle", "phase", "trigonometry"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Wave;
    e.priority = 49;
    e.inputs = {{"A", DataType::Float, "Y coordinate"},
                   {"B", DataType::Float, "X coordinate"}};
    e.outputs = {{"Out", DataType::Float, "Angle in radians (-pi, +pi]"}};
    return e;
}

ElementSpec pow_()
{
    ElementSpec e;
    e.type = "POW";
    e.name = "Power (x\xCA\xB8)";
    e.title = "POW (x\xC3\x8A\xC2\xB8)";
    e.category = "Math & Comparators";
    e.standard = "Math / Real";
    e.summary = "Calculates base raised to power exponent: Out = pow(Base, Exp)";
    e.helpName = "Power (a^b)";
    e.helpSummary = "Computes base a raised to exponent b";
    e.details = "Raises base operand 'a' to the power of exponent 'b'.";
    e.formula = "out = pow(a, b)";
    e.tags = {"math", "float", "pow", "power", "exponent", "algebra"};
    e.color = QColor(0, 150, 136);
    e.symbol = "xʸ";
    e.priority = 49;
    e.inputs = {{"A", DataType::Float, "Base operand"},
                   {"B", DataType::Float, "Exponent operand"}};
    e.outputs = {{"Out", DataType::Float, "Result a^b"}};
    return e;
}

ElementSpec exp_()
{
    ElementSpec e;
    e.type = "EXP";
    e.name = "Exponential (e\xCB\xA3)";
    e.title = "EXP (e\xC3\x8B\xC2\xA3)";
    e.category = "Math & Comparators";
    e.standard = "Math / Real";
    e.summary = "Computes the natural exponential function: Out = exp(In)";
    e.helpName = "Exponential (e^x)";
    e.helpSummary = "Computes the natural exponential e raised to the power of in";
    e.details = "Returns the base-e exponential function of x (e^x).";
    e.formula = "out = exp(in) = e^in";
    e.tags = {"math", "float", "exp", "exponential", "euler", "algebra"};
    e.color = QColor(0, 150, 136);
    e.symbol = "eˣ";
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Exponent value"}};
    e.outputs = {{"Out", DataType::Float, "e^in"}};
    return e;
}

ElementSpec log_()
{
    ElementSpec e;
    e.type = "LOG";
    e.name = "Natural Logarithm (ln)";
    e.title = "LN (ln x)";
    e.category = "Math & Comparators";
    e.standard = "Math / Real";
    e.summary = "Computes the natural (base-e) logarithm: Out = ln(In)";
    e.helpSummary = "Computes the natural (base-e) logarithm of the input";
    e.details = "Calculates the natural logarithm ln(x) for x > 0.";
    e.formula = "out = ln(in)";
    e.tags = {"math", "float", "log", "ln", "logarithm", "algebra"};
    e.color = QColor(0, 150, 136);
    e.symbol = "log";
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Input value (> 0)"}};
    e.outputs = {{"Out", DataType::Float, "Natural logarithm of input"}};
    return e;
}

ElementSpec log10_()
{
    ElementSpec e;
    e.type = "LOG10";
    e.name = "Common Logarithm (log\xE2\x82\x81\xE2\x82\x80)";
    e.title = "LOG10 (log\xC3\xA2\xE2\x80\x9A\xC2\x81\xC3\xA2\xE2\x80\x9A\xE2\x82\xAC x)";
    e.category = "Math & Comparators";
    e.standard = "Math / Real";
    e.summary = "Computes the common (base-10) logarithm: Out = log10(In)";
    e.helpName = "Base-10 Logarithm";
    e.helpSummary = "Computes the common (base-10) logarithm of the input";
    e.details = "Calculates the base-10 logarithm log10(x) for x > 0.";
    e.formula = "out = log10(in)";
    e.tags = {"math", "float", "log10", "logarithm", "decibel", "algebra"};
    e.color = QColor(0, 150, 136);
    e.symbol = "log";
    e.priority = 49;
    e.inputs = {{"In", DataType::Float, "Input value (> 0)"}};
    e.outputs = {{"Out", DataType::Float, "Common logarithm of input"}};
    return e;
}

ElementSpec fma_()
{
    ElementSpec e;
    e.type = "FMA";
    e.name = "Fused Multiply-Add (FMA)";
    e.title = "FMA (A*B+C)";
    e.category = "Math & Comparators";
    e.standard = "Math / Arithmetic";
    e.summary = "Computes fused multiply-accumulate with single rounding: Out = (A * B) + C";
    e.helpName = "Fused Multiply-Add";
    e.helpSummary = "Fused multiply-add: (a * b) + c";
    e.details = "Computes (a * b) + c with high precision and optimal instruction pipeline utilization.";
    e.formula = "out = (a * b) + c";
    e.tags = {"math", "fma", "mac", "multiply", "add", "dsp", "fast"};
    e.color = QColor(0, 150, 136);
    e.priority = 49;
    e.inputs = {{"A", DataType::Float, "Multiplicand A"},
                   {"B", DataType::Float, "Multiplicand B"},
                   {"C", DataType::Float, "Addend C"}};
    e.outputs = {{"Out", DataType::Float, "Result (a * b) + c"}};
    return e;
}

ElementSpec fms_()
{
    ElementSpec e;
    e.type = "FMS";
    e.name = "Fused Multiply-Subtract (FMS)";
    e.title = "FMS (C-A*B)";
    e.category = "Math & Comparators";
    e.standard = "Math / Arithmetic";
    e.summary = "Computes fused multiply-subtract with single rounding: Out = C - (A * B)";
    e.helpName = "Fused Multiply-Subtract";
    e.helpSummary = "Fused multiply-subtract: (a * b) - c";
    e.details = "Computes (a * b) - c with high precision and optimal instruction pipeline utilization.";
    e.formula = "out = (a * b) - c";
    e.tags = {"math", "fms", "multiply", "subtract", "dsp", "fast"};
    e.color = QColor(0, 150, 136);
    e.priority = 49;
    e.inputs = {{"A", DataType::Float, "Multiplicand A"},
                   {"B", DataType::Float, "Multiplicand B"},
                   {"C", DataType::Float, "Subtrahend C"}};
    e.outputs = {{"Out", DataType::Float, "Result (a * b) - c"}};
    return e;
}

ElementSpec cmp_gt_()
{
    ElementSpec e;
    e.type = "CMP_GT";
    e.name = "Greater Than (>)";
    e.title = "> GT";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A > B";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates whether operand a is strictly greater than operand b (a > b)";
    e.tags = {"compare", "gt", "greater", "boolean"};
    e.color = QColor(92, 107, 115);
    e.symbol = ">";
    e.priority = 50;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a > b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec cmp_lt_()
{
    ElementSpec e;
    e.type = "CMP_LT";
    e.name = "Less Than (<)";
    e.title = "< LT";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A < B";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates whether operand a is strictly less than operand b (a < b)";
    e.tags = {"compare", "lt", "less", "boolean"};
    e.color = QColor(92, 107, 115);
    e.symbol = "<";
    e.priority = 51;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a < b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec cmp_ge_()
{
    ElementSpec e;
    e.type = "CMP_GE";
    e.name = "Greater Equal (>=)";
    e.title = ">= GE";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A >= B";
    e.helpName = "Greater Than or Equal (>=)";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates whether operand a is greater than or equal to operand b (a >= b)";
    e.tags = {"compare", "ge", "greater", "equal"};
    e.color = QColor(92, 107, 115);
    e.symbol = "≥";
    e.priority = 52;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a >= b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec cmp_le_()
{
    ElementSpec e;
    e.type = "CMP_LE";
    e.name = "Less Equal (<=)";
    e.title = "<= LE";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A <= B";
    e.helpName = "Less Than or Equal (<=)";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates whether operand a is less than or equal to operand b (a <= b)";
    e.tags = {"compare", "le", "less", "equal"};
    e.color = QColor(92, 107, 115);
    e.symbol = "≤";
    e.priority = 53;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a <= b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec cmp_eq_()
{
    ElementSpec e;
    e.type = "CMP_EQ";
    e.name = "Equal (==)";
    e.title = "== EQ";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A == B";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates equality between two operands (a == b)";
    e.tags = {"compare", "eq", "equal"};
    e.color = QColor(92, 107, 115);
    e.symbol = "==";
    e.priority = 54;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a == b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec cmp_ne_()
{
    ElementSpec e;
    e.type = "CMP_NE";
    e.name = "Not Equal (!=)";
    e.title = "!= NE";
    e.category = "Math & Comparators";
    e.standard = "Comparison";
    e.summary = "Comparison: Out = A != B";
    e.helpCategory = "Comparison";
    e.helpSummary = "Evaluates inequality between two operands (a != b)";
    e.tags = {"compare", "ne", "notequal"};
    e.color = QColor(92, 107, 115);
    e.symbol = "!=";
    e.priority = 55;
    e.expand = expandComparator;
    e.inputs = {{"A", DataType::Float, "First value", {}, "Float/Int"},
                   {"B", DataType::Float, "Second value", {}, "Float/Int"}};
    e.outputs = {{"Out", DataType::Boolean, "TRUE if a != b"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis";
        s.kind = SettingSpec::Kind::Number;
        s.low = 0; s.high = 10000; s.decimals = 2;
        s.help = "How far the values have to move back before the result changes back. 0 turns it off.";
        s.value = 0.0;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged;
        e.settings << s;
    }
    return e;
}

ElementSpec and_()
{
    ElementSpec e;
    e.type = "AND";
    e.name = "AND Gate";
    e.title = "AND";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical AND: Out = A && B";
    e.helpCategory = "Logic";
    e.helpSummary = "Logical AND gate (True only if all inputs are True)";
    e.formula = "out = in1 AND in2";
    e.tags = {"logic", "gate", "boolean", "and"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::And;
    e.priority = 10;
    e.inputs = {{"A", DataType::Boolean, "First input operand"},
                   {"B", DataType::Boolean, "Second input operand"}};
    e.outputs = {{"Out", DataType::Boolean, "Resulting boolean value"}};
    e.pinsOf = gatePins;
    e.settings << invertedOutput() << inputCount();
    e.disasm = "[0000]  AND            DIN[0]       DIN[1]       -> DOUT[0]";
    return e;
}

ElementSpec or_()
{
    ElementSpec e;
    e.type = "OR";
    e.name = "OR Gate";
    e.title = "OR";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical OR: Out = A || B";
    e.helpCategory = "Logic";
    e.helpSummary = "Logical OR gate (True if any input is True)";
    e.formula = "out = in1 OR in2";
    e.tags = {"logic", "gate", "boolean", "or"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Or;
    e.priority = 11;
    e.inputs = {{"A", DataType::Boolean, "First input operand"},
                   {"B", DataType::Boolean, "Second input operand"}};
    e.outputs = {{"Out", DataType::Boolean, "Resulting boolean value"}};
    e.pinsOf = gatePins;
    e.settings << invertedOutput() << inputCount();
    return e;
}

ElementSpec not_()
{
    ElementSpec e;
    e.type = "NOT";
    e.name = "NOT Gate";
    e.title = "NOT";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical NOT inverter: Out = !In";
    e.helpCategory = "Logic";
    e.helpSummary = "Logical inverter (inverts input boolean signal)";
    e.formula = "out = NOT in";
    e.tags = {"logic", "gate", "boolean", "not", "inverter"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Not;
    e.priority = 12;
    e.inputs = {{"In", DataType::Boolean, "Signal to invert"}};
    e.outputs = {{"Out", DataType::Boolean, "Inverted boolean output"}};
    e.settings << invertedOutput();
    return e;
}

ElementSpec xor_()
{
    ElementSpec e;
    e.type = "XOR";
    e.name = "XOR Gate";
    e.title = "XOR";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical Exclusive-OR: Out = A ^ B";
    e.helpCategory = "Logic";
    e.helpSummary = "Exclusive OR gate (True when inputs differ)";
    e.formula = "out = in1 XOR in2";
    e.tags = {"logic", "gate", "boolean", "xor"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Xor;
    e.priority = 13;
    e.inputs = {{"A", DataType::Boolean, "First input operand"},
                   {"B", DataType::Boolean, "Second input operand"}};
    e.outputs = {{"Out", DataType::Boolean, "Result of exclusive-OR"}};
    e.pinsOf = gatePins;
    e.settings << invertedOutput() << inputCount();
    return e;
}

ElementSpec nand_()
{
    ElementSpec e;
    e.type = "NAND";
    e.name = "NAND Gate";
    e.title = "NAND";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical NAND: Out = !(A && B)";
    e.helpCategory = "Logic";
    e.helpSummary = "Negated AND gate";
    e.formula = "out = NOT (in1 AND in2)";
    e.tags = {"logic", "gate", "boolean", "nand"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Nand;
    e.priority = 14;
    e.inputs = {{"A", DataType::Boolean, "Input 1"},
                   {"B", DataType::Boolean, "Input 2"}};
    e.outputs = {{"Out", DataType::Boolean, "Result of NAND"}};
    e.pinsOf = gatePins;
    e.settings << invertedOutput() << inputCount();
    return e;
}

ElementSpec nor_()
{
    ElementSpec e;
    e.type = "NOR";
    e.name = "NOR Gate";
    e.title = "NOR";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Logical NOR: Out = !(A || B)";
    e.helpCategory = "Logic";
    e.helpSummary = "Negated OR gate";
    e.formula = "out = NOT (in1 OR in2)";
    e.tags = {"logic", "gate", "boolean", "nor"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Nor;
    e.priority = 15;
    e.inputs = {{"A", DataType::Boolean, "Input 1"},
                   {"B", DataType::Boolean, "Input 2"}};
    e.outputs = {{"Out", DataType::Boolean, "Result of NOR"}};
    e.pinsOf = gatePins;
    e.settings << invertedOutput() << inputCount();
    return e;
}

ElementSpec mux_()
{
    ElementSpec e;
    e.type = "MUX";
    e.name = "Multiplexer (MUX)";
    e.title = "MUX";
    e.category = "Combinational Logic";
    e.standard = "IEC 61131-3";
    e.summary = "Digital 2-to-1 Multiplexer: Out = Sel ? B : A";
    e.helpName = "Multiplexer";
    e.helpCategory = "Logic";
    e.helpSummary = "2-to-1 data multiplexer based on boolean selector";
    e.formula = "out = (sel ? in1 : in0)";
    e.tags = {"logic", "multiplexer", "mux", "select"};
    e.color = QColor(30, 136, 229);
    e.symbol = ElementSymbol::Mux;
    e.priority = 16;
    e.inputs = {{"A", DataType::Boolean, "Input selected when sel is FALSE", {}, "Any"},
                   {"B", DataType::Boolean, "Input selected when sel is TRUE", {}, "Any"},
                   {"Sel", DataType::Boolean, "Selection input (0 selects in0, 1 selects in1)"}};
    e.outputs = {{"Out", DataType::Boolean, "Selected data output", {}, "Any"}};
    return e;
}

ElementSpec rtrig_()
{
    ElementSpec e;
    e.type = "RTRIG";
    e.name = "Rising Edge (RTRIG)";
    e.title = "RTRIG";
    e.category = "Latches & Triggers";
    e.standard = "IEC 61131-3";
    e.summary = "Generates single-cycle pulse on 0 -> 1 low-to-high transition";
    e.helpName = "Rising Edge (R_TRIG)";
    e.helpCategory = "Logic";
    e.helpSummary = "Detects low-to-high transition and emits a single-scan pulse";
    e.formula = "Q = (CLK AND NOT prev_CLK); prev_CLK = CLK;";
    e.tags = {"edge", "pulse", "rising", "rtrig", "trigger"};
    e.color = QColor(142, 36, 170);
    e.priority = 20;
    e.inputs = {{"CLK", DataType::Boolean, "Input clock signal"}};
    e.outputs = {{"Q", DataType::Boolean, "Single scan pulse on rising transition"}};
    return e;
}

ElementSpec ftrig_()
{
    ElementSpec e;
    e.type = "FTRIG";
    e.name = "Falling Edge (FTRIG)";
    e.title = "FTRIG";
    e.category = "Latches & Triggers";
    e.standard = "IEC 61131-3";
    e.summary = "Generates single-cycle pulse on 1 -> 0 high-to-low transition";
    e.helpName = "Falling Edge (F_TRIG)";
    e.helpCategory = "Logic";
    e.helpSummary = "Detects high-to-low transition and emits a single-scan pulse";
    e.formula = "Q = (NOT CLK AND prev_CLK); prev_CLK = CLK;";
    e.tags = {"edge", "pulse", "falling", "ftrig", "trigger"};
    e.color = QColor(142, 36, 170);
    e.priority = 21;
    e.inputs = {{"CLK", DataType::Boolean, "Input clock signal"}};
    e.outputs = {{"Q", DataType::Boolean, "Single scan pulse on falling transition"}};
    return e;
}

ElementSpec latch_()
{
    ElementSpec e;
    e.type = "Latch";
    e.aliases = {"LE_LATCH"};
    e.name = "Latch (SR / RS)";
    e.title = "Latch";
    e.category = "Latches & Triggers";
    e.standard = "IEC 61131-3";
    e.summary = "Set-Reset bistable multivibrator with configurable Reset or Set dominance";
    e.helpName = "SR Latch";
    e.helpCategory = "Logic";
    e.helpSummary = "Set/Reset bistable latch with reset dominance";
    e.formula = "Q = (Set OR prev_Q) AND NOT Reset";
    e.tags = {"latch", "flipflop", "sr", "rs", "memory", "bistable", "set", "reset"};
    e.color = QColor(142, 36, 170);
    e.symbol = ElementSymbol::Register;
    e.priority = 22;
    e.inputs = {{"S", DataType::Boolean, "Set input (forces output high)"},
                   {"R", DataType::Boolean, "Reset input (forces output low with priority)"}};
    e.outputs = {{"Q", DataType::Boolean, "Latched output state"}};
    {
        SettingSpec s;
        s.key = "dominant";
        s.label = "Dominance";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("Reset Dominant"));
        s.choices = {"Reset Dominant", "Set Dominant"};
        s.send = SettingSpec::Send::Always;
        s.help = "Which input wins while Set and Reset are both on";
        s.bindable = false;
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "retentive";
        s.label = "Retentive";
        s.kind = SettingSpec::Kind::Check;
        s.checkText = "Keep through a restart";
        s.value = false;
        s.stored = false;
        s.send = SettingSpec::Send::IfChanged; // only when on
        s.help = "Keep the state through a restart, if the board's firmware saves it";
        s.bindable = false;
        e.settings << s;
    }
    return e;
}

ElementSpec event_rec_trig_()
{
    ElementSpec e;
    e.type = "EVENT_REC_TRIG";
    e.titleOf = [](const ElementData& n) { const int level = n.getProperty("target_level").toInt(); return QString("REC TRIG %1").arg(level == 0 ? QString("ALL") : QString("L%1").arg(level)); };
    e.titleFrom = {"target_level"};
    e.name = "Event Recorder Trigger";
    e.title = "REC TRIG";
    e.category = "Latches & Triggers";
    e.standard = "Custom";
    e.summary = "Trigger block activating Multi-Level Event Recorder capture on configured edge condition";
    e.details = "Starts a record of the event recorder when TRIG has the chosen edge. A level without a trigger of its own takes the one with target level 0.";
    e.tags = {"event", "recorder", "trigger", "oscillography", "capture", "fault"};
    e.color = QColor(0, 150, 136);
    e.priority = 22;
    e.inputs = {{"TRIG", DataType::Boolean, "The signal whose edge starts a record"}};
    e.outputs = {{"ACTIVE", DataType::Boolean, "Not available yet: the compiler gives it no value", {}, {}, "the ACTIVE pin doesn't work yet. Remove its wire."}};
    e.properties << qMakePair(QString("eventRecTrigger"), QVariant(true));
    e.properties << qMakePair(QString("event_rec_trigger"), QVariant(true));
    {
        SettingSpec s;
        s.key = "target_level";
        s.label = "Target Level";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(0);
        s.choices = {"All Levels (1, 2, 3)", "Level 1 Only", "Level 2 Only", "Level 3 Only"};
        s.send = SettingSpec::Send::Always;
        s.bindable = false;
        s.choiceValues = {0, 1, 2, 3};
        s.format = SettingSpec::Format::Int;
        s.help = "Level whose record it starts, 1 to 3. 0: all levels that have no trigger of their own";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "trigger_edge";
        s.label = "Trigger Edge";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(QString("rising"));
        s.choices = {"Rising Edge (0 -> 1)", "Falling Edge (1 -> 0)", "Both Edges (Any)"};
        s.send = SettingSpec::Send::Always;
        s.bindable = false;
        s.choiceValues = {"rising", "falling", "both"};
        s.format = SettingSpec::Format::Lower;
        s.help = "Edge of TRIG that starts a record: rising, falling, or both";
        e.settings << s;
    }
    e.docFile = "COMPILER_GUIDE.md";
    return e;
}

} // namespace

void ElementSpecs::addMathAndLogic(QVector<ElementSpec>& specs)
{
    specs << add_() << sub_() << mul_() << div_() << min_() << max_() << neg_() << abs_() << clamp_() << scale_() << sqrt_() << sin_() << cos_() << tan_() << asin_() << acos_() << atan_() << atan2_() << pow_() << exp_() << log_() << log10_() << fma_() << fms_() << cmp_gt_() << cmp_lt_() << cmp_ge_() << cmp_le_() << cmp_eq_() << cmp_ne_() << and_() << or_() << not_() << xor_() << nand_() << nor_() << mux_() << rtrig_() << ftrig_() << latch_() << event_rec_trig_();
}
