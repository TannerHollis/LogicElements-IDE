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
            {"Trip", "Bool", "Trip command signal (TRUE when cumulative operate accumulator reaches 1.0)"},
            {"Pickup", "Bool", "On as soon as the current is above the pickup and Enable is on, long before the trip"}
        };
        d.parameters = {
            {"pickup", "Float", "5.0", "Current pickup threshold in primary Amperes (|i_c| > pickup triggers timing)"},
            {"time_dial", "Float", "1.0", "Time dial multiplier scaling operating and reset curves. With Definite Time, the delay in seconds, or 0 to trip at once"},
            {"curve_type", "String", "IEC Very Inverse", "Standard curve selection: IEC Standard, Very, Extremely, Long-Time, and Short-Time Inverse; US Moderately, plain, Very, Extremely, and Short-Time Inverse, which are the curves U1 to U5; IEEE Moderately, Very, Extremely, Short-Time, and Long-Time Inverse; Definite Time, which trips time_dial seconds after the pickup and resets at once; Custom"},
            {"param_a", "Float", "13.5", "Custom curve parameter A (used when curve_type is Custom)"},
            {"param_b", "Float", "0.0", "Custom curve parameter B (used when curve_type is Custom)"},
            {"param_p", "Float", "1.0", "Custom curve exponent parameter p (used when curve_type is Custom)"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "overcurrent--overcurrent_51";
        d.exampleJson = "{\n  \"name\": \"OC51_PhaseA\",\n  \"type\": \"OVERCURRENT_51\",\n  \"pickup\": 600.0,\n  \"time_dial\": 1.0,\n  \"curve_type\": \"IEC_VERY\"\n}";
        d.exampleDisasm = "[0000]  OVERCURRENT_51 BLK[0]  -> 2->1 [CMPLX[0] | T_BOOL[0] | T_BOOL[1]]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DIRECTIONAL_67";
        d.displayName = "Fault Direction (67)";
        d.category = "Protection & Control";
        d.standard = "ANSI 67 / 32";
        d.summary = "Tells whether a fault is in front of or behind the relay, from an impedance or an angle";
        d.detailedDescription = "Compares a current with a voltage. Connect Forward or Reverse to the Enable input of an overcurrent element to make that one directional. The method Impedance is for the negative and zero sequence, where a fault in front shows the negative impedance of the source behind the relay. The method Angle is for phases and the positive sequence. If the voltage collapses, it uses the voltage from before the fault, and then keeps its last answer until the current is gone.";
        d.formulaOrTiming =
            "Impedance: z = Re[V * conj(I * 1<angle)] / |I|^2\n"
            "           Forward if z < (1 + m) * z_forward - m * |V| / |I|, Reverse if z > (1 - m) * z_reverse + m * |V| / |I|, with m = margin\n"
            "Angle:     Forward if the current lags the voltage by angle +/- sector, Reverse if it does in the opposite direction";
        d.inputs = {
            {"V", "Complex Phasor", "Voltage: of the negative or zero sequence, of the positive sequence, or of a phase"},
            {"I", "Complex Phasor", "Current of the same kind"},
            {"Enable", "Bool", "FALSE turns both answers off. On if not connected"},
            {"Restraint", "Complex Phasor", "Optional: a current, such as the positive sequence. I has to be larger than restraint_ratio times this one"}
        };
        d.outputs = {
            {"Forward", "Bool", "The fault is in front of the relay"},
            {"Reverse", "Bool", "The fault is behind the relay"},
            {"Measured", "Float", "The impedance z, or the angle by which the current lags, in degrees"}
        };
        d.parameters = {
            {"method", "String", "Impedance", "Impedance or Angle"},
            {"angle", "Float", "60.0", "Impedance: angle of the line. Angle: how far the current lags in the most sensitive direction. In degrees"},
            {"z_forward", "Float", "0.0", "Impedance: forward below this value. Half of the impedance of the line is a good start"},
            {"z_reverse", "Float", "as z_forward", "Impedance: reverse above this value"},
            {"margin", "Float", "0.25", "Impedance: moves the two limits apart. 0 turns it off"},
            {"sector", "Float", "90.0", "Angle: largest angle to either side, up to 90 degrees"},
            {"min_current", "Float", "0.1", "Least current for an answer, or for Forward"},
            {"min_current_reverse", "Float", "as min_current", "Impedance: least current for Reverse"},
            {"min_voltage", "Float", "1.0", "Angle: below this voltage, the memory is used"},
            {"restraint_ratio", "Float", "0.0", "Least current as a part of the current at Restraint. 0 turns it off"},
            {"memory_time", "Float", "0.1", "Angle: how long the memory is used, in seconds"},
            {"without_voltage", "String", "Neither", "Angle: the answer if there was no voltage since the current began: Neither or Forward"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "directional_67";
        d.exampleJson = "{\n  \"name\": \"32Q\",\n  \"type\": \"DIRECTIONAL_67\",\n  \"angle\": 64,\n  \"z_forward\": 0.5,\n  \"z_reverse\": 0.6,\n  \"min_current\": 0.5\n}";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RECLOSE_79";
        d.displayName = "Reclosing Relay (79)";
        d.category = "Protection & Control";
        d.standard = "ANSI 79";
        d.summary = "Closes a breaker again after a trip, with up to eight shots, then goes to lockout";
        d.detailedDescription = "Only Start and Closed have to be connected. After a trip, the element waits for the open time of the shot, closes the breaker, and starts over if it stays closed for the reset time. After the last shot, it goes to lockout. The other inputs let you build your own scheme: use Shot to choose between fast and slow trips, Permit for a voltage or synchronism check, Advance to follow another recloser, and Dead_Time to calculate the open time yourself. It never closes while Start is on.";
        d.formulaOrTiming =
            "State: 0 off, 1 ready, 2 waits for the breaker to open, 3 open time, 4 waits for Permit, 5 closing, 6 closed again, 7 lockout\n"
            "Reason: 1 last shot, 2 Block, 3 opened without a start, 4 didn't open, 5 didn't close, 6 no Permit in time, 7 just switched on";
        d.inputs = {
            {"Start", "Bool", "A trip that wants a reclosing"},
            {"Closed", "Bool", "The breaker is closed"},
            {"Enable", "Bool", "FALSE turns the element off. On if not connected"},
            {"Block", "Bool", "Goes to lockout, and stays there"},
            {"Pause", "Bool", "Holds the open time and the closing. The times until the shots start over begin again, so connect a pickup to prevent that during a fault"},
            {"Permit", "Bool", "Allows the closing when the open time is over. On if not connected"},
            {"Advance", "Bool", "Counts one shot for each rising edge"},
            {"Reset", "Bool", "A rising edge ends a lockout, or the wait after a reclosing, if the breaker is closed"},
            {"Dead_Time", "Float", "Above 0: the open time in seconds, instead of the one from the list"}
        };
        d.outputs = {
            {"Close", "Bool", "Close the breaker"},
            {"Ready", "Bool", "Closed, with all shots left"},
            {"Cycle", "Bool", "From the start until the shots start over, or until lockout"},
            {"Lockout", "Bool", "It doesn't close any more"},
            {"Success", "Bool", "On for one scan when the breaker stayed closed for the reset time"},
            {"Shot", "Integer", "Shots that were used. In lockout, the number of all shots"},
            {"State", "Integer", "What it does now, as listed above"},
            {"Reason", "Integer", "Why it is in lockout, as listed above"},
            {"Time_Left", "Float", "Seconds until the time of this state is over"}
        };
        d.parameters = {
            {"shots", "Integer", "2", "Number of shots, 0 to 8"},
            {"open_time_1 to open_time_8", "Float", "0.5, 10.0", "Open time before each shot, in seconds. Without one of its own, a shot uses the time before it"},
            {"open_time_from", "String", "Breaker open", "Where the open time starts: Breaker open or Start"},
            {"reset_time", "Float", "30.0", "Closed time after which the shots start over, in seconds"},
            {"lockout_reset_time", "Float", "10.0", "The same after a lockout. 0: only the input Reset ends it"},
            {"close_mode", "String", "Until closed", "Until closed: the signal ends when the breaker is closed. Pulse: it always lasts close_time"},
            {"close_time", "Float", "1.0", "Longest time of the close signal, in seconds"},
            {"permit_timeout", "Float", "10.0", "Longest wait for Permit, then lockout. 0: no limit"},
            {"trip_timeout", "Float", "1.0", "Longest time for the breaker to open, then lockout. 0: no limit"},
            {"opened_without_start", "String", "Lockout", "If the breaker opens without a start: Lockout, Ignore, or Reclose"},
            {"power_up", "String", "Lockout", "At the start with a closed breaker: Lockout or Ready. An open breaker always means lockout"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "reclose_79";
        d.exampleJson = "{\n  \"name\": \"79\",\n  \"type\": \"RECLOSE_79\",\n  \"shots\": 3,\n  \"open_time_1\": 0.5,\n  \"open_time_2\": 15,\n  \"reset_time\": 30\n}";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "BREAKER_FAILURE_50BF";
        d.displayName = "Breaker Failure (50BF)";
        d.category = "Protection & Control";
        d.standard = "ANSI 50BF";
        d.summary = "Trips the breakers around one that got a trip and didn't open in time";
        d.detailedDescription = "Connect the trip of the breaker to Start, and the currents through it to A, B, and C. If a current still flows after the trip time, the output Trip comes on, for the breakers around. Retrip gives the same breaker a second chance. For trips without much current, such as a mechanical trip of a transformer, set Still Closed If to Either, and connect a contact to Closed. The trip time has to be longer than the breaker needs to open, plus one period for the phasor, plus a margin.";
        d.formulaOrTiming = "Example at 60 Hz: 3 periods for the breaker + 1 for the phasor + 5 as a margin = 9 periods = 0.15 s";
        d.inputs = {
            {"Start", "Bool", "The breaker got a trip"},
            {"A", "Complex Phasor", "Current through the breaker. One phase is enough"},
            {"B", "Complex Phasor", "Current of the second phase"},
            {"C", "Complex Phasor", "Current of the third phase"},
            {"Closed", "Bool", "A contact of the breaker. Only used if check is Contact or Either"},
            {"Enable", "Bool", "FALSE ends the time and the trip at once. On if not connected"},
            {"Reset", "Bool", "Ends the trip, if reset_mode is Reset input"}
        };
        d.outputs = {
            {"Trip", "Bool", "Trip the breakers around"},
            {"Retrip", "Bool", "Trip the same breaker again, from retrip_time on until it opens"},
            {"Timing", "Bool", "Started, and the breaker is still closed"},
            {"Flowing", "Bool", "A current is above its pickup"},
            {"Time_Left", "Float", "Seconds until the trip"}
        };
        d.parameters = {
            {"check", "String", "Current", "What shows that the breaker is still closed: Current, Contact, Either of them, or None, so that only the start and the time count"},
            {"pickup", "Float", "0.5", "A phase current above this flows"},
            {"ground_pickup", "Float", "0.0", "The same for the sum of the three phases. 0: not used"},
            {"trip_time", "Float", "0.2", "Time from the start to the trip, in seconds"},
            {"retrip_time", "Float", "0.0", "Time from the start to the retrip, in seconds. 0: at once"},
            {"hold_time", "Float", "0.1", "Shortest length of the trip, in seconds"},
            {"seal_in", "Bool", "false", "TRUE: a short start is enough. It then lasts until the breaker is open"},
            {"reset_mode", "String", "Breaker open", "What ends the trip: Breaker open, or Reset input, which also waits for the input Reset"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "breaker_failure_50bf";
        d.exampleJson = "{\n  \"name\": \"50BF\",\n  \"type\": \"BREAKER_FAILURE_50BF\",\n  \"pickup\": 0.5,\n  \"trip_time\": 0.2,\n  \"seal_in\": true\n}";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DISTANCE_21";
        d.displayName = "Distance (21)";
        d.category = "Protection & Control";
        d.standard = "ANSI 21";
        d.summary = "One distance zone for a line: all six fault loops, with mho circles, quadrilaterals, or both";
        d.detailedDescription = "Connect the three voltages and the three currents of the line, as phasors. The element measures the impedance of the six loops: AG, BG, and CG for faults to ground, and AB, BC, and CA for faults between phases. A loop trips if its impedance is inside the zone. Every loop compares its voltage with the voltage from before the fault, so a fault right at the relay still trips if it is in front, and doesn't if it is behind. Use one element for each zone, and add the zone's time with a TON. For a zone that looks behind, such as the reverse zone of POTT or DCB, set direction to Reverse. Don't synchronize the phasors to a voltage that collapses in a fault: the memory needs the angle from before it.";
        d.formulaOrTiming = "Ground loop: Z = Va / (Ia + k0 (Ia + Ib + Ic)), k0 = (Z0 - Z1) / (3 Z1). Phase loop: Z = (Va - Vb) / (Ia - Ib). The plot shows the zone for a fault fed from one end; the source widens the circle backwards.";
        d.inputs = {
            {"VA", "Complex Phasor", "Voltage of phase A"},
            {"VB", "Complex Phasor", "Voltage of phase B"},
            {"VC", "Complex Phasor", "Voltage of phase C"},
            {"IA", "Complex Phasor", "Current of phase A, positive into the line"},
            {"IB", "Complex Phasor", "Current of phase B"},
            {"IC", "Complex Phasor", "Current of phase C"},
            {"Enable", "Bool", "FALSE: no loop trips. On if not connected"},
            {"Block", "Bool", "TRUE: no loop trips. For example from loss of potential or a power swing"},
            {"Phase_Permit", "Bool", "FALSE: the loops between phases don't trip. On if not connected"},
            {"Ground_Permit", "Bool", "FALSE: the loops to ground don't trip. On if not connected"}
        };
        d.outputs = {
            {"Trip", "Bool", "A loop is inside the zone"},
            {"Phase", "Bool", "A loop between phases is inside"},
            {"Ground", "Bool", "A loop to ground is inside"},
            {"AG", "Bool", "The loop A to ground is inside. BG and CG are the same for B and C"},
            {"BG", "Bool", "The loop B to ground is inside"},
            {"CG", "Bool", "The loop C to ground is inside"},
            {"AB", "Bool", "The loop between A and B is inside. BC and CA are the same for the other pairs"},
            {"BC", "Bool", "The loop between B and C is inside"},
            {"CA", "Bool", "The loop between C and A is inside"},
            {"Polarized", "Bool", "The voltage memory is ready. Without it, no loop trips"}
        };
        d.parameters = {
            {"direction", "String", "Forward", "Forward, or Reverse for a zone that looks behind the relay"},
            {"line_angle", "Float", "84", "Angle of the line's positive-sequence impedance, 5 to 90 degrees"},
            {"shape_phase", "String", "Mho", "Shape for the loops between phases: Mho, Quadrilateral, Both, or Off"},
            {"shape_ground", "String", "Mho", "The same for the loops to ground"},
            {"reach_phase", "Float", "6.24", "Reach along the line angle, in secondary ohms"},
            {"reach_ground", "Float", "6.24", "The same for the loops to ground"},
            {"resistance_phase", "Float", "6.24", "Half-width of the quadrilateral, in ohms of resistance"},
            {"resistance_ground", "Float", "12.48", "The same for the loops to ground"},
            {"k0", "Float", "0.726", "Size of the zero-sequence compensation (Z0 - Z1) / (3 Z1)"},
            {"k0_angle", "Float", "-3.69", "Its angle, in degrees"},
            {"tilt", "Float", "-3", "Turns the top of the quadrilateral, -45 to 45 degrees. Negative tilts it down, against overreach when load flows out"},
            {"quad_polarizing", "String", "Negative sequence", "Current that sets the top of a ground quadrilateral: Negative sequence or Zero sequence"},
            {"min_current_phase", "Float", "0.5", "A loop between phases needs at least this much current"},
            {"min_current_ground", "Float", "0.5", "A loop to ground needs at least this much in its phase and in the residual current"},
            {"min_voltage", "Float", "1", "Below this, the positive-sequence voltage is too small to use, and the memory fades"},
            {"memory_time", "Float", "0.25", "Time constant of the voltage memory, in seconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.markdownAnchor = "distance_21";
        d.exampleJson = "{\n  \"name\": \"Z1\",\n  \"type\": \"DISTANCE_21\",\n  \"reach_phase\": 1.56,\n  \"reach_ground\": 1.56,\n  \"line_angle\": 84,\n  \"shape_ground\": \"Both\"\n}";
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
        d.detailedDescription = "Adds the currents of all sides of a zone, each counted into the zone. In a healthy zone, the sum is close to 0. The element trips if the sum is above a limit that grows with the size of the currents, so that errors of the current transformers don't count as a fault. For a transformer, turn on More Pins in the inspector, and connect the harmonics of the sum: switching on a transformer draws a current that looks like a fault, but has a large second harmonic. Set Unrestrained above the largest such current, and faults above it trip whatever the harmonics are. Use one element for each phase. More Pins also has the inputs Enable and Block, and the measured currents. A program that uses any of this needs firmware built with the library of this version, or a newer one.";
        d.formulaOrTiming =
            "Operate   = |A + B + ...|\n"
            "Restraint = |A| + |B| + ...   (or half of it, the average, or the largest)\n"
            "Limit     = o87p + slp1 * Restraint                               up to irs1\n"
            "Limit     = o87p + slp1 * irs1 + slp2 * (Restraint - irs1)        above it\n"
            "If the slope starts at zero, o87p is the lowest limit instead of a part of the sum.";
        d.inputs = {
            {"A, B, ...", "Complex Phasor", "Current of each side, counted into the zone. 2 to 30 of them"},
            {"Second, Fourth, Fifth", "Complex Phasor", "Harmonics of the operate current. With More Pins"},
            {"Enable", "Bool", "FALSE: no trip, but it still measures. On if not connected. With More Pins"},
            {"Block", "Bool", "Holds back the restrained trip, but not the unrestrained one. With More Pins"}
        };
        d.outputs = {
            {"Trip", "Bool", "Restrained or unrestrained trip"},
            {"Restrained", "Bool", "The operate current is above the limit, and nothing blocks. With More Pins"},
            {"Unrestrained", "Bool", "The operate current is above u87p. With More Pins"},
            {"Blocked", "Bool", "A harmonic blocks now. With More Pins"},
            {"Operate", "Float", "Operate current. With More Pins"},
            {"Restraint", "Float", "Restraint current. With More Pins"}
        };
        d.parameters = {
            {"input_count", "Integer", "2", "Number of currents, 2 to 30"},
            {"o87p", "Float", "0.3", "Lowest operate current that trips"},
            {"slp1", "Float", "0.25", "First slope, as a part of the restraint current"},
            {"irs1", "Float", "1.5", "Restraint current where the second slope begins"},
            {"slp2", "Float", "0.6", "Second slope, for large currents that saturate the current transformers"},
            {"slope_from", "String", "Pickup", "Where the first slope starts: Pickup (at o87p) or Zero"},
            {"restraint_mode", "String", "Sum", "Restraint current: Sum, Half sum, Average, or Largest"},
            {"u87p", "Float", "0.0", "Pickup of the unrestrained trip. 0: off"},
            {"harmonics", "String", "Block", "What the second and fourth harmonic do. Block: one above its ratio blocks the trip. Restrain: both raise the limit"},
            {"second_ratio", "Float", "0.15", "Second harmonic, as a part of the operate current, that counts as inrush. 0: not used"},
            {"fourth_ratio", "Float", "0.15", "The same for the fourth harmonic"},
            {"fifth_ratio", "Float", "0.35", "The same for the fifth harmonic, which comes from too much voltage. It always blocks"}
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
            {"self_sync", "Bool", "false", "When true, output angle is 0-degree self-referenced; when false, referenced to Sync"},
            {"harmonic", "Integer", "1", "Which multiple of Freq to measure, such as 2 for the second harmonic. It needs more than two scans in each cycle of the harmonic: at 60 Hz, 300 scans per second for the second one, and 660 for the fifth"}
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
            {"self_sync", "Bool", "false", "When true, output angles are 0-degree self-referenced; when false, referenced to Sync"},
            {"harmonic", "Integer", "1", "Which multiple of Freq to measure, such as 2 for the second harmonic. It needs more than two scans in each cycle of the harmonic: at 60 Hz, 300 scans per second for the second one, and 660 for the fifth"}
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
