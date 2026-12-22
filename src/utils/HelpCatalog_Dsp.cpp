#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogDsp()
{
    // =========================================================================
    // 5. Signal Conditioning & DSP Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "LPF";
        d.displayName = "Low-Pass Filter (LPF)";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Filter";
        d.summary = "First-order discrete low-pass exponential filter (EWMA)";
        d.formulaOrTiming = "y[n] = y[n-1] + alpha * (x[n] - y[n-1])   (0.0 <= alpha <= 1.0)";
        d.inputs = {
            {"in", "Float", "Raw input signal (x)"}
        };
        d.outputs = { {"out", "Float", "Smoothed low-pass filtered output"} };
        d.parameters = {
            {"alpha", "Float", "0.2", "Smoothing factor alpha (lower = heavier filtering, higher = faster response)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "BIQUAD";
        d.displayName = "Biquad IIR Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP / IIR";
        d.summary = "Second-order Direct Form II IIR digital biquad filter";
        d.formulaOrTiming = "w[n] = x[n] - a1*w[n-1] - a2*w[n-2]\ny[n] = b0*w[n] + b1*w[n-1] + b2*w[n-2]";
        d.inputs = { {"in", "Float", "Input discrete signal sample"} };
        d.outputs = { {"out", "Float", "Filtered output sample"} };
        d.parameters = {
            {"b0", "Float", "1.0", "Numerator direct feedforward coefficient b0"},
            {"b1", "Float", "0.0", "Numerator 1-sample delay coefficient b1"},
            {"b2", "Float", "0.0", "Numerator 2-sample delay coefficient b2"},
            {"a1", "Float", "0.0", "Denominator 1-sample feedback coefficient a1"},
            {"a2", "Float", "0.0", "Denominator 2-sample feedback coefficient a2"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FIR_FILTER";
        d.displayName = "FIR Filter";
        d.category = "DSP & Filtering";
        d.standard = "DSP / FIR";
        d.summary = "Variable-length Finite Impulse Response filter with windowed-sinc synthesis";
        d.formulaOrTiming = "y[n] = sum(h[k] * x[n - k]) for k=0..taps-1";
        d.inputs = { {"in", "Float", "Input discrete signal sample"} };
        d.outputs = { {"out", "Float", "Filtered output sample"} };
        d.parameters = {
            {"taps", "Integer", "16", "Number of filter taps / impulse response length (2..128)"},
            {"coefficients", "String", "", "Comma-separated list of tap weights h[0]..h[N-1]"},
            {"filter_type", "String", "Lowpass", "Filter characteristic: Lowpass, Highpass, Bandpass, Bandstop, Moving Average, Custom"},
            {"cutoff_hz", "Float", "100.0", "Primary cutoff frequency in Hertz"},
            {"cutoff2_hz", "Float", "200.0", "Secondary cutoff frequency in Hertz (for Bandpass/Bandstop)"},
            {"window_type", "String", "Hamming", "Windowing function: Rectangular, Hann, Hamming, Blackman"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }





    // =========================================================================
    // 12. Phasor Shift (Protection / Control)
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "PHASOR_SHIFT";
        d.displayName = "Phasor Shift";
        d.category = "Complex Math & Phasors";
        d.standard = "DSP / Math";
        d.summary = "Rotates a complex phasor by an arbitrary angle in degrees";
        d.detailedDescription = "Multiplies complex phasor by exp(j * theta_rad).";
        d.formulaOrTiming = 
            "Real' = Real * cos(theta) - Imag * sin(theta)\n"
            "Imag' = Real * sin(theta) + Imag * cos(theta)";
        d.inputs = {
            {"PhasorIn", "Complex Phasor", "Input complex phasor to rotate"},
            {"AngleDeg", "Float", "Optional dynamic rotation angle in degrees override"}
        };
        d.outputs = {
            {"PhasorOut", "Complex Phasor", "Rotated complex phasor"}
        };
        d.parameters = {
            {"angle_deg", "Float", "0.0", "Static phase shift angle in degrees (-360 to +360)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 13. Advanced DSP Elements
    // =========================================================================







}

void HelpManager::initializeCatalogDspProt()
{
    initializeCatalogProtection();
    initializeCatalogDsp();
}
