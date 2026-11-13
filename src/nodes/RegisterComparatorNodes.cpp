#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerComparatorNodes()
{
    // =========================================================================
    // Numeric & Boolean Comparators
    // =========================================================================
    registerNode("CMP_GT")
        .name("Greater Than (>)")
        .category("Math & Comparators")
        .description("Comparison: Out = A > B")
        .tags({"compare", "gt", "greater", "boolean"})
        .color(QColor(92, 107, 115))
        .priority(50)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpGtNode(parent); })
        .build();

    registerNode("CMP_LT")
        .name("Less Than (<)")
        .category("Math & Comparators")
        .description("Comparison: Out = A < B")
        .tags({"compare", "lt", "less", "boolean"})
        .color(QColor(92, 107, 115))
        .priority(51)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpLtNode(parent); })
        .build();

    registerNode("CMP_GE")
        .name("Greater Equal (>=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A >= B")
        .tags({"compare", "ge", "greater", "equal"})
        .color(QColor(92, 107, 115))
        .priority(52)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpGeNode(parent); })
        .build();

    registerNode("CMP_LE")
        .name("Less Equal (<=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A <= B")
        .tags({"compare", "le", "less", "equal"})
        .color(QColor(92, 107, 115))
        .priority(53)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpLeNode(parent); })
        .build();

    registerNode("CMP_EQ")
        .name("Equal (==)")
        .category("Math & Comparators")
        .description("Comparison: Out = A == B")
        .tags({"compare", "eq", "equal"})
        .color(QColor(92, 107, 115))
        .priority(54)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpEqNode(parent); })
        .build();

    registerNode("CMP_NE")
        .name("Not Equal (!=)")
        .category("Math & Comparators")
        .description("Comparison: Out = A != B")
        .tags({"compare", "ne", "notequal"})
        .color(QColor(92, 107, 115))
        .priority(55)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CmpNeNode(parent); })
        .build();
}
