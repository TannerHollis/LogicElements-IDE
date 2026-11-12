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
            {"in", "Float", "Raw input signal (x)"},
            {"alpha", "Float", "Optional dynamic smoothing factor override (0.0 to 1.0)"}
        };
        d.outputs = { {"out", "Float", "Smoothed low-pass filtered output"} };
        d.parameters = {
            {"alpha", "Float", "0.1", "Smoothing factor alpha (lower = heavier filtering, higher = faster response)"}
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

    {
        ElementDocInfo d;
        d.typeId = "MOVING_AVG";
        d.displayName = "Moving Average";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Sliding circular window boxcar average filter";
        d.formulaOrTiming = "y[n] = (1 / window_size) * sum(x[n - k]) for k=0..window_size-1";
        d.inputs = { {"in", "Float", "Input signal sample"} };
        d.outputs = { {"out", "Float", "Averaged output signal"} };
        d.parameters = {
            {"window_size", "Integer", "8", "Number of historical samples in the moving average buffer (1..64)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RATE_LIMITER";
        d.displayName = "Rate Limiter";
        d.category = "Signal Conditioning";
        d.standard = "Control";
        d.summary = "Slew rate limiter restricting maximum rising and falling rate of change per scan cycle";
        d.inputs = { {"in", "Float", "Demanded target value"} };
        d.outputs = { {"out", "Float", "Rate-bounded output trajectory"} };
        d.parameters = {
            {"rising_rate", "Float", "1.0", "Maximum positive change permitted per scan cycle"},
            {"falling_rate", "Float", "1.0", "Maximum negative change permitted per scan cycle"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RMS";
        d.displayName = "True RMS";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Sliding rectangular window true root-mean-square calculation";
        d.formulaOrTiming = "RMS = sqrt( (1 / N) * sum(x[n - k]^2) for k=0..N-1 )";
        d.inputs = { {"in", "Float", "Input waveform signal sample"} };
        d.outputs = { {"out", "Float", "Calculated true RMS amplitude"} };
        d.parameters = {
            {"window_size", "Integer", "16", "Sliding window integration buffer length (1..64 samples)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DEADBAND";
        d.displayName = "Deadband";
        d.category = "Signal Conditioning";
        d.standard = "Control";
        d.summary = "Static deadband filter zeroing signal within +/- threshold around center";
        d.inputs = { {"in", "Float", "Input variable"} };
        d.outputs = { {"out", "Float", "Deadband-filtered variable"} };
        d.parameters = {
            {"deadband", "Float", "0.05", "Half-width threshold around baseline"},
            {"center", "Float", "0.0", "Baseline center point"}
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
    {
        ElementDocInfo d;
        d.typeId = "WASHOUT";
        d.displayName = "Washout Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Highpass";
        d.summary = "High-pass / DC-blocking washout filter with tunable decay time constant";
        d.detailedDescription =
            "Passes transient changes in the input while washing out (attenuating) steady-state DC offsets. "
            "Implemented as a discrete single-pole highpass filter: y[n] = alpha * (y[n-1] + x[n] - x[n-1]). "
            "Commonly used in power system stabilizers, sensor baseline drift rejection, and dynamic trend extractors.";
        d.formulaOrTiming =
            "y[n] = alpha * (y[n-1] + x[n] - x[n-1])\n"
            "alpha = T_washout / (T_washout + dt)";
        d.inputs = {
            {"in", "Float", "Raw input signal sample containing dynamic variations and DC drift"}
        };
        d.outputs = {
            {"out", "Float", "High-pass filtered dynamic signal with DC offset washed out"}
        };
        d.parameters = {
            {"time_constant", "Float", "1.0", "Washout decay time constant in seconds (higher = longer transient retention)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DERIVATIVE";
        d.displayName = "Filtered Derivative";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Math";
        d.summary = "First-order numerical derivative with configurable lowpass noise suppression filter";
        d.detailedDescription =
            "Calculates the time rate of change dx/dt while suppressing high-frequency quantization noise and spikes. "
            "Combines backward finite differencing with a cascaded single-pole lowpass filter: "
            "raw_d = (x[n] - x[n-1]) / dt; y[n] = y[n-1] + alpha * (raw_d - y[n-1]).";
        d.formulaOrTiming =
            "d/dt = (x[n] - x[n-1]) / dt\n"
            "y[n] = y[n-1] + alpha * (gain * d/dt - y[n-1])";
        d.inputs = {
            {"in", "Float", "Input signal for slope / rate of change calculation"}
        };
        d.outputs = {
            {"out", "Float", "Filtered rate of change output (units per second)"}
        };
        d.parameters = {
            {"gain", "Float", "1.0", "Scaling multiplier applied to derivative"},
            {"filter_alpha", "Float", "0.2", "Lowpass smoothing factor (0.01 = heavy filtering, 1.0 = raw differencing)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PEAK_DETECTOR";
        d.displayName = "Peak Detector";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Instantaneous attack peak tracker with exponential decay envelope follower";
        d.detailedDescription =
            "Tracks peak signal amplitudes with near-zero attack time and a configurable exponential decay rate. "
            "When |x[n]| exceeds current peak, the peak immediately updates to |x[n]|. When |x[n]| is below the peak, "
            "the tracked value decays exponentially: peak[n] = peak[n-1] * decay_factor. Supports synchronous reset.";
        d.formulaOrTiming =
            "if |x[n]| > peak[n-1]: peak[n] = |x[n]|\n"
            "else: peak[n] = peak[n-1] * decay_factor  (0.0 < decay < 1.0)";
        d.inputs = {
            {"in", "Float", "Input waveform or measurement signal"},
            {"reset", "Bool", "Optional synchronous reset â€” clears tracked peak to 0 on active high"}
        };
        d.outputs = {
            {"peak", "Float", "Current envelope / peak amplitude output"}
        };
        d.parameters = {
            {"decay_factor", "Float", "0.995", "Per-scan decay multiplier (closer to 1.0 = slower decay / longer hold)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MEDIAN_FILTER";
        d.displayName = "Median Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Non-linear";
        d.summary = "Sliding-window median rank filter for impulse, spike, and salt-and-pepper noise rejection";
        d.detailedDescription =
            "Non-linear digital filter that removes impulsive noise spikes without blurring sharp step transitions. "
            "Stores the last N samples in a circular buffer, sorts the window, and outputs the median (middle) element. "
            "Window length N can be configured from 3 to 15 (must be odd).";
        d.inputs = { {"in", "Float", "Input signal containing potential spike noise"} };
        d.outputs = { {"out", "Float", "Filtered output with outliers and spikes eliminated"} };
        d.parameters = {
            {"window_length", "Integer", "5", "Filter window length (odd integer 3..15, default 5)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ZERO_CROSSING";
        d.displayName = "Zero Crossing Detector";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Hysteresis-protected bipolar waveform zero-crossing frequency and period calculator";
        d.detailedDescription =
            "Calculates waveform frequency in Hertz by counting scan cycles between positive zero crossings with Schmitt-trigger "
            "hysteresis noise rejection. Scan cadence is derived dynamically from the runtime. Supports synchronous reset.";
        d.formulaOrTiming =
            "frequency_hz = scan_rate / samples_since_crossing\n"
            "Crossing detected on transition across +/- hysteresis band";
        d.inputs = {
            {"in", "Float", "AC input waveform sample"},
            {"reset", "Bool", "Optional synchronous reset â€” clears measured frequency to 0 on active high"}
        };
        d.outputs = {
            {"freq_hz", "Float", "Calculated fundamental frequency in Hertz"}
        };
        d.parameters = {
            {"hysteresis", "Float", "0.05", "Schmitt-trigger hysteresis noise band around zero to prevent chatter"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "LUT_1D";
        d.displayName = "1D Lookup Table (LUT)";
        d.category = "Signal Conditioning";
        d.standard = "DSP / Linearization";
        d.summary = "Piecewise-linear 1D lookup table for arbitrary transfer function or linearization curves";
        d.detailedDescription =
            "Implements a piecewise-linear interpolating lookup table. Define up to 16 breakpoints as (x, y) "
            "pairs in the properties. The element linearly interpolates between breakpoints and clamps flat at the "
            "first and last values outside the defined range. Commonly used for sensor linearization and calibration.";
        d.inputs = { {"in", "Float", "Input abscissa (x-axis lookup value)"} };
        d.outputs = { {"out", "Float", "Interpolated ordinate (y-axis result)"} };
        d.parameters = {
            {"num_points", "Integer", "2", "Number of active breakpoint coordinates (2..16)"},
            {"points", "String", "0:0, 100:100", "Comma-separated breakpoint pairs x:y in ascending x order"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TOTALIZER";
        d.displayName = "Totalizer / Integrator";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "High-precision trapezoidal numerical integrator with Kahan summation and time base scaling";
        d.detailedDescription =
            "Calculates running cumulative total using trapezoidal numerical integration with 48-bit equivalent Kahan compensation "
            "for lost low-order mantissa bits. Scaled by configurable time base (seconds, minutes, hours). Supports synchronous reset and upper limit clamp.";
        d.formulaOrTiming =
            "avg_rate = 0.5 * (in[n] + in[n-1])\n"
            "delta = (avg_rate * (scan_dt / time_base_sec)) * scale_factor\n"
            "accumulator += delta   (Kahan compensated, clamped to max_limit if > 0)";
        d.inputs = {
            {"rate", "Float", "Rate input signal (units per time base)"},
            {"reset", "Bool", "Resets total accumulator and compensation to zero"}
        };
        d.outputs = {
            {"total", "Float", "Accumulated total integral value"}
        };
        d.parameters = {
            {"time_base_sec", "Float", "60.0", "Time base divisor in seconds (1.0 = seconds, 60.0 = minutes, 3600.0 = hours)"},
            {"scale_factor", "Float", "1.0", "Output scaling multiplier"},
            {"max_limit", "Float", "0.0", "Upper clamp limit (0.0 = unlimited)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MIN_MAX_HOLD";
        d.displayName = "Min/Max Hold";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Captures and holds running minimum, maximum, or span since last reset";
        d.detailedDescription =
            "Tracks running minimum and maximum values seen since the last reset. "
            "Outputs selectable value (Peak Max, Peak Min, or Peak Span / Range) with synchronous reset.";
        d.formulaOrTiming =
            "mode 0: out = max_val (Peak Max)\n"
            "mode 1: out = min_val (Peak Min)\n"
            "mode 2: out = max_val - min_val (Span)";
        d.inputs = {
            {"in", "Float", "Input signal to track"},
            {"reset", "Bool", "Resets both min and max registers to current input sample"}
        };
        d.outputs = {
            {"out", "Float", "Selected peak hold value (Max, Min, or Span)"}
        };
        d.parameters = {
            {"mode", "Integer", "0", "Output mode: 0 = Peak Max, 1 = Peak Min, 2 = Peak Span (Max - Min)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }
}

void HelpManager::initializeCatalogDspProt()
{
    initializeCatalogProtection();
    initializeCatalogDsp();
}
