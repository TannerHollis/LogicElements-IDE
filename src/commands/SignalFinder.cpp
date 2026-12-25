#include "stdafx.h"
#include "SignalFinder.h"
#include "Command.h"
#include "../boards/BoardProfile.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"

const QString SignalFinder::Help = "A signal is a pin of the board by its address or name, such as %DIN0, or an output as \"Element.Q\". "
                                   "\"Instance/Element.Q\" is one inside a module. The name of a tag is enough";

namespace {

NodePin* wiredTo(const NodePin& input)
{
    for (const NodeConnection* wire : input.connections()) {
        NodePin* other = wire->startPin() == &input ? wire->endPin() : wire->startPin();
        if (other) return other;
    }
    throw CommandError(QString("%1 has no wire.").arg(EditedProject::nameOf(input)));
}

/** The port of a module with the name of this pin */
template <typename Port>
NodeBase* portOf(const NodeGraph& inside, const QString& pin)
{
    for (NodeBase* each : inside.nodes()) {
        const auto* port = qobject_cast<const Port*>(each);
        if (port && port->portName().compare(pin, Qt::CaseInsensitive) == 0) return each;
    }
    throw CommandError(QString("The module has no port \"%1\".").arg(pin));
}

} // namespace

QString SignalFinder::pinNamed(const QString& name) const
{
    static const QRegularExpression address("^%(DIN|DOUT|AIN|AOUT)\\d+$", QRegularExpression::CaseInsensitiveOption);
    const BoardProfile board = m_project.model().boardProfile();
    if (address.match(name).hasMatch()) {
        if (!board.hasPin(name)) throw CommandError(QString("The board %1 has no %2.").arg(board.name(), name));
        return BoardProfile::normalizeAddressKey(name);
    }
    for (PinKind kind : {PinKind::DigitalInput, PinKind::DigitalOutput, PinKind::AnalogInput, PinKind::AnalogOutput}) {
        for (int i = 0; i < board.pinCount(kind); ++i) {
            const QString each = BoardProfile::pinAddress(kind, i);
            if (board.getPinInfo(each).alias.compare(name, Qt::CaseInsensitive) == 0) return each;
        }
    }
    return {};
}

EditPlace SignalFinder::insideOf(const Instances& instances) const
{
    if (instances.isEmpty()) return {};
    const ModuleNode& instance = *instances.last();
    const ModuleDefinition* module = instance.definition() ? instance.definition() : m_project.model().getModule(instance.referencedModuleId());
    if (!module) throw CommandError(QString("%1 has lost its module.").arg(EditedProject::nameOf(instance)));
    return m_project.place({}, module->moduleName());
}

/** The output of an element here. An input stands for what is wired to it */
NodePin* SignalFinder::outputHere(const QString& name, const EditPlace& place) const
{
    // All tags of one name have the same value
    for (const NodeGraph* graph : place ? QList<NodeGraph*>{place.graph} : m_project.model().graphs()) {
        for (const NodeBase* each : graph->nodes()) {
            const bool sends = each->getProperty("direction").toString().compare("send", Qt::CaseInsensitive) == 0;
            if (!each->nodeType().endsWith("Tag") || !sends || each->label().compare(name, Qt::CaseInsensitive) != 0) continue;
            if (!each->inputPins().isEmpty()) return wiredTo(*each->inputPins().first());
        }
    }
    try {
        return m_project.pin(name, PinType::Output, place);
    } catch (const CommandError& error) {
        NodePin* input = nullptr;
        try {
            input = m_project.pin(name, PinType::Input, place);
        } catch (const CommandError&) {
            throw error;
        }
        return wiredTo(*input);
    }
}

SignalFinder::Output SignalFinder::output(const QString& name, const Instances& instances) const
{
    const EditPlace place = insideOf(instances);
    try {
        return {instances, outputHere(name, place)};
    } catch (const CommandError& error) {
        // A name can have a slash in it, and so each of them may be the one after the module
        for (qsizetype slash = name.indexOf('/'); slash > 0; slash = name.indexOf('/', slash + 1)) {
            ModuleNode* instance = nullptr;
            try {
                instance = qobject_cast<ModuleNode*>(m_project.element(name.left(slash), place));
            } catch (const CommandError&) {
            }
            if (instance) return output(name.mid(slash + 1), instances + Instances{instance});
        }
        throw error;
    }
}

/** Through the ports of modules, which the program doesn't have, to the element that makes the value */
SignalFinder::Output SignalFinder::source(const Output& output, int depth) const
{
    if (depth > 100) throw CommandError("The wire goes in a circle through the ports of a module.");
    NodeBase* owner = output.pin->parentNode();
    if (auto* instance = qobject_cast<ModuleNode*>(owner)) {
        const Instances inside = output.instances + Instances{instance};
        const NodeBase* port = portOf<PortOutputNode>(*insideOf(inside).graph, output.pin->name());
        return source({inside, wiredTo(*port->inputPins().first())}, depth + 1);
    }
    if (const auto* port = qobject_cast<const PortInputNode*>(owner); port && !output.instances.isEmpty()) {
        const NodePin* outside = output.instances.last()->getPinByName(port->portName(), PinType::Input);
        if (!outside) throw CommandError(QString("%1 has no input \"%2\".").arg(EditedProject::nameOf(*output.instances.last()), port->portName()));
        return source({output.instances.mid(0, output.instances.size() - 1), wiredTo(*outside)}, depth + 1);
    }
    return output;
}

Signal SignalFinder::find(const QString& given) const
{
    Signal signal;
    signal.name = given.trimmed();
    signal.address = pinNamed(signal.name);
    if (!signal.address.isEmpty()) {
        PinKind kind = PinKind::DigitalInput;
        int index = 0;
        BoardProfile::parsePinAddress(signal.address, &kind, &index);
        signal.canBeSet = kind == PinKind::DigitalInput || kind == PinKind::AnalogInput;
        signal.type = kind == PinKind::DigitalInput || kind == PinKind::DigitalOutput ? DataType::Boolean : DataType::Float;
        return signal;
    }
    const Output found = source(output(signal.name, {}));
    const NodeBase* owner = found.pin->parentNode();
    const QList<NodePin*> inputs = owner->inputPins();
    signal.type = found.pin->dataType();
    for (const ModuleNode* instance : found.instances) signal.probe.path << instance->nodeId();
    signal.probe.path << owner->nodeId();
    signal.probe.pin = found.pin->name();
    signal.canBeSet = owner->nodeType().endsWith("Register") && signal.type != DataType::Complex
                      && std::all_of(inputs.begin(), inputs.end(), [](const NodePin* pin) { return pin->connections().isEmpty(); });
    return signal;
}
