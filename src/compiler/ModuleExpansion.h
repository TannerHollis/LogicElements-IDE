#pragma once

#include "../circuit/Circuit.h"
#include <QtCore/QMap>

/**
 * Puts a copy of its circuit in the place of each module, also of those inside others, until none is left.
 *
 * An element of a copy is called <instance>__<element>, and its alias starts with the one of the instance. Settings
 * that take their value from a parameter or a variable of the module get the value they have in this instance.
 * False: it can't, and error says why.
 */
bool expandModules(Circuit& circuit, const ModuleCircuits& modules, const QMap<QString, QString>& pinAliases, QString& error);
