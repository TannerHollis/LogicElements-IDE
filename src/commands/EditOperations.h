#pragma once

#include "EditedProject.h"
#include <QtCore/QJsonArray>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QStringList>

/** What the operations of one edit have done so far */
struct Edit
{
    explicit Edit(const QString& path) : project(path) {}

    EditedProject project;
    QList<QPointer<NodeBase>> added;
    QString firstPlace; ///< Where it was done, for the history
};

/** One thing that an edit can do. The table of them, in EditOperations.cpp, gives the checks, the schema, and the help */
struct EditOperation
{
    QString name;
    QString help;
    QStringList needs, takes;
    void (*run)(Edit& edit, const QJsonObject& operation);
};

namespace EditOperations {

/** Does them in order. Throws a CommandError that says which one can't be done. The project is of no use then */
void run(Edit& edit, const QJsonArray& operations);
/** For the help: a line for each operation, and one for each of its fields */
QString help();
/** What an operation looks like, as a JSON Schema */
QJsonObject schema();

} // namespace EditOperations
