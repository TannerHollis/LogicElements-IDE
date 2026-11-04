#include "stdafx.h"
#include "ProjectModel.h"
#include "NodeGraph.h"
#include "../nodes/NodeBase.h"
#include "../modules/ModuleDefinition.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>
#include <QtCore/QSet>

quint32 ProjectModel::calculateTotalNvramBytes() const
{
    quint32 retentiveBytes = 0;
    int retCount = 0;
    for (NodeGraph* g : m_graphs) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (!n) continue;
            if (n->getProperty("retentive").toBool() || n->property("retentive").toBool()) {
                retCount++;
                QString t = n->nodeType().toUpper();
                if (t.contains("BOOL")) retentiveBytes += 1;
                else if (t.contains("COMPLEX")) retentiveBytes += 8;
                else retentiveBytes += 4;
            }
        }
    }
    if (retCount > 0) {
        retentiveBytes += 32; // Slot NVRAM header
    }

    quint32 serBytes = 0;
    int serCap = m_serConfig.capacity > 0 ? m_serConfig.capacity : 64;
    bool hasSer = m_serConfig.enabled;
    if (!hasSer) {
        for (NodeGraph* g : m_graphs) {
            if (!g) continue;
            for (NodeBase* n : g->nodes()) {
                if (n && n->isSerEnabled()) {
                    hasSer = true;
                    break;
                }
            }
            if (hasSer) break;
        }
    }
    if (hasSer) {
        serBytes = 20 + static_cast<quint32>(serCap * 16);
    }

    quint32 eventRecBytes = 0;
    bool hasEventRec = m_eventRecorderConfig.enabled;
    if (!hasEventRec) {
        for (NodeGraph* g : m_graphs) {
            if (!g) continue;
            for (NodeBase* n : g->nodes()) {
                if (n && (n->isEventRecEnabled() || n->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0)) {
                    hasEventRec = true;
                    break;
                }
            }
            if (hasEventRec) break;
        }
    }

    if (hasEventRec) {
        eventRecBytes = 100; // Event rec NV header
        for (int l = 0; l < 3; ++l) {
            bool lvlEnabled = (l < m_eventRecorderConfig.levels.size()) ? m_eventRecorderConfig.levels[l].enabled : (l == 0);
            int lvlLength = (l < m_eventRecorderConfig.levels.size() && m_eventRecorderConfig.levels[l].length > 0) ? m_eventRecorderConfig.levels[l].length : 32;

            QSet<QString> regs;
            if (l < m_eventRecorderConfig.levels.size()) {
                for (const QString& reg : m_eventRecorderConfig.levels[l].registers) {
                    if (!reg.trimmed().isEmpty()) regs.insert(reg.trimmed().toUpper());
                }
            }
            for (NodeGraph* g : m_graphs) {
                if (!g) continue;
                for (NodeBase* n : g->nodes()) {
                    if (n && n->isEventRecEnabledForLevel(l + 1)) {
                        QString addr = n->getProperty("address").toString().trimmed().toUpper();
                        if (addr.isEmpty()) addr = (!n->nodeId().isEmpty() ? n->nodeId() : n->title()).toUpper();
                        if (!addr.isEmpty()) regs.insert(addr);
                    }
                }
            }

            if (!lvlEnabled) continue;

            quint32 rowSize = 8; // time_us
            for (const QString& r : regs) {
                if (r.startsWith("%I") || r.startsWith("%Q") || r.startsWith("%B") || r.startsWith("%M") ||
                    r.startsWith("B") || r.startsWith("IN") || r.startsWith("OUT") || r.startsWith("M")) {
                    rowSize += 1;
                } else if (r.startsWith("%C") || r.startsWith("C")) {
                    rowSize += 8;
                } else {
                    rowSize += 4;
                }
            }
            eventRecBytes += static_cast<quint32>(lvlLength * rowSize);
        }
    }

    return retentiveBytes + serBytes + eventRecBytes;
}

QVariantMap ProjectModel::toVariantMap() const
{
    QVariantMap data;
    
    // Project info
    QVariantMap projectData;
    projectData["name"] = m_projectInfo.name;
    projectData["version"] = m_projectInfo.version;
    projectData["description"] = m_projectInfo.description;
    projectData["targetDevice"] = m_projectInfo.targetDevice;
    projectData["optLevel"] = m_projectInfo.optLevel;
    projectData["scanRateHz"] = m_projectInfo.scanRateHz;
    projectData["safetyMarginPct"] = m_projectInfo.safetyMarginPct;
    projectData["emitChunkedContainer"] = m_projectInfo.emitChunkedContainer;
    projectData["simplifyBoolean"] = m_projectInfo.simplifyBoolean;
    projectData["fuseInstructions"] = m_projectInfo.fuseInstructions;
    projectData["enableMultiRate"] = m_projectInfo.enableMultiRate;
    projectData["rateMedDiv"] = m_projectInfo.rateMedDiv;
    projectData["rateSlowDiv"] = m_projectInfo.rateSlowDiv;
    projectData["signBinary"] = m_projectInfo.signBinary;
    projectData["ed25519PublicKeyHex"] = m_projectInfo.ed25519PublicKeyHex;
    projectData["ed25519SecretKeyHex"] = m_projectInfo.ed25519SecretKeyHex;
    projectData["createdDate"] = m_projectInfo.createdDate.toString(Qt::ISODate);
    projectData["modifiedDate"] = m_projectInfo.modifiedDate.toString(Qt::ISODate);
    data["project"] = projectData;
    data["optLevel"] = m_projectInfo.optLevel;

    // Event recorder
    if (m_eventRecorderConfig.enabled) {
        QVariantMap erMap;
        erMap["enabled"] = true;
        erMap["trigger"] = m_eventRecorderConfig.trigger;
        erMap["trigger_edge"] = m_eventRecorderConfig.triggerEdge;
        QVariantList lvls;
        for (const auto& l : m_eventRecorderConfig.levels) {
            QVariantMap lm;
            lm["level_id"] = l.levelId;
            lm["enabled"] = l.enabled;
            lm["rate_div"] = l.rateDiv;
            lm["length"] = l.length;
            lm["pre_trigger"] = l.preTrigger;
            lm["registers"] = l.registers;
            lvls.append(lm);
        }
        erMap["levels"] = lvls;
        data["event_recorder"] = erMap;
    }

    // SER
    if (m_serConfig.enabled) {
        QVariantMap serMap;
        serMap["enabled"] = true;
        serMap["capacity"] = m_serConfig.capacity;
        QVariantList chans;
        for (const auto& c : m_serConfig.channels) {
            QVariantMap cm;
            cm["address"] = c.address;
            cm["trigger"] = c.trigger;
            chans.append(cm);
        }
        serMap["channels"] = chans;
        data["ser"] = serMap;
    }
    
    // Graphs
    QVariantList graphsData;
    for (NodeGraph* graph : m_graphs) {
        graphsData.append(graph->toVariantMap());
    }
    data["graphs"] = graphsData;
    
    return data;
}

bool ProjectModel::fromVariantMap(const QVariantMap& data)
{
    // Load project info
    QVariantMap projectData = data.value("project").toMap();
    m_projectInfo.name = projectData.value("name", "Untitled Project").toString();
    m_projectInfo.version = projectData.value("version", "1.0.0").toString();
    m_projectInfo.description = projectData.value("description", "").toString();
    m_projectInfo.targetDevice = projectData.value("targetDevice", "Generic Microcontroller").toString();
    m_projectInfo.optLevel = data.contains("optLevel") ? data.value("optLevel").toInt() : projectData.value("optLevel", 2).toInt();
    m_projectInfo.scanRateHz = projectData.value("scanRateHz", 0).toInt();
    m_projectInfo.safetyMarginPct = projectData.value("safetyMarginPct", 150).toInt();
    m_projectInfo.emitChunkedContainer = projectData.value("emitChunkedContainer", true).toBool();
    m_projectInfo.simplifyBoolean = projectData.value("simplifyBoolean", true).toBool();
    m_projectInfo.fuseInstructions = projectData.value("fuseInstructions", true).toBool();
    m_projectInfo.enableMultiRate = projectData.value("enableMultiRate", false).toBool();
    m_projectInfo.rateMedDiv = projectData.value("rateMedDiv", 48).toInt();
    m_projectInfo.rateSlowDiv = projectData.value("rateSlowDiv", 480).toInt();
    m_projectInfo.signBinary = projectData.value("signBinary", false).toBool();
    m_projectInfo.ed25519PublicKeyHex = projectData.value("ed25519PublicKeyHex", "").toString();
    m_projectInfo.ed25519SecretKeyHex = projectData.value("ed25519SecretKeyHex", "").toString();
    
    QString createdDateStr = projectData.value("createdDate").toString();
    if (!createdDateStr.isEmpty()) {
        m_projectInfo.createdDate = QDateTime::fromString(createdDateStr, Qt::ISODate);
    }
    
    QString modifiedDateStr = projectData.value("modifiedDate").toString();
    if (!modifiedDateStr.isEmpty()) {
        m_projectInfo.modifiedDate = QDateTime::fromString(modifiedDateStr, Qt::ISODate);
    }
    
    // Clear existing graphs
    qDeleteAll(m_graphs);
    m_graphs.clear();
    m_currentGraph = nullptr;
    
    // Load graphs
    QVariantList graphsData = data.value("graphs").toList();
    for (const QVariant& graphVariant : graphsData) {
        QVariantMap graphData = graphVariant.toMap();
        NodeGraph* graph = new NodeGraph("", this);
        graph->fromVariantMap(graphData);
        m_graphs.append(graph);
    }
    
    // Set first graph as current
    if (!m_graphs.isEmpty()) {
        setCurrentGraph(m_graphs.first());
    }

    // Load Event Recorder settings if present
    if (data.contains("event_recorder") && data.value("event_recorder").typeId() == QMetaType::QVariantMap) {
        QVariantMap erMap = data.value("event_recorder").toMap();
        m_eventRecorderConfig.enabled = erMap.value("enabled", false).toBool();
        m_eventRecorderConfig.trigger = erMap.value("trigger", "%I0").toString();
        m_eventRecorderConfig.triggerEdge = erMap.value("trigger_edge", "rising").toString();
        m_eventRecorderConfig.levels.clear();
        for (const QVariant& lv : erMap.value("levels").toList()) {
            QVariantMap lm = lv.toMap();
            EventRecLevelConfig l;
            l.levelId = lm.value("level_id", 1).toInt();
            l.enabled = lm.value("enabled", true).toBool();
            l.rateDiv = lm.value("rate_div", 1).toInt();
            l.length = lm.value("length", 32).toInt();
            l.preTrigger = lm.value("pre_trigger", 8).toInt();
            l.registers = lm.value("registers").toStringList();
            m_eventRecorderConfig.levels.append(l);
        }
    }

    // Load SER settings if present
    if (data.contains("ser") && data.value("ser").typeId() == QMetaType::QVariantMap) {
        QVariantMap serMap = data.value("ser").toMap();
        m_serConfig.enabled = serMap.value("enabled", false).toBool();
        m_serConfig.capacity = serMap.value("capacity", 64).toInt();
        m_serConfig.channels.clear();
        for (const QVariant& cv : serMap.value("channels").toList()) {
            QVariantMap cm = cv.toMap();
            SerChannelConfig sc;
            sc.address = cm.value("address").toString();
            sc.trigger = cm.value("trigger", "rising").toString();
            m_serConfig.channels.append(sc);
        }
    }
    
    setModified(false);
    emit projectChanged();
    
    return true;
}

bool ProjectModel::saveToFile(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to open file for writing:" << filePath;
        return false;
    }
    
    QVariantMap data = toVariantMap();
    QJsonDocument doc = QJsonDocument::fromVariant(data);
    
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        qWarning() << "Failed to write to file:" << filePath;
        return false;
    }
    
    setProjectFilePath(filePath);
    setModified(false);
    
    qDebug() << "Project saved to:" << filePath;
    return true;
}

bool ProjectModel::loadFromFile(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open file for reading:" << filePath;
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qWarning() << "JSON parse error:" << error.errorString();
        return false;
    }
    
    QVariantMap variantData = doc.toVariant().toMap();
    bool success = fromVariantMap(variantData);
    
    if (success) {
        setProjectFilePath(filePath);
        setNewProject(false);
        qDebug() << "Project loaded from:" << filePath;
    }
    
    return success;
}
