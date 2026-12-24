#include "stdafx.h"
#include "ProjectManager.h"
#include "ProjectUndoController.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QMenu>
#include <algorithm>

QStringList ProjectManager::recentProjects() const
{
    QSettings settings("LogicElements", "LogicElementsIDE");
    return settings.value("recentProjects").toStringList();
}

void ProjectManager::addRecentProject(const QString& filePath)
{
    if (filePath.trimmed().isEmpty()) return;
    const QString path = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    QStringList files = recentProjects();
    files.removeAll(path);
    files.prepend(path);

    QSettings settings("LogicElements", "LogicElementsIDE");
    settings.setValue("recentProjects", files.mid(0, MAX_RECENT_PROJECTS));
    settings.setValue("lastProject", path);
    updateRecentProjectsMenu();
}

void ProjectManager::clearRecentProjects()
{
    QSettings settings("LogicElements", "LogicElementsIDE");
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
