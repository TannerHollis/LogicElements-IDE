#include "stdafx.h"
#include "CompareController.h"
#include "ProjectUndoController.h"
#include "ModuleWorkspaceController.h"
#include "../dialogs/CompareWindow.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeBase.h"
#include "../settings/AppSettings.h"
#include "../widgets/Messages.h"
#include <QtCore/QFileInfo>
#include <QtWidgets/QFileDialog>

CompareController::CompareController(QWidget* mainWindow, ProjectModel* project, ProjectUndoController* undo, ModuleWorkspaceController* modules, QObject* parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
    , m_projectModel(project)
    , m_undo(undo)
    , m_modules(modules)
{
}

ProjectSnapshot CompareController::openProject() const
{
    ProjectSnapshot project = ProjectSnapshot::fromJson(m_undo->captureState());
    project.modified = m_projectModel->projectInfo().modifiedDate;
    if (!m_projectModel->isNewProject()) project.file = QFileInfo(m_projectModel->projectFilePath()).fileName();
    return project;
}

void CompareController::chooseFile()
{
    const QString path = QFileDialog::getOpenFileName(m_mainWindow, tr("Compare the Open Project With"), AppSettings::lastOpenLocation(), tr("Logic Elements Project (*.lep *.json)"));
    if (!path.isEmpty()) compareWithFile(path);
}

bool CompareController::compareWithFile(const QString& path, bool show)
{
    QString error;
    const ProjectSnapshot other = ProjectSnapshot::fromFile(path, &error);
    if (!other.isValid()) {
        if (show) Messages::warn(m_mainWindow, tr("Compare Projects"), tr("%1 can't be compared.\n\n%2").arg(QFileInfo(path).fileName(), error));
        return false;
    }
    makeWindow();
    m_window->compareWith(other);
    if (show) showWindow();
    return true;
}

ProjectSnapshot CompareController::stateAt(const HistoryPlace& place) const
{
    const ProjectHistory& history = m_undo->history();
    ProjectSnapshot state = ProjectSnapshot::fromJson(history.stateAt(place));
    state.modified = history.timeOf(place);
    state.name = state.modified.isValid() ? tr("%1, %2").arg(history.titleOf(place), state.modified.toString("yyyy-MM-dd hh:mm:ss")) : history.titleOf(place);
    if (!m_projectModel->isNewProject()) state.file = QFileInfo(m_projectModel->projectFilePath()).fileName();
    return state;
}

bool CompareController::compareHistory(const QList<HistoryPlace>& places, bool show)
{
    const ProjectSnapshot before = stateAt(places.value(0));
    ProjectSnapshot after = places.size() > 1 ? stateAt(places[1]) : openProject();
    if (places.size() < 2) after.name = tr("Now");
    if (!before.isValid() || !after.isValid()) {
        if (show) Messages::warn(m_mainWindow, tr("Compare"), tr("The history can't be read there."));
        return false;
    }
    makeWindow();
    m_window->compareStates(before, after);
    if (show) showWindow();
    return true;
}

void CompareController::makeWindow()
{
    if (m_window) return;
    m_window = new CompareWindow([this] { return openProject(); }, m_mainWindow);
    connect(m_window, &CompareWindow::otherFileRequested, this, &CompareController::chooseFile);
    connect(m_window, &CompareWindow::elementClicked, this, [this](const QString& moduleId, const QString& elementId) {
        if (!jumpTo(moduleId, elementId)) m_window->say(tr("The open project doesn't have this element any more."));
    });
}

void CompareController::showWindow()
{
    m_window->show();
    m_window->raise();
    m_window->activateWindow();
}

void CompareController::markOutdated()
{
    if (m_window) m_window->markOutdated();
}

bool CompareController::jumpTo(const QString& moduleId, const QString& elementId)
{
    QList<NodeGraph*> graphs;
    if (moduleId.isEmpty()) {
        graphs = m_projectModel->graphs();
    } else {
        ModuleDefinition* module = m_projectModel->getModule(moduleId);
        if (!module) return false;
        m_modules->openModuleEditor(module);
        graphs << module->graph();
    }
    for (const NodeGraph* graph : graphs) {
        NodeBase* node = graph ? graph->getNode(elementId) : nullptr;
        if (!node) continue;
        m_modules->navigateToNode(node);
        return true;
    }
    return false;
}
