#pragma once

#include <QtCore/QObject>

class NodeGraph;
class NodeGraphicsView;
class LogicElementsIDE;
class QTabWidget;
class ProjectModel;

/**
 * @brief Helper utility to instantiate and configure a NodeGraphicsScene and NodeGraphicsView
 * for a NodeGraph, populating nodes and connections, and binding standard UI/scene signals.
 */
class SceneGraphBinder
{
public:
    static NodeGraphicsView* createViewForGraph(NodeGraph* graph, LogicElementsIDE* ui);
    static void syncProjectModelFromScenes(QTabWidget* tabWidget, ProjectModel* projectModel);
};
