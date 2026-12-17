#include "stdafx.h"
#include "BoardMatch.h"
#include "BoardProfile.h"
#include "../compiler/CircuitCompiler.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>

static QString tr(const char* text) { return QCoreApplication::translate("BoardMatch", text); }

/** "RP2350 / Raspberry Pi Pico 2 W" and "Raspberry Pi Pico 2 W RP2350" are the same board. */
static QSet<QString> words(const QString& name)
{
    static const QRegularExpression separators("[^a-z0-9]+");
    const QStringList parts = name.toLower().split(separators, Qt::SkipEmptyParts);
    return QSet<QString>(parts.begin(), parts.end());
}

bool BoardMatch::sameName(const BoardProfile& project, const BoardProfile& connected)
{
    if (!project.platformName().isEmpty()) {
        return project.platformName().compare(connected.platformName(), Qt::CaseInsensitive) == 0;
    }
    return !connected.name().isEmpty() && words(project.name()) == words(connected.name());
}

BoardMatch BoardMatch::compare(const BoardProfile& project, const BoardProfile& connected)
{
    BoardMatch match;
    if (!sameName(project, connected)) {
        match.differences << tr("The project is for “%1”, but this board calls itself “%2”.").arg(project.name(), connected.name());
    }
    const BoardLimits wanted = project.limits();
    const BoardLimits there = connected.limits();
    const auto less = [&](const QString& what, int has, int expected) {
        if (has < expected) match.differences << tr("%1: the project's board has %2, this one %3.").arg(what).arg(expected).arg(has);
    };
    less(tr("Digital inputs"), there.digitalInputs, wanted.digitalInputs);
    less(tr("Digital outputs"), there.digitalOutputs, wanted.digitalOutputs);
    less(tr("Analog inputs"), there.analogInputs, wanted.analogInputs);
    return match;
}

void BoardMatch::checkCustomElements(const CompileResult& program, const BoardProfile& connected)
{
    QSet<QString> seen;
    for (const QJsonValue& value : QJsonDocument::fromJson(program.jsonCircuit.toUtf8()).object()["elements"].toArray()) {
        const QJsonObject element = value.toObject();
        const QString type = element["custom_type"].toString();
        if (type.isEmpty() || seen.contains(type)) continue;
        seen.insert(type);
        const CustomNodeDefinition* node = connected.findCustomNode(type);
        if (!node) {
            // Not every firmware lists them
            differences << tr("The board doesn't list the custom element “%1”.").arg(type);
        } else if (node->functionId != element["function_id"].toInt()) {
            problems << tr("The custom element “%1” is function %2 in the project, but function %3 on the board.")
                            .arg(type).arg(element["function_id"].toInt()).arg(node->functionId);
        }
    }
}
