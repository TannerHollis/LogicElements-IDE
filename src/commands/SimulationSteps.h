#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QPair>
#include <QtCore/QString>

/** What an input gets: on or off, a number, or a wave */
struct InputValue
{
    bool isBoolean = false, isWave = false;
    double level = 0; ///< The value. Of a wave: what it swings around
    double peak = 0, hz = 60, degrees = 0;

    double at(double seconds) const;
};

/** Something that happens to the inputs in a simulation: at a time, or each time a signal turns on or off */
struct SimulationStep
{
    double atMs = 0;
    QString when;          ///< The signal it waits for. Empty: it has a time
    bool is = true;        ///< What the signal has to turn to
    double afterMs = 0;    ///< From then on
    QList<QPair<QString, InputValue>> set;
};

namespace SimulationSteps {

/** Throws a CommandError that says which step is wrong */
QList<SimulationStep> read(const QJsonArray& steps);
/** What a step looks like, as a JSON Schema */
QJsonObject schema();
/** For the help of the command line */
QString help();

} // namespace SimulationSteps
