#include "stdafx.h"
#include "CircuitCompiler.h"
#include "RecordedLevel.h"
#include "ElementExpansion.h"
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

        if ((node->isBooleanGate() || type == "NOT") && node->getProperty("invertOut").toBool()) {
            QString curType = el["type"].toString();
            if (curType == "AND") el["type"] = "NAND";
            else if (curType == "NAND") el["type"] = "AND";
            else if (curType == "OR") el["type"] = "NOR";
            else if (curType == "NOR") el["type"] = "OR";
            else el["invert_out"] = true;
        }

        // A frequency that comes from a variable is only known now
        auto bound = [node](const char* key) { return node->propertyVariableBindings().contains(key) || node->properties().value(key).toString().startsWith('@'); };
        if (auto* fir = qobject_cast<FirFilterNode*>(node); fir && fir->filterType() != "Custom" && (bound("taps") || bound("cutoff_hz") || bound("cutoff2_hz"))) {
            FirFilterNode design;
            design.setFilterType(fir->filterType());
            design.setWindowType(fir->windowType());
            design.setTaps(fir->taps());
            design.setCutoffHz(fir->cutoffHz());
            design.setCutoff2Hz(fir->cutoff2Hz());
            design.designFilter(scanRateHz);
            el["coefficients"] = design.coefficients();
        } else if (type == "LPF" && bound("cutoff_hz")) {
            el["alpha"] = qBound(0.001, 1.0 - std::exp(-2.0 * 3.141592653589793 * node->getProperty("cutoff_hz").toDouble() / qMax(1, scanRateHz)), 1.0);
        }

        QString nodeAlias = node->getProperty("alias").toString().trimmed();
        if (!nodeAlias.isEmpty() && nodeAlias.length() <= 7) {
            el["alias"] = nodeAlias;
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
            // The pin of an analog input is called Val on the sheet
            outObj["port"] = srcNode->nodeType().compare("AnalogInput", Qt::CaseInsensitive) == 0 ? QString("out") : outPin->name().toLower();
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

    // Formulas go out as values, because the compiler doesn't know conditions like "A > 5 ? 1 : 2".
    // One that Studio can't work out goes as it is, so that the compiler reports it.
    QMap<QString, QString> formulas;
    for (auto it = variablesObj.constBegin(); it != variablesObj.constEnd(); ++it) formulas[it.key()] = it.value().toVariant().toString();
    const auto values = VariableEvaluator::evaluateAll(formulas);
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (variablesObj[it.key()].isString() && it->isValid) variablesObj[it.key()] = it->numericValue;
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

    // Event Recorder. Signals go by element name, because the compiler numbers the registers itself.
    const QList<RecordedLevel> levels = recordedLevels(nodes, connections, eventRecCfg, aliases);
    if (!levels.isEmpty()) {
        QJsonArray levelArray;
        for (const RecordedLevel& level : levels) {
            QJsonArray registers;
            for (const RecordedLevel::Channel& channel : level.channels) registers.append(channel.element);

            QJsonObject item;
            item["level"] = level.levelId;
            item["rate_div"] = level.rateDiv;
            item["length"] = level.length;
            item["pre_trigger"] = level.preTrigger;
            item["trigger"] = level.trigger;
            item["trigger_edge"] = level.triggerEdge;
            item["registers"] = registers;
            levelArray.append(item);
        }
        QJsonObject recorder;
        recorder["enabled"] = true;
        recorder["levels"] = levelArray;
        root["event_recorder"] = recorder;
    }

    expandElements(elementsArray, netsArray);
    root["elements"] = elementsArray;
    root["nets"] = netsArray;
    QJsonDocument doc(root);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}
