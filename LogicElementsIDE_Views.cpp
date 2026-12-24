#include "stdafx.h"
#include "src/elements/ElementSpec.h"
#include "LogicElementsIDE.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/CompilationController.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/SceneGraphBinder.h"
#include "src/panels/PropertiesPanel.h"
#include "src/boards/BoardPanel.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/nodes/NodeBase.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/OverlayModeController.h"
#include "src/settings/AppSettings.h"
#include "src/canvas/OverlayMode.h"
#include <QtWidgets/QLabel>
#include <QtCore/QTimer>

void LogicElementsIDE::navigateToNode(NodeBase* targetNode)
{
    if (!targetNode) return;

    // 1. Search existing open tabs
    for (int i = 0; i < tabWidget()->count(); ++i) {
        QWidget* w = tabWidget()->widget(i);
        NodeGraphicsView* view = SheetController::viewIn(w);
        if (view && view->scene() == targetNode->scene()) {
            tabWidget()->setCurrentIndex(i);
            targetNode->scene()->clearSelection();
            targetNode->setSelected(true);
            view->centerOn(targetNode);
            panels().properties->setNode(targetNode);
            if (m_toolBarManager->statusLabel()) {
                m_toolBarManager->statusLabel()->setText(QString("Navigated to tag '%1' in tab '%2'").arg(targetNode->title(), tabWidget()->tabText(i)));
            }
            return;
        }
    }

    // 2. Search un-opened module definitions in the project
    if (m_projectModel) {
        for (ModuleDefinition* modDef : m_projectModel->modules()) {
            if (modDef && modDef->graph() && modDef->graph()->nodes().contains(targetNode)) {
                openModuleEditor(modDef);
                QWidget* w = tabWidget()->currentWidget();
                NodeGraphicsView* view = SheetController::viewIn(w);
                if (view && targetNode->scene()) {
                    targetNode->scene()->clearSelection();
                    targetNode->setSelected(true);
                    view->centerOn(targetNode);
                    panels().properties->setNode(targetNode);
                }
                if (m_toolBarManager->statusLabel()) {
                    m_toolBarManager->statusLabel()->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(modDef->moduleName(), targetNode->title()));
                }
                return;
            }
        }
    }
}

void LogicElementsIDE::openSerViewer()
{
    if (!m_serViewer) {
        m_serViewer = new LogicElements::SerViewerDialog(this, m_comms, m_projectModel);
        m_serViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilationController->serPrograms();
        });
    } else {
        m_serViewer->setBoardComms(m_comms);
        m_serViewer->setProjectModel(m_projectModel);
    }
    m_serViewer->show();
    m_serViewer->raise();
    m_serViewer->activateWindow();
}

void LogicElementsIDE::openEventViewer()
{
    if (!m_eventViewer) {
        m_eventViewer = new LogicElements::EventViewerDialog(this, m_comms, m_projectModel);
        m_eventViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilationController->recordedLevels();
        });
    } else {
        m_eventViewer->setBoardComms(m_comms);
        m_eventViewer->setProjectModel(m_projectModel);
    }
    m_eventViewer->show();
    m_eventViewer->raise();
    m_eventViewer->activateWindow();
}
