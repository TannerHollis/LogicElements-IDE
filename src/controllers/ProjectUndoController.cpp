#include "stdafx.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../panels/PropertiesPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableManager.h"
#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtWidgets/QTabWidget>

ProjectUndoController::ProjectUndoController(ProjectModel* project, JsonSerializer* serializer, SheetController* sheets, PropertiesPanel* properties, QObject* parent)
    : QObject(parent)
    , m_projectModel(project)
    , m_serializer(serializer)
    , m_sheets(sheets)
    , m_properties(properties)
{
}

void ProjectUndoController::attach(NodeGraphicsScene* scene)
{
    connect(scene, &NodeGraphicsScene::beforeStateModified, this, &ProjectUndoController::recordUndoPreState);
    connect(scene, &NodeGraphicsScene::stateModified, this, &ProjectUndoController::commitUndoPostState);
}

QString ProjectUndoController::undoText() const
{
    return canUndo() ? m_history.steps().at(m_history.index() - 1).action : QString();
}

QString ProjectUndoController::redoText() const
{
    return canRedo() ? m_history.steps().at(m_history.index()).action : QString();
}

QJsonObject ProjectUndoController::captureState()
{
    m_sheets->syncProjectModel();
    return ProjectHistory::stateOf(m_serializer->serializeProject(m_projectModel).object());
}

// --- Writing the history

HistoryStep ProjectUndoController::stepNow(const QString& action) const
{
    const QTabWidget* tabs = m_sheets->tabWidget();
    return {0, action, QDateTime::currentDateTime(), AppSettings::userName(), tabs->tabText(tabs->currentIndex())};
}

void ProjectUndoController::recordOtherChanges()
{
    if (m_isRestoring || m_isRecording) return;
    const QJsonObject now = captureState();
    if (now == m_history.state()) return;
    m_history.addStep(stepNow(tr("Change Settings")), now, AppSettings::undoLimit());
    emit historyChanged();
}

void ProjectUndoController::recordUndoPreState()
{
    if (m_isRestoring || m_isRecording) return;
    recordOtherChanges();
    m_isRecording = true;
}

void ProjectUndoController::commitUndoPostState(const QString& actionName)
{
    if (m_isRestoring || !m_isRecording) return;
    m_isRecording = false;
    const QJsonObject now = captureState();
    if (now == m_history.state() || actionName.isEmpty()) return;
    m_history.addStep(stepNow(actionName), now, AppSettings::undoLimit());
    m_projectModel->setModified(true); // also for what only moved
    emit historyChanged();
}

void ProjectUndoController::setNote(int mark, const QString& note)
{
    m_history.setNote(mark, note);
    m_projectModel->setModified(true);
    emit historyChanged();
}

// --- Going back and forward

// Each of these first writes down what isn't in the history yet, so that it isn't lost

void ProjectUndoController::undo()
{
    recordOtherChanges();
    if (canUndo()) moveTo({HistoryPlace::Kind::Step, m_history.index() - 1});
}

void ProjectUndoController::redo()
{
    recordOtherChanges();
    if (canRedo()) moveTo({HistoryPlace::Kind::Step, m_history.index() + 1});
}

void ProjectUndoController::goTo(const HistoryPlace& place)
{
    recordOtherChanges();
    const bool isThere = place.isMark() || place.index <= m_history.steps().size(); // what was undone may be gone now
    if (isThere) moveTo(place);
}

void ProjectUndoController::moveTo(const HistoryPlace& place)
{
    const int from = m_history.index(), to = m_history.indexOf(place);
    if (to == from) return;
    if (to >= 0) {
        if (!m_history.goTo(to)) return lose(tr("a step can't be read"));
        // Where the last step was done that this went through
        show(m_history.state(), m_history.steps().at(to < from ? to : to - 1).sheet);
    } else { // no steps lead to this save any more, so going there is a new one, after all others
        const QJsonObject state = m_history.stateAt(place);
        if (state.isEmpty() || !m_history.goTo(int(m_history.steps().size()))) return lose(tr("a save can't be read"));
        const QString when = m_history.timeOf(place).toString("yyyy-MM-dd hh:mm");
        m_history.addStep(stepNow(tr("Go Back to the Save of %1").arg(when)), state, AppSettings::undoLimit());
        show(state, QString());
    }
    m_history.settle(captureState());
    emit historyChanged();
}

void ProjectUndoController::lose(const QString& why)
{
    emit historyLost(why);
    reset();
}

void ProjectUndoController::show(const QJsonObject& state, const QString& sheet)
{
    m_isRestoring = true;
    m_isRecording = false;
    m_properties->clearNode();
    m_sheets->closeAll();

    const ProjectInfo info = m_projectModel->projectInfo();
    const CompileStats stats = m_projectModel->compileStats();
    m_projectModel->clearProject();
    m_projectModel->variables()->clearVariables();
    m_serializer->deserializeProject(m_projectModel, QJsonDocument(state));
    m_projectModel->setCompileStats(stats);
    ProjectInfo restoredInfo = m_projectModel->projectInfo();
    restoredInfo.keepWhatFilesLack(info);
    m_projectModel->setProjectInfo(restoredInfo);
    openRestoredSheets(sheet);

    emit restored();
    m_projectModel->setModified(true);
    m_isRestoring = false;
}

void ProjectUndoController::openRestoredSheets(const QString& front)
{
    if (!m_sheets->openProjectSheets()) {
        m_sheets->createSheet();
        return;
    }
    const QTabWidget* tabs = m_sheets->tabWidget();
    int index = 0;
    while (index < tabs->count() && tabs->tabText(index) != front) ++index;
    m_sheets->makeCurrent(index < tabs->count() ? index : 0);
}

// --- With the project file

void ProjectUndoController::reset()
{
    m_history = ProjectHistory(captureState());
    m_isRecording = false;
    emit historyChanged();
}

void ProjectUndoController::open(const QJsonObject& file)
{
    const QJsonObject state = ProjectHistory::stateOf(file);
    QString error;
    m_history = file.contains("history") ? ProjectHistory::fromJson(file["history"].toObject(), state, &error) : ProjectHistory(state);
    if (!error.isEmpty()) emit historyLost(error);
    if (m_history.marks().isEmpty()) m_history.addMark(QDateTime::fromString(file["created"].toString(), Qt::ISODate), {}); // it was saved then
    m_history.settle(captureState());
    m_isRecording = false;
    emit historyChanged();
}

ProjectHistory ProjectUndoController::historyFor(const QJsonObject& project) const
{
    ProjectHistory history = m_history;
    const QJsonObject state = ProjectHistory::stateOf(project);
    if (state != history.state()) history.addStep(stepNow(tr("Change Settings")), state, AppSettings::undoLimit());
    return history;
}

void ProjectUndoController::saved(const ProjectHistory& history)
{
    m_history = history;
    emit historyChanged();
}
