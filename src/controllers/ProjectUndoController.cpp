#include "stdafx.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../panels/PropertiesPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include <QtCore/QJsonDocument>
#include <QtGui/QUndoCommand>
#include <QtGui/QUndoStack>
#include <QtWidgets/QTabWidget>

class ProjectSnapshotCommand : public QUndoCommand
{
public:
    ProjectSnapshotCommand(ProjectUndoController* controller, const QJsonObject& before, const QJsonObject& after, const QString& text)
        : QUndoCommand(text)
        , m_controller(controller)
        , m_before(before)
        , m_after(after)
    {
    }

    void undo() override { m_controller->restoreProjectSnapshot(m_before); }

    void redo() override
    {
        if (m_isFirstRedo) m_isFirstRedo = false; // the stack calls it for a change that is there already
        else m_controller->restoreProjectSnapshot(m_after);
    }

private:
    ProjectUndoController* m_controller;
    QJsonObject m_before;
    QJsonObject m_after;
    bool m_isFirstRedo = true;
};

ProjectUndoController::ProjectUndoController(ProjectModel* project, JsonSerializer* serializer, SheetController* sheets, PropertiesPanel* properties, QObject* parent)
    : QObject(parent)
    , m_projectModel(project)
    , m_serializer(serializer)
    , m_sheets(sheets)
    , m_properties(properties)
    , m_undoStack(new QUndoStack(this))
{
    m_undoStack->setUndoLimit(AppSettings::undoLimit());
}

void ProjectUndoController::attach(NodeGraphicsScene* scene)
{
    connect(scene, &NodeGraphicsScene::beforeStateModified, this, &ProjectUndoController::recordUndoPreState);
    connect(scene, &NodeGraphicsScene::stateModified, this, &ProjectUndoController::commitUndoPostState);
}

void ProjectUndoController::applyUndoLimit()
{
    if (m_undoStack->undoLimit() == AppSettings::undoLimit()) return;
    m_undoStack->clear(); // the limit can only change on an empty stack
    m_undoStack->setUndoLimit(AppSettings::undoLimit());
}

void ProjectUndoController::reset()
{
    m_undoStack->clear();
    m_pendingUndoPreState = QJsonObject();
}

QJsonObject ProjectUndoController::captureProjectSnapshot()
{
    m_sheets->syncProjectModel();
    QJsonObject snapshot = m_serializer->serializeProject(m_projectModel).object();
    snapshot.remove("created"); // the time of writing. A click that lasts into the next second isn't a change
    const QTabWidget* tabs = m_sheets->tabWidget();
    snapshot["__activeTabIndex"] = tabs->currentIndex();
    snapshot["__activeTabName"] = tabs->tabText(tabs->currentIndex());
    return snapshot;
}

void ProjectUndoController::restoreProjectSnapshot(const QJsonObject& snapshot)
{
    if (snapshot.isEmpty()) return;

    m_isRestoringUndo = true;
    m_pendingUndoPreState = QJsonObject();
    m_properties->clearNode();
    m_sheets->closeAll();
    m_projectModel->clearProject();

    QJsonObject project = snapshot;
    const int activeIndex = project.take("__activeTabIndex").toInt(0);
    const QString activeName = project.take("__activeTabName").toString();
    m_serializer->deserializeProject(m_projectModel, QJsonDocument(project));
    openRestoredSheets(activeIndex, activeName);

    emit restored();
    m_projectModel->setModified(true);
    m_isRestoringUndo = false;
}

void ProjectUndoController::openRestoredSheets(int activeIndex, const QString& activeName)
{
    if (!m_sheets->openProjectSheets()) {
        m_sheets->createSheet();
        return;
    }
    const QTabWidget* tabs = m_sheets->tabWidget();
    int index = 0;
    if (!activeName.isEmpty()) {
        while (index < tabs->count() && tabs->tabText(index) != activeName) ++index;
    } else {
        index = activeIndex;
    }
    m_sheets->makeCurrent(index >= 0 && index < tabs->count() ? index : 0);
}

void ProjectUndoController::recordUndoPreState()
{
    if (m_isRestoringUndo) return;
    if (m_pendingUndoPreState.isEmpty()) m_pendingUndoPreState = captureProjectSnapshot();
}

void ProjectUndoController::commitUndoPostState(const QString& actionName)
{
    if (m_isRestoringUndo || m_pendingUndoPreState.isEmpty()) return;
    const QJsonObject after = captureProjectSnapshot();
    if (after != m_pendingUndoPreState && !actionName.isEmpty()) {
        m_undoStack->push(new ProjectSnapshotCommand(this, m_pendingUndoPreState, after, actionName));
        m_projectModel->setModified(true); // also for what only moved
    }
    m_pendingUndoPreState = QJsonObject();
}

void ProjectUndoController::undo()
{
    if (m_undoStack->canUndo()) m_undoStack->undo();
}

void ProjectUndoController::redo()
{
    if (m_undoStack->canRedo()) m_undoStack->redo();
}
