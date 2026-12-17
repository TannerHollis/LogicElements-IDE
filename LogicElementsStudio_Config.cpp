#include "stdafx.h"
#include "LogicElementsStudio.h"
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
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QTimer>

void LogicElementsStudio::exportConfiguration()
{
    syncProjectModelFromScenes();
    if (m_exportController) {
        m_exportController->exportConfiguration();
    }
}

void LogicElementsStudio::exportCHeader()
{
    syncProjectModelFromScenes();
    if (m_latestBinary.isEmpty() || m_latestCHeader.isEmpty()) {
        compileCircuit();
    }
    if (m_exportController) {
        m_exportController->exportCHeader(m_latestCHeader);
    }
}

void LogicElementsStudio::exportDisassembly()
{
    if (m_latestBinary.isEmpty()) {
        compileCircuit();
    }
    if (m_exportController && m_disasmText) {
        m_exportController->exportDisassembly(m_disasmText->toPlainText());
    }
}

void LogicElementsStudio::importBinaryProgram(const QString& filePath)
{
    if (m_exportController) {
        QByteArray data = m_exportController->importBinaryProgram(filePath);
        if (!data.isEmpty()) {
            m_latestBinary = data;
        }
    }
}

void LogicElementsStudio::newProject()
{
    if (m_projectManager) {
        m_projectManager->newProject();
    }
}

void LogicElementsStudio::openProject()
{
    if (m_projectManager) {
        m_projectManager->openProject();
    }
}

bool LogicElementsStudio::openProjectFile(const QString& fileName)
{
    return m_projectManager ? m_projectManager->openProjectFile(fileName) : false;
}

QStringList LogicElementsStudio::recentProjects() const
{
    return m_projectManager ? m_projectManager->recentProjects() : QStringList();
}

void LogicElementsStudio::addRecentProject(const QString& filePath)
{
    if (m_projectManager) {
        m_projectManager->addRecentProject(filePath);
    }
}

void LogicElementsStudio::clearRecentProjects()
{
    if (m_projectManager) {
        m_projectManager->clearRecentProjects();
    }
}

void LogicElementsStudio::updateRecentProjectsMenu()
{
    if (m_projectManager) {
        m_projectManager->updateRecentProjectsMenu([this](const QString& path) {
            openProjectFile(path);
        });
    }
}

bool LogicElementsStudio::saveProject()
{
    return m_projectManager ? m_projectManager->saveProject() : false;
}

bool LogicElementsStudio::saveProjectAs()
{
    return m_projectManager ? m_projectManager->saveProjectAs() : false;
}

void LogicElementsStudio::openProjectSettings()
{
    syncProjectModelFromScenes();
    ProjectSettingsDialog dlg(m_projectModel, m_boardPanel->currentProfile(), this);
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, &LogicElementsStudio::onQueryBoardClicked);
    if (dlg.exec() == QDialog::Accepted) {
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
        m_projectModel->setTargetDevice(chosen.name());

        // Extract circuit designer aliases and debounces into ProjectModel
        QMap<QString, QString> aliases;
        QMap<QString, int> debounces;
        for (const auto& p : chosen.inputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
            debounces[normKey] = p.debounceMs;
        }
        for (const auto& p : chosen.outputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        for (const auto& p : chosen.analogOutputPins()) {
            QString normKey = BoardProfile::normalizeAddressKey(p.address);
            if (!p.alias.isEmpty()) aliases[normKey] = p.alias;
        }
        m_projectModel->setPinAliases(aliases);
        m_projectModel->setPinDebounceOverrides(debounces);
        m_projectModel->setBoardProfile(chosen);
        m_projectModel->setModified(true);

        m_boardPanel->setProfile(chosen);
        m_propertiesPanel->setBoardProfile(chosen);
        if (m_projectModel) {
            m_propertiesPanel->setScanRateHz(m_projectModel->scanRateHz());
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(chosen);
        }
        syncCustomNodesFromProfile(chosen);
        synchronizeAllNodeAliases(chosen);
        for (auto* view : allGraphicsViews()) {
            if (view->scene()) view->scene()->update();
            if (view->viewport()) view->viewport()->update();
        }
        m_propertiesPanel->updateProperties();

        if (m_variablePanel) {
            m_variablePanel->refreshVariables();
        }

        m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(chosen.name(), m_comms->isConnected() ? "Connected" : "Disconnected"));
        syncCircuitUsage();
        m_consolePanel->logInfo(QString("Updated target board profile to: %1").arg(chosen.name()));
    }
}

void LogicElementsStudio::openApplicationOptions(int initialTabIndex)
{
    ApplicationOptionsDialog dlg(this);
    if (initialTabIndex >= 0 && dlg.tabWidget() && initialTabIndex < dlg.tabWidget()->count()) {
        dlg.tabWidget()->setCurrentIndex(initialTabIndex);
    }
    connect(&dlg, &ApplicationOptionsDialog::optionsApplied, this, [this]() {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_projectUndoController && m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_projectUndoController->setUndoLimit(AppSettings::instance()->undoLimit());
        }
        if (m_consolePanel) {
            m_consolePanel->logInfo("Application options updated.");
        }
    });
    if (dlg.exec() == QDialog::Accepted) {
        setupAutosaveTimer();
        applyHardwareAccelerationToAllViews();
        applyGridSettingsToAllViews();
        if (m_projectUndoController && m_undoStack && m_undoStack->undoLimit() != AppSettings::instance()->undoLimit()) {
            m_projectUndoController->setUndoLimit(AppSettings::instance()->undoLimit());
        }
    }
}

void LogicElementsStudio::setupAutosaveTimer()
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

void LogicElementsStudio::performAutosave()
{
    if (m_projectManager) {
        m_projectManager->performAutosave();
    }
}

void LogicElementsStudio::loadBoardConfig(const QString& filePath)
{
    QString file = filePath;
    if (file.isEmpty()) {
        QString initialDir = BoardProfile::userConfigsDirectory();
        file = QFileDialog::getOpenFileName(this, "Load Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    }
    if (file.isEmpty()) return;

    BoardProfile prof;
    if (prof.loadFromFile(file)) {
        if (m_boardPanel) {
            m_boardPanel->setProfile(prof);
            m_boardPanel->refreshBoardSelector();
        }
        if (m_projectModel) {
            m_projectModel->setBoardProfile(prof);
            m_projectModel->setTargetDevice(prof.name());
        }
        if (m_boardStatusLabel) {
            m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(prof.name(), (m_comms && m_comms->isConnected()) ? "Connected" : "Disconnected"));
        }
        if (m_propertiesPanel) {
            m_propertiesPanel->setBoardProfile(prof);
        }
        if (m_nodePalettePanel) {
            m_nodePalettePanel->setBoardProfile(prof);
        }
        syncCustomNodesFromProfile(prof);
        synchronizeAllNodeAliases(prof);
        syncCircuitUsage();
        updateWindowTitle();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Loaded board configuration: %1 (%2)").arg(prof.name(), prof.targetArch()));
        }
    } else {
        QMessageBox::warning(this, "Load Error", "Failed to load board configuration file.");
    }
}

QString LogicElementsStudio::getLastOpenLocation() const
{
    return m_projectManager ? m_projectManager->lastOpenLocation() : AppSettings::lastOpenLocation();
}

void LogicElementsStudio::setLastOpenLocation(const QString& path)
{
    if (m_projectManager) {
        m_projectManager->setLastOpenLocation(path);
    } else {
        AppSettings::setLastOpenLocation(path);
    }
}

QString LogicElementsStudio::getLastSaveLocation() const
{
    return m_projectManager ? m_projectManager->lastSaveLocation() : AppSettings::lastSaveLocation();
}

void LogicElementsStudio::setLastSaveLocation(const QString& path)
{
    if (m_projectManager) {
        m_projectManager->setLastSaveLocation(path);
    } else {
        AppSettings::setLastSaveLocation(path);
    }
}
