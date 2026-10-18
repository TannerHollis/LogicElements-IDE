#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogDspProt()
{
    // =========================================================================
    // 1. Protection & Control Elements
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "OVERCURRENT_51";
        d.displayName = "Inverse Overcurrent (51)";
        d.category = "Protection & Control";
        d.standard = "ANSI 51";
        d.summary = "ANSI/IEEE 51 inverse-time complex phasor overcurrent trip element";
        d.detailedDescription = "IEC/IEEE inverse-time overcurrent element (ANSI 51). Evaluates complex phasor current magnitude against pickup threshold and integrates operate/reset time curves. Features directional enable gating: the enable input is AND'd with the pickup evaluation before the timing accumulator. Only an enabled element with per-unit current M > 1 accrues operate time; otherwise it cools along the reset curve and cannot trip.";
        d.formulaOrTiming = 
            "t_operate = time_dial * (A / (M^p - 1) + B),   M = |i_c| / pickup  (for M > 1)\n"
            "t_reset   = time_dial * (4.6 / (1 - M^2))                          (for M < 1)\n"
            "Trip condition: Cumulative integral of (dt / t_operate) >= 1.0";
        d.inputs = {
            {"Current", "Complex Phasor", "Complex phasor input (i_c); magnitude drives inverse-time curve"},
            {"Enable", "Bool", "Directional / supervisory enable. When FALSE, cools along reset curve and never trips"}
        };
        d.outputs = {
            {"Trip", "Bool", "Trip command signal (TRUE when cumulative operate accumulator reaches 1.0)"}
        };
        d.parameters = {
            {"pickup", "Float", "5.0", "Current pickup threshold in primary Amperes (|i_c| > pickup triggers timing)"},
            {"time_dial", "Float", "1.0", "Time dial multiplier scaling operating and reset curves"},
            {"curve_type", "String", "IEC Very Inverse", "Standard curve selection: IEC Normal, IEC Very, IEC Extreme, IEEE Moderate, IEEE Very, IEEE Extreme"},
            {"curve_a", "Float", "13.5", "Custom curve parameter A (used when curve_type is Custom)"},
            {"curve_b", "Float", "0.0", "Custom curve parameter B (used when curve_type is Custom)"},
            {"curve_p", "Float", "1.0", "Custom curve exponent parameter p (used when curve_type is Custom)"},
            {"reset_time_s", "Float", "0.1", "Minimum cool-down / electromechanical reset time constant in seconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "overcurrent--overcurrent_51";
        d.exampleJson = "{\n  \"name\": \"OC51_PhaseA\",\n  \"type\": \"OVERCURRENT_51\",\n  \"pickup\": 600.0,\n  \"time_dial\": 1.0,\n  \"curve_type\": \"IEC_VERY\"\n}";
        d.exampleDisasm = "[0000]  OVERCURRENT_51 BLK[0]  -> 2->1 [CMPLX[0] | T_BOOL[0] | T_BOOL[1]]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PID";
        d.displayName = "PID Controller";
        d.category = "DSP & Filtering";
        d.standard = "Control";
        d.summary = "Proportional-Integral-Derivative closed-loop feedback controller with anti-windup clamping";
        d.detailedDescription = "Industrial PID feedback controller with configurable proportional (Kp), integral (Ki), and derivative (Kd) terms. Includes output limit clamping and integrator anti-windup protection.";
        d.formulaOrTiming = "u(t) = Kp * e(t) + Ki * integral(e(t) dt) + Kd * de(t)/dt\nClamped to: out_min <= u(t) <= out_max";
        d.inputs = {
            {"Setpoint", "Float", "Target reference setpoint (SP)"},
            {"ProcessValue", "Float", "Measured process feedback variable (PV)"}
        };
        d.outputs = {
            {"ControlOutput", "Float", "Clamped control effort output variable (MV)"}
        };
        d.parameters = {
            {"kp", "Float", "1.0", "Proportional gain coefficient"},
            {"ki", "Float", "0.0", "Integral gain coefficient"},
            {"kd", "Float", "0.0", "Derivative gain coefficient"},
            {"out_min", "Float", "0.0", "Minimum allowable control output clamp"},
            {"out_max", "Float", "100.0", "Maximum allowable control output clamp"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleJson = "{\n  \"name\": \"PID1\",\n  \"type\": \"PID\",\n  \"kp\": 2.5,\n  \"ki\": 0.1,\n  \"kd\": 0.05,\n  \"out_min\": 0.0,\n  \"out_max\": 100.0\n}";
        d.exampleDisasm = "[0000]  PID            FLOAT[0]     FLOAT[1]     -> T_FLOAT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIFF_87";
        d.displayName = "Differential Protection (87)";
        d.category = "Protection & Control";
        d.standard = "ANSI 87";
        d.summary = "ANSI 87 multi-phasor percentage differential relay with dual-slope restraint";
        d.detailedDescription = "Evaluates operate current (vector sum of phasors) against restraint current (scalar average or maximum magnitude). Features dual-slope restraint characteristic with knee point to prevent false trips during CT saturation or external through-faults.";
        d.formulaOrTiming = 
            "I_operate   = |sum(I_k)|\n"
            "I_restraint = (sum(|I_k|)) / 2\n"
            "Trip threshold: o87p + (I_rst < irs1 ? slp1 * I_rst : slp1 * irs1 + slp2 * (I_rst - irs1))";
        d.inputs = {
            {"PhasorA", "Complex Phasor", "Primary winding complex phasor current"},
            {"PhasorB", "Complex Phasor", "Secondary winding complex phasor current (with phase compensation applied)"}
        };
        d.outputs = {
            {"Trip", "Bool", "Differential trip boolean output"}
        };
        d.parameters = {
            {"o87p", "Float", "0.3", "Minimum differential pickup current (per unit)"},
            {"slp1", "Float", "0.25", "Slope 1 restraint percentage (for normal load and minor through-faults)"},
            {"irs1", "Float", "1.5", "Restraint current knee point between slope 1 and slope 2"},
            {"slp2", "Float", "0.60", "Slope 2 restraint percentage (for high-current through-fault CT saturation)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIST_21";
        d.displayName = "Distance Relay (21)";
        d.category = "Protection & Control";
        d.standard = "ANSI 21";
        d.summary = "ANSI 21 distance / impedance protection element with Mho and Quad zones";
        d.detailedDescription = "Calculates apparent loop impedance Z = V / I and compares against reach settings on the complex R-X impedance plane. Supports memory voltage polarization for zero-voltage close-in faults.";
        d.formulaOrTiming = "Apparent Impedance Z = V_phase / I_phase\nTrip if Z falls inside Mho circle or quadrilateral boundary";
        d.inputs = {
            {"Voltage", "Complex Phasor", "Line voltage phasor (V)"},
            {"Current", "Complex Phasor", "Line current phasor (I)"}
        };
        d.outputs = {
            {"Trip", "Bool", "Distance zone trip boolean signal"}
        };
        d.parameters = {
            {"reach", "Float", "10.0", "Zone positive-sequence reach impedance (Ohms)"},
            {"line_angle", "Float", "75.0", "Transmission line characteristic angle in degrees"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASOR_1P";
        d.displayName = "1P Phasor Extraction";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "Dynamic DFT sliding window phasor magnitude and angle extraction with self-sync";
        d.detailedDescription = "Extracts continuous fundamental frequency complex phasor (magnitude and phase angle) from raw instantaneous ADC voltage or current samples using a discrete Fourier transform sliding window. Supports dynamic frequency tracking via the Freq input and optional reference alignment.";
        d.formulaOrTiming = "X = (2/N) * sum( x[k] * exp(-j * 2*pi*k / N) ) for k = 0..N-1\nDFT window N is dynamically scaled by Freq input (N = Fs / Freq)";
        d.inputs = {
            {"Sample", "Float", "Instantaneous input sample from ADC or signal generator"},
            {"Sync", "Complex Phasor", "Optional reference phasor for phase alignment / sync"},
            {"Freq", "Float", "Measured system frequency in Hz (dynamically scales DFT window)"}
        };
        d.outputs = {
            {"Phasor", "Complex Phasor", "Extracted fundamental complex phasor"}
        };
        d.parameters = {
            {"samples_per_cycle", "Integer", "16", "Nominal samples per power cycle (DFT buffer size, default 16)"},
            {"self_sync", "Bool", "false", "When true, output angle is 0-degree self-referenced; when false, referenced to Sync"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASOR_3P";
        d.displayName = "3P Phasor Extraction";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "3-Phase simultaneous dynamic sliding window phasor extraction";
        d.detailedDescription = "Processes 3-phase instantaneous samples (Sa, Sb, Sc) simultaneously to extract three synchronized fundamental complex phasors with dynamic frequency tracking and shared reference alignment.";
        d.inputs = {
            {"Sa", "Float", "Phase A instantaneous sample"},
            {"Sb", "Float", "Phase B instantaneous sample"},
            {"Sc", "Float", "Phase C instantaneous sample"},
            {"Sync", "Complex Phasor", "Common reference phasor for 3-phase synchronization"},
            {"Freq", "Float", "System frequency in Hz for dynamic DFT scaling"}
        };
        d.outputs = {
            {"Pa", "Complex Phasor", "Phase A fundamental complex phasor"},
            {"Pb", "Complex Phasor", "Phase B fundamental complex phasor"},
            {"Pc", "Complex Phasor", "Phase C fundamental complex phasor"}
        };
        d.parameters = {
            {"samples_per_cycle", "Integer", "16", "Nominal samples per power cycle (DFT buffer size, default 16)"},
            {"self_sync", "Bool", "false", "When true, output angles are 0-degree self-referenced; when false, referenced to Sync"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FREQ_EST";
        d.displayName = "Frequency Estimator";
        d.category = "Protection & Control";
        d.standard = "Grid / 81";
        d.summary = "Power grid system frequency estimator from waveform zero crossings (ANSI 81)";
        d.detailedDescription = "Measures power grid frequency by tracking waveform zero crossings with Schmitt-trigger hysteresis, sub-sample interpolation, and digital smoothing. Emits calculated system frequency in Hertz and a Lock validity flag.";
        d.inputs = {
            {"Sample", "Float", "Input AC voltage or current waveform instantaneous sample"}
        };
        d.outputs = {
            {"Freq", "Float", "Estimated system fundamental frequency in Hz"},
            {"Lock", "Bool", "True when tracking is locked within valid bounds [min_freq, max_freq]"}
        };
        d.parameters = {
            {"nominal_freq_hz", "Float", "60.0", "Fallback center frequency on loss of signal (50.0 or 60.0 Hz)"},
            {"hysteresis", "Float", "0.05", "Schmitt-trigger zero-crossing noise deadband threshold"},
            {"min_freq_hz", "Float", "45.0", "Minimum valid frequency cutoff"},
            {"max_freq_hz", "Float", "65.0", "Maximum valid frequency cutoff"},
            {"filter_alpha", "Float", "0.0", "Output smoothing filter factor (0.0 = unfiltered, 1.0 = heavy smoothing)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SYM_COMP";
        d.displayName = "Symmetrical Components";
        d.category = "Protection & Control";
        d.standard = "Power / Fortescue";
        d.summary = "Fortescue symmetrical component sequence phasor decomposition (V1, V2, V0)";
        d.detailedDescription = "Decomposes unbalanced 3-phase complex phasors into Positive Sequence (V1), Negative Sequence (V2), and Zero Sequence (V0) components.";
        d.formulaOrTiming = 
            "V0 = (Va + Vb + Vc) / 3\n"
            "V1 = (Va + a*Vb + a^2*Vc) / 3   where a = exp(j*120 deg)\n"
            "V2 = (Va + a^2*Vb + a*Vc) / 3";
        d.inputs = {
            {"Va", "Complex Phasor", "Phase A complex phasor"},
            {"Vb", "Complex Phasor", "Phase B complex phasor"},
            {"Vc", "Complex Phasor", "Phase C complex phasor"}
        };
        d.outputs = {
            {"V1_pos", "Complex Phasor", "Positive-sequence phasor"},
            {"V2_neg", "Complex Phasor", "Negative-sequence phasor"},
            {"V0_zero", "Complex Phasor", "Zero-sequence phasor"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "PHASE_COMP";
        d.displayName = "Phase Compensation";
        d.category = "Protection & Control";
        d.standard = "SEL Matrix";
        d.summary = "Transformer vector group phase and zero-sequence compensation matrix";
        d.detailedDescription = "Applies transformer vector group phase shifts (indices 1 to 12) to compensate for delta-wye winding angular shifts in differential protection.";
        d.inputs = {
            {"PhasorIn", "Complex Phasor", "Input complex phasor"}
        };
        d.outputs = {
            {"PhasorOut", "Complex Phasor", "Compensated complex phasor"}
        };
        d.parameters = {
            {"compensation", "Integer", "1", "Compensation matrix index (1-12 matching SEL relay standards)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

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
        d.displayName = "RMS Extractor";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Root-Mean-Square calculation over a sliding circular window buffer";
        d.formulaOrTiming = "RMS = sqrt( (1 / window_size) * sum(x[k]^2) )";
        d.inputs = { {"in", "Float", "AC signal waveform sample"} };
        d.outputs = { {"out", "Float", "Continuous True RMS magnitude"} };
        d.parameters = {
            {"window_size", "Integer", "16", "Sliding window buffer size in discrete samples (1..128)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DEADBAND";
        d.displayName = "Deadband Filter";
        d.category = "Signal Conditioning";
        d.standard = "Control";
        d.summary = "Deadband suppression filter eliminating sensor noise jitter around zero or center baseline";
        d.inputs = { {"in", "Float", "Input signal"} };
        d.outputs = { {"out", "Float", "Output signal with center deadband suppressed"} };
        d.parameters = {
            {"threshold", "Float", "0.0", "Deadband half-width threshold around center"},
            {"center", "Float", "0.0", "Nominal center reference baseline value"}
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
        d.displayName = "Phasor Phase Shift";
        d.category = "Protection & Control";
        d.standard = "DSP/Phasor";
        d.summary = "Rotates a complex phasor by a configurable angle offset in degrees";
        d.formulaOrTiming =
            "out = in * exp(j * shift_deg * pi / 180)\n"
            "Equivalent to: magnitude unchanged, angle = angle(in) + shift_deg";
        d.inputs = { {"in", "Complex Phasor", "Input complex phasor to rotate"} };
        d.outputs = { {"out", "Complex Phasor", "Phase-rotated output phasor"} };
        d.parameters = {
            {"shift_deg", "Float", "0.0", "Rotation angle to add in degrees (positive = leading, negative = lagging)"}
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
        d.standard = "DSP / HPF";
        d.summary = "High-pass washout (DC blocking) filter — passes rate-of-change, removes steady-state offset";
        d.detailedDescription =
            "The washout filter is a discrete high-pass filter that removes the DC component and steady-state "
            "value from a signal, leaving only the transient or oscillatory component. It is widely used in "
            "power system stabilizers (PSS) and damping controllers to prevent integrator windup.";
        d.formulaOrTiming =
            "y[n] = alpha * (y[n-1] + x[n] - x[n-1])   (0.0 <= alpha <= 1.0)";
        d.inputs = { {"in", "Float", "Input signal with DC component"} };
        d.outputs = { {"out", "Float", "AC component of input with DC removed"} };
        d.parameters = {
            {"alpha", "Float", "0.95", "High-pass filter smoothing coefficient (0.0 to 1.0)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DERIVATIVE";
        d.displayName = "Derivative (dX/dt)";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Approximates the instantaneous rate of change (derivative) of an input signal with lowpass smoothing";
        d.formulaOrTiming =
            "raw = (x[n] - x[n-1]) * scan_rate * gain\n"
            "out = y[n-1] + alpha * (raw - y[n-1])   (filtered numerical derivative)";
        d.inputs = {
            {"in", "Float", "Input signal to differentiate (x)"},
            {"alpha", "Float", "Optional dynamic lowpass smoothing factor override (0.0 to 1.0)"}
        };
        d.outputs = { {"out", "Float", "Filtered rate of change output (dx/dt * gain)"} };
        d.parameters = {
            {"alpha", "Float", "0.8", "Lowpass smoothing factor (0.0 to 1.0; 1.0 = raw derivative)"},
            {"gain", "Float", "1.0", "Optional derivative gain / engineering unit multiplier"}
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
        d.summary = "Tracks and holds the running peak (maximum absolute value) of a signal with configurable decay";
        d.formulaOrTiming =
            "if |in| >= peak: peak = |in|\n"
            "else: peak = peak * decay_rate   (exponential droop)";
        d.inputs = {
            {"in", "Float", "Input signal to envelope-detect"}
        };
        d.outputs = { {"out", "Float", "Running peak hold envelope value"} };
        d.parameters = {
            {"decay_rate", "Float", "0.995", "Per-scan decay multiplier (0.0 to 1.0; 1.0 = infinite hold)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MEDIAN_FILTER";
        d.displayName = "Median Filter";
        d.category = "Signal Conditioning";
        d.standard = "DSP";
        d.summary = "Sliding-window median filter for robust outlier and impulse noise rejection";
        d.detailedDescription =
            "Maintains a circular buffer of the last N samples and outputs their median value each scan. "
            "Highly effective at rejecting impulse noise and ADC glitches while preserving edges, unlike linear filters.";
        d.inputs = { {"in", "Float", "Raw noisy input signal"} };
        d.outputs = { {"out", "Float", "Median-filtered signal (outlier-robust)"} };
        d.parameters = {
            {"window_size", "Integer", "5", "Number of samples in the median window (odd values: 3..15)"}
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
        d.summary = "Frequency and period counter detecting bipolar waveform transitions with hysteresis";
        d.detailedDescription =
            "Calculates waveform frequency in Hertz by counting scan cycles between positive zero crossings with Schmitt-trigger "
            "hysteresis noise rejection. Scan cadence is derived dynamically from the runtime. Supports synchronous reset.";
        d.formulaOrTiming =
            "frequency_hz = scan_rate / samples_since_crossing\n"
            "Crossing detected on transition across +/- hysteresis band";
        d.inputs = {
            {"in", "Float", "AC input waveform sample"},
            {"reset", "Bool", "Optional synchronous reset — clears measured frequency to 0 on active high"}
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
