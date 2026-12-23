#include "stdafx.h"
#include "ElementSpec.h"
#include "LogicNodes.h"
#include "PortNodes.h"
#include "CodeBlockNode.h"
#include "../compiler/ElementWriting.h"
#include "../modules/ModuleNode.h"

// The elements with a class of their own: board I/O, registers, the constant, tags, the serial
// buses, module ports, modules, regions and code blocks. Their classes make their nodes, first pins and
// inspector rows; these descriptions give the palette, the help, the pins that depend on settings, and
// what writes them for the compiler.

namespace {

/** A setting, for the help only */
SettingSpec doc(const QString& key, const QString& type, const QString& value, const QString& help)
{
    SettingSpec s;
    s.key = key;
    s.kind = SettingSpec::Kind::Text;
    s.stored = false;
    s.docType = type;
    s.docDefault = value.isEmpty() ? QString("\"\"") : value;
    s.help = help;
    return s;
}

template <class Node>
ElementSpec element(const QString& type, const QString& name, const QString& category, const QString& summary, const QColor& color, int priority)
{
    ElementSpec e;
    e.type = type;
    e.name = name;
    e.category = category;
    e.summary = summary;
    e.color = color;
    e.priority = priority;
    e.make = [](QGraphicsItem* parent) -> NodeBase* { return new Node(parent); };
    return e;
}

// The pins that depend on settings

void analogInputPins(const ElementData& element, QVector<PinSpec>&, QVector<PinSpec>& outputs)
{
    for (PinSpec& pin : outputs) pin.type = element.getProperty("mode").toString() == "float" ? DataType::Float : DataType::Integer;
}

void constantPins(const ElementData& element, QVector<PinSpec>&, QVector<PinSpec>& outputs)
{
    for (PinSpec& pin : outputs) pin.type = constantType(element, pin.type);
}

void tagPins(const ElementData& element, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs)
{
    const auto type = static_cast<DataType>(element.getProperty("data_type").toInt());
    inputs.clear();
    outputs.clear();
    if (element.getProperty("direction").toString().toLower() == "send") {
        inputs.append({"In", type});
    } else {
        outputs.append({"Out", type});
    }
}

/** A pin of a code block: its type is a word, such as "bool". One like "float[4]" is a pin for each place, name_0 to name_3 */
void addCodePins(const QVariant& list, QVector<PinSpec>& pins)
{
    pins.clear();
    for (const QVariant& item : list.toList()) {
        const QVariantMap pin = item.toMap();
        const QString name = pin.value("name").toString().trimmed();
        const QString word = pin.value("type").toString().trimmed().toLower();
        if (name.isEmpty()) continue;
        const DataType type = word.startsWith("bool") ? DataType::Boolean : word.startsWith("int") ? DataType::Integer
                            : word.startsWith("complex") ? DataType::Complex : DataType::Float;
        const int open = static_cast<int>(word.indexOf('[')), close = static_cast<int>(word.indexOf(']', open));
        const int places = open >= 0 && close > open ? word.mid(open + 1, close - open - 1).trimmed().toInt() : 0;
        if (places < 1 || places > 32) {
            pins.append({name, type});
            continue;
        }
        for (int k = 0; k < places; ++k) pins.append({QString("%1_%2").arg(name).arg(k), type});
    }
}

void codeBlockPins(const ElementData& element, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs)
{
    addCodePins(element.getProperty("inputs"), inputs);
    addCodePins(element.getProperty("outputs"), outputs);
}

const SettingSpec registerAlias = doc("alias", "String", "", "Name of the register, used by tags, the HMI and the board's names. The compiler chooses its place unless address says");
const SettingSpec retentive = doc("retentive", "Bool", "false", "Keep the value through a restart, if the board's firmware saves it");

void addBoardIo(QVector<ElementSpec>& specs)
{
    const QString io = "Board I/O";
    ElementSpec din = element<DigitalInputNode>("DigitalInput", "Digital Input", io, "Reads a digital input of the board", QColor(46, 125, 50), 1);
    din.symbol = ElementSymbol::Arrow;
    din.write = writeDigitalInput;
    din.standard = "Microcontroller GPIO";
    din.details = "Its value is read at the start of each scan, before the logic runs.";
    din.tags = {"io", "input", "hardware", "pin", "din", "board"};
    din.outputs = {{"Out", DataType::Boolean, "State of the input"}};
    din.settings = {doc("address", "String", "%DIN0", "Input of the board, such as %DIN0"),
                    doc("alias", "String", "", "Name of the input. A name the board gives a pin also selects that pin")};
    din.disasm = "(no instruction emitted: it gives its address to the elements that read it)";
    specs.append(din);

    ElementSpec dout = element<DigitalOutputNode>("DigitalOutput", "Digital Output", io, "Switches a digital output of the board", QColor(21, 101, 192), 2);
    dout.symbol = ElementSymbol::Arrow;
    dout.write = writeDigitalOutput;
    dout.standard = "Microcontroller GPIO";
    dout.details = "Its value goes to the board at the end of each scan. When the program stops, or a scan fails, the output takes its safe state.";
    dout.tags = {"io", "output", "hardware", "relay", "dout", "board"};
    dout.inputs = {{"In", DataType::Boolean, "State for the output"}};
    dout.settings = {doc("address", "String", "%DOUT0", "Output of the board, such as %DOUT0"),
                     doc("alias", "String", "", "Name of the output. A name the board gives a pin also selects that pin"),
                     doc("safe_state", "Integer", "0", "State after the program stops or a scan fails: 0 for off, 1 for on")};
    dout.disasm = "[0000]  MOVE           DIN[0]       -            -> DOUT[0]";
    specs.append(dout);

    ElementSpec ain = element<AnalogInputNode>("AnalogInput", "Analog Input", io, "Reads an analog input of the board, unscaled or in engineering units", QColor(0, 137, 123), 3);
    ain.symbol = ElementSymbol::Arrow;
    ain.write = writeAnalogInput;
    ain.pinsOf = analogInputPins;
    ain.standard = "Microcontroller ADC";
    ain.details = "Unscaled, it gives the value from the board: volts for most boards. Scaled, the compiler maps raw_min..raw_max to scale_min..scale_max.";
    ain.formula = "Val = scale_min + (raw - raw_min) * (scale_max - scale_min) / (raw_max - raw_min)";
    ain.tags = {"io", "input", "analog", "adc", "sensor", "ain", "voltage", "board"};
    ain.outputs = {{"Val", DataType::Integer, "The value from the board, or the scaled value (Float)", {}, "Integer / Float"}};
    ain.settings = {doc("address", "String", "%AIN0", "Analog input of the board, such as %AIN0"),
                    doc("alias", "String", "", "Name of the input. A name the board gives a pin also selects that pin"),
                    doc("mode", "String", "raw", "raw: the value from the board. float: scaled to engineering units"),
                    doc("raw_min", "Float", "0.0", "Lowest value from the board, in volts for most boards"),
                    doc("raw_max", "Float", "3.3", "Highest value from the board, such as 3.3 for volts or 4095 for the counts of a 12-bit ADC"),
                    doc("scale_min", "Float", "0.0", "Value at raw_min, in engineering units"),
                    doc("scale_max", "Float", "100.0", "Value at raw_max, in engineering units"),
                    doc("units", "String", "%", "Name of the engineering unit"),
                    doc("clamp", "Bool", "true", "Keep the scaled value between scale_min and scale_max")};
    specs.append(ain);

    ElementSpec aout = element<AnalogOutputNode>("AnalogOutput", "Analog Output", io, "Drives an analog output of the board", QColor(0, 105, 92), 4);
    aout.symbol = ElementSymbol::Arrow;
    aout.write = writeAnalogOutput;
    aout.standard = "Microcontroller DAC";
    aout.details = "Its value goes to the board's DAC, or filtered PWM, at the end of each scan. When the program stops, or a scan fails, the output takes its safe value.";
    aout.tags = {"io", "output", "analog", "dac", "actuator", "aout", "voltage", "board"};
    aout.inputs = {{"Val", DataType::Float, "Value for the output"}};
    aout.settings = {doc("address", "String", "%AOUT0", "Analog output of the board, such as %AOUT0"),
                     doc("alias", "String", "", "Name of the output. A name the board gives a pin also selects that pin"),
                     doc("safe_value", "Float", "0.0", "Value after the program stops or a scan fails")};
    specs.append(aout);
}

void addMemory(QVector<ElementSpec>& specs)
{
    const QString memory = "Registers & Memory";
    struct Register { const char* type; const char* name; const char* letter; DataType data; QColor color; bool initial; const char* initialDefault; const char* tag; };
    int priority = 1;
    for (const Register& r : {Register{"BoolRegister", "Bool Register", "B", DataType::Boolean, QColor(230, 81, 0), false, "", "bool"},
                              Register{"IntRegister", "Int Register", "N", DataType::Integer, QColor(106, 27, 154), true, "0", "int"},
                              Register{"FloatRegister", "Float Register", "F", DataType::Float, QColor(0, 131, 143), true, "0.0", "float"},
                              Register{"ComplexRegister", "Complex Register", "C", DataType::Complex, QColor(230, 81, 0), false, "", "complex"}}) {
        const QString kind = QString(r.tag);
        const QString summary = QString("Keeps a %1 value in a register (%%2) between scans").arg(kind == "bool" ? "boolean" : kind == "int" ? "whole-number" : kind == "float" ? "floating-point" : "complex", r.letter);
        ElementSpec e = kind == "bool"  ? element<BoolRegisterNode>(r.type, r.name, memory, summary, r.color, priority)
                      : kind == "int"   ? element<IntRegisterNode>(r.type, r.name, memory, summary, r.color, priority)
                      : kind == "float" ? element<FloatRegisterNode>(r.type, r.name, memory, summary, r.color, priority)
                                        : element<ComplexRegisterNode>(r.type, r.name, memory, summary, r.color, priority);
        ++priority;
        e.write = kind == "bool" ? writeBoolRegister : kind == "int" ? writeIntRegister : kind == "float" ? writeFloatRegister : writeComplexRegister;
        e.symbol = ElementSymbol::Register;
        e.standard = QString("Register (%%1)").arg(r.letter);
        e.details = "Other elements, tags and the HMI read and write it by its name. Unwired, it keeps the last value written to it.";
        e.tags = {"register", kind, "storage", "memory"};
        e.inputs = {{"In", r.data, "Value to store"}};
        e.outputs = {{"Out", r.data, "Stored value"}};
        e.settings = {doc("address", "String", "", QString("Place of the register, such as %%10. Empty: the compiler chooses").arg(r.letter)), registerAlias};
        if (r.initial) {
            SettingSpec initial = doc("initialValue", kind == "int" ? "Integer" : "Float", r.initialDefault, "Value at the start");
            initial.json = "value";
            e.settings.append(initial);
        }
        e.settings.append(retentive);
        specs.append(e);
    }

    ElementSpec c = element<ConstantNode>("Constant", "Constant Value", memory, "A fixed value: true or false, a whole number, or a floating-point number", QColor(84, 110, 122), 5);
    c.write = writeConstant;
    c.pinsOf = constantPins;
    c.standard = "Literal";
    c.details = "The compiler puts the value into the instructions that read it.";
    c.tags = {"constant", "literal", "true", "false"};
    c.outputs = {{"Out", DataType::Boolean, "The value", {}, "Bool / Integer / Float"}};
    c.settings = {doc("dataType", "String", "Boolean", "Boolean, Integer or Float"),
                  doc("value", "Bool / Integer / Float", "true", "The value")};
    specs.append(c);
}

void addTags(QVector<ElementSpec>& specs)
{
    const QString tags = "Tags & Off-Page Links";
    struct Tag { const char* type; const char* name; const char* kind; DataType data; QColor color; };
    int priority = 1;
    for (const Tag& t : {Tag{"BoolTag", "Bool Tag", "Boolean", DataType::Boolean, QColor(126, 87, 194)}, Tag{"IntTag", "Int Tag", "Integer", DataType::Integer, QColor(0, 137, 123)},
                         Tag{"FloatTag", "Float Tag", "Float", DataType::Float, QColor(251, 140, 0)}, Tag{"ComplexTag", "Complex Tag", "Complex", DataType::Complex, QColor(156, 39, 176)},
                         Tag{"Tag", "Tag", "", DataType::Boolean, QColor(126, 87, 194)}}) {
        const QString kind = t.kind;
        const QString summary = kind.isEmpty() ? QString("Links a signal across pages by name: one tag sends, others receive")
                                               : QString("Links %1 %2 signal across pages by name: one tag sends, others receive").arg(kind == "Integer" ? "an" : "a", kind.toLower());
        ElementSpec e = kind == "Integer" ? element<IntTagNode>(t.type, t.name, tags, summary, t.color, priority)
                      : kind == "Float"   ? element<FloatTagNode>(t.type, t.name, tags, summary, t.color, priority)
                      : kind == "Complex" ? element<ComplexTagNode>(t.type, t.name, tags, summary, t.color, priority)
                                          : element<BoolTagNode>(t.type, t.name, tags, summary, t.color, priority);
        ++priority;
        e.write = writeTag;
        e.pinsOf = tagPins;
        e.standard = "Tag";
        e.details = QString("A tag that sends has an input; a tag that receives has an output with the value sent under its name, without a wire across the pages.%1")
                        .arg(kind.isEmpty() ? " It starts as a Bool Tag; its data type can change." : "");
        e.tags = {"tag", "link", "rathole", "page"};
        if (!kind.isEmpty()) e.tags << QString(t.type).chopped(3).toLower();
        const QString docType = kind.isEmpty() ? "Bool / Integer / Float / Complex Phasor" : QString();
        e.inputs = {{"In", t.data, "Value to send, on a tag that sends", {}, docType}};
        e.outputs = {{"Out", t.data, "Value received, on a tag that receives", {}, docType}};
        e.settings = {doc("tag_name", "String", "TAG_1", "Name that links the tags"),
                      doc("direction", "String", "receive", "send or receive"),
                      doc("data_type", "Integer", kind.isEmpty() || kind == "Boolean" ? "0" : kind == "Integer" ? "1" : kind == "Float" ? "2" : "5", "0 Boolean, 1 Integer, 2 Float, 5 Complex")};
        specs.append(e);
    }
}

void addBuses(QVector<ElementSpec>& specs)
{
    const QString bus = "Serial Bus Master";
    const QString summary = "Not supported yet: it can't exchange data with a device, and a circuit with it doesn't compile";
    const QString unsupported = "%1 blocks can't exchange data with a device yet. Remove the block, or use a custom node.";
    auto pins = [](ElementSpec& e) {
        e.inputs = {{"Trigger", DataType::Boolean, "Starts a transfer"}};
        e.outputs = {{"Status", DataType::Boolean, "The device answered"}, {"Data", DataType::Float, "Value read"}};
    };
    ElementSpec i2c = element<I2CNode>("I2C", "I2C Master (not supported yet)", bus, summary, QColor(0, 137, 123), 70);
    i2c.standard = "I2C";
    i2c.tags = {"serial", "i2c", "sensor", "hardware", "bus"};
    pins(i2c);
    i2c.unsupported = unsupported.arg("I2C");
    i2c.settings = {doc("dev_addr", "String", "0x48", "7-bit address of the device"),
                    doc("reg", "Integer", "0", "Register of the device"),
                    doc("speed", "String", "100 kHz (Standard)", "Clock of the bus"),
                    doc("poll_rate_ms", "Integer", "100", "Time between reads, in milliseconds")};
    specs.append(i2c);

    ElementSpec spi = element<SpiNode>("SPI", "SPI Master (not supported yet)", bus, summary, QColor(0, 137, 123), 71);
    spi.standard = "SPI";
    spi.tags = {"serial", "spi", "sensor", "hardware", "bus"};
    pins(spi);
    spi.unsupported = unsupported.arg("SPI");
    spi.settings = {doc("cs_pin", "Integer", "10", "Pin that selects the device"),
                    doc("speed", "String", "4 MHz", "Clock of the bus"),
                    doc("mode", "Integer", "0", "SPI mode, 0 to 3"),
                    doc("poll_rate_ms", "Integer", "0", "Time between reads, in milliseconds. 0: on Trigger only")};
    specs.append(spi);
}

void addModules(QVector<ElementSpec>& specs)
{
    const QString ports = "Module Ports";
    ElementSpec in = element<PortInputNode>("PortInput", "Port Input", ports, "Brings a signal into a module", QColor(0, 180, 136), 95);
    in.symbol = ElementSymbol::Arrow;
    in.details = "Each Port Input of a module is an input of its instances.";
    in.tags = {"port", "input", "module", "boundary", "inport"};
    in.outputs = {{"out", DataType::Boolean, "The signal wired to the instance", {}, "Bool / Integer / Float / Complex Phasor"}};
    in.settings = {doc("port_name", "String", "in1", "Name of the input on the instances"),
                   doc("data_type", "Integer", "0", "0 Boolean, 1 Integer, 2 Float, 5 Complex")};
    specs.append(in);

    ElementSpec out = element<PortOutputNode>("PortOutput", "Port Output", ports, "Takes a signal out of a module", QColor(230, 110, 40), 96);
    out.symbol = ElementSymbol::Arrow;
    out.details = "Each Port Output of a module is an output of its instances.";
    out.tags = {"port", "output", "module", "boundary", "outport"};
    out.inputs = {{"in", DataType::Boolean, "The signal for the instance's output", {}, "Bool / Integer / Float / Complex Phasor"}};
    out.settings = {doc("port_name", "String", "out1", "Name of the output on the instances"),
                    doc("data_type", "Integer", "0", "0 Boolean, 1 Integer, 2 Float, 5 Complex")};
    specs.append(out);

    ElementSpec module = element<ModuleNode>("Module", "Module", "Project Modules", "An instance of a module of the project", QColor(171, 71, 188), 97);
    module.symbol = "[ IC ]";
    module.details = "Its pins are the module's Port Inputs and Port Outputs. The compiler puts a copy of the module's circuit in its place.";
    module.tags = {"module", "subcircuit", "custom", "instance"};
    module.settings = {doc("alias", "String", "", "Name of the instance")};
    specs.append(module);

    ElementSpec region = element<RegionNode>("REGION", "Circuit Region", "Organization & Annotations", "A box with a subtitle, to group part of a circuit", QColor(96, 125, 139), 98);
    region.details = "It only marks the page: the compiler ignores it.";
    region.tags = {"region", "group", "box", "comment", "subtitle", "annotation", "organization"};
    region.settings = {doc("subtitle", "String", "Region", "Text at the top left"),
                       doc("note", "String", "", "Notes about the region"),
                       doc("width", "Float", "320.0", "Width on the page"),
                       doc("height", "Float", "200.0", "Height on the page")};
    specs.append(region);
}

void addCodeBlocks(QVector<ElementSpec>& specs)
{
    ElementSpec hdl;
    hdl.type = "HDL_BLOCK";
    hdl.name = "HDL Block";
    hdl.category = "Embedded Code";
    hdl.summary = "Statements that the compiler turns into gates, arithmetic, multiplexers and registers (wire/reg)";
    hdl.color = QColor(40, 53, 147);
    hdl.symbol = "{ ; }";
    hdl.priority = 99;
    hdl.make = [](QGraphicsItem* parent) -> NodeBase* { return new CodeBlockNode(parent, "HDL_BLOCK"); };
    hdl.write = writeCodeBlock;
    hdl.pinsOf = codeBlockPins;
    hdl.standard = "LogicElements Hardware Description Language (HDL)";
    hdl.details = "'wire' statements define combinational nets and 'reg' statements registers that update once per scan. It has the complex functions too "
                  "(polar2complex, rect2complex, .real/.imag/.mag/.angle). The compiler turns the block into elements: no interpreter runs on the board.";
    hdl.formula = "'wire': no delay. 'reg': one scan of delay (z^-1), all assigned together. Conditions become multiplexers.";
    hdl.tags = {"hdl", "wire", "reg", "verilog", "code", "block", "c-style", "algorithm", "embedded", "hardware", "deterministic"};
    const QString any = "Bool / Integer / Float / Complex Phasor";
    hdl.inputs = {{"in_a", DataType::Float, "An input. The editor sets their names and types", {}, any},
                  {"in_b", DataType::Float, "Another input", {}, any}};
    hdl.outputs = {{"out", DataType::Float, "An output. The editor sets their names and types", {}, any}};
    hdl.settings = {doc("code", "String", "out = in_a + in_b;", "The statements"),
                    doc("inputs", "Array", "[{in_a, float}, {in_b, float}]", "Inputs: [{name, type}]"),
                    doc("outputs", "Array", "[{out, float}]", "Outputs: [{name, type}]")};
    hdl.docFile = "HDL_BLOCK_GUIDE.md";
    specs.append(hdl);

    ElementSpec old = hdl;
    old.type = "CODE_BLOCK";
    old.name = "Code Block (HDL)";
    old.summary = "The HDL Block under its older name, for older projects";
    old.priority = 100;
    old.make = [](QGraphicsItem* parent) -> NodeBase* { return new CodeBlockNode(parent, "CODE_BLOCK"); };
    old.tags = {"code", "c", "c-style", "hdl", "script", "algorithm", "embedded", "block"};
    specs.append(old);
}

} // namespace

namespace ElementSpecs {

void addOwnClasses(QVector<ElementSpec>& specs)
{
    addBoardIo(specs);
    addMemory(specs);
    addTags(specs);
    addBuses(specs);
    addModules(specs);
    addCodeBlocks(specs);
}

} // namespace ElementSpecs
