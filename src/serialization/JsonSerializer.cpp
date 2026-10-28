#include "stdafx.h"
#include "JsonSerializer.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../boards/BoardProfile.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../compiler/CircuitCompiler.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>

JsonSerializer::JsonSerializer(QObject* parent)
    : QObject(parent)
{
}

JsonSerializer::~JsonSerializer()
{
}

QJsonDocument JsonSerializer::serializeProject(const ProjectModel* project)
{
    if (!project) {
        emit errorOccurred("Project is null");
        return QJsonDocument();
    }
    
    QJsonObject rootObject;
    
    // Serialize project info
    rootObject["project"] = serializeProjectInfo(project);

    // Serialize embedded board profile if configured
    if (!project->boardProfile().name().isEmpty()) {
        rootObject["board_profile"] = project->boardProfile().toJson();
    }

    // Serialize circuit designer pin aliases and debounce overrides
    QJsonObject pinAliasesObj;
    const auto& aliases = project->pinAliases();
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        if (!it.value().isEmpty()) {
            pinAliasesObj[BoardProfile::normalizeAddressKey(it.key())] = it.value();
        }
    }
    rootObject["pin_aliases"] = pinAliasesObj;

    QJsonObject pinDebouncesObj;
    const auto& debounces = project->pinDebounceOverrides();
    for (auto it = debounces.begin(); it != debounces.end(); ++it) {
        pinDebouncesObj[BoardProfile::normalizeAddressKey(it.key())] = it.value();
    }
    rootObject["pin_debounces"] = pinDebouncesObj;
    
    // Serialize project variables
    QJsonArray variablesArray;
    for (VariableDefinition* var : VariableManager::instance()->getAllVariables()) {
        if (var) {
            variablesArray.append(var->toJson());
        }
    }
    if (!variablesArray.isEmpty()) {
        rootObject["variables"] = variablesArray;
    }

    // Serialize Event Recorder config
    const auto& er = project->eventRecorderConfig();
    if (er.enabled) {
        QJsonObject erObj;
        erObj["enabled"] = true;
        erObj["trigger"] = er.trigger;
        erObj["trigger_edge"] = er.triggerEdge;
        QJsonArray lvlsArr;
        for (const auto& lvl : er.levels) {
            QJsonObject lvlObj;
            lvlObj["level_id"] = lvl.levelId;
            lvlObj["enabled"] = lvl.enabled;
            lvlObj["rate_div"] = lvl.rateDiv;
            lvlObj["length"] = lvl.length;
            lvlObj["pre_trigger"] = lvl.preTrigger;
            QJsonArray regArr;
            for (const QString& r : lvl.registers) regArr.append(r);
            lvlObj["registers"] = regArr;
            lvlsArr.append(lvlObj);
        }
        erObj["levels"] = lvlsArr;
        rootObject["event_recorder"] = erObj;
    }

    // Serialize SER config
    const auto& ser = project->serConfig();
    if (ser.enabled) {
        QJsonObject serObj;
        serObj["enabled"] = true;
        serObj["capacity"] = ser.capacity;
        QJsonArray chansArr;
        for (const auto& ch : ser.channels) {
            QJsonObject chObj;
            chObj["address"] = ch.address;
            chObj["trigger"] = ch.trigger;
            chansArr.append(chObj);
        }
        serObj["channels"] = chansArr;
        rootObject["ser"] = serObj;
    }

    // Serialize project modules
    QJsonArray modulesArray;
    for (ModuleDefinition* mod : project->modules()) {
        if (mod) {
            modulesArray.append(mod->toJson());
        }
    }
    if (!modulesArray.isEmpty()) {
        rootObject["modules"] = modulesArray;
    }

    // Serialize graphs
    rootObject["graphs"] = serializeGraphs(project);
    
    // Add metadata
    rootObject["version"] = "1.0";
    rootObject["format"] = "LogicElementsProject";
    rootObject["created"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    return QJsonDocument(rootObject);
}

bool JsonSerializer::deserializeProject(ProjectModel* project, const QJsonDocument& document)
{
    if (!project || document.isNull()) {
        emit errorOccurred("Project or document is null");
        return false;
    }
    
    QJsonObject rootObject = document.object();
    
    // Validate document
    if (!validateProjectJson(document)) {
        return false;
    }
    
    // Deserialize project info
    QJsonObject projectInfo = rootObject["project"].toObject();
    if (!deserializeProjectInfo(project, projectInfo)) {
        return false;
    }

    // Deserialize embedded board profile if present, with fallback/merge from canonical profile
    BoardProfile bp;
    if (rootObject.contains("board_profile") && rootObject["board_profile"].isObject()) {
        bp = BoardProfile::fromJson(rootObject["board_profile"].toObject());
    }

    QString boardName = bp.name().trimmed();
    if (boardName.isEmpty()) {
        boardName = project->targetDevice().trimmed();
    }

    BoardProfile canonicalProf;
    bool foundCanonical = false;
    if (!boardName.isEmpty()) {
        auto userConfigs = BoardProfile::loadUserConfigs();
        if (userConfigs.contains(boardName)) {
            canonicalProf = userConfigs[boardName];
            foundCanonical = true;
        } else {
            for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
                if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                    it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                    canonicalProf = it.value();
                    foundCanonical = true;
                    break;
                }
            }
        }

        if (!foundCanonical) {
            auto builtins = BoardProfile::builtinProfiles();
            if (builtins.contains(boardName)) {
                canonicalProf = builtins[boardName];
                foundCanonical = true;
            } else {
                for (auto it = builtins.begin(); it != builtins.end(); ++it) {
                    if (it.key().compare(boardName, Qt::CaseInsensitive) == 0 ||
                        it.value().name().compare(boardName, Qt::CaseInsensitive) == 0) {
                        canonicalProf = it.value();
                        foundCanonical = true;
                        break;
                    }
                }
            }
        }
    }

    if (bp.name().trimmed().isEmpty() && foundCanonical) {
        bp = canonicalProf;
    } else if (foundCanonical) {
        // Merge custom nodes defined in canonical profile if not already present in project
        for (const auto& def : canonicalProf.customNodes()) {
            if (!bp.hasCustomNode(def.typeId)) {
                bp.addCustomNode(def);
            }
        }
    }

    project->setBoardProfile(bp);
    NodeFactory* factory = NodeFactory::instance();
    if (factory) {
        for (const auto& def : bp.customNodes()) {
            factory->registerCustomNode(def);
        }
    }

    // Deserialize circuit designer pin aliases and debounce overrides
    QJsonObject pinAliasesObj = rootObject["pin_aliases"].toObject();
    QMap<QString, QString> aliases;
    for (auto it = pinAliasesObj.begin(); it != pinAliasesObj.end(); ++it) {
        aliases[BoardProfile::normalizeAddressKey(it.key())] = it.value().toString();
    }
    project->setPinAliases(aliases);

    QJsonObject pinDebouncesObj = rootObject["pin_debounces"].toObject();
    QMap<QString, int> debounces;
    for (auto it = pinDebouncesObj.begin(); it != pinDebouncesObj.end(); ++it) {
        debounces[BoardProfile::normalizeAddressKey(it.key())] = it.value().toInt();
    }
    project->setPinDebounceOverrides(debounces);
    
    // Deserialize project variables if present
    if (rootObject.contains("variables") && rootObject["variables"].isArray()) {
        QJsonArray varsArray = rootObject["variables"].toArray();
        for (const QJsonValue& val : varsArray) {
            if (val.isObject()) {
                VariableDefinition* var = VariableDefinition::fromJson(val.toObject(), VariableManager::instance());
                if (var) {
                    VariableManager::instance()->registerVariable(var);
                }
            }
        }
    }

    // Set current project context for node deserialization
    m_currentProject = project;

    // Deserialize project modules if present
    if (rootObject.contains("modules") && rootObject["modules"].isArray()) {
        QJsonArray modulesArray = rootObject["modules"].toArray();
        for (const QJsonValue& val : modulesArray) {
            if (val.isObject()) {
                ModuleDefinition* mod = ModuleDefinition::fromJson(val.toObject(), project);
                if (mod) {
                    project->addModule(mod);
                }
            }
        }
    }

    // Deserialize graphs
    QJsonArray graphsArray = rootObject["graphs"].toArray();
    if (!deserializeGraphs(project, graphsArray)) {
        m_currentProject = nullptr;
        return false;
    }

    // Deserialize Event Recorder config
    if (rootObject.contains("event_recorder") && rootObject["event_recorder"].isObject()) {
        QJsonObject erObj = rootObject["event_recorder"].toObject();
        EventRecorderConfig er;
        er.enabled = erObj.value("enabled").toBool(true);
        er.trigger = erObj.value("trigger").toString("%I0");
        er.triggerEdge = erObj.value("trigger_edge").toString("rising");
        if (erObj.contains("levels") && erObj["levels"].isArray()) {
            for (const auto& v : erObj["levels"].toArray()) {
                if (v.isObject()) {
                    QJsonObject lo = v.toObject();
                    EventRecLevelConfig lvl;
                    lvl.levelId = lo.value("level_id").toInt(1);
                    lvl.enabled = lo.value("enabled").toBool(true);
                    lvl.rateDiv = lo.value("rate_div").toInt(1);
                    lvl.length = lo.value("length").toInt(32);
                    lvl.preTrigger = lo.value("pre_trigger").toInt(8);
                    if (lo.contains("registers") && lo["registers"].isArray()) {
                        for (const auto& rv : lo["registers"].toArray()) {
                            lvl.registers.append(rv.toString());
                        }
                    }
                    er.levels.append(lvl);
                }
            }
        }
        project->setEventRecorderConfig(er);
    }

    // Deserialize SER config
    if (rootObject.contains("ser") && rootObject["ser"].isObject()) {
        QJsonObject serObj = rootObject["ser"].toObject();
        SerConfig ser;
        ser.enabled = serObj.value("enabled").toBool(true);
        ser.capacity = serObj.value("capacity").toInt(64);
        if (serObj.contains("channels") && serObj["channels"].isArray()) {
            for (const auto& v : serObj["channels"].toArray()) {
                if (v.isObject()) {
                    QJsonObject co = v.toObject();
                    SerChannelConfig sc;
                    sc.address = co.value("address").toString();
                    sc.trigger = co.value("trigger").toString("rising");
                    ser.channels.append(sc);
                }
            }
        }
        project->setSerConfig(ser);
    }
    
    m_currentProject = nullptr;
    return true;
}

// Graph, Node, Pin, and Connection serialization & deserialization routines
// are decomposed into JsonSerializer_Graph.cpp.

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

bool JsonSerializer::saveProjectToFile(const ProjectModel* project, const QString& filePath)
{
    QJsonDocument document = serializeProject(project);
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

bool JsonSerializer::loadProjectFromFile(ProjectModel* project, const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QString("Failed to open file for reading: %1").arg(filePath));
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError error;
    QJsonDocument document = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        emit errorOccurred(QString("JSON parse error: %1").arg(error.errorString()));
        return false;
    }
    
    return deserializeProject(project, document);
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

// Helper method implementations

QJsonObject JsonSerializer::serializeProjectInfo(const ProjectModel* project) const
{
    QJsonObject projectInfo;
    ProjectInfo info = project->projectInfo();
    
    projectInfo["name"] = info.name;
    projectInfo["version"] = info.version;
    projectInfo["description"] = info.description;
    projectInfo["targetDevice"] = info.targetDevice;
    projectInfo["optLevel"] = info.optLevel;
    projectInfo["scan_rate_hz"] = info.scanRateHz;
    projectInfo["safety_margin_pct"] = info.safetyMarginPct;
    projectInfo["createdDate"] = info.createdDate.toString(Qt::ISODate);
    projectInfo["modifiedDate"] = info.modifiedDate.toString(Qt::ISODate);
    
    return projectInfo;
}

bool JsonSerializer::deserializeProjectInfo(ProjectModel* project, const QJsonObject& object) const
{
    if (object.isEmpty()) {
        return false;
    }
    
    ProjectInfo info;
    info.name = object["name"].toString();
    info.version = object["version"].toString();
    info.description = object["description"].toString();
    info.targetDevice = object["targetDevice"].toString();
    if (object.contains("optLevel")) {
        info.optLevel = object["optLevel"].toInt(2);
    }
    if (object.contains("scan_rate_hz")) {
        info.scanRateHz = object["scan_rate_hz"].toInt(0);
    }
    if (object.contains("safety_margin_pct")) {
        info.safetyMarginPct = object["safety_margin_pct"].toInt(150);
    }
    
    QString createdDateStr = object["createdDate"].toString();
    if (!createdDateStr.isEmpty()) {
        info.createdDate = QDateTime::fromString(createdDateStr, Qt::ISODate);
    }
    
    QString modifiedDateStr = object["modifiedDate"].toString();
    if (!modifiedDateStr.isEmpty()) {
        info.modifiedDate = QDateTime::fromString(modifiedDateStr, Qt::ISODate);
    }
    
    project->setProjectInfo(info);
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
