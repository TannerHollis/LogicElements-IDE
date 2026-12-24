#include "stdafx.h"
#include "SheetController.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../panels/ConsolePanel.h"
#include "../panels/VariablePanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/SceneGraphBinder.h"
#include "../panels/NodePalettePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../../LogicElementsIDE.h"
#include "DockLayoutManager.h"
#include "ToolBarManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../variables/VariableManager.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QMenu>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>
#include <QtGui/QKeySequence>

SheetController::SheetController(QWidget* parentWidget, QObject* parent)
    : QObject(parent ? parent : parentWidget)
    , m_parentWidget(parentWidget)
{
}

void SheetController::setContext(QTabWidget* tabWidget,
                                 ProjectModel* projectModel,
                                 ConsolePanel* consolePanel,
                                 VariablePanel* variablePanel,
                                 std::function<void()> updateAddTabButtonPos)
{
    m_tabWidget = tabWidget;
    m_projectModel = projectModel;
    m_consolePanel = consolePanel;
    m_variablePanel = variablePanel;
    m_updateAddTabButtonPos = updateAddTabButtonPos;
}

void SheetController::closeModuleTab(int index)
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count()) return;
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
    if (m_updateAddTabButtonPos) {
        m_updateAddTabButtonPos();
    }
    widget->deleteLater();
    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Closed module editor '%1'").arg(sheetName));
    }
    emit tabClosed(index, sheetName);
}

void SheetController::showTabBarContextMenu(const QPoint& pos,
                                            std::function<void()> onNewPage,
                                            std::function<void(int)> onDuplicate)
{
    if (!m_tabWidget || !m_tabWidget->tabBar()) return;
    int index = m_tabWidget->tabBar()->tabAt(pos);

    QMenu menu(m_parentWidget);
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
        if (onNewPage) {
            connect(newPageAct, &QAction::triggered, this, onNewPage);
        }

        QAction* duplicateAct = menu.addAction(isMod ? "Duplicate Module" : "Duplicate Page");
        if (onDuplicate) {
            connect(duplicateAct, &QAction::triggered, this, [onDuplicate, index]() {
                onDuplicate(index);
            });
        }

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
        if (onNewPage) {
            connect(newPageAct, &QAction::triggered, this, onNewPage);
        }
    }

    menu.exec(m_tabWidget->tabBar()->mapToGlobal(pos));
}

void SheetController::renameTab(int index)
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
    QString newName = QInputDialog::getText(m_parentWidget, title, label, QLineEdit::Normal, cleanName, &ok);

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
            if (m_consolePanel) {
                m_consolePanel->logInfo(QString("Renamed module to '%1'").arg(newName));
            }
        } else {
            m_tabWidget->setTabText(index, newName);
            quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
            if (ptr != 0) {
                auto* graph = reinterpret_cast<NodeGraph*>(ptr);
                if (graph) graph->setName(newName);
            } else if (m_projectModel && index < m_projectModel->graphs().size()) {
                m_projectModel->graphs()[index]->setName(newName);
            }
            VariableManager::instance()->renameCircuit(cleanName, newName);
            if (m_projectModel) {
                emit m_projectModel->graphRenamed(cleanName, newName);
                m_projectModel->setModified(true);
            }
            if (m_variablePanel) {
                m_variablePanel->setActiveContext(newName, QString(), QString());
            }
            if (m_consolePanel) {
                m_consolePanel->logInfo(QString("Renamed circuit page to '%1'").arg(newName));
            }
        }

        if (m_updateAddTabButtonPos) {
            m_updateAddTabButtonPos();
        }
        emit tabRenamed(index, cleanName, newName);
    }
}

void SheetController::closeOtherTabs(int keepIndex)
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
                    if (m_updateAddTabButtonPos) {
                        m_updateAddTabButtonPos();
                    }
                    if (m_projectModel && i < m_projectModel->graphs().size()) {
                        m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                    }
                    if (w) w->deleteLater();
                    if (m_consolePanel) {
                        m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
                    }
                }
            }
        }
    }
}

void SheetController::closeTabsToRight(int fromIndex)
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
                if (m_updateAddTabButtonPos) {
                    m_updateAddTabButtonPos();
                }
                if (m_projectModel && i < m_projectModel->graphs().size()) {
                    m_projectModel->removeGraph(m_projectModel->graphs()[i]);
                }
                if (w) w->deleteLater();
                if (m_consolePanel) {
                    m_consolePanel->logInfo(QString("Closed circuit sheet '%1'").arg(sheetName));
                }
            }
        }
    }
}

void SheetController::updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module)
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

    QPushButton* paramBtn = view->viewport()->findChild<QPushButton*>("moduleParamsOverlayBtn");
    if (paramBtn) {
        delete paramBtn;
    }
}

void SheetController::updateAllModuleEditorOverlays()
{
    if (!m_tabWidget) return;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) {
            updateModuleEditorOverlay(w);
        }
    }
}

void SheetController::exitModuleEditMode()
{
    if (!m_tabWidget) return;
    int idx = m_tabWidget->currentIndex();
    if (idx >= 0) {
        QWidget* w = m_tabWidget->widget(idx);
        if (w && w->property("isModuleTab").toBool()) {
            closeModuleTab(idx);
        }
    }
}

void SheetController::duplicateTab(int index, LogicElementsIDE* ui)
{
    if (!m_tabWidget || !m_projectModel || !ui) return;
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
            ui->openModuleEditor(copyDef);
            if (m_consolePanel) {
                m_consolePanel->logInfo(QString("Duplicated module '%1' as '%2'").arg(origDef->moduleName(), newName));
            }
        }
    } else {
        quintptr ptr = widget ? widget->property("nodeGraph").value<quintptr>() : 0;
        NodeGraph* srcGraph = ptr ? reinterpret_cast<NodeGraph*>(ptr) : 
            (index < m_projectModel->graphs().size() ? m_projectModel->graphs()[index] : nullptr);
        if (!srcGraph) return;

        QString newName = srcGraph->name() + " (Copy)";
        NodeGraph* dupGraph = new NodeGraph(newName, m_projectModel);

        JsonSerializer serializer(this);
        QJsonObject json = serializer.serializeGraph(srcGraph);
        serializer.deserializeGraph(dupGraph, json);

        m_projectModel->addGraph(dupGraph);
        m_projectModel->setCurrentGraph(dupGraph);

        NodeGraphicsView* view = SceneGraphBinder::createViewForGraph(dupGraph, ui);
        int tabIndex = m_tabWidget->addTab(view, newName);
        m_tabWidget->setCurrentIndex(tabIndex);
        if (m_updateAddTabButtonPos) {
            m_updateAddTabButtonPos();
        }

        ui->m_currentView = view;
        ui->m_currentScene = view ? qobject_cast<NodeGraphicsScene*>(view->scene()) : nullptr;
        if (ui->panels().palette && ui->m_currentScene) {
            ui->panels().palette->setScene(ui->m_currentScene);
        }

        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Duplicated circuit page '%1' as '%2'").arg(srcGraph->name(), newName));
        }
        ui->syncCircuitUsage();
    }
}
