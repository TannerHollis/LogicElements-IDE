#include "stdafx.h"
#include "ProjectManager.h"
#include "LogicElementsStudio.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/SceneGraphBinder.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/variables/VariableManager.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/modules/ModuleDefinition.h"
#include "src/serialization/JsonSerializer.h"
#include "src/Common.h"

#include <QtCore/QSettings>
#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QApplication>

ProjectManager::ProjectManager(LogicElementsStudio* ui, QObject* parent)
    : QObject(parent ? parent : ui)
    , m_ui(ui)
{
}

void ProjectManager::setContext(ProjectModel* projectModel,
                                JsonSerializer* serializer,
                                ConsolePanel* consolePanel,
                                QMenu* recentProjectsMenu)
{
    m_projectModel = projectModel;
    m_serializer = serializer;
    m_consolePanel = consolePanel;
    m_recentProjectsMenu = recentProjectsMenu;
}

bool ProjectManager::maybeSave()
{
    if (!m_ui) return true;
    if (qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"))) {
        return true;
    }

    if (!m_projectModel || !m_projectModel->isModified()) {
        return true;
    }

    QMessageBox::StandardButton ret = QMessageBox::warning(
        m_ui,
        QObject::tr("Unsaved Changes"),
        QObject::tr("The project has unsaved changes.\nDo you want to save your changes?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save
    );

    if (ret == QMessageBox::Save) {
        return saveProject();
    } else if (ret == QMessageBox::Cancel) {
        return false;
    }
    return true;
}

void ProjectManager::newProject()
{
    if (!m_ui) return;
    if (!maybeSave()) {
        return;
    }

    m_ui->m_propertiesPanel->clearNode();
    while (m_ui->m_tabWidget->count() > 0) {
        QWidget* w = m_ui->m_tabWidget->widget(0);
        m_ui->m_tabWidget->removeTab(0);
        delete w;
    }
    VariableManager::instance()->clearVariables();
    if (m_ui->m_variablePanel) {
        m_ui->m_variablePanel->refreshVariables();
    }
    if (m_ui->m_disasmText) {
        m_ui->m_disasmText->clear();
    }
    if (m_ui->m_consolePanel) {
        m_ui->m_consolePanel->clear();
    }
    m_ui->m_projectModel->newProject();
    if (m_ui->m_boardPanel) {
        m_ui->m_projectModel->setBoardProfile(m_ui->m_boardPanel->currentProfile());
        m_ui->m_projectModel->setTargetDevice(m_ui->m_boardPanel->currentProfile().name());
    }
    m_ui->createNewGraph();
    m_ui->m_projectModel->setModified(false);
    if (m_ui->m_projectUndoController) {
        m_ui->m_projectUndoController->reset();
    }
    m_ui->updateWindowTitle();
    m_ui->syncCircuitUsage();
    if (m_ui->m_nodePalettePanel) {
        m_ui->m_nodePalettePanel->populateNodeTree();
    }
    m_ui->m_consolePanel->logInfo("New project created.");
}

void ProjectManager::openProject()
{
    if (!m_ui) return;
    if (!maybeSave()) {
        return;
    }

    QString initialDir = lastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(m_ui, "Open Project", initialDir, "Logic Elements Project (*.lep *.json)");
    if (!fileName.isEmpty()) {
        setLastOpenLocation(fileName);
        openProjectFile(fileName);
    }
}

bool ProjectManager::openProjectFile(const QString& fileName)
{
    if (!m_ui) return false;
    if (fileName.isEmpty()) return false;
    if (!QFile::exists(fileName)) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Project file does not exist: %1").arg(fileName));
        }
        return false;
    }
    setLastOpenLocation(fileName);

    m_ui->m_propertiesPanel->clearNode();

    // Delete existing tab widgets and scenes cleanly
    while (m_ui->m_tabWidget->count() > 0) {
        QWidget* w = m_ui->m_tabWidget->widget(0);
        m_ui->m_tabWidget->removeTab(0);
        delete w;
    }

    // Clear existing graphs and variables so old ones don't remain
    m_projectModel->clearProject();
    VariableManager::instance()->clearVariables();
    if (m_ui->m_disasmText) {
        m_ui->m_disasmText->clear();
    }

    if (m_serializer && m_serializer->loadProjectFromFile(m_projectModel, fileName)) {
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Project opened: %1").arg(fileName));
        }
        m_projectModel->setProjectFilePath(fileName);
        m_projectModel->setNewProject(false);
        m_projectModel->setModified(false);

        for (NodeGraph* g : m_projectModel->graphs()) {
            NodeGraphicsView* view = SceneGraphBinder::createViewForGraph(g, m_ui);
            m_ui->m_tabWidget->addTab(view, g->name());
        }

        if (m_ui->m_tabWidget->count() > 0) {
            m_ui->m_tabWidget->setCurrentIndex(0);
            m_ui->m_currentView = qobject_cast<NodeGraphicsView*>(m_ui->m_tabWidget->currentWidget());
            m_ui->m_currentScene = m_ui->m_currentView ? qobject_cast<NodeGraphicsScene*>(m_ui->m_currentView->scene()) : nullptr;
            if (m_ui->m_nodePalettePanel) {
                m_ui->m_nodePalettePanel->setScene(m_ui->m_currentScene);
            }
            m_projectModel->setCurrentGraph(m_projectModel->graphs().first());
        } else {
            m_ui->createNewGraph();
        }
        m_ui->updateAddTabButtonPosition();

        if (m_ui->m_projectUndoController) {
            m_ui->m_projectUndoController->reset();
        }

        // Restore board profile (prefer embedded profile, fallback to user configs or built-ins)
        BoardProfile prof = m_projectModel->boardProfile();
        QString boardName = prof.name().trimmed().isEmpty() ? m_projectModel->targetDevice().trimmed() : prof.name().trimmed();
        if (!boardName.isEmpty()) {
            BoardProfile canonicalProf;
            bool foundCanonical = false;
            auto userConfigs = BoardProfile::loadUserConfigs();
            if (userConfigs.contains(boardName)) {
                canonicalProf = userConfigs[boardName];
                foundCanonical = true;
            } else {
                for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
                    if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                        it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                        canonicalProf = it.value();
                        foundCanonical = true;
                        break;
                    }
                }
            }

            if (!foundCanonical) {
                auto builtins = BoardProfile::builtinProfiles();
                if (builtins.contains(boardName)) {
                    canonicalProf = builtins[boardName];
                    foundCanonical = true;
                } else {
                    for (auto it = builtins.begin(); it != builtins.end(); ++it) {
                        if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                            it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                            canonicalProf = it.value();
                            foundCanonical = true;
                            break;
                        }
                    }
                }
            }

            if (foundCanonical) {
                if (prof.name().trimmed().isEmpty()) {
                    prof = canonicalProf;
                } else {
                    // Merge any custom nodes from canonical profile that are not yet in prof
                    for (const auto& def : canonicalProf.customNodes()) {
                        if (!prof.hasCustomNode(def.typeId)) {
                            prof.addCustomNode(def);
                        }
                    }
                }
            }
        }
        if (prof.name().trimmed().isEmpty()) {
            prof = m_ui->m_boardPanel ? m_ui->m_boardPanel->currentProfile() : BoardProfile::createDefaultSTM32();
        }

        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            prof.setPinAlias(it.key(), it.value());
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            prof.setPinDebounce(it.key(), it.value());
        }

        m_projectModel->setBoardProfile(prof);
        if (m_ui->m_boardPanel) {
            m_ui->m_boardPanel->setProfile(prof);
        }
        if (m_ui->m_boardStatusLabel) {
            m_ui->m_boardStatusLabel->setText(QString("Board: %1 | %2").arg(prof.name(), m_ui->m_comms && m_ui->m_comms->isConnected() ? "Connected" : "Disconnected"));
        }
        if (m_ui->m_propertiesPanel) {
            m_ui->m_propertiesPanel->setBoardProfile(prof);
        }
        if (m_ui->m_nodePalettePanel) {
            m_ui->m_nodePalettePanel->setBoardProfile(prof);
        }
        m_ui->syncCustomNodesFromProfile(prof);
        m_ui->synchronizeAllNodeAliases(prof);

        m_ui->updateWindowTitle();
        m_ui->syncCircuitUsage();
        addRecentProject(fileName);
        if (m_ui->m_serViewer) m_ui->m_serViewer->setProjectModel(m_projectModel);
        if (m_ui->m_eventViewer) m_ui->m_eventViewer->setProjectModel(m_projectModel);
        if (m_ui->m_variablePanel) m_ui->m_variablePanel->refreshVariables();
        return true;
    } else {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Failed to open project: %1").arg(fileName));
        }
        m_ui->createNewGraph();
        if (m_ui->m_variablePanel) m_ui->m_variablePanel->refreshVariables();
        return false;
    }
}

bool ProjectManager::saveProject()
{
    if (!m_ui) return false;
    m_ui->syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_ui->m_boardPanel) {
        m_projectModel->setBoardProfile(m_ui->m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_ui->m_boardPanel->currentProfile().name());
    }
    if (m_projectModel->isNewProject()) {
        return saveProjectAs();
    }
    bool success = m_serializer && m_serializer->saveProjectToFile(m_projectModel, m_projectModel->projectFilePath());
    if (success) {
        m_projectModel->setModified(false);
        setLastSaveLocation(m_projectModel->projectFilePath());
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Project saved: %1").arg(m_projectModel->projectFilePath()));
        }
        addRecentProject(m_projectModel->projectFilePath());
    }
    return success;
}

bool ProjectManager::saveProjectAs()
{
    if (!m_ui) return false;
    m_ui->syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_ui->m_boardPanel) {
        m_projectModel->setBoardProfile(m_ui->m_boardPanel->currentProfile());
        m_projectModel->setTargetDevice(m_ui->m_boardPanel->currentProfile().name());
    }

    QString defaultFileName = "project.lep";
    if (m_projectModel && !m_projectModel->projectFilePath().isEmpty()) {
        defaultFileName = QFileInfo(m_projectModel->projectFilePath()).fileName();
    }
    QString saveDir = lastSaveLocation();
    QString initialPath = QDir(saveDir).filePath(defaultFileName);

    QString fileName = QFileDialog::getSaveFileName(m_ui, "Save Project As", initialPath, "Logic Elements Project (*.lep)");
    if (!fileName.isEmpty()) {
        setLastSaveLocation(fileName);
        if (m_serializer && m_serializer->saveProjectToFile(m_projectModel, fileName)) {
            m_projectModel->setProjectFilePath(fileName);
            m_projectModel->setNewProject(false);
            m_projectModel->setModified(false);
            m_ui->updateWindowTitle();
            if (m_consolePanel) {
                m_consolePanel->logInfo(QString("Project saved: %1").arg(fileName));
            }
            addRecentProject(fileName);
            return true;
        }
    }
    return false;
}

// Recent projects MRU list, autosave orchestration, and location settings
// are decomposed into ProjectManager_History.cpp.
