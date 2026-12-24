#include "stdafx.h"
#include "ProjectManager.h"
#include "BoardController.h"
#include "CompilationController.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../boards/BoardPanel.h"
#include "../dialogs/NewProjectWizard.h"
#include "../models/ProjectInfo.h"
#include "../models/ProjectModel.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableManager.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "../widgets/Messages.h"
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QFileDialog>

ProjectManager::ProjectManager(QWidget* window, ProjectModel* project, JsonSerializer* serializer, const IdePanels& panels, SheetController* sheets,
                               ProjectUndoController* undo, BoardController* boards, CompilationController* compilation, QMenu* recentProjectsMenu, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_serializer(serializer)
    , m_panels(panels)
    , m_sheets(sheets)
    , m_undo(undo)
    , m_boards(boards)
    , m_compilation(compilation)
    , m_recentProjectsMenu(recentProjectsMenu)
    , m_autosaveTimer(new QTimer(this))
{
    connect(m_autosaveTimer, &QTimer::timeout, this, &ProjectManager::performAutosave);
    applyAutosaveSettings();
    updateRecentProjectsMenu();
    if (!m_window) return;
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) QTimer::singleShot(0, this, &ProjectManager::lookForOtherChanges);
    });
}

void ProjectManager::logInfo(const QString& message) const { if (m_panels.console) m_panels.console->logInfo(message); }
void ProjectManager::logWarning(const QString& message) const { if (m_panels.console) m_panels.console->logWarning(message); }
void ProjectManager::logError(const QString& message) const { if (m_panels.console) m_panels.console->logError(message); }

bool ProjectManager::maybeSave()
{
    if (!m_window || !m_projectModel->isModified()) return true;
    const Messages::SaveChoice choice = Messages::askToSave(m_window, QObject::tr("Unsaved Changes"),
                                                            QObject::tr("The project has unsaved changes.\nDo you want to save your changes?"));
    return choice == Messages::SaveChoice::Save ? saveProject() : choice == Messages::SaveChoice::Discard;
}

void ProjectManager::runNewProjectWizard()
{
    if (!maybeSave()) return;
    NewProjectWizard wizard(AppSettings::lastSaveLocation(), m_window);
    if (wizard.exec() == QDialog::Accepted) createProject(wizard.spec());
}

/** Takes the old project off the screen. Its graphs are still in the model */
void ProjectManager::closeProject()
{
    m_panels.properties->clearNode();
    m_sheets->closeAll();
}

void ProjectManager::newProject()
{
    if (!m_window || !maybeSave()) return;
    closeProject();
    m_projectModel->variables()->clearVariables();
    m_panels.variables->refreshVariables();
    m_panels.disassembly->clear();
    m_panels.console->clear();
    m_projectModel->newProject();
    m_compilation->clearResults();
    m_boards->useBoard(m_panels.board->currentProfile().withoutOverrides()); // the old project may have named its pins
    m_sheets->createSheet();
    m_projectModel->setModified(false);
    m_undo->reset();
    emit projectChanged();
    m_compilation->syncCircuitUsage();
    m_panels.palette->populateNodeTree();
    logInfo("New project created.");
}

bool ProjectManager::createProject(const NewProjectSpec& spec)
{
    if (!m_window || spec.filePath().isEmpty()) return false;
    const bool fromTemplate = spec.start != NewProjectSpec::Start::Blank && openTemplate(spec);
    if (!fromTemplate) {
        m_projectModel->setModified(false); // the caller has asked about the old one
        newProject();
    }
    takeInfo(spec);
    m_boards->useBoard(fromTemplate ? spec.board : spec.board.withoutOverrides());
    if (spec.keepBoard && !BoardProfile::saveUserConfig(spec.board.withoutOverrides())) {
        logWarning(QString("Couldn't keep %1 in your configs.").arg(spec.board.name()));
    }

    QDir().mkpath(spec.folder);
    m_projectModel->setProjectFilePath(spec.filePath());
    m_projectModel->setNewProject(false);
    m_undo->reset(); // its history starts here, and not with the template
    const bool saved = saveProject();
    if (!saved) {
        m_projectModel->setNewProject(true); // Save asks where, then
        logError(QString("Couldn't save the new project as %1.").arg(spec.filePath()));
    }
    emit projectChanged();
    logInfo(QString("New project %1 for %2.").arg(spec.name, spec.board.name()));
    return saved;
}

bool ProjectManager::openTemplate(const NewProjectSpec& spec)
{
    const QStringList recent = recentProjects(); // a template is not something that the user worked on
    if (!openProjectFile(spec.templatePath)) return false;
    AppSettings::ofThisComputer().setValue("recentProjects", recent);
    m_compilation->clearResults();
    const QString madeFor = m_projectModel->boardProfile().name();
    if (!madeFor.isEmpty() && madeFor != spec.board.name()) {
        logWarning(QString("%1 was made for %2. Check its pins and elements on %3.")
                       .arg(QFileInfo(spec.templatePath).fileName(), madeFor, spec.board.name()));
    }
    return true;
}

void ProjectManager::takeInfo(const NewProjectSpec& spec)
{
    ProjectInfo info = m_projectModel->projectInfo();
    info.name = spec.name;
    info.description = spec.description;
    info.author = spec.author;
    info.site = spec.site;
    info.version = spec.version;
    info.scanRateHz = spec.scanRateHz;
    info.createdDate = info.modifiedDate = QDateTime::currentDateTime();
    m_projectModel->setProjectInfo(info);
}

void ProjectManager::openProject()
{
    if (!m_window || !maybeSave()) return;
    const QString fileName = QFileDialog::getOpenFileName(m_window, "Open Project", AppSettings::lastOpenLocation(), "Logic Elements Project (*.lep *.json)");
    if (!fileName.isEmpty()) openProjectFile(fileName);
}

bool ProjectManager::openProjectFile(const QString& fileName)
{
    if (!m_window || fileName.isEmpty()) return false;
    if (!QFile::exists(fileName)) {
        logError(QString("Project file does not exist: %1").arg(fileName));
        return false;
    }
    AppSettings::setLastOpenLocation(fileName);

    closeProject();
    m_projectModel->clearProject();
    m_projectModel->variables()->clearVariables();
    m_panels.disassembly->clear();
    QString error = tr("This isn't a project file.");
    const QJsonDocument file = JsonSerializer::readFile(fileName, &error);
    if (file.isNull() || !m_serializer->deserializeProject(m_projectModel, file)) {
        logError(QString("Failed to open project: %1 (%2)").arg(fileName, error));
        m_sheets->createSheet();
        m_panels.variables->refreshVariables();
        m_undo->reset();
        return false;
    }
    logInfo(QString("Project opened: %1").arg(fileName));
    m_projectModel->setProjectFilePath(fileName);
    m_projectModel->setNewProject(false);
    showOpenedProject(file.object());
    addRecentProject(fileName);
    rememberFile(fileName);
    m_projectModel->setModified(false); // last, because making the sheets and setting the board count as changes
    return true;
}

void ProjectManager::showOpenedProject(const QJsonObject& file)
{
    if (m_sheets->openProjectSheets()) m_sheets->makeCurrent(0);
    else m_sheets->createSheet();

    // Loading has found the board, with the names that the project gives its pins
    BoardProfile board = m_projectModel->boardProfile();
    if (board.name().trimmed().isEmpty()) board = m_panels.board->currentProfile().withoutOverrides();
    m_boards->useBoard(board);
    m_undo->open(file);
    m_compilation->syncCircuitUsage();
    m_panels.variables->refreshVariables();
    emit projectChanged();
}

/** Brings the project up to date with the sheets, the variables and the board on the screen */
void ProjectManager::collectForSaving()
{
    m_sheets->syncProjectModel();
    m_projectModel->variables()->saveVariables();
    m_projectModel->setBoardProfile(m_panels.board->currentProfile());
    m_projectModel->setTargetDevice(m_panels.board->currentProfile().name());
}

bool ProjectManager::write(const QString& fileName, const QJsonObject& file)
{
    QString error;
    if (JsonSerializer::writeFile(fileName, QJsonDocument(file), &error)) return true;
    logError(QString("Couldn't save %1: %2").arg(fileName, error));
    Messages::error(m_window, tr("Save Project"), tr("%1 couldn't be saved.\n\n%2\n\nThe project is still open. Save As... can save it somewhere else.")
                                                      .arg(QDir::toNativeSeparators(fileName), error));
    return false;
}

bool ProjectManager::writeTo(const QString& fileName)
{
    QJsonObject file = m_serializer->serializeProject(m_projectModel).object();
    ProjectHistory history = m_undo->historyFor(file);
    history.addMark(QDateTime::currentDateTime(), AppSettings::userName());
    file["history"] = history.toJson();
    if (!write(fileName, file)) return false;
    m_undo->saved(history);
    rememberFile(fileName);
    m_projectModel->setProjectFilePath(fileName);
    m_projectModel->setNewProject(false);
    m_projectModel->setModified(false);
    AppSettings::setLastSaveLocation(fileName);
    logInfo(QString("Project saved: %1").arg(fileName));
    addRecentProject(fileName);
    return true;
}

bool ProjectManager::saveProject()
{
    if (!m_window) return false;
    if (m_projectModel->isNewProject()) return saveProjectAs();
    if (isChangedByOthers()) {
        const QString again = tr("Open the New Version"), other = tr("Save As..."), replace = tr("Replace It");
        const QString choice = Messages::ask(m_window, {Messages::Icon::Warning, tr("Save Project"),
                                                        tr("Something else has changed %1 since you opened it, such as an AI agent or another computer.").arg(QFileInfo(m_filePath).fileName()),
                                                        {again, other, replace, "Cancel"}, other,
                                                        tr("Replacing it loses those changes. Opening the new version loses yours since the last save. "
                                                           "Save yours under another name to keep both, and compare them with File > Compare With.")});
        if (choice == again) openAgain();
        if (choice == other) return saveProjectAs();
        if (choice != replace) return false;
    }
    collectForSaving();
    return writeTo(m_projectModel->projectFilePath());
}

bool ProjectManager::saveProjectAs()
{
    if (!m_window) return false;
    collectForSaving();
    const QString current = m_projectModel->projectFilePath();
    const QString proposed = QDir(AppSettings::lastSaveLocation()).filePath(current.isEmpty() ? QString("project.lep") : QFileInfo(current).fileName());
    const QString fileName = QFileDialog::getSaveFileName(m_window, "Save Project As", proposed, "Logic Elements Project (*.lep)");
    if (fileName.isEmpty()) return false;
    AppSettings::setLastSaveLocation(fileName); // also if it fails, for the next try
    if (!writeTo(fileName)) return false;
    emit projectChanged();
    return true;
}

void ProjectManager::saveWithoutHistory()
{
    const QString name = m_projectModel->isNewProject() ? QString("project") : QFileInfo(m_projectModel->projectFilePath()).completeBaseName();
    const QString proposed = QDir(AppSettings::lastSaveLocation()).filePath(tr("%1 (without history).lep").arg(name));
    const QString fileName = QFileDialog::getSaveFileName(m_window, tr("Save a Copy Without History"), proposed, tr("Logic Elements Project (*.lep)"));
    if (!fileName.isEmpty()) saveCopyWithoutHistory(fileName);
}

bool ProjectManager::saveCopyWithoutHistory(const QString& fileName)
{
    collectForSaving();
    if (!write(fileName, m_serializer->serializeProject(m_projectModel).object())) return false;
    logInfo(QString("Saved a copy without history: %1").arg(fileName));
    return true;
}

// The recent projects, the autosave, and changes that something else makes to the file are in ProjectManager_History.cpp.
