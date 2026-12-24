#include "stdafx.h"
#include "ModuleForm.h"
#include "ModuleDefinition.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QVariant>

namespace {

constexpr qreal kInputX = 40.0;
constexpr qreal kOutputX = 500.0;
constexpr qreal kFirstPortY = 50.0;
constexpr qreal kPortSpacing = 90.0;

using Part = ModuleFormProblem::Part;

/** What is wrong with the name of a pin, or nothing. The name is added to the ones that are used. */
QString pinProblem(const QString& kind, const QString& name, int row, QSet<QString>& used)
{
    if (name.isEmpty()) return QString("%1 pin in row %2 has an empty name.").arg(kind).arg(row + 1);
    if (used.contains(name.toLower())) return QString("Duplicate %1 pin name '%2'.").arg(kind.toLower(), name);
    used.insert(name.toLower());
    return QString();
}

QString parameterProblem(const ModuleForm::Parameter& parameter, int row, QSet<QString>& used, const ParameterNameTaken& isTaken)
{
    static const QRegularExpression identifier("^[a-zA-Z_][a-zA-Z0-9_]*$");
    const QString& name = parameter.name;
    if (name.isEmpty()) return QString("Parameter in row %1 has an empty name.").arg(row + 1);
    if (!identifier.match(name).hasMatch()) {
        return QString("Parameter name '%1' is invalid. Must start with a letter or underscore and contain only alphanumeric characters and underscores.").arg(name);
    }
    if (used.contains(name.toLower())) return QString("Duplicate parameter name '%1'.").arg(name);
    if (isTaken(parameter)) return QString("Parameter name '%1' collides with an existing variable or parameter in the project or scope.").arg(name);
    used.insert(name.toLower());
    return QString();
}

/** The default value of a parameter in its type. Text that isn't a number stays, because it can be a formula. */
QVariant typedValue(const ModuleForm::Parameter& parameter)
{
    const QString& text = parameter.defaultValue;
    bool isNumber = false;
    if (parameter.dataType == DataType::Boolean) return text.compare("true", Qt::CaseInsensitive) == 0 || text == "1";
    if (parameter.dataType == DataType::Integer) {
        const int value = text.toInt(&isNumber);
        if (isNumber) return value;
    } else if (parameter.dataType == DataType::Float) {
        const double value = text.toDouble(&isNumber);
        if (isNumber) return value;
    }
    return text;
}

void applyParameters(const QList<ModuleForm::Parameter>& parameters, ModuleDefinition& module)
{
    QSet<QString> kept;
    for (const ModuleForm::Parameter& parameter : parameters) kept.insert(parameter.name.toLower());
    for (VariableDefinition* old : module.parameters()) {
        if (!kept.contains(old->name().toLower())) module.removeParameter(old->name());
    }
    for (const ModuleForm::Parameter& parameter : parameters) {
        module.addParameter(parameter.name, parameter.dataType, typedValue(parameter), parameter.description);
    }
}

/** Puts a new port into the module, and on the screen if its sheet is open */
template <typename PortNode>
PortNode* addPort(NodeGraph& graph, QGraphicsScene* openScene, const QPointF& position)
{
    auto* port = new PortNode();
    port->setPos(position);
    graph.addNode(port);
    if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(openScene)) sheet->addNode(port);
    else if (openScene) openScene->addItem(port);
    return port;
}

void removePort(NodeGraph& graph, QGraphicsScene* openScene, NodeBase* port)
{
    if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(openScene)) sheet->removeNode(port);
    else if (openScene) openScene->removeItem(port);
    graph.removeNode(port);
    delete port;
}

template <typename PortNode>
QList<PortNode*> portsOf(const NodeGraph& graph)
{
    QList<PortNode*> ports;
    for (NodeBase* node : graph.nodes()) {
        if (auto* port = qobject_cast<PortNode*>(node)) ports.append(port);
    }
    return ports;
}

/** The port that a pin had, by its ID, or else a free one with the same name */
template <typename PortNode>
PortNode* portOf(const ModuleForm::Pin& pin, const QList<PortNode*>& ports, const QSet<QString>& taken)
{
    for (PortNode* port : ports) {
        if (!pin.nodeId.isEmpty() && port->nodeId() == pin.nodeId) return port;
    }
    for (PortNode* port : ports) {
        if (!taken.contains(port->nodeId()) && port->portName().compare(pin.name, Qt::CaseInsensitive) == 0) return port;
    }
    return nullptr;
}

/** Makes the ports of one side match the pins, from top to bottom */
template <typename PortNode>
void applyPins(const QList<ModuleForm::Pin>& pins, NodeGraph& graph, QGraphicsScene* openScene, qreal newX)
{
    const QList<PortNode*> before = portsOf<PortNode>(graph);
    QSet<QString> taken; // also by a pin further down, which can have a new name while a new pin has its old one
    for (const ModuleForm::Pin& pin : pins) taken.insert(pin.nodeId);
    qreal y = kFirstPortY;
    for (const ModuleForm::Pin& pin : pins) {
        PortNode* port = portOf(pin, before, taken);
        if (port) port->setPos(port->pos().x(), y);
        else port = addPort<PortNode>(graph, openScene, QPointF(newX, y));
        port->setPortName(pin.name);
        port->setPortDataType(pin.dataType);
        taken.insert(port->nodeId());
        y += kPortSpacing;
    }
    for (PortNode* port : before) {
        if (!taken.contains(port->nodeId())) removePort(graph, openScene, port);
    }
}

/** The sheet of the module, which is only loaded when something needs it */
NodeGraph* graphOf(ModuleDefinition& module)
{
    if (NodeGraph* graph = module.graph()) return graph;
    auto* graph = new NodeGraph(module.moduleName(), &module);
    if (!module.internalGraph().isEmpty()) {
        JsonSerializer serializer;
        serializer.deserializeGraph(graph, module.internalGraph());
    }
    module.setGraph(graph);
    return graph;
}

QGraphicsScene* openSceneOf(const NodeGraph& graph)
{
    for (const NodeBase* node : graph.nodes()) {
        if (node && node->scene()) return node->scene();
    }
    return nullptr;
}

} // namespace

QList<ModuleFormProblem> checkModuleForm(const ModuleForm& form, const ParameterNameTaken& isTaken)
{
    QList<ModuleFormProblem> problems;
    const auto add = [&problems](Part part, const QString& message) {
        if (!message.isEmpty()) problems.append({part, message});
    };

    if (form.name.isEmpty()) add(Part::Name, "Module name cannot be empty.");
    QSet<QString> inputs, outputs, parameters; // an input and an output may have the same name
    for (int row = 0; row < form.inputs.size(); ++row) add(Part::Inputs, pinProblem("Input", form.inputs[row].name, row, inputs));
    for (int row = 0; row < form.outputs.size(); ++row) add(Part::Outputs, pinProblem("Output", form.outputs[row].name, row, outputs));
    for (int row = 0; row < form.parameters.size(); ++row) add(Part::Parameters, parameterProblem(form.parameters[row], row, parameters, isTaken));
    return problems;
}

void applyModuleForm(const ModuleForm& form, ModuleDefinition& module)
{
    module.setModuleName(form.name);
    module.setDescription(form.description);
    applyParameters(form.parameters, module);

    NodeGraph* graph = graphOf(module);
    QGraphicsScene* openScene = openSceneOf(*graph);
    applyPins<PortInputNode>(form.inputs, *graph, openScene, kInputX);
    applyPins<PortOutputNode>(form.outputs, *graph, openScene, kOutputX);

    module.syncFromGraph(graph); // sorts the pins by height, and says that they changed
    emit module.moduleChanged();
}
