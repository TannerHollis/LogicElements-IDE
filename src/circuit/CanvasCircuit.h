#pragma once

#include "Circuit.h"

class NodeBase;
class NodeConnection;
class ProjectModel;

/**
 * The circuit that these nodes and connections of the canvas draw.
 *
 * An element that only a wire reaches comes along, after the others. A wire without both of its ends doesn't.
 * The variables are those of the nodes, so all of them come from one project.
 */
Circuit circuitOf(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections);

/**
 * The circuits of the modules that these nodes use, and of those inside them, each once.
 *
 * A module on a sheet that doesn't have its definition yet gets it from the project, if there is one. One that isn't
 * there either is left out.
 */
ModuleCircuits moduleCircuitsOf(const QList<NodeBase*>& nodes, const ProjectModel* project);
