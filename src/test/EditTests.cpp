#include "stdafx.h"
#include "TestSupport.h"
#include "../../LogicElementsIDE.h"
#include "../commands/Command.h"
#include "../commands/EditedProject.h"
#include "../commands/McpServer.h"
#include "../controllers/ProjectManager.h"
#include "../controllers/ProjectUndoController.h"
#include "../elements/ElementSpec.h"
#include "../history/ProjectHistory.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableManager.h"
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QTemporaryDir>

// The commands that change a project, and what the IDE does when they have changed the one that is open

namespace LogicElements {

namespace {

const QString Failure = "Trip & Breaker Failure";

/** A copy of an example to change */
class Copy
{
public:
    explicit Copy(const QString& name = "Feeder_Relay") : path(m_folder.filePath("relay.lep")) { QFile::copy("examples/" + name + ".lep", path); QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner); }

    const QJsonObject run(const QString& command, QJsonObject given = {}) const
    {
        given["project"] = path;
        try {
            return findCommand(command)->call(given).data;
        } catch (const CommandError& error) {
            return {{"error", error.text()}};
        }
    }
    const QJsonObject edit(const QJsonArray& operations, const QString& author = "Agent", bool onlyTry = false) const { return run("edit", {{"what", "Test edit"}, {"operations", operations}, {"author", author}, {"try", onlyTry}}); }
    /** Why it can't be done, after making sure that the file is as it was */
    QString refusal(const QJsonArray& operations) const
    {
        const QByteArray before = contentsOf(path);
        const QString error = edit(operations)["error"].toString();
        return contentsOf(path) == before ? error : QString("The file has changed");
    }
    const QJsonObject element(const QString& name, const QString& module = {}) const
    {
        QJsonObject given{{"name", name}};
        if (!module.isEmpty()) given["module"] = module;
        for (const QJsonValue& each : run("elements", given)["elements"].toArray()) {
            if (each["name"].toString() == name || each["id"].toString() == name) return each.toObject();
        }
        return {};
    }

private:
    QTemporaryDir m_folder;

public:
    const QString path;
};

QJsonObject add(const QString& type, const QString& name, QJsonObject more = {{"sheet", Failure}})
{
    more["do"] = "add";
    more["type"] = type;
    if (!name.isEmpty()) more["name"] = name;
    return more;
}

QJsonObject with(QJsonObject operation, const QString& key, const QJsonValue& value)
{
    operation[key] = value;
    return operation;
}

QJsonArray retrip()
{
    return {QJsonObject{{"do", "set_variable"}, {"name", "RETRIP_MS"}, {"value", "BFD_MS / 2"}, {"description", "Time before the retrip"}, {"sheet", Failure}},
            with(with(add("TON", "62RT"), "settings", QJsonObject{{"preset_ms", "@RETRIP_MS"}}), "inputs", QJsonObject{{"IN", "Does current flow?.failing"}}),
            with(with(add("BoolRegister", "RETRIP"), "inputs", QJsonObject{{"In", "62RT.Q"}}), "list_of_events", "rising")};
}

} // namespace

TEST(EditAddsLogic)
{
    const Copy copy;
    const QJsonObject result = copy.edit(retrip());
    TEST_ASSERT(result["saved"].toBool() && result["compiles"].toBool() && result["added"].toArray().size() == 2, "It is saved, and compiles: " + QJsonDocument(result).toJson());
    TEST_ASSERT(result["changes"].toArray().size() == 3, QString("The answer lists the timer, the register, and the variable: %1").arg(result["changes"].toArray().size()));
    const QJsonObject timer = copy.element("62RT");
    TEST_ASSERT(timer["settings"]["preset_ms"].toString() == "@RETRIP_MS = 100" && timer["inputs"]["IN"].toString() == "Does current flow?.failing", "The timer has its variable and its wire");
    TEST_ASSERT(timer["outputs"]["Q"][0].toString() == "RETRIP.In" && copy.element("RETRIP")["list_of_events"].toString() == "rising", "And the register its mark");

    // The new ones stand in nobody's way
    LogicElementsIDE window;
    TEST_ASSERT(window.openProjectFile(copy.path), "The IDE opens it");
    const NodeGraph* sheet = window.projectModel()->getGraph(Failure);
    for (const NodeBase* added : sheet->nodes()) {
        if (added->label() != "62RT" && added->label() != "RETRIP") continue;
        for (const NodeBase* other : sheet->nodes()) {
            if (other != added && !other->isNote() && other->sceneBoundingRect().intersects(added->sceneBoundingRect())) TEST_ASSERT(false, added->label() + " is on top of " + other->label());
        }
    }

    // One step, which the IDE can undo
    const qsizetype count = sheet->nodes().size();
    TEST_ASSERT(window.projectUndoController()->undoText() == "Test edit" && window.projectUndoController()->history().steps().last().author == "Agent" && window.projectUndoController()->history().steps().last().sheet == Failure, "It is a step of the agent");
    window.projectUndoController()->undo();
    TEST_ASSERT(window.projectModel()->getGraph(Failure)->nodes().size() == count - 2 && !window.projectModel()->variables()->getVariableByName("RETRIP_MS"), "The IDE undoes all of it");
}

TEST(EditChangesOnlyWhatItSays)
{
    const Copy copy("Transformer_Relay");
    const QJsonObject result = copy.edit({QJsonObject{{"do", "set_variable"}, {"name", "FNOM"}, {"value", 50}}}, "Agent", true);
    TEST_ASSERT(result["changes"].toArray().size() == 1 && !result["saved"].toBool() && !copy.run("history").contains("error"), "One change");
    copy.edit({QJsonObject{{"do", "add_sheet"}, {"name", "Spare"}}});
    const QJsonObject compared = copy.run("compare", {{"other", "examples/Transformer_Relay.lep"}, {"all", true}});
    TEST_ASSERT(compared["total"].toInt() == 1 && compared["differences"][0]["what"].toString() == "Sheet Spare", "Saving changes nothing else, in a project with everything: " + QJsonDocument(compared).toJson().left(400));
}

TEST(EditRefuses)
{
    const Copy copy;
    const auto refuses = [&](const QJsonArray& operations, const QString& why) {
        const QString error = copy.refusal(operations);
        TEST_ASSERT(error.contains(why), QString("\"%1\" is in: %2").arg(why, error));
    };
    const auto timer = [](const QString& key, const QJsonValue& value) { return QJsonArray{with(add("TON", "T"), "settings", QJsonObject{{key, value}})}; };
    refuses({add("TON", "T", {})}, "Say where");
    refuses({add("TOON", "T")}, "no type");
    refuses({add("TON", "T", {{"sheet", "Nowhere"}})}, "There is no sheet");
    refuses(timer("preset", 5), "It has preset_ms");
    refuses(timer("preset_ms", -1), "from 0 to");
    refuses(timer("preset_ms", 1.5), "whole number");
    refuses(timer("preset_ms", "soon"), "has to be a number");
    refuses(timer("preset_ms", "@NOPE"), "no variable");
    refuses({with(add("DigitalInput", {}), "settings", QJsonObject{{"address", "%DIN99"}})}, "has no DigitalInput");
    refuses({add("DigitalInput", "52B")}, "name_pin");
    refuses({add("AnalogInput", {})}, "uses every AnalogInput");
    refuses({add("PortInput", "a")}, "inside a module");
    refuses({add("AND", "G"), add("TON", "T"), QJsonObject{{"do", "connect"}, {"from", "G"}, {"to", "T.PT"}}}, "Operation 3 (connect)");
    refuses({add("AND", "G"), add("AND", "H", {{"sheet", "Overcurrent"}}), QJsonObject{{"do", "connect"}, {"from", "G"}, {"to", "H.A"}}}, "aren't on the same sheet");
    refuses({add("AND", "G"), QJsonObject{{"do", "connect"}, {"from", "G"}, {"to", "62BF.IN"}}}, "already has a wire");
    refuses({QJsonObject{{"do", "remove_variable"}, {"name", "FNOM"}}}, "needs the variable FNOM");
    refuses({QJsonObject{{"do", "set_variable"}, {"name", "NEW"}, {"value", "1 + NOPE"}}}, "can't be worked out");
    refuses({QJsonObject{{"do", "set_variable"}, {"name", "FNOM"}, {"value", 60}}}, "changes nothing");
    refuses({QJsonObject{{"do", "remove"}, {"element", "TRIP"}, {"colour", 1}}}, "doesn't take \"colour\"");
    refuses({QJsonObject{{"do", "fly"}}}, "has to be one of add");
    refuses({}, "list of objects");
    TEST_ASSERT(copy.run("edit", {{"operations", retrip()}})["error"].toString().contains("\"what\" is missing"), "The history needs a text");

    // Something else writes the file while it works
    EditedProject project(copy.path);
    project.model().addGraph(new NodeGraph("Spare", &project.model()));
    QFile file(copy.path);
    TEST_ASSERT(file.open(QIODevice::Append) && file.write("\n") == 1, "The file changes");
    file.close();
    const QByteArray other = contentsOf(copy.path);
    QString error;
    try {
        project.save(project.now(), "Test edit", "Agent", {});
    } catch (const CommandError& refused) {
        error = refused.text();
    }
    TEST_ASSERT(error.contains("in the meantime") && contentsOf(copy.path) == other, "It isn't written over");
}

TEST(EditWiresAndNames)
{
    const Copy copy;
    copy.edit(retrip());
    TEST_ASSERT(!copy.edit({QJsonObject{{"do", "set"}, {"element", "62RT"}, {"settings", QJsonObject{{"preset_ms", 80}}}}}).contains("error") && copy.element("62RT")["settings"]["preset_ms"].toInt() == 80, "A setting changes, and the name stays");
    copy.edit({QJsonObject{{"do", "set"}, {"element", "62RT"}, {"settings", QJsonObject{{"preset_ms", QJsonValue()}}}}});
    TEST_ASSERT(copy.element("62RT")["settings"]["preset_ms"].toInt() == ElementSpecs::find("TON")->setting("preset_ms")->value.toInt(), "Null gives what a new one has");
    const QJsonObject replaced = copy.edit({QJsonObject{{"do", "connect"}, {"from", "62BF.Q"}, {"to", "RETRIP.In"}, {"replace", true}}, QJsonObject{{"do", "disconnect"}, {"to", "62RT.IN"}}, QJsonObject{{"do", "set"}, {"element", "62RT"}, {"name", "1.5 cycles"}}});
    TEST_ASSERT(!replaced.contains("error") && copy.element("RETRIP")["inputs"]["In"].toString() == "62BF.Q" && copy.element("1.5 cycles")["inputs"]["IN"].toString() == "not connected", "Wires change");
    TEST_ASSERT(!copy.edit({QJsonObject{{"do", "connect"}, {"from", "1.5 cycles.Q"}, {"to", "RETRIP"}, {"replace", true}}}).contains("error"), "A name can have a point in it");
    TEST_ASSERT(!copy.edit({QJsonObject{{"do", "remove"}, {"element", copy.element("1.5 cycles")["id"]}}}).contains("error") && copy.element("RETRIP")["inputs"]["In"].toString() == "not connected", "An element goes with its wires, by its id");

    TEST_ASSERT(!copy.edit({QJsonObject{{"do", "name_pin"}, {"address", "%DIN5"}, {"name", "SPARE_IN"}}, with(add("DigitalInput", {}), "settings", QJsonObject{{"address", "SPARE_IN"}})}).contains("error"), "A pin by its new name");
    TEST_ASSERT(copy.element("SPARE_IN")["settings"]["address"].toString() == "%DIN5", "It has the address");
    copy.edit({QJsonObject{{"do", "rename_sheet"}, {"sheet", "Reclosing"}, {"name", "79"}}});
    TEST_ASSERT(copy.run("compile")["compiles"].toBool() && copy.run("variables", {{"name", "_79OI1"}})["variables"][0]["only_on_sheet"].toString() == "79", "Variables follow their sheet");
    TEST_ASSERT(copy.edit({QJsonObject{{"do", "remove_sheet"}, {"sheet", "Read Me"}}})["saved"].toBool(), "A sheet goes");
}

TEST(EditModules)
{
    const Copy copy;
    const QJsonObject inHold{{"module", "Hold"}}, inOuter{{"module", "Outer"}};
    const QJsonObject made = copy.edit({
        QJsonObject{{"do", "add_module"}, {"name", "Hold"}, {"description", "Keeps a signal"}},
        QJsonObject{{"do", "set_variable"}, {"module", "Hold"}, {"name", "TIME_MS"}, {"value", 100}, {"parameter", true}},
        add("PortInput", "in", inHold), add("PortOutput", "held", inHold),
        with(with(with(add("TOF", "Hold it", inHold), "settings", QJsonObject{{"preset_ms", "@TIME_MS"}}), "inputs", QJsonObject{{"IN", "in"}}), "outputs", QJsonObject{{"Q", "held.in"}}),
        QJsonObject{{"do", "add_module"}, {"name", "Outer"}},
        add("PortInput", "a", inOuter), add("PortOutput", "b", inOuter),
        with(with(with(add("Module", "Inner", inOuter), "instance_of", "Hold"), "inputs", QJsonObject{{"in", "a"}}), "outputs", QJsonObject{{"held", "b"}}),
        with(with(with(add("Module", "Mine"), "instance_of", "Hold"), "settings", QJsonObject{{"TIME_MS", 250}}), "inputs", QJsonObject{{"in", "62BF.Q"}}),
        with(with(add("Module", "Both"), "instance_of", "Outer"), "inputs", QJsonObject{{"a", "Mine.held"}}),
    });
    TEST_ASSERT(made["compiles"].toBool(), "Modules, one inside the other: " + QJsonDocument(made).toJson().left(600));
    TEST_ASSERT(copy.element("Mine")["settings"]["TIME_MS"].toInt() == 250 && copy.element("Both")["inputs"]["a"].toString() == "Mine.held", "The instance has its parameter and its wire");
    TEST_ASSERT(copy.refusal({with(add("Module", "Loop", inHold), "instance_of", "Outer")}).contains("inside itself"), "No module is inside itself");

    // The IDE opens a module that has another one inside, with its wires
    LogicElementsIDE window;
    TEST_ASSERT(window.openProjectFile(copy.path), "The IDE opens it");
    const NodeGraph* outer = JsonSerializer::graphOf(*window.projectModel()->getModuleByName("Outer"));
    TEST_ASSERT(outer->connections().size() == 2, QString("The inner module keeps its wires: %1").arg(outer->connections().size()));

    // A port that goes takes the wires of the instances along
    TEST_ASSERT(copy.edit({QJsonObject{{"do", "remove"}, {"module", "Hold"}, {"element", "in"}}, QJsonObject{{"do", "set"}, {"element", "Mine"}, {"settings", QJsonObject{{"TIME_MS", QJsonValue()}}}}})["saved"].toBool(), "A port goes");
    TEST_ASSERT(copy.element("Mine")["inputs"].toObject().isEmpty() && !copy.element("Mine")["settings"].toObject().contains("TIME_MS"), "And the pin with it, and the parameter has its default");
    TEST_ASSERT(copy.element("Inner", "Outer")["inputs"].toObject().isEmpty(), "Also inside another module");
}

/** Every type can be added, and every setting of it can be given the value that it has */
TEST(EditEveryType)
{
    const Copy copy;
    const QHash<QString, QString> pins{{"DigitalInput", "%DIN0"}, {"DigitalOutput", "%DOUT0"}, {"AnalogInput", "%AIN0"}, {"AnalogOutput", "%AOUT0"}};
    QJsonArray operations;
    for (const ElementSpec& spec : ElementSpecs::all()) {
        if (spec.type == "Module" || spec.type.startsWith("Port")) continue;
        QJsonObject operation = add(spec.type, {}, {{"sheet", "Read Me"}});
        if (pins.contains(spec.type)) operation["settings"] = QJsonObject{{"address", pins[spec.type]}};
        operations.append(operation);
    }
    const QJsonObject added = copy.edit(operations);
    TEST_ASSERT(added["added"].toArray().size() == operations.size(), QString("All types: %1 of %2 %3").arg(added["added"].toArray().size()).arg(operations.size()).arg(added["error"].toString()));
    int settings = 0;
    QJsonArray again;
    for (const QJsonValue& each : added["added"].toArray()) {
        const QString id = each["id"].toString();
        const QJsonObject values = copy.element(id)["settings"].toObject();
        const ElementSpec* spec = ElementSpecs::find(each["type"].toString());
        QJsonObject given;
        for (const QString& key : spec->keys()) {
            const bool isPinName = key == "alias" && spec->category == "Board I/O";
            if (values.contains(key) && !isPinName) given[key] = values[key];
        }
        settings += int(given.size());
        if (!given.isEmpty()) again.append(QJsonObject{{"do", "set"}, {"element", id}, {"settings", given}});
    }
    // A title that is made of a setting can change, but no setting
    const QJsonObject same = copy.edit(again);
    const QJsonArray changes = same["changes"].toArray();
    const bool isSame = std::all_of(changes.begin(), changes.end(), [](const QJsonValue& each) { return each["setting"].toString() == "Name" && !each["changes_relay"].toBool(true); });
    TEST_ASSERT(settings > 150 && isSame && (!changes.isEmpty() || same["error"].toString() == "This changes nothing."), QString("%1 settings as the lists show them: %2").arg(settings).arg(QString(QJsonDocument(same).toJson().left(400))));
}

TEST(UndoEdit)
{
    const Copy copy;
    const QJsonObject before = JsonSerializer::readFile(copy.path).object();
    TEST_ASSERT(copy.run("undo", {{"author", "Agent"}})["error"].toString().contains("nothing to undo"), "Nothing was done yet");
    copy.edit(retrip());
    TEST_ASSERT(copy.run("undo", {{"author", "Somebody"}})["error"].toString().contains("by Agent"), "Only one's own");
    const QJsonObject undone = copy.run("undo", {{"author", "Agent"}});
    TEST_ASSERT(undone["undone"].toString() == "Test edit" && undone["changes"].toArray().size() == 3, "It says what is gone");
    TEST_ASSERT(copy.run("compare", {{"other", "examples/Feeder_Relay.lep"}, {"all", true}})["total"].toInt() == 0, "All is as before");
    QString error;
    const ProjectHistory history = ProjectHistory::ofFile(JsonSerializer::readFile(copy.path).object(), &error);
    TEST_ASSERT(error.isEmpty() && history.steps().size() == 1 && history.index() == 0, "The step is there to redo: " + error);
    TEST_ASSERT(before["graphs"].toArray().size() == JsonSerializer::readFile(copy.path).object()["graphs"].toArray().size(), "All sheets");
}

TEST(AgentsAreNamed)
{
    const Copy copy;
    const auto line = [](const QString& method, const QJsonObject& params) { return QJsonDocument(QJsonObject{{"jsonrpc", "2.0"}, {"id", 1}, {"method", method}, {"params", params}}).toJson(QJsonDocument::Compact); };
    const auto call = [&](McpServer& server, const QJsonObject& more) -> const QJsonObject {
        QJsonObject given{{"project", copy.path}, {"what", "By an agent"}, {"operations", retrip()}};
        for (auto it = more.begin(); it != more.end(); ++it) given[it.key()] = it.value();
        return QJsonDocument::fromJson(server.answer(line("tools/call", {{"name", "edit"}, {"arguments", given}}))).object();
    };
    McpServer server;
    server.answer(line("initialize", {{"protocolVersion", "2025-06-18"}, {"clientInfo", QJsonObject{{"name", "helper"}}}}));
    TEST_ASSERT(call(server, {{"author", "Tanner"}}).contains("error"), "An agent can't take the name of a person");
    TEST_ASSERT(!call(server, {})["result"]["isError"].toBool(true), "It edits");
    TEST_ASSERT(copy.run("history")["states"][0]["author"].toString() == "helper (AI agent)", "Under its name");

    McpServer reader(true);
    TEST_ASSERT(call(reader, {}).contains("error"), "One that only reads can't edit");
    const QJsonObject tools = QJsonDocument::fromJson(reader.answer(line("tools/list", {}))).object()["result"].toObject();
    for (const QJsonValue& tool : tools["tools"].toArray()) TEST_ASSERT(tool["annotations"]["readOnlyHint"].toBool(), tool["name"].toString() + " only reads");
}

TEST(FileChangedByOthers)
{
    const Copy copy;
    LogicElementsIDE window;
    TEST_ASSERT(window.openProjectFile(copy.path), "Open");
    const auto hasTimer = [&] {
        const QList<NodeBase*> nodes = window.projectModel()->getGraph(Failure)->nodes();
        return std::any_of(nodes.begin(), nodes.end(), [](const NodeBase* each) { return each->label() == "62RT"; });
    };
    window.projectManager()->lookForOtherChanges(); // a question would fail the test
    copy.edit(retrip());
    {
        TestAnswers user({"No"});
        window.projectManager()->lookForOtherChanges();
        window.projectManager()->lookForOtherChanges();
        TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("AI agent") && !hasTimer(), "It asks once");
    }
    const QByteArray agents = contentsOf(copy.path);
    window.projectModel()->setModified(true);
    {
        TestAnswers user({"Cancel"});
        TEST_ASSERT(!window.projectManager()->saveProject() && user.shown().size() == 1 && contentsOf(copy.path) == agents, "Saving asks, and leaves the file");
    }
    {
        TestAnswers user({"Open the New Version"});
        TEST_ASSERT(!window.projectManager()->saveProject() && hasTimer() && !window.projectModel()->isModified(), "The new version is open");
    }
    TEST_ASSERT(window.projectManager()->saveProject(), "Now it saves without a question");
    TEST_ASSERT(window.projectManager()->saveProject(), "And after its own save too");
    copy.edit({QJsonObject{{"do", "add_sheet"}, {"name", "Spare"}}});
    TestAnswers user({"Replace It"});
    TEST_ASSERT(window.projectManager()->saveProject() && contentsOf(copy.path).size() > 0 && !contentsOf(copy.path).contains("\"Spare\""), "Or it replaces the file");
}

/** Changing a setting doesn't take a name away */
TEST(GivenNamesStay)
{
    const std::unique_ptr<NodeBase> timer(specNode("TON")), constant(NodeFactory::instance()->createNode("Constant"));
    timer->setProperty("preset_ms", 500);
    TEST_ASSERT(timer->title() == "TON [500ms]", "A title of its own: " + timer->title());
    timer->setTitle("TON [200ms]"); // saved when a variable had another value
    timer->setProperty("preset_ms", 300);
    TEST_ASSERT(timer->title() == "TON [300ms]", "It follows the setting: " + timer->title());
    constant->setProperty("dataType", 2);
    constant->setTitle("2.5"); // the same
    constant->setProperty("value", -4.0);
    TEST_ASSERT(constant->title() == "-4.0", "Also with a sign and decimals: " + constant->title());
    constant->setProperty("dataType", 0);
    timer->setTitle("62BF");
    timer->setProperty("preset_ms", 400);
    TEST_ASSERT(timer->title() == "62BF", "A name stays: " + timer->title());
    constant->setProperty("value", false);
    const QString made = constant->title();
    constant->setTitle("Always");
    constant->setProperty("value", true);
    TEST_ASSERT(made == "FALSE" && constant->title() == "Always", "Also that of a constant");
}

} // namespace LogicElements
