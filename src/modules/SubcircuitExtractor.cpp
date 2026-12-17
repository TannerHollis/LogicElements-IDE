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
#include <QtCore/QSet>
#include <QtCore/QMap>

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

    QSet<NodeBase*> selectedSet(selectedNodes.begin(), selectedNodes.end());

    // Compute bounding box
    QRectF bbox;
    for (int i = 0; i < selectedNodes.size(); ++i) {
        QRectF r = selectedNodes[i]->sceneBoundingRect();
        bbox = (i == 0) ? r : bbox.united(r);
    }
    QPointF center = bbox.center();

    ModuleDefinition* def = new ModuleDefinition(QUuid::createUuid().toString(), name, projectModel);
    NodeGraph* modGraph = new NodeGraph(name, def);

    // Identify connections in scene
    struct WireEndpoint {
        NodePin* outPin;
        NodePin* inPin;
    };
    QList<WireEndpoint> internalWires;
    QList<WireEndpoint> inWires;  // Signal into selection: outPin is external, inPin is internal
    QList<WireEndpoint> outWires; // Signal out of selection: outPin is internal, inPin is external

    for (QGraphicsItem* item : scene->items()) {
        if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
            NodePin* p1 = conn->startPin();
            NodePin* p2 = conn->endPin();
            if (!p1 || !p2) continue;

            NodePin* outPin = (p1->pinType() == PinType::Output) ? p1 : p2;
            NodePin* inPin = (p1->pinType() == PinType::Input) ? p1 : p2;

            NodeBase* srcNode = outPin->parentNode();
            NodeBase* dstNode = inPin->parentNode();
            if (!srcNode || !dstNode) continue;

            bool srcIn = selectedSet.contains(srcNode);
            bool dstIn = selectedSet.contains(dstNode);

            if (srcIn && dstIn) {
                internalWires.append(WireEndpoint{outPin, inPin});
            } else if (!srcIn && dstIn) {
                inWires.append(WireEndpoint{outPin, inPin});
            } else if (srcIn && !dstIn) {
                outWires.append(WireEndpoint{outPin, inPin});
            }
        }
    }

    // Remove selected nodes from current scene and current graph
    for (NodeBase* n : selectedNodes) {
        scene->removeNode(n);
        if (projectModel->currentGraph()) {
            projectModel->currentGraph()->removeNode(n);
        }
    }

    // Offset selected nodes so they appear near (200, 100) inside the module editor
    QPointF offset = bbox.topLeft() - QPointF(200, 100);
    for (NodeBase* n : selectedNodes) {
        n->setPos(n->pos() - offset);
        modGraph->addNode(n);
    }

    // Reconstruct internal connections inside modGraph
    for (const auto& wire : internalWires) {
        NodeConnection* internalConn = new NodeConnection(wire.outPin, wire.inPin);
        modGraph->addConnection(internalConn);
    }

    // Map input boundary wires to PortInput nodes
    // Ports of the same element go below each other
    constexpr qreal kPortSpacing = 100;
    QHash<NodeBase*, int> portsBeside;
    QHash<NodeBase*, int> portsBehind;
    QMap<NodePin*, PortInputNode*> createdInPorts;
    QSet<QString> usedInNames;
    int inPortIdx = 1;
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (!inPort) {
            inPort = new PortInputNode();
            QString baseName = wire.inPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("in", Qt::CaseInsensitive) == 0) {
                baseName = "in";
            }
            QString portName = baseName;
            while (usedInNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(inPortIdx++);
            }
            usedInNames.insert(portName.toLower());

            inPort->setPortName(portName);
            inPort->setPortDataType(wire.inPin->dataType());
            NodeBase* target = wire.inPin->parentNode();
            inPort->setPos(target->pos() + QPointF(-160, kPortSpacing * portsBeside[target]++));
            modGraph->addNode(inPort);
            createdInPorts.insert(wire.inPin, inPort);

            NodeConnection* internalConn = new NodeConnection(inPort->outputPins().first(), wire.inPin);
            modGraph->addConnection(internalConn);
        }
    }

    // Map output boundary wires to PortOutput nodes
    QMap<NodePin*, PortOutputNode*> createdOutPorts;
    QSet<QString> usedOutNames;
    int outPortIdx = 1;
    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (!outPort) {
            outPort = new PortOutputNode();
            QString baseName = wire.outPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("out", Qt::CaseInsensitive) == 0) {
                baseName = "out";
            }
            QString portName = baseName;
            while (usedOutNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(outPortIdx++);
            }
            usedOutNames.insert(portName.toLower());

            outPort->setPortName(portName);
            outPort->setPortDataType(wire.outPin->dataType());
            NodeBase* source = wire.outPin->parentNode();
            outPort->setPos(source->pos() + QPointF(200, kPortSpacing * portsBehind[source]++));
            modGraph->addNode(outPort);
            createdOutPorts.insert(wire.outPin, outPort);

            NodeConnection* internalConn = new NodeConnection(wire.outPin, outPort->inputPins().first());
            modGraph->addConnection(internalConn);
        }
    }

    // Register module in project
    def->setGraph(modGraph);
    projectModel->addModule(def);

    // Place ModuleNode instance on canvas
    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(center);
    if (setupConnectionsCallback) {
        setupConnectionsCallback(modNode);
    }

    scene->addNode(modNode);
    if (projectModel->currentGraph()) {
        projectModel->currentGraph()->addNode(modNode);
    }

    // Reconnect external wires to modNode
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (inPort) {
            NodePin* modInPin = modNode->getPinByName(inPort->portName(), PinType::Input);
            if (modInPin && wire.outPin) {
                NodeConnection* extConn = new NodeConnection(wire.outPin, modInPin);
                scene->addConnection(extConn);
                if (projectModel->currentGraph()) {
                    projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (outPort) {
            NodePin* modOutPin = modNode->getPinByName(outPort->portName(), PinType::Output);
            if (modOutPin && wire.inPin) {
                NodeConnection* extConn = new NodeConnection(modOutPin, wire.inPin);
                scene->addConnection(extConn);
                if (projectModel->currentGraph()) {
                    projectModel->currentGraph()->addConnection(extConn);
                }
            }
        }
    }

    result.success = true;
    result.moduleDefinition = def;
    result.moduleNode = modNode;
    return result;
}
