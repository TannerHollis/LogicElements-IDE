#pragma once

#include <QtCore/QObject>

class NodeGraph;
class NodeGraphicsView;
class LogicElementsStudio;
class QTabWidget;
class ProjectModel;

/**
 * @brief Helper utility to instantiate and configure a NodeGraphicsScene and NodeGraphicsView
 * for a NodeGraph, populating nodes and connections, and binding standard UI/scene signals.
 */
class SceneGraphBinder
{
public:
    static NodeGraphicsView* createViewForGraph(NodeGraph* graph, LogicElementsStudio* ui);
    static void syncProjectModelFromScenes(QTabWidget* tabWidget, ProjectModel* projectModel);
};
