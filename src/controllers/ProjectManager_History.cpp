#include "stdafx.h"
#include "ProjectManager.h"
#include "ProjectUndoController.h"
#include "SheetController.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../widgets/Messages.h"
#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTabWidget>
#include <algorithm>

QStringList ProjectManager::recentProjects() const
{
    QSettings settings = AppSettings::ofThisComputer();
    return settings.value("recentProjects").toStringList();
}

void ProjectManager::addRecentProject(const QString& filePath)
{
    if (filePath.trimmed().isEmpty()) return;
    const QString path = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    QStringList files = recentProjects();
    files.removeAll(path);
    files.prepend(path);

    QSettings settings = AppSettings::ofThisComputer();
    settings.setValue("recentProjects", files.mid(0, MAX_RECENT_PROJECTS));
    settings.setValue("lastProject", path);
    updateRecentProjectsMenu();
}

void ProjectManager::clearRecentProjects()
{
    QSettings settings = AppSettings::ofThisComputer();
    settings.remove("recentProjects");
    settings.remove("lastProject");
    updateRecentProjectsMenu();
}

void ProjectManager::updateRecentProjectsMenu()
{
    if (!m_recentProjectsMenu) return;
    m_recentProjectsMenu->clear();
    const QStringList files = recentProjects();
    if (files.isEmpty()) {
        m_recentProjectsMenu->addAction("No Recent Projects")->setEnabled(false);
        return;
    }
    for (int i = 0; i < files.size(); ++i) {
        const QString& path = files.at(i);
        QAction* action = m_recentProjectsMenu->addAction(QString("&%1. %2").arg(i + 1).arg(QFileInfo(path).fileName()));
        action->setToolTip(path);
        action->setStatusTip(path);
        connect(action, &QAction::triggered, this, [this, path] {
            if (maybeSave()) openProjectFile(path);
        });
    }
    m_recentProjectsMenu->addSeparator();
    connect(m_recentProjectsMenu->addAction("Clear Recent Projects"), &QAction::triggered, this, &ProjectManager::clearRecentProjects);
}

void ProjectManager::applyAutosaveSettings()
{
    if (AppSettings::autosaveEnabled()) m_autosaveTimer->start(AppSettings::autosaveIntervalMinutes() * 60 * 1000);
    else m_autosaveTimer->stop();
}

bool ProjectManager::hasContent() const
{
    QList<NodeGraph*> graphs = m_projectModel->graphs();
    for (const ModuleDefinition* module : m_projectModel->modules()) graphs.append(module ? module->graph() : nullptr);
    return std::any_of(graphs.cbegin(), graphs.cend(), [](const NodeGraph* graph) { return graph && !graph->nodes().isEmpty(); });
}

bool ProjectManager::performAutosave()
{
    if (!m_projectModel || !AppSettings::autosaveEnabled() || !hasContent()) return false;

    static const QRegularExpression invalidChars(R"([<>:"/\\|?*])");
    QString name = m_projectModel->projectName().trimmed();
    if (name.isEmpty()) name = "Untitled";
    name.replace(invalidChars, "_");
    const QString fileName = QString("%1_autosave_%2.leproj").arg(name, QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss"));
    QJsonObject file = m_serializer->serializeProject(m_projectModel).object();
    if (m_undo) file["history"] = m_undo->historyFor(file).toJson();
    QString error;
    if (!JsonSerializer::writeFile(QDir(AppSettings::autosavesDirectory()).filePath(fileName), QJsonDocument(file), &error)) {
        logError(QString("Couldn't autosave the project: %1").arg(error));
        return false;
    }

    const int purged = AppSettings::pruneAutosaves();
    logInfo(QString("Autosaved project to %1").arg(fileName) + (purged > 0 ? QString(" (purged %1 older autosave(s))").arg(purged) : QString()));
    return true;
}

// --- Changes that something else makes to the file

namespace {

QByteArray checkOf(const QString& fileName)
{
    QFile file(fileName);
    return file.open(QIODevice::ReadOnly) ? QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha1) : QByteArray();
}

} // namespace

void ProjectManager::rememberFile(const QString& fileName)
{
    m_filePath = fileName;
    m_fileTime = QFileInfo(fileName).lastModified();
    m_fileCheck = checkOf(fileName);
}

bool ProjectManager::isChangedByOthers() const
{
    if (m_projectModel->isNewProject() || m_filePath.isEmpty() || m_filePath != m_projectModel->projectFilePath()) return false;
    const QFileInfo file(m_filePath);
    if (!file.exists() || file.lastModified() == m_fileTime) return false;
    const QByteArray now = checkOf(m_filePath); // a backup or a cloud folder can touch a file without changing it
    return !now.isEmpty() && now != m_fileCheck;
}

void ProjectManager::lookForOtherChanges()
{
    if (m_projectModel->isModified() || QApplication::activeModalWidget() || !isChangedByOthers()) return;
    const QByteArray now = checkOf(m_filePath);
    if (now == m_declined) return; // it asks once for each change. Saving asks again
    m_declined = now;
    const QString name = QFileInfo(m_filePath).fileName();
    if (Messages::askYesNo(m_window, tr("Project Changed"), tr("Something else has changed %1, such as an AI agent or another computer.\n\nOpen the new version? The History tab shows what was done.").arg(name), "Yes")) openAgain();
}

void ProjectManager::openAgain()
{
    const QTabWidget* tabs = m_sheets->tabWidget();
    const QString sheet = tabs->tabText(tabs->currentIndex());
    if (!openProjectFile(m_filePath)) return;
    for (int i = 0; i < tabs->count(); ++i) {
        if (tabs->tabText(i) == sheet) m_sheets->makeCurrent(i);
    }
    m_projectModel->setModified(false);
}
