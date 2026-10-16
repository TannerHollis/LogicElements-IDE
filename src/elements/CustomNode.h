#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"
#include "../nodes/CustomNodeDefinition.h"

class CustomNode : public NodeBase
{
    Q_OBJECT

public:
    explicit CustomNode(QGraphicsItem* parent = nullptr);
    explicit CustomNode(const CustomNodeDefinition& def, QGraphicsItem* parent = nullptr);
    ~CustomNode() override = default;

    const CustomNodeDefinition& definition() const { return m_definition; }
    void setDefinition(const CustomNodeDefinition& def);

    void syncConfiguration() override;
    void serializeToJson(QJsonObject& el, const BoardProfile& board,
                         QMap<NodeBase*, QString>& nodeAddresses,
                         int& autoDinIdx, int& autoDoutIdx) const override;

    // Direct property helpers for custom properties
    QVariant customProperty(const QString& key) const;
    void setCustomProperty(const QString& key, const QVariant& value);

private:
    void applyDefinition();

    CustomNodeDefinition m_definition;
};
