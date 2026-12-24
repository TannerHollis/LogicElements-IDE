#include "stdafx.h"
#include "OpenedProject.h"
#include "Command.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeDefaultConfigurator.h"
#include "../nodes/NodeFactory.h"
#include "../serialization/JsonSerializer.h"
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>

OpenedProject::OpenedProject(const QString& path)
{
    const QFileInfo info(path);
    if (!info.isFile()) throw CommandError(QString("There is no file %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
    QString error = "it isn't a project";
    m_file = JsonSerializer::readFile(path, &error).object();
    m_snapshot = ProjectSnapshot::fromJson(m_file);
    if (!m_snapshot.isValid()) throw CommandError(QString("%1 isn't a project file: %2.").arg(info.fileName(), error));
    m_snapshot.file = info.fileName();
    if (m_snapshot.name.isEmpty()) m_snapshot.name = info.completeBaseName();
    nameElements();
}

OpenedProject::OpenedProject(const QJsonObject& project, const QString& fileName)
    : m_file(project)
    , m_snapshot(ProjectSnapshot::fromJson(project))
{
    m_snapshot.file = fileName;
    nameElements();
}

void OpenedProject::nameElements()
{
    static const QRegularExpression uuid("^\\{?([0-9a-fA-F]{8})-[0-9a-fA-F-]{27}\\}?$");
    QHash<QString, int> sameStart;
    const auto shortened = [](const QString& id) { return uuid.match(id).captured(1).toLower(); };
    for (const ProjectPlace& place : places()) {
        for (const SnapshotElement& element : place.circuit->elements) {
            ++sameStart[shortened(element.nodeId())];
            ++m_sameNames[nameKey(element, place.module)];
        }
    }
    for (const ProjectPlace& place : places()) {
        for (const SnapshotElement& element : place.circuit->elements) {
            const QString id = shortened(element.nodeId());
            m_ids[element.nodeId()] = !id.isEmpty() && sameStart.value(id) == 1 ? id : element.nodeId();
        }
    }
}

void OpenedProject::openIn(ProjectModel& project) const
{
    // One project after the other can be opened, and the custom elements of one aren't those of the next
    NodeFactory* factory = NodeFactory::instance();
    for (const CustomNodeDefinition& old : factory->getRegisteredCustomNodes()) factory->unregisterCustomNode(old.typeId);
    if (!JsonSerializer().deserializeProject(&project, QJsonDocument(m_file))) throw CommandError(QString("%1 can't be opened.").arg(m_snapshot.file));
    NodeDefaultConfigurator::nameBoardPins(&project, project.boardProfile());
}

ProjectHistory OpenedProject::history() const
{
    const QJsonObject state = ProjectHistory::stateOf(m_file);
    if (!m_file.contains("history")) return ProjectHistory(state);
    QString error;
    const ProjectHistory history = ProjectHistory::fromJson(m_file["history"].toObject(), state, &error);
    if (!error.isEmpty()) throw CommandError(QString("The history of %1 can't be read: %2").arg(m_snapshot.file, error));
    return history;
}

QList<ProjectPlace> OpenedProject::places() const
{
    QList<ProjectPlace> all{{&m_snapshot.circuit, nullptr}};
    for (const SnapshotModule& module : m_snapshot.modules) all.append({&module.circuit, &module});
    return all;
}

QString OpenedProject::nameKey(const SnapshotElement& element, const SnapshotModule* module)
{
    return QStringList{module ? module->id : QString(), element.sheet, element.label()}.join('\n');
}

QString OpenedProject::nameOf(const SnapshotElement& element, const ProjectPlace& place) const
{
    return m_sameNames.value(nameKey(element, place.module)) == 1 ? element.label() : QString("%1 [%2]").arg(element.label(), idOf(element));
}

QJsonObject partOf(const QJsonArray& list, const QString& key, const QJsonObject& given, int usualLimit, const QString& narrower)
{
    const int total = int(list.size()), from = qMin(given["offset"].toInt(), total), to = int(qMin<qint64>(total, qint64(from) + given["limit"].toInt(usualLimit)));
    QJsonArray part;
    for (int i = from; i < to; ++i) part.append(list[i]);
    QJsonObject result{{key, part}, {"total", total}};
    if (part.size() == total) return result;
    QString note = part.isEmpty() ? QString("None of %1 shown.").arg(total) : QString("%1 to %2 of %3 shown.").arg(from + 1).arg(to).arg(total);
    if (to < total) note += QString(" For the next ones, set offset to %1%2.").arg(to).arg(narrower.isEmpty() ? QString() : ", or " + narrower);
    result["note"] = note;
    return result;
}
