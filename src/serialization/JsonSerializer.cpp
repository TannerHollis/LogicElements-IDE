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
        rootObject["board_profile"] = project->boardProfile().withoutOverrides().toJson();
    }

    // What the last compile found, so that it is there when the project opens again
    if (project->compileStats().valid) rootObject["statistics"] = project->compileStats().toJson();

    // Serialize circuit designer pin aliases and debounce overrides
    rootObject["pin_overrides_only"] = true; // older files have the names from the board here too
    QJsonObject pinAliasesObj;
    QMap<QString, QString> aliases = project->boardProfile().nameOverrides();
    aliases.insert(project->pinAliases());
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        if (!it.value().isEmpty()) {
            pinAliasesObj[BoardProfile::normalizeAddressKey(it.key())] = it.value();
        }
    }
    rootObject["pin_aliases"] = pinAliasesObj;

    QJsonObject pinDebouncesObj;
    QMap<QString, int> debounces = project->boardProfile().debounceOverrides();
    debounces.insert(project->pinDebounceOverrides());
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
    if (er != EventRecorderConfig()) {
        QJsonObject erObj;
        erObj["enabled"] = er.enabled;
        erObj["off"] = er.off;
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

    project->setCompileStats(CompileStats::fromJson(rootObject["statistics"].toObject()));

    // Deserialize embedded board profile if present, with fallback/merge from canonical profile
    BoardProfile bp{QString()};
    if (rootObject.contains("board_profile") && rootObject["board_profile"].isObject()) {
        bp = BoardProfile::fromJson(rootObject["board_profile"].toObject());
    }

    QString boardName = bp.name().trimmed();
    if (boardName.isEmpty()) {
        boardName = project->targetDevice().trimmed();
    }

    BoardProfile canonicalProf;
    const bool foundCanonical = BoardProfile::findByName(boardName, canonicalProf);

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

    QJsonObject pinDebouncesObj = rootObject["pin_debounces"].toObject();
    QMap<QString, int> debounces;
    for (auto it = pinDebouncesObj.begin(); it != pinDebouncesObj.end(); ++it) {
        debounces[BoardProfile::normalizeAddressKey(it.key())] = it.value().toInt();
    }
    if (!rootObject["pin_overrides_only"].toBool()) {
        // These are all names and times, not just those of the project. The config of the board tells which are which.
        for (const QString& address : aliases.keys()) {
            if (!bp.hasPin(address)) continue;
            const QString fromBoard = foundCanonical ? canonicalProf.getPinAlias(address) : QString();
            bp.setBoardAlias(address, fromBoard);
            if (aliases[address] == fromBoard) aliases.remove(address);
        }
        for (const QString& address : debounces.keys()) {
            const int fromBoard = foundCanonical ? canonicalProf.getPinDebounce(address) : 20;
            bp.setBoardDebounce(address, fromBoard);
            if (debounces[address] == fromBoard) debounces.remove(address);
        }
    }
    bp.applyOverrides(aliases, debounces);
    project->setBoardProfile(bp);
    project->setPinAliases(aliases);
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
    EventRecorderConfig er;
    if (rootObject["event_recorder"].isObject()) {
        QJsonObject erObj = rootObject["event_recorder"].toObject();
        er.off = erObj.value("off").toBool();
        er.enabled = erObj.value("enabled").toBool(true);
        er.trigger = erObj.value("trigger").toString();
        er.triggerEdge = erObj.value("trigger_edge").toString("rising");
        if (erObj["levels"].isArray()) {
            er.levels.clear();
            for (const auto& v : erObj["levels"].toArray()) {
                if (v.isObject()) {
                    QJsonObject lo = v.toObject();
                    EventRecLevelConfig lvl;
                    lvl.levelId = lo.value("level_id").toInt(1);
                    lvl.enabled = lo.value("enabled").toBool(true);
                    lvl.rateDiv = lo.value("rate_div").toInt(1);
                    lvl.length = lo.value("length").toInt(32);
                    lvl.preTrigger = lo.value("pre_trigger").toInt(8);
                    er.levels.append(lvl);
                }
            }
        }
    }
    project->setEventRecorderConfig(er);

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

// Configuration export, schema validation, and LogicElements JSON generation
// are decomposed into JsonSerializer_Export.cpp.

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

QJsonObject JsonSerializer::serializeProjectInfo(const ProjectModel* project) const
{
    QJsonObject projectInfo;
    ProjectInfo info = project->projectInfo();
    
    projectInfo["name"] = info.name;
    projectInfo["version"] = info.version;
    projectInfo["description"] = info.description;
    if (!info.author.isEmpty()) projectInfo["author"] = info.author;
    if (!info.site.isEmpty()) projectInfo["site"] = info.site;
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
    info.author = object["author"].toString();
    info.site = object["site"].toString();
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

