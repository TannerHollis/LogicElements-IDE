#include "stdafx.h"
#include "ProjectManager.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../serialization/JsonSerializer.h"
#include "../panels/ConsolePanel.h"
#include "../Common.h"
#include <QtCore/QSettings>
#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

ProjectManager::ProjectManager(QObject* parent)
    : QObject(parent)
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

QStringList ProjectManager::recentProjects() const
{
    QSettings settings("LogicElements", "LogicElementsUI");
    return settings.value("recentProjects").toStringList();
}

void ProjectManager::addRecentProject(const QString& filePath)
{
    if (filePath.trimmed().isEmpty()) return;
    QString cleanPath = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();
    files.removeAll(cleanPath);
    files.prepend(cleanPath);
    while (files.size() > MAX_RECENT_PROJECTS) {
        files.removeLast();
    }
    settings.setValue("recentProjects", files);
    settings.setValue("lastProject", cleanPath);

    updateRecentProjectsMenu();
    emit recentProjectsChanged();
}

void ProjectManager::clearRecentProjects()
{
    QSettings settings("LogicElements", "LogicElementsUI");
    settings.remove("recentProjects");
    settings.remove("lastProject");
    updateRecentProjectsMenu();
    emit recentProjectsChanged();
}

void ProjectManager::updateRecentProjectsMenu(std::function<void(const QString&)> onOpenProjectCallback)
{
    if (onOpenProjectCallback) {
        m_onOpenProjectCallback = onOpenProjectCallback;
    }
    if (!m_recentProjectsMenu) return;

    m_recentProjectsMenu->clear();

    QSettings settings("LogicElements", "LogicElementsUI");
    QStringList files = settings.value("recentProjects").toStringList();

    if (files.isEmpty()) {
        QAction* emptyAction = m_recentProjectsMenu->addAction("No Recent Projects");
        emptyAction->setEnabled(false);
        return;
    }

    for (int i = 0; i < files.size(); ++i) {
        const QString& path = files.at(i);
        QString fileName = QFileInfo(path).fileName();
        QString actionText = QString("&%1. %2").arg(i + 1).arg(fileName);
        QAction* action = m_recentProjectsMenu->addAction(actionText);
        action->setToolTip(path);
        action->setStatusTip(path);
        connect(action, &QAction::triggered, this, [this, path]() {
            if (m_onOpenProjectCallback) {
                m_onOpenProjectCallback(path);
            }
        });
    }

    m_recentProjectsMenu->addSeparator();
    QAction* clearAction = m_recentProjectsMenu->addAction("Clear Recent Projects");
    connect(clearAction, &QAction::triggered, this, &ProjectManager::clearRecentProjects);
}

void ProjectManager::setupAutosaveTimer(QTimer* timer, std::function<void()> onPerformAutosave)
{
    if (!timer) return;
    if (onPerformAutosave) {
        connect(timer, &QTimer::timeout, timer, onPerformAutosave);
    }
    if (AppSettings::autosaveEnabled()) {
        int intervalMs = AppSettings::autosaveIntervalMinutes() * 60 * 1000;
        timer->start(intervalMs);
    } else {
        timer->stop();
    }
}

bool ProjectManager::performAutosave()
{
    if (!AppSettings::autosaveEnabled()) return false;
    if (!m_projectModel) return false;

    // Check if there is any content to autosave
    bool hasNodes = false;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (g && !g->nodes().isEmpty()) {
            hasNodes = true;
            break;
        }
    }
    if (!hasNodes) {
        for (ModuleDefinition* m : m_projectModel->modules()) {
            if (m && m->graph() && !m->graph()->nodes().isEmpty()) {
                hasNodes = true;
                break;
            }
        }
    }
    if (!hasNodes) return false;

    QString projName = m_projectModel->projectName().trimmed();
    if (projName.isEmpty()) {
        projName = "Untitled";
    }
    static const QRegularExpression invalidChars(R"([<>:"/\\|?*])");
    projName.replace(invalidChars, "_");

    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString fileName = QString("%1_autosave_%2.leproj").arg(projName, timestamp);
    QString autosavesDir = AppSettings::autosavesDirectory();
    QString fullPath = QDir(autosavesDir).filePath(fileName);

    if (m_serializer && m_serializer->saveProjectToFile(m_projectModel, fullPath)) {
        int pruned = AppSettings::pruneAutosaves();
        if (m_consolePanel) {
            QString msg = QString("Autosaved project to %1").arg(fileName);
            if (pruned > 0) {
                msg += QString(" (purged %1 older autosave(s))").arg(pruned);
            }
            m_consolePanel->logInfo(msg);
        }
        emit autosaveCompleted(fileName, pruned);
        return true;
    }

    return false;
}

QString ProjectManager::lastOpenLocation() const
{
    return AppSettings::lastOpenLocation();
}

void ProjectManager::setLastOpenLocation(const QString& path)
{
    AppSettings::setLastOpenLocation(path);
}

QString ProjectManager::lastSaveLocation() const
{
    return AppSettings::lastSaveLocation();
}

void ProjectManager::setLastSaveLocation(const QString& path)
{
    AppSettings::setLastSaveLocation(path);
}
