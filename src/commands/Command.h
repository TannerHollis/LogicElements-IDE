#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <functional>
#include <stdexcept>

/** Something that a command takes */
struct CommandParameter
{
    enum class Kind { Text, Number, Switch };

    QString name;
    Kind kind = Kind::Text;
    QString help;
    bool required = false;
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
    bool onlyReads = true;      ///< false: it can write a file that the caller names

    const CommandParameter* parameter(const QString& name) const;
    /** Checks what was given, and runs it. Throws a CommandError */
    CommandResult call(const QJsonObject& given) const;
};

const QList<Command>& commands();
const Command* findCommand(const QString& name);

// What they do. Each throws a CommandError
CommandResult summarize(const QJsonObject& given);
CommandResult listElements(const QJsonObject& given);
CommandResult listVariables(const QJsonObject& given);
CommandResult listPins(const QJsonObject& given);
CommandResult listHistory(const QJsonObject& given);
CommandResult compareProjects(const QJsonObject& given);
CommandResult describeTypes(const QJsonObject& given);
CommandResult compileProject(const QJsonObject& given);
