#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../modules/ModuleNode.h"

void NodeFactory::registerIoNodes()
{
    // =========================================================================
    // 1. Board I/O Channels
    // =========================================================================
    registerNode("DigitalInput")
        .name("Digital Input")
        .category("Board I/O")
        .description("Physical digital input pin from target microcontroller")
        .tags({"io", "input", "hardware", "pin", "din", "board"})
        .color(QColor(46, 125, 50))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DigitalInputNode(parent); })
        .build();

    registerNode("DigitalOutput")
        .name("Digital Output")
        .category("Board I/O")
        .description("Physical digital output pin flushing to microcontroller GPIO")
        .tags({"io", "output", "hardware", "relay", "dout", "board"})
        .color(QColor(21, 101, 192))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DigitalOutputNode(parent); })
        .build();

    registerNode("AnalogInput")
        .name("Analog Input")
        .category("Board I/O")
        .description("Microcontroller ADC input with raw integer or scaled floating point output")
        .tags({"io", "input", "analog", "adc", "sensor", "ain", "voltage", "board"})
        .color(QColor(0, 137, 123))
        .priority(3)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AnalogInputNode(parent); })
        .build();

    registerNode("AnalogOutput")
        .name("Analog Output")
        .category("Board I/O")
        .description("Microcontroller DAC output taking floating-point engineering or voltage value")
        .tags({"io", "output", "analog", "dac", "actuator", "aout", "voltage", "board"})
        .color(QColor(0, 105, 92))
        .priority(4)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AnalogOutputNode(parent); })
        .build();

    // =========================================================================
    // 7. Serial Bus Elements
    // =========================================================================
    registerNode("I2C")
        .name("I2C Master (not supported yet)")
        .category("Serial Bus Master")
        .description("Not supported yet: it can't exchange data with a device")
        .tags({"serial", "i2c", "sensor", "hardware", "bus"})
        .color(QColor(0, 137, 123))
        .priority(70)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new I2CNode(parent); })
        .build();

    registerNode("SPI")
        .name("SPI Master (not supported yet)")
        .category("Serial Bus Master")
        .description("Not supported yet: it can't exchange data with a device")
        .tags({"serial", "spi", "sensor", "hardware", "bus"})
        .color(QColor(0, 137, 123))
        .priority(71)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SpiNode(parent); })
        .build();

    // =========================================================================
    // 10. Module Boundary Ports & Reusable Modules
    // =========================================================================
    registerNode("PortInput")
        .name("Port Input")
        .category("Module Ports")
        .description("Boundary input port receiving signals into the module")
        .tags({"port", "input", "module", "boundary", "inport"})
        .color(QColor(0, 180, 136))
        .priority(95)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PortInputNode(parent); })
        .build();

    registerNode("PortOutput")
        .name("Port Output")
        .category("Module Ports")
        .description("Boundary output port emitting signals from the module")
        .tags({"port", "output", "module", "boundary", "outport"})
        .color(QColor(230, 110, 40))
        .priority(96)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PortOutputNode(parent); })
        .build();

    registerNode("Module")
        .name("Module")
        .category("Project Modules")
        .description("Custom reusable project module instance")
        .tags({"module", "subcircuit", "custom", "instance"})
        .color(QColor(171, 71, 188))
        .priority(97)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ModuleNode(parent); })
        .build();

    registerNode("REGION")
        .name("Circuit Region")
        .category("Organization & Annotations")
        .description("Visual region box with top-left subtitle for grouping and organizing circuit sections")
        .tags({"region", "group", "box", "comment", "subtitle", "annotation", "organization"})
        .color(QColor(96, 125, 139))
        .priority(98)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RegionNode(parent); })
        .build();
}
