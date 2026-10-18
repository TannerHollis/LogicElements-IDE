#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogMath()
{
    // =========================================================================
    // 4. Arithmetic & Comparison Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "ADD";
        d.displayName = "Add (ADD)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Addition of two numeric operands (a + b)";
        d.inputs = { {"a", "Float/Int", "First addend"}, {"b", "Float/Int", "Second addend"} };
        d.outputs = { {"out", "Float/Int", "Sum (a + b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SUB";
        d.displayName = "Subtract (SUB)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Subtraction of two numeric operands (a - b)";
        d.inputs = { {"a", "Float/Int", "Minuend"}, {"b", "Float/Int", "Subtrahend"} };
        d.outputs = { {"out", "Float/Int", "Difference (a - b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MUL";
        d.displayName = "Multiply (MUL)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Multiplication of two numeric operands (a * b)";
        d.inputs = { {"a", "Float/Int", "Multiplicand"}, {"b", "Float/Int", "Multiplier"} };
        d.outputs = { {"out", "Float/Int", "Product (a * b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIV";
        d.displayName = "Divide (DIV)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Division of two numeric operands (a / b) with zero-division safeguard";
        d.inputs = { {"a", "Float/Int", "Numerator"}, {"b", "Float/Int", "Denominator"} };
        d.outputs = { {"out", "Float/Int", "Quotient (a / b)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SCALE";
        d.displayName = "Linear Scaler";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Linear interpolation mapping from [in_min, in_max] to [out_min, out_max]";
        d.formulaOrTiming = "out = out_min + (x - in_min) * (out_max - out_min) / (in_max - in_min)";
        d.inputs = { {"in", "Float", "Input raw value to scale"} };
        d.outputs = { {"out", "Float", "Scaled engineering unit output"} };
        d.parameters = {
            {"in_min", "Float", "0.0", "Input domain minimum (e.g. 0)"},
            {"in_max", "Float", "4095.0", "Input domain maximum (e.g. 4095 for 12-bit ADC)"},
            {"out_min", "Float", "0.0", "Output range minimum (e.g. 0.0 A)"},
            {"out_max", "Float", "100.0", "Output range maximum (e.g. 100.0 A)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CLAMP";
        d.displayName = "Clamp / Limiter";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Restricts an input value within configurable lower and upper bounds";
        d.formulaOrTiming = "out = min(max(in, min_val), max_val)";
        d.inputs = { {"in", "Float", "Input value to bound"} };
        d.outputs = { {"out", "Float", "Clamped result"} };
        d.parameters = {
            {"min_val", "Float", "0.0", "Lower clamping bound"},
            {"max_val", "Float", "100.0", "Upper clamping bound"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_GT";
        d.displayName = "Greater Than (>)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is strictly greater than operand b (a > b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a > b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_LT";
        d.displayName = "Less Than (<)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is strictly less than operand b (a < b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a < b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_EQ";
        d.displayName = "Equal (==)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates equality between two operands (a == b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a == b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 8. Unary Arithmetic
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "NEG";
        d.displayName = "Negate (NEG)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Arithmetic negation of a numeric value (unary minus)";
        d.formulaOrTiming = "out = -in";
        d.inputs = { {"in", "Float/Int", "Value to negate"} };
        d.outputs = { {"out", "Float/Int", "Negated result (-in)"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ABS";
        d.displayName = "Absolute Value (ABS)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Computes the absolute (unsigned magnitude) value of a numeric input";
        d.formulaOrTiming = "out = |in|";
        d.inputs = { {"in", "Float/Int", "Input value (positive or negative)"} };
        d.outputs = { {"out", "Float/Int", "Absolute magnitude of in"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MIN";
        d.displayName = "Minimum (MIN)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Returns the smaller of two numeric operands";
        d.formulaOrTiming = "out = min(a, b)";
        d.inputs = { {"a", "Float/Int", "First operand"}, {"b", "Float/Int", "Second operand"} };
        d.outputs = { {"out", "Float/Int", "Minimum of a and b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MAX";
        d.displayName = "Maximum (MAX)";
        d.category = "Arithmetic";
        d.standard = "Math";
        d.summary = "Returns the larger of two numeric operands";
        d.formulaOrTiming = "out = max(a, b)";
        d.inputs = { {"a", "Float/Int", "First operand"}, {"b", "Float/Int", "Second operand"} };
        d.outputs = { {"out", "Float/Int", "Maximum of a and b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 9. Missing Comparison Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "CMP_GE";
        d.displayName = "Greater Than or Equal (>=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is greater than or equal to operand b (a >= b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a >= b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_LE";
        d.displayName = "Less Than or Equal (<=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates whether operand a is less than or equal to operand b (a <= b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a <= b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMP_NE";
        d.displayName = "Not Equal (!=)";
        d.category = "Comparison";
        d.standard = "Comparison";
        d.summary = "Evaluates inequality between two operands (a != b)";
        d.inputs = { {"a", "Float/Int", "First value"}, {"b", "Float/Int", "Second value"} };
        d.outputs = { {"out", "Bool", "TRUE if a != b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 10. Complex Arithmetic
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "CADD";
        d.displayName = "Complex Add (CADD)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Vector addition of two complex phasors in rectangular form";
        d.formulaOrTiming = "out = (a.re + b.re) + j*(a.im + b.im)";
        d.inputs = {
            {"a", "Complex Phasor", "First complex phasor operand"},
            {"b", "Complex Phasor", "Second complex phasor operand"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor sum"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CSUB";
        d.displayName = "Complex Subtract (CSUB)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Vector subtraction of two complex phasors in rectangular form";
        d.formulaOrTiming = "out = (a.re - b.re) + j*(a.im - b.im)";
        d.inputs = {
            {"a", "Complex Phasor", "Minuend complex phasor"},
            {"b", "Complex Phasor", "Subtrahend complex phasor"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor difference"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CMUL";
        d.displayName = "Complex Multiply (CMUL)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Multiplication of two complex phasors (convolution in frequency domain)";
        d.formulaOrTiming =
            "out.re = a.re*b.re - a.im*b.im\n"
            "out.im = a.re*b.im + a.im*b.re\n"
            "Equivalent to: |a|*|b| angle(a+b)";
        d.inputs = {
            {"a", "Complex Phasor", "First complex phasor factor"},
            {"b", "Complex Phasor", "Second complex phasor factor"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor product"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CDIV";
        d.displayName = "Complex Divide (CDIV)";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Division of two complex phasors with zero-divisor safeguard";
        d.formulaOrTiming =
            "out = a / b  ==>  |a|/|b| angle(a-b)\n"
            "Guarded: returns 0+j0 when |b| == 0";
        d.inputs = {
            {"a", "Complex Phasor", "Dividend complex phasor"},
            {"b", "Complex Phasor", "Divisor complex phasor (must be non-zero)"}
        };
        d.outputs = { {"out", "Complex Phasor", "Complex phasor quotient"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 11. Complex Coordinate Conversion
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "COMPLEX2POLAR";
        d.displayName = "Complex -> Polar";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Decomposes a complex phasor into separate magnitude and angle (polar) float outputs";
        d.formulaOrTiming = "magnitude = sqrt(re^2 + im^2),  angle_deg = atan2(im, re) * (180 / pi)";
        d.inputs = { {"in", "Complex Phasor", "Input rectangular complex phasor"} };
        d.outputs = {
            {"magnitude", "Float", "Phasor magnitude (absolute value)"},
            {"angle_deg", "Float", "Phasor angle in degrees (-180 to +180)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "COMPLEX2RECT";
        d.displayName = "Complex -> Rect";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Decomposes a complex phasor into separate real and imaginary float outputs";
        d.inputs = { {"in", "Complex Phasor", "Input complex phasor"} };
        d.outputs = {
            {"re", "Float", "Real (in-phase) component"},
            {"im", "Float", "Imaginary (quadrature) component"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RECT2COMPLEX";
        d.displayName = "Rect -> Complex";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Constructs a complex phasor from separate real and imaginary float inputs";
        d.inputs = {
            {"re", "Float", "Real (in-phase) component"},
            {"im", "Float", "Imaginary (quadrature) component"}
        };
        d.outputs = { {"out", "Complex Phasor", "Constructed complex phasor"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POLAR2COMPLEX";
        d.displayName = "Polar -> Complex";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Constructs a complex phasor from polar magnitude and angle (degrees)";
        d.formulaOrTiming = "re = mag * cos(angle_deg * pi/180),  im = mag * sin(angle_deg * pi/180)";
        d.inputs = {
            {"magnitude", "Float", "Phasor magnitude"},
            {"angle_deg", "Float", "Phasor angle in degrees"}
        };
        d.outputs = { {"out", "Complex Phasor", "Resulting rectangular complex phasor"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RECT2POLAR";
        d.displayName = "Rect -> Polar";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Converts two separate real/imaginary floats directly to magnitude and angle floats (no complex type)";
        d.formulaOrTiming = "mag = sqrt(re^2 + im^2),  angle_deg = atan2(im, re) * (180/pi)";
        d.inputs = {
            {"re", "Float", "Real component"},
            {"im", "Float", "Imaginary component"}
        };
        d.outputs = {
            {"magnitude", "Float", "Computed magnitude"},
            {"angle_deg", "Float", "Computed angle in degrees"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POLAR2RECT";
        d.displayName = "Polar -> Rect";
        d.category = "Complex Arithmetic";
        d.standard = "Complex Math";
        d.summary = "Converts polar magnitude and angle floats directly to separate real/imaginary outputs (no complex type)";
        d.formulaOrTiming = "re = mag * cos(angle_deg * pi/180),  im = mag * sin(angle_deg * pi/180)";
        d.inputs = {
            {"magnitude", "Float", "Phasor magnitude"},
            {"angle_deg", "Float", "Angle in degrees"}
        };
        d.outputs = {
            {"re", "Float", "Real component"},
            {"im", "Float", "Imaginary component"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // --- Math & Trigonometric Elements ---
    {
        ElementDocInfo d;
        d.typeId = "SQRT";
        d.displayName = "Square Root";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the square root of the input signal";
        d.detailedDescription = "Calculates the positive square root of the real floating-point input. For negative inputs, returns NaN or 0 depending on runtime configuration.";
        d.formulaOrTiming = "out = sqrt(in)";
        d.inputs = { {"in", "Float", "Input value (>= 0)"} };
        d.outputs = { {"out", "Float", "Square root of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "POW";
        d.displayName = "Power (a^b)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes base a raised to exponent b";
        d.detailedDescription = "Raises base operand 'a' to the power of exponent 'b'.";
        d.formulaOrTiming = "out = pow(a, b)";
        d.inputs = {
            {"a", "Float", "Base operand"},
            {"b", "Float", "Exponent operand"}
        };
        d.outputs = { {"out", "Float", "Result a^b"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "EXP";
        d.displayName = "Exponential (e^x)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the natural exponential e raised to the power of in";
        d.detailedDescription = "Returns the base-e exponential function of x (e^x).";
        d.formulaOrTiming = "out = exp(in) = e^in";
        d.inputs = { {"in", "Float", "Exponent value"} };
        d.outputs = { {"out", "Float", "e^in"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LOG";
        d.displayName = "Natural Logarithm (ln)";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the natural (base-e) logarithm of the input";
        d.detailedDescription = "Calculates the natural logarithm ln(x) for x > 0.";
        d.formulaOrTiming = "out = ln(in)";
        d.inputs = { {"in", "Float", "Input value (> 0)"} };
        d.outputs = { {"out", "Float", "Natural logarithm of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LOG10";
        d.displayName = "Base-10 Logarithm";
        d.category = "Math & Comparators";
        d.standard = "Math / Real";
        d.summary = "Computes the common (base-10) logarithm of the input";
        d.detailedDescription = "Calculates the base-10 logarithm log10(x) for x > 0.";
        d.formulaOrTiming = "out = log10(in)";
        d.inputs = { {"in", "Float", "Input value (> 0)"} };
        d.outputs = { {"out", "Float", "Common logarithm of input"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SIN";
        d.displayName = "Sine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric sine function";
        d.detailedDescription = "Computes the sine of the input angle in radians.";
        d.formulaOrTiming = "out = sin(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Sine value in range [-1.0, 1.0]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "COS";
        d.displayName = "Cosine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric cosine function";
        d.detailedDescription = "Computes the cosine of the input angle in radians.";
        d.formulaOrTiming = "out = cos(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Cosine value in range [-1.0, 1.0]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TAN";
        d.displayName = "Tangent";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Trigonometric tangent function";
        d.detailedDescription = "Computes the tangent of the input angle in radians.";
        d.formulaOrTiming = "out = tan(in) = sin(in) / cos(in)";
        d.inputs = { {"in", "Float", "Angle in radians"} };
        d.outputs = { {"out", "Float", "Tangent value"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ASIN";
        d.displayName = "Arcsine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric sine (arcsine)";
        d.detailedDescription = "Computes the principal value of the arc sine of in, producing radians in [-pi/2, pi/2]. Input must be in [-1.0, 1.0].";
        d.formulaOrTiming = "out = asin(in)";
        d.inputs = { {"in", "Float", "Value in range [-1.0, 1.0]"} };
        d.outputs = { {"out", "Float", "Angle in radians [-pi/2, +pi/2]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ACOS";
        d.displayName = "Arccosine";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric cosine (arccosine)";
        d.detailedDescription = "Computes the principal value of the arc cosine of in, producing radians in [0, pi]. Input must be in [-1.0, 1.0].";
        d.formulaOrTiming = "out = acos(in)";
        d.inputs = { {"in", "Float", "Value in range [-1.0, 1.0]"} };
        d.outputs = { {"out", "Float", "Angle in radians [0, pi]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ATAN";
        d.displayName = "Arctangent";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Inverse trigonometric tangent (arctangent)";
        d.detailedDescription = "Computes the principal value of the arc tangent of in, producing radians in [-pi/2, pi/2].";
        d.formulaOrTiming = "out = atan(in)";
        d.inputs = { {"in", "Float", "Input value"} };
        d.outputs = { {"out", "Float", "Angle in radians [-pi/2, +pi/2]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ATAN2";
        d.displayName = "Arctangent (2-Argument)";
        d.category = "Math & Comparators";
        d.standard = "Trigonometry";
        d.summary = "Four-quadrant inverse tangent atan2(y, x)";
        d.detailedDescription = "Computes the four-quadrant angle in radians whose tangent is a / b, respecting the signs of both arguments to determine the correct quadrant in (-pi, pi]. Operand a corresponds to Y, b corresponds to X.";
        d.formulaOrTiming = "out = atan2(a, b) = atan2(y, x)";
        d.inputs = {
            {"a", "Float", "Y coordinate"},
            {"b", "Float", "X coordinate"}
        };
        d.outputs = { {"out", "Float", "Angle in radians (-pi, +pi]"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FMA";
        d.displayName = "Fused Multiply-Add";
        d.category = "Math & Comparators";
        d.standard = "Math / Arithmetic";
        d.summary = "Fused multiply-add: (a * b) + c";
        d.detailedDescription = "Computes (a * b) + c with high precision and optimal instruction pipeline utilization.";
        d.formulaOrTiming = "out = (a * b) + c";
        d.inputs = {
            {"a", "Float", "Multiplicand A"},
            {"b", "Float", "Multiplicand B"},
            {"c", "Float", "Addend C"}
        };
        d.outputs = { {"out", "Float", "Result (a * b) + c"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FMS";
        d.displayName = "Fused Multiply-Subtract";
        d.category = "Math & Comparators";
        d.standard = "Math / Arithmetic";
        d.summary = "Fused multiply-subtract: (a * b) - c";
        d.detailedDescription = "Computes (a * b) - c with high precision and optimal instruction pipeline utilization.";
        d.formulaOrTiming = "out = (a * b) - c";
        d.inputs = {
            {"a", "Float", "Multiplicand A"},
            {"b", "Float", "Multiplicand B"},
            {"c", "Float", "Subtrahend C"}
        };
        d.outputs = { {"out", "Float", "Result (a * b) - c"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }
}
