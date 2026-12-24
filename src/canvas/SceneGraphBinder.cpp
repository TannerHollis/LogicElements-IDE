#include "stdafx.h"
#include "SceneGraphBinder.h"
#include "ConnectionManager.h"
#include "NodeGraphicsScene.h"
#include "NodeGraphicsView.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include <QtCore/QSet>
#include <QtWidgets/QTabWidget>

void SceneGraphBinder::populate(NodeGraphicsScene* scene, NodeGraph* graph)
{
    for (NodeBase* node : graph->nodes()) scene->addNode(node);
    for (NodeConnection* connection : graph->connections()) {
        scene->addConnection(connection);
        connection->updatePath();
    }
}

void SceneGraphBinder::follow(NodeGraphicsScene* scene, NodeGraph* graph)
{
    QObject::connect(scene, &NodeGraphicsScene::nodeRemoved, graph, [graph](NodeBase* node) { graph->removeNode(node); });
    QObject::connect(scene, &NodeGraphicsScene::connectionCreated, graph, [graph](NodeConnection* connection) { graph->addConnection(connection); });
    QObject::connect(scene, &NodeGraphicsScene::connectionRemoved, graph, [graph](NodeConnection* connection) { graph->removeConnection(connection); });
    QObject::connect(scene, &NodeGraphicsScene::nodesPasted, graph, [graph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) graph->addNode(node);
    });
}

void SceneGraphBinder::syncProjectModelFromScenes(QTabWidget* tabWidget, ProjectModel* projectModel)
{
    if (!projectModel || !tabWidget) return;

    QStringList openTabNames;
    for (int i = 0; i < tabWidget->count(); ++i) {
        QString sheetName = tabWidget->tabText(i);
        openTabNames.append(sheetName);

        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(tabWidget->widget(i));
        if (!view || !view->scene()) continue;
        NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(view->scene());
        if (!scene) continue;

        NodeGraph* graph = projectModel->getGraph(sheetName);
        if (!graph) {
            graph = new NodeGraph(sheetName, projectModel);
            projectModel->addGraph(graph);
        }

        // Collect all nodes and connections from this scene efficiently
        QList<NodeBase*> sceneNodes;
        QSet<NodeBase*> nodeSet;
        QList<NodeConnection*> sceneConns;
        QSet<NodeConnection*> connSet;

        if (scene->connectionManager()) {
            sceneConns = scene->connectionManager()->getConnections();
            for (NodeConnection* c : sceneConns) {
                connSet.insert(c);
            }
        }

        const auto sceneItems = scene->items();
        sceneNodes.reserve(sceneItems.size());
        for (QGraphicsItem* item : sceneItems) {
            if (auto* n = dynamic_cast<NodeBase*>(item)) {
                if (!nodeSet.contains(n)) {
                    nodeSet.insert(n);
                    sceneNodes.append(n);
                }
            } else if (auto* c = dynamic_cast<NodeConnection*>(item)) {
                if (!connSet.contains(c)) {
                    connSet.insert(c);
                    sceneConns.append(c);
                }
            }
        }

        graph->setNodes(sceneNodes);
        graph->setConnections(sceneConns);
    }

    // Remove any graphs from project model that no longer correspond to an open tab
    for (NodeGraph* g : projectModel->graphs()) {
        if (!openTabNames.contains(g->name())) {
            projectModel->removeGraph(g);
        }
    }
}
