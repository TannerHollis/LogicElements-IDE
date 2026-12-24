#pragma once

#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../serialization/JsonSerializer.h"
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QString>

class ModuleDefinition;
class NodeGraph;
class NodePin;
class ProjectHistory;

/** A sheet, or the inside of a module */
struct EditPlace
{
    NodeGraph* graph = nullptr;
    ModuleDefinition* module = nullptr; ///< nullptr: a sheet

    explicit operator bool() const { return graph; }
    QString name() const;
};

/**
 * A project file that a command changes. It is opened as the IDE opens it, so what the commands do to its elements follows
 * the same rules. Nothing is written before save().
 *
 * What can't be found, or isn't allowed, throws a CommandError.
 */
class EditedProject
{
public:
    explicit EditedProject(const QString& path);
    EditedProject(const EditedProject&) = delete;
    EditedProject& operator=(const EditedProject&) = delete;

    ProjectModel& model() { return m_project; }

    // Finding what people and agents name
    /** The sheet or the module of these names. With neither: no place, which stands for all sheets */
    EditPlace place(const QString& sheet, const QString& module);
    ModuleDefinition* module(const QString& name) const;
    /** By its name or its id, or "name [id]" as the lists have it for a name that several elements have */
    NodeBase* element(const QString& reference, const EditPlace& within) const;
    /** By "element.pin". The pin can be left out if the element has only one on that side */
    NodePin* pin(const QString& reference, PinType side, const EditPlace& within) const;
    /** Its name and its id, for a message */
    static QString nameOf(const NodeBase& element);
    static QString nameOf(const NodePin& pin);

    // Wires
    void connect(NodePin& output, NodePin& input, bool replace);
    void remove(NodeBase& element);
    /** Brings the pins of modules up to date with their ports, and removes the wires that have lost a pin */
    void tidy();

    /** As it was opened, and as it is now: what goes into the file, without the history */
    const QJsonObject& before() const { return m_before; }
    QJsonObject now();
    /** Writes it, with one more step in its history. Not if something else has changed the file in the meantime */
    void save(const QJsonObject& now, const QString& what, const QString& author, const QString& sheet);

private:
    void openModule(ModuleDefinition& module);

    QString m_path;
    QByteArray m_bytes;   ///< The file as it was read
    ProjectModel m_project;
    JsonSerializer m_serializer;
    QJsonObject m_opened; ///< As the file has it
    QJsonObject m_before;
};

/** The file, to see later whether it is still the same */
QByteArray contentsOf(const QString& path);
/** Writes a project with its history over the file that had these contents. Throws a CommandError */
void writeProject(const QString& path, const QByteArray& contents, QJsonObject project, const ProjectHistory& history);
