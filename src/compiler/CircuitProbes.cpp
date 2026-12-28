#include "stdafx.h"
#include "CircuitProbes.h"
#include "../circuit/CanvasCircuit.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeFactory.h"
#include <memory>

namespace {

CircuitElement newRegister(DataType type, const QString& name)
{
    const QString kind = type == DataType::Boolean ? "BoolRegister" : type == DataType::Integer ? "IntRegister" : type == DataType::Complex ? "ComplexRegister" : "FloatRegister";
    const std::unique_ptr<NodeBase> node(NodeFactory::instance()->createNode(kind));
    CircuitElement element = circuitOf({node.get()}, {}).elements.first();
    element.setNames(name, name);
    element.path = QStringList{name};
    return element;
}

} // namespace

void addProbes(Circuit& circuit, const QList<CircuitProbe>& probes)
{
    for (qsizetype i = 0; i < probes.size(); ++i) {
        const QString name = CircuitProbe::nameOf(i);
        const auto found = std::find_if(circuit.elements.cbegin(), circuit.elements.cend(), [&](const CircuitElement& each) { return each.path == probes[i].path; });
        if (found == circuit.elements.cend()) continue;
        if (found->isRegister()) {
            circuit.moreNames[name] = found->compilerName();
            continue;
        }
        const auto pin = std::find_if(found->outputs.cbegin(), found->outputs.cend(), [&](const CircuitPin& each) { return each.name == probes[i].pin; });
        if (pin == found->outputs.cend()) continue;
        const int from = int(found - circuit.elements.cbegin());
        const CircuitElement added = newRegister(pin->type, name);
        circuit.elements.append(added);
        circuit.wires.append(CircuitWire{{from, probes[i].pin}, {int(circuit.elements.size()) - 1, added.inputs.first().name}});
        circuit.moreNames[name] = name;
    }
}
