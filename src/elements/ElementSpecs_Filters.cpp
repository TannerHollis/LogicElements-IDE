#include "stdafx.h"
#include "ElementSpec.h"
#include "../compiler/ElementExpansion.h"
#include "FilterDesign.h"

// The filters LPF, BIQUAD and FIR_FILTER: one description each. Their editors, which design the
// coefficients, are hooks of the inspector (PropertiesPanel_Dsp.cpp), so their settings have no rows.

namespace {

SettingSpec number(const char* key, double value, double low, double high, int decimals, const char* help)
{
    SettingSpec s;
    s.key = key;
    s.kind = SettingSpec::Kind::Number;
    s.value = value;
    s.low = low; s.high = high; s.decimals = decimals;
    s.send = SettingSpec::Send::Always;
    s.help = help;
    return s;
}

SettingSpec word(const char* key, const QStringList& choices, const char* help)
{
    SettingSpec s;
    s.key = key;
    s.kind = SettingSpec::Kind::Word;
    s.value = choices.first();
    s.choices = choices;
    s.send = SettingSpec::Send::Always;
    s.help = help;
    return s;
}

ElementSpec lpf_()
{
    ElementSpec e;
    e.type = "LPF";
    e.dsp = true;
    e.name = "Low-Pass Filter (LPF)";
    e.title = "Low-Pass Filter";
    e.category = "DSP & Filtering";
    e.standard = "DSP / Filter";
    e.summary = "Single-pole exponential moving average (EWMA) digital low-pass filter";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "First-order discrete low-pass exponential filter (EWMA)";
    e.formula = "y[n] = y[n-1] + alpha * (x[n] - y[n-1])   (0.0 <= alpha <= 1.0)";
    e.tags = {"dsp", "filter", "lpf", "ewma", "analog", "smooth", "adc"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Filter;
    e.priority = 80;
    e.expand = expandAlpha;
    e.inputs = {{"In", DataType::Float, "Raw input signal (x)"}};
    e.outputs = {{"Out", DataType::Float, "Smoothed low-pass filtered output"}};
    e.settings << number("alpha", 0.2, 0.001, 1.0, 4, "Smoothing factor alpha (lower = heavier filtering, higher = faster response)");
    return e;
}

ElementSpec biquad_()
{
    ElementSpec e;
    e.type = "BIQUAD";
    e.dsp = true;
    e.name = "Biquad IIR Filter";
    e.title = "Biquad IIR Filter";
    e.category = "DSP & Filtering";
    e.standard = "DSP / IIR";
    e.summary = "2nd-order Direct Form II Biquad IIR filter (Butterworth, Notch, Bandpass)";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Second-order Direct Form II IIR digital biquad filter";
    e.formula = "w[n] = x[n] - a1*w[n-1] - a2*w[n-2]\ny[n] = b0*w[n] + b1*w[n-1] + b2*w[n-2]";
    e.tags = {"dsp", "filter", "biquad", "iir", "notch", "butterworth", "second-order"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Filter;
    e.priority = 81;
    e.inputs = {{"In", DataType::Float, "Input discrete signal sample"}};
    e.outputs = {{"Out", DataType::Float, "Filtered output sample"}};
    SettingSpec shape = word("filter_type", {"Lowpass", "Highpass", "Bandpass", "Notch", "Peaking EQ", "Custom"},
                             "Shape the coefficients are designed for. Custom: as typed. It stays in the IDE");
    shape.send = SettingSpec::Send::Never;
    e.settings << shape;
    struct Coefficient { const char* key; double value; const char* docDefault; const char* help; };
    for (const Coefficient& c : {Coefficient{"b0", 0.25, "1.0", "Numerator direct feedforward coefficient b0"},
                                 Coefficient{"b1", 0.5, "0.0", "Numerator 1-sample delay coefficient b1"},
                                 Coefficient{"b2", 0.25, "0.0", "Numerator 2-sample delay coefficient b2"},
                                 Coefficient{"a1", 0.0, "", "Denominator 1-sample feedback coefficient a1"},
                                 Coefficient{"a2", 0.0, "", "Denominator 2-sample feedback coefficient a2"}}) {
        SettingSpec s = number(c.key, c.value, -100.0, 100.0, 5, c.help);
        s.docDefault = c.docDefault;
        e.settings << s;
    }
    return e;
}

ElementSpec fir_filter_()
{
    ElementSpec e;
    e.type = "FIR_FILTER";
    e.name = "FIR Filter";
    e.title = "FIR Filter";
    e.category = "DSP & Filtering";
    e.standard = "DSP / FIR";
    e.summary = "Variable-length Finite Impulse Response filter with windowed-sinc synthesis";
    e.formula = "y[n] = sum(h[k] * x[n - k]) for k=0..taps-1";
    e.tags = {"dsp", "filter", "fir", "convolution", "taps", "window", "sinc", "lowpass", "bandpass"};
    e.color = QColor(0, 150, 136);
    e.symbol = ElementSymbol::Filter;
    e.priority = 82;
    e.expand = expandFirFilter;
    e.inputs = {{"In", DataType::Float, "Input discrete signal sample"}};
    e.outputs = {{"Out", DataType::Float, "Filtered output sample"}};
    e.settings << number("taps", 16, 2, 128, 0, "Number of filter taps / impulse response length (2..128)");
    SettingSpec coefficients;
    coefficients.key = "coefficients";
    coefficients.kind = SettingSpec::Kind::Text;
    coefficients.value = QString(); // made by the design when the node is
    coefficients.send = SettingSpec::Send::Always;
    coefficients.help = "Comma-separated list of tap weights h[0]..h[N-1]";
    e.settings << coefficients;
    e.settings << word("filter_type", {"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"},
                       "Filter characteristic: Lowpass, Highpass, Bandpass, Bandstop, Moving Average, Custom");
    e.settings << number("cutoff_hz", 100.0, 0.1, 500.0, 2, "Primary cutoff frequency in Hertz");
    e.settings << number("cutoff2_hz", 200.0, 0.1, 500.0, 2, "Secondary cutoff frequency in Hertz (for Bandpass/Bandstop)");
    e.settings << word("window_type", {"Hamming", "Hann", "Blackman", "Rectangular"}, "Windowing function: Rectangular, Hann, Hamming, Blackman");
    e.made = [](NodeBase& node) { FilterDesign::designFir(node, 1000.0); };
    return e;
}

} // namespace

void ElementSpecs::addFilters(QVector<ElementSpec>& specs)
{
    specs << lpf_() << biquad_() << fir_filter_();
}
