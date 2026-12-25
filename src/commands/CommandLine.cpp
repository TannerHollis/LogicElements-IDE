#include "stdafx.h"
#include "CommandLine.h"
#include "Command.h"
#include "../Version.h"
#include "../serialization/JsonSerializer.h"
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <algorithm>
#include <numeric>

namespace {

using Kind = CommandParameter::Kind;

/** The call was wrong, such as an option that doesn't exist */
class UsageError : public CommandError
{
public:
    using CommandError::CommandError;
};

QString overview()
{
    QString text = "LogicElements-CLI " LOGICELEMENTS_IDE_VERSION "\n"
                   "Reads and edits projects of LogicElements IDE. It doesn't connect to a board.\n\n"
                   "  LogicElements-CLI <command> <project.lep> [options]\n\n";
    for (const Command& command : commands()) text += QString("  %1 %2\n").arg(command.name, -10).arg(command.help.section('\n', 0, 0));
    text += QString("  %1 %2\n\n").arg("mcp", -10).arg("Offers the commands to an AI agent, as an MCP server on the standard input and output. With --read-only, without edit and undo.");
    return text + "  --json     Write JSON, for scripts\n"
                  "  --help     Show this, or the options of a command\n"
                  "  --version  Show the version\n";
}

QString helpFor(const Command& command)
{
    QString usage = "LogicElements-CLI " + command.name, options;
    for (const CommandParameter& parameter : command.parameters) {
        if (parameter.required) usage += " <" + parameter.name + ">";
        const QString value = parameter.kind == Kind::Text ? " <text>" : parameter.kind == Kind::Number ? " <number>" : parameter.kind == Kind::List ? " <file.json>" : parameter.kind == Kind::Names ? " <a,b>" : "";
        options += QString("  %1 %2\n").arg("--" + parameter.name + value, -20).arg(parameter.help);
    }
    return QString("%1\n\n  %2 [options]\n\n%3  %4 Write JSON, for scripts\n").arg(command.help, usage, options).arg("--json", -20) + (command.details.isEmpty() ? QString() : "\n" + command.details);
}

QJsonValue valueOf(const CommandParameter& parameter, const QString& text)
{
    if (parameter.kind == Kind::Text) return text;
    if (parameter.kind == Kind::Names) {
        QJsonArray names;
        for (const QString& name : text.split(',', Qt::SkipEmptyParts)) names.append(name.trimmed());
        return names;
    }
    if (parameter.kind == Kind::List) {
        QString error;
        const bool isJson = text.trimmed().startsWith('[');
        QJsonParseError parsing{};
        const QJsonDocument list = isJson ? QJsonDocument::fromJson(text.toUtf8(), &parsing) : JsonSerializer::readFile(text, &error);
        if (!list.isArray()) throw CommandError(QString("%1 can't be read as a list in JSON: %2.").arg(isJson ? "This" : text, isJson ? parsing.errorString() : error.isEmpty() ? "it is something else" : error));
        return list.array();
    }
    bool isNumber = false;
    const int number = text.toInt(&isNumber);
    if (!isNumber) throw UsageError(QString("--%1 needs a whole number, not \"%2\".").arg(parameter.name, text));
    return number;
}

/** What the arguments after the name of the command give it */
QJsonObject readArguments(const Command& command, const QStringList& arguments)
{
    QJsonObject given;
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        const QString& argument = arguments[i];
        if (!argument.startsWith("--")) { // the next one that has no value yet
            const auto next = std::find_if(command.parameters.begin(), command.parameters.end(), [&](const CommandParameter& each) { return each.kind != Kind::Switch && !given.contains(each.name); });
            if (next == command.parameters.end()) throw UsageError(QString("There is no use for \"%1\".").arg(argument));
            given[next->name] = valueOf(*next, argument);
            continue;
        }
        const QString name = argument.mid(2).section('=', 0, 0);
        const CommandParameter* parameter = command.parameter(name);
        if (!parameter) throw UsageError(QString("%1 has no option --%2.").arg(command.name, name));
        if (parameter->kind == Kind::Switch) given[name] = true;
        else if (argument.contains('=')) given[name] = valueOf(*parameter, argument.section('=', 1));
        else if (i + 1 < arguments.size()) given[name] = valueOf(*parameter, arguments[++i]);
        else throw UsageError(QString("--%1 needs a value.").arg(name));
    }
    for (const CommandParameter& each : command.parameters) {
        if (each.required && !given.contains(each.name)) throw UsageError(QString("The %1 is missing.").arg(each.name));
    }
    return given;
}

} // namespace

CommandLineOutput runCommandLine(const QStringList& given)
{
    QStringList arguments = given;
    const bool asJson = arguments.removeAll("--json") > 0;
    const bool wantsHelp = arguments.removeAll("--help") + arguments.removeAll("-h") > 0;
    if (arguments.contains("--version")) return {0, "LogicElements-CLI " LOGICELEMENTS_IDE_VERSION "\n", {}};
    if (arguments.isEmpty() || arguments.first() == "help") {
        const Command* asked = findCommand(arguments.value(1));
        return {0, asked ? helpFor(*asked) : overview(), {}};
    }
    const Command* command = findCommand(arguments.takeFirst());
    if (!command) return {2, {}, QString("There is no command \"%1\". --help lists them.\n").arg(given.first())};
    if (wantsHelp) return {0, helpFor(*command), {}};
    try {
        const CommandResult result = command->call(readArguments(*command, arguments));
        return {result.success ? 0 : 1, asJson ? QString::fromUtf8(QJsonDocument(result.data).toJson()) : readable(result.data), {}};
    } catch (const UsageError& error) {
        return {2, {}, QString("%1 --help shows how to use %2.\n").arg(error.text(), command->name)};
    } catch (const std::exception& error) {
        return {1, {}, QString::fromUtf8(error.what()) + "\n"};
    }
}

// --- Text for people -------------------------------------------------------------------------------------------------

namespace {

/** "used_by" as "Used by" */
QString heading(QString key)
{
    key.replace('_', ' ');
    if (!key.isEmpty()) key[0] = key[0].toUpper();
    return key;
}

/** JSON sorts its keys by name. This is the order in which people want them */
QStringList inOrder(const QStringList& keys)
{
    static const QStringList first{"saved", "undone", "compiles", "errors", "ms", "signal", "state", "address", "key", "name", "left", "right", "group", "what", "setting", "type", "id", "value", "expression", "time", "author", "file", "summary", "description", "sheet", "module", "label", "default", "unit", "min", "max", "choices"};
    static const QStringList last{"help", "used_by", "added", "changes", "details", "sheets", "modules", "variables", "elements", "pins", "settings", "differences", "values", "ranges", "at_end", "never_set", "states", "latest_history", "not_shown", "total", "note"};
    QStringList ordered;
    for (const QString& key : first) if (keys.contains(key)) ordered << key;
    for (const QString& key : keys) if (!first.contains(key) && !last.contains(key)) ordered << key;
    for (const QString& key : last) if (keys.contains(key)) ordered << key;
    return ordered;
}

QString plain(const QJsonValue& value)
{
    if (value.isBool()) return value.toBool() ? "yes" : "no";
    if (value.isDouble()) return QString::number(value.toDouble(), 'g', 10);
    if (value.isArray()) {
        QStringList items;
        for (const QJsonValue& item : value.toArray()) items << plain(item);
        return items.isEmpty() ? QString("none") : items.join(", ");
    }
    return value.toString();
}

bool isSimple(const QJsonValue& value)
{
    if (value.isObject()) return false;
    if (!value.isArray()) return !value.toString().contains('\n');
    const QJsonArray items = value.toArray();
    return std::all_of(items.begin(), items.end(), [](const QJsonValue& item) { return !item.isObject() && !item.isArray(); }) && plain(value).size() <= 100;
}

/** One line for each entry, if all of it fits on lines */
QString table(const QJsonArray& entries, const QString& indent, bool ofNames = false)
{
    QStringList keys;
    for (const QJsonValue& entry : entries) keys += entry.toObject().keys();
    keys.removeDuplicates();
    keys = inOrder(keys);
    QList<QStringList> rows{QStringList()};
    for (const QString& key : keys) rows.first() << (ofNames ? key : heading(key));
    for (const QJsonValue& entry : entries) {
        QStringList row;
        for (const QString& key : keys) {
            if (!isSimple(entry[key])) return {};
            row << plain(entry[key]);
        }
        rows << row;
    }
    QList<qsizetype> widths(keys.size(), 0);
    for (const QStringList& row : rows) for (qsizetype i = 0; i < row.size(); ++i) widths[i] = qMax(widths[i], row[i].size());
    if (std::accumulate(widths.begin(), widths.end() - 1, qsizetype(0)) > 110) return {}; // the last column may be long
    QString text;
    for (const QStringList& row : rows) {
        QString line;
        for (qsizetype i = 0; i < row.size(); ++i) line += row[i].leftJustified(widths[i] + 2);
        text += indent + line.trimmed() + '\n';
    }
    return text;
}

/** Of a list of names, such as those of settings, the keys stay as they are */
QString block(const QJsonObject& object, const QString& indent, bool ofNames = false)
{
    QString text;
    for (const QString& key : inOrder(object.keys())) {
        const QJsonValue value = object[key];
        const QString title = ofNames ? key : heading(key);
        if (isSimple(value)) {
            text += QString("%1%2: %3\n").arg(indent, title, plain(value));
        } else if (value.isObject()) {
            const bool names = key == "settings" || key == "at_end" || key == "inputs" || key == "outputs" || key == "categories";
            text += QString("%1%2:\n%3").arg(indent, title, block(value.toObject(), indent + "  ", names));
        } else if (value.isArray()) {
            const QJsonArray items = value.toArray();
            const QString lines = items.first().isObject() ? table(items, indent + "  ", key == "values") : QString();
            text += QString("%1%2:\n%3").arg(indent, title, lines);
            if (!lines.isEmpty()) continue;
            for (const QJsonValue& item : items) text += item.isObject() ? block(item.toObject(), indent + "  ") + '\n' : QString("%1  %2\n").arg(indent, plain(item));
        } else {
            text += QString("%1%2:\n").arg(indent, title);
            for (const QString& line : value.toString().split('\n')) text += indent + "  " + line + '\n';
        }
    }
    return text;
}

} // namespace

QString readable(const QJsonObject& result)
{
    return block(result, {});
}
