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

QJsonObject JsonSerializer::serializeGraph(const NodeGraph* graph) const
{
    if (!graph) {
        return QJsonObject();
    }
    
    QJsonObject graphObject;
    graphObject["name"] = graph->name();
    graphObject["nodes"] = serializeNodes(graph);
    graphObject["connections"] = serializeConnections(graph);
    
    return graphObject;
}

bool JsonSerializer::deserializeGraph(NodeGraph* graph, const QJsonObject& object)
{
    if (!graph || object.isEmpty()) {
        return false;
    }
    
    // Set graph name
    graph->setName(object["name"].toString());
    
    // Deserialize nodes
    QJsonArray nodesArray = object["nodes"].toArray();
    if (!deserializeNodes(graph, nodesArray)) {
        return false;
    }
    
    // Deserialize connections
    QJsonArray connectionsArray = object["connections"].toArray();
    if (!deserializeConnections(graph, connectionsArray)) {
        return false;
    }
    
    return true;
}

QJsonObject JsonSerializer::serializeNode(const NodeBase* node) const
{
    if (!node) {
        return QJsonObject();
    }
    
    QJsonObject nodeObject;
    nodeObject["id"] = node->nodeId();
    nodeObject["type"] = node->nodeType();
    nodeObject["title"] = node->title();
    
    // Position
    QJsonObject position;
    position["x"] = node->pos().x();
    position["y"] = node->pos().y();
    nodeObject["position"] = position;
    
    if (const auto* modNode = dynamic_cast<const ModuleNode*>(node)) {
        if (modNode->definition()) {
            nodeObject["module_id"] = modNode->definition()->moduleId();
        } else if (!modNode->referencedModuleId().isEmpty()) {
            nodeObject["module_id"] = modNode->referencedModuleId();
        }
        if (!modNode->instanceOverrides().isEmpty()) {
            nodeObject["instance_overrides"] = QJsonObject::fromVariantMap(modNode->instanceOverrides());
        }
    }

    // Properties
    nodeObject["properties"] = serializeNodeProperties(node);

    // Variable bindings
    QMap<QString, QString> varBindings = node->propertyVariableBindings();
    if (!varBindings.isEmpty()) {
        QJsonObject vbObj;
        for (auto it = varBindings.begin(); it != varBindings.end(); ++it) {
            vbObj[it.key()] = it.value();
        }
        nodeObject["variable_bindings"] = vbObj;
    }
    
    // Pins
    nodeObject["pins"] = serializeNodePins(node);
    
    return nodeObject;
}

NodeBase* JsonSerializer::deserializeNode(const QJsonObject& object)
{
    if (object.isEmpty()) {
        return nullptr;
    }
    
    QString nodeType = object["type"].toString();
    if (nodeType.isEmpty()) {
        emit errorOccurred("Node type is empty");
        return nullptr;
    }
    
    // Create node using factory
    NodeFactory* factory = NodeFactory::instance();
    NodeBase* node = factory->createNode(nodeType);
    
    if (!node) {
        emit errorOccurred(QString("Failed to create node of type: %1").arg(nodeType));
        return nullptr;
    }

    if (auto* modNode = qobject_cast<ModuleNode*>(node)) {
        QString modId = object["module_id"].toString();
        if (modId.isEmpty() && object.contains("properties") && object["properties"].toObject().contains("module_id")) {
            modId = object["properties"].toObject()["module_id"].toString();
        }
        modNode->setReferencedModuleId(modId);
        if (object.contains("instance_overrides") && object["instance_overrides"].isObject()) {
            modNode->setInstanceOverrides(object["instance_overrides"].toObject().toVariantMap());
        }
        if (m_currentProject && !modId.isEmpty()) {
            ModuleDefinition* def = m_currentProject->getModule(modId);
            if (def) {
                modNode->setDefinition(def);
            }
        }
    }
    
    // Set node properties
    node->setNodeId(object["id"].toString());
    
    // Set position
    QJsonObject position = object["position"].toObject();
    qreal x = position["x"].toDouble();
    qreal y = position["y"].toDouble();
    node->setPos(x, y);
    
    // Set properties
    QJsonObject properties = object["properties"].toObject();
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        // Hardware pin electrical configurations belong strictly to the Board Profile (.leconfig),
        // not the circuit graph (.leproject). Exclude pin mode/debounce properties from digital I/O nodes.
        if (nodeType.compare("DigitalInput", Qt::CaseInsensitive) == 0 ||
            nodeType.compare("DigitalOutput", Qt::CaseInsensitive) == 0) {
            if (it.key() == "mode" || it.key() == "outputType" || it.key() == "debounceMs") {
                continue;
            }
        }
        node->setProperty(it.key(), it.value().toVariant());
    }

    // Restore variable bindings
    if (object.contains("variable_bindings") && object["variable_bindings"].isObject()) {
        QJsonObject vbObj = object["variable_bindings"].toObject();
        for (auto it = vbObj.begin(); it != vbObj.end(); ++it) {
            node->setPropertyVariable(it.key(), it.value().toString());
        }
    }
    
    // Synchronize node-specific configuration from properties
    node->syncConfiguration();

    // Restore logic gate pin count if serialized pins exceed current pins
    if (node->isBooleanGate() && object.contains("pins")) {
        int serializedInputs = 0;
        const QJsonArray pinsArray = object["pins"].toArray();
        for (const QJsonValue& pinVal : pinsArray) {
            if (pinVal.toObject()["type"].toString() == "input") {
                serializedInputs++;
            }
        }
        if (serializedInputs >= 2 && serializedInputs <= 32 && serializedInputs != node->gateInputCount()) {
            node->setGateInputCount(serializedInputs);
        }
    }

    // Restore pin data types from serialized pins
    if (object.contains("pins")) {
        QJsonArray pinsArray = object["pins"].toArray();
        for (const QJsonValue& pinVal : pinsArray) {
            QJsonObject pinObj = pinVal.toObject();
            QString pinName = pinObj["name"].toString();
            QString pinType = pinObj["type"].toString();
            DataType dt = static_cast<DataType>(pinObj["dataType"].toInt());

            NodePin* pin = nullptr;
            if (pinType == "input") {
                pin = node->getPinByName(pinName, PinType::Input);
            } else if (pinType == "output") {
                pin = node->getPinByName(pinName, PinType::Output);
            }
            if (pin) {
                pin->setDataType(dt);
            }
        }
    }

    // Ensure serialized title is preserved after syncConfiguration
    if (object.contains("title") && !object["title"].toString().isEmpty()) {
        QString serializedTitle = object["title"].toString();
        QString al = node->getProperty("alias").toString().trimmed();
        if (!al.isEmpty()) {
            node->setTitle(al);
        } else {
            node->setTitle(serializedTitle);
        }
    }
    
    return node;
}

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

QJsonArray JsonSerializer::serializeGraphs(const ProjectModel* project) const
{
    QJsonArray graphsArray;
    
    for (NodeGraph* graph : project->graphs()) {
        graphsArray.append(serializeGraph(graph));
    }
    
    return graphsArray;
}

QJsonArray JsonSerializer::serializeNodes(const NodeGraph* graph) const
{
    QJsonArray nodesArray;
    
    for (NodeBase* node : graph->nodes()) {
        nodesArray.append(serializeNode(node));
    }
    
    return nodesArray;
}

QJsonArray JsonSerializer::serializeConnections(const NodeGraph* graph) const
{
    QJsonArray connectionsArray;
    if (!graph) return connectionsArray;
    
    for (NodeConnection* connection : graph->connections()) {
        if (connection && connection->startPin() && connection->endPin()) {
            NodeBase* src = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* dst = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            if (src && dst) {
                QJsonObject connectionObject;
                connectionObject["fromNodeId"] = src->nodeId();
                connectionObject["fromPinName"] = connection->startPin()->name();
                connectionObject["toNodeId"] = dst->nodeId();
                connectionObject["toPinName"] = connection->endPin()->name();
                connectionsArray.append(connectionObject);
            }
        }
    }
    
    return connectionsArray;
}

QJsonObject JsonSerializer::serializeNodeProperties(const NodeBase* node) const
{
    QJsonObject propertiesObject;
    if (!node) {
        return propertiesObject;
    }
    QVariantMap properties = node->properties();
    
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        // Hardware pin electrical configurations belong strictly to the Board Profile (.leconfig),
        // not the circuit graph (.leproject). Exclude pin mode/debounce properties from digital nodes.
        if (node->nodeType().compare("DigitalInput", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("Input", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("DigitalOutput", Qt::CaseInsensitive) == 0 ||
            node->nodeType().compare("Output", Qt::CaseInsensitive) == 0) {
            if (it.key() == "mode" || it.key() == "outputType" || it.key() == "debounceMs") {
                continue;
            }
        }
        propertiesObject[it.key()] = QJsonValue::fromVariant(it.value());
    }
    
    return propertiesObject;
}

QJsonArray JsonSerializer::serializeNodePins(const NodeBase* node) const
{
    QJsonArray pinsArray;
    
    // Input pins
    for (NodePin* pin : node->inputPins()) {
        QJsonObject pinObject;
        pinObject["name"] = pin->name();
        pinObject["type"] = "input";
        pinObject["dataType"] = static_cast<int>(pin->dataType());
        pinsArray.append(pinObject);
    }
    
    // Output pins
    for (NodePin* pin : node->outputPins()) {
        QJsonObject pinObject;
        pinObject["name"] = pin->name();
        pinObject["type"] = "output";
        pinObject["dataType"] = static_cast<int>(pin->dataType());
        pinsArray.append(pinObject);
    }
    
    return pinsArray;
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

bool JsonSerializer::deserializeGraphs(ProjectModel* project, const QJsonArray& array)
{
    for (const QJsonValue& value : array) {
        QJsonObject graphObject = value.toObject();
        NodeGraph* graph = new NodeGraph("", project);
        
        if (!deserializeGraph(graph, graphObject)) {
            delete graph;
            return false;
        }
        
        project->addGraph(graph);
    }
    
    return true;
}

bool JsonSerializer::deserializeNodes(NodeGraph* graph, const QJsonArray& array)
{
    for (const QJsonValue& value : array) {
        QJsonObject nodeObject = value.toObject();
        NodeBase* node = deserializeNode(nodeObject);
        
        if (!node) {
            return false;
        }
        
        graph->addNode(node);
    }
    
    return true;
}

bool JsonSerializer::deserializeConnections(NodeGraph* graph, const QJsonArray& array) const
{
    if (!graph) return false;

    for (const QJsonValue& val : array) {
        QJsonObject obj = val.toObject();
        QString fromId = obj["fromNodeId"].toString();
        QString fromPin = obj["fromPinName"].toString();
        QString toId = obj["toNodeId"].toString();
        QString toPin = obj["toPinName"].toString();

        NodeBase* srcNode = graph->getNode(fromId);
        NodeBase* dstNode = graph->getNode(toId);
        if (srcNode && dstNode) {
            NodePin* pStart = srcNode->getPinByName(fromPin, PinType::Output);
            if (!pStart) pStart = srcNode->getPinByName(fromPin, PinType::Input);
            NodePin* pEnd = dstNode->getPinByName(toPin, PinType::Input);
            if (!pEnd) pEnd = dstNode->getPinByName(toPin, PinType::Output);

            if (pStart && pEnd) {
                NodeConnection* conn = new NodeConnection(pStart, pEnd);
                graph->addConnection(conn);
            }
        }
    }
    return true;
}

#include "../compiler/CircuitCompiler.h"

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
