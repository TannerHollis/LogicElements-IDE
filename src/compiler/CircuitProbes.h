#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

struct Circuit;

/** An output of an element whose value a simulation reads */
struct CircuitProbe
{
    QStringList path; ///< As CircuitElement::path
    QString pin;

    /** What finds the value in the program, for the probe at this place in the list */
    static QString nameOf(qsizetype place) { return QString("~%1").arg(place); }
};

/**
 * Gives each of these outputs a name in the program. Only registers have a place that stays, so the output of anything
 * else gets one more register. The circuit does the same as before. Its modules have to be expanded already.
 */
void addProbes(Circuit& circuit, const QList<CircuitProbe>& probes);
