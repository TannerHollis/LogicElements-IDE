#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QString>

class NodeBase;
class NodeConnection;

/**
 * Writes elements that the compiler doesn't have with the ones that it has.
 *
 * The description of an element names its expansion, in ElementSpec::expand. Most become HDL blocks with the same
 * name and outputs; others get constants on unwired pins. An inverted output becomes a NOT gate after it.
 */
void expandElements(QJsonArray& elements, QJsonArray& nets);

/** An element in the JSON for the compiler, while its expansion writes it with elements the compiler has */
struct ExpandedElement
{
    QJsonObject& json;            ///< The element. Its expansion changes it, or puts another in its place
    const QSet<QString>& wired;   ///< Its inputs that have a wire
    QJsonArray& elements;
    QJsonArray& nets;

    /** Wires a constant to one of its inputs */
    void addConstant(const QString& port, double value);
};

// The expansions, for the descriptions of the elements
void expandScale(ExpandedElement& e);       ///< SCALE, with an empty range giving the lower end
void expandFirFilter(ExpandedElement& e);   ///< FIR_FILTER, from its coefficients or as a moving average
void expandCounter(ExpandedElement& e);     ///< A counter with a wired PV, or a CTUD with a wired Reset or Load
void expandClamp(ExpandedElement& e);       ///< Constants on the unwired limits
void expandAlpha(ExpandedElement& e);       ///< A constant on an unwired alpha, which the compiler would take as 0
void expandComparator(ExpandedElement& e);  ///< A comparator with hysteresis

/** Whether the program carries safe values for outputs. Older firmware ignores them. */
bool hasSafeOutputs(const QByteArray& program);

/** Says which elements or wires on the sheets can't work on any board yet. Empty if there are none. */
QString unsupportedElements(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections);
