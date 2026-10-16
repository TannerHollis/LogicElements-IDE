#include "stdafx.h"
#include "CustomNode.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeFactory.h"

CustomNode::CustomNode(QGraphicsItem* parent)
    : NodeBase("CustomNode", parent)
{
}

CustomNode::CustomNode(const CustomNodeDefinition& def, QGraphicsItem* parent)
    : NodeBase(def.typeId, parent)
{
    setDefinition(def);
}

void CustomNode::setDefinition(const CustomNodeDefinition& def)
{
    m_definition = def;
    m_nodeType = def.typeId;
    applyDefinition();
}

void CustomNode::applyDefinition()
{
    setTitle(m_definition.displayName.isEmpty() ? m_definition.typeId : m_definition.displayName);
    if (m_definition.color.isValid()) {
        setBackgroundColor(m_definition.color);
    }

    clearPins();

    for (const auto& pin : m_definition.inputs) {
        addInputPin(pin.name, pin.dataType);
    }

    for (const auto& pin : m_definition.outputs) {
        addOutputPin(pin.name, pin.dataType);
    }

    // Initialize default properties if not already set
    for (const auto& prop : m_definition.properties) {
        if (!m_properties.contains(prop.key) && prop.defaultValue.isValid()) {
            setProperty(prop.key, prop.defaultValue);
        }
    }

    updateNodeSize();
    layoutPins();
    update();
}

void CustomNode::syncConfiguration()
{
    // If definition is empty but typeId is known, try to retrieve from NodeFactory
    if (m_definition.typeId.isEmpty() && !m_nodeType.isEmpty()) {
        NodeFactory* factory = NodeFactory::instance();
        if (factory && factory->isCustomNodeType(m_nodeType)) {
            m_definition = factory->getCustomNodeDefinition(m_nodeType);
            applyDefinition();
        }
    }

    // Ensure properties exist
    for (const auto& prop : m_definition.properties) {
        if (!m_properties.contains(prop.key) && prop.defaultValue.isValid()) {
            setProperty(prop.key, prop.defaultValue);
        }
    }
}

QVariant CustomNode::customProperty(const QString& key) const
{
    return getProperty(key);
}

void CustomNode::setCustomProperty(const QString& key, const QVariant& value)
{
    setProperty(key, value);
    emit propertyChanged(key, value);
    update();
}

void CustomNode::serializeToJson(QJsonObject& el, const BoardProfile& board,
                                 QMap<NodeBase*, QString>& nodeAddresses,
                                 int& autoDinIdx, int& autoDoutIdx) const
{
    Q_UNUSED(board);
    Q_UNUSED(nodeAddresses);
    Q_UNUSED(autoDinIdx);
    Q_UNUSED(autoDoutIdx);
    el["type"] = "LE_CUSTOM";
    el["custom_type"] = m_definition.typeId;
    el["function_id"] = static_cast<int>(m_definition.functionId);
}
