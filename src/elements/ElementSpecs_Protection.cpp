#include "stdafx.h"
#include "ElementSpec.h"

namespace {

using Kind = SettingSpec::Kind;
const QColor Protection(198, 40, 40);

SettingSpec number(const QString& key, const QString& label, const QVariant& value, double low, double high, const QString& suffix, const QString& help)
{
    SettingSpec s;
    s.key = key;
    s.label = label;
    s.value = value;
    s.low = low;
    s.high = high;
    s.suffix = suffix;
    s.help = help;
    return s;
}

SettingSpec word(const QString& key, const QString& label, const QStringList& choices, const QString& help, bool changesRows = false)
{
    SettingSpec s;
    s.key = key;
    s.label = label;
    s.kind = Kind::Word;
    s.value = choices.first();
    s.choices = choices;
    s.help = help;
    s.changesRows = changesRows;
    return s;
}

/** A row that the inspector shows only if `when` holds */
SettingSpec only(SettingSpec s, std::function<bool(const ElementData&)> when)
{
    s.shown = std::move(when);
    return s;
}

/** The lowest value shows `text` */
SettingSpec special(SettingSpec s, const QString& text, bool optional = false)
{
    s.special = text;
    s.optional = optional;
    return s;
}

bool is(const ElementData& n, const char* key, const char* word)
{
    return n.getProperty(key).toString().compare(word, Qt::CaseInsensitive) == 0;
}

ElementSpec directional()
{
    ElementSpec e;
    e.type = "DIRECTIONAL_67";
    e.name = "Fault Direction (67)";
    e.title = "67 Direction";
    e.category = "Protection & Control";
    e.standard = "ANSI 67 / 32";
    e.summary = "Tells whether a fault is in front of or behind the relay, from an impedance or an angle";
    e.details = "Compares a current with a voltage. Connect Forward or Reverse to the Enable input of an overcurrent element to make that one directional. The method Impedance is for the negative and zero sequence, where a fault in front shows the negative impedance of the source behind the relay. The method Angle is for phases and the positive sequence. If the voltage collapses, it uses the voltage from before the fault, and then keeps its last answer until the current is gone.";
    e.formula = "Impedance: z = Re[V * conj(I * 1<angle)] / |I|^2\n"
                "           Forward if z < (1 + m) * z_forward - m * |V| / |I|, Reverse if z > (1 - m) * z_reverse + m * |V| / |I|, with m = margin\n"
                "Angle:     Forward if the current lags the voltage by angle +/- sector, Reverse if it does in the opposite direction";
    e.tags = {"protection", "relay", "directional", "67", "32", "forward", "reverse", "polarizing"};
    e.color = Protection;
    e.priority = 61;
    e.inputs = {{"V", DataType::Complex, "Voltage: of the negative or zero sequence, of the positive sequence, or of a phase"},
                {"I", DataType::Complex, "Current of the same kind"},
                {"Enable", DataType::Boolean, "FALSE turns both answers off. On if not connected"},
                {"Restraint", DataType::Complex, "Optional: a current, such as the positive sequence. I has to be larger than restraint_ratio times this one"}};
    e.outputs = {{"Forward", DataType::Boolean, "The fault is in front of the relay"},
                 {"Reverse", DataType::Boolean, "The fault is behind the relay"},
                 {"Measured", DataType::Float, "The impedance z, or the angle by which the current lags, in degrees"}};
    auto angle = [](const ElementData& n) { return is(n, "method", "Angle"); };
    auto impedance = [](const ElementData& n) { return !is(n, "method", "Angle"); };
    const QString same = "Same as forward";
    SettingSpec zReverse = special(number("z_reverse", "Reverse Above", QVariant(), -1e6, 1e6, " Ohm", "Impedance: reverse above this value"), same, true);
    zReverse.docDefault = "as z_forward";
    SettingSpec minReverse = special(number("min_current_reverse", "Min Current Reverse", QVariant(), -0.001, 1e6, {}, "Impedance: least current for Reverse"), same, true);
    minReverse.docDefault = "as min_current";
    e.settings = {
        word("method", "Method", {"Impedance", "Angle"}, "Impedance or Angle", true),
        only(number("angle", "Line Angle", 60.0, -360, 360, " deg", "Impedance: angle of the line. Angle: how far the current lags in the most sensitive direction. In degrees"), impedance),
        only(number("z_forward", "Forward Below", 0.0, -1e6, 1e6, " Ohm", "Impedance: forward below this value. Half of the impedance of the line is a good start"), impedance),
        only(zReverse, impedance),
        only(number("margin", "Margin", 0.25, 0, 1, {}, "Impedance: moves the two limits apart. 0 turns it off"), impedance),
        only(number("min_current", "Min Current Forward", 0.1, 0, 1e6, {}, "Least current for an answer, or for Forward"), impedance),
        only(minReverse, impedance),
        only(number("angle", "Current Lags By", 60.0, -360, 360, " deg", {}), angle),
        only(number("sector", "Sector (+/-)", 90.0, 1, 90, " deg", "Angle: largest angle to either side, up to 90 degrees"), angle),
        only(number("min_current", "Min Current", 0.1, 0, 1e6, {}, {}), angle),
        only(number("min_voltage", "Min Voltage", 1.0, 0, 1e6, {}, "Angle: below this voltage, the memory is used"), angle),
        only(special(number("memory_time", "Voltage Memory", 0.1, 0, 1000, " s", "Angle: how long the memory is used, in seconds"), "Off"), angle),
        only(word("without_voltage", "Without Voltage", {"Neither", "Forward"}, "Angle: the answer if there was no voltage since the current began: Neither or Forward"), angle),
        special(number("restraint_ratio", "Restraint Ratio", 0.0, 0, 1000, {}, "Least current as a part of the current at Restraint. 0 turns it off"), "Off"),
    };
    e.anchor = "directional_67";
    e.example = "{\n  \"name\": \"32Q\",\n  \"type\": \"DIRECTIONAL_67\",\n  \"angle\": 64,\n  \"z_forward\": 0.5,\n  \"z_reverse\": 0.6,\n  \"min_current\": 0.5\n}";
    return e;
}

ElementSpec reclose()
{
    ElementSpec e;
    e.type = "RECLOSE_79";
    e.name = "Reclosing Relay (79)";
    e.title = "79 Reclosing";
    e.category = "Protection & Control";
    e.standard = "ANSI 79";
    e.summary = "Closes a breaker again after a trip, with up to eight shots, then goes to lockout";
    e.details = "Only Start and Closed have to be connected. After a trip, the element waits for the open time of the shot, closes the breaker, and starts over if it stays closed for the reset time. After the last shot, it goes to lockout. The other inputs let you build your own scheme: use Shot to choose between fast and slow trips, Permit for a voltage or synchronism check, Advance to follow another recloser, and Dead_Time to calculate the open time yourself. It never closes while Start is on.";
    e.formula = "State: 0 off, 1 ready, 2 waits for the breaker to open, 3 open time, 4 waits for Permit, 5 closing, 6 closed again, 7 lockout\n"
                "Reason: 1 last shot, 2 Block, 3 opened without a start, 4 didn't open, 5 didn't close, 6 no Permit in time, 7 just switched on";
    e.tags = {"protection", "relay", "reclose", "recloser", "autoreclose", "79", "shot", "lockout", "breaker"};
    e.color = Protection;
    e.priority = 61;
    e.inputs = {{"Start", DataType::Boolean, "A trip that wants a reclosing"},
                {"Closed", DataType::Boolean, "The breaker is closed"},
                {"Enable", DataType::Boolean, "FALSE turns the element off. On if not connected"},
                {"Block", DataType::Boolean, "Goes to lockout, and stays there"},
                {"Pause", DataType::Boolean, "Holds the open time and the closing. The times until the shots start over begin again, so connect a pickup to prevent that during a fault"},
                {"Permit", DataType::Boolean, "Allows the closing when the open time is over. On if not connected"},
                {"Advance", DataType::Boolean, "Counts one shot for each rising edge"},
                {"Reset", DataType::Boolean, "A rising edge ends a lockout, or the wait after a reclosing, if the breaker is closed"},
                {"Dead_Time", DataType::Float, "Above 0: the open time in seconds, instead of the one from the list"}};
    e.outputs = {{"Close", DataType::Boolean, "Close the breaker"},
                 {"Ready", DataType::Boolean, "Closed, with all shots left"},
                 {"Cycle", DataType::Boolean, "From the start until the shots start over, or until lockout"},
                 {"Lockout", DataType::Boolean, "It doesn't close any more"},
                 {"Success", DataType::Boolean, "On for one scan when the breaker stayed closed for the reset time"},
                 {"Shot", DataType::Integer, "Shots that were used. In lockout, the number of all shots"},
                 {"State", DataType::Integer, "What it does now, as listed above"},
                 {"Reason", DataType::Integer, "Why it is in lockout, as listed above"},
                 {"Time_Left", DataType::Float, "Seconds until the time of this state is over"}};
    SettingSpec shots = number("shots", "Shots", 2, 0, 8, {}, "Number of shots, 0 to 8");
    shots.decimals = 0;
    shots.changesRows = true; // each shot has a row for its open time
    e.settings = {shots};
    for (int shot = 1; shot <= 8; ++shot) {
        SettingSpec open = number(QString("open_time_%1").arg(shot), QString("Open Time %1").arg(shot), shot == 1 ? QVariant(0.5) : shot == 2 ? QVariant(10.0) : QVariant(),
                                  shot == 1 ? 0 : -0.001, 1e6, " s", {});
        if (shot > 1) open = special(open, "Same as before", true);
        if (shot == 1) { // one row on the help page for all eight
            open.docName = "open_time_1 to open_time_8";
            open.docDefault = "0.5, 10.0";
            open.help = "Open time before each shot, in seconds. Without one of its own, a shot uses the time before it";
        }
        e.settings << only(open, [shot](const ElementData& n) { return n.getProperty("shots").toInt() >= shot; });
    }
    e.settings << word("open_time_from", "Open Time From", {"Breaker open", "Start"}, "Where the open time starts: Breaker open or Start")
               << number("reset_time", "Reset Time", 30.0, 0, 1e6, " s", "Closed time after which the shots start over, in seconds")
               << special(number("lockout_reset_time", "Lockout Reset Time", 10.0, 0, 1e6, " s", "The same after a lockout. 0: only the input Reset ends it"), "Only by input")
               << word("close_mode", "Close Signal", {"Until closed", "Pulse"}, "Until closed: the signal ends when the breaker is closed. Pulse: it always lasts close_time")
               << number("close_time", "Close Time", 1.0, 0, 1e6, " s", "Longest time of the close signal, in seconds")
               << special(number("permit_timeout", "Max Wait For Permit", 10.0, 0, 1e6, " s", "Longest wait for Permit, then lockout. 0: no limit"), "No limit")
               << special(number("trip_timeout", "Max Time To Open", 1.0, 0, 1e6, " s", "Longest time for the breaker to open, then lockout. 0: no limit"), "No limit")
               << word("opened_without_start", "Opened Without Start", {"Lockout", "Ignore", "Reclose"}, "If the breaker opens without a start: Lockout, Ignore, or Reclose")
               << word("power_up", "At Power Up", {"Lockout", "Ready"}, "At the start with a closed breaker: Lockout or Ready. An open breaker always means lockout");
    e.anchor = "reclose_79";
    e.example = "{\n  \"name\": \"79\",\n  \"type\": \"RECLOSE_79\",\n  \"shots\": 3,\n  \"open_time_1\": 0.5,\n  \"open_time_2\": 15,\n  \"reset_time\": 30\n}";
    return e;
}

ElementSpec breakerFailure()
{
    ElementSpec e;
    e.type = "BREAKER_FAILURE_50BF";
    e.name = "Breaker Failure (50BF)";
    e.title = "50BF Breaker Failure";
    e.category = "Protection & Control";
    e.standard = "ANSI 50BF";
    e.summary = "Trips the breakers around one that got a trip and didn't open in time";
    e.details = "Connect the trip of the breaker to Start, and the currents through it to A, B, and C. If a current still flows after the trip time, the output Trip comes on, for the breakers around. Retrip gives the same breaker a second chance. For trips without much current, such as a mechanical trip of a transformer, set Still Closed If to Either, and connect a contact to Closed. The trip time has to be longer than the breaker needs to open, plus one period for the phasor, plus a margin.";
    e.formula = "Example at 60 Hz: 3 periods for the breaker + 1 for the phasor + 5 as a margin = 9 periods = 0.15 s";
    e.tags = {"protection", "relay", "breaker failure", "50bf", "bf", "backup", "retrip", "breaker"};
    e.color = Protection;
    e.priority = 61;
    e.inputs = {{"Start", DataType::Boolean, "The breaker got a trip"},
                {"A", DataType::Complex, "Current through the breaker. One phase is enough"},
                {"B", DataType::Complex, "Current of the second phase"},
                {"C", DataType::Complex, "Current of the third phase"},
                {"Closed", DataType::Boolean, "A contact of the breaker. Only used if check is Contact or Either"},
                {"Enable", DataType::Boolean, "FALSE ends the time and the trip at once. On if not connected"},
                {"Reset", DataType::Boolean, "Ends the trip, if reset_mode is Reset input"}};
    e.outputs = {{"Trip", DataType::Boolean, "Trip the breakers around"},
                 {"Retrip", DataType::Boolean, "Trip the same breaker again, from retrip_time on until it opens"},
                 {"Timing", DataType::Boolean, "Started, and the breaker is still closed"},
                 {"Flowing", DataType::Boolean, "A current is above its pickup"},
                 {"Time_Left", DataType::Float, "Seconds until the trip"}};
    SettingSpec seal;
    seal.key = "seal_in";
    seal.label = "Seal In";
    seal.kind = Kind::Check;
    seal.value = false;
    seal.checkText = "A short start is enough";
    seal.format = SettingSpec::Format::Double; // the compiler reads its settings as numbers
    seal.help = "TRUE: a short start is enough. It then lasts until the breaker is open";
    e.settings = {
        word("check", "Still Closed If", {"Current", "Contact", "Either", "None"}, "What shows that the breaker is still closed: Current, Contact, Either of them, or None, so that only the start and the time count"),
        number("pickup", "Pickup Current", 0.5, 0, 1e6, {}, "A phase current above this flows"),
        special(number("ground_pickup", "Ground Pickup", 0.0, 0, 1e6, {}, "The same for the sum of the three phases. 0: not used"), "Off"),
        number("trip_time", "Trip Time", 0.2, 0, 1e6, " s", "Time from the start to the trip, in seconds"),
        special(number("retrip_time", "Retrip Time", 0.0, 0, 1e6, " s", "Time from the start to the retrip, in seconds. 0: at once"), "At once"),
        number("hold_time", "Shortest Trip", 0.1, 0, 1e6, " s", "Shortest length of the trip, in seconds"),
        seal,
        word("reset_mode", "Trip Ends By", {"Breaker open", "Reset input"}, "What ends the trip: Breaker open, or Reset input, which also waits for the input Reset"),
    };
    e.anchor = "breaker_failure_50bf";
    e.example = "{\n  \"name\": \"50BF\",\n  \"type\": \"BREAKER_FAILURE_50BF\",\n  \"pickup\": 0.5,\n  \"trip_time\": 0.2,\n  \"seal_in\": true\n}";
    return e;
}

ElementSpec distance()
{
    ElementSpec e;
    e.type = "DISTANCE_21";
    e.name = "Distance (21)";
    e.title = "21 Distance";
    e.category = "Protection & Control";
    e.standard = "ANSI 21";
    e.summary = "One distance zone for a line: all six fault loops, with mho circles, quadrilaterals, or both";
    e.details = "Connect the three voltages and the three currents of the line, as phasors. The element measures the impedance of the six loops: AG, BG, and CG for faults to ground, and AB, BC, and CA for faults between phases. A loop trips if its impedance is inside the zone. Every loop compares its voltage with the voltage from before the fault, so a fault right at the relay still trips if it is in front, and doesn't if it is behind. Use one element for each zone, and add the zone's time with a TON. For a zone that looks behind, such as the reverse zone of POTT or DCB, set direction to Reverse. Don't synchronize the phasors to a voltage that collapses in a fault: the memory needs the angle from before it.";
    e.formula = "Ground loop: Z = Va / (Ia + k0 (Ia + Ib + Ic)), k0 = (Z0 - Z1) / (3 Z1). Phase loop: Z = (Va - Vb) / (Ia - Ib). The plot shows the zone for a fault fed from one end; the source widens the circle backwards.";
    e.tags = {"protection", "relay", "distance", "21", "impedance", "mho", "quadrilateral", "quad", "zone", "line", "k0"};
    e.color = Protection;
    e.priority = 61;
    e.inputs = {{"VA", DataType::Complex, "Voltage of phase A"},
                {"VB", DataType::Complex, "Voltage of phase B"},
                {"VC", DataType::Complex, "Voltage of phase C"},
                {"IA", DataType::Complex, "Current of phase A, positive into the line"},
                {"IB", DataType::Complex, "Current of phase B"},
                {"IC", DataType::Complex, "Current of phase C"},
                {"Enable", DataType::Boolean, "FALSE: no loop trips. On if not connected"},
                {"Block", DataType::Boolean, "TRUE: no loop trips. For example from loss of potential or a power swing"},
                {"Phase_Permit", DataType::Boolean, "FALSE: the loops between phases don't trip. On if not connected"},
                {"Ground_Permit", DataType::Boolean, "FALSE: the loops to ground don't trip. On if not connected"}};
    e.outputs = {{"Trip", DataType::Boolean, "A loop is inside the zone"},
                 {"Phase", DataType::Boolean, "A loop between phases is inside"},
                 {"Ground", DataType::Boolean, "A loop to ground is inside"},
                 {"AG", DataType::Boolean, "The loop A to ground is inside. BG and CG are the same for B and C"},
                 {"BG", DataType::Boolean, "The loop B to ground is inside"},
                 {"CG", DataType::Boolean, "The loop C to ground is inside"},
                 {"AB", DataType::Boolean, "The loop between A and B is inside. BC and CA are the same for the other pairs"},
                 {"BC", DataType::Boolean, "The loop between B and C is inside"},
                 {"CA", DataType::Boolean, "The loop between C and A is inside"},
                 {"Polarized", DataType::Boolean, "The voltage memory is ready. Without it, no loop trips"}};
    const QStringList shapes{"Mho", "Quadrilateral", "Both", "Off"};
    auto quad = [](const char* key) { return [key](const ElementData& n) { return is(n, key, "Quadrilateral") || is(n, key, "Both"); }; };
    auto on = [](const char* key) { return [key](const ElementData& n) { return !is(n, key, "Off"); }; };
    auto anyQuad = [quad](const ElementData& n) { return quad("shape_phase")(n) || quad("shape_ground")(n); };
    e.settings = {
        word("direction", "Direction", {"Forward", "Reverse"}, "Forward, or Reverse for a zone that looks behind the relay"),
        number("line_angle", "Line Angle", 84.0, 5, 90, " deg", "Angle of the line's positive-sequence impedance, 5 to 90 degrees"),
        word("shape_phase", "Phase Loops", shapes, "Shape for the loops between phases: Mho, Quadrilateral, Both, or Off", true),
        only(number("reach_phase", "Phase Reach", 6.24, 0, 1e6, " Ohm", "Reach along the line angle, in secondary ohms"), on("shape_phase")),
        only(number("resistance_phase", "Phase Resistance", 6.24, 0, 1e6, " Ohm", "Half-width of the quadrilateral, in ohms of resistance"), quad("shape_phase")),
        only(number("min_current_phase", "Min Phase Current", 0.5, 0, 1e6, {}, "A loop between phases needs at least this much current"), on("shape_phase")),
        word("shape_ground", "Ground Loops", shapes, "The same for the loops to ground", true),
        only(number("reach_ground", "Ground Reach", 6.24, 0, 1e6, " Ohm", "The same for the loops to ground"), on("shape_ground")),
        only(number("resistance_ground", "Ground Resistance", 12.48, 0, 1e6, " Ohm", "The same for the loops to ground"), quad("shape_ground")),
        only(number("k0", "k0", 0.726, 0, 10, {}, "Size of the zero-sequence compensation (Z0 - Z1) / (3 Z1)"), on("shape_ground")),
        only(number("k0_angle", "k0 Angle", -3.69, -180, 180, " deg", "Its angle, in degrees"), on("shape_ground")),
        only(word("quad_polarizing", "Quad Polarizing", {"Negative sequence", "Zero sequence"}, "Current that sets the top of a ground quadrilateral: Negative sequence or Zero sequence"),
             [quad, on](const ElementData& n) { return on("shape_ground")(n) && quad("shape_ground")(n); }),
        only(number("min_current_ground", "Min Ground Current", 0.5, 0, 1e6, {}, "A loop to ground needs at least this much in its phase and in the residual current"), on("shape_ground")),
        only(number("tilt", "Quad Tilt", -3.0, -45, 45, " deg", "Turns the top of the quadrilateral, -45 to 45 degrees. Negative tilts it down, against overreach when load flows out"), anyQuad),
        number("min_voltage", "Min Voltage", 1.0, 0, 1e6, {}, "Below this, the positive-sequence voltage is too small to use, and the memory fades"),
        number("memory_time", "Voltage Memory", 0.25, 0, 10, " s", "Time constant of the voltage memory, in seconds"),
    };
    e.anchor = "distance_21";
    e.example = "{\n  \"name\": \"Z1\",\n  \"type\": \"DISTANCE_21\",\n  \"reach_phase\": 1.56,\n  \"reach_ground\": 1.56,\n  \"line_angle\": 84,\n  \"shape_ground\": \"Both\"\n}";
    return e;
}

ElementSpec faultType()
{
    ElementSpec e;
    e.type = "FAULT_TYPE";
    e.name = "Fault Type";
    e.title = "Fault Type";
    e.category = "Protection & Control";
    e.standard = "Fault-type selection";
    e.summary = "Which phases a fault involves, from the three currents: and so which distance loops may trip, and whether a single-pole trip is right";
    e.details = "In a fault of two phases to ground, the loop to ground of the healthy phase can see an impedance inside its zone. This element tells "
                "the loops that may trip: connect each loop output with the same loop of DISTANCE_21 through an AND gate. Load is taken as balanced, "
                "so the negative-sequence current I2 and the zero-sequence current I0 come only from the fault. With ground and unbalance, the angle "
                "between I2 (of phase A) and I0 picks a sector of 120 degrees: near 0 for A, -120 for B, +120 for C. If that phase has the largest "
                "current, it is one phase to ground; otherwise the two others to ground, and only their loop between phases may trip. Unbalance without "
                "ground: the pair with the largest loop current. Balanced: only the loops between phases. Through a large fault resistance, a fault of "
                "two phases to ground can be reported as a fault between them; the same loop may trip.";
    e.formula = "Type: 0 none, 1 AG, 2 BG, 3 CG, 4 AB, 5 BC, 6 CA, 7 ABG, 8 BCG, 9 CAG, 10 ABC";
    e.tags = {"protection", "relay", "fault", "type", "selection", "phase", "single-pole", "loop", "21", "distance", "line"};
    e.color = Protection;
    e.priority = 61;
    e.inputs = {{"IA", DataType::Complex, "Current of phase A"},
                {"IB", DataType::Complex, "Current of phase B"},
                {"IC", DataType::Complex, "Current of phase C"},
                {"Enable", DataType::Boolean, "FALSE: no type, and every loop may trip. On if not connected"}};
    e.outputs = {{"Type", DataType::Integer, "0 none, 1 AG, 2 BG, 3 CG, 4 AB, 5 BC, 6 CA, 7 ABG, 8 BCG, 9 CAG, 10 ABC"},
                 {"A", DataType::Boolean, "Phase A is in the fault. B and C are the same for the other phases"},
                 {"B", DataType::Boolean, "Phase B is in the fault"},
                 {"C", DataType::Boolean, "Phase C is in the fault"},
                 {"Ground", DataType::Boolean, "The fault involves the ground"},
                 {"Single", DataType::Boolean, "One phase to ground: a single-pole trip is right"},
                 {"AG", DataType::Boolean, "The loop A to ground of a distance element may trip. BG and CG are the same for B and C"},
                 {"BG", DataType::Boolean, "The loop B to ground may trip"},
                 {"CG", DataType::Boolean, "The loop C to ground may trip"},
                 {"AB", DataType::Boolean, "The loop between A and B may trip. BC and CA are the same for the other pairs"},
                 {"BC", DataType::Boolean, "The loop between B and C may trip"},
                 {"CA", DataType::Boolean, "The loop between C and A may trip"}};
    e.settings = {
        number("min_current", "Min Current", 0.5, 0, 1e6, {}, "3 I0 and 3 I2 must reach this"),
        number("a0", "I0 / I1", 0.1, 0, 10, {}, "I0 must be at least this part of I1 for a fault to ground"),
        number("a2", "I2 / I1", 0.1, 0, 10, {}, "I2 must be at least this part of I1 for an unbalanced fault"),
        special(number("three_phase_current", "Three-Phase Current", 0.0, 0, 1e6, {}, "Balanced currents, and one above this: type 10, a fault on all three. 0: not reported"), "Off"),
    };
    e.anchor = "fault_type";
    e.example = "{\n  \"name\": \"FT\",\n  \"type\": \"FAULT_TYPE\",\n  \"min_current\": 0.5,\n  \"three_phase_current\": 20\n}";
    return e;
}

} // namespace

void ElementSpecs::addProtection(QVector<ElementSpec>& specs)
{
    specs << directional() << reclose() << breakerFailure() << distance() << faultType();
}
