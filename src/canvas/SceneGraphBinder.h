#pragma once

#include <QtCore/QObject>

class NodeGraph;
class NodeGraphicsView;
class LogicElementsUI;

/**
 * @brief Helper utility to instantiate and configure a NodeGraphicsScene and NodeGraphicsView
 * for a NodeGraph, populating nodes and connections, and binding standard UI/scene signals.
 */
class SceneGraphBinder
{
public:
    static NodeGraphicsView* createViewForGraph(NodeGraph* graph, LogicElementsUI* ui);
};
