#include "stdafx.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../panels/ConsolePanel.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLabel>
#include <QtWidgets/QTabWidget>

bool SheetController::isModuleTab(const QWidget* page)
{
    return page && page->property("isModuleTab").toBool();
}

int SheetController::moduleTab(const QString& moduleId) const
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        const QWidget* page = m_tabWidget->widget(i);
        if (isModuleTab(page) && page->property("moduleId").toString() == moduleId) return i;
    }
    return -1;
}

void SheetController::openModuleTab(QWidget* page, const QString& name)
{
    m_tabWidget->setCurrentIndex(m_tabWidget->addTab(page, name));
    updateAddTabButtonPosition();
}

void SheetController::closeModuleTab(int index)
{
    if (index < 0 || index >= m_tabWidget->count()) return;
    QWidget* page = m_tabWidget->widget(index);
    if (!isModuleTab(page)) return;

    // The module keeps its elements, so they must not go with the scene
    NodeGraph* graph = graphOf(page);
    const auto* view = page->findChild<NodeGraphicsView*>();
    QGraphicsScene* scene = view ? view->scene() : nullptr;
    if (scene && graph) {
        for (NodeConnection* c : graph->connections()) {
            if (c && c->scene() == scene) scene->removeItem(c);
        }
        for (NodeBase* n : graph->nodes()) {
            if (n && n->scene() == scene) scene->removeItem(n);
        }
    }

    const QString name = m_tabWidget->tabText(index);
    m_tabWidget->removeTab(index);
    updateAddTabButtonPosition();
    page->deleteLater();
    m_panels.console->logInfo(QString("Closed module editor '%1'").arg(name));
}

void SheetController::exitModuleEditMode()
{
    closeModuleTab(m_tabWidget->currentIndex()); // a sheet stays open
}

void SheetController::updateAllModuleEditorOverlays()
{
    for (int i = 0; i < m_tabWidget->count(); ++i) updateModuleEditorOverlay(m_tabWidget->widget(i));
}

void SheetController::updateModuleEditorOverlay(QWidget* page, ModuleDefinition* module)
{
    if (!isModuleTab(page)) return;
    const auto* view = page->findChild<NodeGraphicsView*>();
    if (!view || !view->viewport()) return;

    const QString moduleId = page->property("moduleId").toString();
    if (!module) module = m_projectModel->getModule(moduleId);
    if (!module) module = ModuleManager::instance()->getModule(moduleId);

    const auto& theme = ThemeManager::instance()->currentTheme();
    auto* overlay = view->viewport()->findChild<QLabel*>("moduleScopeOverlay");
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

    const int instances = m_projectModel->countModuleInstances(moduleId);
    QString name = module ? module->moduleName() : page->property("moduleName").toString();
    if (name.isEmpty()) name = "Module";
    const QString scope = instances > 1 ? QString("Editing all modules of this type (%1 linked instances)").arg(instances)
                                        : QString("Editing a single instance");
    overlay->setProperty("isAllModules", instances > 1);
    overlay->setProperty("instanceCount", instances);
    overlay->setProperty("moduleName", name);
    overlay->setText(QString("<b>Module:</b> <span style='color:%1;'>%2</span> &nbsp;&bull;&nbsp; <span style='color:%3; font-weight:bold;'>%4</span>")
                         .arg(theme.primaryAccent.name(), name.toHtmlEscaped(), theme.textSecondary.name(), scope));
    overlay->adjustSize();
    overlay->move(16, 16);
    overlay->show();
    overlay->raise();
}
