#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtCore/QStringList>

/** What the program writes, and how it ends: 0 if it worked, 1 if it couldn't or the answer is no, 2 if it was called wrongly */
struct CommandLineOutput
{
    int exitCode = 0;
    QString text;
    QString errors;
};

/** Runs the command that the arguments name, such as "elements Feeder.lep --type TON" */
CommandLineOutput runCommandLine(const QStringList& arguments);

/** The result of a command for people to read */
QString readable(const QJsonObject& result);
