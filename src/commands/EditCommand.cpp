#include "stdafx.h"
#include "Command.h"
#include "EditOperations.h"
#include "OpenedProject.h"
#include "../compare/ProjectComparison.h"
#include "../history/ProjectHistory.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QDateTime>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>

namespace {

/** The settings that name a variable which isn't there, and the variables that can't be worked out */
QStringList problemsOf(const OpenedProject& project)
{
    QStringList problems;
    const ProjectSnapshot& snapshot = project.snapshot();
    for (const ProjectPlace& place : project.places()) {
        for (const SnapshotElement& element : place.circuit->elements) {
            const QMap<QString, QString> bindings = element.propertyVariableBindings();
            for (auto it = bindings.begin(); it != bindings.end(); ++it) {
                if (!snapshot.variable(*it, element.sheet, place.module ? place.module->id : QString())) problems << QString("%1 of %2 (%3) needs the variable %4").arg(it.key(), project.nameOf(element, place), place.module ? "module " + place.module->name : element.sheet, *it);
            }
        }
    }
    ProjectModel model;
    project.openIn(model);
    const QMap<QString, VariableEvalResult> values = model.variables()->evaluateAllVariables();
    for (const VariableDefinition* variable : model.variables()->getAllVariables()) {
        const VariableEvalResult value = values.value(variable->name());
        if (!value.isValid) problems << QString("The variable %1 can't be worked out: %2").arg(variable->name(), value.errorMessage.isEmpty() ? value.displayResult : value.errorMessage);
    }
    return problems;
}

/** What the edit has added, as the lists name it, with the place and the pins to go on with */
QJsonArray entriesOf(const QList<QPointer<NodeBase>>& added, const OpenedProject& after)
{
    QHash<QString, const NodeBase*> elements;
    for (const NodeBase* element : added) {
        if (element) elements[element->nodeId()] = element;
    }
    QJsonArray entries;
    for (const ProjectPlace& place : after.places()) {
        for (const SnapshotElement& each : place.circuit->elements) {
            const NodeBase* element = elements.value(each.nodeId());
            if (!element) continue;
            const auto namesOf = [](const QList<NodePin*>& pins) {
                QJsonArray names;
                for (const NodePin* pin : pins) names.append(pin->name());
                return names;
            };
            const QRectF area = element->sceneBoundingRect();
            entries.append(QJsonObject{{"name", after.nameOf(each, place)}, {"id", after.idOf(each)}, {"type", each.nodeType()}, {place.module ? "module" : "sheet", place.module ? place.module->name : each.sheet},
                                       {"at", QJsonArray{element->pos().x(), element->pos().y()}}, {"size", QJsonArray{qRound(area.width()), qRound(area.height())}},
                                       {"inputs", namesOf(element->inputPins())}, {"outputs", namesOf(element->outputPins())}});
        }
    }
    return entries;
}

/** What is different now, as compare lists it */
void addChanges(QJsonObject& result, ProjectSnapshot before, ProjectSnapshot after)
{
    before.name = "before";
    after.name = "now";
    const QJsonObject changes = differencesOf(ProjectComparison(before, after), true, {});
    result["changes"] = changes["differences"];
    if (changes.contains("note")) result["note"] = changes["note"].toString() + " compare shows them all.";
}

} // namespace

CommandResult editProject(const QJsonObject& given)
{
    const QString path = given["project"].toString();
    Edit edit(path);
    EditOperations::run(edit, given["operations"].toArray());

    const QJsonObject now = edit.project.now();
    if (ProjectHistory::stateOf(now) == ProjectHistory::stateOf(edit.project.before())) throw CommandError("This changes nothing.");
    const OpenedProject before(edit.project.before(), QFileInfo(path).fileName()), after(now, before.snapshot().file);

    // Problems that were there before are no reason to refuse
    const QStringList known = problemsOf(before);
    QStringList problems = problemsOf(after);
    problems.removeIf([&](const QString& problem) { return known.contains(problem); });
    if (const qsizetype more = problems.size() - 12; more > 0) problems = problems.mid(0, 12) << QString("And %1 more").arg(more);
    if (!problems.isEmpty()) throw CommandError(problems.join(".\n") + ".\nNothing was changed.");

    const bool onlyTry = given["try"].toBool();
    QJsonObject result = whetherItCompiles(after);
    if (!edit.added.isEmpty()) result["added"] = entriesOf(edit.added, after);
    addChanges(result, before.snapshot(), after.snapshot());
    if (!onlyTry) edit.project.save(now, given["what"].toString().trimmed(), authorOf(given), edit.firstPlace);
    result["saved"] = !onlyTry;
    return {result};
}

CommandResult undoEdit(const QJsonObject& given)
{
    const QString path = given["project"].toString();
    const QByteArray contents = contentsOf(path);
    const OpenedProject before(path);
    ProjectHistory history = before.history();
    if (history.index() == 0) throw CommandError("There is nothing to undo.");
    const HistoryStep step = history.steps()[history.index() - 1];
    if (step.author != authorOf(given)) {
        throw CommandError(QString("The last step is \"%1\", by %2. Only your own steps can be undone here, and you are %3. The IDE can undo any step.")
                               .arg(step.action, step.author.isEmpty() ? "somebody without a name" : step.author, authorOf(given).isEmpty() ? "somebody without a name" : authorOf(given)));
    }
    if (!history.goTo(history.index() - 1)) throw CommandError("The step can't be read.");

    QJsonObject file = history.state(), info = file["project"].toObject();
    for (const char* key : {"created", "statistics"}) {
        if (before.file().contains(key)) file[key] = before.file()[key];
    }
    info["modifiedDate"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    file["project"] = info;
    writeProject(path, contents, file, history);

    QJsonObject result{{"undone", step.action}};
    addChanges(result, before.snapshot(), OpenedProject(file, before.snapshot().file).snapshot());
    return {result};
}
