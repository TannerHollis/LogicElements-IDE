#include "stdafx.h"
#include "JsonSerializer.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../boards/BoardProfile.h"
#include "../nodes/NodeBase.h"
#include "../compiler/CircuitCompiler.h"
#include "../models/ProjectInfo.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDateTime>

QJsonDocument JsonSerializer::exportConfiguration(const ProjectModel* project)
{
    if (!project) {
        emit errorOccurred("Project is null");
        return QJsonDocument();
    }
    
    QJsonObject configObject;
    
    // Create configuration header
    configObject["configuration"] = createConfigurationHeader(project);
    
    // Export all graphs
    QJsonArray graphsArray;
    for (NodeGraph* graph : project->graphs()) {
        graphsArray.append(exportGraphConfiguration(graph));
    }
    configObject["graphs"] = graphsArray;
    
    // Add export metadata
    configObject["exported"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    configObject["version"] = "1.0";
    
    return QJsonDocument(configObject);
}

QJsonObject JsonSerializer::exportGraphConfiguration(const NodeGraph* graph) const
{
    if (!graph) {
        return QJsonObject();
    }
    
    QJsonObject graphConfig;
    graphConfig["name"] = graph->name();
    graphConfig["nodes"] = createNodeConfigurations(graph);
    graphConfig["connections"] = createConnectionConfigurations(graph);
    
    return graphConfig;
}

bool JsonSerializer::exportConfigurationToFile(const ProjectModel* project, const QString& filePath)
{
    QJsonDocument document = exportConfiguration(project);
    if (document.isNull()) {
        return false;
    }
    
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        emit errorOccurred(QString("Failed to open file for writing: %1").arg(filePath));
        return false;
    }
    
    qint64 bytesWritten = file.write(document.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        emit errorOccurred(QString("Failed to write to file: %1").arg(filePath));
        return false;
    }
    
    return true;
}

bool JsonSerializer::exportLogicElementsJson(const ProjectModel* project, const BoardProfile& board, const QString& filePath)
{
    if (!project) return false;
    NodeGraph* graph = project->currentGraph();
    if (!graph) {
        if (!project->graphs().isEmpty()) {
            graph = project->graphs().first();
        }
    }
    if (!graph) return false;

    CircuitCompiler compiler;
    CompileResult result = compiler.compile(graph, board, project->optLevel());
    if (result.jsonCircuit.isEmpty()) return false;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(result.jsonCircuit.toUtf8());
    file.close();
    return true;
}

bool JsonSerializer::validateProjectJson(const QJsonDocument& document) const
{
    m_validationErrors.clear();
    
    if (document.isNull()) {
        m_validationErrors.append("Document is null");
        return false;
    }
    
    QJsonObject rootObject = document.object();
    
    // Check required fields
    if (!rootObject.contains("project")) {
        m_validationErrors.append("Missing 'project' field");
    }
    
    if (!rootObject.contains("graphs")) {
        m_validationErrors.append("Missing 'graphs' field");
    }
    
    // Validate project info
    QJsonObject projectInfo = rootObject["project"].toObject();
    if (projectInfo.isEmpty()) {
        m_validationErrors.append("Project info is empty");
    }
    
    // Validate graphs
    QJsonArray graphsArray = rootObject["graphs"].toArray();
    for (int i = 0; i < graphsArray.size(); ++i) {
        QJsonObject graphObject = graphsArray[i].toObject();
        if (!validateGraphJson(graphObject)) {
            m_validationErrors.append(QString("Graph %1 has validation errors").arg(i));
        }
    }
    
    return m_validationErrors.isEmpty();
}

bool JsonSerializer::validateGraphJson(const QJsonObject& object) const
{
    if (object.isEmpty()) {
        m_validationErrors.append("Graph object is empty");
        return false;
    }
    
    if (!object.contains("name")) {
        m_validationErrors.append("Graph missing 'name' field");
    }
    
    if (!object.contains("nodes")) {
        m_validationErrors.append("Graph missing 'nodes' field");
    }
    
    if (!object.contains("connections")) {
        m_validationErrors.append("Graph missing 'connections' field");
    }
    
    return m_validationErrors.isEmpty();
}

QStringList JsonSerializer::getValidationErrors() const
{
    return m_validationErrors;
}

QJsonObject JsonSerializer::createConfigurationHeader(const ProjectModel* project) const
{
    QJsonObject header;
    ProjectInfo info = project->projectInfo();
    
    header["projectName"] = info.name;
    header["version"] = info.version;
    header["targetDevice"] = info.targetDevice;
    header["description"] = info.description;
    
    return header;
}

QJsonArray JsonSerializer::createNodeConfigurations(const NodeGraph* graph) const
{
    QJsonArray nodeConfigs;
    
    for (NodeBase* node : graph->nodes()) {
        QJsonObject nodeConfig;
        nodeConfig["id"] = node->nodeId();
        nodeConfig["type"] = node->nodeType();
        nodeConfig["properties"] = serializeNodeProperties(node);
        nodeConfigs.append(nodeConfig);
    }
    
    return nodeConfigs;
}

QJsonArray JsonSerializer::createConnectionConfigurations(const NodeGraph* graph) const
{
    return serializeConnections(graph);
}
