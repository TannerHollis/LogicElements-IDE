#include "stdafx.h"
#include "Command.h"
#include "OpenedProject.h"
#include "../compare/ProjectComparison.h"
#include "../elements/ElementSpec.h"
#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <algorithm>

namespace {

QString timeText(const QDateTime& time) { return time.isValid() ? time.toString("yyyy-MM-dd hh:mm") : QString(); }

/** Without the entries that say nothing */
QJsonObject filled(QJsonObject object)
{
    for (auto it = object.begin(); it != object.end();) {
        const bool empty = it->isNull() || it->isUndefined() || (it->isString() && it->toString().isEmpty()) || (it->isArray() && it->toArray().isEmpty()) || (it->isObject() && it->toObject().isEmpty());
        it = empty ? object.erase(it) : ++it;
    }
    return object;
}

QString shortened(const QString& text, bool whole)
{
    constexpr int Most = 300;
    return whole || text.size() <= Most ? text : QString("%1... (%2 characters in all)").arg(text.left(Most)).arg(text.size());
}

// --- History ---------------------------------------------------------------------------------------------------------

/** The latest first, each with the number that compare takes */
QJsonArray statesOf(const ProjectHistory& history, bool onlySaves)
{
    QJsonArray states;
    const QList<HistoryPlace> timeline = history.timeline();
    for (qsizetype i = timeline.size() - 1; i >= 0; --i) {
        const HistoryPlace& place = timeline[i];
        if (onlySaves && !place.isMark()) continue;
        QJsonObject state{{"state", i + 1}, {"what", history.titleOf(place)}, {"time", timeText(history.timeOf(place))}, {"author", history.authorOf(place)}};
        if (!place.isMark()) {
            if (place.index > 0) state["sheet"] = history.steps()[place.index - 1].sheet;
            if (place.index > history.index()) state["undone"] = true;
        }
        states.append(filled(state));
    }
    return states;
}

// --- Elements --------------------------------------------------------------------------------------------------------

/** How its drawing looks, and marks that have a line of their own */
bool isLeftOut(const QString& key)
{
    static const QSet<QString> keys{"width", "height", "color", "alias", "tag_name", "port_name", "ser", "serEnabled", "serTrigger", "ser_trigger",
                                    "eventRecEnabled", "event_rec_enabled", "eventRecLevel", "event_rec_levels_mask", "eventRecTrigger", "event_rec_trigger"};
    return keys.contains(key);
}

QJsonObject settingsOf(const SnapshotElement& element, bool whole)
{
    const ElementSpec* spec = ElementSpecs::find(element.nodeType());
    QJsonObject settings;
    const QMap<QString, QString> variables = element.propertyVariableBindings();
    const QVariantMap properties = element.properties();
    for (const QString& key : QSet<QString>(properties.keyBegin(), properties.keyEnd()) + QSet<QString>(variables.keyBegin(), variables.keyEnd())) {
        if (isLeftOut(key) || (key == "subtitle" && element.isNote())) continue; // a note has it as its name
        const QVariant value = element.getProperty(key);
        const SettingSpec* setting = spec ? spec->setting(key) : nullptr;
        const qsizetype choice = setting ? setting->choiceValues.indexOf(value) : -1;
        if (variables.contains(key)) {
            QString name = variables[key];
            if (!name.startsWith('@')) name.prepend('@');
            settings[key] = QString("%1 = %2").arg(name, value.toString());
        } else if (choice >= 0 && value.typeId() != QMetaType::QString) { // a number needs its meaning, and a word says it
            settings[key] = QString("%1 (%2)").arg(value.toString(), setting->choices.value(choice));
        } else if (value.typeId() == QMetaType::QString) {
            settings[key] = shortened(value.toString(), whole);
        } else {
            settings[key] = QJsonValue::fromVariant(value);
        }
    }
    return filled(settings);
}

QJsonObject elementEntry(const OpenedProject& project, const ProjectPlace& place, int index, bool whole)
{
    const SnapshotElement& element = place.circuit->elements[index];
    QJsonObject inputs, outputs;
    for (const QString& input : element.inputs) inputs[input] = "not connected";
    for (const SnapshotWire& wire : place.circuit->wires) {
        if (wire.to == index) {
            const QString source = project.nameOf(place.circuit->elements[wire.from], place) + "." + wire.output;
            const QString others = inputs[wire.input].toString("not connected");
            inputs[wire.input] = others == "not connected" ? source : others + ", " + source;
        }
        if (wire.from == index) {
            QJsonArray targets = outputs[wire.output].toArray();
            targets.append(project.nameOf(place.circuit->elements[wire.to], place) + "." + wire.input);
            outputs[wire.output] = targets;
        }
    }
    QJsonObject entry{{"name", project.nameOf(element, place)}, {"id", project.idOf(element)}, {"type", element.nodeType()},
                      {"sheet", element.sheet}, {"at", QJsonArray{element.position.x(), element.position.y()}}, {"inputs", inputs}, {"outputs", outputs}, {"settings", settingsOf(element, whole)}};
    if (place.module) entry["module"] = place.module->name;
    if (element.isModule()) {
        const SnapshotModule* module = project.snapshot().module(element.instanceOf);
        entry["instance_of"] = module ? module->name : "a module that is missing";
    }
    if (element.isSerEnabled()) entry["list_of_events"] = element.serTrigger();
    if (element.isEventRecEnabled()) {
        QJsonArray levels;
        for (int level : element.eventRecLevels()) levels.append(level);
        entry["event_recorder_levels"] = levels;
    }
    return filled(entry);
}

void checkPlaces(const OpenedProject& project, const QString& sheet, const QString& module)
{
    const auto check = [](const QString& what, const QString& wanted, const QStringList& names) {
        if (!wanted.isEmpty() && !names.contains(wanted, Qt::CaseInsensitive))
            throw CommandError(QString("There is no %1 \"%2\". There is %3.").arg(what, wanted, names.isEmpty() ? "none" : names.join(", ")));
    };
    QStringList modules;
    for (const SnapshotModule& each : project.snapshot().modules) modules << each.name;
    check("sheet", sheet, project.snapshot().sheets);
    check("module", module, modules);
}

bool isType(const SnapshotElement& element, const QString& wanted)
{
    if (element.nodeType().compare(wanted, Qt::CaseInsensitive) == 0) return true;
    const ElementSpec* spec = ElementSpecs::find(wanted);
    return spec && spec == ElementSpecs::find(element.nodeType());
}

// --- Variables -------------------------------------------------------------------------------------------------------

/** The settings, code blocks, and other variables that use each variable */
QHash<const SnapshotVariable*, QStringList> usesOfVariables(const OpenedProject& project)
{
    QHash<const SnapshotVariable*, QStringList> uses;
    const ProjectSnapshot& snapshot = project.snapshot();
    const auto add = [&](const QString& name, const QString& sheet, const QString& module, const QString& user) {
        const SnapshotVariable* variable = snapshot.variable(name, sheet, module);
        if (variable && !uses[variable].contains(user)) uses[variable] << user;
    };
    for (const ProjectPlace& place : project.places()) {
        const QString module = place.module ? place.module->id : QString();
        for (const SnapshotElement& element : place.circuit->elements) {
            const QString user = QString("%1: %2").arg(place.module ? "module " + place.module->name : element.sheet, project.nameOf(element, place));
            const QMap<QString, QString> bindings = element.propertyVariableBindings();
            for (auto it = bindings.begin(); it != bindings.end(); ++it) add(it->startsWith('@') || it->startsWith('$') ? it->mid(1) : *it, element.sheet, module, user + "." + it.key());
            for (const QString& word : codeWords(element.getRawProperty("code").toString())) add(word, element.sheet, module, user + ".code");
        }
    }
    for (const SnapshotVariable& user : snapshot.variables) {
        for (const SnapshotVariable& variable : snapshot.variables) {
            if (&user != &variable && user.names(variable.name) && snapshot.variable(variable.name, user.scope == "Circuit" ? user.target : QString(), user.inModule() ? user.target : QString()) == &variable)
                uses[&variable] << "variable " + user.name;
        }
    }
    return uses;
}

} // namespace

// --- The commands ----------------------------------------------------------------------------------------------------

CommandResult summarize(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    const ProjectSnapshot& snapshot = project.snapshot();

    QJsonArray sheets, modules;
    for (const QString& name : snapshot.sheets) {
        const auto elements = std::count_if(snapshot.circuit.elements.begin(), snapshot.circuit.elements.end(), [&](const SnapshotElement& e) { return e.sheet == name; });
        sheets.append(QJsonObject{{"name", name}, {"elements", qint64(elements)}});
    }
    for (const SnapshotModule& module : snapshot.modules) {
        QJsonObject entry{{"name", module.name}, {"description", module.description}, {"elements", module.circuit.elements.size()}};
        if (!module.used) entry["used"] = false;
        modules.append(filled(entry));
    }
    QJsonObject result{{"name", snapshot.name}, {"file", snapshot.file}, {"description", snapshot.info["description"]}, {"author", snapshot.info["author"]},
                       {"site", snapshot.info["site"]}, {"version", snapshot.info["version"]}, {"modified", timeText(snapshot.modified)},
                       {"board", snapshot.board.name()}, {"scan_rate_hz", snapshot.info["scan_rate_hz"]}, {"optimization", snapshot.info["optLevel"]},
                       {"sheets", sheets}, {"modules", modules}, {"variables", snapshot.variables.size()}, {"wires", snapshot.circuit.wires.size()}};
    try {
        const QJsonArray states = statesOf(project.history(), false);
        QJsonArray latest;
        for (int i = 0; i < qMin<int>(5, states.size()); ++i) latest.append(states[i]);
        if (states.size() > 1) result["latest_history"] = latest;
    } catch (const CommandError& error) {
        result["history"] = error.text(); // the rest is still worth reading
    }
    return {filled(result)};
}

CommandResult listElements(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    const QString name = given["name"].toString().trimmed(), type = given["type"].toString().trimmed(), sheet = given["sheet"].toString().trimmed(), module = given["module"].toString().trimmed();
    checkPlaces(project, sheet, module);

    struct Found { ProjectPlace place; int index; };
    QList<Found> found;
    for (const ProjectPlace& place : project.places()) {
        if (!module.isEmpty() && (!place.module || place.module->name.compare(module, Qt::CaseInsensitive) != 0)) continue;
        if (!sheet.isEmpty() && place.module) continue;
        for (int i = 0; i < place.circuit->elements.size(); ++i) {
            const SnapshotElement& element = place.circuit->elements[i];
            if (!sheet.isEmpty() && element.sheet.compare(sheet, Qt::CaseInsensitive) != 0) continue;
            if (!type.isEmpty() && !isType(element, type)) continue;
            const bool isNamed = name.isEmpty() || project.nameOf(element, place).contains(name, Qt::CaseInsensitive) || element.title().contains(name, Qt::CaseInsensitive)
                                 || element.nodeId().compare(name, Qt::CaseInsensitive) == 0 || project.idOf(element).compare(name, Qt::CaseInsensitive) == 0;
            if (isNamed) found.append({place, i});
        }
    }
    if (found.isEmpty() && !type.isEmpty() && !ElementSpecs::find(type)) throw CommandError(QString("The project has no \"%1\", and there is no such type. The command types lists them.").arg(type));

    // The entries take time to make in a large project, so only for the part that is shown
    const int from = given["offset"].toInt(), limit = given["limit"].toInt(30);
    QJsonArray entries;
    for (int i = 0; i < found.size(); ++i) entries.append(i >= from && i - from < limit ? QJsonValue(elementEntry(project, found[i].place, found[i].index, found.size() == 1)) : QJsonValue());
    return {partOf(entries, "elements", given, limit, "narrow it down with name, type, sheet, or module")};
}

CommandResult listVariables(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    const QString name = given["name"].toString().trimmed();
    const auto uses = usesOfVariables(project);

    QList<const SnapshotVariable*> found;
    for (const SnapshotVariable& variable : project.snapshot().variables) {
        if (variable.name.contains(name, Qt::CaseInsensitive)) found << &variable;
    }
    QJsonArray entries;
    for (const SnapshotVariable* variable : found) {
        QJsonObject entry{{"name", variable->name}, {"value", variable->value}, {"description", variable->description}};
        if (variable->expression != variable->value) entry["expression"] = variable->expression;
        if (variable->scope == "Circuit") entry["only_on_sheet"] = variable->target;
        if (variable->inModule()) {
            const SnapshotModule* module = project.snapshot().module(variable->target);
            entry[variable->scope == "ModuleParameter" ? "parameter_of_module" : "only_in_module"] = module ? module->name : variable->target;
        }
        const QStringList users = uses.value(variable);
        constexpr int Most = 5;
        QStringList shown = found.size() > 3 ? users.mid(0, Most) : users;
        if (shown.size() < users.size()) shown << QString("and %1 more: ask for this name to see them").arg(users.size() - shown.size());
        entry["used_by"] = shown.isEmpty() ? QJsonValue("nothing") : QJsonValue(QJsonArray::fromStringList(shown));
        entries.append(filled(entry));
    }
    return {partOf(entries, "variables", given, 50, "ask for a name")};
}

CommandResult listPins(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    const ProjectSnapshot& snapshot = project.snapshot();

    QHash<QString, QStringList> users;
    for (const ProjectPlace& place : project.places()) {
        for (const SnapshotElement& element : place.circuit->elements) {
            if (!element.isBoardPin()) continue;
            const QString where = place.module ? "module " + place.module->name : element.sheet;
            QStringList& list = users[element.getProperty("address").toString()];
            if (!list.contains(where)) list << where;
        }
    }

    QSet<QString> named; // by the project, and not only by the board
    for (const QString& address : project.file()["pin_aliases"].toObject().keys()) named.insert(BoardProfile::normalizeAddressKey(address));

    QJsonArray pins;
    QJsonObject used;
    const QList<QPair<PinKind, QString>> kinds{{PinKind::DigitalInput, "digital_inputs"}, {PinKind::DigitalOutput, "digital_outputs"}, {PinKind::AnalogInput, "analog_inputs"}, {PinKind::AnalogOutput, "analog_outputs"}};
    for (const auto& [kind, title] : kinds) {
        const int count = snapshot.board.pinCount(kind);
        int taken = 0;
        for (int i = 0; i < count; ++i) {
            const QString address = BoardProfile::pinAddress(kind, i);
            const PinInfo info = snapshot.board.getPinInfo(address);
            const QStringList usedOn = users.take(address);
            const QString name = snapshot.pinNames.value(address);
            if (!usedOn.isEmpty()) ++taken;
            if (usedOn.isEmpty() && !named.contains(address) && !given["all"].toBool()) continue;
            QJsonObject pin{{"address", address}, {"name", name}, {"pin", info.pin}, {"description", info.desc}, {"mode", info.mode}, {"used_on", QJsonArray::fromStringList(usedOn)}};
            if (kind == PinKind::DigitalInput && snapshot.pinDebounces.contains(address)) pin["debounce_ms"] = snapshot.pinDebounces[address];
            pins.append(filled(pin));
        }
        if (count > 0) used[title] = QString("%1 of %2").arg(taken).arg(count);
    }
    QStringList missing = users.keys(); // what is left
    missing.sort();
    return {filled({{"board", snapshot.board.name()}, {"used", used}, {"pins", pins}, {"not_on_this_board", QJsonArray::fromStringList(missing)}})};
}

CommandResult listHistory(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    const ProjectHistory history = project.history();
    QJsonObject result = partOf(statesOf(history, given["saves"].toBool()), "states", given, 30, {});
    if (!project.file().contains("history")) result["note"] = "This file has no history: it was saved without it, or by an older version.";
    return {result};
}

QJsonObject differencesOf(const ProjectComparison& comparison, bool all, const QJsonObject& given)
{
    QJsonArray differences;
    for (const DifferenceGroup& group : comparison.groups(all)) {
        for (const Difference& difference : group.items) {
            QJsonObject entry{{"group", group.title}, {"what", difference.what}, {"setting", difference.setting}, {"left", difference.left}, {"right", difference.right}, {"sheet", difference.sheet}};
            QJsonArray details;
            for (const Difference& detail : difference.details) {
                if (details.size() == 10) {
                    details.append(QString("and %1 more").arg(difference.details.size() - details.size()));
                    break;
                }
                const QString values = detail.left.isEmpty() && detail.right.isEmpty() ? QString() : QString(": %1 | %2").arg(detail.left, detail.right);
                details.append(QStringList{detail.sheet, detail.what, detail.setting}.filter(QRegularExpression(".")).join(", ") + values);
            }
            entry["details"] = details;
            if (all && !difference.affectsRelay) entry["changes_relay"] = false;
            differences.append(filled(entry));
        }
    }
    return partOf(differences, "differences", given, 50, {});
}

CommandResult compareProjects(const QJsonObject& given)
{
    const OpenedProject project(given["project"].toString());
    if (given.contains("other") == given.contains("state")) throw CommandError("Give either other, the path of a second project, or state, a number from the history.");

    ProjectSnapshot left = project.snapshot(), right;
    if (given.contains("other")) {
        right = OpenedProject(given["other"].toString()).snapshot();
        if (left.name == right.name && left.file != right.file) { // a copy
            left.name = left.file;
            right.name = right.file;
        }
    } else {
        const ProjectHistory history = project.history();
        const QList<HistoryPlace> timeline = history.timeline();
        const int number = given["state"].toInt();
        if (number < 1 || number > timeline.size()) throw CommandError(QString("The history has the states 1 to %1.").arg(timeline.size()));
        // As in the History tab: what was before is on the left
        right = left;
        right.name = "now";
        left = ProjectSnapshot::fromJson(history.stateAt(timeline[number - 1]));
        if (!left.isValid()) throw CommandError(QString("State %1 of the history can't be read.").arg(number));
        left.name = QString("state %1").arg(number);
    }

    const ProjectComparison comparison(left, right);
    const bool all = given["all"].toBool();
    QJsonObject result = differencesOf(comparison, all, given);
    result["left"] = comparison.leftName();
    result["right"] = comparison.rightName();
    if (const int others = comparison.count(true) - comparison.count(false); !all && others > 0) result["not_shown"] = QString("%1 more in names, notes, and positions, which don't change the relay. Set all to see them.").arg(others);
    return {result};
}
