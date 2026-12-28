#pragma once

#include "../compare/ProjectSnapshot.h"
#include "../history/ProjectHistory.h"
#include <QtCore/QHash>
#include <QtCore/QJsonArray>

struct CompileResult;
class ProjectComparison;
class ProjectModel;

/** The sheets of a project, or the inside of one of its modules */
struct ProjectPlace
{
    const SnapshotCircuit* circuit;
    const SnapshotModule* module; ///< nullptr: the sheets
};

/** A project file as the commands read it. Nothing of it is kept from one command to the next */
class OpenedProject
{
public:
    /** Throws a CommandError if it can't be read */
    explicit OpenedProject(const QString& path);
    /** One that isn't in a file yet */
    OpenedProject(const QJsonObject& project, const QString& fileName);
    OpenedProject(const OpenedProject&) = delete;
    OpenedProject& operator=(const OpenedProject&) = delete;

    const QJsonObject& file() const { return m_file; }
    const ProjectSnapshot& snapshot() const { return m_snapshot; }
    /** Throws a CommandError if it can't be read */
    ProjectHistory history() const;
    /** Opens it as the IDE does, in a project that is empty. Throws a CommandError if it can't */
    void openIn(ProjectModel& project) const;
    /** The sheets, and then each module */
    QList<ProjectPlace> places() const;

    /** Short, and unique in the project */
    QString idOf(const SnapshotElement& element) const { return m_ids.value(element.nodeId(), element.nodeId()); }
    /** Its name, with its id if others on the sheet have the same one */
    QString nameOf(const SnapshotElement& element, const ProjectPlace& place) const;

private:
    void nameElements();
    static QString nameKey(const SnapshotElement& element, const SnapshotModule* module);

    QJsonObject m_file;
    ProjectSnapshot m_snapshot;
    QHash<QString, QString> m_ids;
    QHash<QString, int> m_sameNames;
};

/** The part of a list that limit and offset ask for, with a note about the rest: how many there are, and how to go on */
QJsonObject partOf(const QJsonArray& list, const QString& key, const QJsonObject& given, int usualLimit, const QString& narrower);
/** The lines of a comparison. all: also what doesn't change the relay. given can have limit and offset */
QJsonObject differencesOf(const ProjectComparison& comparison, bool all, const QJsonObject& given);
/** Whether it compiles, with the errors and warnings */
QJsonObject whetherItCompiles(const OpenedProject& project);
QJsonObject whetherItCompiles(const CompileResult& compiled);
