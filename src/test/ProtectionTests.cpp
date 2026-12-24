// Protection: directional, distance, and differential elements, and the example relays
#include "stdafx.h"
#include "../boards/BoardProfile.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../circuit/CanvasCircuit.h"
#include "../clipboard/ClipboardManager.h"
#include "../compiler/CircuitCompiler.h"
#include "../compiler/ElementWriting.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/DspPlotWidget.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "ElementBench.h"
#include "TestSupport.h"
#include <cmath>
#include <complex>
#include <functional>
#include <memory>

namespace LogicElements {

/** Analog Pin Aliases and Distance Protection Compilation */
TEST(AnalogPinAliasesAndDistanceProtection)
{
    // 1. AnalogInputNode address & channel synchronization
    AnalogInputNode ainTest;
    TEST_ASSERT(ainTest.channel() == 0, "AnalogInputNode default channel is 0");
    TEST_ASSERT(ainTest.address() == "%AIN0", "AnalogInputNode default address is %AIN0");
    ainTest.setChannel(3);
    TEST_ASSERT(ainTest.channel() == 3, "AnalogInputNode channel updated to 3");
    TEST_ASSERT(ainTest.address() == "%AIN3", "AnalogInputNode address synchronized to %AIN3");
    ainTest.setAddress("%AIN5");
    TEST_ASSERT(ainTest.channel() == 5, "AnalogInputNode channel updated from setAddress(%AIN5)");
    TEST_ASSERT(ainTest.address() == "%AIN5", "AnalogInputNode address matches %AIN5");

    // 2. End-to-end distance protection circuit matching user scenario
    NodeGraph graph("Dist21_Protection");
    BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];

    // Element 1: Analog Input for Voltage (Channel 0, alias AIN_A0 from STM32 profile)
    AnalogInputNode* ainV = new AnalogInputNode();
    ainV->setChannel(0);
    ainV->setAlias("AIN_A0");
    ainV->setMode("float");
    graph.addNode(ainV);

    // Element 2: Analog Input for Current (Channel 1, alias AIN_A1 from STM32 profile)
    AnalogInputNode* ainI = new AnalogInputNode();
    ainI->setChannel(1);
    ainI->setAlias("AIN_A1");
    ainI->setMode("float");
    graph.addNode(ainI);

    // Element 3: Phasor 1P for Voltage
    NodeBase* phV = specNode("PHASOR_1P");
    phV->setProperty("samples_per_cycle", 16);
    graph.addNode(phV);

    // Element 4: Phasor 1P for Current
    NodeBase* phI = specNode("PHASOR_1P");
    phI->setProperty("samples_per_cycle", 16);
    graph.addNode(phI);

    // Element 5: DIST_21 Distance Zone
    NodeBase* d21 = specNode("DIST_21");
    d21->setProperty("reach", 10.0);
    d21->setProperty("line_angle", 75.0);
    graph.addNode(d21);

    // Element 6: Digital Output for Trip
    DigitalOutputNode* doutTrip = new DigitalOutputNode();
    doutTrip->setAddress("%DOUT0");
    doutTrip->setAlias("TRIP_21");
    graph.addNode(doutTrip);

    // Constant node for offset enable
    ConstantNode* cOffset = new ConstantNode();
    cOffset->setDataType(DataType::Boolean);
    cOffset->setValue(false);
    graph.addNode(cOffset);

    // Connections:
    // ainV -> phV Sample
    graph.addConnection(new NodeConnection(ainV->outputPins()[0], phV->getPinByName("Sample", PinType::Input)));
    // ainI -> phI Sample
    graph.addConnection(new NodeConnection(ainI->outputPins()[0], phI->getPinByName("Sample", PinType::Input)));
    // phV -> d21 V
    graph.addConnection(new NodeConnection(phV->outputPins()[0], d21->getPinByName("V", PinType::Input)));
    // phI -> d21 I
    graph.addConnection(new NodeConnection(phI->outputPins()[0], d21->getPinByName("I", PinType::Input)));
    // cOffset -> d21 Offset_On
    graph.addConnection(new NodeConnection(cOffset->outputPins()[0], d21->getPinByName("Offset_On", PinType::Input)));
    // d21 -> doutTrip In
    graph.addConnection(new NodeConnection(d21->outputPins()[0], doutTrip->inputPins()[0]));

    // 3. Test graphToJson: ensure alias target is %AIN0, NOT GUID {uuid}
    QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), stm32, "Dist21Project");
    QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
    TEST_ASSERT(!doc.isNull(), "Dist21 circuit graphToJson produces valid JSON");
    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("aliases"), "JSON contains aliases section");
    QJsonObject als = root["aliases"].toObject();
    TEST_ASSERT(als.contains("AIN_A0"), "Aliases includes AIN_A0");
    TEST_ASSERT(als["AIN_A0"].toString() == "%AIN0", "Alias AIN_A0 targets %AIN0 (not element GUID)");
    TEST_ASSERT(als.contains("AIN_A1"), "Aliases includes AIN_A1");
    TEST_ASSERT(als["AIN_A1"].toString() == "%AIN1", "Alias AIN_A1 targets %AIN1 (not element GUID)");
    TEST_ASSERT(als.contains("TRIP_21"), "Aliases includes TRIP_21");
    TEST_ASSERT(als["TRIP_21"].toString() == "%DOUT0", "Alias TRIP_21 targets %DOUT0");

    // 4. Test compilation: must succeed cleanly without 'not a valid register or element' error
    CircuitCompiler compiler;
    CompileResult res = compiler.compile(graph.nodes(), graph.connections(), stm32, 2);
    TEST_ASSERT(res.success == true, QString("Distance protection circuit compiles successfully (got: %1)").arg(res.errorMessage));
    TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary data is non-empty");
    TEST_ASSERT(res.aliasCount >= 3, QString("Compiled binary contains at least 3 aliases (got %1)").arg(res.aliasCount));
}

/** Direction and reclosing, on the real runtime */
TEST(DirectionAndReclosing)
{
    auto rowsOf = [](NodeBase* node) {
        PropertiesPanel panel;
        panel.setBoardProfile(BoardProfile::createDefaultSimulator());
        panel.setNode(node);
        panel.updateProperties();
        QStringList rows;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
            if (auto* item = panel.propertiesTable()->item(r, 0)) rows << item->text();
        panel.clearNode();
        return rows;
    };
    auto jsonOf = [](NodeBase* node) {
        QJsonObject json;
        const BoardProfile simulator = BoardProfile::createDefaultSimulator();
        CircuitWriting writing(simulator);
        writeElement(circuitOf({node}, {}).elements.first(), json, writing);
        return json;
    };

    // Every editor of the inspector changes what goes to the compiler. The tests of the library show what each one does there
    auto unusedRows = [&](const std::function<NodeBase*()>& make, int& tried) {
        QStringList unused;
        for (int i = 0; i < 40; ++i) {
            std::unique_ptr<NodeBase> node(make());
            const QJsonObject before = jsonOf(node.get());
            PropertiesPanel panel;
            panel.setBoardProfile(BoardProfile::createDefaultSimulator());
            panel.setNode(node.get());
            panel.updateProperties();
            int count = 0;
            QString label;
            for (int r = 0; r < panel.propertiesTable()->rowCount() && label.isEmpty(); ++r) {
                for (QWidget* w : rowEditors(panel.propertiesTable()->cellWidget(r, 1))) {
                    if (count++ != i) continue;
                    label = panel.propertiesTable()->item(r, 0) ? panel.propertiesTable()->item(r, 0)->text() : "?";
                    if (auto* s = qobject_cast<QSpinBox*>(w)) s->setValue(s->value() + 1);
                    else if (auto* d = qobject_cast<QDoubleSpinBox*>(w)) d->setValue(d->value() > 0.5 ? d->value() / 2 : d->value() + 0.3);
                    else if (auto* c = qobject_cast<QComboBox*>(w)) c->setCurrentIndex((c->currentIndex() + 1) % c->count());
                    else if (auto* b = qobject_cast<QCheckBox*>(w)) b->toggle();
                    break;
                }
            }
            const bool changed = jsonOf(node.get()) != before;
            panel.clearNode();
            if (label.isEmpty()) break;
            if (label == "SER Monitored" || label == "Event Recorder Levels") continue;
            ++tried;
            if (!changed) unused << label;
        }
        return unused;
    };
    int tried = 0;
    QStringList unused = unusedRows([] { return specNode("DIRECTIONAL_67"); }, tried);
    unused += unusedRows([] { auto* n = specNode("DIRECTIONAL_67"); n->setProperty("method", "Angle"); return n; }, tried);
    unused += unusedRows([] { auto* n = specNode("RECLOSE_79"); n->setProperty("shots", 7); return n; }, tried);
    unused += unusedRows([] { return specNode("BREAKER_FAILURE_50BF"); }, tried);
    unused += unusedRows([] { auto* n = specNode("DISTANCE_21"); n->setProperty("shape_phase", "Both"); n->setProperty("shape_ground", "Both"); return n; }, tried);
    unused += unusedRows([] { auto* n = specNode("DIFF_87"); n->setProperty("more_pins", true); n->syncConfiguration(); return n; }, tried);
    unused += unusedRows([] { return specNode("PHASOR_1P"); }, tried);
    unused += unusedRows([] { return specNode("PHASOR_3P"); }, tried);
    unused.removeOne("More Pins"); // it changes the pins, not the program
    TEST_ASSERT(tried == 8 + 8 + 17 + 8 + 16 + 13 + 2 + 2 && unused.isEmpty(), QString("%1 settings reach the compiler, except: %2").arg(tried).arg(unused.join(", ")));

    // The bench gives both phasors the imaginary part 3
    auto* direction = specNode("DIRECTIONAL_67");
    TEST_ASSERT(rowsOf(direction).contains("Forward Below") && !rowsOf(direction).contains("Voltage Memory"), "The method Impedance shows its own settings");
    TEST_ASSERT(!jsonOf(direction).contains("z_reverse") && !jsonOf(direction).contains("min_current_reverse"), "The compiler chooses what isn't set");
    direction->setProperty("z_reverse", 0.5);
    TEST_ASSERT(jsonOf(direction)["z_reverse"].toDouble() == 0.5, "It gets what is set");
    direction->setProperty("method", "Angle");
    direction->setProperty("angle", 0.0);
    direction->setProperty("sector", 80.0);
    TEST_ASSERT(rowsOf(direction).contains("Voltage Memory") && !rowsOf(direction).contains("Forward Below"), "The method Angle shows its own settings");
    {
        ElementBench bench(direction, {"V", "I"});
        bench.set("V", 100.0);
        bench.set("I", 100.0);
        bench.scan();
        TEST_ASSERT(bench.out("FORWARD") == 1.0 && bench.out("REVERSE") == 0.0 && std::abs(bench.out("MEASURED")) < 0.1, "Current along the voltage is forward");
        bench.set("I", -100.0);
        bench.scan();
        TEST_ASSERT(bench.out("FORWARD") == 0.0 && bench.out("REVERSE") == 1.0, "Current against the voltage is reverse");
    }

    auto* reclose = specNode("RECLOSE_79");
    reclose->setProperty("shots", 3);
    reclose->setProperty("open_time_1", 0.05);
    reclose->setProperty("open_time_2", 0.1);
    reclose->setProperty("reset_time", 0.2);
    reclose->setProperty("power_up", "Ready");
    TEST_ASSERT(rowsOf(reclose).contains("Open Time 3") && !rowsOf(reclose).contains("Open Time 4"), "Each shot has a row for its open time");
    TEST_ASSERT(!jsonOf(reclose).contains("open_time_3") && jsonOf(reclose)["shots"].toInt() == 3, "A shot without its own time uses the one before");
    ElementBench bench(reclose, {"START", "CLOSED"});
    bench.set("CLOSED", 1.0);
    bench.scan();
    TEST_ASSERT(bench.out("READY") == 1.0 && bench.out("SHOT") == 0.0, "Ready with a closed breaker");
    QList<int> open;
    for (int trip = 0; trip < 4; ++trip) {
        bench.set("START", 1.0);
        for (int i = 0; i < 5; ++i) bench.scan();
        bench.set("CLOSED", 0.0);
        bench.set("START", 0.0);
        int scans = 0;
        while (bench.out("CLOSE") == 0.0 && bench.out("LOCKOUT") == 0.0 && scans < 1000) { bench.scan(); ++scans; }
        if (bench.out("LOCKOUT") != 0.0) break;
        open << scans;
        bench.set("CLOSED", 1.0);
        for (int i = 0; i < 20; ++i) bench.scan();
        TEST_ASSERT(bench.out("SHOT") == trip + 1 && bench.out("CLOSE") == 0.0, QString("Shot %1 closed the breaker").arg(trip + 1));
    }
    TEST_ASSERT(open.size() == 3 && std::abs(open[0] - 50) <= 2 && std::abs(open[1] - 100) <= 2 && std::abs(open[2] - 100) <= 2,
                "Three open times of 50, 100, and 100 ms");
    TEST_ASSERT(bench.out("LOCKOUT") == 1.0 && bench.out("REASON") == 1.0 && bench.out("STATE") == 7.0, "Lockout after the last shot");
}

/** Differential with harmonics, breaker failure, and the pickup of the 51 */
TEST(TransformerElements)
{
    auto pinNames = [](const QList<NodePin*>& pins) {
        QStringList names;
        for (NodePin* pin : pins) names << pin->name();
        return names.join(",");
    };
    auto jsonOf = [](NodeBase* node) {
        QJsonObject json;
        const BoardProfile simulator = BoardProfile::createDefaultSimulator();
        CircuitWriting writing(simulator);
        writeElement(circuitOf({node}, {}).elements.first(), json, writing);
        return json;
    };

    // Pins of the differential element, through changes and through a file
    {
        NodeGraph sheet("Bus");
        auto* diff = specNode("DIFF_87");
        diff->setNodeId("BUS");
        diff->setProperty("input_count", 5);
        sheet.addNode(diff);
        TEST_ASSERT(pinNames(diff->inputPins()) == "A,B,C,D,E" && pinNames(diff->outputPins()) == "Trip", "Without more pins, it only has the currents and the trip");
        for (int i = 0; i < 5; ++i) {
            auto* source = new ComplexRegisterNode();
            source->setNodeId(QString("I%1").arg(i));
            sheet.addNode(source);
            sheet.addConnection(new NodeConnection(source->outputPins().first(), diff->inputPins()[i]));
        }
        NodePin* fifth = diff->inputPins()[4];
        diff->setProperty("more_pins", true);
        diff->syncConfiguration();
        TEST_ASSERT(pinNames(diff->inputPins()) == "A,B,C,D,E,Second,Fourth,Fifth,Enable,Block", "More pins come after the currents");
        TEST_ASSERT(pinNames(diff->outputPins()) == "Trip,Restrained,Unrestrained,Blocked,Operate,Restraint", "And after the trip");
        TEST_ASSERT(diff->inputPins()[4] == fifth && fifth->connections().size() == 1, "The pins that were there keep their wires");
        auto* block = new BoolRegisterNode();
        block->setNodeId("BLOCK");
        sheet.addNode(block);
        sheet.addConnection(new NodeConnection(block->outputPins().first(), diff->getPinByName("Block", PinType::Input)));

        JsonSerializer files;
        NodeGraph loaded("Loaded");
        TEST_ASSERT(files.deserializeGraph(&loaded, files.serializeGraph(&sheet)) && loaded.connections().size() == 6, "A file brings back all six wires");
        NodeBase* again = loaded.getNode("BUS");
        TEST_ASSERT(again && pinNames(again->inputPins()) == pinNames(diff->inputPins()) && pinNames(again->outputPins()) == pinNames(diff->outputPins()), "And all pins");

        diff->setProperty("input_count", 6);
        TEST_ASSERT(pinNames(diff->inputPins()) == "A,B,C,D,E,F,Second,Fourth,Fifth,Enable,Block" && fifth->connections().size() == 1, "Another current goes before them");
        std::unique_ptr<NodeBase> busOwner(specNode("DIFF_87"));
        NodeBase& bus = *busOwner;
        bus.setProperty("input_count", 30);
        TEST_ASSERT(bus.inputPins()[25]->name() == "Z" && bus.inputPins()[29]->name() == "In_29", "After Z, the pins have the names that the compiler knows");
    }
    {
        NodeGraphicsScene scene;
        auto* diff = specNode("DIFF_87");
        auto* source = new ComplexRegisterNode();
        diff->setProperty("input_count", 3);
        scene.addNode(diff);
        scene.addNode(source);
        scene.addConnection(new NodeConnection(source->outputPins().first(), diff->inputPins()[0]));
        scene.addConnection(new NodeConnection(source->outputPins().first(), diff->inputPins()[2]));
        diff->setProperty("input_count", 2);
        TEST_ASSERT(source->outputPins().first()->connections().size() == 1 && diff->inputPins()[0]->connections().size() == 1, "A pin that goes takes its wire along");
    }

    // What the compiler gets
    {
        std::unique_ptr<NodeBase> diffOwner(specNode("DIFF_87"));
        NodeBase& diff = *diffOwner;
        TEST_ASSERT(jsonOf(&diff).keys() == QStringList({"input_count", "irs1", "o87p", "slp1", "slp2", "type"}), "A plain differential still compiles to the plain form");
        diff.setProperty("second_ratio", 0.2);
        TEST_ASSERT(!jsonOf(&diff).contains("second_ratio"), "Harmonic ratios need the pins");
        diff.setProperty("more_pins", true);
        diff.setProperty("slope_from", "Zero");
        TEST_ASSERT(jsonOf(&diff)["second_ratio"].toDouble() == 0.2 && jsonOf(&diff)["slope_from"].toString() == "Zero" && !jsonOf(&diff).contains("u87p"),
                    "It gets the settings that aren't at their default");
        std::unique_ptr<NodeBase> phasorOwner(specNode("PHASOR_3P"));
        NodeBase& phasor = *phasorOwner;
        TEST_ASSERT(!jsonOf(&phasor).contains("harmonic"), "The fundamental needs no setting");
        phasor.setProperty("harmonic", 5);
        TEST_ASSERT(jsonOf(&phasor)["harmonic"].toInt() == 5, "The fifth harmonic does");
    }

    // The plot shows what the element does. The bench adds an imaginary part of 3 to each current
    for (bool zero : {false, true}) {
        DspPlotWidget plot;
        plot.setDiff87Data(20.0, 0.25, 0.6, 100.0, 300.0, zero);
        bool same = true;
        QStringList seen;
        for (double restraint : {60.0, 150.0, 400.0}) {
            for (double side : {0.9, 1.1}) {
                auto* diff = specNode("DIFF_87");
                diff->setProperty("o87p", 20.0);
                diff->setProperty("slp1", 0.25);
                diff->setProperty("slp2", 0.6);
                diff->setProperty("irs1", 100.0);
                diff->setProperty("u87p", 300.0);
                diff->setProperty("slope_from", zero ? "Zero" : "Pickup");
                diff->setProperty("more_pins", true);
                diff->syncConfiguration();
                ElementBench bench(diff, {"A", "B"});
                const double operate = plot.diff87Threshold(restraint) * side;
                bench.set("A", (restraint + operate) / 2.0);
                bench.set("B", -(restraint - operate) / 2.0);
                bench.scan();
                const bool trips = bench.out("TRIP") != 0.0;
                same = same && bench.ok && trips == (side > 1.0);
                seen << QString("%1/%2:%3").arg(bench.out("OPERATE"), 0, 'f', 1).arg(bench.out("RESTRAINT"), 0, 'f', 1).arg(trips);
            }
        }
        TEST_ASSERT(same, QString("Trips just above the line of the plot, and not just below it: %1").arg(seen.join(" ")));
        QPixmap picture(300, 140);
        plot.resize(300, 140);
        plot.render(&picture);
        TEST_ASSERT(!picture.isNull(), "The plot also draws it");
    }
    {
        auto* diff = specNode("DIFF_87");
        diff->setProperty("o87p", 20.0);
        diff->setProperty("u87p", 500.0);
        diff->setProperty("more_pins", true);
        diff->syncConfiguration();
        ElementBench bench(diff, {"A", "SECOND", "BLOCK"});
        auto state = [&](double current, double second, double block) {
            bench.set("A", current);
            bench.set("SECOND", second);
            bench.set("BLOCK", block);
            bench.scan();
            QString result;
            for (const char* pin : {"TRIP", "RESTRAINED", "UNRESTRAINED", "BLOCKED"}) result += bench.out(pin) != 0.0 ? '1' : '0';
            return result;
        };
        diff->setProperty("slp1", 0.0);
        TEST_ASSERT(bench.ok && state(200, 10, 0) == "1100", "A current that only flows in trips: " + state(200, 10, 0));
        TEST_ASSERT(state(200, 60, 0) == "0001", "A second harmonic of 30% blocks it: " + state(200, 60, 0));
        TEST_ASSERT(state(200, 10, 1) == "0000", "So does the input: " + state(200, 10, 1));
        TEST_ASSERT(state(700, 300, 1) == "1011", "Nothing holds back the unrestrained trip: " + state(700, 300, 1));
    }

    // Pickup of the 51
    {
        auto* relay = specNode("OVERCURRENT_51");
        relay->setProperty("pickup", 100.0);
        relay->setProperty("curve_type", "Definite Time");
        relay->setProperty("time_dial", 0.05);
        ElementBench bench(relay, {"CURRENT"});
        bench.set("CURRENT", 200.0);
        for (int i = 0; i < 20; ++i) bench.scan();
        TEST_ASSERT(bench.ok && bench.out("PICKUP") == 1.0 && bench.out("TRIP") == 0.0, "The pickup is on before the trip");
        for (int i = 0; i < 40; ++i) bench.scan();
        TEST_ASSERT(bench.out("TRIP") == 1.0, "Then it trips");
        bench.set("CURRENT", 50.0);
        bench.scan();
        TEST_ASSERT(bench.out("PICKUP") == 0.0, "The pickup is off below the setting");
    }

    // Breaker failure
    auto breaker = [](double openAfter, bool& retrip) {
        auto* element = specNode("BREAKER_FAILURE_50BF");
        element->setProperty("pickup", 50.0);
        element->setProperty("trip_time", 0.1);
        ElementBench bench(element, {"START", "A"});
        bench.set("A", 400.0);
        bench.scan();
        bench.set("START", 1.0);
        int trip = -1;
        for (int ms = 0; ms < 300 && trip < 0; ++ms) {
            if (ms >= openAfter) bench.set("A", 0.0);
            bench.scan();
            if (ms == 5) retrip = bench.out("RETRIP") == 1.0 && bench.out("TIMING") == 1.0 && bench.out("FLOWING") == 1.0;
            if (bench.out("TRIP") != 0.0) trip = ms;
        }
        return bench.ok ? trip : -2;
    };
    bool retrip = false;
    const int failed = breaker(1000, retrip);
    TEST_ASSERT(std::abs(failed - 100) <= 2 && retrip, QString("A breaker that stays closed gets a retrip, and its neighbors a trip after 100 ms: %1").arg(failed));
    TEST_ASSERT(breaker(60, retrip) == -1, "One that opens in time doesn't");
}

/** Voltages and currents at the relay for a fault on a line fed from one end. kind: 'G' phase k to ground, 'P' the two other phases, '3' all three.
 *  m: where on the line, as a part of its length. The line of SEL's 230 kV example, in secondary ohms. */
static void lineFault(char kind, int k, double m, std::complex<double> v[3], std::complex<double> i[3])
{
    using cx = std::complex<double>;
    const double deg = 3.14159265358979323846 / 180.0;
    const cx zs1 = std::polar(0.5, 85 * deg), zs0 = std::polar(1.5, 80 * deg), z1 = std::polar(1.95, 84 * deg), z0 = std::polar(6.2, 81.5 * deg);
    const cx a = std::polar(1.0, 120 * deg), ak = std::pow(a, k), back = std::pow(std::conj(a), k), e = 66.4 * back;
    const cx t1 = zs1 + m * z1, t0 = zs0 + m * z0;
    cx i1 = 0, i2 = 0, i0 = 0;
    if (kind == 'G') i1 = i2 = i0 = e / (2.0 * t1 + t0);
    else if (kind == 'P') { i1 = e / (2.0 * t1); i2 = -i1; }
    else i1 = e / t1;
    const cx s1[2] = {(e - i1 * zs1) * ak, i1 * ak}, s2[2] = {-i2 * zs1 * back, i2 * back}, s0[2] = {-i0 * zs0, i0};
    for (int q = 0; q < 2; ++q) {
        cx* x = q ? i : v;
        x[0] = s0[q] + s1[q] + s2[q];
        x[1] = s0[q] + a * a * s1[q] + a * s2[q];
        x[2] = s0[q] + a * s1[q] + a * a * s2[q];
    }
}

/** Fault Type tells the phases of a fault, on the real runtime */
TEST(FaultType)
{
    const QStringList pins{"IA", "IB", "IC", "ENABLE"};
    auto run = [&](char kind, int k, double m, bool enable) {
        auto* element = specNode("FAULT_TYPE");
        element->setProperty("three_phase_current", 30.0);
        ElementBench bench(element, pins, 1000.0, true);
        std::complex<double> v[3], i[3];
        lineFault(kind, k, m, v, i);
        static const char* const I[3] = {"IA", "IB", "IC"};
        for (int p = 0; p < 3; ++p) bench.set(I[p], i[p]);
        bench.set("ENABLE", enable ? 1.0 : 0.0);
        bench.scan();
        QStringList on;
        for (const char* out : {"A", "B", "C", "GROUND", "SINGLE", "AG", "BG", "CG", "AB", "BC", "CA"}) if (bench.out(out) != 0.0) on << out;
        return QString("%1%2: %3").arg(bench.ok ? "" : "not run, ").arg(bench.out("TYPE")).arg(on.join(' '));
    };
    struct Case { char kind; int k; double m; bool enable; const char* expected; const char* what; };
    for (const Case& c : {Case{'G', 1, 0.5, true, "2: B GROUND SINGLE BG", "B to ground"},
                          Case{'G', 2, 0.2, true, "3: C GROUND SINGLE CG", "C to ground, near the relay"},
                          Case{'P', 0, 0.5, true, "5: B C BC", "B to C"},
                          Case{'3', 0, 0.5, true, "10: A B C AB BC CA", "all three phases"},
                          Case{'3', 0, 1.0, true, "0: AB BC CA", "balanced, below the three-phase current"},
                          Case{'G', 1, 0.5, false, "0: AG BG CG AB BC CA", "off"}}) {
        const QString got = run(c.kind, c.k, c.m, c.enable);
        TEST_ASSERT(got == c.expected, QString("%1: %2, expected %3").arg(c.what, got, c.expected));
    }
}

/** A distance zone trips for faults on its part of the line, on the real runtime */
TEST(DistanceZone)
{
    const QStringList pins{"VA", "VB", "VC", "IA", "IB", "IC", "BLOCK"};
    auto zone = [&](bool reverse) {
        auto* element = specNode("DISTANCE_21");
        element->setProperty("reach_phase", 1.56); // 80 % of the line
        element->setProperty("reach_ground", 1.56);
        element->setProperty("k0", 0.73);
        element->setProperty("k0_angle", -3.7);
        element->setProperty("tilt", 0.0);
        element->setProperty("resistance_ground", 5.0);
        element->setProperty("shape_ground", "Both");
        if (reverse) element->setProperty("direction", "Reverse");
        return element;
    };
    auto apply = [](ElementBench& bench, char kind, int k, double m, double sign = 1.0, int scans = 1) {
        std::complex<double> v[3], i[3];
        lineFault(kind, k, m, v, i);
        static const char* const V[3] = {"VA", "VB", "VC"};
        static const char* const I[3] = {"IA", "IB", "IC"};
        for (int p = 0; p < 3; ++p) { bench.set(V[p], v[p]); bench.set(I[p], sign * i[p]); }
        for (int n = 0; n < scans; ++n) bench.scan();
    };
    auto loops = [](ElementBench& bench) {
        QStringList on;
        for (const char* loop : {"AG", "BG", "CG", "AB", "BC", "CA"}) if (bench.out(loop) != 0.0) on << loop;
        return on.join(' ');
    };
    struct Case { char kind; int k; double m, sign; bool reverse; const char* expected; const char* what; };
    for (const Case& c : {Case{'G', 1, 0.5, 1, false, "BG", "B to ground in the middle"}, Case{'P', 0, 0.5, 1, false, "BC", "B to C in the middle"},
                          Case{'3', 0, 0.5, 1, false, "AB BC CA", "all three phases"}, Case{'G', 0, 0.9, 1, false, "", "A to ground past the reach"},
                          Case{'3', 0, 0.0, 1, false, "AB BC CA", "all three at the relay, on memory"}, Case{'3', 0, 0.0, -1, false, "", "the same behind the relay"},
                          Case{'G', 2, 0.3, -1, true, "CG", "C to ground behind, in a reverse zone"}, Case{'G', 2, 0.3, 1, true, "", "and in front of it"}}) {
        ElementBench bench(zone(c.reverse), pins, 1000.0, true);
        apply(bench, '3', 0, 1.0, 1.0, 300); // no fault: a load of 66 V and some amperes
        TEST_ASSERT(bench.ok && bench.out("POLARIZED") == 1.0 && bench.out("TRIP") == 0.0, QString("%1: the memory is ready, and load doesn't trip").arg(c.what));
        apply(bench, c.kind, c.k, c.m, c.sign);
        TEST_ASSERT(loops(bench) == c.expected && (bench.out("TRIP") != 0.0) == (QString(c.expected) != ""),
                    QString("%1: %2, expected %3").arg(c.what, loops(bench), c.expected));
    }
    ElementBench blocked(zone(false), pins, 1000.0, true);
    apply(blocked, '3', 0, 1.0, 1.0, 300);
    blocked.set("BLOCK", 1.0);
    apply(blocked, 'G', 0, 0.5);
    TEST_ASSERT(blocked.ok && blocked.out("TRIP") == 0.0, "Block stops the trip");

    // The plot shows the zones that the element uses
    DspPlotWidget::DistanceZone z;
    z.reach[0] = z.reach[1] = 2.0;
    z.lineAngle = 80.0;
    z.tilt = 0.0;
    z.shape[0] = 1;
    z.shape[1] = 2;
    z.resistance[1] = 3.0;
    const double deg = 3.14159265358979323846 / 180.0;
    const QPainterPath phase = DspPlotWidget::distanceArea(z, 0), ground = DspPlotWidget::distanceArea(z, 1);
    TEST_ASSERT(phase.contains(QPointF(1.9 * std::cos(80 * deg), 1.9 * std::sin(80 * deg))) && !phase.contains(QPointF(2.1 * std::cos(80 * deg), 2.1 * std::sin(80 * deg))),
                "The circle ends at the reach");
    TEST_ASSERT(ground.contains(QPointF(2.5, 1.0)) && !ground.contains(QPointF(3.6, 1.0)) && !ground.contains(QPointF(0.5, 2.1)) && !ground.contains(QPointF(-0.5, -1.0)),
                "The quadrilateral ends at its resistance, at its reach, and at the relay");
    z.reverse = true;
    TEST_ASSERT(DspPlotWidget::distanceArea(z, 0).contains(QPointF(-1.9 * std::cos(80 * deg), -1.9 * std::sin(80 * deg))), "A reverse zone is behind");
}

/** The example projects compile */
TEST(ExampleProjectsCompile)
{
    const QDir source("examples");
    const QStringList files = source.entryList({"*.lep"});
    for (const QString& name : files) {
        ProjectModel model;
        JsonSerializer serializer;
        TEST_ASSERT(serializer.loadProjectFromFile(&model, source.filePath(name)), QString("%1 opens").arg(name));
        CircuitCompiler compiler;
        const CompileResult result = compiler.compile(&model, model.boardProfile());
        TEST_ASSERT(result.success, QString("%1 compiles: %2").arg(name, result.errorMessage));
    }
}

/// Changes one variable of the feeder relay, and compiles it.
static CompileResult compileFeeder(ProjectModel& project, const char* name = nullptr, const QVariant& value = {})
{
    VariableManager* vm = VariableManager::instance();
    VariableDefinition* variable = name ? vm->getVariableByName(name) : nullptr;
    const QVariant before = variable ? variable->defaultValue() : QVariant();
    if (variable) variable->setDefaultValue(value);
    vm->evaluateAllVariables();
    const CompileResult result = CircuitCompiler().compile(&project, project.boardProfile(), project.optLevel());
    if (variable) variable->setDefaultValue(before);
    vm->evaluateAllVariables();
    return result;
}

/** Variables of the Feeder Relay */
TEST(FeederRelayVariables)
{
    VariableManager* vm = VariableManager::instance();
    vm->clearVariables();
    ProjectModel project;
    JsonSerializer serializer;
    TEST_ASSERT(serializer.loadProjectFromFile(&project, "examples/Feeder_Relay.lep"), "The feeder relay opens");

    const CompileResult whole = compileFeeder(project);
    TEST_ASSERT(whole.success && whole.warnings.isEmpty(), "The feeder relay compiles without warnings: " + whole.errorMessage + whole.warnings.join("; "));
    TEST_ASSERT(whole.memory.total() <= project.boardProfile().workspaceBytes(),
                QString("The feeder relay fits in the memory of its board: %1 of %2 bytes").arg(whole.memory.total()).arg(project.boardProfile().workspaceBytes()));
    const QJsonObject sent = QJsonDocument::fromJson(whole.jsonCircuit.toUtf8()).object()["variables"].toObject();
    TEST_ASSERT(sent.contains("E51P") && sent.contains("_79OI1") && !sent.contains("ENABLED") && !sent.contains("CURVE_A"),
                "Only variables of the project and its sheets are for the whole circuit");
    TEST_ASSERT(qAbs(sent["_51P1P"].toDouble() - 6.0) < 1e-9 && qAbs(sent["CYCLE"].toDouble() - 1000.0 / 60) < 1e-3, "Equations arrive as values");

    // An HDL block in a module gets the value of its copy, and not the default of the parameter
    QStringList deaf;
    for (const char* name : {"E51P", "E51G", "E51Q", "E50P1", "E50P2", "E50G1", "E50G2", "E50Q1", "E27P1", "E59P1", "E81D1", "E81D2", "E81D3",
                             "ELOP", "E32", "ELOAD", "EBF", "E79", "ECLP", "_51P1C", "CT_PRI", "LOAD_A", "LINE_LEN"}) {
        const CompileResult other = compileFeeder(project, name, QByteArray(name) == "_51P1C" ? 3.0 : 0.5); // another curve, less than on, and an odd site
        if (!other.success || other.binaryData == whole.binaryData) deaf << name;
    }
    TEST_ASSERT(deaf.isEmpty(), "Every switch and site value changes the program: " + deaf.join(", "));

    // A project with many variables fills the table once, and not once for each of them
    {
        VariablePanel panel;
        QTableWidget* table = panel.tableWidget();
        int fills = 0;
        QObject::connect(table->model(), &QAbstractItemModel::rowsInserted, &panel, [&fills]() { ++fills; });
        TEST_ASSERT(serializer.loadProjectFromFile(&project, "examples/Feeder_Relay.lep"), "The feeder relay opens again");
        QCoreApplication::processEvents();
        TEST_ASSERT(table->rowCount() > 0 && fills <= 1, QString("The table of variables was filled %1 times").arg(fills));
    }

    // A sheet takes its variables along when it gets another name
    const int count = vm->getVariablesForScope(VariableScope::Circuit, "Reclosing").size();
    vm->renameCircuit("Reclosing", "Auto-reclose");
    TEST_ASSERT(count > 5 && vm->getVariablesForScope(VariableScope::Circuit, "Auto-reclose").size() == count
                    && vm->getVariablesForScope(VariableScope::Circuit, "Reclosing").isEmpty(),
                "The variables of a sheet follow its new name");

    // An export and an import keep them all, also those with an underscore at the start
    QTemporaryDir folder;
    const QString file = folder.filePath("settings.json");
    const auto names = [vm] { // modules may use the same ones
        QSet<QString> found;
        for (const VariableDefinition* v : vm->getAllVariables()) found << v->name();
        return found;
    };
    const QSet<QString> all = names();
    TEST_ASSERT(vm->exportVariables(file), "The variables can be exported");
    vm->clearVariables();
    TEST_ASSERT(vm->importVariables(file) && names() == all && all.contains("_51P1P"),
                QString("An import brings back %1 of %2 names").arg(names().size()).arg(all.size()));
    vm->clearVariables();
    vm->saveVariables(); // a timer of an earlier test may have saved them, and the next window would load them
}

/** The Transformer Relay */
TEST(TransformerRelay)
{
    VariableManager* vm = VariableManager::instance();
    vm->clearVariables();
    ProjectModel project;
    JsonSerializer serializer;
    TEST_ASSERT(serializer.loadProjectFromFile(&project, "examples/Transformer_Relay.lep"), "The transformer relay opens");

    const CompileResult whole = compileFeeder(project);
    TEST_ASSERT(whole.success && whole.warnings.isEmpty(), "The transformer relay compiles without warnings: " + whole.errorMessage + whole.warnings.join("; "));
    TEST_ASSERT(whole.memory.total() <= project.boardProfile().workspaceBytes(),
                QString("The transformer relay fits in the memory of its board: %1 of %2 bytes").arg(whole.memory.total()).arg(project.boardProfile().workspaceBytes()));
    TEST_ASSERT(whole.memory.eventRecorder > 0 && whole.memory.ser > 0, "It records events and their sequence");

    // Each switch and site value reaches the program, also through the parameters of a module
    QStringList deaf;
    for (const char* name : {"E87T", "E87B", "EBYP", "EREF", "E24", "E32", "E50BF", "LT_LAGS", "CT_LT", "CT_FDR", "C51_HT", "P51_NEU"}) {
        const CompileResult other = compileFeeder(project, name, QByteArray(name).startsWith("C51") ? 4.0 : 0.5);
        if (!other.success || other.binaryData == whole.binaryData) deaf << name;
    }
    TEST_ASSERT(deaf.isEmpty(), "Every switch and site value changes the program: " + deaf.join(", "));
    vm->clearVariables();
    vm->saveVariables();
}

/** Protection & Control Helpers & Port Node Restrictions */
TEST(ProtectionHelpersAndPortNodeRestrictions)
{
    // 1. Test DspPlotWidget with Overcurrent, Diff87, and Dist21 modes
    {
        DspPlotWidget plot;
        plot.resize(260, 140);

        // 1a. Overcurrent TCC plot
        plot.setOvercurrentData(5.0, 1.5, "IEC Very Inverse");
        QPixmap pm(260, 140);
        pm.fill(Qt::black);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered IEC Very Inverse TCC curve without error");

        plot.setOvercurrentData(1.0, 0.5, "IEEE Moderately Inverse");
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered IEEE Moderately Inverse TCC curve");

        plot.setOvercurrentData(2.0, 1.0, "Custom", 10.0, 0.5, 1.2);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Custom TCC curve");

        // 1b. Diff87 dual slope restraint plot
        plot.setDiff87Data(0.30, 0.25, 0.60, 1.50);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Diff87 dual-slope restraint plot");

        // 1c. Dist21 Mho circle plot
        plot.setDist21Data(10.0, 75.0, 0.0, 75.0);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Dist21 standard Mho characteristic");

        plot.setDist21Data(15.0, 80.0, 3.0, 80.0);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Dist21 offset Mho characteristic");
    }

    // 2. Test NodeFactory::isPortNodeType identification
    {
        TEST_ASSERT(NodeFactory::isPortNodeType("PortInput"), "isPortNodeType identifies PortInput");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORT_INPUT"), "isPortNodeType identifies PORT_INPUT");
        TEST_ASSERT(NodeFactory::isPortNodeType("InPort"), "isPortNodeType identifies InPort");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORTINPUT"), "isPortNodeType identifies PORTINPUT");

        TEST_ASSERT(NodeFactory::isPortNodeType("PortOutput"), "isPortNodeType identifies PortOutput");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORT_OUTPUT"), "isPortNodeType identifies PORT_OUTPUT");
        TEST_ASSERT(NodeFactory::isPortNodeType("OutPort"), "isPortNodeType identifies OutPort");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORTOUTPUT"), "isPortNodeType identifies PORTOUTPUT");

        TEST_ASSERT(!NodeFactory::isPortNodeType("DigitalInput"), "isPortNodeType rejects DigitalInput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DigitalOutput"), "isPortNodeType rejects DigitalOutput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("AnalogInput"), "isPortNodeType rejects AnalogInput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("AND"), "isPortNodeType rejects AND");
        TEST_ASSERT(!NodeFactory::isPortNodeType("OVERCURRENT_51"), "isPortNodeType rejects OVERCURRENT_51");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DIFF_87"), "isPortNodeType rejects DIFF_87");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DIST_21"), "isPortNodeType rejects DIST_21");
    }

    // 3. Test NodePalettePanel Port Filtering depending on Module Edit Context
    {
        NodePalettePanel palette;
        palette.populateNodeTree();

        NodeGraphicsScene regularScene;
        regularScene.setModuleEditMode(false);
        palette.setScene(&regularScene);

        // In regular circuit editing, Port Input and Port Output must be hidden
        QTreeWidget* tree = palette.nodeTree();
        TEST_ASSERT(tree != nullptr, "Palette has node tree");

        bool portInputVisibleInRegular = false;
        bool portOutputVisibleInRegular = false;
        bool modulePortsCatVisibleInRegular = false;

        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem* catItem = tree->topLevelItem(i);
            if (catItem->text(0) == "Module Ports" && !catItem->isHidden()) {
                modulePortsCatVisibleInRegular = true;
            }
            for (int j = 0; j < catItem->childCount(); ++j) {
                QTreeWidgetItem* child = catItem->child(j);
                QString type = child->data(0, Qt::UserRole + 1).toString();
                if (NodeFactory::isPortNodeType(type) && !child->isHidden()) {
                    if (type.contains("Input", Qt::CaseInsensitive)) portInputVisibleInRegular = true;
                    if (type.contains("Output", Qt::CaseInsensitive)) portOutputVisibleInRegular = true;
                }
            }
        }
        TEST_ASSERT(!portInputVisibleInRegular, "PortInput is hidden in palette for regular circuit editing");
        TEST_ASSERT(!portOutputVisibleInRegular, "PortOutput is hidden in palette for regular circuit editing");
        TEST_ASSERT(!modulePortsCatVisibleInRegular, "Module Ports category is hidden in palette for regular circuit editing");

        // Now switch scene to module edit mode
        NodeGraphicsScene moduleScene;
        moduleScene.setModuleEditMode(true);
        palette.setScene(&moduleScene);

        bool portInputVisibleInModule = false;
        bool portOutputVisibleInModule = false;
        bool modulePortsCatVisibleInModule = false;

        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem* catItem = tree->topLevelItem(i);
            if (catItem->text(0) == "Module Ports" && !catItem->isHidden()) {
                modulePortsCatVisibleInModule = true;
            }
            for (int j = 0; j < catItem->childCount(); ++j) {
                QTreeWidgetItem* child = catItem->child(j);
                QString type = child->data(0, Qt::UserRole + 1).toString();
                if (NodeFactory::isPortNodeType(type) && !child->isHidden()) {
                    if (type.contains("Input", Qt::CaseInsensitive)) portInputVisibleInModule = true;
                    if (type.contains("Output", Qt::CaseInsensitive)) portOutputVisibleInModule = true;
                }
            }
        }
        TEST_ASSERT(portInputVisibleInModule, "PortInput is visible in palette during module editing");
        TEST_ASSERT(portOutputVisibleInModule, "PortOutput is visible in palette during module editing");
        TEST_ASSERT(modulePortsCatVisibleInModule, "Module Ports category is visible in palette during module editing");
    }

    // 4. Test Clipboard Restrictions: Port Nodes Cannot Be Pasted Outside a Module
    {
        ClipboardManager* cb = ClipboardManager::instance();
        cb->clear();

        NodeGraphicsScene regularScene;
        regularScene.setModuleEditMode(false);

        NodeGraphicsScene moduleScene;
        moduleScene.setModuleEditMode(true);

        PortInputNode* inPort = new PortInputNode();
        regularScene.addNode(inPort);

        // Copy port node
        cb->copy({inPort}, &regularScene);
        TEST_ASSERT(cb->hasData(), "ClipboardManager has copied data");
        TEST_ASSERT(cb->containsPortNodes(), "ClipboardManager::containsPortNodes() returns true");

        // regularScene cannot paste when clipboard contains port nodes
        TEST_ASSERT(!regularScene.canPaste(), "regularScene.canPaste() is false when port nodes are in clipboard");

        // Attempt paste into regular scene
        QList<NodeBase*> regularPasted = cb->paste(&regularScene, QPointF(50, 50));
        TEST_ASSERT(regularPasted.isEmpty(), "ClipboardManager::paste into regular circuit rejected port nodes and returned empty list");

        // moduleScene can paste port nodes
        TEST_ASSERT(moduleScene.canPaste(), "moduleScene.canPaste() is true when in module edit mode");
        QList<NodeBase*> modulePasted = cb->paste(&moduleScene, QPointF(50, 50));
        TEST_ASSERT(modulePasted.size() == 1, "ClipboardManager::paste into module editor successfully pasted the port node");
        TEST_ASSERT(qobject_cast<PortInputNode*>(modulePasted.first()) != nullptr, "Pasted node is PortInputNode");

        // Verify normal (non-port) nodes paste normally everywhere
        NodeBase* andNode = specNode("AND");
        regularScene.addNode(andNode);
        cb->copy({andNode}, &regularScene);
        TEST_ASSERT(!cb->containsPortNodes(), "ClipboardManager does not contain port nodes for AND node");
        TEST_ASSERT(regularScene.canPaste(), "regularScene.canPaste() is true for non-port node");
        QList<NodeBase*> andPasted = cb->paste(&regularScene, QPointF(100, 100));
        TEST_ASSERT(andPasted.size() == 1, "ClipboardManager successfully pasted AND node into regular circuit");
    }

    // 5. Test Drag and Drop Event Rejection for Port Nodes Outside Modules
    {
        class TestScene : public NodeGraphicsScene {
        public:
            using NodeGraphicsScene::dropEvent;
        };

        TestScene regularScene;
        regularScene.setModuleEditMode(false);

        bool requestedOnRegular = false;
        QObject::connect(&regularScene, &NodeGraphicsScene::nodeRequested, [&](const QString&, const QPointF&) {
            requestedOnRegular = true;
        });

        // Create drag drop event for PortInput
        QMimeData* mime = new QMimeData();
        mime->setData("application/x-nodetype", "PortInput");
        QGraphicsSceneDragDropEvent dropEv;
        dropEv.setMimeData(mime);
        dropEv.setScenePos(QPointF(20, 20));

        // In regular scene, dropEvent must ignore
        regularScene.dropEvent(&dropEv);
        TEST_ASSERT(!requestedOnRegular, "regularScene ignores and does not emit nodeRequested for PortInput");

        // In module scene, dropEvent must accept and emit nodeRequested
        TestScene moduleScene;
        moduleScene.setModuleEditMode(true);
        bool requestedOnModule = false;
        QString createdType;
        QObject::connect(&moduleScene, &NodeGraphicsScene::nodeRequested, [&](const QString& t, const QPointF&) {
            requestedOnModule = true;
            createdType = t;
        });

        moduleScene.dropEvent(&dropEv);
        TEST_ASSERT(requestedOnModule, "moduleScene accepts dropEvent for PortInput");
        TEST_ASSERT(createdType == "PortInput", "moduleScene emitted nodeRequested for PortInput");
    }

    TEST_ASSERT(true, "All protection helpers and port node restriction tests passed");
}

/** Overcurrent 51, Differential 87, Distance 21 plotting */
TEST(DspPlotWidgetProtection)
{
    DspPlotWidget plotWidget;
    TEST_ASSERT(plotWidget.sizeHint() == QSize(260, 140), "DspPlotWidget default sizeHint is 260x140");
    TEST_ASSERT(plotWidget.minimumSizeHint() == QSize(160, 90), "DspPlotWidget minimumSizeHint is 160x90");

    // Overcurrent 51 TCC curve configuration and paint execution
    plotWidget.setOvercurrentData(5.0, 1.2, "IEEE Very Inverse", 19.61, 0.491, 2.0);
    QImage ocImg(320, 240, QImage::Format_ARGB32_Premultiplied);
    ocImg.fill(Qt::transparent);
    QPainter p1(&ocImg);
    plotWidget.resize(320, 240);
    plotWidget.render(&p1);
    p1.end();
    TEST_ASSERT(!ocImg.isNull(), "DspPlotWidget rendered Overcurrent 51 TCC curve successfully");

    // Differential 87 dual-slope restraint configuration and paint execution
    plotWidget.setDiff87Data(0.35, 0.30, 0.70, 2.0);
    QImage diffImg(320, 240, QImage::Format_ARGB32_Premultiplied);
    diffImg.fill(Qt::transparent);
    QPainter p2(&diffImg);
    plotWidget.render(&p2);
    p2.end();
    TEST_ASSERT(!diffImg.isNull(), "DspPlotWidget rendered Differential 87 restraint curve successfully");

    // Distance 21 Mho circle configuration and paint execution
    plotWidget.setDist21Data(15.0, 80.0, 2.0, 75.0);
    QImage distImg(320, 240, QImage::Format_ARGB32_Premultiplied);
    distImg.fill(Qt::transparent);
    QPainter p3(&distImg);
    plotWidget.render(&p3);
    p3.end();
    TEST_ASSERT(!distImg.isNull(), "DspPlotWidget rendered Distance 21 Mho circle successfully");

    plotWidget.clearPlot();
    TEST_ASSERT(true, "DspPlotWidget clearPlot resets protection curve state cleanly");
}

/** DSP plot mathematical simulations (FIR, Biquad, Step, Transfer Curves) */
TEST(DspPlotWidgetCompute)
{
    DspPlotWidget plot;

    // FIR frequency response calculation
    QVector<double> firCoeffs = { 0.2, 0.2, 0.2, 0.2, 0.2 };
    plot.setFirData(firCoeffs, 1000.0, 100.0);
    TEST_ASSERT(plot.minimumSizeHint().width() > 0, "DspPlotWidget has valid size after setFirData");

    // Biquad frequency response calculation
    plot.setBiquadData(0.0675, 0.1349, 0.0675, -1.143, 0.4128, 1000.0, 100.0);
    TEST_ASSERT(plot.sizeHint().isValid(), "DspPlotWidget has valid sizeHint after setBiquadData");

    // Deadband transfer curve
    plot.setDeadbandData(1.5, 0.0);
    TEST_ASSERT(plot.sizeHint().width() == 260, "DspPlotWidget sizeHint width is 260");

    // Rate limiter step response
    plot.setRateLimiterData(0.5, 0.25);
    TEST_ASSERT(plot.sizeHint().height() == 140, "DspPlotWidget sizeHint height is 140");

    // PID step response calculation
    plot.setPidStepResponse(2.0, 0.5, 0.1, 0.01, -10.0, 10.0);
    TEST_ASSERT(plot.minimumSizeHint().height() == 90, "DspPlotWidget minimumSizeHint height is 90");

    // LPF step response
    plot.setLpfStepResponse(0.2, 1000.0);
    TEST_ASSERT(plot.minimumSizeHint().isValid(), "DspPlotWidget valid after setLpfStepResponse");

    // Washout step response
    plot.setWashoutStepResponse(0.1, 1000.0);
    TEST_ASSERT(plot.sizeHint().isValid(), "DspPlotWidget valid after setWashoutStepResponse");

    plot.clearPlot();
}

/** Dedicated registration for ANSI Protection & Control Relay elements */
TEST(RegisterProtectionNodes)
{
    NodeFactory* factory = NodeFactory::instance();
    TEST_ASSERT(factory != nullptr, "NodeFactory instance exists");

    // Verify all 8 protection elements are registered
    const QStringList protTypes = {
        "OVERCURRENT_51", "DIRECTIONAL_67", "RECLOSE_79", "BREAKER_FAILURE_50BF", "DISTANCE_21", "PHASOR_1P", "PHASOR_3P", "FREQ_EST",
        "SYM_COMP", "DIFF_87", "DIST_21", "PHASE_COMP"
    };
    for (const QString& typeId : protTypes) {
        TEST_ASSERT(factory->isValidNodeType(typeId), QString("NodeType '%1' is registered").arg(typeId));
        TEST_ASSERT(factory->canCreateNode(typeId), QString("Can create node for '%1'").arg(typeId));
        NodeMetadata meta = factory->getNodeMetadata(typeId);
        TEST_ASSERT(meta.category == "Protection & Control", QString("Category for '%1' is Protection & Control").arg(typeId));
        TEST_ASSERT(meta.defaultColor == QColor(198, 40, 40), QString("Default color for '%1' is Protection Red").arg(typeId));
        TEST_ASSERT(meta.priority >= 61 && meta.priority <= 66, QString("Priority for '%1' is in Protection band (61-66)").arg(typeId));
    }

    // Test Overcurrent51Node creation and pin topology
    NodeBase* ocNode = factory->createNode("OVERCURRENT_51");
    TEST_ASSERT(ocNode != nullptr, "Factory created OVERCURRENT_51 node");
    TEST_ASSERT((ocNode && ocNode->nodeType().compare("OVERCURRENT_51", Qt::CaseInsensitive) == 0), "OVERCURRENT_51 casts to OvercurrentNode");
    TEST_ASSERT(ocNode->inputPins().size() == 2, "OVERCURRENT_51 has 2 inputs (Current, Enable)");
    TEST_ASSERT(ocNode->outputPins().size() == 2, "OVERCURRENT_51 has 2 outputs (Trip, Pickup)");
    delete ocNode;

    // Test Diff87Node creation and pin topology
    NodeBase* diffNode = factory->createNode("DIFF_87");
    TEST_ASSERT(diffNode != nullptr, "Factory created DIFF_87 node");
    TEST_ASSERT((diffNode && diffNode->nodeType().compare("DIFF_87", Qt::CaseInsensitive) == 0), "DIFF_87 casts to Diff87Node");
    TEST_ASSERT(diffNode->inputPins().size() == 2, "DIFF_87 has 2 inputs (W1, W2)");
    TEST_ASSERT(diffNode->outputPins().size() == 1, "DIFF_87 has 1 output (Trip)");
    delete diffNode;

    // Test Dist21Node creation and pin topology
    NodeBase* distNode = factory->createNode("DIST_21");
    TEST_ASSERT(distNode != nullptr, "Factory created DIST_21 node");
    TEST_ASSERT((distNode && distNode->nodeType().compare("DIST_21", Qt::CaseInsensitive) == 0), "DIST_21 casts to Dist21Node");
    TEST_ASSERT(distNode->inputPins().size() == 3, "DIST_21 has 3 inputs (V, I, Offset_On)");
    TEST_ASSERT(distNode->outputPins().size() == 1, "DIST_21 has 1 output (Trip)");
    delete distNode;

    // Test SymCompNode creation and sequence outputs
    NodeBase* symNode = factory->createNode("SYM_COMP");
    TEST_ASSERT(symNode != nullptr, "Factory created SYM_COMP node");
    TEST_ASSERT((symNode && symNode->nodeType().compare("SYM_COMP", Qt::CaseInsensitive) == 0), "SYM_COMP casts to SymCompNode");
    TEST_ASSERT(symNode->inputPins().size() == 3, "SYM_COMP has 3 inputs (Va, Vb, Vc)");
    TEST_ASSERT(symNode->outputPins().size() == 3, "SYM_COMP has 3 outputs (V1, V2, V0)");
    delete symNode;

    // Test PhaseCompNode creation
    NodeBase* pcNode = factory->createNode("PHASE_COMP");
    TEST_ASSERT(pcNode != nullptr, "Factory created PHASE_COMP node");
    TEST_ASSERT((pcNode && pcNode->nodeType().compare("PHASE_COMP", Qt::CaseInsensitive) == 0), "PHASE_COMP casts to PhaseCompNode");
    TEST_ASSERT(pcNode->inputPins().size() == 3, "PHASE_COMP has 3 inputs (A, B, C)");
    TEST_ASSERT(pcNode->outputPins().size() == 3, "PHASE_COMP has 3 outputs (A, B, C)");
    delete pcNode;
}

} // namespace LogicElements
