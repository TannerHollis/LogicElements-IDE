#include "stdafx.h"
#include "TestSupport.h"
#include "../../LogicElementsIDE.h"
#include "../commands/Command.h"
#include "../commands/CommandLine.h"
#include "../commands/McpServer.h"
#include "../compiler/CircuitCompiler.h"
#include "../controllers/CompilationController.h"
#include "../controllers/ProjectManager.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableManager.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcess>
#include <QtCore/QTemporaryDir>

namespace LogicElements {

namespace {

const QString Feeder = "examples/Feeder_Relay.lep", Transformer = "examples/Transformer_Relay.lep";
const QString Meta = "io.modelcontextprotocol/";

/** What a command gives, or {"error": why} */
const QJsonObject run(const QString& name, const QJsonObject& given)
{
    try {
        return findCommand(name)->call(given).data;
    } catch (const CommandError& error) {
        return {{"error", error.text()}};
    }
}

const QJsonObject firstWhere(const QJsonValue& list, const QString& key, const QString& value)
{
    for (const QJsonValue& each : list.toArray()) {
        if (each[key].toString() == value) return each.toObject();
    }
    return {};
}

QByteArray contentsOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

const QJsonObject parsed(const QByteArray& line) { return QJsonDocument::fromJson(line).object(); }

const QJsonObject ask(const QString& method, const QJsonObject& params = {}, const QJsonValue& id = 1)
{
    return parsed(McpServer().answer(QJsonDocument(QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}}).toJson(QJsonDocument::Compact)));
}

/** The parameters of a request of the revision without a start, which names its version each time */
QJsonObject modern(QJsonObject params = {}, const QString& version = "2026-07-28")
{
    params["_meta"] = QJsonObject{{Meta + "protocolVersion", version}, {Meta + "clientCapabilities", QJsonObject()}};
    return params;
}

int errorOf(const QJsonObject& answer) { return answer["error"]["code"].toInt(); }

} // namespace

/** The commands see the same as the IDE, in the two relays */
TEST(CommandsMatchTheIde)
{
    for (const QString& path : {Feeder, Transformer}) {
        const QByteArray before = QCryptographicHash::hash(contentsOf(path), QCryptographicHash::Sha256);
        LogicElementsIDE window;
        TEST_ASSERT(window.openProjectFile(path), "The IDE opens " + path);
        const ProjectModel* project = window.projectModel();

        const QJsonObject summary = run("summary", {{"project", path}});
        TEST_ASSERT(summary["name"].toString() == project->projectName() && summary["board"].toString() == project->boardProfile().name(), "Its name and board");
        TEST_ASSERT(summary["variables"].toInt() == project->variables()->getAllVariables().size(), QString("All variables: %1").arg(summary["variables"].toInt()));
        qsizetype total = 0;
        for (const NodeGraph* sheet : project->graphs()) {
            const qsizetype count = firstWhere(summary["sheets"], "name", sheet->name())["elements"].toInt();
            TEST_ASSERT(count == sheet->nodes().size(), QString("%1 has %2 elements").arg(sheet->name()).arg(count));
            TEST_ASSERT(run("elements", {{"project", path}, {"sheet", sheet->name()}, {"limit", 0}})["total"].toInt() == count, "The list of its elements has as many");
            total += count;
        }
        TEST_ASSERT(total > 400 && summary["modules"].toArray().size() == project->modules().size(), "Sheets and modules");

        for (const VariableDefinition* variable : project->variables()->getVariablesForScope(VariableScope::Project)) {
            const QJsonObject listed = firstWhere(run("variables", {{"project", path}, {"name", variable->name()}})["variables"], "name", variable->name());
            const double value = project->variables()->resolveVariableValue(variable->name()).toDouble();
            if (qAbs(listed["value"].toString().toDouble() - value) > 1e-6 * qMax(1.0, qAbs(value))) TEST_ASSERT(false, QString("%1 is %2, not %3").arg(variable->name()).arg(value).arg(listed["value"].toString()));
        }

        // The same program, byte for byte
        window.compileCircuit();
        const QByteArray fromIde = window.compilationController()->latestBinary();
        QTemporaryDir folder;
        const QString output = folder.filePath("relay.lebin");
        const QJsonObject compiled = run("compile", {{"project", path}, {"output", output}});
        TEST_ASSERT(compiled["compiles"].toBool() && !fromIde.isEmpty(), "Both compile it");
        TEST_ASSERT(contentsOf(output) == fromIde, QString("Same program: %1 and %2 bytes").arg(contentsOf(output).size()).arg(fromIde.size()));
        const CompileStats& stats = project->compileStats();
        TEST_ASSERT(compiled["program"]["instructions"].toInt() == stats.instructions && compiled["program"]["crc32"].toString() == QString("%1").arg(stats.crc32, 8, 16, QChar('0')).toUpper(), "Same statistics");
        TEST_ASSERT(compiled["used"]["memory_bytes"].toString().startsWith(QString("%1 of ").arg(stats.workspaceBytes)), "Same memory");
        TEST_ASSERT(QCryptographicHash::hash(contentsOf(path), QCryptographicHash::Sha256) == before, "The project file is as it was");
    }
}

TEST(CommandElements)
{
    const QJsonObject few = run("elements", {{"project", Feeder}, {"limit", 5}});
    TEST_ASSERT(few["elements"].toArray().size() == 5 && few["total"].toInt() > 450, "Only as many as asked for");
    TEST_ASSERT(few["note"].toString().contains("set offset to 5"), "It says how to go on: " + few["note"].toString());
    TEST_ASSERT(QJsonDocument(run("elements", {{"project", Transformer}})).toJson(QJsonDocument::Compact).size() < 25000, "Without a limit, a large project is still a short answer");
    const QJsonObject beyond = run("elements", {{"project", Feeder}, {"offset", 100000}});
    TEST_ASSERT(beyond["elements"].toArray().isEmpty() && beyond["note"].toString().startsWith("None of"), "Nothing is left there");

    // Names and ids tell elements apart
    QSet<QString> ids, names;
    const QJsonArray all = run("elements", {{"project", Transformer}, {"limit", 5000}})["elements"].toArray();
    for (const QJsonValue& each : all) {
        ids.insert(each["id"].toString());
        names.insert(each["module"].toString() + "/" + each["sheet"].toString() + "/" + each["name"].toString());
    }
    TEST_ASSERT(all.size() > 1000 && ids.size() == all.size() && names.size() == all.size(), QString("%1 elements, %2 ids, %3 names").arg(all.size()).arg(ids.size()).arg(names.size()));
    const QJsonObject one = all.at(300).toObject();
    const QJsonArray found = run("elements", {{"project", Transformer}, {"name", one["id"]}})["elements"].toArray();
    TEST_ASSERT(found.size() == 1 && found[0]["name"] == one["name"], "An id finds its element");

    // Settings and wires
    const QJsonObject timer = firstWhere(run("elements", {{"project", Feeder}, {"type", "ton"}})["elements"], "name", "Has settled");
    TEST_ASSERT(timer["settings"]["preset_ms"].toString() == "@_81SETD = 1000", "The variable and its value: " + timer["settings"]["preset_ms"].toString());
    TEST_ASSERT(timer["inputs"]["PT"].toString() == "not connected" && timer["inputs"]["IN"].toString().endsWith(".ok") && timer["outputs"]["Q"].toArray().size() == 3, "Its wires");
    const QJsonObject inside = run("elements", {{"project", Feeder}, {"module", "threephase"}});
    TEST_ASSERT(inside["total"].toInt() == 15 && inside["elements"][0]["module"].toString() == "ThreePhase", "The inside of a module");

    TEST_ASSERT(run("elements", {{"project", Feeder}, {"sheet", "Overcurent"}})["error"].toString().contains("Overcurrent"), "A wrong sheet lists the right ones");
    TEST_ASSERT(run("elements", {{"project", Feeder}, {"type", "TONN"}})["error"].toString().contains("no such type"), "A type that doesn't exist");
    TEST_ASSERT(run("elements", {{"project", Feeder}, {"type", "PID"}})["total"].toInt() == 0, "A type that the project doesn't use");
}

TEST(CommandVariablesAndPins)
{
    const QJsonObject delay = firstWhere(run("variables", {{"project", Feeder}, {"name", "_81SETD"}})["variables"], "name", "_81SETD");
    TEST_ASSERT(QJsonDocument(delay["used_by"].toArray()).toJson().contains("Has settled.preset_ms"), "The setting that uses it");
    const QJsonObject pins = run("pins", {{"project", Feeder}});
    TEST_ASSERT(pins["used"]["analog_inputs"].toString() == "6 of 6" && pins["pins"].toArray().size() == 16, QString("The pins in use: %1").arg(pins["pins"].toArray().size()));
    TEST_ASSERT(firstWhere(run("elements", {{"project", Feeder}, {"type", "DigitalInput"}})["elements"], "name", "BTN_USER")["settings"]["address"].toString() == "%DIN0", "An input has the name of its pin, as in the IDE");
    TEST_ASSERT(firstWhere(pins["pins"], "address", "%DOUT0")["used_on"][0].toString() == "Trip & Breaker Failure", "And where");
    TEST_ASSERT(run("pins", {{"project", Feeder}, {"all", true}})["pins"].toArray().size() == 54, "All pins of the board");
}

TEST(CommandTypes)
{
    int listed = 0;
    const QJsonObject categories = run("types", {})["categories"].toObject();
    for (const QJsonValue& types : categories) listed += int(types.toArray().size());
    TEST_ASSERT(listed == ElementSpecs::all().size(), QString("All types: %1").arg(listed));
    for (const ElementSpec& spec : ElementSpecs::all()) {
        const QJsonObject entry = run("types", {{"type", spec.type}});
        if (entry["type"].toString().isEmpty() || entry["summary"].toString().isEmpty()) TEST_ASSERT(false, spec.type + " has a description");
    }
    const QJsonObject timer = run("types", {{"type", "ton"}});
    TEST_ASSERT(timer["inputs"][0]["name"].toString() == "IN" && timer["settings"][0]["key"].toString() == "preset_ms", "Pins and settings, with the names that elements have");
    TEST_ASSERT(QJsonDocument(run("types", {{"search", "overcurrent"}})).toJson().contains("OVERCURRENT_51"), "Search finds the overcurrent element");
    TEST_ASSERT(run("types", {{"type", "Nothing"}}).contains("error") && run("types", {{"search", "qqq"}}).contains("error"), "And says if there is none");
}

TEST(CommandCompare)
{
    // The same project with one other value
    QJsonObject changed = parsed(contentsOf(Feeder));
    QJsonArray variables = changed["variables"].toArray();
    for (QJsonValueRef each : variables) {
        QJsonObject variable = each.toObject();
        if (variable["name"].toString() == "_81SETD") variable["defaultValue"] = "1500";
        each = variable;
    }
    changed["variables"] = variables;
    QTemporaryDir folder;
    const QString other = folder.filePath("Other.lep");
    QFile file(other);
    if (file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(changed).toJson());
    file.close();

    const QJsonObject result = run("compare", {{"project", Feeder}, {"other", other}});
    TEST_ASSERT(result["total"].toInt() == 1 && result["differences"][0]["what"].toString() == "_81SETD", "One difference");
    TEST_ASSERT(result["differences"][0]["left"].toString().contains("1000") && result["differences"][0]["right"].toString() == "1500", "With both values");
    TEST_ASSERT(run("compare", {{"project", Feeder}, {"other", Feeder}})["total"].toInt() == 0, "None with itself");
    TEST_ASSERT(run("compare", {{"project", Feeder}}).contains("error") && run("compare", {{"project", Feeder}, {"state", 99}}).contains("error"), "It needs something to compare with");
}

TEST(CommandHistory)
{
    // A project with two saves and a change between them
    QTemporaryDir folder;
    const QString path = folder.filePath("Kept.lep");
    QFile::copy(Feeder, path);
    {
        LogicElementsIDE window;
        TEST_ASSERT(window.openProjectFile(path), "The IDE opens the copy");
        window.projectModel()->setScanRateHz(1920);
        TEST_ASSERT(window.projectManager()->saveProject(), "It is saved");
    }
    const QJsonObject history = run("history", {{"project", path}});
    const QJsonArray states = history["states"].toArray();
    TEST_ASSERT(states.size() >= 2 && states[0]["what"].toString().startsWith("Saved") && states[0]["state"].toInt() == states.size(), "The latest first, with its number");
    TEST_ASSERT(run("history", {{"project", path}, {"saves", true}})["total"].toInt() < states.size(), "Only the saves");
    const QJsonObject changes = run("compare", {{"project", path}, {"state", 1}});
    TEST_ASSERT(changes["total"].toInt() == 1 && changes["left"].toString() == "state 1" && changes["differences"][0]["right"].toString().contains("1920"), "What changed since the first state");
    TEST_ASSERT(run("history", {{"project", Feeder}})["note"].toString().contains("no history"), "A file without a history says so");
}

/** Mistakes get an answer that says what to do, and nothing but a program is ever written */
TEST(CommandMistakes)
{
    QTemporaryDir folder;
    const QString project = folder.filePath("Copy.lep");
    QFile::copy(Feeder, project);
    const QByteArray before = contentsOf(project);
    TEST_ASSERT(run("compile", {{"project", project}, {"output", project}})["error"].toString().contains(".lebin"), "A project is never the output");
    TEST_ASSERT(run("compile", {{"project", project}, {"output", folder.filePath("none/a.lebin")}}).contains("error"), "Nor is a folder made for it");
    for (const Command& command : commands()) {
        QJsonObject given{{"project", project}};
        if (command.name == "compare") given["state"] = 1;
        run(command.name, given);
    }
    TEST_ASSERT(contentsOf(project) == before && QDir(folder.path()).entryList(QDir::Files).size() == 1, "No command changes the project or leaves a file");

    TEST_ASSERT(run("summary", {})["error"].toString().contains("project"), "A missing parameter");
    TEST_ASSERT(run("summary", {{"project", "none.lep"}})["error"].toString().contains("none.lep"), "A missing file");
    TEST_ASSERT(run("summary", {{"project", "LICENSE"}})["error"].toString().contains("isn't a project"), "Another kind of file");
    TEST_ASSERT(run("elements", {{"project", Feeder}, {"limit", -1}}).contains("error") && run("elements", {{"project", Feeder}, {"limit", "5"}}).contains("error"), "A wrong number");
    TEST_ASSERT(run("elements", {{"project", Feeder}, {"kind", "TON"}})["error"].toString().contains("It takes project, name, type"), "An unknown parameter");

    // The key that signs programs is in the project, and stays there
    QJsonObject signing = parsed(before), info = signing["project"].toObject();
    const QString secret = QString("5ec7e7").repeated(11).left(64);
    info["ed25519SecretKeyHex"] = secret;
    signing["project"] = info;
    QFile withKey(folder.filePath("Key.lep"));
    if (withKey.open(QIODevice::WriteOnly)) withKey.write(QJsonDocument(signing).toJson());
    withKey.close();
    for (const Command& command : commands()) {
        QJsonObject given{{"project", withKey.fileName()}};
        if (command.name == "compare") given = {{"project", withKey.fileName()}, {"other", project}, {"all", true}};
        TEST_ASSERT(!QJsonDocument(run(command.name, given)).toJson().contains(secret.toUtf8()), command.name + " doesn't tell the secret key");
    }

    // A circuit that doesn't compile is an answer, not a mistake
    QJsonObject broken = parsed(contentsOf(Feeder));
    QJsonObject board = broken["board_profile"].toObject(), limits = board["limits"].toObject();
    limits["max_ram_workspace_bytes"] = limits["workspace_bytes"] = 64;
    board["limits"] = limits;
    broken["board_profile"] = board;
    QFile file(folder.filePath("Broken.lep"));
    if (file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(broken).toJson());
    file.close();
    const CommandResult result = findCommand("compile")->call({{"project", file.fileName()}});
    TEST_ASSERT(!result.success && !result.data["errors"].toArray().isEmpty(), "It says why it doesn't compile: " + readable(result.data));
}

TEST(CommandLineCalls)
{
    const CommandLineOutput overview = runCommandLine({});
    for (const Command& command : commands()) TEST_ASSERT(overview.text.contains("  " + command.name + " ") && runCommandLine({"help", command.name}).text == runCommandLine({command.name, "--help"}).text, "Help for " + command.name);

    const CommandLineOutput listed = runCommandLine({"elements", Feeder, "--type", "TON", "--limit=2"});
    TEST_ASSERT(listed.exitCode == 0 && listed.text.contains("preset_ms: @START_MS = 100") && listed.errors.isEmpty(), "Text for people");
    TEST_ASSERT(parsed(runCommandLine({"--json", "elements", Feeder, "Has settled"}).text.toUtf8())["total"].toInt() == 1, "JSON for scripts, and the name without its option");
    TEST_ASSERT(runCommandLine({"pins", Feeder, "--all"}).text.contains("%AOUT15"), "A switch");

    for (const QStringList& wrong : {QStringList{"open"}, {"summary"}, {"summary", Feeder, "more"}, {"summary", Feeder, "--deep"}, {"elements", Feeder, "--limit"}, {"elements", Feeder, "--limit", "many"}}) {
        const CommandLineOutput output = runCommandLine(wrong);
        TEST_ASSERT(output.exitCode == 2 && output.text.isEmpty() && output.errors.contains("--help"), "Called wrongly: " + output.errors.trimmed());
    }
    TEST_ASSERT(runCommandLine({"summary", "none.lep"}).exitCode == 1, "It couldn't");
}

TEST(McpMessages)
{
    // Clients that start with "initialize"
    for (const char* version : {"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"}) {
        const QJsonObject started = ask("initialize", {{"protocolVersion", version}, {"capabilities", QJsonObject()}, {"clientInfo", QJsonObject{{"name", "test"}, {"version", "1"}}}});
        TEST_ASSERT(started["result"]["protocolVersion"].toString() == version && started["result"]["capabilities"].toObject().contains("tools"), QString("It speaks %1").arg(version));
    }
    TEST_ASSERT(ask("initialize", {{"protocolVersion", "2099-01-01"}})["result"]["protocolVersion"].toString() == "2025-11-25", "For an unknown version, it offers its latest");
    TEST_ASSERT(McpServer().answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})").isEmpty(), "A notification gets no answer");
    TEST_ASSERT(ask("ping", {}, "a")["result"].isObject() && ask("ping", {}, "a")["id"].toString() == "a", "Ping, with the same id");
    TEST_ASSERT(!ask("tools/list")["result"].toObject().contains("resultType"), "Older clients get what they know");

    const QJsonArray tools = ask("tools/list")["result"]["tools"].toArray();
    TEST_ASSERT(tools.size() == commands().size(), "Each command is a tool");
    for (const QJsonValue& tool : tools) {
        const QString name = tool["name"].toString();
        const bool writes = name == "compile" || name == "edit" || name == "undo";
        TEST_ASSERT(tool["inputSchema"]["type"].toString() == "object" && tool["annotations"]["readOnlyHint"].toBool() != writes, name + " says what it takes, and whether it only reads");
    }
    const QJsonObject elements = firstWhere(tools, "name", "elements")["inputSchema"].toObject();
    TEST_ASSERT(elements["required"].toArray() == QJsonArray{"project"} && elements["properties"]["limit"]["type"].toString() == "integer", "With types");

    // Those that name the version with each request
    const QJsonObject found = ask("server/discover", modern())["result"].toObject();
    TEST_ASSERT(found["supportedVersions"][0].toString() == "2026-07-28" && found["resultType"].toString() == "complete" && found["cacheScope"].toString() == "public", "Discovery");
    TEST_ASSERT(found["_meta"][Meta + "serverInfo"]["name"].toString() == "LogicElements-CLI", "It says who it is");
    TEST_ASSERT(ask("tools/list", modern())["result"].toObject().contains("ttlMs"), "The list can be kept");
    const QJsonObject refused = ask("tools/list", modern({}, "1900-01-01"));
    TEST_ASSERT(errorOf(refused) == -32022 && refused["error"]["data"]["requested"].toString() == "1900-01-01" && refused["error"]["data"]["supported"][0].toString() == "2026-07-28", "A version that it doesn't know");
    TEST_ASSERT(errorOf(ask("server/discover")) == -32602, "Discovery without a version");
    TEST_ASSERT(errorOf(ask("tools/list", {{"_meta", QJsonObject{{Meta + "protocolVersion", "2026-07-28"}}}})) == -32602, "Without the capabilities of the client");

    // Tools
    const QJsonObject called = ask("tools/call", {{"name", "summary"}, {"arguments", QJsonObject{{"project", Feeder}}}})["result"].toObject();
    TEST_ASSERT(!called["isError"].toBool() && parsed(called["content"][0]["text"].toString().toUtf8())["name"].toString() == "Feeder Relay", "A tool gives its result as JSON");
    const QJsonObject failed = ask("tools/call", {{"name", "summary"}, {"arguments", QJsonObject{{"project", "none.lep"}}}})["result"].toObject();
    TEST_ASSERT(failed["isError"].toBool() && failed["content"][0]["text"].toString().contains("none.lep"), "What goes wrong in a tool, the agent can read");
    TEST_ASSERT(errorOf(ask("tools/call", {{"name", "upload"}})) == -32602, "There is no tool to upload");
    TEST_ASSERT(errorOf(ask("tools/call", {{"name", "summary"}, {"arguments", 5}})) == -32602, "Arguments that aren't an object");
}

TEST(McpMalformedMessages)
{
    const QList<QPair<QByteArray, int>> wrong{
        {"{", -32700}, {"hello", -32700}, {"\xff\xfe", -32700}, {"[]", -32600}, {"{}", -32600}, {"[1]", 0},
        {R"({"jsonrpc":"1.0","id":1,"method":"ping"})", -32600}, {R"({"jsonrpc":"2.0","id":1})", -32600}, {R"({"jsonrpc":"2.0","id":null,"method":"ping"})", -32600},
        {R"({"jsonrpc":"2.0","id":{},"method":"ping"})", -32600}, {R"({"jsonrpc":"2.0","id":1,"method":7})", -32600},
        {R"({"jsonrpc":"2.0","id":1,"method":"ping","params":[1]})", -32602}, {R"({"jsonrpc":"2.0","id":1,"method":"resources/list"})", -32601}};
    for (const auto& [message, code] : wrong) {
        const QByteArray answer = McpServer().answer(message);
        TEST_ASSERT(!answer.contains('\n') && (code == 0 ? answer.contains("-32600") : errorOf(parsed(answer)) == code), QString("%1: %2").arg(QString::fromLatin1(message), QString::fromUtf8(answer)));
    }
    TEST_ASSERT(McpServer().answer("").isEmpty() && McpServer().answer("  \r").isEmpty(), "An empty line is nothing");
    TEST_ASSERT(McpServer().answer(R"({"jsonrpc":"2.0","id":1,"result":{}})").isEmpty(), "Nor is an answer to a question that it never asked");
    const QJsonArray several = QJsonDocument::fromJson(McpServer().answer(R"([{"jsonrpc":"2.0","id":1,"method":"ping"},{"jsonrpc":"2.0","method":"notifications/x"},{"jsonrpc":"2.0","id":2,"method":"ping"}])")).array();
    TEST_ASSERT(several.size() == 2 && several[1]["id"].toInt() == 2, "Several at once");
}

/** The program itself, as an AI agent starts it */
TEST(McpProgram)
{
    const QString program = QCoreApplication::applicationDirPath() + "/LogicElements-CLI";
    QProcess server;
    server.start(program, {"mcp"});
    TEST_ASSERT(server.waitForStarted(), "LogicElements-CLI is beside the program: " + server.errorString());
    if (server.state() != QProcess::Running) return;

    // A name with letters that only UTF-8 has right, and a line end of Windows
    QTemporaryDir folder;
    const QString path = folder.filePath(QString::fromUtf8("Relais_\xC3\xA9\xE2\x82\xAC.lep"));
    QFile::copy(Feeder, path);
    const auto message = [](int id, const QString& method, const QJsonObject& params) {
        return QJsonDocument(QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}}).toJson(QJsonDocument::Compact);
    };
    server.write(message(1, "initialize", {{"protocolVersion", "2025-06-18"}, {"capabilities", QJsonObject()}, {"clientInfo", QJsonObject{{"name", "test"}, {"version", "1"}}}}) + "\r\n");
    server.write("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\nnot JSON\n");
    server.write(message(2, "tools/call", {{"name", "summary"}, {"arguments", QJsonObject{{"project", path}}}}) + "\n");
    server.write(message(3, "tools/call", {{"name", "compile"}, {"arguments", QJsonObject{{"project", path}}}}) + "\n");
    server.closeWriteChannel();
    TEST_ASSERT(server.waitForFinished(60000) && server.exitStatus() == QProcess::NormalExit && server.exitCode() == 0, "It ends when its input does");

    const QByteArray output = server.readAllStandardOutput();
    const QList<QByteArray> lines = output.split('\n');
    TEST_ASSERT(lines.size() == 5 && lines.last().isEmpty() && !output.contains('\r'), QString("One line for each answer, and nothing else: %1").arg(lines.size()));
    TEST_ASSERT(parsed(lines.value(0))["result"]["serverInfo"]["name"].toString() == "LogicElements-CLI" && errorOf(parsed(lines.value(1))) == -32700, "It starts, and survives a line that isn't JSON");
    TEST_ASSERT(parsed(parsed(lines.value(2))["result"]["content"][0]["text"].toString().toUtf8())["file"].toString() == QFileInfo(path).fileName(), "The path arrives as it was sent");
    TEST_ASSERT(parsed(parsed(lines.value(3))["result"]["content"][0]["text"].toString().toUtf8())["compiles"].toBool(), "It compiles");

    // And as a script does
    const auto call = [&](const QStringList& arguments) {
        QProcess one;
        one.start(program, arguments);
        one.waitForFinished(60000);
        return QPair<int, QByteArray>(one.exitCode(), one.readAllStandardOutput());
    };
    const auto [worked, text] = call({"summary", path, "--json"});
    TEST_ASSERT(worked == 0 && parsed(text)["name"].toString() == "Feeder Relay", "The command line writes JSON");
    TEST_ASSERT(call({"summary"}).first == 2 && call({"summary", "none.lep"}).first == 1, "Its exit codes");
}

/** The program for agents reads the settings of the user, and leaves them alone */
TEST(ReadOnlySettings)
{
    QTemporaryDir folder;
    const QString user = folder.filePath("user");
    QProcess program;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LOGICELEMENTS_USER_DIR", user);
    program.setProcessEnvironment(environment);
    program.start(QCoreApplication::applicationDirPath() + "/LogicElements-CLI", {"compile", Feeder});
    TEST_ASSERT(program.waitForFinished(60000) && program.exitCode() == 0, "It compiles without a folder of the user");
    TEST_ASSERT(!QDir(user).exists(), "And makes none");
}

} // namespace LogicElements
