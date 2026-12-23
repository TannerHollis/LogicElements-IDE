#include "stdafx.h"
#include "CanvasCircuit.h"
#include "../elements/CustomNode.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include <QtCore/QHash>

namespace {

/** The module whose circuit this graph is, or empty */
QString moduleOf(const NodeGraph* graph)
{
    if (!ModuleManager::instance()) return {};
    for (const ModuleDefinition* module : ModuleManager::instance()->getAllModules()) {
        if (module && module->graph() == graph) return module->moduleId();
    }
    return {};
}

QList<CircuitPin> pinsOf(const QList<NodePin*>& pins)
{
    QList<CircuitPin> list;
    for (const NodePin* pin : pins) {
        if (pin) list.append({pin->name(), pin->dataType()});
    }
    return list;
}

} // namespace

Circuit circuitOf(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections)
{
    Circuit circuit;
    QHash<const NodeBase*, int> places;
    QHash<const NodeGraph*, QString> modules;

    auto placeOf = [&](const NodeBase* node) {
        const auto known = places.constFind(node);
        if (known != places.constEnd()) return *known;

        CircuitElement element(*node);
        element.inputs = pinsOf(node->inputPins());
        element.outputs = pinsOf(node->outputPins());
        if (const auto* custom = qobject_cast<const CustomNode*>(node)) element.custom = std::make_shared<CustomNodeDefinition>(custom->definition());
        const NodeGraph* graph = node->graph();
        if (!modules.contains(graph)) modules.insert(graph, moduleOf(graph));
        if (graph) element.sheet = graph->name();
        element.module = modules.value(graph);

        const int place = static_cast<int>(circuit.elements.size());
        circuit.elements.append(element);
        places.insert(node, place);
        return place;
    };

    circuit.elements.reserve(nodes.size());
    for (const NodeBase* node : nodes) {
        if (node) placeOf(node);
    }
    circuit.wires.reserve(connections.size());
    for (const NodeConnection* wire : connections) {
        if (!wire || !wire->startPin() || !wire->endPin()) continue;
        // It can be drawn from either end
        const bool forward = wire->startPin()->pinType() == PinType::Output;
        const NodePin* from = forward ? wire->startPin() : wire->endPin();
        const NodePin* to = forward ? wire->endPin() : wire->startPin();
        const auto* source = dynamic_cast<const NodeBase*>(from->parentItem());
        const auto* target = dynamic_cast<const NodeBase*>(to->parentItem());
        if (!source || !target) continue;
        const int fromPlace = placeOf(source);
        const int toPlace = placeOf(target);
        circuit.wires.append(CircuitWire{{fromPlace, from->name()}, {toPlace, to->name()}});
    }
    return circuit;
}
