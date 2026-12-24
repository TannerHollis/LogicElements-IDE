#include "stdafx.h"
#include "ProjectManager.h"
#include "LogicElementsIDE.h"
#include "DockLayoutManager.h"
#include "ToolBarManager.h"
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
#include "src/controllers/CompilationController.h"
#include "src/dialogs/NewProjectWizard.h"
#include "../models/ProjectInfo.h"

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

ProjectManager::ProjectManager(LogicElementsIDE* ui, QObject* parent)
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

    m_ui->panels().properties->clearNode();
    while (m_ui->m_tabWidget->count() > 0) {
        QWidget* w = m_ui->m_tabWidget->widget(0);
        m_ui->m_tabWidget->removeTab(0);
        delete w;
    }
    VariableManager::instance()->clearVariables();
    if (m_ui->panels().variables) {
        m_ui->panels().variables->refreshVariables();
    }
    if (m_ui->panels().disassembly) {
        m_ui->panels().disassembly->clear();
    }
    if (m_ui->panels().console) {
        m_ui->panels().console->clear();
    }
    m_ui->m_projectModel->newProject();
    clearResults();
    if (m_ui->panels().board) {
        m_ui->useBoard(m_ui->panels().board->currentProfile().withoutOverrides()); // the old project may have named its pins
    }
    m_ui->createNewGraph();
    m_ui->m_projectModel->setModified(false);
    if (m_ui->m_projectUndoController) {
        m_ui->m_projectUndoController->reset();
    }
    m_ui->updateWindowTitle();
    m_ui->syncCircuitUsage();
    if (m_ui->panels().palette) {
        m_ui->panels().palette->populateNodeTree();
    }
    m_ui->panels().console->logInfo("New project created.");
}

void ProjectManager::clearResults()
{
    // Nothing of the last project may be uploaded or shown as this one's
    m_ui->m_latestBinary.clear();
    m_ui->m_latestCHeader.clear();
    if (m_ui->m_compilationController) {
        m_ui->m_compilationController->clearLatestBinary();
        m_ui->m_compilationController->clearLatestCHeader();
    }
    if (m_ui->m_projectModel) m_ui->m_projectModel->setCompileStats({});
    if (m_ui->panels().board) m_ui->panels().board->clearResults();
}

bool ProjectManager::createProject(const NewProjectSpec& spec)
{
    if (!m_ui || spec.filePath().isEmpty()) return false;
    bool blank = spec.start == NewProjectSpec::Start::Blank;
    if (!blank) {
        const QStringList recent = recentProjects(); // a template is not something that the user worked on
        if (openProjectFile(spec.templatePath)) {
            QSettings("LogicElements", "LogicElementsIDE").setValue("recentProjects", recent);
            clearResults();
            const QString madeFor = m_projectModel->boardProfile().name();
            if (!madeFor.isEmpty() && madeFor != spec.board.name() && m_consolePanel) {
                m_consolePanel->logWarning(QString("%1 was made for %2. Check its pins and elements on %3.")
                                           .arg(QFileInfo(spec.templatePath).fileName(), madeFor, spec.board.name()));
            }
        } else {
            blank = true;
        }
    }
    if (blank) {
        m_projectModel->setModified(false); // the caller has asked about the old one
        newProject();
    }

    ProjectInfo info = m_projectModel->projectInfo();
    info.name = spec.name;
    info.description = spec.description;
    info.author = spec.author;
    info.site = spec.site;
    info.version = spec.version;
    info.scanRateHz = spec.scanRateHz;
    info.createdDate = info.modifiedDate = QDateTime::currentDateTime();
    m_projectModel->setProjectInfo(info);
    m_ui->useBoard(blank ? spec.board.withoutOverrides() : spec.board);

    if (spec.keepBoard && !BoardProfile::saveUserConfig(spec.board.withoutOverrides()) && m_consolePanel) {
        m_consolePanel->logWarning(QString("Couldn't keep %1 in your configs.").arg(spec.board.name()));
    }

    QDir().mkpath(spec.folder);
    m_projectModel->setProjectFilePath(spec.filePath());
    m_projectModel->setNewProject(false);
    const bool saved = saveProject();
    if (!saved) {
        m_projectModel->setNewProject(true); // Save asks where, then
        if (m_consolePanel) m_consolePanel->logError(QString("Couldn't save the new project as %1.").arg(spec.filePath()));
    }
    if (m_ui->m_projectUndoController) m_ui->m_projectUndoController->reset();
    m_ui->updateWindowTitle();
    if (m_consolePanel) m_consolePanel->logInfo(QString("New project %1 for %2.").arg(spec.name, spec.board.name()));
    return saved;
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

    m_ui->panels().properties->clearNode();

    // Delete existing tab widgets and scenes cleanly
    while (m_ui->m_tabWidget->count() > 0) {
        QWidget* w = m_ui->m_tabWidget->widget(0);
        m_ui->m_tabWidget->removeTab(0);
        delete w;
    }

    // Clear existing graphs and variables so old ones don't remain
    m_projectModel->clearProject();
    VariableManager::instance()->clearVariables();
    if (m_ui->panels().disassembly) {
        m_ui->panels().disassembly->clear();
    }

    if (m_serializer && m_serializer->loadProjectFromFile(m_projectModel, fileName)) {
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Project opened: %1").arg(fileName));
        }
        m_projectModel->setProjectFilePath(fileName);
        m_projectModel->setNewProject(false);

        for (NodeGraph* g : m_projectModel->graphs()) {
            NodeGraphicsView* view = SceneGraphBinder::createViewForGraph(g, m_ui);
            m_ui->m_tabWidget->addTab(view, g->name());
        }

        if (m_ui->m_tabWidget->count() > 0) {
            m_ui->m_tabWidget->setCurrentIndex(0);
            m_ui->m_currentView = qobject_cast<NodeGraphicsView*>(m_ui->m_tabWidget->currentWidget());
            m_ui->m_currentScene = m_ui->m_currentView ? qobject_cast<NodeGraphicsScene*>(m_ui->m_currentView->scene()) : nullptr;
            if (m_ui->panels().palette) {
                m_ui->panels().palette->setScene(m_ui->m_currentScene);
            }
            m_projectModel->setCurrentGraph(m_projectModel->graphs().first());
        } else {
            m_ui->createNewGraph();
        }
        m_ui->updateAddTabButtonPosition();

        if (m_ui->m_projectUndoController) {
            m_ui->m_projectUndoController->reset();
        }

        // Loading has found the board, with the names that the project gives its pins
        BoardProfile prof = m_projectModel->boardProfile();
        if (prof.name().trimmed().isEmpty()) {
            prof = (m_ui->panels().board ? m_ui->panels().board->currentProfile() : BoardProfile::createDefaultSTM32()).withoutOverrides();
        }

        m_ui->useBoard(prof);

        m_ui->updateWindowTitle();
        m_ui->syncCircuitUsage();
        addRecentProject(fileName);
        if (m_ui->m_serViewer) m_ui->m_serViewer->setProjectModel(m_projectModel);
        if (m_ui->m_eventViewer) m_ui->m_eventViewer->setProjectModel(m_projectModel);
        if (m_ui->panels().variables) m_ui->panels().variables->refreshVariables();
        m_projectModel->setModified(false); // last, because making the sheets and setting the board count as changes
        return true;
    } else {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Failed to open project: %1").arg(fileName));
        }
        m_ui->createNewGraph();
        if (m_ui->panels().variables) m_ui->panels().variables->refreshVariables();
        return false;
    }
}

bool ProjectManager::saveProject()
{
    if (!m_ui) return false;
    m_ui->syncProjectModelFromScenes();
    VariableManager::instance()->saveVariables();
    if (m_ui->panels().board) {
        m_projectModel->setBoardProfile(m_ui->panels().board->currentProfile());
        m_projectModel->setTargetDevice(m_ui->panels().board->currentProfile().name());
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
    if (m_ui->panels().board) {
        m_projectModel->setBoardProfile(m_ui->panels().board->currentProfile());
        m_projectModel->setTargetDevice(m_ui->panels().board->currentProfile().name());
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
