#pragma once

#include "Circuit.h"

class NodeBase;
class NodeConnection;

/**
 * The circuit that these nodes and connections of the canvas draw.
 *
 * An element that only a wire reaches comes along, after the others. A wire without both of its ends doesn't.
 */
Circuit circuitOf(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections);
