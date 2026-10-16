#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/controllers/ModuleWorkspaceController.h"
#include "src/controllers/SheetController.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/elements/LogicNodes.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/nodes/NodeConnection.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QApplication>

void LogicElementsUI::createModuleInstance(ModuleDefinition* module, const QPointF& position)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->createModuleInstance(module, position);
    }
}

void LogicElementsUI::setupModuleNodeConnections(ModuleNode* mod)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->setupModuleNodeConnections(mod);
    }
}

void LogicElementsUI::openModuleDefinitionDialog(ModuleNode* node)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->openModuleDefinitionDialog(node);
    }
}

void LogicElementsUI::openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->openModuleDefinitionDialogForDef(def, initialTab);
    }
}

void LogicElementsUI::onModuleMakeUnique(ModuleNode* node)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->onModuleMakeUnique(node);
    }
}

void LogicElementsUI::deleteProjectModule(ModuleDefinition* modDef)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->deleteProjectModule(modDef);
    }
}

void LogicElementsUI::saveModuleToMyModules(ModuleDefinition* modDef)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->saveModuleToMyModules(modDef);
    }
}

void LogicElementsUI::deleteMyModule(ModuleDefinition* modDef)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->deleteMyModule(modDef);
    }
}

void LogicElementsUI::openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance)
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->openModuleEditor(module, originInstance);
    }
}

void LogicElementsUI::closeModuleTab(int index) { if (m_sheetController) m_sheetController->closeModuleTab(index); }
void LogicElementsUI::renameTab(int index) { if (m_sheetController) m_sheetController->renameTab(index); }
void LogicElementsUI::closeOtherTabs(int keepIndex) { if (m_sheetController) m_sheetController->closeOtherTabs(keepIndex); }
void LogicElementsUI::closeTabsToRight(int fromIndex) { if (m_sheetController) m_sheetController->closeTabsToRight(fromIndex); }
void LogicElementsUI::updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module) { if (m_sheetController) m_sheetController->updateModuleEditorOverlay(tabContainer, module); }
void LogicElementsUI::updateAllModuleEditorOverlays() { if (m_sheetController) m_sheetController->updateAllModuleEditorOverlays(); }
void LogicElementsUI::exitModuleEditMode() { if (m_sheetController) m_sheetController->exitModuleEditMode(); }

void LogicElementsUI::onTabBarContextMenu(const QPoint& pos)
{
    if (m_sheetController) {
        m_sheetController->showTabBarContextMenu(
            pos,
            [this]() { createNewGraph(); },
            [this](int idx) { duplicateTab(idx); }
        );
    }
}

void LogicElementsUI::duplicateTab(int index)
{
    if (!m_tabWidget || !m_projectModel) return;
    if (index < 0 || index >= m_tabWidget->count()) return;

    QWidget* widget = m_tabWidget->widget(index);
    bool isModuleTab = widget && widget->property("isModuleTab").toBool();

    if (isModuleTab) {
        quintptr defPtr = widget->property("moduleDef").value<quintptr>();
        ModuleDefinition* origDef = reinterpret_cast<ModuleDefinition*>(defPtr);
        if (origDef) {
            QString newName = origDef->moduleName() + " (Copy)";
            ModuleDefinition* copyDef = origDef->clone(newName);
            m_projectModel->addModule(copyDef);
            openModuleEditor(copyDef);
            m_consolePanel->logInfo(QString("Duplicated module '%1' as '%2'").arg(origDef->moduleName(), newName));
        }
    } else {
        quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
        NodeGraph* srcGraph = ptr ? reinterpret_cast<NodeGraph*>(ptr) : 
            (index < m_projectModel->graphs().size() ? m_projectModel->graphs()[index] : nullptr);
        if (!srcGraph) return;

        QString newName = srcGraph->name() + " (Copy)";
        NodeGraph* dupGraph = new NodeGraph(newName, m_projectModel);

        if (m_serializer) {
            QJsonObject json = m_serializer->serializeGraph(srcGraph);
            m_serializer->deserializeGraph(dupGraph, json);
        }

        m_projectModel->addGraph(dupGraph);
        m_projectModel->setCurrentGraph(dupGraph);

        NodeGraphicsScene* scene = new NodeGraphicsScene(this);
        scene->setProjectModel(m_projectModel);
        scene->setGridVisible(m_toggleGridAction->isChecked());
        scene->setSnapToGrid(m_toggleSnapAction->isChecked());
        scene->setOverlayMode(m_currentOverlayMode);
        connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
        NodeGraphicsView* view = new NodeGraphicsView(scene, this);
        setupViewSignals(view);

        view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(dupGraph)));

        for (NodeBase* n : dupGraph->nodes()) {
            scene->addNode(n);
            if (auto* mod = qobject_cast<ModuleNode*>(n)) {
                setupModuleNodeConnections(mod);
            }
        }
        for (NodeConnection* c : dupGraph->connections()) {
            scene->addConnection(c);
            c->updatePath();
        }

        connect(scene, &NodeGraphicsScene::nodeRequested, this, [this](const QString& nodeType, const QPointF& pos) {
            createNodeAtPosition(nodeType, pos);
        });
        connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
            m_propertiesPanel->setNode(node);
            if (m_rightTabWidget) m_rightTabWidget->setCurrentWidget(m_propertiesPanel);
        });
        connect(scene, &NodeGraphicsScene::nodeDeselected, m_propertiesPanel, &PropertiesPanel::clearNode);
        connect(scene, &NodeGraphicsScene::nodeDoubleClicked, this, [this](NodeBase* node) {
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                openModuleEditor(mod->definition(), mod);
            }
        });
        connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, dupGraph](NodeBase* node) {
            if (dupGraph) {
                dupGraph->removeNode(node);
            }
            syncCircuitUsage();
        });
        connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
        connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, dupGraph](const QList<NodeBase*>& pasted) {
            for (NodeBase* node : pasted) {
                if (dupGraph) {
                    dupGraph->addNode(node);
                }
                if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                    setupModuleNodeConnections(mod);
                }
            }
            syncCircuitUsage();
        });

        int tabIndex = m_tabWidget->addTab(view, newName);
        m_tabWidget->setCurrentIndex(tabIndex);
        updateAddTabButtonPosition();

        m_currentView = view;
        m_currentScene = scene;
        m_nodePalettePanel->setScene(scene);

        m_consolePanel->logInfo(QString("Duplicated circuit page '%1' as '%2'").arg(srcGraph->name(), newName));
        syncCircuitUsage();
    }
}

RegionNode* LogicElementsUI::createRegionFromSelection(const QPointF& fallbackPos, const QString& subtitleOverride)
{
    if (!m_currentScene || !m_projectModel) return nullptr;
    if (m_currentOverlayMode != OverlayMode::Normal) return nullptr;

    QString subtitle = subtitleOverride.trimmed();
    if (subtitle.isEmpty()) {
        bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
        if (isTestRun) {
            subtitle = "Region";
        } else {
            bool ok = false;
            QString prompted = QInputDialog::getText(
                this,
                "Create Circuit Region",
                "Enter region subtitle (displayed in top-left corner):",
                QLineEdit::Normal,
                "Region",
                &ok
            );
            if (!ok) return nullptr;
            subtitle = prompted.trimmed().isEmpty() ? QString("Region") : prompted.trimmed();
        }
    }

    QList<NodeBase*> selected = m_currentScene->selectedNodes();
    QList<NodeBase*> targetNodes;
    for (NodeBase* n : selected) {
        if (n && !qobject_cast<RegionNode*>(n)) {
            targetNodes.append(n);
        }
    }

    QPointF regionPos = fallbackPos;
    qreal regionW = 320.0;
    qreal regionH = 200.0;

    if (!targetNodes.isEmpty()) {
        QRectF bbox;
        for (int i = 0; i < targetNodes.size(); ++i) {
            QRectF r = targetNodes[i]->sceneBoundingRect();
            bbox = (i == 0) ? r : bbox.united(r);
        }
        bbox.adjust(-28.0, -44.0, 28.0, 28.0);
        regionPos = bbox.topLeft();
        regionW = qMax(180.0, bbox.width());
        regionH = qMax(120.0, bbox.height());
    } else if (m_currentScene->snapToGrid()) {
        regionPos = m_currentScene->snapToGrid(regionPos);
    }

    recordUndoPreState();
    auto* region = new RegionNode();
    region->setSubtitle(subtitle);
    region->setPos(regionPos);
    region->setRegionSize(regionW, regionH);

    m_currentScene->addNode(region);

    NodeGraph* activeGraph = nullptr;
    if (m_currentScene->isInModuleEditMode() && m_currentScene->getEditingModule()) {
        activeGraph = m_currentScene->getEditingModule()->graph();
    } else {
        activeGraph = m_projectModel->currentGraph();
    }
    if (activeGraph) {
        activeGraph->addNode(region);
    }

    m_currentScene->clearSelection();
    region->setSelected(true);
    if (m_propertiesPanel) {
        m_propertiesPanel->setNode(region);
    }

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Created circuit region '%1'").arg(subtitle));
    }
    commitUndoPostState("Create Region");
    return region;
}

void LogicElementsUI::createModuleFromSelection()
{
    if (m_moduleWorkspaceController) {
        m_moduleWorkspaceController->createModuleFromSelection();
    }
}
