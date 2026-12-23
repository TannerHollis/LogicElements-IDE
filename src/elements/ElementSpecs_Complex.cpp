#include "stdafx.h"
#include "ElementSpec.h"

// The complex-number elements: complex arithmetic, and conversions between a complex phasor,
// its real and imaginary parts, and its magnitude and angle. Every angle is in radians.

namespace {

ElementSpec cadd_()
{
    ElementSpec e;
    e.type = "CADD";
    e.name = "Complex Add (CADD)";
    e.title = "C_ADD";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Complex addition: Out = A + B";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Vector addition of two complex phasors in rectangular form";
    e.formula = "out = (a.re + b.re) + j*(a.im + b.im)";
    e.tags = {"math", "complex", "add", "phasor"};
    e.color = QColor(230, 81, 0);
    e.symbol = "+";
    e.priority = 1;
    e.inputs = {{"A", DataType::Complex, "First complex phasor operand"},
                {"B", DataType::Complex, "Second complex phasor operand"}};
    e.outputs = {{"Out", DataType::Complex, "Complex phasor sum"}};
    return e;
}

ElementSpec csub_()
{
    ElementSpec e;
    e.type = "CSUB";
    e.name = "Complex Subtract (CSUB)";
    e.title = "C_SUB";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Complex subtraction: Out = A - B";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Vector subtraction of two complex phasors in rectangular form";
    e.formula = "out = (a.re - b.re) + j*(a.im - b.im)";
    e.tags = {"math", "complex", "sub", "phasor"};
    e.color = QColor(230, 81, 0);
    e.symbol = "−";
    e.priority = 2;
    e.inputs = {{"A", DataType::Complex, "Minuend complex phasor"},
                {"B", DataType::Complex, "Subtrahend complex phasor"}};
    e.outputs = {{"Out", DataType::Complex, "Complex phasor difference"}};
    return e;
}

ElementSpec cmul_()
{
    ElementSpec e;
    e.type = "CMUL";
    e.name = "Complex Multiply (CMUL)";
    e.title = "C_MUL";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Complex multiplication: Out = A * B";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Multiplication of two complex phasors (convolution in frequency domain)";
    e.formula = "out.re = a.re*b.re - a.im*b.im\nout.im = a.re*b.im + a.im*b.re\nEquivalent to: |a|*|b| angle(a+b)";
    e.tags = {"math", "complex", "mul", "phasor"};
    e.color = QColor(230, 81, 0);
    e.symbol = "×";
    e.priority = 3;
    e.inputs = {{"A", DataType::Complex, "First complex phasor factor"},
                {"B", DataType::Complex, "Second complex phasor factor"}};
    e.outputs = {{"Out", DataType::Complex, "Complex phasor product"}};
    return e;
}

ElementSpec cdiv_()
{
    ElementSpec e;
    e.type = "CDIV";
    e.name = "Complex Divide (CDIV)";
    e.title = "C_DIV";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Complex division: Out = A / B";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Division of two complex phasors with zero-divisor safeguard";
    e.formula = "out = a / b  ==>  |a|/|b| angle(a-b)\nGuarded: returns 0+j0 when |b| == 0";
    e.tags = {"math", "complex", "div", "phasor"};
    e.color = QColor(230, 81, 0);
    e.symbol = "÷";
    e.priority = 4;
    e.inputs = {{"A", DataType::Complex, "Dividend complex phasor"},
                {"B", DataType::Complex, "Divisor complex phasor (must be non-zero)"}};
    e.outputs = {{"Out", DataType::Complex, "Complex phasor quotient"}};
    return e;
}

ElementSpec complex2polar_()
{
    ElementSpec e;
    e.type = "COMPLEX2POLAR";
    e.name = "Complex to Polar";
    e.title = "Complex -> Polar";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Converts complex phasor to magnitude and angle floats";
    e.helpName = "Complex -> Polar";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Decomposes a complex phasor into separate magnitude and angle (polar) float outputs";
    e.formula = "magnitude = sqrt(re^2 + im^2),  angle = atan2(im, re) in radians";
    e.tags = {"complex", "polar", "conversion", "magnitude", "angle"};
    e.color = QColor(230, 81, 0);
    e.priority = 5;
    e.inputs = {{"In", DataType::Complex, "Input rectangular complex phasor"}};
    e.outputs = {{"Mag", DataType::Float, "Phasor magnitude (absolute value)"},
                 {"Ang", DataType::Float, "Phasor angle in radians (-pi to +pi)"}};
    return e;
}

ElementSpec complex2rect_()
{
    ElementSpec e;
    e.type = "COMPLEX2RECT";
    e.name = "Complex to Rect";
    e.title = "Complex -> Rect";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Converts complex phasor to real and imaginary floats";
    e.helpName = "Complex -> Rect";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Decomposes a complex phasor into separate real and imaginary float outputs";
    e.tags = {"complex", "rect", "conversion", "real", "imag"};
    e.color = QColor(230, 81, 0);
    e.priority = 6;
    e.inputs = {{"In", DataType::Complex, "Input complex phasor"}};
    e.outputs = {{"Real", DataType::Float, "Real (in-phase) component"},
                 {"Imag", DataType::Float, "Imaginary (quadrature) component"}};
    return e;
}

ElementSpec rect2complex_()
{
    ElementSpec e;
    e.type = "RECT2COMPLEX";
    e.name = "Rect to Complex";
    e.title = "Rect -> Complex";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Constructs complex phasor from real and imaginary floats";
    e.helpName = "Rect -> Complex";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Constructs a complex phasor from separate real and imaginary float inputs";
    e.tags = {"rect", "complex", "conversion", "real", "imag"};
    e.color = QColor(230, 81, 0);
    e.priority = 7;
    e.inputs = {{"Real", DataType::Float, "Real (in-phase) component"},
                {"Imag", DataType::Float, "Imaginary (quadrature) component"}};
    e.outputs = {{"Out", DataType::Complex, "Constructed complex phasor"}};
    return e;
}

ElementSpec polar2complex_()
{
    ElementSpec e;
    e.type = "POLAR2COMPLEX";
    e.name = "Polar to Complex";
    e.title = "Polar -> Complex";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Constructs complex phasor from magnitude and angle floats";
    e.helpName = "Polar -> Complex";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Constructs a complex phasor from polar magnitude and angle (radians)";
    e.formula = "re = mag * cos(angle),  im = mag * sin(angle), angle in radians";
    e.tags = {"polar", "complex", "conversion", "magnitude", "angle"};
    e.color = QColor(230, 81, 0);
    e.priority = 8;
    e.inputs = {{"Mag", DataType::Float, "Phasor magnitude"},
                {"Ang", DataType::Float, "Phasor angle in radians"}};
    e.outputs = {{"Out", DataType::Complex, "Resulting rectangular complex phasor"}};
    return e;
}

ElementSpec rect2polar_()
{
    ElementSpec e;
    e.type = "RECT2POLAR";
    e.name = "Rect to Polar";
    e.title = "Rect -> Polar";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Converts rectangular coordinates (Real, Imag) to polar (Mag, Ang)";
    e.helpName = "Rect -> Polar";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Converts two separate real/imaginary floats directly to magnitude and angle floats (no complex type)";
    e.formula = "mag = sqrt(re^2 + im^2),  angle = atan2(im, re) in radians";
    e.tags = {"rect", "polar", "conversion", "coordinates"};
    e.color = QColor(230, 81, 0);
    e.priority = 9;
    e.inputs = {{"Real", DataType::Float, "Real component"},
                {"Imag", DataType::Float, "Imaginary component"}};
    e.outputs = {{"Mag", DataType::Float, "Computed magnitude"},
                 {"Ang", DataType::Float, "Computed angle in radians (-pi to +pi)"}};
    return e;
}

ElementSpec polar2rect_()
{
    ElementSpec e;
    e.type = "POLAR2RECT";
    e.name = "Polar to Rect";
    e.title = "Polar -> Rect";
    e.category = "Complex Math & Phasors";
    e.standard = "Complex Math";
    e.summary = "Converts polar coordinates (Mag, Ang) to rectangular (Real, Imag)";
    e.helpName = "Polar -> Rect";
    e.helpCategory = "Complex Arithmetic";
    e.helpSummary = "Converts polar magnitude and angle floats directly to separate real/imaginary outputs (no complex type)";
    e.formula = "re = mag * cos(angle),  im = mag * sin(angle), angle in radians";
    e.tags = {"polar", "rect", "conversion", "coordinates"};
    e.color = QColor(230, 81, 0);
    e.priority = 10;
    e.inputs = {{"Mag", DataType::Float, "Phasor magnitude"},
                {"Ang", DataType::Float, "Angle in radians"}};
    e.outputs = {{"Real", DataType::Float, "Real component"},
                 {"Imag", DataType::Float, "Imaginary component"}};
    return e;
}

ElementSpec phasor_shift_()
{
    ElementSpec e;
    e.type = "PHASOR_SHIFT";
    e.name = "Phasor Shift";
    e.title = "Phasor Shift";
    e.category = "Complex Math & Phasors";
    e.standard = "DSP / Math";
    e.summary = "Phase angle rotation of rectangular coordinate phasor by Delta radians";
    e.helpSummary = "Rotates a phasor, given as real and imaginary parts, by an angle in radians";
    e.details = "Multiplies the phasor by exp(j * Delta), turning it counterclockwise by Delta radians.";
    e.formula = "Real' = Real * cos(Delta) - Imag * sin(Delta)\nImag' = Real * sin(Delta) + Imag * cos(Delta)";
    e.tags = {"phasor", "shift", "rotation", "angle"};
    e.color = QColor(230, 81, 0);
    e.symbol = ElementSymbol::Wave;
    e.priority = 11;
    e.inputs = {{"Real", DataType::Float, "Real part of the phasor"},
                {"Imag", DataType::Float, "Imaginary part of the phasor"},
                {"Delta", DataType::Float, "Angle to turn it by, in radians"}};
    e.outputs = {{"Real", DataType::Float, "Real part of the turned phasor"},
                 {"Imag", DataType::Float, "Imaginary part of the turned phasor"}};
    return e;
}

} // namespace

void ElementSpecs::addComplex(QVector<ElementSpec>& specs)
{
    specs << cadd_() << csub_() << cmul_() << cdiv_() << complex2polar_() << complex2rect_() << rect2complex_() << polar2complex_() << rect2polar_() << polar2rect_() << phasor_shift_();
}
