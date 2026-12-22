#include "stdafx.h"
#include "NodeFactory.h"
#include "../elements/ElementSpec.h"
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
    // A described element also by the type of its node, and by its other names
    if (const ElementSpec* spec = ElementSpecs::find(typeId)) return spec->type;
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
    if (typeId.compare("HDL_BLOCK", Qt::CaseInsensitive) == 0 ||
        typeId.compare("HDLBLOCK", Qt::CaseInsensitive) == 0 ||
        typeId.compare("HdlBlock", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("HDL_BLOCK");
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

    registerIoNodes();
    registerMemoryNodes();
    registerLogicNodes();
    registerMathNodes();
    registerComparatorNodes();
    registerComplexNodes();
    registerProtectionNodes();
    registerDspNodes();

    // The elements with a description, in src/elements/ElementSpecs_*.cpp
    for (const ElementSpec& spec : ElementSpecs::all()) {
        registerNode(spec.type)
            .name(spec.name)
            .category(spec.category)
            .description(spec.summary)
            .tags(spec.tags)
            .color(spec.color)
            .priority(spec.priority)
            .creator([&spec](QGraphicsItem* parent) -> NodeBase* { return new SpecNode(spec, parent); })
            .build();
    }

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