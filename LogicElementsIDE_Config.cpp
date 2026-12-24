#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/models/ProjectModel.h"
#include "src/boards/ProjectSettingsDialog.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/VariablePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/dialogs/ApplicationOptionsDialog.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/controllers/ProjectManager.h"
#include "src/controllers/ExportController.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/comms/BoardComms.h"
#include "src/dialogs/NewProjectWizard.h"
#include "src/controllers/CompilationController.h"
#include "src/elements/LogicNodes.h"
#include "src/models/NodeGraph.h"
#include "src/modules/ModuleDefinition.h"
#include "src/settings/AppSettings.h"
#include "src/models/ProjectInfo.h"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QTimer>

void LogicElementsIDE::exportConfiguration()
{
    m_sheetController->syncProjectModel();
    if (m_exportController) {
        m_exportController->exportConfiguration();
    }
}

void LogicElementsIDE::exportCHeader()
{
    m_sheetController->syncProjectModel();
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        compileCircuit();
    }
    if (m_exportController) {
        m_exportController->exportCHeader(m_latestCHeader);
    }
}

void LogicElementsIDE::exportDisassembly()
{
    if (m_latestBinary.isEmpty()) {
        compileCircuit();
    }
    if (m_exportController && panels().disassembly) {
        m_exportController->exportDisassembly(panels().disassembly->toPlainText());
    }
}

void LogicElementsIDE::importBinaryProgram(const QString& filePath)
{
    if (m_exportController) {
        QByteArray data = m_exportController->importBinaryProgram(filePath);
        if (!data.isEmpty()) {
            m_latestBinary = data;
        }
    }
}

void LogicElementsIDE::newProject()
{
    if (!m_projectManager || !m_projectManager->maybeSave()) return;
    NewProjectWizard wizard(m_projectManager->lastSaveLocation(), this);
    if (wizard.exec() == QDialog::Accepted) m_projectManager->createProject(wizard.spec());
}

void LogicElementsIDE::openProject()
{
    if (m_projectManager) {
        m_projectManager->openProject();
    }
}

bool LogicElementsIDE::openProjectFile(const QString& fileName)
{
    return m_projectManager ? m_projectManager->openProjectFile(fileName) : false;
}

QStringList LogicElementsIDE::recentProjects() const
{
    return m_projectManager ? m_projectManager->recentProjects() : QStringList();
}

void LogicElementsIDE::addRecentProject(const QString& filePath)
{
    if (m_projectManager) {
        m_projectManager->addRecentProject(filePath);
    }
}

void LogicElementsIDE::clearRecentProjects()
{
    if (m_projectManager) {
        m_projectManager->clearRecentProjects();
    }
}

void LogicElementsIDE::updateRecentProjectsMenu()
{
    if (m_projectManager) {
        m_projectManager->updateRecentProjectsMenu([this](const QString& path) {
            openProjectFile(path);
        });
    }
}

bool LogicElementsIDE::saveProject()
{
    return m_projectManager ? m_projectManager->saveProject() : false;
}

bool LogicElementsIDE::saveProjectAs()
{
    return m_projectManager ? m_projectManager->saveProjectAs() : false;
}

void LogicElementsIDE::openProjectSettings()
{
    changeBoard();
}

BoardChange LogicElementsIDE::reviewBoardChange(const BoardProfile& to)
{
    m_sheetController->syncProjectModel();
    const BoardProfile from = panels().board->currentProfile();
    BoardChange change = BoardChange::compare(from, to);

    QList<NodeGraph*> graphs = m_projectModel->graphs();
    for (ModuleDefinition* module : m_projectModel->modules()) graphs.append(module ? module->graph() : nullptr);
    QMap<QString, int> missingPins;
    QMap<QString, int> missingElements;
    for (NodeGraph* graph : graphs) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            QString address;
            if (auto* n = qobject_cast<DigitalInputNode*>(node)) address = n->address();
            else if (auto* n = qobject_cast<DigitalOutputNode*>(node)) address = n->address();
            else if (auto* n = qobject_cast<AnalogInputNode*>(node)) address = n->address();
            else if (auto* n = qobject_cast<AnalogOutputNode*>(node)) address = n->address();
            if (!address.isEmpty() && !to.hasPin(address)) missingPins[address]++;
            const QString type = node->nodeType();
            const CustomNodeDefinition* had = from.findCustomNode(type);
            if (had) {
                const CustomNodeDefinition* has = to.findCustomNode(type);
                if (!has) missingElements[type]++;
                else if (has->functionId != had->functionId) {
                    change.problems << tr("The custom element %1 is function %2 here, but function %3 on %4.")
                                           .arg(type).arg(had->functionId).arg(has->functionId).arg(to.name());
                }
            }
        }
    }
    for (auto it = missingPins.begin(); it != missingPins.end(); ++it) {
        const QString name = from.getPinAlias(it.key());
        change.problems << tr("%1 has no pin %2%3, which %4 element%5 use%6.")
                               .arg(to.name(), it.key(), name.isEmpty() ? QString() : QString(" (%1)").arg(name))
                               .arg(it.value()).arg(it.value() == 1 ? "" : "s").arg(it.value() == 1 ? "s" : "");
    }
    for (auto it = missingElements.begin(); it != missingElements.end(); ++it) {
        change.problems << tr("%1 doesn't have the custom element %2, which is used %3 time%4.")
                               .arg(to.name(), it.key()).arg(it.value()).arg(it.value() == 1 ? "" : "s");
    }

    // What only the new board objects to: the circuit may not compile on the old one either
    if (m_compilationController) {
        const QStringList before = m_compilationController->checkBoard(from);
        for (const QString& problem : m_compilationController->checkBoard(to)) {
            if (!before.contains(problem) && !change.problems.contains(problem)) change.problems << problem;
        }
    }
    if (from.customNodes().size() && !to.customNodes().size()) {
        change.resets << tr("The custom elements of %1 leave the catalog.").arg(from.name());
    }
    return change;
}

void LogicElementsIDE::loadBoardConfig(const QString& filePath)
{
    QString file = filePath;
    if (file.isEmpty()) {
        QString initialDir = BoardProfile::userConfigsDirectory();
        file = QFileDialog::getOpenFileName(this, "Load Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    }
    if (file.isEmpty()) return;

    BoardProfile prof;
    if (prof.loadFromFile(file)) {
        changeBoard(&prof, "file");
    } else {
        QMessageBox::warning(this, "Load Error", "Failed to load board configuration file.");
    }
}

void LogicElementsIDE::changeBoard(const BoardProfile* proposed, const QString& kind)
{
    m_sheetController->syncProjectModel();
    const BoardProfile before = panels().board->currentProfile();
    ProjectSettingsDialog dlg(m_projectModel, before, this);
    dlg.setReviewer([this](const BoardProfile& to) { return reviewBoardChange(to); });
    const bool connected = m_comms && m_comms->isConnected();
    dlg.setBoardConnected(connected);
    if (connected) dlg.setLiveBoard(m_comms->lastProfile());
    if (proposed) dlg.proposeBoard(*proposed, kind);
    else if (!kind.isEmpty()) dlg.showTargetHardware();

    // Read from Board: the answer comes later
    bool asked = false;
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, [this, &asked] {
        asked = true;
        onQueryBoardClicked();
    });
    QMetaObject::Connection caps;
    if (m_comms) {
        caps = connect(m_comms, &BoardComms::capsReceived, &dlg, [&dlg, &asked](const BoardProfile& board) {
            if (asked) dlg.proposeBoard(board, "live");
            else dlg.setLiveBoard(board);
            asked = false;
        });
    }
    m_changeBoardDialog = &dlg;
    const int result = dlg.exec();
    m_changeBoardDialog = nullptr;
    disconnect(caps);
    if (result == QDialog::Accepted) {
        if (!dlg.projectName().isEmpty()) {
            m_projectModel->setProjectName(dlg.projectName());
            updateWindowTitle();
        }
        if (!dlg.projectVersion().isEmpty()) {
            m_projectModel->setProjectVersion(dlg.projectVersion());
        }
        ProjectInfo pInfo = m_projectModel->projectInfo();
        pInfo.description = dlg.projectDescription();
        m_projectModel->setProjectInfo(pInfo);

        BoardProfile chosen = dlg.selectedProfile();
        const bool changed = dlg.boardChanged();
        const BoardChange change = dlg.boardChange();
        m_projectModel->setPinAliases(dlg.nameOverrides());
        m_projectModel->setPinDebounceOverrides(dlg.debounceOverrides());
        m_projectModel->setModified(true);

        useBoard(chosen);
        if (changed) {
            m_projectManager->clearResults();
            panels().board->hideDiscoveredBanner();
            panels().console->logInfo(QString("The board of this project is now %1 (was %2).").arg(chosen.name(), before.name()));
            for (const QString& problem : change.problems) panels().console->logWarning("  " + problem);
            if (!change.problems.isEmpty()) {
                panels().console->logWarning(QString("  Change the circuit for %1 before you compile.").arg(chosen.name()));
            }
        }
        if (m_projectModel) {
            panels().properties->setScanRateHz(m_projectModel->scanRateHz());
        }
        for (auto* view : m_sheetController->views()) {
            if (view->scene()) view->scene()->update();
            if (view->viewport()) view->viewport()->update();
        }
        panels().properties->updateProperties();

        if (panels().variables) {
            panels().variables->refreshVariables();
        }

    }
}

void LogicElementsIDE::openApplicationOptions(int initialTabIndex)
{
    ApplicationOptionsDialog dlg(this);
    if (initialTabIndex >= 0 && dlg.tabWidget() && initialTabIndex < dlg.tabWidget()->count()) {
        dlg.tabWidget()->setCurrentIndex(initialTabIndex);
    }
    connect(&dlg, &ApplicationOptionsDialog::optionsApplied, this, [this]() {
        setupAutosaveTimer();
        m_canvasActionController->applyHardwareAcceleration();
        m_canvasActionController->applyGridSettings();
        if (m_projectUndoController && m_undoStack && m_undoStack->undoLimit() != AppSettings::undoLimit()) {
            m_projectUndoController->setUndoLimit(AppSettings::undoLimit());
        }
        if (panels().console) {
            panels().console->logInfo("Application options updated.");
        }
    });
    if (dlg.exec() == QDialog::Accepted) {
        setupAutosaveTimer();
        m_canvasActionController->applyHardwareAcceleration();
        m_canvasActionController->applyGridSettings();
        if (m_projectUndoController && m_undoStack && m_undoStack->undoLimit() != AppSettings::undoLimit()) {
            m_projectUndoController->setUndoLimit(AppSettings::undoLimit());
        }
    }
}

void LogicElementsIDE::setupAutosaveTimer()
{
    if (!m_autosaveTimer) {
        m_autosaveTimer = new QTimer(this);
    }
    if (m_projectManager) {
        m_projectManager->setupAutosaveTimer(m_autosaveTimer, [this]() {
            performAutosave();
        });
    }
}

void LogicElementsIDE::performAutosave()
{
    if (m_projectManager) {
        m_projectManager->performAutosave();
    }
}

QString LogicElementsIDE::getLastOpenLocation() const
{
    return m_projectManager ? m_projectManager->lastOpenLocation() : AppSettings::lastOpenLocation();
}

void LogicElementsIDE::setLastOpenLocation(const QString& path)
{
    if (m_projectManager) {
        m_projectManager->setLastOpenLocation(path);
    } else {
        AppSettings::setLastOpenLocation(path);
    }
}

QString LogicElementsIDE::getLastSaveLocation() const
{
    return m_projectManager ? m_projectManager->lastSaveLocation() : AppSettings::lastSaveLocation();
}

void LogicElementsIDE::setLastSaveLocation(const QString& path)
{
    if (m_projectManager) {
        m_projectManager->setLastSaveLocation(path);
    } else {
        AppSettings::setLastSaveLocation(path);
    }
}
