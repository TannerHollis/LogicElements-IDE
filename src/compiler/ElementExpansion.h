#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QList>
#include <QtCore/QString>

class NodeBase;
class NodeConnection;

/**
 * Writes elements that the compiler doesn't have with the ones that it has.
 *
 * Scale, the FIR filter, and counters with a wired PV, Reset, or Load pin become HDL blocks with the
 * same name and outputs. The limits of a clamp become constants on its unwired pins.
 */
void expandElements(QJsonArray& elements, QJsonArray& nets);

/** Says which elements or wires on the sheets can't work on any board yet. Empty if there are none. */
QString unsupportedElements(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections);
