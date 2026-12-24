#pragma once

#include <QtCore/QList>

class VariableDefinition;

/**
 * The order of the variable table: the project's, the circuits', the parameters of modules, and the modules' own.
 * In each of these groups, a variable comes after those that its formula uses. The others stay as they are,
 * so a new one is at the end. Variables that need each other go last.
 */
QList<VariableDefinition*> inTableOrder(const QList<VariableDefinition*>& variables);
