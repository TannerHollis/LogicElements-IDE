#include "stdafx.h"
#include "Command.h"
#include "EditOperations.h"
#include "SignalFinder.h"
#include "SimulationSteps.h"
#include "../settings/AppSettings.h"
#include <algorithm>

using Kind = CommandParameter::Kind;

const QList<Command>& commands()
{
    static const CommandParameter project{"project", Kind::Text, "Path of the project file (.lep)", true};
    static const CommandParameter sheet{"sheet", Kind::Text, "Only this sheet"};
    static const CommandParameter module{"module", Kind::Text, "Only inside this module"};
    static const CommandParameter limit{"limit", Kind::Number, "The most entries to list"};
    static const CommandParameter offset{"offset", Kind::Number, "How many entries to skip, to go on with a list"};

    static const CommandParameter author{"author", Kind::Text, "Who does this, for the history. Without it, the name in the options of the IDE"};

    static const QList<Command> all{
        {"summary",
         "Shows what is in a project: sheets, modules, board, counts, and the latest history.\n"
         "Start here. The names of the sheets and modules narrow down the other commands.",
         {project},
         summarize},
        {"elements",
         "Lists elements with their settings and wires.\n"
         "Each has a name that is unique on its sheet, and an id that is unique in the project. A setting such as \"@PICKUP = 6.2\" takes "
         "its value from a variable. Tags with the same name are connected, also between sheets: ask for the name to find both ends. "
         "Long texts are shortened unless the list has one element.",
         {project, {"name", Kind::Text, "Only those with this in their name, or the one with this id"}, {"type", Kind::Text, "Only this type, such as TON"}, sheet, module, limit, offset},
         listElements},
        {"variables",
         "Lists variables with their values, and the settings that use them.",
         {project, {"name", Kind::Text, "Only those with this in their name"}, limit, offset},
         listVariables},
        {"pins",
         "Lists the inputs and outputs of the board that the project uses or names.",
         {project, {"all", Kind::Switch, "Also the pins that are free"}},
         listPins},
        {"types",
         "Describes the types of elements: pins, settings, and what they do.\n"
         "Without a type, it lists them all by category.",
         {{"type", Kind::Text, "The type to describe, such as TON"}, {"search", Kind::Text, "Only those with this in their name or summary"},
          {"project", Kind::Text, "Path of a project file, for the custom elements of its board"}},
         describeTypes},
        {"compile",
         "Compiles a project and shows errors, warnings, and what the program takes of the board.\n"
         "Nothing is sent to a board. The project file stays as it is.",
         {project, {"output", Kind::Text, "Path of a .lebin file to write the program to. Without it, no file is written"}},
         compileProject,
         "It only writes the file that you name."},
        {"simulate",
         "Runs a project on this computer: sets inputs, lets time pass, and shows what the outputs do and when.\n"
         "The program and its runtime are those of the board, but no board takes part, and each run starts anew. " + SignalFinder::Help + ". "
         "The answer has the changes of what is on or off, with their times. Numbers come as rows of values, and with their range. A phasor is [size, degrees]. "
         "An analog input gets what the board reads at its pin, before the scaling of its element, so look at that element first. "
         "never_set lists the inputs that no step sets: they are off, or 0, which can be a strong signal to a relay whose inputs swing around a voltage.",
         {project, {"for_ms", Kind::Number, "How long to run, in milliseconds of the simulated time, up to 600000", true},
          {"steps", Kind::List, "What happens to the inputs, and when", false, SimulationSteps::schema()},
          {"watch", Kind::Names, "The signals to follow. Without it, the outputs of the board"},
          {"every_ms", Kind::Number, "The time from one row of numbers to the next. Without it, there are about 20 rows"}, limit, offset},
         simulateProject, {}, SimulationSteps::help()},
        {"compare",
         "Lists what differs between two projects, or between a project now and an earlier state in its history.\n"
         "Differences that don't change what the relay does, such as names, notes, and positions, are only counted.",
         {project, {"other", Kind::Text, "Path of the project file to compare it with"},
          {"state", Kind::Number, "Compare with this state from the history instead"}, {"all", Kind::Switch, "Also what doesn't change what the relay does"}, limit, offset},
         compareProjects},
        {"history",
         "Lists what was done in a project, when, and by whom, the latest first.\n"
         "The number of a state is what compare takes.",
         {project, {"saves", Kind::Switch, "Only the saves"}, limit, offset},
         listHistory},
        {"edit",
         "Changes a project: elements, wires, settings, variables, sheets, and modules.\n"
         "All operations are done in order, or none if one can't be. Together they are one step in the history, which people can look at and undo in the IDE. "
         "The answer has the new elements, all that changed, and whether the project compiles now. It is saved even if it doesn't compile. "
         "Look at the elements that you change first, and at the types that you add.",
         {project, {"what", Kind::Text, "What this does, in a few words for the history, such as Add a breaker failure timer", true},
          {"operations", Kind::List, "The operations, each with do and its fields", true, EditOperations::schema()},
          {"try", Kind::Switch, "Only show what it would change, and save nothing"}, author},
         editProject,
         "It changes the project file.", EditOperations::help()},
        {"undo",
         "Takes back your last edit of a project.\n"
         "Only if it is the last step in the history: it doesn't undo what somebody else did.",
         {project, author},
         undoEdit,
         "It changes the project file."},
    };
    return all;
}

const Command* findCommand(const QString& name)
{
    const QList<Command>& all = commands();
    const auto found = std::find_if(all.begin(), all.end(), [&](const Command& command) { return command.name == name; });
    return found == all.end() ? nullptr : &*found;
}

const CommandParameter* Command::parameter(const QString& name) const
{
    const auto found = std::find_if(parameters.begin(), parameters.end(), [&](const CommandParameter& each) { return each.name == name; });
    return found == parameters.end() ? nullptr : &*found;
}

CommandResult Command::call(const QJsonObject& given) const
{
    for (auto it = given.begin(); it != given.end(); ++it) {
        const CommandParameter* known = parameter(it.key());
        if (!known) {
            QStringList names;
            for (const CommandParameter& each : parameters) names << each.name;
            throw CommandError(QString("%1 doesn't take \"%2\". It takes %3.").arg(name, it.key(), names.join(", ")));
        }
        if (known->kind == Kind::Text && !it->isString()) throw CommandError(QString("\"%1\" has to be a text.").arg(it.key()));
        if (known->kind == Kind::Switch && !it->isBool()) throw CommandError(QString("\"%1\" has to be true or false.").arg(it.key()));
        if (known->kind == Kind::List) {
            const QJsonArray items = it->toArray();
            const bool areObjects = std::all_of(items.begin(), items.end(), [](const QJsonValue& item) { return item.isObject(); });
            if ((items.isEmpty() && known->required) || !areObjects) throw CommandError(QString("\"%1\" has to be a list of objects.").arg(it.key()));
        }
        if (known->kind == Kind::Names) {
            const QJsonArray names = it->toArray();
            const bool areTexts = std::all_of(names.begin(), names.end(), [](const QJsonValue& name) { return !name.toString().trimmed().isEmpty(); });
            if (!areTexts) throw CommandError(QString("\"%1\" has to be a list of texts.").arg(it.key()));
        }
        if (known->kind == Kind::Number && (!it->isDouble() || it->toInt(-1) < 0)) throw CommandError(QString("\"%1\" has to be a whole number, 0 or more.").arg(it.key()));
    }
    for (const CommandParameter& each : parameters) {
        if (each.required && each.kind != Kind::Text && given.contains(each.name)) continue; // it isn't empty
        if (each.required && given[each.name].toString().trimmed().isEmpty()) throw CommandError(QString("\"%1\" is missing: %2.").arg(each.name, each.help));
    }
    return run(given);
}

QString authorOf(const QJsonObject& given)
{
    const QString author = given["author"].toString().trimmed();
    return author.isEmpty() ? AppSettings::userName() : author;
}
