#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <functional>
#include <stdexcept>

/** Something that a command takes */
struct CommandParameter
{
    enum class Kind { Text, Number, Switch, List, Names };

    QString name;
    Kind kind = Kind::Text;
    QString help;
    bool required = false;
    QJsonObject items{}; ///< Of a list: what each of them is, as a JSON Schema
};

struct CommandResult
{
    QJsonObject data;
    bool success = true; ///< false: it did its work, but the answer is no, such as for a circuit that doesn't compile
};

/** Why a command can't do its work, in words for whoever asked */
class CommandError : public std::runtime_error
{
public:
    explicit CommandError(const QString& why) : std::runtime_error(why.toStdString()) {}
    QString text() const { return QString::fromUtf8(what()); }
};

/**
 * One thing that LogicElements-CLI can do. The command line and the MCP server both work from the same list, so a new one
 * only needs its entry in commands(), in Command.cpp.
 */
struct Command
{
    QString name;
    QString help;               ///< The first line is short enough for a list
    QList<CommandParameter> parameters; ///< In the order in which the command line takes them without their names
    std::function<CommandResult(const QJsonObject&)> run;
    QString writes{};           ///< What it writes, as a sentence. Empty: it only reads
    QString details{};          ///< More for the help of the command line, such as what its list takes

    const CommandParameter* parameter(const QString& name) const;
    /** Checks what was given, and runs it. Throws a CommandError */
    CommandResult call(const QJsonObject& given) const;
};

const QList<Command>& commands();
const Command* findCommand(const QString& name);
/** Who changes a project, for its history: the "author" that was given, or else the user of this computer. The MCP server
 *  gives the name of the agent, which can't choose another one */
QString authorOf(const QJsonObject& given);

// What they do. Each throws a CommandError
CommandResult summarize(const QJsonObject& given);
CommandResult listElements(const QJsonObject& given);
CommandResult listVariables(const QJsonObject& given);
CommandResult listPins(const QJsonObject& given);
CommandResult listHistory(const QJsonObject& given);
CommandResult compareProjects(const QJsonObject& given);
CommandResult describeTypes(const QJsonObject& given);
CommandResult compileProject(const QJsonObject& given);
CommandResult simulateProject(const QJsonObject& given);
CommandResult editProject(const QJsonObject& given);
CommandResult undoEdit(const QJsonObject& given);
