#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

/**
 * Names of element types, as the compiler writes them.
 *
 * The IDE still has older names for some types, such as CODE_BLOCK for HDL_BLOCK. Signals have the
 * same names in both, such as %DIN0, %DOUT0, %B0, and %F0.
 */
QByteArray withCompilerNames(const QByteArray& json);
