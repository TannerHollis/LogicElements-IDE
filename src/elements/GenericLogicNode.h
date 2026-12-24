#pragma once

#include <QtWidgets/QGraphicsItem>
#include <QtCore/QString>
#include "../nodes/NodeBase.h"

class GenericLogicNode : public NodeBase
{
    Q_OBJECT

public:
    explicit GenericLogicNode(const QString& nodeType, QGraphicsItem* parent = nullptr);
    virtual ~GenericLogicNode() override = default;

    void configureFromMetadata();
};
