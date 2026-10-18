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
    if (m_sheetController) {
        m_sheetController->duplicateTab(index, this);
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
