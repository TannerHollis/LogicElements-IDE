// The command that simulates a project: inputs, steps, signals, and what comes of them
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../commands/Command.h"
#include "../commands/CommandLine.h"
#include "../commands/McpServer.h"
#include "../commands/SimulationSteps.h"
#include "../panels/ConsolePanel.h"
#include "TestSupport.h"
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTemporaryDir>
#include <cmath>

namespace LogicElements {

namespace {

const QString Feeder = "examples/Feeder_Relay.lep", Transformer = "examples/Transformer_Relay.lep";

/** What the command gives, or {"error": why} */
const QJsonObject simulate(const QString& project, int ms, const QJsonArray& steps, const QStringList& watch = {}, const QJsonObject& more = {})
{
    QJsonObject given{{"project", project}, {"for_ms", ms}, {"steps", steps}, {"watch", QJsonArray::fromStringList(watch)}};
    for (auto it = more.begin(); it != more.end(); ++it) given[it.key()] = it.value();
    try {
        return findCommand("simulate")->call(given).data;
    } catch (const CommandError& error) {
        return {{"error", error.text()}};
    }
}

/** When a signal turned on or off, for the first time after this one. -1: never */
double timeOf(const QJsonObject& result, const QString& signal, bool value = true, double after = -1)
{
    for (const QJsonValue& each : result["changes"].toArray()) {
        if (each["signal"].toString() == signal && each["value"].toBool() == value && each["ms"].toDouble() > after) return each["ms"].toDouble();
    }
    return -1;
}

// The feeder relay, in secondary amperes and volts: 150 A and 300 V at the ends of the converter, from 1.65 V in its middle
QJsonObject wave(double rms, double degrees, double full) { return {{"rms", rms / full * 1.65}, {"degrees", degrees}, {"offset", 1.65}}; }

QJsonObject currents(double rms)
{
    QJsonObject set;
    for (int i = 0; i < 3; ++i) set[QString("%AIN%1").arg(i)] = wave(rms, -120 * i - 18, 150);
    return set;
}

/** Load, a fault of phase A to ground at this time, and a breaker that opens and closes, or is stuck */
QJsonArray faultAt(double ms, bool opens = true)
{
    QJsonObject load = currents(10.0 / 3), open = currents(0), closed = currents(10.0 / 3);
    for (int i = 0; i < 3; ++i) load[QString("%AIN%1").arg(i + 3)] = wave(120, -120 * i, 300);
    load["%DIN0"] = closed["%DIN0"] = true;
    open["%DIN0"] = false;
    open["%AIN3"] = wave(120, 0, 300);
    QJsonArray steps{QJsonObject{{"set", load}}, QJsonObject{{"at_ms", ms}, {"set", QJsonObject{{"%AIN0", wave(30, -70, 150)}, {"%AIN3", wave(60, 0, 300)}}}}};
    if (opens) {
        steps.append(QJsonObject{{"when", "%DOUT0"}, {"after_ms", 50}, {"set", open}});
        steps.append(QJsonObject{{"when", "%DOUT1"}, {"after_ms", 80}, {"set", closed}});
    }
    return steps;
}

} // namespace

TEST(SimulateFeederRelay)
{
    const QStringList outputs{"%DOUT0", "%DOUT1", "%DOUT2"};
    const QJsonObject load = simulate(Feeder, 1500, {faultAt(0)[0]}, {"I.A", "IA_A", "POT_INPUT.Val", "%DOUT0"}, {{"every_ms", 100}});
    TEST_ASSERT(timeOf(load, "%DOUT0") < 0, "Load alone trips nothing: " + load["error"].toString());
    const QJsonArray phasor = load["at_end"]["I.A"].toArray();
    TEST_ASSERT(std::abs(phasor[0].toDouble() - 10.0 / 3) < 0.02 && std::abs(phasor[1].toDouble() + 18) < 0.5, "A phasor has the size and the angle that were given");
    TEST_ASSERT(std::abs(load["at_end"]["IA_A"].toDouble() - 400) < 2, QString("Primary amperes: %1").arg(load["at_end"]["IA_A"].toDouble()));
    TEST_ASSERT(load["values"].toArray().size() == 15 && load["ranges"].toArray().size() == 3, QString("%1 rows").arg(load["values"].toArray().size()));
    double peak = 0;
    for (const QJsonValue& each : load["ranges"].toArray()) if (each["signal"].toString() == "POT_INPUT.Val") peak = each["max"].toDouble();
    TEST_ASSERT(std::abs(peak - 10.0 / 3 * std::sqrt(2.0)) < 0.05, "A range has the peak, between the rows too");
    TEST_ASSERT(load["never_set"].toArray().contains("ESTOP") && !load["never_set"].toArray().contains("POT_INPUT"), "It says which inputs no step sets");

    const QJsonObject stuck = simulate(Feeder, 2000, faultAt(1000, false), outputs + QStringList{"62BF.Q", "TRIP", "62BF.IN"});
    const double trip = timeOf(stuck, "%DOUT0"), failure = timeOf(stuck, "%DOUT2");
    TEST_ASSERT(trip > 1000 && trip < 1050 && timeOf(stuck, "TRIP") == trip && timeOf(stuck, "62BF.IN") == trip, QString("It trips at %1 ms").arg(trip));
    TEST_ASSERT(std::abs(failure - trip - 200) < 2 && timeOf(stuck, "62BF.Q") == failure, QString("Breaker failure %1 ms later").arg(failure - trip));

    const QJsonObject recloses = simulate(Feeder, 15000, faultAt(8000), outputs);
    const double first = timeOf(recloses, "%DOUT0"), close = timeOf(recloses, "%DOUT1");
    TEST_ASSERT(std::abs(timeOf(recloses, "%DIN0", false) - first - 50) < 1.1, "The breaker opens after its time");
    TEST_ASSERT(timeOf(recloses, "%DOUT2") < 0 && close > first + 300 && close < first + 1000, QString("No breaker failure, and it closes at %1 ms").arg(close));
    TEST_ASSERT(std::abs(timeOf(recloses, "%DIN0", true, first) - close - 80) < 1.1 && recloses["at_end"]["%DIN0"].toBool() && timeOf(recloses, "%DOUT0", true, close) < 0, "The load is back");
    TEST_ASSERT(simulate(Feeder, 15000, faultAt(8000), outputs) == recloses, "The same again");
}

/** What a simulation watches doesn't change what the relay does */
TEST(WatchingChangesNothing)
{
    QStringList all;
    for (int offset = 0;; offset += 200) {
        const QJsonObject part = findCommand("elements")->call({{"project", Feeder}, {"limit", 200}, {"offset", offset}}).data;
        for (const QJsonValue& each : part["elements"].toArray()) {
            if (!each["module"].isUndefined()) continue; // an instance has a name, but not the module
            for (const QString& pin : each["outputs"].toObject().keys()) all << each["id"].toString() + "." + pin;
        }
        if (offset + 200 >= part["total"].toInt()) break;
    }
    const QStringList outputs{"%DOUT0", "%DOUT1", "%DOUT2"};
    const QJsonObject few = simulate(Feeder, 9000, faultAt(8000), outputs), many = simulate(Feeder, 9000, faultAt(8000), outputs + all, {{"limit", 100000}});
    TEST_ASSERT(all.size() > 200 && many["at_end"].toObject().size() > all.size(), QString("All %1 outputs: %2").arg(all.size()).arg(many["error"].toString()));
    for (const QString& output : outputs) TEST_ASSERT(timeOf(few, output) == timeOf(many, output), output + " does the same");
    TEST_ASSERT(few["changes"].toArray().size() == few["total"].toInt() && simulate(Feeder, 9000, faultAt(8000), outputs, {{"limit", 1}, {"offset", 1}})["changes"][0] == few["changes"][1], "A part of the changes");
}

/** Larger than a small board: the runtime here has to have the memory of a large one */
TEST(SimulateLargeProgram)
{
    QJsonObject set;
    for (int i = 0; i < 3; ++i) set[QString("%AIN%1").arg(i)] = wave(0.3, -120 * i, 1.65);
    const QJsonObject result = simulate(Transformer, 1000, {QJsonObject{{"set", set}}}, {"HT1.A", "HT1 A", "HT1/Peak to rms.a", "%DOUT0"});
    const QJsonArray phasor = result["at_end"]["HT1.A"].toArray();
    TEST_ASSERT(phasor.size() == 2 && phasor[0].toDouble() > 0, "The transformer relay runs: " + result["error"].toString());
    TEST_ASSERT(result["at_end"]["HT1/Peak to rms.a"].toArray() == phasor && result["at_end"]["HT1 A"].toArray() == phasor, "The output of a module, what makes it inside, and its tag are the same");
}

TEST(SimulateModulesAndRegisters)
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("Copy.lep");
    TEST_ASSERT(QFile::copy(Feeder, path) && QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner), "A copy");
    const auto add = [](const QString& type, const QString& name, QJsonObject more) {
        more["do"] = "add";
        more["type"] = type;
        more["name"] = name;
        return more;
    };
    const QString hold = "Hold", outer = "Outer", sheet = "Reclosing";
    const QJsonArray operations{
        QJsonObject{{"do", "add_module"}, {"name", hold}},
        QJsonObject{{"do", "set_variable"}, {"module", hold}, {"name", "TIME_MS"}, {"value", 100}, {"parameter", true}},
        add("PortInput", "in", {{"module", hold}}), add("PortOutput", "held", {{"module", hold}}), add("PortOutput", "same", {{"module", hold}}),
        add("TOF", "A/B", {{"module", hold}, {"settings", QJsonObject{{"preset_ms", "@TIME_MS"}}}, {"inputs", QJsonObject{{"IN", "in"}}}, {"outputs", QJsonObject{{"Q", "held.in"}}}}),
        QJsonObject{{"do", "connect"}, {"module", hold}, {"from", "in"}, {"to", "same"}},
        QJsonObject{{"do", "add_module"}, {"name", outer}},
        add("PortInput", "a", {{"module", outer}}), add("PortOutput", "b", {{"module", outer}}),
        add("Module", "Inner", {{"module", outer}, {"instance_of", hold}, {"inputs", QJsonObject{{"in", "a"}}}, {"outputs", QJsonObject{{"held", "b"}}}}),
        add("BoolRegister", "Button", {{"sheet", sheet}}), add("FloatRegister", "Level", {{"sheet", sheet}}), add("FloatRegister", "Seen", {{"sheet", sheet}, {"inputs", QJsonObject{{"In", "Level"}}}}),
        add("Module", "Mine", {{"sheet", sheet}, {"instance_of", hold}, {"settings", QJsonObject{{"TIME_MS", 250}}}, {"inputs", QJsonObject{{"in", "Button"}}}}),
        add("Module", "Both", {{"sheet", sheet}, {"instance_of", outer}, {"inputs", QJsonObject{{"a", "Mine.held"}}}}),
        add("BoolRegister", "Last", {{"sheet", sheet}, {"inputs", QJsonObject{{"In", "Both.b"}}}}),
    };
    QString problem;
    try {
        findCommand("edit")->call({{"project", path}, {"what", "Modules"}, {"operations", operations}});
    } catch (const CommandError& error) {
        problem = error.text();
    }
    TEST_ASSERT(problem.isEmpty(), "Modules to simulate: " + problem);
    const QJsonArray steps{QJsonObject{{"at_ms", 100}, {"set", QJsonObject{{"Button", true}, {"Level", 2.5}}}}, QJsonObject{{"at_ms", 200}, {"set", QJsonObject{{"Button", false}}}}};
    const QJsonObject result = simulate(path, 1000, steps, {"Mine.held", "Mine/A/B.Q", "Mine.same", "Both/Inner/A/B.Q", "Both.b", "Last", "Last.In", "Seen", "Mine/A/B.IN"});
    TEST_ASSERT(!result.contains("error"), result["error"].toString());
    const auto offAfter = [&](const QString& signal, double ms) { return std::abs(timeOf(result, signal, false) - ms) < 3.5; };
    TEST_ASSERT(offAfter("Button", 200) && offAfter("Mine.same", 200) && offAfter("Mine/A/B.IN", 200), "A register is set, and goes through the ports");
    TEST_ASSERT(offAfter("Mine.held", 450) && offAfter("Mine/A/B.Q", 450), "Each instance has its own parameter");
    TEST_ASSERT(offAfter("Both/Inner/A/B.Q", 550) && offAfter("Both.b", 550) && offAfter("Last", 550) && offAfter("Last.In", 550), "A module in a module");
    TEST_ASSERT(result["at_end"]["Seen"].toDouble() == 2.5, "A number in a register");
    TEST_ASSERT(simulate(path, 100, {QJsonObject{{"set", QJsonObject{{"Seen", 1}}}}})["error"].toString().contains("can't be set"), "One with a wire can't be set");
}

TEST(SimulationRefuses)
{
    const auto refuses = [](const QJsonObject& more, const QString& why) {
        const QString error = simulate(Feeder, 100, more["steps"].toArray(), {}, more)["error"].toString();
        TEST_ASSERT(error.contains(why), why + ": " + error);
    };
    const auto step = [](const QJsonObject& step) { return QJsonObject{{"steps", QJsonArray{QJsonObject{{"set", QJsonObject{{"%DIN0", true}}}}, step}}}; };
    const auto set = [&](const QString& signal, const QJsonValue& value) { return step({{"set", QJsonObject{{signal, value}}}}); };
    refuses(set("%DOUT0", true), "Step 2: %DOUT0 can't be set");
    refuses(set("%DIN0", 1), "needs true or false");
    refuses(set("%AIN0", true), "needs a number or a wave");
    refuses(set("%AIN0", QJsonObject{{"hz", 60}}), "either peak or rms");
    refuses(set("%AIN0", QJsonObject{{"peak", 1}, {"angle", 1}}), "doesn't take \"angle\"");
    refuses(set("%DIN99", true), "has no %DIN99");
    refuses(step({{"at_ms", 5}}), "\"set\" is missing");
    refuses(step({{"at_ms", -5}, {"set", QJsonObject{{"%DIN0", true}}}}), "negative");
    refuses(step({{"at_ms", 5}, {"when", "%DOUT0"}, {"set", QJsonObject{{"%DIN0", true}}}}), "not both");
    refuses(step({{"after_ms", 5}, {"set", QJsonObject{{"%DIN0", true}}}}), "need \"when\"");
    refuses(step({{"when", "%AIN0"}, {"set", QJsonObject{{"%DIN0", true}}}}), "isn't on or off");
    refuses({{"watch", QJsonArray{"Nope"}}}, "no element \"Nope\"");
    refuses({{"watch", QJsonArray{"62BF"}}}, "needs the name of an output: Q, ET");
    refuses({{"watch", QJsonArray{"62BF.PT"}}}, "has no wire");
    refuses({{"watch", QJsonArray{5}}}, "list of texts");
    refuses({{"for_ms", 0}}, "for_ms has to be from 1");
    refuses({{"for_ms", 700000}}, "for_ms has to be from 1");
    refuses({{"for_ms", 60000}, {"every_ms", 1}}, "The most is 500");
}

TEST(SimulationWaves)
{
    const QList<SimulationStep> steps = SimulationSteps::read({QJsonObject{{"set", QJsonObject{{"X", QJsonObject{{"peak", 2}, {"hz", 50}, {"degrees", 90}, {"offset", 1}}}}}}});
    const InputValue& x = steps.first().set.first().second;
    TEST_ASSERT(std::abs(x.at(0) - 1) < 1e-9 && std::abs(x.at(0.005) + 1) < 1e-9 && std::abs(x.at(0.015) - 3) < 1e-9 && std::abs(x.at(500.015) - 3) < 1e-6, "offset + peak * cos(360 * hz * t + degrees)");
}

TEST(SimulateFromOutside)
{
    const QString steps = R"([{"set": {"%DIN0": true}}, {"at_ms": 40, "set": {"%DIN0": false}}])";
    const CommandLineOutput text = runCommandLine({"simulate", Feeder, "100", steps, "--watch", "%DIN0, IA_A"});
    TEST_ASSERT(text.exitCode == 0 && text.text.contains("40.638  %DIN0") && text.text.contains("IA_A"), text.text + text.errors);
    TEST_ASSERT(runCommandLine({"simulate", "--help"}).text.contains("A wave has:"), "The help has the steps");

    const auto answer = [](const QString& method, const QJsonObject& params) -> const QJsonObject {
        return QJsonDocument::fromJson(McpServer(true).answer(QJsonDocument(QJsonObject{{"jsonrpc", "2.0"}, {"id", 1}, {"method", method}, {"params", params}}).toJson(QJsonDocument::Compact))).object()["result"].toObject();
    };
    QJsonValue tool;
    for (const QJsonValue& each : answer("tools/list", {})["tools"].toArray()) if (each["name"].toString() == "simulate") tool = each;
    const QJsonValue properties = tool["inputSchema"]["properties"];
    TEST_ASSERT(tool["annotations"]["readOnlyHint"].toBool() && properties["watch"]["items"]["type"].toString() == "string" && properties["steps"]["items"]["properties"].toObject().contains("when"), "One that only reads can simulate");
    const QJsonObject called = answer("tools/call", {{"name", "simulate"}, {"arguments", QJsonObject{{"project", Feeder}, {"for_ms", 50}, {"steps", QJsonArray()}}}});
    TEST_ASSERT(!called["isError"].toBool(true) && called["content"][0]["text"].toString().contains("never_set"), "No steps at all");
}

/** The button Simulate runs the open project in the same runtime */
TEST(SimulateTheOpenProject)
{
    LogicElementsIDE window;
    TEST_ASSERT(window.openProjectFile("examples/Feeder_Relay.lep"), "The relay opens");
    window.actions().simulate->trigger();
    const QString log = window.consolePanel()->toPlainText();
    TEST_ASSERT(log.contains("Simulating 50 scans") && log.contains("ran without an error"), log.right(400));
}

} // namespace LogicElements
