#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogProtection()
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
        d.summary = "Dual-slope percentage restrained differential protection relay element";
        d.detailedDescription = "Phase percentage differential element with dual-slope restraint. Evaluates operating current (vector difference) versus restraint current (scalar average). Operates if I_op exceeds pickup threshold and the dual-slope boundary.";
        d.formulaOrTiming = 
            "I_op  = |I_w1 + I_w2|\n"
            "I_rst = (|I_w1| + |I_w2|) / 2\n"
            "Restraint boundary: Slope 1 up to I_break; Slope 2 beyond I_break.";
        d.inputs = {
            {"Winding1", "Complex Phasor", "Winding 1 (primary) complex current phasor"},
            {"Winding2", "Complex Phasor", "Winding 2 (secondary) complex current phasor"}
        };
        d.outputs = {
            {"Trip", "Bool", "Differential trip flag (TRUE when operating current exceeds restraint boundary)"}
        };
        d.parameters = {
            {"pickup", "Float", "0.3", "Minimum operating current pickup in per-unit"},
            {"slope1", "Float", "0.25", "Slope 1 restraint ratio (low-current region, e.g. 25%)"},
            {"slope2", "Float", "0.70", "Slope 2 restraint ratio (high-current CT saturation region, e.g. 70%)"},
            {"break_point", "Float", "2.0", "Restraint current breakpoint where Slope 2 takes effect (per-unit)"}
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
        d.summary = "Mho impedance circle transmission line distance protection relay";
        d.detailedDescription = "Calculates apparent impedance Z = V / I and operates if Z lies within the circular mho reach characteristic on the R-X complex impedance plane.";
        d.formulaOrTiming = 
            "Apparent Z = V_c / I_c = R + jX\n"
            "Mho circle: Diameter from origin to reach * exp(j * reach_angle).\n"
            "Operates if Z is inside circle and directional security is satisfied.";
        d.inputs = {
            {"Voltage", "Complex Phasor", "Complex voltage phasor input (V_c)"},
            {"Current", "Complex Phasor", "Complex current phasor input (I_c)"}
        };
        d.outputs = {
            {"Trip", "Bool", "Distance zone trip command"}
        };
        d.parameters = {
            {"reach", "Float", "10.0", "Impedance reach magnitude |Z| in Ohms primary/secondary"},
            {"reach_angle_deg", "Float", "75.0", "Transmission line characteristic impedance angle in degrees"},
            {"offset", "Float", "0.0", "Reverse offset reach for directional mho lens"}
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
        d.displayName = "Three-Phase Phasor";
        d.category = "Protection & Control";
        d.standard = "DFT / IEC 60255";
        d.summary = "Coordinated 3-phase complex phasor extractor with frequency synchronization";
        d.detailedDescription = "Computes 3-phase complex phasors (Pa, Pb, Pc) simultaneously from 3 instantaneous phase samples with frequency tracking and shared reference alignment.";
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
}
