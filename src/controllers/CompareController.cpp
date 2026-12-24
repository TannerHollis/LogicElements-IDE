#include "stdafx.h"
#include "ModuleWorkspaceController.h"
#include "CompareController.h"
#include "ProjectUndoController.h"
#include "../../LogicElementsIDE.h"
#include "CompilationController.h"
#include "DockLayoutManager.h"
#include "ToolBarManager.h"
#include "../dialogs/CompareWindow.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeBase.h"
#include "../boards/BoardPanel.h"
#include "../settings/AppSettings.h"
#include <QtCore/QFileInfo>
#include <QtGui/QUndoStack>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>

CompareController::CompareController(LogicElementsIDE* ui)
    : QObject(ui), m_ui(ui)
{
}

ProjectSnapshot CompareController::openProject() const
{
    QJsonObject saved = m_ui->projectUndoController()->captureProjectSnapshot();
    if (!saved.contains("board_profile") && m_ui->boardPanel()) saved["board_profile"] = m_ui->boardPanel()->currentProfile().toJson(); // a new project
    ProjectSnapshot project = ProjectSnapshot::fromJson(saved);
    if (!m_ui->projectModel()->isNewProject()) project.file = QFileInfo(m_ui->projectModel()->projectFilePath()).fileName();
    return project;
}

void CompareController::chooseFile()
{
    const QString path = QFileDialog::getOpenFileName(m_ui, tr("Compare the Open Project With"), AppSettings::lastOpenLocation(), tr("Logic Elements Project (*.lep *.json)"));
    if (!path.isEmpty()) compareWithFile(path);
}

bool CompareController::compareWithFile(const QString& path, bool show)
{
    QString error;
    const ProjectSnapshot other = ProjectSnapshot::fromFile(path, &error);
    if (!other.isValid()) {
        if (show) QMessageBox::warning(m_ui, tr("Compare Projects"), tr("%1 can't be compared.\n\n%2").arg(QFileInfo(path).fileName(), error));
        return false;
    }
    if (!m_window) {
        m_window = new CompareWindow([this] { return openProject(); }, m_ui);
        connect(m_window, &CompareWindow::otherFileRequested, this, &CompareController::chooseFile);
        connect(m_window, &CompareWindow::elementClicked, this, [this](const QString& moduleId, const QString& elementId) {
            if (!jumpTo(moduleId, elementId)) m_window->say(tr("The open project doesn't have this element any more. Compare Again brings the list up to date."));
        });
        connect(m_ui->projectUndoController()->undoStack(), &QUndoStack::indexChanged, m_window, &CompareWindow::markOutdated);
    }
    m_window->compareWith(other);
    if (show) {
        m_window->show();
        m_window->raise();
        m_window->activateWindow();
    }
    return true;
}

bool CompareController::jumpTo(const QString& moduleId, const QString& elementId)
{
    QList<NodeGraph*> graphs;
    if (moduleId.isEmpty()) {
        graphs = m_ui->projectModel()->graphs();
    } else {
        ModuleDefinition* module = m_ui->projectModel()->getModule(moduleId);
        if (!module) return false;
        m_ui->moduleWorkspaceController()->openModuleEditor(module);
        graphs << module->graph();
    }
    for (const NodeGraph* graph : graphs) {
        NodeBase* node = graph ? graph->getNode(elementId) : nullptr;
        if (!node) continue;
        m_ui->moduleWorkspaceController()->navigateToNode(node);
        return true;
    }
    return false;
}
