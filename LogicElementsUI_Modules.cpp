#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/modules/ModuleManager.h"
#include "src/modules/ModuleCreationDialog.h"
#include "src/modules/ModuleEditorWindow.h"
#include "src/modules/ModuleEditChoiceDialog.h"
#include "src/modules/ModuleDefinitionDialog.h"
#include "src/elements/PortNodes.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/ConnectionManager.h"
#include "src/nodes/NodeFactory.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/elements/LogicNodes.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/ModulePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/variables/VariableManager.h"
#include "src/variables/VariableDefinition.h"
#include "src/serialization/JsonSerializer.h"
#include "src/styles/ThemeManager.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QApplication>
#include <QtCore/QRegularExpression>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QUuid>
#include <QtCore/QTimer>

void LogicElementsUI::createModuleInstance(ModuleDefinition* module, const QPointF& position)
{
    if (!module || !m_currentScene) return;

    ModuleNode* node = new ModuleNode(module);
    node->setPos(position);

    setupModuleNodeConnections(node);

    m_currentScene->addNode(node);

    if (m_projectModel && m_projectModel->currentGraph()) {
        m_projectModel->currentGraph()->addNode(node);
    }

    m_consolePanel->logInfo(QString("Placed module instance: %1 (%2)").arg(module->moduleName(), module->moduleId()));
    syncCircuitUsage();
}

void LogicElementsUI::setupModuleNodeConnections(ModuleNode* mod)
{
    if (!mod) return;
    disconnect(mod, nullptr, this, nullptr);
    connect(mod, &ModuleNode::moduleEditRequested, this, [this](ModuleDefinition* d) { openModuleEditor(d); });
    connect(mod, &ModuleNode::instanceEditRequested, this, [this](ModuleNode* inst) { openModuleEditor(inst->definition(), inst); });
    connect(mod, &ModuleNode::moduleEditorDialogRequested, this, &LogicElementsUI::openModuleDefinitionDialog);
    connect(mod, &ModuleNode::makeUniqueRequested, this, &LogicElementsUI::onModuleMakeUnique);
}

void LogicElementsUI::openModuleDefinitionDialog(ModuleNode* node)
{
    if (!node || !node->definition()) return;
    openModuleDefinitionDialogForDef(node->definition());
    if (m_propertiesPanel && m_propertiesPanel->currentNode() == node) {
        m_propertiesPanel->setNode(node);
    }
}

void LogicElementsUI::openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab)
{
    if (!def) return;
    ModuleDefinitionDialog dlg(def, this);
    if (initialTab > 0) {
        dlg.setCurrentTab(initialTab);
    }
    if (dlg.exec() == QDialog::Accepted) {
        m_consolePanel->logInfo(QString("Updated module definition: %1 (%2)").arg(def->moduleName(), def->moduleId()));
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            QWidget* w = m_tabWidget->widget(i);
            if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == def->moduleId()) {
                m_tabWidget->setTabText(i, def->moduleName());
                w->setProperty("moduleName", def->moduleName());
                updateModuleEditorOverlay(w, def);
                break;
            }
        }
        syncCircuitUsage();
        if (m_currentScene) m_currentScene->update();
        if (m_variablePanel) m_variablePanel->refreshVariables();
    }
}

void LogicElementsUI::onModuleMakeUnique(ModuleNode* node)
{
    if (!node) return;
    node->setMakeUniqueHandled(true);
    if (!node->definition() || !m_projectModel) return;
    ModuleDefinition* origDef = node->definition();
    QString baseName = origDef->moduleName() + " (Copy)";
    QString defaultName = baseName;
    int copyIdx = 2;
    while (m_projectModel->getModuleByName(defaultName)) {
        defaultName = QString("%1 %2").arg(baseName).arg(copyIdx++);
    }

    QString newName = defaultName;
    bool isTestRun = qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"));
    if (!isTestRun) {
        bool ok = false;
        QString prompted = QInputDialog::getText(
            this,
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
        if (m_projectModel->getModuleByName(newName) || m_projectModel->getModule(newName)) {
            QMessageBox::warning(this, "Make Module Unique",
                QString("A module named '%1' already exists in the project. Please choose a unique name.").arg(newName));
            return;
        }
    }

    recordUndoPreState();
    ModuleDefinition* forkedDef = origDef->clone(newName);
    m_projectModel->addModule(forkedDef);
    node->setDefinition(forkedDef);
    node->setReferencedModuleId(forkedDef->moduleId());
    if (m_modulePanel) m_modulePanel->refreshModules();
    m_consolePanel->logInfo(QString("Made module instance unique: created '%1' (%2)").arg(forkedDef->moduleName(), forkedDef->moduleId()));
    syncCircuitUsage();
    if (m_propertiesPanel && m_propertiesPanel->currentNode() == node) {
        m_propertiesPanel->setNode(node);
    }
    if (m_currentScene) m_currentScene->update();
    commitUndoPostState("Make Module Unique");
}

void LogicElementsUI::deleteProjectModule(ModuleDefinition* modDef)
{
    if (!modDef || !m_projectModel) return;

    QString modId = modDef->moduleId();
    QString modName = modDef->moduleName();

    // 1. Count all instances used across all circuit sheets and other module graphs
    QList<QPair<NodeGraph*, ModuleNode*>> instances;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!g) continue;
        for (NodeBase* nb : g->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == modId || mn->definition() == modDef) {
                    instances.append(qMakePair(g, mn));
                }
            }
        }
    }
    for (ModuleDefinition* otherMod : m_projectModel->modules()) {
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
            this,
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
            this,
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
    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
            closeModuleTab(i);
        }
    }

    // 5. Remove module definition from project model
    m_projectModel->removeModule(modId);
    delete modDef;

    // 6. Refresh UI
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_projectTreePanel) m_projectTreePanel->refreshTree();
    if (m_modulePanel) m_modulePanel->refreshModules();
    syncCircuitUsage();

    QString msg = QString("Deleted module '%1' and destroyed %2 instance(s).").arg(modName).arg(instanceCount);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
}

void LogicElementsUI::saveModuleToMyModules(ModuleDefinition* modDef)
{
    if (!modDef) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QDir().mkpath(modulesDir);

    QString baseName = modDef->moduleName().trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString fileName = baseName + ".module.json";
    QString targetFile = QDir(modulesDir).filePath(fileName);

    bool isOverwriting = QFile::exists(targetFile) || (ModuleManager::instance()->getModuleByName(modDef->moduleName()) != nullptr);
    if (isOverwriting) {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            "Overwrite Module",
            QString("A module named '%1' already exists in My Modules on your computer.\n\n"
                    "Do you want to overwrite it?")
                .arg(modDef->moduleName()),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply != QMessageBox::Yes) return;
    }

    // Inspect the module for any referenced variables from project / global settings
    QSet<QString> referencedVarNames;
    QJsonObject graphObj = modDef->internalGraph();
    if (graphObj.contains("nodes") && graphObj["nodes"].isArray()) {
        QJsonArray nodesArr = graphObj["nodes"].toArray();
        for (const QJsonValue& nVal : nodesArr) {
            QJsonObject nObj = nVal.toObject();
            if (nObj.contains("variable_bindings") && nObj["variable_bindings"].isObject()) {
                QJsonObject vb = nObj["variable_bindings"].toObject();
                for (auto it = vb.begin(); it != vb.end(); ++it) {
                    QString vName = it.value().toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            if (nObj.contains("properties") && nObj["properties"].isObject()) {
                QJsonObject props = nObj["properties"].toObject();
                if (props.contains("variableName")) {
                    QString vName = props["variableName"].toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            QString title = nObj["title"].toString().trimmed();
            if (nObj["type"].toString() == "Variable" || nObj["type"].toString() == "VariableReference") {
                if (title.endsWith(" Ref")) title = title.left(title.length() - 4).trimmed();
                if (!title.isEmpty()) referencedVarNames.insert(title);
            }
        }
    }

    // Also inspect formulas in existing module variables/parameters
    VariableManager* vm = VariableManager::instance();
    if (vm) {
        static const QRegularExpression idRx("[a-zA-Z_][a-zA-Z0-9_]*");
        for (VariableDefinition* v : modDef->moduleVariables()) {
            if (v && !v->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(v->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
        for (VariableDefinition* p : modDef->parameters()) {
            if (p && !p->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(p->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
    }

    // Check which of these are global/project variables that need to be packaged with the module
    QList<VariableDefinition*> globalVarsToConvert;
    if (vm) {
        for (const QString& vName : referencedVarNames) {
            VariableDefinition* foundVar = vm->getVariableByName(vName);
            if (foundVar) {
                if (foundVar->scope() == VariableScope::Project || foundVar->scope() == VariableScope::Circuit) {
                    if (!globalVarsToConvert.contains(foundVar)) {
                        globalVarsToConvert.append(foundVar);
                    }
                }
            }
        }
    }

    // If global variables are used, notify the user that they will be converted to module variables
    if (!globalVarsToConvert.isEmpty()) {
        QStringList varList;
        for (VariableDefinition* gv : globalVarsToConvert) {
            varList.append(QString(" • %1 (%2)").arg(gv->name(), gv->defaultValue().toString()));
        }
        QMessageBox::information(
            this,
            "Global Variables Converted",
            QString("Module '%1' uses %2 global variable(s) from project settings:\n\n%3\n\n"
                    "For exporting, these have been converted into module variables so the module is self-contained.")
                .arg(modDef->moduleName())
                .arg(globalVarsToConvert.size())
                .arg(varList.join("\n"))
        );
    }

    ModuleDefinition* globalClone = modDef->clone(modDef->moduleName());

    // If an existing module with this name was already registered or exists on disk, reuse its moduleId
    ModuleDefinition* existingMyMod = ModuleManager::instance()->getModuleByName(modDef->moduleName());
    if (existingMyMod) {
        globalClone->setModuleId(existingMyMod->moduleId());
    } else if (QFile::exists(targetFile)) {
        QFile existingFile(targetFile);
        if (existingFile.open(QFile::ReadOnly)) {
            QJsonDocument exDoc = QJsonDocument::fromJson(existingFile.readAll());
            existingFile.close();
            if (exDoc.isObject() && exDoc.object().contains("module_id")) {
                QString existingId = exDoc.object()["module_id"].toString();
                if (!existingId.isEmpty()) {
                    globalClone->setModuleId(existingId);
                }
            }
        }
    }

    // Incorporate the converted global variables into the cloned module definition
    for (VariableDefinition* gv : globalVarsToConvert) {
        if (!globalClone->hasModuleVariable(gv->name()) && !globalClone->hasParameter(gv->name())) {
            globalClone->addModuleVariable(
                gv->name(),
                gv->dataType(),
                gv->defaultValue(),
                gv->description().isEmpty() ? "Converted from project settings for module export" : gv->description(),
                gv->expression()
            );
        }
    }

    QFile file(targetFile);
    if (!file.open(QFile::WriteOnly)) {
        QMessageBox::critical(this, "Save Error", QString("Failed to write module file:\n%1").arg(targetFile));
        delete globalClone;
        return;
    }

    QJsonDocument doc(globalClone->toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    // Clean up old <id>.module.json if it existed separately
    QString oldIdFile = QDir(modulesDir).filePath(globalClone->moduleId() + ".module.json");
    if (oldIdFile != targetFile && QFile::exists(oldIdFile)) {
        QFile::remove(oldIdFile);
    }

    ModuleManager::instance()->registerModule(globalClone);
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_modulePanel) m_modulePanel->refreshModules();

    QString msg = QString("Saved module '%1' to My Modules (%2)").arg(modDef->moduleName(), targetFile);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
    QMessageBox::information(this, "Module Saved", QString("Module '%1' was successfully saved to My Modules.").arg(modDef->moduleName()));
}

void LogicElementsUI::deleteMyModule(ModuleDefinition* modDef)
{
    if (!modDef) return;

    QString modName = modDef->moduleName();
    QString modId = modDef->moduleId();

    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "Delete from My Modules",
        QString("Are you sure you want to delete module '%1' from My Modules on your computer?\n\n"
                "This will permanently delete the file from your computer.")
            .arg(modName),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QString baseName = modName.trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString filePath = QDir(modulesDir).filePath(baseName + ".module.json");
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modName + ".module.json");
    }
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modId + ".module.json");
    }
    if (QFile::exists(filePath)) {
        QFile::remove(filePath);
    }

    // Close any open module editor tabs for this module to avoid dangling pointers
    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
            closeModuleTab(i);
        }
    }

    ModuleManager::instance()->unregisterModule(modId);
    if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
    if (m_modulePanel) m_modulePanel->refreshModules();

    QString msg = QString("Deleted module '%1' from My Modules.").arg(modName);
    m_consolePanel->logInfo(msg);
    statusBar()->showMessage(msg, 4000);
}

void LogicElementsUI::openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance)
{
    if (!module) return;

    // Check if an editor tab for this module is already open
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == module->moduleId()) {
            m_tabWidget->setCurrentIndex(i);
            return;
        }
    }

    // Ensure module has a valid NodeGraph
    NodeGraph* modGraph = module->graph();
    if (!modGraph) {
        modGraph = new NodeGraph(module->moduleName(), module);
        if (!module->internalGraph().isEmpty() && m_serializer) {
            m_serializer->deserializeGraph(modGraph, module->internalGraph());
        }
        module->setGraph(modGraph);
    }

    // Create container tab widget
    QWidget* tabContainer = new QWidget(this);
    tabContainer->setProperty("isModuleTab", true);
    tabContainer->setProperty("moduleId", module->moduleId());
    tabContainer->setProperty("moduleName", module->moduleName());
    tabContainer->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));

    QVBoxLayout* tabLayout = new QVBoxLayout(tabContainer);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);

    // Canvas view and scene (scene moduleEditMode draws distinct module workspace background)
    NodeGraphicsScene* scene = new NodeGraphicsScene(tabContainer);
    scene->setProjectModel(m_projectModel);
    scene->setGridVisible(m_toggleGridAction->isChecked());
    scene->setSnapToGrid(m_toggleSnapAction->isChecked());
    scene->setOverlayMode(m_currentOverlayMode);
    scene->setModuleEditMode(true, module);
    connect(scene, &NodeGraphicsScene::navigateToNodeRequested, this, &LogicElementsUI::navigateToNode);
    connect(scene, &NodeGraphicsScene::editModulePropertiesRequested, this, [this](ModuleDefinition* def) {
        openModuleDefinitionDialogForDef(def, 1);
    });
    NodeGraphicsView* view = new NodeGraphicsView(scene, tabContainer);
    setupViewSignals(view);
    view->setProperty("nodeGraph", QVariant::fromValue(reinterpret_cast<quintptr>(modGraph)));
    tabLayout->addWidget(view);

    // Populate scene from modGraph
    for (NodeBase* n : modGraph->nodes()) {
        scene->addNode(n);
        if (auto* mNode = qobject_cast<ModuleNode*>(n)) {
            setupModuleNodeConnections(mNode);
        }
        if (auto* pinIn = qobject_cast<PortInputNode*>(n)) {
            connect(pinIn, &PortInputNode::portChanged, this, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        } else if (auto* pinOut = qobject_cast<PortOutputNode*>(n)) {
            connect(pinOut, &PortOutputNode::portChanged, this, [module, modGraph]() {
                module->syncFromGraph(modGraph);
            });
        }
    }
    for (NodeConnection* c : modGraph->connections()) {
        scene->addConnection(c);
        c->updatePath();
    }

    auto syncModuleGraph = [module, modGraph]() {
        if (module && modGraph) {
            module->syncFromGraph(modGraph);
        }
    };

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
    connect(scene, &NodeGraphicsScene::nodeRemoved, this, [this, modGraph, syncModuleGraph](NodeBase* node) {
        if (modGraph) {
            modGraph->removeNode(node);
        }
        syncModuleGraph();
        syncCircuitUsage();
    });
    connect(scene, &NodeGraphicsScene::connectionCreated, this, [this, modGraph, syncModuleGraph](NodeConnection* conn) {
        if (modGraph) {
            modGraph->addConnection(conn);
        }
        syncModuleGraph();
    });
    connect(scene, &NodeGraphicsScene::connectionRemoved, this, [this, modGraph, syncModuleGraph](NodeConnection* conn) {
        if (modGraph) {
            modGraph->removeConnection(conn);
        }
        syncModuleGraph();
    });
    connect(scene, &NodeGraphicsScene::createModuleRequested, this, &LogicElementsUI::createModuleFromSelection);
    connect(scene, &NodeGraphicsScene::nodesPasted, this, [this, modGraph, syncModuleGraph](const QList<NodeBase*>& pasted) {
        for (NodeBase* node : pasted) {
            if (modGraph) {
                modGraph->addNode(node);
            }
            if (auto* mod = qobject_cast<ModuleNode*>(node)) {
                setupModuleNodeConnections(mod);
            } else if (auto* pinIn = qobject_cast<PortInputNode*>(node)) {
                connect(pinIn, &PortInputNode::portChanged, this, [syncModuleGraph]() {
                    syncModuleGraph();
                });
            } else if (auto* pinOut = qobject_cast<PortOutputNode*>(node)) {
                connect(pinOut, &PortOutputNode::portChanged, this, [syncModuleGraph]() {
                    syncModuleGraph();
                });
            }
        }
        syncModuleGraph();
        syncCircuitUsage();
    });

    if (view->viewport()) {
        view->viewport()->installEventFilter(this);
    }
    view->installEventFilter(this);
    if (view->horizontalScrollBar()) {
        connect(view->horizontalScrollBar(), &QScrollBar::valueChanged, this, [view]() {
            if (auto* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay")) {
                if (overlay->pos() != QPoint(16, 16)) overlay->move(16, 16);
                overlay->raise();
            }
        });
    }
    if (view->verticalScrollBar()) {
        connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, [view]() {
            if (auto* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay")) {
                if (overlay->pos() != QPoint(16, 16)) overlay->move(16, 16);
                overlay->raise();
            }
        });
    }
    updateModuleEditorOverlay(tabContainer, module);

    QString tabTitle = QString("[Mod] %1").arg(module->moduleName());
    int tabIndex = m_tabWidget->addTab(tabContainer, tabTitle);
    m_tabWidget->setCurrentIndex(tabIndex);
    updateAddTabButtonPosition();

    m_currentView = view;
    m_currentScene = scene;
    m_nodePalettePanel->setScene(scene);
    if (m_projectModel) {
        m_projectModel->setCurrentGraph(modGraph);
    }

    // Zoom to fit components when entering the module editor
    view->zoomFit();
    QTimer::singleShot(50, view, [view]() {
        view->zoomFit();
    });

    m_consolePanel->logInfo(QString("Opened module editor for '%1'").arg(module->moduleName()));
}

void LogicElementsUI::closeModuleTab(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    QWidget* widget = m_tabWidget->widget(index);
    if (!widget || !widget->property("isModuleTab").toBool()) return;

    quintptr ptr = widget->property("nodeGraph").value<quintptr>();
    auto* modGraph = reinterpret_cast<NodeGraph*>(ptr);
    auto* view = widget->findChild<NodeGraphicsView*>();
    auto* scene = view ? view->scene() : nullptr;

    if (scene && modGraph) {
        for (NodeConnection* c : modGraph->connections()) {
            if (c && c->scene() == scene) {
                scene->removeItem(c);
            }
        }
        for (NodeBase* n : modGraph->nodes()) {
            if (n && n->scene() == scene) {
                scene->removeItem(n);
            }
        }
    }

    QString sheetName = m_tabWidget->tabText(index);
    m_tabWidget->removeTab(index);
    updateAddTabButtonPosition();
    widget->deleteLater();
    m_consolePanel->logInfo(QString("Closed module editor '%1'").arg(sheetName));
}

void LogicElementsUI::onTabBarContextMenu(const QPoint& pos)
{
    if (!m_tabWidget || !m_tabWidget->tabBar()) return;
    int index = m_tabWidget->tabBar()->tabAt(pos);

    QMenu menu(this);
    if (index >= 0 && index < m_tabWidget->count()) {
        m_tabWidget->setCurrentIndex(index);
        QWidget* widget = m_tabWidget->widget(index);
        bool isMod = widget && widget->property("isModuleTab").toBool();

        QAction* renameAct = menu.addAction(isMod ? "Rename Module..." : "Rename Page...");
        connect(renameAct, &QAction::triggered, this, [this, index]() {
            renameTab(index);
        });

        menu.addSeparator();

        QAction* newPageAct = menu.addAction("New Page");
        newPageAct->setShortcut(QKeySequence::AddTab);
        connect(newPageAct, &QAction::triggered, this, &LogicElementsUI::createNewGraph);

        QAction* duplicateAct = menu.addAction(isMod ? "Duplicate Module" : "Duplicate Page");
        connect(duplicateAct, &QAction::triggered, this, [this, index]() {
            duplicateTab(index);
        });

        menu.addSeparator();

        QAction* closeAct = menu.addAction("Close");
        closeAct->setEnabled(isMod || m_tabWidget->count() > 1);
        connect(closeAct, &QAction::triggered, this, [this, index]() {
            emit m_tabWidget->tabCloseRequested(index);
        });

        QAction* closeOthersAct = menu.addAction("Close Other Pages");
        closeOthersAct->setEnabled(m_tabWidget->count() > 1);
        connect(closeOthersAct, &QAction::triggered, this, [this, index]() {
            closeOtherTabs(index);
        });

        QAction* closeRightAct = menu.addAction("Close Pages to the Right");
        closeRightAct->setEnabled(index < m_tabWidget->count() - 1);
        connect(closeRightAct, &QAction::triggered, this, [this, index]() {
            closeTabsToRight(index);
        });
    } else {
        QAction* newPageAct = menu.addAction("New Page");
        newPageAct->setShortcut(QKeySequence::AddTab);
        connect(newPageAct, &QAction::triggered, this, &LogicElementsUI::createNewGraph);
    }

    menu.exec(m_tabWidget->tabBar()->mapToGlobal(pos));
}

void LogicElementsUI::renameTab(int index)
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count()) return;

    QWidget* widget = m_tabWidget->widget(index);
    bool isMod = widget && widget->property("isModuleTab").toBool();

    QString currentName = m_tabWidget->tabText(index);
    QString cleanName = currentName;
    if (isMod && cleanName.startsWith("[Mod] ")) {
        cleanName = cleanName.mid(6);
    }

    bool ok = false;
    QString title = isMod ? "Rename Module" : "Rename Circuit Page";
    QString label = isMod ? "Enter new module name:" : "Enter new page name:";
    QString newName = QInputDialog::getText(this, title, label, QLineEdit::Normal, cleanName, &ok);

    if (ok && !newName.trimmed().isEmpty()) {
        newName = newName.trimmed();
        if (isMod) {
            QString tabTitle = QString("[Mod] %1").arg(newName);
            m_tabWidget->setTabText(index, tabTitle);

            QString modId = widget->property("moduleId").toString();
            ModuleDefinition* modDef = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
            if (modDef) {
                modDef->setModuleName(newName);
            }
            quintptr ptr = widget->property("nodeGraph").value<quintptr>();
            if (ptr != 0) {
                auto* modGraph = reinterpret_cast<NodeGraph*>(ptr);
                if (modGraph) modGraph->setName(newName);
            }
            widget->setProperty("moduleName", newName);
            updateModuleEditorOverlay(widget, modDef);
            if (m_variablePanel) {
                m_variablePanel->setActiveContext(QString(), modId, newName);
            }
            m_consolePanel->logInfo(QString("Renamed module to '%1'").arg(newName));
        } else {
            m_tabWidget->setTabText(index, newName);
            quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
            if (ptr != 0) {
                auto* graph = reinterpret_cast<NodeGraph*>(ptr);
                if (graph) graph->setName(newName);
            } else if (m_projectModel && index < m_projectModel->graphs().size()) {
                m_projectModel->graphs()[index]->setName(newName);
            }
            if (m_projectModel) {
                emit m_projectModel->graphRenamed(cleanName, newName);
                m_projectModel->setModified(true);
            }
            if (m_variablePanel) {
                m_variablePanel->setActiveContext(newName, QString(), QString());
            }
            m_consolePanel->logInfo(QString("Renamed circuit page to '%1'").arg(newName));
        }

        updateAddTabButtonPosition();
    }
}

void LogicElementsUI::duplicateTab(int index)
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count() || !m_projectModel) return;

    QWidget* widget = m_tabWidget->widget(index);
    bool isMod = widget && widget->property("isModuleTab").toBool();

    if (isMod) {
        QString modId = widget->property("moduleId").toString();
        ModuleDefinition* origDef = m_projectModel->getModule(modId);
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

void LogicElementsUI::closeOtherTabs(int keepIndex)
{
    if (!m_tabWidget || keepIndex < 0 || keepIndex >= m_tabWidget->count()) return;

    QWidget* keepWidget = m_tabWidget->widget(keepIndex);

    for (int i = m_tabWidget->count() - 1; i >= 0; --i) {
        if (m_tabWidget->widget(i) != keepWidget) {
            QWidget* w = m_tabWidget->widget(i);
            bool isMod = w && w->property("isModuleTab").toBool();
            if (isMod) {
                closeModuleTab(i);
            } else {
                if (m_tabWidget->count() > 1) {
                    QString sheetName = m_tabWidget->tabText(i);
                    m_tabWidget->removeTab(i);
                    updateAddTabButtonPosition();
                    if (m_projectModel && i < m_projectModel->graphs().size()) {
                        m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                    }
                    if (w) w->deleteLater();
                    m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
                }
            }
        }
    }
}

void LogicElementsUI::closeTabsToRight(int fromIndex)
{
    if (!m_tabWidget || fromIndex < 0) return;

    for (int i = m_tabWidget->count() - 1; i > fromIndex; --i) {
        QWidget* w = m_tabWidget->widget(i);
        bool isMod = w && w->property("isModuleTab").toBool();
        if (isMod) {
            closeModuleTab(i);
        } else {
            if (m_tabWidget->count() > 1) {
                QString sheetName = m_tabWidget->tabText(i);
                m_tabWidget->removeTab(i);
                updateAddTabButtonPosition();
                if (m_projectModel && i < m_projectModel->graphs().size()) {
                    m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                }
                if (w) w->deleteLater();
                m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
            }
        }
    }
}

void LogicElementsUI::updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module)
{
    if (!tabContainer || !tabContainer->property("isModuleTab").toBool()) return;

    QString modId = tabContainer->property("moduleId").toString();
    ModuleDefinition* mod = module;
    if (!mod && m_projectModel) {
        mod = m_projectModel->getModule(modId);
    }
    if (!mod) {
        mod = ModuleManager::instance()->getModule(modId);
    }

    auto* view = tabContainer->findChild<NodeGraphicsView*>();
    if (!view || !view->viewport()) return;

    const auto& theme = ThemeManager::instance()->currentTheme();
    QLabel* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay");
    if (!overlay) {
        overlay = new QLabel(view->viewport());
        overlay->setObjectName("moduleScopeOverlay");
        overlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }
    overlay->setStyleSheet(QString(
        "background-color: %1;"
        "color: %2;"
        "border: 1px solid %3;"
        "border-radius: 6px;"
        "padding: 6px 14px;"
        "font-family: 'Segoe UI', Arial, sans-serif;"
        "font-size: 11px;"
    ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));

    int linkedCount = m_projectModel ? m_projectModel->countModuleInstances(modId) : 1;
    QString modName = mod ? mod->moduleName() : tabContainer->property("moduleName").toString();
    if (modName.isEmpty()) modName = "Module";
    QString scopeText;
    if (linkedCount > 1) {
        scopeText = QString("<b>Module:</b> <span style='color:%1;'>%2</span> &nbsp;&bull;&nbsp; <span style='color:%3; font-weight:bold;'>Editing all modules of this type (%4 linked instances)</span>")
                    .arg(theme.primaryAccent.name(), modName.toHtmlEscaped(), theme.textSecondary.name()).arg(linkedCount);
        overlay->setProperty("isAllModules", true);
    } else {
        scopeText = QString("<b>Module:</b> <span style='color:%1;'>%2</span> &nbsp;&bull;&nbsp; <span style='color:%3; font-weight:bold;'>Editing a single instance</span>")
                    .arg(theme.primaryAccent.name(), modName.toHtmlEscaped(), theme.textSecondary.name());
        overlay->setProperty("isAllModules", false);
    }
    overlay->setProperty("instanceCount", linkedCount);
    overlay->setProperty("moduleName", modName);
    overlay->setText(scopeText);
    overlay->adjustSize();
    overlay->move(16, 16);
    overlay->show();
    overlay->raise();

    // The canvas overlay is a clean status badge; module parameters are configured via right-click or dock panel
    QPushButton* paramBtn = view->viewport()->findChild<QPushButton*>("moduleParamsOverlayBtn");
    if (paramBtn) {
        delete paramBtn;
    }
}

void LogicElementsUI::updateAllModuleEditorOverlays()
{
    if (!m_tabWidget) return;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) {
            updateModuleEditorOverlay(w);
        }
    }
}

void LogicElementsUI::exitModuleEditMode()
{
    int idx = m_tabWidget->currentIndex();
    if (idx >= 0) {
        QWidget* w = m_tabWidget->widget(idx);
        if (w && w->property("isModuleTab").toBool()) {
            closeModuleTab(idx);
        }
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
    if (!m_currentScene || !m_projectModel) return;

    QList<NodeBase*> selected = m_currentScene->selectedNodes();
    if (selected.isEmpty()) {
        QMessageBox::information(this, "Create Module", "Please select one or more nodes to convert into a module.");
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(this, "Create Module from Selection",
        "Enter module name:", QLineEdit::Normal, "NewModule", &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    name = name.trimmed();

    if (m_projectModel->getModuleByName(name) || m_projectModel->getModule(name)) {
        QMessageBox::warning(this, "Create Module", QString("A module named '%1' already exists. Please choose a different name.").arg(name));
        return;
    }

    QSet<NodeBase*> selectedSet(selected.begin(), selected.end());

    // Compute bounding box
    QRectF bbox;
    for (int i = 0; i < selected.size(); ++i) {
        QRectF r = selected[i]->sceneBoundingRect();
        bbox = (i == 0) ? r : bbox.united(r);
    }
    QPointF center = bbox.center();

    ModuleDefinition* def = new ModuleDefinition(QUuid::createUuid().toString(), name, m_projectModel);
    NodeGraph* modGraph = new NodeGraph(name, def);

    // Identify connections in scene
    struct WireEndpoint {
        NodePin* outPin;
        NodePin* inPin;
    };
    QList<WireEndpoint> internalWires;
    QList<WireEndpoint> inWires;  // Signal into selection: outPin is external, inPin is internal
    QList<WireEndpoint> outWires; // Signal out of selection: outPin is internal, inPin is external

    for (QGraphicsItem* item : m_currentScene->items()) {
        if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
            NodePin* p1 = conn->startPin();
            NodePin* p2 = conn->endPin();
            if (!p1 || !p2) continue;

            NodePin* outPin = (p1->pinType() == PinType::Output) ? p1 : p2;
            NodePin* inPin = (p1->pinType() == PinType::Input) ? p1 : p2;

            NodeBase* srcNode = outPin->parentNode();
            NodeBase* dstNode = inPin->parentNode();
            if (!srcNode || !dstNode) continue;

            bool srcIn = selectedSet.contains(srcNode);
            bool dstIn = selectedSet.contains(dstNode);

            if (srcIn && dstIn) {
                internalWires.append(WireEndpoint{outPin, inPin});
            } else if (!srcIn && dstIn) {
                inWires.append(WireEndpoint{outPin, inPin});
            } else if (srcIn && !dstIn) {
                outWires.append(WireEndpoint{outPin, inPin});
            }
        }
    }

    // Remove selected nodes from current scene and current graph
    // Note: NodeGraphicsScene::removeNode cleanly unlinks and deletes all connections attached to n in the scene
    for (NodeBase* n : selected) {
        m_currentScene->removeNode(n);
        if (m_projectModel->currentGraph()) {
            m_projectModel->currentGraph()->removeNode(n);
        }
    }

    // Offset selected nodes so they appear near (200, 100) inside the module editor
    QPointF offset = bbox.topLeft() - QPointF(200, 100);
    for (NodeBase* n : selected) {
        n->setPos(n->pos() - offset);
        modGraph->addNode(n);
    }

    // Reconstruct internal connections inside modGraph
    for (const auto& wire : internalWires) {
        NodeConnection* internalConn = new NodeConnection(wire.outPin, wire.inPin);
        modGraph->addConnection(internalConn);
    }

    // Map input boundary wires to PortInput nodes
    QMap<NodePin*, PortInputNode*> createdInPorts;
    QSet<QString> usedInNames;
    int inPortIdx = 1;
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (!inPort) {
            inPort = new PortInputNode();
            QString baseName = wire.inPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("in", Qt::CaseInsensitive) == 0) {
                baseName = "in";
            }
            QString portName = baseName;
            while (usedInNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(inPortIdx++);
            }
            usedInNames.insert(portName.toLower());

            inPort->setPortName(portName);
            inPort->setPortDataType(wire.inPin->dataType());
            inPort->setPos(wire.inPin->parentNode()->pos() - QPointF(160, 0));
            modGraph->addNode(inPort);
            createdInPorts.insert(wire.inPin, inPort);

            NodeConnection* internalConn = new NodeConnection(inPort->outputPins().first(), wire.inPin);
            modGraph->addConnection(internalConn);
        }
    }

    // Map output boundary wires to PortOutput nodes
    QMap<NodePin*, PortOutputNode*> createdOutPorts;
    QSet<QString> usedOutNames;
    int outPortIdx = 1;
    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (!outPort) {
            outPort = new PortOutputNode();
            QString baseName = wire.outPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("out", Qt::CaseInsensitive) == 0) {
                baseName = "out";
            }
            QString portName = baseName;
            while (usedOutNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(outPortIdx++);
            }
            usedOutNames.insert(portName.toLower());

            outPort->setPortName(portName);
            outPort->setPortDataType(wire.outPin->dataType());
            outPort->setPos(wire.outPin->parentNode()->pos() + QPointF(200, 0));
            modGraph->addNode(outPort);
            createdOutPorts.insert(wire.outPin, outPort);

            NodeConnection* internalConn = new NodeConnection(wire.outPin, outPort->inputPins().first());
            modGraph->addConnection(internalConn);
        }
    }

    // Register module in project
    def->setGraph(modGraph);
    m_projectModel->addModule(def);

    // Place ModuleNode instance on canvas
    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(center);
    setupModuleNodeConnections(modNode);

    m_currentScene->addNode(modNode);
    if (m_projectModel->currentGraph()) {
        m_projectModel->currentGraph()->addNode(modNode);
    }

    // Reconnect external wires to modNode
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (inPort) {
            NodePin* modInPin = modNode->getPinByName(inPort->portName(), PinType::Input);
            if (modInPin && wire.outPin) {
                NodeConnection* extConn = new NodeConnection(wire.outPin, modInPin);
                m_currentScene->addConnection(extConn);
                if (m_projectModel->currentGraph()) {
                    m_projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (outPort) {
            NodePin* modOutPin = modNode->getPinByName(outPort->portName(), PinType::Output);
            if (modOutPin && wire.inPin) {
                NodeConnection* extConn = new NodeConnection(modOutPin, wire.inPin);
                m_currentScene->addConnection(extConn);
                if (m_projectModel->currentGraph()) {
                    m_projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    // Update canvas selection
    m_currentScene->clearSelection();
    modNode->setSelected(true);

    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
    if (m_modulePanel) {
        m_modulePanel->refreshModules();
    }

    m_consolePanel->logInfo(QString("Created module '%1' from selection (%2 nodes converted)").arg(name).arg(selected.size()));
    syncCircuitUsage();
}
