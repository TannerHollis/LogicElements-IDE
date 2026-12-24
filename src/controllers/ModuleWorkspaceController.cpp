#include "stdafx.h"
#include "ModuleWorkspaceController.h"
#include "../../LogicElementsIDE.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/SubcircuitExtractor.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleCreationDialog.h"
#include "../modules/ModuleEditorWindow.h"
#include "../modules/ModuleEditChoiceDialog.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../elements/PortNodes.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/ProjectTreePanel.h"
#include "../panels/ModulePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../serialization/JsonSerializer.h"
#include "../Common.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QApplication>
#include <QtCore/QRegularExpression>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDir>
#include <QtCore/QFile>

ModuleWorkspaceController::ModuleWorkspaceController(LogicElementsIDE* ui, QObject* parent)
    : QObject(parent ? parent : ui)
    , m_ui(ui)
{
}

void ModuleWorkspaceController::createModuleInstance(ModuleDefinition* module, const QPointF& position)
{
    if (!module || !m_ui || !m_ui->m_currentScene) return;

    ModuleNode* node = new ModuleNode(module);
    node->setPos(position);

    setupModuleNodeConnections(node);

    m_ui->m_currentScene->addNode(node);

    if (m_ui->m_projectModel && m_ui->m_projectModel->currentGraph()) {
        m_ui->m_projectModel->currentGraph()->addNode(node);
    }

    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->logInfo(QString("Placed module instance: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    }
    m_ui->syncCircuitUsage();
}

void ModuleWorkspaceController::setupModuleNodeConnections(ModuleNode* mod)
{
    if (!mod || !m_ui) return;
    mod->disconnect(m_ui);
    connect(mod, &ModuleNode::moduleEditRequested, m_ui, [this](ModuleDefinition* d) { openModuleEditor(d); });
    connect(mod, &ModuleNode::instanceEditRequested, m_ui, [this](ModuleNode* inst) { openModuleEditor(inst->definition(), inst); });
    connect(mod, &ModuleNode::moduleEditorDialogRequested, m_ui, [this](ModuleNode* n) { openModuleDefinitionDialog(n); });
    connect(mod, &ModuleNode::makeUniqueRequested, m_ui, [this](ModuleNode* n) { onModuleMakeUnique(n); });
}

void ModuleWorkspaceController::openModuleDefinitionDialog(ModuleNode* node)
{
    if (!node || !node->definition() || !m_ui) return;
    openModuleDefinitionDialogForDef(node->definition());
    if (m_ui->m_propertiesPanel && m_ui->m_propertiesPanel->currentNode() == node) {
        m_ui->m_propertiesPanel->setNode(node);
    }
}

void ModuleWorkspaceController::openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab)
{
    if (!def || !m_ui) return;
    ModuleDefinitionDialog dlg(def, m_ui);
    if (initialTab > 0) {
        dlg.setCurrentTab(initialTab);
    }
    if (dlg.exec() == QDialog::Accepted) {
        if (m_ui->m_projectModel) m_ui->m_projectModel->setModified(true);
        if (m_ui->m_consolePanel) {
            m_ui->m_consolePanel->logInfo(QString("Updated module definition: %1 (%2)").arg(def->moduleName(), def->moduleId()));
        }
        if (m_ui->m_tabWidget) {
            for (int i = 0; i < m_ui->m_tabWidget->count(); ++i) {
                QWidget* w = m_ui->m_tabWidget->widget(i);
                if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == def->moduleId()) {
                    m_ui->m_tabWidget->setTabText(i, def->moduleName());
                    w->setProperty("moduleName", def->moduleName());
                    m_ui->updateModuleEditorOverlay(w, def);
                    break;
                }
            }
        }
        m_ui->syncCircuitUsage();
        if (m_ui->m_currentScene) m_ui->m_currentScene->update();
        if (m_ui->m_variablePanel) m_ui->m_variablePanel->refreshVariables();
    }
}

void ModuleWorkspaceController::onModuleMakeUnique(ModuleNode* node)
{
    if (!node || !m_ui) return;
    node->setMakeUniqueHandled(true);
    if (!node->definition() || !m_ui->m_projectModel) return;
    ModuleDefinition* origDef = node->definition();
    QString baseName = origDef->moduleName() + " (Copy)";
    QString defaultName = baseName;
    int copyIdx = 2;
    while (m_ui->m_projectModel->getModuleByName(defaultName)) {
        defaultName = QString("%1 %2").arg(baseName).arg(copyIdx++);
    }

    QString newName = defaultName;
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (!isTestRun) {
        bool ok = false;
        QString prompted = QInputDialog::getText(
            m_ui,
            "Make Module Unique",
            "Enter a name for the new unique module definition:",
            QLineEdit::Normal,
            defaultName,
            &ok
        );
        if (!ok || prompted.trimmed().isEmpty()) {
            return;
        }
        newName = prompted.trimmed();
        if (m_ui->m_projectModel->getModuleByName(newName) || m_ui->m_projectModel->getModule(newName)) {
            QMessageBox::warning(m_ui, "Make Module Unique",
                QString("A module named '%1' already exists in the project. Please choose a unique name.").arg(newName));
            return;
        }
    }

    m_ui->recordUndoPreState();
    ModuleDefinition* forkedDef = origDef->clone(newName);
    m_ui->m_projectModel->addModule(forkedDef);
    node->setDefinition(forkedDef);
    node->setReferencedModuleId(forkedDef->moduleId());
    if (m_ui->m_modulePanel) m_ui->m_modulePanel->refreshModules();
    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->logInfo(QString("Made module instance unique: created '%1' (%2)").arg(forkedDef->moduleName(), forkedDef->moduleId()));
    }
    m_ui->syncCircuitUsage();
    if (m_ui->m_propertiesPanel && m_ui->m_propertiesPanel->currentNode() == node) {
        m_ui->m_propertiesPanel->setNode(node);
    }
    if (m_ui->m_currentScene) m_ui->m_currentScene->update();
    m_ui->commitUndoPostState("Make Module Unique");
}

void ModuleWorkspaceController::deleteProjectModule(ModuleDefinition* modDef)
{
    if (!modDef || !m_ui || !m_ui->m_projectModel) return;

    QString modId = modDef->moduleId();
    QString modName = modDef->moduleName();

    // 1. Count all instances used across all circuit sheets and other module graphs
    QList<QPair<NodeGraph*, ModuleNode*>> instances;
    for (NodeGraph* g : m_ui->m_projectModel->graphs()) {
        if (!g) continue;
        for (NodeBase* nb : g->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == modId || mn->definition() == modDef) {
                    instances.append(qMakePair(g, mn));
                }
            }
        }
    }
    for (ModuleDefinition* otherMod : m_ui->m_projectModel->modules()) {
        if (!otherMod || otherMod == modDef || !otherMod->graph()) continue;
        for (NodeBase* nb : otherMod->graph()->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == modId || mn->definition() == modDef) {
                    instances.append(qMakePair(otherMod->graph(), mn));
                }
            }
        }
    }

    int instanceCount = instances.size();

    // 2. Display warning if instances are being used
    if (instanceCount > 0) {
        QMessageBox::StandardButton reply = QMessageBox::warning(
            m_ui,
            "Delete Module",
            QString("Module '%1' is currently used by %2 instance(s) in the project.\n\n"
                    "Deleting this module will destroy all %2 instance(s) and their connections.\n\n"
                    "Are you sure you want to proceed?")
                .arg(modName)
                .arg(instanceCount),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel
        );
        if (reply != QMessageBox::Yes) return;
    } else {
        QMessageBox::StandardButton reply = QMessageBox::question(
            m_ui,
            "Delete Module",
            QString("Are you sure you want to delete module '%1' from the project?")
                .arg(modName),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel
        );
        if (reply != QMessageBox::Yes) return;
    }

    // 3. Destroy all instances and their connections across scenes and graphs
    for (const auto& pair : instances) {
        NodeGraph* graph = pair.first;
        ModuleNode* mn = pair.second;
        if (!mn) continue;

        if (mn->scene()) {
            if (auto* ns = qobject_cast<NodeGraphicsScene*>(mn->scene())) {
                ns->removeNode(mn);
            }
        }
        if (graph) {
            graph->removeNode(mn);
        }
        delete mn;
    }

    // 4. Close any open module editor tab for this module
    if (m_ui->m_tabWidget) {
        for (int i = m_ui->m_tabWidget->count() - 1; i >= 0; --i) {
            QWidget* w = m_ui->m_tabWidget->widget(i);
            if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
                m_ui->closeModuleTab(i);
            }
        }
    }

    // 5. Remove module definition from project model
    m_ui->m_projectModel->removeModule(modId);
    delete modDef;

    // 6. Refresh UI
    if (m_ui->m_nodePalettePanel) m_ui->m_nodePalettePanel->populateNodeTree();
    if (m_ui->m_projectTreePanel) m_ui->m_projectTreePanel->refreshTree();
    if (m_ui->m_modulePanel) m_ui->m_modulePanel->refreshModules();
    m_ui->syncCircuitUsage();

    QString msg = QString("Deleted module '%1' and destroyed %2 instance(s).").arg(modName).arg(instanceCount);
    if (m_ui->m_consolePanel) m_ui->m_consolePanel->logInfo(msg);
    if (m_ui->statusBar()) m_ui->statusBar()->showMessage(msg, 4000);
}

// Note: saveModuleToMyModules and deleteMyModule are implemented in ModuleWorkspaceController_Library.cpp.

void ModuleWorkspaceController::openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance)
{
    if (!module || !m_ui) return;

    // Check if an editor tab for this module is already open
    if (m_ui->m_tabWidget) {
        for (int i = 0; i < m_ui->m_tabWidget->count(); ++i) {
            QWidget* w = m_ui->m_tabWidget->widget(i);
            if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == module->moduleId()) {
                m_ui->m_tabWidget->setCurrentIndex(i);
                return;
            }
        }
    }

    const bool modified = m_ui->m_projectModel && m_ui->m_projectModel->isModified();

    // Ensure module has a valid NodeGraph
    NodeGraph* modGraph = module->graph();
    if (!modGraph) {
        modGraph = new NodeGraph(module->moduleName(), module);
        if (!module->internalGraph().isEmpty() && m_ui->m_serializer) {
            m_ui->m_serializer->deserializeGraph(modGraph, module->internalGraph());
        }
        module->setGraph(modGraph);
    }

    // Create container tab widget
    QWidget* tabContainer = new QWidget(m_ui);
    tabContainer->setProperty("isModuleTab", true);
    tabContainer->setProperty("moduleId", module->moduleId());
    tabContainer->setProperty("moduleName", module->moduleName());
    tabContainer->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));

    QVBoxLayout* tabLayout = new QVBoxLayout(tabContainer);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);

    // Canvas view and scene (scene moduleEditMode draws distinct module workspace background)
    NodeGraphicsScene* scene = new NodeGraphicsScene(tabContainer);
    scene->setProjectModel(m_ui->m_projectModel);
    if (m_ui->m_toggleGridAction) scene->setGridVisible(m_ui->m_toggleGridAction->isChecked());
    if (m_ui->m_toggleSnapAction) scene->setSnapToGrid(m_ui->m_toggleSnapAction->isChecked());
    scene->setOverlayMode(m_ui->m_currentOverlayMode);
    scene->setModuleEditMode(true, module);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, m_ui, &LogicElementsIDE::navigateToNode);
    connect(scene, &NodeGraphicsScene::editModulePropertiesRequested, m_ui, [this](ModuleDefinition* def) {
        openModuleDefinitionDialogForDef(def, 1);
    });
    NodeGraphicsView* view = new NodeGraphicsView(scene, tabContainer);
    m_ui->setupViewSignals(view);
    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));
    tabLayout->addWidget(view);

    // Populate scene from modGraph
    for (NodeBase* n : modGraph->nodes()) {
        scene->addNode(n);
        if (auto* mNode = qobject_cast<ModuleNode*>(n)) {
            setupModuleNodeConnections(mNode);
        }
        if (auto* pinIn = qobject_cast<PortInputNode*>(n)) {
            connect(pinIn, &PortInputNode::portChanged, m_ui, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        } else if (auto* pinOut = qobject_cast<PortOutputNode*>(n)) {
            connect(pinOut, &PortOutputNode::portChanged, m_ui, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        }
    }
    for (NodeConnection* c : modGraph->connections()) {
        scene->addConnection(c);
        c->updatePath();
    }

    // Connect scene signals
    connect(scene, &NodeGraphicsScene::nodeRequested, m_ui, [this, scene, modGraph](const QString& nodeType, const QPointF& position) {
        if (!m_ui) return;
        m_ui->recordUndoPreState();
        NodeBase* newNode = NodeFactory::instance()->createNodeWithDefaults(nodeType, m_ui->m_boardPanel ? m_ui->m_boardPanel->currentProfile() : BoardProfile(), m_ui->m_projectModel);
        if (newNode) {
            newNode->setPos(position);
            scene->addNode(newNode);
            modGraph->addNode(newNode);
            if (auto* mNode = qobject_cast<ModuleNode*>(newNode)) {
                setupModuleNodeConnections(mNode);
            }
            if (auto* pinIn = qobject_cast<PortInputNode*>(newNode)) {
                connect(pinIn, &PortInputNode::portChanged, m_ui, [newNode, scene]() {
                    scene->update();
                });
            } else if (auto* pinOut = qobject_cast<PortOutputNode*>(newNode)) {
                connect(pinOut, &PortOutputNode::portChanged, m_ui, [newNode, scene]() {
                    scene->update();
                });
            }
            m_ui->syncCircuitUsage();
            m_ui->commitUndoPostState(QString("Add %1").arg(nodeType));
        }
    });

    connect(scene, &NodeGraphicsScene::nodeSelected, m_ui, [this](NodeBase* node) {
        if (m_ui && m_ui->m_propertiesPanel) {
            m_ui->m_propertiesPanel->setNode(node);
            if (m_ui->m_rightTabWidget) m_ui->m_rightTabWidget->setCurrentWidget(m_ui->m_propertiesPanel);
        }
    });
    if (m_ui->m_propertiesPanel) {
        connect(scene, &NodeGraphicsScene::nodeDeselected, m_ui->m_propertiesPanel, &PropertiesPanel::clearNode);
    }
    connect(scene, &NodeGraphicsScene::nodeDoubleClicked, m_ui, [this](NodeBase* node) {
        if (auto* mod = qobject_cast<ModuleNode*>(node)) {
            openModuleEditor(mod->definition(), mod);
        }
    });
    connect(scene, &NodeGraphicsScene::nodeRemoved, m_ui, [this, modGraph](NodeBase* node) {
        if (modGraph) {
            modGraph->removeNode(node);
        }
        if (m_ui) m_ui->syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::connectionCreated, m_ui, [modGraph](NodeConnection* connection) {
        if (modGraph) {
            modGraph->addConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::connectionRemoved, m_ui, [modGraph](NodeConnection* connection) {
        if (modGraph) {
            modGraph->removeConnection(connection);
        }
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, m_ui, [this]() {
        createModuleFromSelection();
    });
    connect(scene, &NodeGraphicsScene::nodesPasted, m_ui, [this, modGraph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (modGraph) {
                modGraph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                setupModuleNodeConnections(mod);
            }
        }
        if (m_ui) m_ui->syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::beforeStateModified, m_ui, &LogicElementsIDE::recordUndoPreState);
    connect(scene, &NodeGraphicsScene::stateModified, m_ui, &LogicElementsIDE::commitUndoPostState);

    m_ui->watchCircuit(modGraph);

    // Add tab to main tab widget
    int newTabIndex = m_ui->m_tabWidget->addTab(tabContainer, module->moduleName());
    m_ui->m_tabWidget->setCurrentIndex(newTabIndex);
    if (m_ui->m_projectModel) m_ui->m_projectModel->setModified(modified); // making its graph counts as a change, opening it doesn't

    // Build the editor banner overlay
    m_ui->updateModuleEditorOverlay(tabContainer, module);
    m_ui->updateAddTabButtonPosition();

    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->logInfo(QString("Opened module editor for: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    }
}

void ModuleWorkspaceController::createModuleFromSelection()
{
    if (!m_ui || !m_ui->m_currentScene || !m_ui->m_projectModel) return;

    QList<NodeBase*> selected = m_ui->m_currentScene->selectedNodes();
    if (selected.isEmpty()) {
        QMessageBox::information(m_ui, "Create Module", "Please select one or more nodes to convert into a module.");
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(m_ui, "Create Module from Selection",
        "Enter module name:", QLineEdit::Normal, "NewModule", &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    name = name.trimmed();

    if (m_ui->m_projectModel->getModuleByName(name) || m_ui->m_projectModel->getModule(name)) {
        QMessageBox::warning(m_ui, "Create Module", QString("A module named '%1' already exists. Please choose a different name.").arg(name));
        return;
    }

    auto result = SubcircuitExtractor::extract(selected, name, m_ui->m_currentScene, m_ui->m_projectModel, [this](ModuleNode* modNode) {
        setupModuleNodeConnections(modNode);
    });

    if (!result.success) {
        QMessageBox::warning(m_ui, "Create Module", result.errorMessage);
        return;
    }

    // Update canvas selection
    m_ui->m_currentScene->clearSelection();
    if (result.moduleNode) {
        result.moduleNode->setSelected(true);
    }

    if (m_ui->m_nodePalettePanel) {
        m_ui->m_nodePalettePanel->populateNodeTree();
    }
    if (m_ui->m_modulePanel) {
        m_ui->m_modulePanel->refreshModules();
    }

    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->logInfo(QString("Created module '%1' from selection (%2 nodes converted)").arg(name).arg(selected.size()));
    }
    m_ui->syncCircuitUsage();
}
