#include "stdafx.h"
#include "GenericLogicNode.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"

GenericLogicNode::GenericLogicNode(const QString& nodeType, QGraphicsItem* parent)
    : NodeBase(nodeType, parent)
{
    configureFromMetadata();
}

void GenericLogicNode::configureFromMetadata()
{
    NodeMetadata meta = NodeFactory::instance()->getNodeMetadata(nodeType());
    if (meta.typeId.isEmpty()) return;

    if (meta.defaultColor.isValid()) {
        setBackgroundColor(meta.defaultColor);
    }
    if (!meta.displayName.isEmpty()) {
        setTitle(meta.displayName);
    }

    // Set default properties from metadata
    for (auto it = meta.properties.begin(); it != meta.properties.end(); ++it) {
        if (!m_properties.contains(it.key())) {
            setProperty(it.key(), it.value());
        }
    }

    // Add pins from metadata if empty
    if (m_inputPins.isEmpty()) {
        for (const auto& pinDef : meta.inputPins) {
            addInputPin(pinDef.name, pinDef.dataType);
        }
    }
    if (m_outputPins.isEmpty()) {
        for (const auto& pinDef : meta.outputPins) {
            addOutputPin(pinDef.name, pinDef.dataType);
        }
    }
}
