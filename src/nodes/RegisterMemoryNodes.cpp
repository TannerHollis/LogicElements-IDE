#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerMemoryNodes()
{
    // =========================================================================
    // 2. Registers & Memory Storage
    // =========================================================================
    registerNode("BoolRegister")
        .name("Bool Register")
        .category("Registers & Memory")
        .description("Internal boolean register (%B) for intermediate logic state and flags")
        .tags({"register", "bool", "boolean", "flag", "memory"})
        .color(QColor(230, 81, 0))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BoolRegisterNode(parent); })
        .build();

    registerNode("IntRegister")
        .name("Int Register")
        .category("Registers & Memory")
        .description("Integer storage register (%N) for whole numbers, counters, and states")
        .tags({"register", "int", "integer", "storage", "memory"})
        .color(QColor(106, 27, 154))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new IntRegisterNode(parent); })
        .build();

    registerNode("FloatRegister")
        .name("Float Register")
        .category("Registers & Memory")
        .description("32-bit floating point storage register (%F) for sensor data and calculations")
        .tags({"register", "float", "analog", "storage", "memory"})
        .color(QColor(0, 131, 143))
        .priority(3)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FloatRegisterNode(parent); })
        .build();

    registerNode("ComplexRegister")
        .name("Complex Register")
        .category("Registers & Memory")
        .description("Complex phasor (%C) storage register for protection and calculations")
        .tags({"register", "complex", "phasor", "storage", "memory"})
        .color(QColor(230, 81, 0))
        .priority(4)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ComplexRegisterNode(parent); })
        .build();

    registerNode("Constant")
        .name("Constant Value")
        .category("Registers & Memory")
        .description("Static literal constant (True, False, or Numeric)")
        .tags({"constant", "literal", "true", "false"})
        .color(QColor(84, 110, 122))
        .priority(5)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ConstantNode(parent); })
        .build();

    registerNode("BoolTag")
        .name("Bool Tag")
        .category("Tags & Off-Page Links")
        .description("Boolean cross-page signal link (send/receive tag)")
        .tags({"tag", "link", "rathole", "bool", "boolean", "page"})
        .color(QColor(126, 87, 194))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BoolTagNode(parent); })
        .build();

    registerNode("IntTag")
        .name("Int Tag")
        .category("Tags & Off-Page Links")
        .description("Integer cross-page signal link (send/receive tag)")
        .tags({"tag", "link", "rathole", "int", "integer", "page"})
        .color(QColor(0, 137, 123))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new IntTagNode(parent); })
        .build();

    registerNode("FloatTag")
        .name("Float Tag")
        .category("Tags & Off-Page Links")
        .description("Float cross-page signal link (send/receive tag)")
        .tags({"tag", "link", "rathole", "float", "analog", "page"})
        .color(QColor(251, 140, 0))
        .priority(3)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FloatTagNode(parent); })
        .build();

    registerNode("ComplexTag")
        .name("Complex Tag")
        .category("Tags & Off-Page Links")
        .description("Complex phasor cross-page signal link (send/receive tag)")
        .tags({"tag", "link", "rathole", "complex", "phasor", "page"})
        .color(QColor(156, 39, 176))
        .priority(4)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ComplexTagNode(parent); })
        .build();

    registerNode("Tag")
        .name("Tag")
        .category("Tags & Off-Page Links")
        .description("Generic cross-page signal link (send/receive tag)")
        .tags({"tag", "link", "rathole", "page"})
        .color(QColor(126, 87, 194))
        .priority(5)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BoolTagNode(parent); })
        .build();
}
