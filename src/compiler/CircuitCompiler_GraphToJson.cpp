#include "stdafx.h"
#include "CircuitCompiler.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../elements/CustomNode.h"
#include "../nodes/NodeFactory.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../elements/PortNodes.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>

QString CircuitCompiler::graphToJson(const QList<NodeBase*>& nodes,
                                     const QList<NodeConnection*>& connections,
                                     const BoardProfile& board,
                                     const QString& projectName,
                                     const QMap<QString, QString>& aliases,
                                     const QMap<QString, QVariant>& variables,
                                     int scanRateHz,
                                     int safetyMarginPct,
                                     const EventRecorderConfig& eventRecCfg,
                                     const SerConfig& serCfg)
{
    QJsonArray elementsArray;
    int autoDinIdx = 0;
    int autoDoutIdx = 0;
    QMap<NodeBase*, QString> nodeAddresses;

    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString type = node->nodeType().toUpper();
        if (type == "REGION") continue; // Visual organization region only
        QString name = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        QJsonObject el;
        el["name"] = name;

        node->serializeToJson(el, board, nodeAddresses, autoDinIdx, autoDoutIdx);

        if (node->isBooleanGate() && node->getProperty("invertOut").toBool()) {
            QString curType = el["type"].toString();
            if (curType == "AND") el["type"] = "NAND";
            else if (curType == "NAND") el["type"] = "AND";
            else if (curType == "OR") el["type"] = "NOR";
            else if (curType == "NOR") el["type"] = "OR";
        }

        QString nodeAlias = node->getProperty("alias").toString().trimmed();
        if (!nodeAlias.isEmpty() && nodeAlias.length() <= 7) {
            el["alias"] = nodeAlias;
        }

        if (node->isSerEnabled()) {
            el["ser"] = true;
            el["ser_trigger"] = node->serTrigger();
        }

        elementsArray.append(el);
    }

    QJsonArray netsArray;
    for (NodeConnection* conn : connections) {
        if (!conn || !conn->startPin() || !conn->endPin()) continue;
        NodePin* pStart = conn->startPin();
        NodePin* pEnd = conn->endPin();

        NodePin* outPin = (pStart->pinType() == PinType::Output) ? pStart : pEnd;
        NodePin* inPin = (pStart->pinType() == PinType::Input) ? pStart : pEnd;

        NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
        NodeBase* dstNode = dynamic_cast<NodeBase*>(inPin->parentItem());

        if (srcNode && dstNode) {
            QString srcName = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
            QString dstName = !dstNode->nodeId().isEmpty() ? dstNode->nodeId() : dstNode->title();
            QString portName = inPin->name().toLower();

            QJsonObject netObj;
            QJsonObject outObj;
            outObj["name"] = srcName;
            outObj["port"] = outPin->name().toLower();
            netObj["output"] = outObj;

            QJsonArray inArray;
            QJsonObject inObj;
            inObj["name"] = dstName;
            inObj["port"] = portName;
            inArray.append(inObj);
            netObj["inputs"] = inArray;

            netsArray.append(netObj);
        }
    }

    // Variables
    QJsonObject variablesObj;
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        if (it.value().typeId() == QMetaType::Bool) {
            variablesObj[it.key()] = it.value().toBool() ? 1 : 0;
        } else if (it.value().typeId() == QMetaType::Double || it.value().typeId() == QMetaType::Float) {
            variablesObj[it.key()] = it.value().toDouble();
        } else if (it.value().typeId() == QMetaType::Int || it.value().typeId() == QMetaType::LongLong) {
            variablesObj[it.key()] = it.value().toInt();
        } else {
            QString s = it.value().toString().trimmed();
            if (s.compare("true", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 1;
            } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 0;
            } else {
                bool ok = false;
                double d = s.toDouble(&ok);
                if (ok && !s.contains('.')) {
                    variablesObj[it.key()] = static_cast<int>(d);
                } else if (ok) {
                    variablesObj[it.key()] = d;
                } else if (!s.isEmpty()) {
                    variablesObj[it.key()] = s;
                }
            }
        }
    }
    if (variablesObj.isEmpty() && VariableManager::instance()) {
        for (VariableDefinition* vd : VariableManager::instance()->getAllVariables()) {
            if (vd && !vd->name().isEmpty()) {
                QVariant v = vd->defaultValue().isValid() ? vd->defaultValue() : vd->currentValue();
                if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                    variablesObj[vd->name()] = v.toBool() ? 1 : 0;
                } else if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) {
                    variablesObj[vd->name()] = v.toDouble();
                } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                    variablesObj[vd->name()] = v.toInt();
                } else {
                    QString s = v.toString().trimmed();
                    if (s.compare("true", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 1;
                    } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 0;
                    } else {
                        bool ok = false;
                        double d = s.toDouble(&ok);
                        if (ok && !s.contains('.')) {
                            variablesObj[vd->name()] = static_cast<int>(d);
                        } else if (ok) {
                            variablesObj[vd->name()] = d;
                        } else if (!s.isEmpty()) {
                            variablesObj[vd->name()] = s;
                        }
                    }
                }
            }
        }
    }

    // Aliases
    QJsonObject aliasesObj;
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        QString addr = BoardProfile::normalizeAddressKey(it.key().trimmed());
        QString al = it.value().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            aliasesObj[al] = addr;
        }
    }
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString al = node->getProperty("alias").toString().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            QString name = !node->nodeId().isEmpty() ? node->nodeId() : node->title();
            QString typeUpper = node->nodeType().toUpper();
            bool isRegisterNode = (typeUpper == "BOOLREGISTER" || typeUpper == "INTREGISTER" ||
                                   typeUpper == "FLOATREGISTER" || typeUpper == "COMPLEXREGISTER");
            if (isRegisterNode) {
                aliasesObj[al] = name;
            } else {
                QString explicitAddr = nodeAddresses.value(node).trimmed();
                if (explicitAddr.isEmpty()) {
                    explicitAddr = node->getProperty("address").toString().trimmed();
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    explicitAddr = QString("AIN%1").arg(node->getProperty("channel").toInt());
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT")) {
                    explicitAddr = QString("AOUT%1").arg(node->getProperty("channel").toInt());
                }
                if (!explicitAddr.isEmpty()) {
                    aliasesObj[al] = BoardProfile::normalizeAddressKey(explicitAddr);
                } else {
                    aliasesObj[al] = name;
                }
            }
        }
    }

    QJsonObject root;
    root["name"] = projectName;
    if (scanRateHz > 0) {
        root["scan_rate_hz"] = scanRateHz;
    }
    if (safetyMarginPct > 0) {
        root["safety_margin_pct"] = safetyMarginPct;
    }
    if (!variablesObj.isEmpty()) {
        root["variables"] = variablesObj;
    }
    if (!aliasesObj.isEmpty()) {
        root["aliases"] = aliasesObj;
    }

    // SER Channels (Sequence of Events Recorder)
    QJsonObject serObj;
    int serCap = serCfg.capacity > 0 ? serCfg.capacity : 64;
    QJsonArray serChansArr;
    QSet<QString> addedSerAddrs;
    for (const auto& ch : serCfg.channels) {
        if (!ch.address.isEmpty()) {
            QJsonObject co;
            co["address"] = ch.address;
            co["trigger"] = ch.trigger;
            serChansArr.append(co);
            addedSerAddrs.insert(ch.address);
        }
    }
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString explicitAddr = nodeAddresses.value(node).trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = node->getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        QString nodeTypeUpper = node->nodeType().toUpper();
        bool isDigitalOut = (nodeTypeUpper == "DIGITALOUTPUT" || nodeTypeUpper == "OUTPUT");
        bool isDigitalIn = (nodeTypeUpper == "DIGITALINPUT" || nodeTypeUpper == "INPUT");

        if (node->isSerEnabled() || (serCfg.enabled && (isDigitalOut || isDigitalIn))) {
            if (!explicitAddr.isEmpty() && !addedSerAddrs.contains(explicitAddr)) {
                QJsonObject co;
                co["address"] = explicitAddr;
                QString trig = node->isSerEnabled() ? node->serTrigger() : "both";
                co["trigger"] = trig;
                serChansArr.append(co);
                addedSerAddrs.insert(explicitAddr);
            }
        }
    }
    if (!serChansArr.isEmpty() || serCfg.enabled) {
        serObj["enabled"] = serCfg.enabled || !serChansArr.isEmpty();
        serObj["capacity"] = serCap;
        serObj["channels"] = serChansArr;
        root["ser"] = serObj;
    }

    // Event Recorder (Oscillography / Waveform capture)
    QJsonObject erObj;
    bool hasEventRec = eventRecCfg.enabled;
    QString trigAddr = eventRecCfg.trigger;
    QString trigEdge = eventRecCfg.triggerEdge;

    // Check if any canvas nodes are marked for Event Recorder or trigger block
    QString autoTrigAddr;
    QMap<int, QStringList> nodeLevels;
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString explicitAddr = nodeAddresses.value(node).trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = node->getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        if (node->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
            hasEventRec = true;
            QString edge = node->getProperty("trigger_edge", "rising").toString().toLower();
            if (!edge.isEmpty()) trigEdge = edge;

            // Find what connects to TRIG pin of this trigger node
            for (NodeConnection* conn : connections) {
                if (!conn || !conn->startPin() || !conn->endPin()) continue;
                NodePin* inPin = (conn->startPin()->pinType() == PinType::Input) ? conn->startPin() : conn->endPin();
                NodePin* outPin = (conn->startPin()->pinType() == PinType::Output) ? conn->startPin() : conn->endPin();
                if (inPin && inPin->parentItem() == node) {
                    NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
                    if (srcNode) {
                        QString srcAddr = nodeAddresses.value(srcNode).trimmed();
                        if (srcAddr.isEmpty()) srcAddr = srcNode->getProperty("address").toString().trimmed();
                        if (srcAddr.isEmpty()) srcAddr = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
                        if (!srcAddr.isEmpty()) {
                            autoTrigAddr = srcAddr;
                            break;
                        }
                    }
                }
            }
            if (autoTrigAddr.isEmpty()) {
                autoTrigAddr = explicitAddr;
            }
        } else if (node->isEventRecTrigger() && autoTrigAddr.isEmpty()) {
            autoTrigAddr = explicitAddr;
            hasEventRec = true;
        }

        if (node->isEventRecEnabled()) {
            for (int l : node->eventRecLevels()) {
                nodeLevels[l].append(explicitAddr);
            }
            hasEventRec = true;
        }
    }
    if (!autoTrigAddr.isEmpty()) {
        trigAddr = autoTrigAddr;
    }

    if (hasEventRec) {
        erObj["enabled"] = true;
        if (!trigAddr.isEmpty()) {
            erObj["trigger"] = trigAddr;
            erObj["trigger_source"] = trigAddr;
        }
        erObj["trigger_edge"] = !trigEdge.isEmpty() ? trigEdge : "rising";

        QJsonArray lvlsArr;
        if (!eventRecCfg.levels.isEmpty()) {
            for (const auto& lvl : eventRecCfg.levels) {
                if (!lvl.enabled) continue;
                QJsonObject lo;
                lo["rate_div"] = lvl.rateDiv;
                lo["length"] = lvl.length;
                lo["pre_trigger"] = lvl.preTrigger;
                QJsonArray regArr;
                QSet<QString> regSet;
                for (const QString& r : lvl.registers) {
                    if (!regSet.contains(r)) {
                        regArr.append(r);
                        regSet.insert(r);
                    }
                }
                for (const QString& r : nodeLevels.value(lvl.levelId)) {
                    if (!regSet.contains(r)) {
                        regArr.append(r);
                        regSet.insert(r);
                    }
                }
                lo["registers"] = regArr;
                lvlsArr.append(lo);
            }
        } else if (!nodeLevels.isEmpty()) {
            for (auto it = nodeLevels.begin(); it != nodeLevels.end(); ++it) {
                QJsonObject lo;
                lo["rate_div"] = (it.key() == 1) ? 1 : (it.key() == 2 ? 4 : 8);
                lo["length"] = 32;
                lo["pre_trigger"] = 8;
                QJsonArray regArr;
                for (const QString& r : it.value()) regArr.append(r);
                lo["registers"] = regArr;
                lvlsArr.append(lo);
            }
        }
        if (!lvlsArr.isEmpty()) {
            erObj["levels"] = lvlsArr;
            root["event_recorder"] = erObj;
        }
    }

    root["elements"] = elementsArray;
    root["nets"] = netsArray;
    QJsonDocument doc(root);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}
