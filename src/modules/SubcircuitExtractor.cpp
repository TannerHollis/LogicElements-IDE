#include "stdafx.h"
#include "SubcircuitExtractor.h"
#include "ModuleDefinition.h"
#include "ModuleNode.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../elements/PortNodes.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include <QtCore/QUuid>
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtCore/QMap>

namespace {

struct Wire
{
    NodePin* output;
    NodePin* input;
};

/** The wires that touch the selection */
struct SelectionWires
{
    QList<Wire> inside;
    QList<Wire> entering;
    QList<Wire> leaving;
};

SelectionWires wiresOf(const NodeGraphicsScene& scene, const QList<NodeBase*>& selection)
{
    const QSet<NodeBase*> selected(selection.begin(), selection.end());
    SelectionWires wires;
    for (QGraphicsItem* item : scene.items()) {
        const auto* connection = dynamic_cast<NodeConnection*>(item);
        if (!connection || !connection->startPin() || !connection->endPin()) continue;
        NodePin* first = connection->startPin();
        NodePin* second = connection->endPin();
        const Wire wire{first->pinType() == PinType::Output ? first : second, first->pinType() == PinType::Input ? first : second};
        if (!wire.output->parentNode() || !wire.input->parentNode()) continue;

        const bool fromSelection = selected.contains(wire.output->parentNode());
        const bool toSelection = selected.contains(wire.input->parentNode());
        if (fromSelection && toSelection) wires.inside.append(wire);
        else if (toSelection) wires.entering.append(wire);
        else if (fromSelection) wires.leaving.append(wire);
    }
    return wires;
}

QRectF boundsOf(const QList<NodeBase*>& nodes)
{
    QRectF bounds = nodes.first()->sceneBoundingRect();
    for (const NodeBase* node : nodes) bounds = bounds.united(node->sceneBoundingRect());
    return bounds;
}

/** Names for the ports of one side: the name of the pin, with a number if another port has it */
class PortNames
{
public:
    explicit PortNames(const QString& usual) : m_usual(usual) {}

    QString next(const QString& pinName)
    {
        QString base = pinName.trimmed();
        if (base.isEmpty() || base.compare(m_usual, Qt::CaseInsensitive) == 0) base = m_usual;
        QString name = base;
        while (m_used.contains(name.toLower())) name = QString("%1_%2").arg(base).arg(m_number++);
        m_used.insert(name.toLower());
        return name;
    }

private:
    QString m_usual;
    QSet<QString> m_used;
    int m_number = 1;
};

/** Gives each of these pins of the module's elements a port beside its element. Returns the names of the ports, by pin. */
template <typename PortNode, typename Connect>
QMap<NodePin*, QString> addPorts(NodeGraph& graph, const QList<NodePin*>& pins, const QString& usualName, qreal distance, Connect connect)
{
    constexpr qreal kPortSpacing = 100;
    PortNames names(usualName);
    QHash<NodeBase*, int> portsBeside; // ports of the same element go below each other
    QMap<NodePin*, QString> created;
    for (NodePin* pin : pins) {
        if (created.contains(pin)) continue; // several wires can use one port
        auto* port = new PortNode();
        port->setPortName(names.next(pin->name()));
        port->setPortDataType(pin->dataType());
        NodeBase* element = pin->parentNode();
        port->setPos(element->pos() + QPointF(distance, kPortSpacing * portsBeside[element]++));
        graph.addNode(port);
        graph.addConnection(connect(port, pin));
        created.insert(pin, port->portName());
    }
    return created;
}

} // namespace

SubcircuitExtractor::ExtractionResult SubcircuitExtractor::extract(
    const QList<NodeBase*>& selectedNodes,
    const QString& moduleName,
    NodeGraphicsScene* scene,
    ProjectModel* projectModel,
    std::function<void(ModuleNode*)> setupConnectionsCallback)
{
    ExtractionResult result;

    if (selectedNodes.isEmpty() || !scene || !projectModel) {
        result.errorMessage = "Invalid input: empty selection or null scene/model.";
        return result;
    }

    QString name = moduleName.trimmed();
    if (name.isEmpty()) {
        result.errorMessage = "Module name cannot be empty.";
        return result;
    }

    if (projectModel->getModuleByName(name) || projectModel->getModule(name)) {
        result.errorMessage = QString("A module named '%1' already exists.").arg(name);
        return result;
    }

    // Look at the sheet before anything moves
    const QRectF bounds = boundsOf(selectedNodes);
    const SelectionWires wires = wiresOf(*scene, selectedNodes);

    for (NodeBase* node : selectedNodes) {
        scene->removeNode(node);
        if (projectModel->currentGraph()) {
            projectModel->currentGraph()->removeNode(node);
        }
    }

    // Move the selection into the module, near the top left corner of its sheet
    ModuleDefinition* def = new ModuleDefinition(QUuid::createUuid().toString(), name, projectModel);
    NodeGraph* modGraph = new NodeGraph(name, def);
    const QPointF offset = bounds.topLeft() - QPointF(200, 100);
    for (NodeBase* node : selectedNodes) {
        node->setPos(node->pos() - offset);
        modGraph->addNode(node);
    }
    for (const Wire& wire : wires.inside) {
        modGraph->addConnection(new NodeConnection(wire.output, wire.input));
    }

    QList<NodePin*> enteredPins, leftPins;
    for (const Wire& wire : wires.entering) enteredPins.append(wire.input);
    for (const Wire& wire : wires.leaving) leftPins.append(wire.output);
    const QMap<NodePin*, QString> inPorts = addPorts<PortInputNode>(*modGraph, enteredPins, "in", -160,
        [](PortInputNode* port, NodePin* pin) { return new NodeConnection(port->outputPins().first(), pin); });
    const QMap<NodePin*, QString> outPorts = addPorts<PortOutputNode>(*modGraph, leftPins, "out", 200,
        [](PortOutputNode* port, NodePin* pin) { return new NodeConnection(pin, port->inputPins().first()); });

    def->setGraph(modGraph);
    projectModel->addModule(def);

    // Put an instance of it where the selection was, with the wires of the selection
    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(bounds.center());
    if (setupConnectionsCallback) {
        setupConnectionsCallback(modNode);
    }
    scene->addNode(modNode);
    if (projectModel->currentGraph()) {
        projectModel->currentGraph()->addNode(modNode);
    }

    const auto connect = [scene, projectModel](NodePin* output, NodePin* input) {
        if (!output || !input) return;
        NodeConnection* connection = new NodeConnection(output, input);
        scene->addConnection(connection);
        if (projectModel->currentGraph()) {
            projectModel->currentGraph()->addConnection(connection);
        }
    };
    for (const Wire& wire : wires.entering) connect(wire.output, modNode->getPinByName(inPorts.value(wire.input), PinType::Input));
    for (const Wire& wire : wires.leaving) connect(modNode->getPinByName(outPorts.value(wire.output), PinType::Output), wire.input);

    result.success = true;
    result.moduleDefinition = def;
    result.moduleNode = modNode;
    return result;
}
