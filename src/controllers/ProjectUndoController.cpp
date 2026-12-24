#include "stdafx.h"
#include "ProjectUndoController.h"
#include "../../LogicElementsIDE.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/SceneGraphBinder.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../serialization/JsonSerializer.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/VariablePanel.h"
#include "../panels/ProjectTreePanel.h"
#include "../settings/AppSettings.h"
#include <QtGui/QUndoStack>
#include <QtGui/QUndoCommand>
#include <QtWidgets/QTabWidget>

class ProjectSnapshotCommand : public QUndoCommand
{
public:
    ProjectSnapshotCommand(ProjectUndoController* controller,
                           const QJsonObject& beforeState,
                           const QJsonObject& afterState,
                           const QString& actionText,
                           QUndoCommand* parent = nullptr)
        : QUndoCommand(actionText, parent)
        , m_controller(controller)
        , m_beforeState(beforeState)
        , m_afterState(afterState)
        , m_isFirstRedo(true)
    {
    }

    void undo() override
    {
        if (m_controller) {
            m_controller->restoreProjectSnapshot(m_beforeState);
        }
    }

    void redo() override
    {
        if (m_isFirstRedo) {
            m_isFirstRedo = false;
            return;
        }
        if (m_controller) {
            m_controller->restoreProjectSnapshot(m_afterState);
        }
    }

private:
    ProjectUndoController* m_controller;
    QJsonObject m_beforeState;
    QJsonObject m_afterState;
    bool m_isFirstRedo;
};

ProjectUndoController::ProjectUndoController(LogicElementsIDE* ui, QObject* parent)
    : QObject(parent ? parent : ui)
    , m_ui(ui)
{
    m_undoStack = new QUndoStack(this);
    m_undoStack->setUndoLimit(AppSettings::undoLimit());
}

void ProjectUndoController::setUndoLimit(int limit)
{
    if (m_undoStack) {
        m_undoStack->clear();
        m_undoStack->setUndoLimit(limit);
    }
}

void ProjectUndoController::reset()
{
    if (m_undoStack) {
        m_undoStack->clear();
    }
    m_pendingUndoPreState = QJsonObject();
}

QJsonObject ProjectUndoController::captureProjectSnapshot()
{
    if (!m_ui) return QJsonObject();
    m_ui->syncProjectModelFromScenes();
    if (!m_ui->m_projectModel || !m_ui->m_serializer) return QJsonObject();
    QJsonObject snapshot = m_ui->m_serializer->serializeProject(m_ui->m_projectModel).object();
    snapshot.remove("created"); // the time of writing. A click that lasts into the next second isn't a change
    if (m_ui->m_tabWidget) {
        snapshot["__activeTabIndex"] = m_ui->m_tabWidget->currentIndex();
        snapshot["__activeTabName"] = m_ui->m_tabWidget->tabText(m_ui->m_tabWidget->currentIndex());
    }
    return snapshot;
}

void ProjectUndoController::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (!m_ui || snapshot.isEmpty() || !m_ui->m_projectModel || !m_ui->m_serializer) return;

    m_isRestoringUndo = true;
    m_pendingUndoPreState = QJsonObject();

    if (m_ui->m_propertiesPanel) {
        m_ui->m_propertiesPanel->clearNode();
    }

    while (m_ui->m_tabWidget->count() > 0) {
        QWidget* w = m_ui->m_tabWidget->widget(0);
        m_ui->m_tabWidget->removeTab(0);
        delete w;
    }

    m_ui->m_projectModel->clearProject();

    QJsonObject cleanSnapshot = snapshot;
    int targetTabIndex = cleanSnapshot.value("__activeTabIndex").toInt(0);
    QString targetTabName = cleanSnapshot.value("__activeTabName").toString();
    cleanSnapshot.remove("__activeTabIndex");
    cleanSnapshot.remove("__activeTabName");

    m_ui->m_serializer->deserializeProject(m_ui->m_projectModel, QJsonDocument(cleanSnapshot));

    for (NodeGraph* g : m_ui->m_projectModel->graphs()) {
        NodeGraphicsView* view = SceneGraphBinder::createViewForGraph(g, m_ui);
        m_ui->m_tabWidget->addTab(view, g->name());
    }

    if (m_ui->m_tabWidget->count() > 0) {
        int restoredIdx = 0;
        if (!targetTabName.isEmpty()) {
            for (int i = 0; i < m_ui->m_tabWidget->count(); ++i) {
                if (m_ui->m_tabWidget->tabText(i) == targetTabName) {
                    restoredIdx = i;
                    break;
                }
            }
        } else if (targetTabIndex >= 0 && targetTabIndex < m_ui->m_tabWidget->count()) {
            restoredIdx = targetTabIndex;
        }
        m_ui->m_tabWidget->setCurrentIndex(restoredIdx);
        m_ui->m_currentView = qobject_cast<NodeGraphicsView*>(m_ui->m_tabWidget->currentWidget());
        m_ui->m_currentScene = m_ui->m_currentView ? qobject_cast<NodeGraphicsScene*>(m_ui->m_currentView->scene()) : nullptr;
        if (m_ui->m_nodePalettePanel) {
            m_ui->m_nodePalettePanel->setScene(m_ui->m_currentScene);
        }
        if (m_ui->m_projectModel->graphs().size() > restoredIdx) {
            m_ui->m_projectModel->setCurrentGraph(m_ui->m_projectModel->graphs().at(restoredIdx));
        }
    } else {
        m_ui->createNewGraph();
    }
    m_ui->updateAddTabButtonPosition();

    if (m_ui->m_variablePanel) {
        m_ui->m_variablePanel->refreshVariables();
    }
    if (m_ui->m_projectTreePanel) {
        m_ui->m_projectTreePanel->refreshTree();
    }
    m_ui->syncCircuitUsage();
    m_ui->m_projectModel->setModified(true);
    m_ui->updateWindowTitle();

    m_isRestoringUndo = false;
}

void ProjectUndoController::recordUndoPreState()
{
    if (m_isRestoringUndo) return;
    if (m_pendingUndoPreState.isEmpty()) {
        m_pendingUndoPreState = captureProjectSnapshot();
    }
}

void ProjectUndoController::commitUndoPostState(const QString& actionName)
{
    if (m_isRestoringUndo || m_pendingUndoPreState.isEmpty()) return;
    QJsonObject postState = captureProjectSnapshot();
    if (postState != m_pendingUndoPreState && !actionName.isEmpty() && m_undoStack) {
        m_undoStack->push(new ProjectSnapshotCommand(this, m_pendingUndoPreState, postState, actionName));
        if (m_ui && m_ui->m_projectModel) m_ui->m_projectModel->setModified(true); // also for what only moved
    }
    m_pendingUndoPreState = QJsonObject();
}

void ProjectUndoController::undo()
{
    if (m_undoStack && m_undoStack->canUndo()) {
        m_undoStack->undo();
    }
}

void ProjectUndoController::redo()
{
    if (m_undoStack && m_undoStack->canRedo()) {
        m_undoStack->redo();
    }
}
