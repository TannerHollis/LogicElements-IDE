#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogComplex()
{
    // =========================================================================
    // Complex Arithmetic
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
    // Complex Coordinate Conversion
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
}
