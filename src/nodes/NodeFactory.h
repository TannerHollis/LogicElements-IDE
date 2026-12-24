#pragma once

#include "../circuit/DataType.h"
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsItem>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtCore/QObject>
#include <QtCore/QMap>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtGui/QIcon>

#include <functional>
#include "CustomNodeDefinition.h"

class NodeBase;
class NodeFactory;

class BoardProfile;
class ProjectModel;

struct NodeInfo
{
    QString name;
    QString category;
    QString description;
    std::function<NodeBase*(QGraphicsItem*)> createFunc;
    QColor color;
};

struct PinDef
{
    QString name;
    DataType dataType;
    PinDef() : dataType(DataType::Float) {}
    PinDef(const QString& n, DataType dt) : name(n), dataType(dt) {}
};

/**
 * @brief Enhanced node metadata structure with comprehensive information
 */
struct NodeMetadata
{
    QString typeId;           // Unique identifier
    QString displayName;     // Human-readable name
    QString category;         // Category for grouping
    QString description;     // Detailed description
    QStringList tags;        // Searchable tags
    QString iconPath;         // Path to icon file
    QColor defaultColor;     // Default node color
    int priority;            // Display priority (lower = higher priority)
    QStringList dependencies; // Required dependencies
    QMap<QString, QVariant> properties; // Additional properties
    QVector<PinDef> inputPins;
    QVector<PinDef> outputPins;
    
    NodeMetadata() : priority(100) {}
};

/**
 * @brief Builder class for node registration with fluent interface
 */
class NodeRegistrationBuilder
{
public:
    explicit NodeRegistrationBuilder(const QString& typeId);
    
    // Required properties
    NodeRegistrationBuilder& name(const QString& displayName);
    NodeRegistrationBuilder& category(const QString& category);
    NodeRegistrationBuilder& description(const QString& description);
    NodeRegistrationBuilder& creator(std::function<NodeBase*(QGraphicsItem*)> createFunc);
    
    // Optional properties
    NodeRegistrationBuilder& tags(const QStringList& tags);
    NodeRegistrationBuilder& tag(const QString& tag);
    NodeRegistrationBuilder& icon(const QString& iconPath);
    NodeRegistrationBuilder& color(const QColor& color);
    NodeRegistrationBuilder& priority(int priority);
    NodeRegistrationBuilder& dependencies(const QStringList& deps);
    NodeRegistrationBuilder& dependency(const QString& dep);
    NodeRegistrationBuilder& property(const QString& key, const QVariant& value);
    NodeRegistrationBuilder& input(const QString& name, DataType dt = DataType::Float);
    NodeRegistrationBuilder& output(const QString& name, DataType dt = DataType::Float);
    
    // Build and register
    void build();
    
private:
    NodeMetadata m_metadata;
    std::function<NodeBase*(QGraphicsItem*)> m_createFunc;
    NodeFactory* m_factory;
};

/**
 * @brief Enhanced NodeFactory with metadata and builder pattern
 */
class NodeFactory : public QObject
{
    Q_OBJECT

public:
    static NodeFactory* instance();
    
    // Enhanced registration with builder pattern
    NodeRegistrationBuilder registerNode(const QString& typeId);
    void registerNodeType(const QString& typeId, const NodeMetadata& metadata, std::function<NodeBase*(QGraphicsItem*)> createFunc);
    void unregisterNodeType(const QString& typeId);
    
    // Board Designer Custom Node Management
    void registerCustomNode(const CustomNodeDefinition& def);
    void unregisterCustomNode(const QString& typeId);
    bool isCustomNodeType(const QString& typeId) const;
    CustomNodeDefinition getCustomNodeDefinition(const QString& typeId) const;
    QList<CustomNodeDefinition> getRegisteredCustomNodes() const;

    // Node creation
    NodeBase* createNode(const QString& typeId, QGraphicsItem* parent = nullptr);
    NodeBase* createNodeWithDefaults(const QString& typeId,
                                     const BoardProfile& profile,
                                     const ProjectModel* projectModel,
                                     QGraphicsItem* parent = nullptr);
    
    // Enhanced queries with metadata
    QStringList getAvailableNodeTypes() const;
    QStringList getNodeTypesByCategory(const QString& category) const;
    QStringList getNodeTypesByTag(const QString& tag) const;
    QStringList searchNodeTypes(const QString& query) const;
    
    // Metadata access
    NodeMetadata getNodeMetadata(const QString& typeId) const;
    QStringList getCategories() const;
    QStringList getTags() const;
    
    // Node information (backward compatibility)
    NodeInfo getNodeInfo(const QString& typeId) const;
    
    // Factory management
    void initializeDefaultNodes();
    void clearAllNodes();
    
    // Validation
    bool isValidNodeType(const QString& typeId) const;
    bool canCreateNode(const QString& typeId) const;
    static bool isPortNodeType(const QString& typeId);

signals:
    void nodeTypeRegistered(const QString& typeId);
    void nodeTypeUnregistered(const QString& typeId);
    void factoryInitialized();

private:
    explicit NodeFactory(QObject* parent = nullptr);
    ~NodeFactory();
    
    QMap<QString, NodeMetadata> m_nodeMetadata;
    QMap<QString, std::function<NodeBase*(QGraphicsItem*)>> m_nodeCreators;
    QMap<QString, CustomNodeDefinition> m_customDefinitions;
    static NodeFactory* s_instance;
    
    // Helper methods
    NodeInfo metadataToNodeInfo(const QString& typeId, const NodeMetadata& metadata) const;
    void validateRegistration(const QString& typeId, const NodeMetadata& metadata) const;
};

// Convenience macros for easy registration
#define REGISTER_NODE(typeId) \
    NodeFactory::instance()->registerNode(typeId)

#define REGISTER_NODE_CLASS(ClassName, typeId) \
    REGISTER_NODE(typeId) \
        .name(#ClassName) \
        .creator([](QGraphicsItem* parent) -> NodeBase* { return new ClassName(parent); })