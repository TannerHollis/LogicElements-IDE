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
#include "../boards/BoardProfile.h"
#include <QtCore/QSet>
#include <QtCore/QMap>
#include <QtCore/QList>
#include <QtCore/QString>
#include <functional>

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
    QMap<QString, QString> seenInputs; // the address of an input, by its name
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

        // An input can be read at several places. They all have the name of the pin.
        QString input;
        if (typeUpper == "DIGITALINPUT" || typeUpper == "INPUT" || typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT") {
            input = BoardProfile::normalizeAddressKey(node->getProperty("address").toString()).toUpper();
        }
        const bool sameInput = !input.isEmpty() && seenInputs.value(upperAl) == input;
        if (!input.isEmpty()) seenInputs.insert(upperAl, input);

        if (seenNodeAliases.contains(upperAl) && !sameInput) {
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

                    if (clonedNode->nodeType() == "CODE_BLOCK" || clonedNode->nodeType() == "HDL_BLOCK") {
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
