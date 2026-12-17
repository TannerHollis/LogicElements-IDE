#include "stdafx.h"
#include "LogicElementsIDE.h"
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
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QTimer>

void LogicElementsIDE::exportConfiguration()
{
    syncProjectModelFromScenes();
    if (m_exportController) {
        m_exportController->exportConfiguration();
    }
}

void LogicElementsIDE::exportCHeader()
{
    syncProjectModelFromScenes();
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
    if (m_exportController && m_disasmText) {
        m_exportController->exportDisassembly(m_disasmText->toPlainText());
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
    syncProjectModelFromScenes();
    ProjectSettingsDialog dlg(m_projectModel, m_boardPanel->currentProfile(), this);
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, &LogicElementsIDE::onQueryBoardClicked);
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
        m_projectModel->setPinAliases(dlg.nameOverrides());
        m_projectModel->setPinDebounceOverrides(dlg.debounceOverrides());
        m_projectModel->setModified(true);

        useBoard(chosen);
        if (m_projectModel) {
            m_propertiesPanel->setScanRateHz(m_projectModel->scanRateHz());
        }
        for (auto* view : allGraphicsViews()) {
            if (view->scene()) view->scene()->update();
            if (view->viewport()) view->viewport()->update();
        }
        m_propertiesPanel->updateProperties();

        if (m_variablePanel) {
            m_variablePanel->refreshVariables();
        }

        m_consolePanel->logInfo(QString("Updated target board profile to: %1").arg(chosen.name()));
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
        useBoard(prof);
        if (m_projectModel) m_projectModel->setModified(true);
        updateWindowTitle();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Loaded board configuration: %1 (%2)").arg(prof.name(), prof.targetArch()));
        }
    } else {
        QMessageBox::warning(this, "Load Error", "Failed to load board configuration file.");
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
