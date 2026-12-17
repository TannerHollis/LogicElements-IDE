#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

/**
 * Names of signals and elements, as the compiler writes them.
 *
 * Studio shows PLC names such as %I0 and %Q0, and project files contain them. The compiler accepts
 * only %IN0, %OUT0, %B0, and %F0, and has dropped its older type names.
 */
QByteArray withCompilerNames(const QByteArray& json);

/** Address of a pin as Studio writes it: %IN0 becomes %I0, and %OUT0 becomes %Q0. */
QString studioPinAddress(const QString& address);
