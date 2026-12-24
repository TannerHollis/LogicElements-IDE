#pragma once

class NodeGraph;
class NodeGraphicsScene;
class ProjectModel;
class QTabWidget;

/**
 * @brief Keeps a NodeGraphicsScene and the NodeGraph that it draws the same.
 */
class SceneGraphBinder
{
public:
    /** Puts the elements and wires of the graph on the scene */
    static void populate(NodeGraphicsScene* scene, NodeGraph* graph);
    /** From now on the graph gets what is wired, pasted or removed on the scene */
    static void follow(NodeGraphicsScene* scene, NodeGraph* graph);
    /** Gives the project the sheets that the tabs show, and nothing else */
    static void syncProjectModelFromScenes(QTabWidget* tabWidget, ProjectModel* projectModel);
};
