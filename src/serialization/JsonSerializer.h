#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>

class NodeBase;
class ProjectModel;
class NodeGraph;
class BoardProfile;
class VariableManager;
class ModuleDefinition;

class JsonSerializer : public QObject
{
    Q_OBJECT

public:
    explicit JsonSerializer(QObject* parent = nullptr);
    ~JsonSerializer();

    // Project serialization
    QJsonDocument serializeProject(const ProjectModel* project);
    bool deserializeProject(ProjectModel* project, const QJsonDocument& document);
    
    // Graph serialization
    QJsonObject serializeGraph(const NodeGraph* graph) const;
    bool deserializeGraph(NodeGraph* graph, const QJsonObject& object);
    
    /** The sheet of a module, which is only JSON until something needs its elements */
    static NodeGraph* graphOf(ModuleDefinition& module);

    // Node serialization
    QJsonObject serializeNode(const NodeBase* node) const;
    /** An element from a file. Its pins can depend on settings that name variables, so it needs those of its page */
    NodeBase* deserializeNode(const QJsonObject& object, VariableManager* variables = nullptr);
    
    // Configuration export
    QJsonDocument exportConfiguration(const ProjectModel* project);
    QJsonObject exportGraphConfiguration(const NodeGraph* graph) const;
    
    // File operations
    /** An empty document if the file can't be read, and error says why */
    static QJsonDocument readFile(const QString& filePath, QString* error = nullptr);
    /** The file that was there stays if this fails */
    static bool writeFile(const QString& filePath, const QJsonDocument& document, QString* error = nullptr);
    bool saveProjectToFile(const ProjectModel* project, const QString& filePath);
    bool loadProjectFromFile(ProjectModel* project, const QString& filePath);
    bool exportConfigurationToFile(const ProjectModel* project, const QString& filePath);
    bool exportLogicElementsJson(const ProjectModel* project, const BoardProfile& board, const QString& filePath);
    
    // Validation
    bool validateProjectJson(const QJsonDocument& document) const;
    bool validateGraphJson(const QJsonObject& object) const;
    QStringList getValidationErrors() const;

signals:
    void serializationProgress(int percentage);
    void errorOccurred(const QString& error);

private:
    // Helper methods
    QJsonObject serializeProjectInfo(const ProjectModel* project) const;
    QJsonArray serializeGraphs(const ProjectModel* project) const;
    QJsonArray serializeNodes(const NodeGraph* graph) const;
    QJsonArray serializeConnections(const NodeGraph* graph) const;
    
    QJsonObject serializeNodeProperties(const NodeBase* node) const;
    QJsonArray serializeNodePins(const NodeBase* node) const;
    
    // Deserialization helpers
    bool deserializeProjectInfo(ProjectModel* project, const QJsonObject& object) const;
    bool deserializeGraphs(ProjectModel* project, const QJsonArray& array);
    bool deserializeNodes(NodeGraph* graph, const QJsonArray& array);
    bool deserializeConnections(NodeGraph* graph, const QJsonArray& array) const;
    
    // Configuration export helpers
    QJsonObject createConfigurationHeader(const ProjectModel* project) const;
    QJsonArray createNodeConfigurations(const NodeGraph* graph) const;
    QJsonArray createConnectionConfigurations(const NodeGraph* graph) const;
    
    mutable QStringList m_validationErrors;
    mutable const ProjectModel* m_currentProject = nullptr;
};
