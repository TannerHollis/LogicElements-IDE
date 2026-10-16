#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"
#include "../elements/GenericLogicNode.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/CustomNode.h"
#include "../variables/VariableNode.h"
#include "../variables/VariableReferenceNode.h"
#include "../modules/ModuleNode.h"
#include "../elements/PortNodes.h"
#include "NodeDefaultConfigurator.h"
#include "../utils/Logger.h"
#include <QtCore/QDebug>
#include <QtCore/QRegularExpression>

NodeFactory* NodeFactory::s_instance = nullptr;

NodeFactory::NodeFactory(QObject* parent)
    : QObject(parent)
{
}

NodeFactory::~NodeFactory()
{
}

NodeFactory* NodeFactory::instance()
{
    if (!s_instance) {
        s_instance = new NodeFactory();
        s_instance->initializeDefaultNodes();
    }
    return s_instance;
}

NodeRegistrationBuilder NodeFactory::registerNode(const QString& typeId)
{
    return NodeRegistrationBuilder(typeId);
}

void NodeFactory::registerNodeType(const QString& typeId, const NodeMetadata& metadata, std::function<NodeBase*(QGraphicsItem*)> createFunc)
{
    validateRegistration(typeId, metadata);
    
    m_nodeMetadata[typeId] = metadata;
    m_nodeCreators[typeId] = createFunc;
    
    LOG_DEBUG_F(LogCategory::Nodes, "Registered node type: %s in category: %s", 
                typeId.toLocal8Bit().constData(),
                metadata.category.toLocal8Bit().constData());
    
    emit nodeTypeRegistered(typeId);
}

void NodeFactory::unregisterNodeType(const QString& typeId)
{
    m_nodeMetadata.remove(typeId);
    m_nodeCreators.remove(typeId);
    m_customDefinitions.remove(typeId);
    
    LOG_DEBUG_F(LogCategory::Nodes, "Unregistered node type: %s", 
                typeId.toLocal8Bit().constData());
    
    emit nodeTypeUnregistered(typeId);
}

void NodeFactory::registerCustomNode(const CustomNodeDefinition& def)
{
    if (!def.isValid()) {
        LOG_WARNING_F(LogCategory::Nodes, "Cannot register invalid custom node: %s", def.typeId.toLocal8Bit().constData());
        return;
    }

    m_customDefinitions[def.typeId] = def;

    NodeMetadata meta;
    meta.typeId = def.typeId;
    meta.displayName = def.displayName.isEmpty() ? def.typeId : def.displayName;
    meta.category = def.category.isEmpty() ? "Board Peripherals" : def.category;
    meta.description = def.description.trimmed().isEmpty() ? QString("%1 custom peripheral").arg(meta.displayName) : def.description;
    meta.defaultColor = def.color.isValid() ? def.color : QColor("#7B1FA2");
    meta.tags = QStringList() << "custom" << "board" << "peripheral";

    for (const auto& prop : def.properties) {
        meta.properties[prop.key] = prop.defaultValue;
    }

    auto creatorLambda = [def](QGraphicsItem* parent) -> NodeBase* {
        return new CustomNode(def, parent);
    };

    registerNodeType(def.typeId, meta, creatorLambda);
}

void NodeFactory::unregisterCustomNode(const QString& typeId)
{
    m_customDefinitions.remove(typeId);
    unregisterNodeType(typeId);
}

bool NodeFactory::isCustomNodeType(const QString& typeId) const
{
    return m_customDefinitions.contains(typeId);
}

CustomNodeDefinition NodeFactory::getCustomNodeDefinition(const QString& typeId) const
{
    return m_customDefinitions.value(typeId);
}

QList<CustomNodeDefinition> NodeFactory::getRegisteredCustomNodes() const
{
    return m_customDefinitions.values();
}

static inline QString normalizeTypeId(const QString& typeId)
{
    if (typeId.compare("ANALOGOUTPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("AnalogOutput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("ANALOG_OUTPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("AnalogOutput");
    }
    if (typeId.compare("ANALOGINPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("AnalogInput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("ANALOG_INPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("AnalogInput");
    }
    if (typeId.compare("DIGITALINPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("DigitalInput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("DIGITAL_INPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("DigitalInput");
    }
    if (typeId.compare("DIGITALOUTPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("DigitalOutput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("DIGITAL_OUTPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("DigitalOutput");
    }
    if (typeId == "OVERCURRENT") {
        return QStringLiteral("OVERCURRENT_51");
    }
    if (typeId.compare("PORT_INPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("PortInput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("InPort", Qt::CaseInsensitive) == 0 ||
        typeId.compare("PORTINPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("PortInput");
    }
    if (typeId.compare("PORT_OUTPUT", Qt::CaseInsensitive) == 0 ||
        typeId.compare("PortOutput", Qt::CaseInsensitive) == 0 ||
        typeId.compare("OutPort", Qt::CaseInsensitive) == 0 ||
        typeId.compare("PORTOUTPUT", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("PortOutput");
    }
    if (typeId.compare("MODULE", Qt::CaseInsensitive) == 0 ||
        typeId.compare("ModuleNode", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Module");
    }
    if (typeId.compare("REGION", Qt::CaseInsensitive) == 0 ||
        typeId.compare("RegionNode", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("REGION");
    }
    return typeId;
}

bool NodeFactory::isPortNodeType(const QString& typeId)
{
    QString norm = normalizeTypeId(typeId);
    return (norm == "PortInput" || norm == "PortOutput");
}

NodeBase* NodeFactory::createNode(const QString& typeId, QGraphicsItem* parent)
{
    const QString normTypeId = normalizeTypeId(typeId);
    if (!isValidNodeType(normTypeId)) {
        LOG_WARNING_F(LogCategory::Nodes, "Unknown node type: %s", 
                      typeId.toLocal8Bit().constData());
        return nullptr;
    }
    
    if (!canCreateNode(normTypeId)) {
        LOG_WARNING_F(LogCategory::Nodes, "Cannot create node of type: %s", 
                      typeId.toLocal8Bit().constData());
        return nullptr;
    }
    
    auto createFunc = m_nodeCreators[normTypeId];
    NodeBase* node = createFunc(parent);
    
    if (!node) {
        LOG_ERROR_F(LogCategory::Nodes, "Failed to create node of type: %s", 
                    typeId.toLocal8Bit().constData());
        return nullptr;
    }
    
    LOG_DEBUG_F(LogCategory::Nodes, "Created node of type: %s", 
                typeId.toLocal8Bit().constData());
    return node;
}

NodeBase* NodeFactory::createNodeWithDefaults(const QString& typeId,
                                              const BoardProfile& profile,
                                              const ProjectModel* projectModel,
                                              QGraphicsItem* parent)
{
    NodeBase* node = createNode(typeId, parent);
    if (node) {
        NodeDefaultConfigurator::configureNode(node, profile, projectModel);
    }
    return node;
}

QStringList NodeFactory::getAvailableNodeTypes() const
{
    QStringList types = m_nodeMetadata.keys();
    types.sort();
    return types;
}

QStringList NodeFactory::getNodeTypesByCategory(const QString& category) const
{
    QStringList types;
    for (auto it = m_nodeMetadata.begin(); it != m_nodeMetadata.end(); ++it) {
        if (it.value().category == category) {
            types.append(it.key());
        }
    }
    types.sort();
    return types;
}

QStringList NodeFactory::getNodeTypesByTag(const QString& tag) const
{
    QStringList types;
    for (auto it = m_nodeMetadata.begin(); it != m_nodeMetadata.end(); ++it) {
        if (it.value().tags.contains(tag, Qt::CaseInsensitive)) {
            types.append(it.key());
        }
    }
    types.sort();
    return types;
}

QStringList NodeFactory::searchNodeTypes(const QString& query) const
{
    QStringList results;
    QString lowerQuery = query.toLower();
    
    for (auto it = m_nodeMetadata.begin(); it != m_nodeMetadata.end(); ++it) {
        const NodeMetadata& metadata = it.value();
        
        // Search in name, description, and tags
        if (metadata.displayName.toLower().contains(lowerQuery) ||
            metadata.description.toLower().contains(lowerQuery) ||
            metadata.tags.contains(lowerQuery, Qt::CaseInsensitive)) {
            results.append(it.key());
        }
    }
    
    // Sort by priority, then alphabetically
    std::sort(results.begin(), results.end(), [this](const QString& a, const QString& b) {
        int priorityA = m_nodeMetadata[a].priority;
        int priorityB = m_nodeMetadata[b].priority;
        if (priorityA != priorityB) {
            return priorityA < priorityB;
        }
        return a < b;
    });
    
    return results;
}

NodeMetadata NodeFactory::getNodeMetadata(const QString& typeId) const
{
    return m_nodeMetadata.value(normalizeTypeId(typeId));
}

QStringList NodeFactory::getCategories() const
{
    QSet<QString> categories;
    for (const NodeMetadata& metadata : m_nodeMetadata.values()) {
        categories.insert(metadata.category);
    }
    
    QStringList result = categories.values();
    result.sort();
    return result;
}

QStringList NodeFactory::getTags() const
{
    QSet<QString> tags;
    for (const NodeMetadata& metadata : m_nodeMetadata.values()) {
        for (const QString& tag : metadata.tags) {
            tags.insert(tag);
        }
    }
    
    QStringList result = tags.values();
    result.sort();
    return result;
}

NodeInfo NodeFactory::getNodeInfo(const QString& typeId) const
{
    const QString normTypeId = normalizeTypeId(typeId);
    if (!isValidNodeType(normTypeId)) {
        return NodeInfo();
    }
    
    const NodeMetadata& metadata = m_nodeMetadata[normTypeId];
    return metadataToNodeInfo(normTypeId, metadata);
}

void NodeFactory::initializeDefaultNodes()
{
    LOG_DEBUG(LogCategory::Nodes, "Initializing default LogicElements v2 node types");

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
    // 2. Registers & Memory Storage
    // =========================================================================
    registerNode("BoolRegister")
        .name("Bool Register")
        .category("Registers & Memory")
        .description("Internal boolean register (%M) for intermediate logic state and flags")
        .tags({"register", "bool", "boolean", "flag", "memory"})
        .color(QColor(230, 81, 0))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BoolRegisterNode(parent); })
        .build();

    registerNode("IntRegister")
        .name("Int Register")
        .category("Registers & Memory")
        .description("Integer storage register (%I) for whole numbers, counters, and states")
        .tags({"register", "int", "integer", "storage", "memory"})
        .color(QColor(106, 27, 154))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new IntRegisterNode(parent); })
        .build();

    registerNode("FloatRegister")
        .name("Float Register")
        .category("Registers & Memory")
        .description("32-bit floating point storage register (%R) for sensor data and calculations")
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

    // =========================================================================
    // 2. Combinational Logic
    // =========================================================================
    registerNode("AND")
        .name("AND Gate")
        .category("Combinational Logic")
        .description("Logical AND: Out = A && B")
        .tags({"logic", "gate", "boolean", "and"})
        .color(QColor(30, 136, 229))
        .priority(10)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AndNode(parent); })
        .build();

    registerNode("OR")
        .name("OR Gate")
        .category("Combinational Logic")
        .description("Logical OR: Out = A || B")
        .tags({"logic", "gate", "boolean", "or"})
        .color(QColor(30, 136, 229))
        .priority(11)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new OrNode(parent); })
        .build();

    registerNode("NOT")
        .name("NOT Gate")
        .category("Combinational Logic")
        .description("Logical NOT inverter: Out = !In")
        .tags({"logic", "gate", "boolean", "not", "inverter"})
        .color(QColor(30, 136, 229))
        .priority(12)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NotNode(parent); })
        .build();

    registerNode("XOR")
        .name("XOR Gate")
        .category("Combinational Logic")
        .description("Logical Exclusive-OR: Out = A ^ B")
        .tags({"logic", "gate", "boolean", "xor"})
        .color(QColor(30, 136, 229))
        .priority(13)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new XorNode(parent); })
        .build();

    registerNode("NAND")
        .name("NAND Gate")
        .category("Combinational Logic")
        .description("Logical NAND: Out = !(A && B)")
        .tags({"logic", "gate", "boolean", "nand"})
        .color(QColor(30, 136, 229))
        .priority(14)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NandNode(parent); })
        .build();

    registerNode("NOR")
        .name("NOR Gate")
        .category("Combinational Logic")
        .description("Logical NOR: Out = !(A || B)")
        .tags({"logic", "gate", "boolean", "nor"})
        .color(QColor(30, 136, 229))
        .priority(15)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NorNode(parent); })
        .build();

    registerNode("MUX")
        .name("Multiplexer (MUX)")
        .category("Combinational Logic")
        .description("Digital 2-to-1 Multiplexer: Out = Sel ? B : A")
        .tags({"logic", "multiplexer", "mux", "select"})
        .color(QColor(30, 136, 229))
        .priority(16)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MuxNode(parent); })
        .build();

    // =========================================================================
    // 3. Latches & Triggers
    // =========================================================================
    registerNode("RTRIG")
        .name("Rising Edge (RTRIG)")
        .category("Latches & Triggers")
        .description("Generates single-cycle pulse on 0 -> 1 low-to-high transition")
        .tags({"edge", "pulse", "rising", "rtrig", "trigger"})
        .color(QColor(142, 36, 170))
        .priority(20)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RTrigNode(parent); })
        .build();

    registerNode("FTRIG")
        .name("Falling Edge (FTRIG)")
        .category("Latches & Triggers")
        .description("Generates single-cycle pulse on 1 -> 0 high-to-low transition")
        .tags({"edge", "pulse", "falling", "ftrig", "trigger"})
        .color(QColor(142, 36, 170))
        .priority(21)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FTrigNode(parent); })
        .build();

    registerNode("EVENT_REC_TRIG")
        .name("Event Recorder Trigger")
        .category("Latches & Triggers")
        .description("Trigger block activating Multi-Level Event Recorder capture on configured edge condition")
        .tags({"event", "recorder", "trigger", "oscillography", "capture", "fault"})
        .color(QColor(0, 150, 136))
        .priority(22)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new EventRecTriggerNode(parent); })
        .build();

    registerNode("Latch")
        .name("Latch (SR / RS)")
        .category("Latches & Triggers")
        .description("Set-Reset bistable multivibrator with configurable Reset or Set dominance")
        .tags({"latch", "flipflop", "sr", "rs", "memory", "bistable", "set", "reset"})
        .color(QColor(142, 36, 170))
        .priority(22)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LatchNode(parent); })
        .build();

    // =========================================================================
    // 4. Timers and Counters
    // =========================================================================
    registerNode("TON")
        .name("On-Delay Timer (TON)")
        .category("Timers & Counters")
        .description("Delays turning on output for preset duration PT after input activates")
        .tags({"timer", "ton", "delay", "time", "clock"})
        .color(QColor(239, 108, 0))
        .priority(30)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TonNode(parent); })
        .build();

    registerNode("TOF")
        .name("Off-Delay Timer (TOF)")
        .category("Timers & Counters")
        .description("Holds output high for preset duration PT after input deactivates")
        .tags({"timer", "tof", "offdelay", "time", "clock"})
        .color(QColor(239, 108, 0))
        .priority(31)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TofNode(parent); })
        .build();

    registerNode("TP")
        .name("Pulse Timer (TP)")
        .category("Timers & Counters")
        .description("Generates fixed duration pulse PT when triggered")
        .tags({"timer", "tp", "pulse", "monostable"})
        .color(QColor(239, 108, 0))
        .priority(32)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TpNode(parent); })
        .build();

    registerNode("CTU")
        .name("Count Up (CTU)")
        .category("Timers & Counters")
        .description("Increments accumulator on rising edge of CU up to PV")
        .tags({"counter", "ctu", "up", "count"})
        .color(QColor(239, 108, 0))
        .priority(33)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtuNode(parent); })
        .build();

    registerNode("CTD")
        .name("Count Down (CTD)")
        .category("Timers & Counters")
        .description("Decrements accumulator on rising edge of CD down from PV")
        .tags({"counter", "ctd", "down", "count"})
        .color(QColor(239, 108, 0))
        .priority(34)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtdNode(parent); })
        .build();

    registerNode("CTUD")
        .name("Count Up/Down (CTUD)")
        .category("Timers & Counters")
        .description("Bidirectional up/down counter with both CU and CD inputs")
        .tags({"counter", "ctud", "updown", "count"})
        .color(QColor(239, 108, 0))
        .priority(35)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CtudNode(parent); })
        .build();

    // =========================================================================
    // 5. Float Math & Comparators
    // =========================================================================
    registerNode("ADD")
        .name("Add (+)")
        .category("Math & Comparators")
        .description("Floating point addition: Out = A + B")
        .tags({"math", "float", "add", "plus"})
        .color(QColor(0, 150, 136))
        .priority(40)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AddNode(parent); })
        .build();

    registerNode("SUB")
        .name("Subtract (-)")
        .category("Math & Comparators")
        .description("Floating point subtraction: Out = A - B")
        .tags({"math", "float", "sub", "minus"})
        .color(QColor(0, 150, 136))
        .priority(41)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SubtractNode(parent); })
        .build();

    registerNode("MUL")
        .name("Multiply (*)")
        .category("Math & Comparators")
        .description("Floating point multiplication: Out = A * B")
        .tags({"math", "float", "mul", "times"})
        .color(QColor(0, 150, 136))
        .priority(42)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MultiplyNode(parent); })
        .build();

    registerNode("DIV")
        .name("Divide (/)")
        .category("Math & Comparators")
        .description("Floating point division: Out = A / B")
        .tags({"math", "float", "div", "divide"})
        .color(QColor(0, 150, 136))
        .priority(43)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DivideNode(parent); })
        .build();

    registerNode("NEG")
        .name("Negate (-x)")
        .category("Math & Comparators")
        .description("Invert numeric sign: Out = -In")
        .tags({"math", "float", "negate"})
        .color(QColor(0, 150, 136))
        .priority(44)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new NegNode(parent); })
        .build();

    registerNode("ABS")
        .name("Absolute Value (|x|)")
        .category("Math & Comparators")
        .description("Magnitude of value: Out = fabsf(In)")
        .tags({"math", "float", "abs"})
        .color(QColor(0, 150, 136))
        .priority(45)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AbsNode(parent); })
        .build();

    registerNode("MIN")
        .name("Minimum")
        .category("Math & Comparators")
        .description("Select minimum value: Out = fminf(A, B)")
        .tags({"math", "float", "min"})
        .color(QColor(0, 150, 136))
        .priority(46)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MinNode(parent); })
        .build();

    registerNode("MAX")
        .name("Maximum")
        .category("Math & Comparators")
        .description("Select maximum value: Out = fmaxf(A, B)")
        .tags({"math", "float", "max"})
        .color(QColor(0, 150, 136))
        .priority(47)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MaxNode(parent); })
        .build();

    registerNode("CLAMP")
        .name("Clamp (Min..Max)")
        .category("Math & Comparators")
        .description("Restricts input value within Min and Max boundaries")
        .tags({"math", "float", "clamp", "limit"})
        .color(QColor(0, 150, 136))
        .priority(48)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ClampNode(parent); })
        .build();

    registerNode("SCALE")
        .name("Linear Scale")
        .category("Math & Comparators")
        .description("Maps input from [InMin..InMax] to [OutMin..OutMax]")
        .tags({"math", "float", "scale", "map"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ScaleNode(parent); })
        .build();

    registerNode("SQRT")
        .name("Square Root (√x)")
        .category("Math & Comparators")
        .description("Computes the principal square root of an input value: Out = sqrt(In)")
        .tags({"math", "float", "sqrt", "root", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SqrtNode(parent); })
        .build();

    registerNode("POW")
        .name("Power (xʸ)")
        .category("Math & Comparators")
        .description("Calculates base raised to power exponent: Out = pow(Base, Exp)")
        .tags({"math", "float", "pow", "power", "exponent", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PowNode(parent); })
        .build();

    registerNode("EXP")
        .name("Exponential (eˣ)")
        .category("Math & Comparators")
        .description("Computes the natural exponential function: Out = exp(In)")
        .tags({"math", "float", "exp", "exponential", "euler", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ExpNode(parent); })
        .build();

    registerNode("LOG")
        .name("Natural Logarithm (ln)")
        .category("Math & Comparators")
        .description("Computes the natural (base-e) logarithm: Out = ln(In)")
        .tags({"math", "float", "log", "ln", "logarithm", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LogNode(parent); })
        .build();

    registerNode("LOG10")
        .name("Common Logarithm (log₁₀)")
        .category("Math & Comparators")
        .description("Computes the common (base-10) logarithm: Out = log10(In)")
        .tags({"math", "float", "log10", "logarithm", "decibel", "algebra"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Log10Node(parent); })
        .build();

    registerNode("SIN")
        .name("Sine (SIN)")
        .category("Math & Comparators")
        .description("Computes trigonometric sine of angle in radians: Out = sin(In)")
        .tags({"math", "trig", "sine", "sin", "trigonometry", "radians", "wave"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SinNode(parent); })
        .build();

    registerNode("COS")
        .name("Cosine (COS)")
        .category("Math & Comparators")
        .description("Computes trigonometric cosine of angle in radians: Out = cos(In)")
        .tags({"math", "trig", "cosine", "cos", "trigonometry", "radians", "wave"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CosNode(parent); })
        .build();

    registerNode("TAN")
        .name("Tangent (TAN)")
        .category("Math & Comparators")
        .description("Computes trigonometric tangent of angle in radians: Out = tan(In)")
        .tags({"math", "trig", "tangent", "tan", "trigonometry", "radians"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TanNode(parent); })
        .build();

    registerNode("ASIN")
        .name("Arcsine (ASIN)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric sine: Out = asin(In) in radians [-π/2, π/2]")
        .tags({"math", "trig", "asin", "arcsin", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AsinNode(parent); })
        .build();

    registerNode("ACOS")
        .name("Arccosine (ACOS)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric cosine: Out = acos(In) in radians [0, π]")
        .tags({"math", "trig", "acos", "arccos", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AcosNode(parent); })
        .build();

    registerNode("ATAN")
        .name("Arctangent (ATAN)")
        .category("Math & Comparators")
        .description("Computes inverse trigonometric tangent: Out = atan(In) in radians [-π/2, π/2]")
        .tags({"math", "trig", "atan", "arctan", "trigonometry", "inverse"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new AtanNode(parent); })
        .build();

    registerNode("ATAN2")
        .name("Four-Quadrant Arctangent (ATAN2)")
        .category("Math & Comparators")
        .description("Computes four-quadrant arctangent of Y and X coordinates: Out = atan2(Y, X)")
        .tags({"math", "trig", "atan2", "angle", "phase", "trigonometry"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Atan2Node(parent); })
        .build();

    registerNode("FMA")
        .name("Fused Multiply-Add (FMA)")
        .category("Math & Comparators")
        .description("Computes fused multiply-accumulate with single rounding: Out = (A * B) + C")
        .tags({"math", "fma", "mac", "multiply", "add", "dsp", "fast"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FmaNode(parent); })
        .build();

    registerNode("FMS")
        .name("Fused Multiply-Subtract (FMS)")
        .category("Math & Comparators")
        .description("Computes fused multiply-subtract with single rounding: Out = C - (A * B)")
        .tags({"math", "fms", "multiply", "subtract", "dsp", "fast"})
        .color(QColor(0, 150, 136))
        .priority(49)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FmsNode(parent); })
        .build();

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

    // =========================================================================
    // 6. Protection & Control Relays
    // =========================================================================
    registerNode("OVERCURRENT_51")
        .name("Inverse Overcurrent (51)")
        .category("Protection & Control")
        .description("ANSI/IEEE 51 inverse-time complex phasor overcurrent trip element")
        .tags({"protection", "relay", "overcurrent", "51", "trip", "directional"})
        .color(QColor(198, 40, 40))
        .priority(61)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new OvercurrentNode(parent); })
        .build();

    registerNode("PHASOR_1P")
        .name("1P Phasor Extraction")
        .category("Protection & Control")
        .description("DFT sliding window phasor magnitude and angle extraction")
        .tags({"protection", "phasor", "dft", "rms", "angle"})
        .color(QColor(198, 40, 40))
        .priority(62)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Phasor1PNode(parent); })
        .build();

    registerNode("PHASOR_3P")
        .name("3P Phasor Extraction")
        .category("Protection & Control")
        .description("Three-phase DFT sliding window dynamic phasor extractor")
        .tags({"protection", "phasor", "3-phase", "dft", "rms", "angle"})
        .color(QColor(198, 40, 40))
        .priority(62)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Phasor3PNode(parent); })
        .build();

    registerNode("FREQ_EST")
        .name("Frequency Estimator (81)")
        .category("Protection & Control")
        .description("ANSI 81 fundamental frequency tracker with hysteresis and zero-crossing interpolation")
        .tags({"protection", "frequency", "estimator", "81", "zero-crossing"})
        .color(QColor(198, 40, 40))
        .priority(66)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FreqEstNode(parent); })
        .build();

    registerNode("SYM_COMP")
        .name("Symmetrical Components")
        .category("Protection & Control")
        .description("Fortescue transformation yielding Positive, Negative, and Zero sequence")
        .tags({"protection", "symmetrical", "fortescue", "sequence"})
        .color(QColor(198, 40, 40))
        .priority(63)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SymCompNode(parent); })
        .build();

    registerNode("DIFF_87")
        .name("Percentage Differential (87)")
        .category("Protection & Control")
        .description("SEL-style dual-slope percentage restrained differential element")
        .tags({"protection", "differential", "87", "transformer", "bus"})
        .color(QColor(198, 40, 40))
        .priority(64)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Diff87Node(parent); })
        .build();

    registerNode("DIST_21")
        .name("Distance Relay (21)")
        .category("Protection & Control")
        .description("Mho transmission line impedance zone protection with directional security")
        .tags({"protection", "distance", "21", "mho", "impedance"})
        .color(QColor(198, 40, 40))
        .priority(65)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Dist21Node(parent); })
        .build();

    registerNode("PHASE_COMP")
        .name("Phase Compensation (87T)")
        .category("Protection & Control")
        .description("ANSI 87T 3-phase transformer phase-shift compensation matrix M(k)")
        .tags({"protection", "transformer", "phase", "compensation", "87t"})
        .color(QColor(198, 40, 40))
        .priority(66)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PhaseCompNode(parent); })
        .build();

    // =========================================================================
    // Complex Math & Phasors
    // =========================================================================
    registerNode("CADD")
        .name("Complex Add (CADD)")
        .category("Complex Math & Phasors")
        .description("Complex addition: Out = A + B")
        .tags({"math", "complex", "add", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(1)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CAddNode(parent); })
        .build();

    registerNode("CSUB")
        .name("Complex Subtract (CSUB)")
        .category("Complex Math & Phasors")
        .description("Complex subtraction: Out = A - B")
        .tags({"math", "complex", "sub", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(2)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CSubNode(parent); })
        .build();

    registerNode("CMUL")
        .name("Complex Multiply (CMUL)")
        .category("Complex Math & Phasors")
        .description("Complex multiplication: Out = A * B")
        .tags({"math", "complex", "mul", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(3)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CMulNode(parent); })
        .build();

    registerNode("CDIV")
        .name("Complex Divide (CDIV)")
        .category("Complex Math & Phasors")
        .description("Complex division: Out = A / B")
        .tags({"math", "complex", "div", "phasor"})
        .color(QColor(230, 81, 0))
        .priority(4)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CDivNode(parent); })
        .build();

    registerNode("COMPLEX2POLAR")
        .name("Complex to Polar")
        .category("Complex Math & Phasors")
        .description("Converts complex phasor to magnitude and angle floats")
        .tags({"complex", "polar", "conversion", "magnitude", "angle"})
        .color(QColor(230, 81, 0))
        .priority(5)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Complex2PolarNode(parent); })
        .build();

    registerNode("COMPLEX2RECT")
        .name("Complex to Rect")
        .category("Complex Math & Phasors")
        .description("Converts complex phasor to real and imaginary floats")
        .tags({"complex", "rect", "conversion", "real", "imag"})
        .color(QColor(230, 81, 0))
        .priority(6)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Complex2RectNode(parent); })
        .build();

    registerNode("RECT2COMPLEX")
        .name("Rect to Complex")
        .category("Complex Math & Phasors")
        .description("Constructs complex phasor from real and imaginary floats")
        .tags({"rect", "complex", "conversion", "real", "imag"})
        .color(QColor(230, 81, 0))
        .priority(7)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Rect2ComplexNode(parent); })
        .build();

    registerNode("POLAR2COMPLEX")
        .name("Polar to Complex")
        .category("Complex Math & Phasors")
        .description("Constructs complex phasor from magnitude and angle floats")
        .tags({"polar", "complex", "conversion", "magnitude", "angle"})
        .color(QColor(230, 81, 0))
        .priority(8)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Polar2ComplexNode(parent); })
        .build();

    registerNode("RECT2POLAR")
        .name("Rect to Polar")
        .category("Complex Math & Phasors")
        .description("Converts rectangular coordinates (Real, Imag) to polar (Mag, Ang)")
        .tags({"rect", "polar", "conversion", "coordinates"})
        .color(QColor(230, 81, 0))
        .priority(9)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Rect2PolarNode(parent); })
        .build();

    registerNode("POLAR2RECT")
        .name("Polar to Rect")
        .category("Complex Math & Phasors")
        .description("Converts polar coordinates (Mag, Ang) to rectangular (Real, Imag)")
        .tags({"polar", "rect", "conversion", "coordinates"})
        .color(QColor(230, 81, 0))
        .priority(10)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Polar2RectNode(parent); })
        .build();

    registerNode("PHASOR_SHIFT")
        .name("Phasor Shift")
        .category("Complex Math & Phasors")
        .description("Phase angle rotation of rectangular coordinate phasor by Delta radians")
        .tags({"phasor", "shift", "rotation", "angle"})
        .color(QColor(230, 81, 0))
        .priority(11)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PhasorShiftNode(parent); })
        .build();

    // =========================================================================
    // 7. Serial Bus Elements
    // =========================================================================
    registerNode("I2C")
        .name("I2C Master Block")
        .category("Serial Bus Master")
        .description("Interface directly with digital sensors and ADCs over I2C")
        .tags({"serial", "i2c", "sensor", "hardware", "bus"})
        .color(QColor(0, 137, 123))
        .priority(70)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new I2CNode(parent); })
        .build();

    registerNode("SPI")
        .name("SPI Master Block")
        .category("Serial Bus Master")
        .description("Full-duplex SPI peripheral transfer with dedicated Chip Select")
        .tags({"serial", "spi", "sensor", "hardware", "bus"})
        .color(QColor(0, 137, 123))
        .priority(71)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new SpiNode(parent); })
        .build();

    // =========================================================================
    // 8. Digital Signal Processing (DSP & Filtering)
    // =========================================================================
    registerNode("LPF")
        .name("Low-Pass Filter (LPF)")
        .category("DSP & Filtering")
        .description("Single-pole exponential moving average (EWMA) digital low-pass filter")
        .tags({"dsp", "filter", "lpf", "ewma", "analog", "smooth", "adc"})
        .color(QColor(0, 150, 136))
        .priority(80)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new LpfNode(parent); })
        .build();

    registerNode("BIQUAD")
        .name("Biquad IIR Filter")
        .category("DSP & Filtering")
        .description("2nd-order Direct Form II Biquad IIR filter (Butterworth, Notch, Bandpass)")
        .tags({"dsp", "filter", "biquad", "iir", "notch", "butterworth", "second-order"})
        .color(QColor(0, 150, 136))
        .priority(81)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new BiquadNode(parent); })
        .build();

    registerNode("FIR_FILTER")
        .name("FIR Filter")
        .category("DSP & Filtering")
        .description("Variable-length Finite Impulse Response filter with windowed-sinc synthesis")
        .tags({"dsp", "filter", "fir", "convolution", "taps", "window", "sinc", "lowpass", "bandpass"})
        .color(QColor(0, 150, 136))
        .priority(82)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new FirFilterNode(parent); })
        .build();

    registerNode("MOVING_AVG")
        .name("Moving Average")
        .category("DSP & Filtering")
        .description("N-tap sliding window finite impulse boxcar averaging filter")
        .tags({"dsp", "filter", "moving_avg", "average", "window", "fir", "smooth"})
        .color(QColor(0, 150, 136))
        .priority(82)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MovingAvgNode(parent); })
        .build();

    registerNode("RATE_LIMITER")
        .name("Rate Limiter (Slew)")
        .category("DSP & Filtering")
        .description("Limits maximum rising and falling rate-of-change per scan cycle")
        .tags({"dsp", "filter", "rate", "limiter", "slew", "ramp", "softstart"})
        .color(QColor(0, 150, 136))
        .priority(83)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RateLimiterNode(parent); })
        .build();

    registerNode("DEADBAND")
        .name("Deadband Filter")
        .category("DSP & Filtering")
        .description("Suppresses sensor noise and jitter within a configurable threshold band")
        .tags({"dsp", "filter", "deadband", "threshold", "noise", "hysteresis", "center"})
        .color(QColor(0, 150, 136))
        .priority(84)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DeadbandNode(parent); })
        .build();

    registerNode("WASHOUT")
        .name("Washout Filter")
        .category("DSP & Filtering")
        .description("High-pass derivative filter blocking DC while transmitting fast transients")
        .tags({"dsp", "filter", "washout", "highpass", "derivative", "transient"})
        .color(QColor(0, 150, 136))
        .priority(85)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new WashoutNode(parent); })
        .build();

    registerNode("PEAK_DETECTOR")
        .name("Peak Detector (Envelope)")
        .category("DSP & Filtering")
        .description("Tracks signal peak envelope with instantaneous attack and exponential decay")
        .tags({"dsp", "filter", "peak", "envelope", "detector", "decay", "amplitude"})
        .color(QColor(0, 150, 136))
        .priority(86)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PeakDetectorNode(parent); })
        .build();

    registerNode("RMS")
        .name("True RMS Meter")
        .category("DSP & Filtering")
        .description("Computes true root-mean-square magnitude over a sliding sample window")
        .tags({"dsp", "filter", "rms", "truerms", "ac", "power", "vibration", "meter"})
        .color(QColor(0, 150, 136))
        .priority(87)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new RmsNode(parent); })
        .build();

    registerNode("MEDIAN_FILTER")
        .name("Median Filter")
        .category("DSP & Filtering")
        .description("Non-linear rank-order filter for spike, glitch, and impulse noise rejection")
        .tags({"dsp", "filter", "median", "spike", "glitch", "noise", "rank"})
        .color(QColor(0, 150, 136))
        .priority(88)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MedianFilterNode(parent); })
        .build();

    registerNode("DERIVATIVE")
        .name("Filtered Derivative")
        .category("DSP & Filtering")
        .description("Computes smoothed numerical rate of change (dx/dt) with low-pass roll-off")
        .tags({"dsp", "filter", "derivative", "rate", "slope", "dxdt", "velocity"})
        .color(QColor(0, 150, 136))
        .priority(89)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new DerivativeNode(parent); })
        .build();

    registerNode("ZERO_CROSSING")
        .name("Zero Crossing Detector")
        .category("DSP & Filtering")
        .description("Frequency and period counter detecting bipolar waveform transitions with hysteresis")
        .tags({"dsp", "filter", "zero_crossing", "frequency", "counter", "tachometer", "period", "hz"})
        .color(QColor(0, 150, 136))
        .priority(90)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ZeroCrossingNode(parent); })
        .build();

    registerNode("PID")
        .name("PID Controller")
        .category("DSP & Filtering")
        .description("Proportional-Integral-Derivative closed loop feedback controller")
        .tags({"dsp", "control", "pid", "feedback", "analog"})
        .color(QColor(0, 150, 136))
        .priority(91)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new PidNode(parent); })
        .build();

    // =========================================================================
    // 9. Data Processing
    // =========================================================================
    registerNode("LUT_1D")
        .name("1D Lookup Table")
        .category("Data Processing")
        .description("Piecewise linear interpolation table for non-linear sensor curves and calibration")
        .tags({"data", "table", "lut", "interpolation", "linear", "calibration", "curve"})
        .color(QColor(69, 90, 100))
        .priority(91)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new Lut1DNode(parent); })
        .build();

    registerNode("TOTALIZER")
        .name("Rate Totalizer")
        .category("Data Processing")
        .description("High-precision trapezoidal numerical integrator for volume, flow, and energy accumulation")
        .tags({"data", "totalizer", "integrator", "flow", "energy", "accumulation", "kwh", "gallons"})
        .color(QColor(69, 90, 100))
        .priority(92)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new TotalizerNode(parent); })
        .build();

    registerNode("MIN_MAX_HOLD")
        .name("Min / Max Peak Hold")
        .category("Data Processing")
        .description("Captures and holds running minimum, maximum, or span across scan cycles with reset")
        .tags({"data", "min", "max", "hold", "span", "peak", "envelope", "tracking"})
        .color(QColor(69, 90, 100))
        .priority(93)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new MinMaxHoldNode(parent); })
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

    registerNode("CODE_BLOCK")
        .name("Code Block (C-Style)")
        .category("Embedded Code")
        .description("C-style algorithm block compiling deterministically to hardware logic gates, arithmetic, MUX, and state registers")
        .tags({"code", "c", "c-style", "script", "algorithm", "embedded", "block", "hardware", "deterministic"})
        .color(QColor(40, 53, 147))
        .priority(99)
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new CodeBlockNode(parent); })
        .build();

    LOG_DEBUG_F(LogCategory::Nodes, "Initialized %d LogicElements node types", m_nodeMetadata.size());
    emit factoryInitialized();
}

void NodeFactory::clearAllNodes()
{
    m_nodeMetadata.clear();
    m_nodeCreators.clear();
    LOG_DEBUG(LogCategory::Nodes, "Cleared all node types");
}

bool NodeFactory::isValidNodeType(const QString& typeId) const
{
    return m_nodeMetadata.contains(normalizeTypeId(typeId));
}

bool NodeFactory::canCreateNode(const QString& typeId) const
{
    const QString normTypeId = normalizeTypeId(typeId);
    if (!isValidNodeType(normTypeId)) {
        return false;
    }
    
    const NodeMetadata& metadata = m_nodeMetadata[normTypeId];
    
    // Check dependencies
    for (const QString& dep : metadata.dependencies) {
        if (!isValidNodeType(dep)) {
            return false;
        }
    }
    
    return m_nodeCreators.contains(normTypeId);
}

NodeInfo NodeFactory::metadataToNodeInfo(const QString& typeId, const NodeMetadata& metadata) const
{
    NodeInfo info;
    info.name = metadata.displayName;
    info.category = metadata.category;
    info.description = metadata.description;
    info.color = metadata.defaultColor;
    info.createFunc = m_nodeCreators.value(typeId);
    return info;
}

void NodeFactory::validateRegistration(const QString& typeId, const NodeMetadata& metadata) const
{
    if (typeId.isEmpty()) {
        throw std::invalid_argument("Node type ID cannot be empty");
    }
    
    if (metadata.displayName.isEmpty()) {
        throw std::invalid_argument("Node display name cannot be empty");
    }
    
    if (metadata.category.isEmpty()) {
        throw std::invalid_argument("Node category cannot be empty");
    }
    
    if (metadata.description.isEmpty()) {
        throw std::invalid_argument("Node description cannot be empty");
    }
}

// NodeRegistrationBuilder Implementation

NodeRegistrationBuilder::NodeRegistrationBuilder(const QString& typeId)
    : m_createFunc(nullptr)
    , m_factory(NodeFactory::instance())
{
    m_metadata.typeId = typeId;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::name(const QString& displayName)
{
    m_metadata.displayName = displayName;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::category(const QString& category)
{
    m_metadata.category = category;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::description(const QString& description)
{
    m_metadata.description = description;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::creator(std::function<NodeBase*(QGraphicsItem*)> createFunc)
{
    m_createFunc = createFunc;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::tags(const QStringList& tags)
{
    m_metadata.tags = tags;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::tag(const QString& tag)
{
    m_metadata.tags.append(tag);
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::icon(const QString& iconPath)
{
    m_metadata.iconPath = iconPath;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::color(const QColor& color)
{
    m_metadata.defaultColor = color;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::priority(int priority)
{
    m_metadata.priority = priority;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::dependencies(const QStringList& deps)
{
    m_metadata.dependencies = deps;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::dependency(const QString& dep)
{
    m_metadata.dependencies.append(dep);
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::property(const QString& key, const QVariant& value)
{
    m_metadata.properties[key] = value;
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::input(const QString& name, DataType dt)
{
    m_metadata.inputPins.append(PinDef(name, dt));
    return *this;
}

NodeRegistrationBuilder& NodeRegistrationBuilder::output(const QString& name, DataType dt)
{
    m_metadata.outputPins.append(PinDef(name, dt));
    return *this;
}

void NodeRegistrationBuilder::build()
{
    if (!m_createFunc) {
        QString typeId = m_metadata.typeId;
        m_createFunc = [typeId](QGraphicsItem* parent) -> NodeBase* {
            return new GenericLogicNode(typeId, parent);
        };
    }
    
    m_factory->registerNodeType(m_metadata.typeId, m_metadata, m_createFunc);
}