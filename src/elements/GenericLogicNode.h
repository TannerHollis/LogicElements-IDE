#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"

class GenericLogicNode : public NodeBase
{
    Q_OBJECT

public:
    explicit GenericLogicNode(const QString& nodeType, QGraphicsItem* parent = nullptr);
    virtual ~GenericLogicNode() override = default;

    void configureFromMetadata();
};
