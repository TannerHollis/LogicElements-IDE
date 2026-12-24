#include "stdafx.h"
#include "EditedProject.h"
#include "Command.h"
#include "OpenedProject.h"
#include "../history/ProjectHistory.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../settings/AppSettings.h"
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <algorithm>

namespace {

/** The start of its id, as the lists show it */
QString shortId(const NodeBase& element)
{
    const QString id = element.nodeId();
    return id.startsWith('{') ? id.mid(1, 8).toLower() : id;
}

NodeBase* elementOf(const NodePin* pin) { return pin ? dynamic_cast<NodeBase*>(pin->parentItem()) : nullptr; }

QStringList namesOf(const QList<NodePin*>& pins)
{
    QStringList names;
    for (const NodePin* pin : pins) names << pin->name();
    return names;
}

/** The first ones, so that a message stays readable */
QString firstOf(const QStringList& names)
{
    constexpr int Most = 12;
    return names.size() <= Most ? names.join(", ") : QString("%1, and %2 more").arg(names.mid(0, Most).join(", ")).arg(names.size() - Most);
}

qsizetype wiresIn(const QJsonObject& graph) { return graph["connections"].toArray().size(); }

} // namespace

QString EditPlace::name() const { return module ? "module " + module->moduleName() : graph ? graph->name() : QString(); }

QByteArray contentsOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void writeProject(const QString& path, const QByteArray& contents, QJsonObject project, const ProjectHistory& history)
{
    if (contentsOf(path) != contents) throw CommandError("Something else has changed the file in the meantime, so nothing was written. Look at it again first.");
    project["history"] = history.toJson();
    QString error;
    if (!JsonSerializer::writeFile(path, QJsonDocument(project), &error)) throw CommandError(QString("%1 can't be written: %2").arg(QDir::toNativeSeparators(path), error));
}

// --- Opening and saving ----------------------------------------------------------------------------------------------

EditedProject::EditedProject(const QString& path)
    : m_path(path)
    , m_bytes(contentsOf(path))
{
    const OpenedProject opened(path);
    opened.history(); // a history that can't be read would be lost
    opened.openIn(m_project);
    m_opened = opened.file();
    m_before = now();

    // What the IDE can't open doesn't get into the file again
    qsizetype missing = 0;
    const QJsonArray sheets = m_opened["graphs"].toArray(), kept = m_before["graphs"].toArray();
    for (qsizetype i = 0; i < sheets.size(); ++i) missing += wiresIn(sheets[i].toObject()) - wiresIn(kept[i].toObject());
    if (missing > 0) throw CommandError(QString("%1 has %2 wires to pins that don't exist, which would be lost. Open it in the IDE, and save it there first.").arg(QFileInfo(path).fileName()).arg(missing));
}

QJsonObject EditedProject::now()
{
    return m_serializer.serializeProject(&m_project).object();
}

void EditedProject::save(const QJsonObject& now, const QString& what, const QString& author, const QString& sheet)
{
    ProjectHistory history = ProjectHistory::ofFile(m_opened);
    history.settle(ProjectHistory::stateOf(m_before));
    QJsonObject file = now, info = file["project"].toObject();
    info["modifiedDate"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    file["project"] = info;
    history.addStep({0, what, QDateTime::currentDateTime(), author, sheet}, ProjectHistory::stateOf(file), AppSettings::undoLimit());
    writeProject(m_path, m_bytes, file, history);
}

// --- Finding things --------------------------------------------------------------------------------------------------

ModuleDefinition* EditedProject::module(const QString& name) const
{
    QStringList names;
    for (ModuleDefinition* each : m_project.modules()) {
        if (each->moduleName().compare(name, Qt::CaseInsensitive) == 0) return each;
        names << each->moduleName();
    }
    throw CommandError(QString("There is no module \"%1\". There is %2.").arg(name, names.isEmpty() ? "none" : names.join(", ")));
}

void EditedProject::openModule(ModuleDefinition& module)
{
    if (module.graph()) return;
    const qsizetype wires = wiresIn(module.internalGraph());
    const NodeGraph* graph = JsonSerializer::graphOf(module);
    if (graph->connections().size() < wires) throw CommandError(QString("The module %1 has wires to pins that don't exist, which would be lost. Open it in the IDE, and save it there first.").arg(module.moduleName()));

    // When its pins change, those that have it inside have to follow
    for (ModuleDefinition* other : m_project.modules()) {
        const QJsonArray nodes = other->internalGraph()["nodes"].toArray();
        if (std::any_of(nodes.begin(), nodes.end(), [&](const QJsonValue& node) { return node["module_id"].toString() == module.moduleId(); })) openModule(*other);
    }
}

EditPlace EditedProject::place(const QString& sheet, const QString& moduleName)
{
    if (!moduleName.isEmpty()) {
        if (!sheet.isEmpty()) throw CommandError("Give either a sheet or a module, not both.");
        ModuleDefinition* found = module(moduleName);
        openModule(*found);
        return {found->graph(), found};
    }
    if (sheet.isEmpty()) return {};
    for (NodeGraph* graph : m_project.graphs()) {
        if (graph->name().compare(sheet, Qt::CaseInsensitive) == 0) return {graph, nullptr};
    }
    throw CommandError(QString("There is no sheet \"%1\". There is %2.").arg(sheet, m_project.graphNames().join(", ")));
}

QString EditedProject::nameOf(const NodeBase& element) { return QString("%1 [%2]").arg(element.label(), shortId(element)); }
QString EditedProject::nameOf(const NodePin& pin) { return QString("%1.%2").arg(elementOf(&pin) ? nameOf(*elementOf(&pin)) : QString(), pin.name()); }

NodeBase* EditedProject::element(const QString& reference, const EditPlace& within) const
{
    const QString wanted = reference.trimmed();
    if (wanted.isEmpty()) throw CommandError("The name of an element is empty.");
    QList<NodeBase*> named;
    for (const NodeGraph* graph : within ? QList<NodeGraph*>{within.graph} : m_project.graphs()) {
        for (NodeBase* each : graph->nodes()) {
            const QString full = nameOf(*each);
            if (each->nodeId().compare(wanted, Qt::CaseInsensitive) == 0 || full.compare(wanted, Qt::CaseInsensitive) == 0) return each;
            if (each->label().compare(wanted, Qt::CaseInsensitive) == 0 || shortId(*each).compare(wanted, Qt::CaseInsensitive) == 0) named << each;
        }
    }
    if (named.size() == 1) return named.first();
    const QString where = within ? " in " + within.name() : QString(" on the sheets");
    if (named.isEmpty()) throw CommandError(QString("There is no element \"%1\"%2.%3").arg(wanted, where, within ? QString() : " For one inside a module, name the module too."));
    QStringList choices;
    for (const NodeBase* each : named) choices << QString("%1 (%2 on %3)").arg(nameOf(*each), each->nodeType(), each->graph()->name());
    throw CommandError(QString("%1 elements are called \"%2\"%3. Use the id of one: %4.").arg(named.size()).arg(wanted, where, firstOf(choices)));
}

NodePin* EditedProject::pin(const QString& reference, PinType side, const EditPlace& within) const
{
    const auto pinsOf = [side](const NodeBase& each) { return side == PinType::Input ? each.inputPins() : each.outputPins(); };
    const QString sideName = side == PinType::Input ? "input" : "output";

    // A name can have a point in it, and so the last one separates the pin
    const QString wanted = reference.trimmed();
    const qsizetype point = wanted.lastIndexOf('.');
    if (point > 0 && !wanted.endsWith(']')) {
        const QString name = wanted.mid(point + 1).trimmed();
        NodeBase* owner = nullptr;
        try {
            owner = element(wanted.left(point), within);
        } catch (const CommandError& error) {
            try {
                owner = element(wanted, within); // the point is part of the name, and there is no pin
            } catch (const CommandError&) {
                throw error;
            }
            const QList<NodePin*> pins = pinsOf(*owner);
            if (pins.size() == 1) return pins.first();
            throw CommandError(QString("%1 needs the name of an %2: %3.").arg(nameOf(*owner), sideName, firstOf(namesOf(pins))));
        }
        for (NodePin* each : pinsOf(*owner)) {
            if (each->name().compare(name, Qt::CaseInsensitive) == 0) return each;
        }
        const QStringList names = namesOf(pinsOf(*owner));
        throw CommandError(QString("%1 has no %2 \"%3\". It has %4.").arg(nameOf(*owner), sideName, name, names.isEmpty() ? "none" : firstOf(names)));
    }
    const NodeBase* owner = element(wanted, within);
    const QList<NodePin*> pins = pinsOf(*owner);
    if (pins.size() == 1) return pins.first();
    throw CommandError(pins.isEmpty() ? QString("%1 has no %2.").arg(nameOf(*owner), sideName) : QString("%1 needs the name of an %2: %3.").arg(nameOf(*owner), sideName, firstOf(namesOf(pins))));
}

// --- Wires -----------------------------------------------------------------------------------------------------------

void EditedProject::connect(NodePin& output, NodePin& input, bool replace)
{
    NodeGraph* graph = elementOf(&output)->graph();
    if (graph != elementOf(&input)->graph()) throw CommandError(QString("%1 and %2 aren't on the same sheet. Connect them with two tags of the same name: one that sends, and one that receives.").arg(nameOf(output), nameOf(input)));
    if (elementOf(&output) == elementOf(&input)) throw CommandError(QString("%1 can't be wired to itself.").arg(nameOf(*elementOf(&input))));
    if (output.dataType() != input.dataType()) throw CommandError(QString("%1 is %2, and %3 is %4. A wire needs the same type at both ends.")
                                                                      .arg(nameOf(output), dataTypeToString(output.dataType()), nameOf(input), dataTypeToString(input.dataType())));
    const QList<NodeConnection*> before = input.connections();
    for (NodeConnection* wire : before) {
        if (wire->startPin() == &output) return; // it is there already
        if (!replace) throw CommandError(QString("%1 already has a wire from %2. Set replace to take its place.").arg(nameOf(input), wire->startPin() ? nameOf(*wire->startPin()) : QString("somewhere")));
    }
    qDeleteAll(before);
    graph->addConnection(new NodeConnection(&output, &input));
}

void EditedProject::remove(NodeBase& element)
{
    NodeGraph* graph = element.graph();
    QList<NodeConnection*> wires;
    for (NodeConnection* wire : graph->connections()) {
        if (elementOf(wire->startPin()) == &element || elementOf(wire->endPin()) == &element) wires << wire;
    }
    qDeleteAll(wires);
    graph->removeNode(&element);
    delete &element;
}

void EditedProject::tidy()
{
    const auto syncModules = [this] {
        for (ModuleDefinition* module : m_project.modules()) module->syncFromGraph(module->graph()); // only those that are open
    };
    syncModules();
    for (const NodeGraph* graph : m_project.allGraphs()) {
        for (NodeConnection* wire : graph->connections()) {
            if (wire->startPin() && wire->endPin() && wire->startPin()->dataType() == wire->endPin()->dataType()) continue;
            delete wire;
        }
    }
    syncModules(); // a module that has another one inside can have lost a wire
}
