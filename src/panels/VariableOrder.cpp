#include "stdafx.h"
#include "VariableOrder.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableEvaluator.h"
#include <QtCore/QMap>
#include <QtCore/QSet>
#include <QtCore/QVector>
#include <set>

namespace {

/** Puts each variable after the ones that it depends on, and otherwise keeps the order */
QList<VariableDefinition*> byDependency(const QList<VariableDefinition*>& variables)
{
    const int count = static_cast<int>(variables.size());
    QMap<QString, int> indexOf;
    for (int i = 0; i < count; ++i) indexOf[variables[i]->name().toLower()] = i;

    QVector<QVector<int>> dependents(count);
    QVector<int> waitsFor(count, 0); // how many that it depends on aren't in the result yet
    for (int i = 0; i < count; ++i) {
        QSet<int> needed;
        for (const QString& name : VariableEvaluator::extractDependencies(variables[i]->defaultValue().toString())) {
            const int index = indexOf.value(name.toLower(), i);
            if (index != i) needed.insert(index);
        }
        waitsFor[i] = static_cast<int>(needed.size());
        for (int index : needed) dependents[index].append(i);
    }

    std::set<int> ready; // the first one is the next one
    for (int i = 0; i < count; ++i) {
        if (waitsFor[i] == 0) ready.insert(i);
    }
    QList<VariableDefinition*> ordered;
    while (!ready.empty()) {
        const int next = *ready.begin();
        ready.erase(ready.begin());
        ordered.append(variables[next]);
        for (int dependent : dependents[next]) {
            if (--waitsFor[dependent] == 0) ready.insert(dependent);
        }
    }
    for (int i = 0; i < count; ++i) {
        if (waitsFor[i] > 0) ordered.append(variables[i]); // part of a circle, or behind one
    }
    return ordered;
}

} // namespace

QList<VariableDefinition*> inTableOrder(const QList<VariableDefinition*>& variables)
{
    QList<VariableDefinition*> ordered;
    for (VariableScope scope : {VariableScope::Project, VariableScope::Circuit, VariableScope::ModuleParameter, VariableScope::Module}) {
        QList<VariableDefinition*> group;
        for (VariableDefinition* variable : variables) {
            if (variable && variable->scope() == scope) group.append(variable);
        }
        ordered.append(byDependency(group));
    }
    return ordered;
}
