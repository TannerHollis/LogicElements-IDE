#include "stdafx.h"
#include "SceneGraphBinder.h"
#include "NodeGraphicsScene.h"
#include "NodeGraphicsView.h"
#include "ConnectionManager.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../modules/ModuleNode.h"
#include "../panels/PropertiesPanel.h"
#include "../../LogicElementsIDE.h"
#include "../controllers/DockLayoutManager.h"
#include "../controllers/ToolBarManager.h"
#include <QtGui/QAction>
#include <QtWidgets/QTabWidget>

NodeGraphicsView* SceneGraphBinder::createViewForGraph(NodeGraph* graph, LogicElementsIDE* ui)
{
    if (!graph || !ui) return nullptr;

    NodeGraphicsScene* scene = new NodeGraphicsScene(ui);
    scene->setProjectModel(ui->m_projectModel);
    if (ui->actions().showGrid) {
        scene->setGridVisible(ui->actions().showGrid->isChecked());
    }
    if (ui->actions().snapToGrid) {
        scene->setSnapToGrid(ui->actions().snapToGrid->isChecked());
    }
    scene->setOverlayMode(ui->m_currentOverlayMode);

    QObject::connect(scene, &NodeGraphicsScene::navigateToNodeRequested, ui, &LogicElementsIDE::navigateToNode);

    NodeGraphicsView* view = new NodeGraphicsView(scene, ui);
    ui->setupViewSignals(view);

    for (NodeBase* n : graph->nodes()) {
        scene->addNode(n);
        if (auto* mod = qobject_cast<ModuleNode*>(n)) {
            ui->setupModuleNodeConnections(mod);
        }
    }
    for (NodeConnection* c : graph->connections()) {
        scene->addConnection(c);
        c->updatePath();
    }

    ui->watchCircuit(graph);
    QObject::connect(scene, &NodeGraphicsScene::nodeRequested, ui, [ui](const QString& nodeType, const QPointF& position) {
        ui->createNodeAtPosition(nodeType, position);
    });
    QObject::connect(scene, &NodeGraphicsScene::nodeSelected, ui, [ui](NodeBase* node) {
        if (ui->panels().properties) {
            ui->panels().properties->setNode(node);
        }
        if (ui->dockLayoutManager()->rightTabWidget() && ui->panels().properties) {
            ui->dockLayoutManager()->rightTabWidget()->setCurrentWidget(ui->panels().properties);
        }
    });
    if (ui->panels().properties) {
        QObject::connect(scene, &NodeGraphicsScene::nodeDeselected, ui->panels().properties, &PropertiesPanel::clearNode);
    }
    QObject::connect(scene, &NodeGraphicsScene::nodeDoubleClicked, ui, [ui](NodeBase* node) {
        if (auto* mod = qobject_cast<ModuleNode*>(node)) {
            ui->openModuleEditor(mod->definition(), mod);
        }
    });
    QObject::connect(scene, &NodeGraphicsScene::nodeRemoved, ui, [ui, graph](NodeBase* node) {
        if (graph) {
            graph->removeNode(node);
        }
        ui->syncCircuitUsage();
    });
    QObject::connect(scene, &NodeGraphicsScene::connectionCreated, ui, [graph](NodeConnection* connection) {
        if (graph) {
            graph->addConnection(connection);
        }
    });
    QObject::connect(scene, &NodeGraphicsScene::connectionRemoved, ui, [graph](NodeConnection* connection) {
        if (graph) {
            graph->removeConnection(connection);
        }
    });
    QObject::connect(scene, &NodeGraphicsScene::createModuleRequested, ui, &LogicElementsIDE::createModuleFromSelection);
    QObject::connect(scene, &NodeGraphicsScene::nodesPasted, ui, [ui, graph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (graph) {
                graph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                ui->setupModuleNodeConnections(mod);
            }
        }
        ui->syncCircuitUsage();
    });
    QObject::connect(scene, &NodeGraphicsScene::beforeStateModified, ui, &LogicElementsIDE::recordUndoPreState);
    QObject::connect(scene, &NodeGraphicsScene::stateModified, ui, &LogicElementsIDE::commitUndoPostState);

    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(graph)));
    return view;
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
