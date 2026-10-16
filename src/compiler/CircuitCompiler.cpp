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
#include <QtCore/QRandomGenerator>
#include <iostream>
#include "le_compiler.h"

bool CircuitCompiler::generateEd25519Keypair(QString& outPublicKeyHex, QString& outSecretKeyHex, const QByteArray& seed32)
{
    QByteArray seed = seed32;
    if (seed.size() != 32) {
        seed.resize(32);
        for (int i = 0; i < 32; i += 4) {
            quint32 r = QRandomGenerator::global()->generate();
            memcpy(seed.data() + i, &r, 4);
        }
    }
    uint8_t pk[32];
    uint8_t sk[64];
    int rc = le_compiler_keygen(pk, sk, reinterpret_cast<const uint8_t*>(seed.constData()));
    if (rc != 0) return false;

    outPublicKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(pk), 32).toHex());
    outSecretKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk), 64).toHex());
    return true;
}

quint32 CircuitCompiler::computeCrc32(const quint8* data, size_t length)
{
    if (!data || length == 0) return 0;
    quint32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}


CompileResult CircuitCompiler::compile(const ProjectModel* project, const BoardProfile& board, int optLevel)
{
    if (!project) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Project model is null.";
        return res;
    }

    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;
    for (NodeGraph* g : project->graphs()) {
        if (g) {
            allNodes.append(g->nodes());
            allConnections.append(g->connections());
        }
    }

    Options opts;
    opts.optLevel = optLevel;
    opts.emitChunkedContainer = project->emitChunkedContainer();
    opts.simplifyBoolean = project->simplifyBoolean();
    opts.fuseInstructions = project->fuseInstructions();
    opts.enableMultiRate = project->enableMultiRate();
    opts.rateMedDiv = project->rateMedDiv();
    opts.rateSlowDiv = project->rateSlowDiv();
    opts.signBinary = project->signBinary();
    opts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();

    return compile(allNodes, allConnections, board, optLevel, project->pinAliases(), {}, project->scanRateHz(), project->safetyMarginPct(), project->eventRecorderConfig(), project->serConfig(), project, &opts);
}

CompileResult CircuitCompiler::compile(const NodeGraph* graph, const BoardProfile& board, int optLevel, int scanRateHz, int safetyMarginPct)
{
    if (!graph) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Node graph is null.";
        return res;
    }
    return compile(graph->nodes(), graph->connections(), board, optLevel, {}, {}, scanRateHz, safetyMarginPct);
}

bool CircuitCompiler::validateScopeAliases(const QList<NodeBase*>& scopeNodes,
                                           const QString& scopeName,
                                           const QMap<QString, QString>& pinAliases,
                                           QString& errorMessage)
{
    QMap<QString, QString> pinAliasToAddr;
    for (auto it = pinAliases.begin(); it != pinAliases.end(); ++it) {
        QString addr = it.key().trimmed();
        QString al = it.value().trimmed();
        if (al.isEmpty()) continue;
        QString upperAl = al.toUpper();
        QString normAddr = BoardProfile::normalizeAddressKey(addr).toUpper();
        if (pinAliasToAddr.contains(upperAl) && pinAliasToAddr.value(upperAl) != normAddr) {
            errorMessage = QString("Duplicate Alias Error: Alias '%1' is assigned to both '%2' and '%3' in scope '%4'.")
                               .arg(al, pinAliasToAddr.value(upperAl), normAddr, scopeName);
            return false;
        }
        pinAliasToAddr.insert(upperAl, normAddr);
    }

    QMap<QString, QString> seenNodeAliases;
    for (NodeBase* node : scopeNodes) {
        if (!node) continue;
        QString typeUpper = node->nodeType().toUpper();
        if (typeUpper == "REGION" || typeUpper == "MODULE" ||
            typeUpper == "PORTINPUT" || typeUpper == "PORTOUTPUT" ||
            qobject_cast<ModuleNode*>(node) != nullptr ||
            qobject_cast<PortInputNode*>(node) != nullptr ||
            qobject_cast<PortOutputNode*>(node) != nullptr) {
            continue;
        }

        bool isRegister = (typeUpper == "BOOLREGISTER" || typeUpper == "INTREGISTER" ||
                           typeUpper == "FLOATREGISTER" || typeUpper == "COMPLEXREGISTER");
        bool isIoNode = (typeUpper == "DIGITALINPUT" || typeUpper == "INPUT" ||
                         typeUpper == "DIGITALOUTPUT" || typeUpper == "OUTPUT" ||
                         typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT" ||
                         typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT");

        QString al = node->getProperty("alias").toString().trimmed();
        if (isRegister && al.isEmpty()) {
            al = node->title().trimmed();
            if (al.isEmpty()) al = node->nodeId().trimmed();
        }
        if (al.isEmpty()) continue;

        QString upperAl = al.toUpper();
        QString nodeDesc = QString("%1 '%2'").arg(node->nodeType(), !node->title().isEmpty() ? node->title() : node->nodeId());

        if (seenNodeAliases.contains(upperAl)) {
            errorMessage = QString("Duplicate Alias Error: Alias '%1' is used by both %2 and %3 in scope '%4'. Elements in the same scope cannot share an alias.")
                               .arg(al, seenNodeAliases.value(upperAl), nodeDesc, scopeName);
            return false;
        }

        if (pinAliasToAddr.contains(upperAl)) {
            QString mappedPinAddr = pinAliasToAddr.value(upperAl);
            bool isHwIoAddr = mappedPinAddr.startsWith("%I") || mappedPinAddr.startsWith("%Q") ||
                              mappedPinAddr.startsWith("AIN") || mappedPinAddr.startsWith("AOUT");
            if (isHwIoAddr) {
                QString nodeHwAddr = node->getProperty("address").toString().trimmed().toUpper();
                if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    nodeHwAddr = QString("AIN%1").arg(node->getProperty("channel").toInt());
                } else if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT")) {
                    nodeHwAddr = QString("AOUT%1").arg(node->getProperty("channel").toInt());
                }
                QString normNodeHwAddr = BoardProfile::normalizeAddressKey(nodeHwAddr).toUpper();
                if (!isIoNode || (!normNodeHwAddr.isEmpty() && normNodeHwAddr != mappedPinAddr)) {
                    errorMessage = QString("Duplicate Alias Error: Alias '%1' on %2 conflicts with pin alias for '%3' in scope '%4'.")
                                       .arg(al, nodeDesc, mappedPinAddr, scopeName);
                    return false;
                }
            }
        }

        seenNodeAliases.insert(upperAl, nodeDesc);
    }

    return true;
}

bool CircuitCompiler::elaborateModules(const QList<NodeBase*>& nodes,
                                       const QList<NodeConnection*>& connections,
                                       const ProjectModel* project,
                                       QList<NodeBase*>& outNodes,
                                       QList<NodeConnection*>& outConnections,
                                       QList<QGraphicsItem*>& allocatedObjects,
                                       QString& errorMessage,
                                       const QMap<QString, QString>& extraPinAliases)
{
    QMap<QString, QString> topPinAliases = project ? project->pinAliases() : QMap<QString, QString>{};
    for (auto it = extraPinAliases.begin(); it != extraPinAliases.end(); ++it) {
        if (!topPinAliases.contains(it.key())) {
            topPinAliases.insert(it.key(), it.value());
        }
    }

    if (!validateScopeAliases(nodes, "Project", topPinAliases, errorMessage)) {
        return false;
    }

    QSet<QString> usedAliases;
    QSet<QString> usedNodeIds;
    QSet<QString> usedPrefixes;

    for (auto it = topPinAliases.begin(); it != topPinAliases.end(); ++it) {
        QString al = it.value().trimmed();
        if (!al.isEmpty()) usedAliases.insert(al.toUpper());
    }
    for (NodeBase* n : nodes) {
        if (!n) continue;
        QString nType = n->nodeType().toUpper();
        if (nType == "MODULE" || qobject_cast<ModuleNode*>(n) != nullptr) continue;
        QString nid = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
        if (!nid.isEmpty()) usedNodeIds.insert(nid.toUpper());
        bool isReg = (nType == "BOOLREGISTER" || nType == "INTREGISTER" ||
                      nType == "FLOATREGISTER" || nType == "COMPLEXREGISTER");
        QString al = n->getProperty("alias").toString().trimmed();
        if (isReg && al.isEmpty()) {
            al = n->title().trimmed();
            if (al.isEmpty()) al = nid.trimmed();
        }
        if (!al.isEmpty()) usedAliases.insert(al.toUpper());
    }

    QList<NodeGraph*> tempGraphs;
    std::function<bool(const QList<NodeBase*>&, const QList<NodeConnection*>&, QSet<QString>&, int, QList<NodeBase*>&, QList<NodeConnection*>&)> expandRecursive;

    expandRecursive = [&](const QList<NodeBase*>& inNodes,
                          const QList<NodeConnection*>& inConnections,
                          QSet<QString>& activeModuleIds,
                          int depth,
                          QList<NodeBase*>& flatNodes,
                          QList<NodeConnection*>& flatConnections) -> bool {
        if (depth > 32) {
            errorMessage = "Maximum module nesting depth exceeded (potential circular reference).";
            return false;
        }

        bool hasModule = false;
        for (NodeBase* n : inNodes) {
            if (n && (qobject_cast<ModuleNode*>(n) || n->nodeType().compare("Module", Qt::CaseInsensitive) == 0)) {
                hasModule = true;
                break;
            }
        }

        if (!hasModule) {
            flatNodes = inNodes;
            flatConnections = inConnections;
            return true;
        }

        QList<NodeBase*> stepNodes = inNodes;
        QList<NodeConnection*> stepConnections = inConnections;

        for (int i = 0; i < stepNodes.size(); ++i) {
            NodeBase* cand = stepNodes[i];
            ModuleNode* modNode = qobject_cast<ModuleNode*>(cand);
            if (!modNode && cand && cand->nodeType().compare("Module", Qt::CaseInsensitive) == 0) {
                modNode = dynamic_cast<ModuleNode*>(cand);
            }
            if (!modNode) continue;

            ModuleDefinition* def = modNode->definition();
            if (!def && project && !modNode->referencedModuleId().isEmpty()) {
                def = project->getModule(modNode->referencedModuleId());
            }
            if (!def) {
                errorMessage = QString("Module instance '%1' is missing its module definition.").arg(modNode->title());
                return false;
            }

            if (activeModuleIds.contains(def->moduleId())) {
                errorMessage = QString("Circular module dependency detected involving module '%1'.").arg(def->moduleName());
                return false;
            }

            activeModuleIds.insert(def->moduleId());

            NodeGraph* modGraph = def->graph();
            NodeGraph* tempGraph = nullptr;
            if (!modGraph) {
                tempGraph = new NodeGraph(def->moduleName());
                tempGraphs.append(tempGraph);
                JsonSerializer serializer;
                serializer.deserializeGraph(tempGraph, def->internalGraph());
                modGraph = tempGraph;
            }

            if (!validateScopeAliases(modGraph->nodes(), QString("Module '%1'").arg(def->moduleName()), {}, errorMessage)) {
                activeModuleIds.remove(def->moduleId());
                return false;
            }

            QString modAlias = modNode->getProperty("alias").toString().trimmed();
            QString basePrefix;
            if (!modAlias.isEmpty()) {
                basePrefix = modAlias;
            } else if (!modNode->nodeId().isEmpty()) {
                basePrefix = modNode->nodeId();
            } else {
                basePrefix = modNode->title().trimmed().replace(' ', '_');
            }
            if (basePrefix.isEmpty()) basePrefix = "M";
            QString prefix = basePrefix;
            int prefixIdx = 2;
            while (usedPrefixes.contains(prefix.toUpper())) {
                prefix = QString("%1_%2").arg(basePrefix).arg(prefixIdx++);
            }
            usedPrefixes.insert(prefix.toUpper());

            QMap<NodeBase*, NodeBase*> internalToCloned;
            QList<NodeBase*> clonedNonPortNodes;

            for (NodeBase* intNode : modGraph->nodes()) {
                if (!intNode) continue;
                bool isPort = (qobject_cast<PortInputNode*>(intNode) != nullptr) ||
                              (qobject_cast<PortOutputNode*>(intNode) != nullptr) ||
                              (intNode->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0) ||
                              (intNode->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0);
                if (isPort) continue;

                JsonSerializer ser;
                QJsonObject nodeObj = ser.serializeNode(intNode);
                QString origId = intNode->nodeId().isEmpty() ? intNode->title() : intNode->nodeId();
                QString namespacedId = prefix + "__" + origId;
                int idIdx = 2;
                while (usedNodeIds.contains(namespacedId.toUpper())) {
                    namespacedId = QString("%1__%2_%3").arg(prefix, origId).arg(idIdx++);
                }
                usedNodeIds.insert(namespacedId.toUpper());
                nodeObj["id"] = namespacedId;
                nodeObj["title"] = namespacedId;

                QString intTypeUpper = intNode->nodeType().toUpper();
                bool isRegNode = (intTypeUpper == "BOOLREGISTER" || intTypeUpper == "INTREGISTER" ||
                                  intTypeUpper == "FLOATREGISTER" || intTypeUpper == "COMPLEXREGISTER");
                bool isInnerModule = (qobject_cast<ModuleNode*>(intNode) != nullptr) ||
                                     (intTypeUpper == "MODULE");

                if (isInnerModule && !modAlias.isEmpty()) {
                    QString innerAlias = intNode->getProperty("alias").toString().trimmed();
                    QString nestedModAlias = !innerAlias.isEmpty()
                        ? QString("%1_%2").arg(modAlias, innerAlias)
                        : modAlias;
                    QJsonObject propsObj = nodeObj["properties"].toObject();
                    propsObj["alias"] = nestedModAlias;
                    nodeObj["properties"] = propsObj;
                }

                QString origAlias = intNode->getProperty("alias").toString().trimmed();
                if (isRegNode && origAlias.isEmpty()) {
                    origAlias = intNode->title().trimmed();
                    if (origAlias.isEmpty()) origAlias = origId.trimmed();
                }

                QString synthAlias;
                if (!origAlias.isEmpty() && !isInnerModule) {
                    if (!modAlias.isEmpty()) {
                        QString candidate = QString("%1_%2").arg(modAlias, origAlias);
                        bool keepShort = (origAlias.length() <= 7);
                        if (keepShort && candidate.length() > 7) {
                            int maxMod = qMax(1, 6 - static_cast<int>(origAlias.length()));
                            if (origAlias.length() < 6) {
                                QString shortCand = QString("%1_%2").arg(modAlias.left(maxMod), origAlias);
                                if (!usedAliases.contains(shortCand.toUpper()) && !usedNodeIds.contains(shortCand.toUpper())) {
                                    candidate = shortCand;
                                } else {
                                    candidate = candidate.left(7);
                                }
                            } else {
                                candidate = candidate.left(7);
                            }
                        }

                        if (!usedAliases.contains(candidate.toUpper()) && !usedNodeIds.contains(candidate.toUpper())) {
                            synthAlias = candidate;
                        } else {
                            bool keepShortCand = keepShort || (candidate.length() <= 7);
                            for (int sfx = 1; ; ++sfx) {
                                QString suffixStr = QString("_%1").arg(sfx);
                                QString sfxCand;
                                if (keepShortCand) {
                                    int maxBase = qMax(1, 7 - static_cast<int>(suffixStr.length()));
                                    sfxCand = candidate.left(maxBase) + suffixStr;
                                } else {
                                    sfxCand = candidate + suffixStr;
                                }
                                if (!usedAliases.contains(sfxCand.toUpper()) && !usedNodeIds.contains(sfxCand.toUpper())) {
                                    synthAlias = sfxCand;
                                    break;
                                }
                            }
                        }
                    } else {
                        if (!usedAliases.contains(origAlias.toUpper())) {
                            synthAlias = origAlias;
                        } else {
                            bool keepShort = (origAlias.length() <= 7);
                            for (int sfx = 1; ; ++sfx) {
                                QString suffixStr = QString("_%1").arg(sfx);
                                QString candidate;
                                if (keepShort) {
                                    int maxBase = qMax(1, 7 - static_cast<int>(suffixStr.length()));
                                    candidate = origAlias.left(maxBase) + suffixStr;
                                } else {
                                    candidate = origAlias + suffixStr;
                                }
                                if (!usedAliases.contains(candidate.toUpper()) && !usedNodeIds.contains(candidate.toUpper())) {
                                    synthAlias = candidate;
                                    break;
                                }
                            }
                        }
                    }
                    usedAliases.insert(synthAlias.toUpper());
                    QJsonObject propsObj = nodeObj["properties"].toObject();
                    propsObj["alias"] = synthAlias;
                    nodeObj["properties"] = propsObj;
                    nodeObj["title"] = synthAlias;
                }

                NodeBase* clonedNode = ser.deserializeNode(nodeObj);
                if (!clonedNode) {
                    errorMessage = QString("Failed to instantiate internal node '%1' in module '%2'.").arg(origId, def->moduleName());
                    activeModuleIds.remove(def->moduleId());
                    return false;
                }
                if (!synthAlias.isEmpty()) {
                    clonedNode->setProperty("alias", synthAlias);
                    clonedNode->setTitle(synthAlias);
                }
                if (isInnerModule && !modAlias.isEmpty()) {
                    QString innerAlias = intNode->getProperty("alias").toString().trimmed();
                    QString nestedModAlias = !innerAlias.isEmpty()
                        ? QString("%1_%2").arg(modAlias, innerAlias)
                        : modAlias;
                    clonedNode->setProperty("alias", nestedModAlias);
                    if (auto* modCloned = qobject_cast<ModuleNode*>(clonedNode)) {
                        modCloned->setAlias(nestedModAlias);
                    }
                }
                clonedNode->setPropertyVariableBindings(intNode->propertyVariableBindings());
                allocatedObjects.append(clonedNode);
                internalToCloned[intNode] = clonedNode;
                clonedNonPortNodes.append(clonedNode);
            }

            // Apply module parameters and instance overrides to cloned nodes
            QVariantMap effectiveParams;
            for (VariableDefinition* p : def->parameters()) {
                if (p) effectiveParams[p->name()] = p->defaultValue();
            }
            const QVariantMap& overrides = modNode->instanceOverrides();
            for (auto it = overrides.begin(); it != overrides.end(); ++it) {
                effectiveParams[it.key()] = it.value();
            }
            // Check if modNode has variables assigned to module parameters
            const auto nodeBindings = modNode->propertyVariableBindings();
            for (auto it = nodeBindings.begin(); it != nodeBindings.end(); ++it) {
                QString paramName = it.key();
                QString varName = it.value();
                QVariant resolved;
                if (VariableManager::instance()) {
                    VariableDefinition* vd = VariableManager::instance()->getVariableByName(varName);
                    if (vd) {
                        resolved = vd->currentValue().isValid() ? vd->currentValue() : vd->defaultValue();
                    } else {
                        resolved = VariableManager::instance()->resolveVariableValue(varName);
                    }
                }
                if (resolved.isValid()) {
                    effectiveParams[paramName] = resolved;
                }
            }

            // Combine effective parameters and instance-evaluated variables
            QMap<QString, QVariant> instanceResolvedVars;
            for (auto it = effectiveParams.begin(); it != effectiveParams.end(); ++it) {
                instanceResolvedVars[it.key()] = it.value();
            }

            if (VariableManager::instance()) {
                auto evalResults = VariableManager::instance()->evaluateModuleInstanceVariables(
                    def->moduleId(), effectiveParams);
                for (auto it = evalResults.begin(); it != evalResults.end(); ++it) {
                    if (it.value().isValid) {
                        instanceResolvedVars[it.key()] = it.value().numericValue;
                    }
                }
            }

            if (!instanceResolvedVars.isEmpty()) {
                for (auto it = internalToCloned.begin(); it != internalToCloned.end(); ++it) {
                    NodeBase* intNode = it.key();
                    NodeBase* clonedNode = it.value();
                    if (!intNode || !clonedNode) continue;

                    // Check bound property variables from template internal node
                    const auto bindings = intNode->propertyVariableBindings();
                    for (auto bIt = bindings.begin(); bIt != bindings.end(); ++bIt) {
                        const QString& propName = bIt.key();
                        const QString& varName = bIt.value();
                        if (instanceResolvedVars.contains(varName)) {
                            clonedNode->clearPropertyVariable(propName);
                            clonedNode->setProperty(propName, instanceResolvedVars.value(varName));
                            clonedNode->syncConfiguration();
                        }
                    }
                    // Also check direct properties that match parameter or variable names
                    for (auto pIt = instanceResolvedVars.begin(); pIt != instanceResolvedVars.end(); ++pIt) {
                        if (clonedNode->properties().contains(pIt.key())) {
                            clonedNode->setProperty(pIt.key(), pIt.value());
                            clonedNode->syncConfiguration();
                        }
                    }

                    if (clonedNode->nodeType() == "CODE_BLOCK") {
                        QVariantMap cbVars;
                        if (VariableManager::instance()) {
                            for (VariableDefinition* vd : VariableManager::instance()->getVariablesForScope(VariableScope::Project)) {
                                if (vd && !vd->name().isEmpty()) {
                                    cbVars[vd->name()] = VariableManager::instance()->resolveVariableValue(vd->name());
                                }
                            }
                        }
                        for (auto pIt = instanceResolvedVars.begin(); pIt != instanceResolvedVars.end(); ++pIt) {
                            cbVars[pIt.key()] = pIt.value();
                        }
                        clonedNode->setProperty("_scoped_variables", cbVars);
                    }
                }
            }

            QList<NodeConnection*> clonedInternalConns;

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (!startNode || !endNode) continue;

                if (internalToCloned.contains(startNode) && internalToCloned.contains(endNode)) {
                    NodeBase* cStart = internalToCloned[startNode];
                    NodeBase* cEnd = internalToCloned[endNode];
                    NodePin* pStart = cStart->getPinByName(intConn->startPin()->name(), PinType::Output);
                    NodePin* pEnd = cEnd->getPinByName(intConn->endPin()->name(), PinType::Input);
                    if (pStart && pEnd) {
                        NodeConnection* cConn = new NodeConnection(pStart, pEnd);
                        allocatedObjects.append(cConn);
                        clonedInternalConns.append(cConn);
                    }
                }
            }

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                if (!startNode) continue;
                bool isPortIn = (qobject_cast<PortInputNode*>(startNode) != nullptr) ||
                                (startNode->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0);
                if (!isPortIn) continue;

                QString portName = startNode->getProperty("port_name").toString().trimmed();
                if (portName.isEmpty()) portName = startNode->title().trimmed();

                NodePin* modInputPin = modNode->getPinByName(portName, PinType::Input);
                if (!modInputPin) {
                    for (NodePin* ip : modNode->inputPins()) {
                        if (ip && ip->name().compare(portName, Qt::CaseInsensitive) == 0) {
                            modInputPin = ip;
                            break;
                        }
                    }
                }

                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (modInputPin && endNode && internalToCloned.contains(endNode)) {
                    NodeBase* cEnd = internalToCloned[endNode];
                    NodePin* cEndPin = cEnd->getPinByName(intConn->endPin()->name(), PinType::Input);
                    if (cEndPin) {
                        for (NodeConnection* extConn : stepConnections) {
                            if (extConn && extConn->endPin() == modInputPin && extConn->startPin()) {
                                NodeConnection* bridged = new NodeConnection(extConn->startPin(), cEndPin);
                                allocatedObjects.append(bridged);
                                clonedInternalConns.append(bridged);
                            }
                        }
                    }
                }
            }

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (!endNode) continue;
                bool isPortOut = (qobject_cast<PortOutputNode*>(endNode) != nullptr) ||
                                 (endNode->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0);
                if (!isPortOut) continue;

                QString portName = endNode->getProperty("port_name").toString().trimmed();
                if (portName.isEmpty()) portName = endNode->title().trimmed();

                NodePin* modOutputPin = modNode->getPinByName(portName, PinType::Output);
                if (!modOutputPin) {
                    for (NodePin* op : modNode->outputPins()) {
                        if (op && op->name().compare(portName, Qt::CaseInsensitive) == 0) {
                            modOutputPin = op;
                            break;
                        }
                    }
                }

                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                if (modOutputPin && startNode && internalToCloned.contains(startNode)) {
                    NodeBase* cStart = internalToCloned[startNode];
                    NodePin* cStartPin = cStart->getPinByName(intConn->startPin()->name(), PinType::Output);
                    if (cStartPin) {
                        for (NodeConnection* extConn : stepConnections) {
                            if (extConn && extConn->startPin() == modOutputPin && extConn->endPin()) {
                                NodeConnection* bridged = new NodeConnection(cStartPin, extConn->endPin());
                                allocatedObjects.append(bridged);
                                clonedInternalConns.append(bridged);
                            }
                        }
                    }
                }
            }

            stepNodes.removeAll(modNode);
            QList<NodeConnection*> remainingConns;
            for (NodeConnection* conn : stepConnections) {
                if (!conn || !conn->startPin() || !conn->endPin()) continue;
                NodeBase* s = dynamic_cast<NodeBase*>(conn->startPin()->parentItem());
                NodeBase* e = dynamic_cast<NodeBase*>(conn->endPin()->parentItem());
                if (s == modNode || e == modNode) continue;
                remainingConns.append(conn);
            }
            stepConnections = remainingConns;

            stepNodes.append(clonedNonPortNodes);
            stepConnections.append(clonedInternalConns);

            activeModuleIds.remove(def->moduleId());
            break;
        }

        return expandRecursive(stepNodes, stepConnections, activeModuleIds, depth + 1, flatNodes, flatConnections);
    };

    QSet<QString> activeModuleIds;
    bool success = expandRecursive(nodes, connections, activeModuleIds, 0, outNodes, outConnections);
    qDeleteAll(tempGraphs);
    return success;
}

CompileResult CircuitCompiler::compile(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board, int optLevel, const QMap<QString, QString>& aliases, const QMap<QString, QVariant>& variables, int scanRateHz, int safetyMarginPct, const EventRecorderConfig& eventRecCfg, const SerConfig& serCfg, const ProjectModel* project, const Options* customOptions)
{
    QString scopeAliasErr;
    if (!validateScopeAliases(nodes, "Project", aliases, scopeAliasErr)) {
        CompileResult res;
        res.success = false;
        res.errorMessage = scopeAliasErr;
        return res;
    }

    QList<NodeBase*> effectiveNodes = nodes;
    QList<NodeConnection*> effectiveConnections = connections;
    QList<QGraphicsItem*> allocatedObjects;

    bool hasModules = false;
    for (NodeBase* n : nodes) {
        if (n && (qobject_cast<ModuleNode*>(n) || n->nodeType().compare("Module", Qt::CaseInsensitive) == 0)) {
            hasModules = true;
            break;
        }
    }

    auto cleanupAllocated = [&allocatedObjects]() {
        QList<NodeConnection*> connsToDelete;
        QList<QGraphicsItem*> otherToDelete;
        for (auto* item : allocatedObjects) {
            if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
                connsToDelete.append(conn);
            } else if (item) {
                otherToDelete.append(item);
            }
        }
        for (auto* c : connsToDelete) delete c;
        for (auto* n : otherToDelete) delete n;
        allocatedObjects.clear();
    };

    if (hasModules) {
        QString elabError;
        if (!elaborateModules(nodes, connections, project, effectiveNodes, effectiveConnections, allocatedObjects, elabError, aliases)) {
            CompileResult res;
            res.success = false;
            res.errorMessage = elabError.startsWith("Duplicate Alias Error") ? elabError : QString("Module elaboration failed: %1").arg(elabError);
            cleanupAllocated();
            return res;
        }
    }

    QString circuitJson = graphToJson(effectiveNodes, effectiveConnections, board, "LogicElements_Project", aliases, variables, scanRateHz, safetyMarginPct, eventRecCfg, serCfg);

    QJsonObject boardJsonObj = board.toJson();
    QJsonArray customNodesArr = boardJsonObj.value("custom_nodes").toArray();
    QSet<QString> existingCustomTypes;
    for (const auto& cnVal : customNodesArr) {
        existingCustomTypes.insert(cnVal.toObject().value("type_id").toString());
    }
    for (NodeBase* node : effectiveNodes) {
        if (!node) continue;
        const CustomNodeDefinition* customDef = nullptr;
        CustomNodeDefinition localDef;
        if (auto* cnode = qobject_cast<CustomNode*>(node)) {
            localDef = cnode->definition();
            customDef = &localDef;
        } else if (board.hasCustomNode(node->nodeType())) {
            customDef = board.findCustomNode(node->nodeType());
        } else if (NodeFactory::instance()->isCustomNodeType(node->nodeType())) {
            localDef = NodeFactory::instance()->getCustomNodeDefinition(node->nodeType());
            customDef = &localDef;
        }
        if (customDef && !existingCustomTypes.contains(customDef->typeId)) {
            customNodesArr.append(customDef->toJson());
            existingCustomTypes.insert(customDef->typeId);
        }
    }
    if (!customNodesArr.isEmpty()) {
        boardJsonObj["custom_nodes"] = customNodesArr;
    }
    QString boardJson = QString::fromUtf8(QJsonDocument(boardJsonObj).toJson(QJsonDocument::Compact));

    Options localOpts;
    const Options* optsToUse = customOptions;
    if (!optsToUse && project) {
        localOpts.optLevel = optLevel;
        localOpts.emitChunkedContainer = project->emitChunkedContainer();
        localOpts.simplifyBoolean = project->simplifyBoolean();
        localOpts.fuseInstructions = project->fuseInstructions();
        localOpts.enableMultiRate = project->enableMultiRate();
        localOpts.rateMedDiv = project->rateMedDiv();
        localOpts.rateSlowDiv = project->rateSlowDiv();
        localOpts.signBinary = project->signBinary();
        localOpts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();
        optsToUse = &localOpts;
    }

    CompileResult result = compileJson(circuitJson, boardJson, optLevel, optsToUse);
    cleanupAllocated();
    return result;
}

CompileResult CircuitCompiler::compileJson(const QString& circuitJson, const QString& boardProfileJson, int optLevel, const Options* customOptions)
{
    CompileResult result;
    le_compile_result_t res;
    QByteArray cBytes = circuitJson.toUtf8();
    QByteArray bBytes = boardProfileJson.toUtf8();

    le_compiler_options_t options = le_compiler_options_init(static_cast<le_opt_level_t>(optLevel));
    if (customOptions) {
        options.emit_chunked_container = customOptions->emitChunkedContainer ? 1 : 0;
        options.simplify_boolean = customOptions->simplifyBoolean ? 1 : 0;
        options.fuse_instructions = customOptions->fuseInstructions ? 1 : 0;
        options.enable_multi_rate = customOptions->enableMultiRate ? 1 : 0;
        options.rate_med_div = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        options.rate_slow_div = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

    int rc = le_compile_json_ex(
        cBytes.constData(),
        bBytes.isEmpty() ? nullptr : bBytes.constData(),
        &options,
        &res
    );

    result.success = (rc == 0 && res.success == 1);
    if (res.error_message) {
        result.errorMessage = QString::fromUtf8(res.error_message);
    }
    if (res.warnings) {
        result.warnings = QString::fromUtf8(res.warnings).split('\n', Qt::SkipEmptyParts);
    }
    if (res.binary_data && res.binary_size > 0) {
        result.binaryData = QByteArray(reinterpret_cast<const char*>(res.binary_data), static_cast<int>(res.binary_size));
    }
    if (res.c_header_code) {
        result.cHeaderCode = QString::fromUtf8(res.c_header_code);
    }
    if (res.disassembly_text) {
        result.disassemblyText = QString::fromUtf8(res.disassembly_text);
    }
    if (res.json_circuit) {
        result.jsonCircuit = QString::fromUtf8(res.json_circuit);
    }

    if (result.binaryData.size() >= 4) {
        uint32_t magic = 0;
        memcpy(&magic, result.binaryData.constData(), 4);
        result.isChunkedContainer = (magic == 0x4C454232); // ASCII "LEB2"
    }

    if (customOptions && customOptions->signBinary && !customOptions->ed25519SecretKeyHex.trimmed().isEmpty() && result.binaryData.size() > 0) {
        QByteArray sk = QByteArray::fromHex(customOptions->ed25519SecretKeyHex.trimmed().toLatin1());
        if (sk.size() == 64) {
            QByteArray signedBuf;
            signedBuf.resize(result.binaryData.size() + 512);
            size_t outSize = 0;
            int sRc = le_compiler_sign_container(
                reinterpret_cast<const uint8_t*>(result.binaryData.constData()),
                static_cast<size_t>(result.binaryData.size()),
                reinterpret_cast<const uint8_t*>(sk.constData()),
                reinterpret_cast<uint8_t*>(signedBuf.data()),
                static_cast<size_t>(signedBuf.size()),
                &outSize
            );
            if (sRc == 0 && outSize > 0) {
                signedBuf.resize(static_cast<int>(outSize));
                result.binaryData = signedBuf;
                result.isSigned = true;
                if (sk.size() >= 32) {
                    result.signatureHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk.constData() + 32), 32).toHex());
                }
                result.disassemblyText = disassemble(result.binaryData, res.user_bool_count, res.user_float_count, res.user_int_count, boardProfileJson);
            }
        }
    }

    if (customOptions && customOptions->enableMultiRate) {
        result.multiRateEnabled = true;
        result.rateMedDiv = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        result.rateSlowDiv = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

    result.instructionCount = res.instruction_count;
    result.dinCount = res.din_count;
    result.doutCount = res.dout_count;
    result.ainCount = res.ain_count;
    result.aoutCount = res.aout_count;
    result.boolRegCount = res.bool_reg_count;
    result.floatCount = res.float_count;
    result.complexCount = res.complex_count;
    result.intCount = res.int_count;
    result.timerCount = res.timer_count;
    result.counterCount = res.counter_count;
    result.aliasCount = res.alias_count;
    result.crc32 = res.crc32;
    result.userBoolCount = res.user_bool_count;
    result.tempBoolCount = res.temp_bool_count;
    result.userFloatCount = res.user_float_count;
    result.tempFloatCount = res.temp_float_count;
    result.userComplexCount = res.user_complex_count;
    result.tempComplexCount = res.temp_complex_count;
    result.userIntCount = res.user_int_count;
    result.tempIntCount = res.temp_int_count;
    result.eliminatedInstructions = res.eliminated_instructions;
    result.eliminatedRegisters = res.eliminated_registers;

    result.abstractCycles = res.abstract_cycles;
    result.estimatedExecUs = res.estimated_exec_us;
    QJsonDocument cDoc = QJsonDocument::fromJson(cBytes);
    if (!cDoc.isNull() && cDoc.isObject()) {
        result.scanRateHz = cDoc.object().value("scan_rate_hz").toInt(0);
        result.safetyMarginPct = cDoc.object().value("safety_margin_pct").toInt(150);
    }

    result.registerArenaBytes = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(result.dinCount),
        static_cast<quint16>(result.doutCount),
        static_cast<quint16>(result.boolRegCount),
        static_cast<quint16>(result.floatCount),
        static_cast<quint16>(result.intCount),
        static_cast<quint16>(result.complexCount),
        static_cast<quint16>(result.ainCount),
        static_cast<quint16>(result.aoutCount)
    );
    if (result.binaryData.size() >= static_cast<int>(sizeof(LogicElements::BinaryHeader))) {
        const auto* hdr = reinterpret_cast<const LogicElements::BinaryHeader*>(result.binaryData.constData());
        result.stateImageBytes = hdr->state_img_len;
    }
    result.totalRamWorkspaceBytes = result.registerArenaBytes + result.stateImageBytes;

    le_compile_result_free(&res);
    return result;
}

QString CircuitCompiler::disassemble(const QByteArray& lebinData, int userBoolCount, int userFloatCount, int userIntCount, const QString& boardProfileJson)
{
    char* disText = nullptr;
    char* errText = nullptr;
    QByteArray boardBytes = boardProfileJson.toUtf8();
    int rc = le_disassemble_bin(
        reinterpret_cast<const uint8_t*>(lebinData.constData()),
        static_cast<size_t>(lebinData.size()),
        userBoolCount,
        userFloatCount,
        userIntCount,
        boardBytes.isEmpty() ? nullptr : boardBytes.constData(),
        &disText,
        &errText
    );

    if (rc != 0 || !disText) {
        QString err = errText ? QString::fromUtf8(errText) : QString("Disassembly failed");
        if (errText) le_compiler_free_buffer(errText);
        return err;
    }

    QString result = QString::fromUtf8(disText);
    le_compiler_free_buffer(disText);
    return result;
}
