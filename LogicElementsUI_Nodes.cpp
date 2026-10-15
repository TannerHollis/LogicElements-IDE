#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/nodes/NodeFactory.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/elements/LogicNodes.h"
#include "src/elements/PortNodes.h"
#include "src/elements/CodeBlockNode.h"
#include "src/elements/CustomNode.h"
#include "src/nodes/CustomNodeDefinition.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/modules/ModuleManager.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/boards/BoardProfile.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QStatusBar>
#include <QtCore/QDir>

void LogicElementsUI::createNodeAtPosition(const QString& nodeType, const QPointF& position)
{
    if (!m_currentScene) return;
    if (m_currentOverlayMode != OverlayMode::Normal) return;

    if (NodeFactory::isPortNodeType(nodeType) && !m_currentScene->isInModuleEditMode()) {
        statusBar()->showMessage("Port Input and Port Output elements can only be used inside a module.", 3000);
        return;
    }

    recordUndoPreState();
    syncProjectModelFromScenes();

    if (nodeType.startsWith("Module:", Qt::CaseInsensitive)) {
        QString modId = nodeType.mid(7);
        ModuleDefinition* def = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
        if (def) {
            createModuleInstance(def, position);
            commitUndoPostState(QString("Add %1").arg(nodeType));
            return;
        }
    } else if (nodeType.startsWith("MyModule:", Qt::CaseInsensitive)) {
        QString modId = nodeType.mid(9);
        ModuleDefinition* globalDef = ModuleManager::instance()->getModule(modId);
        if (globalDef && m_projectModel) {
            ModuleDefinition* projDef = m_projectModel->getModule(modId);
            if (!projDef) {
                projDef = m_projectModel->getModuleByName(globalDef->moduleName());
            }
            if (!projDef) {
                projDef = globalDef->clone(globalDef->moduleName());
                m_projectModel->addModule(projDef);
                if (m_nodePalettePanel) m_nodePalettePanel->populateNodeTree();
                if (m_projectTreePanel) m_projectTreePanel->refreshTree();
            }
            createModuleInstance(projDef, position);
            commitUndoPostState(QString("Add %1").arg(nodeType));
            return;
        }
    }

    NodeBase* node = NodeFactory::instance()->createNode(nodeType);
    if (node) {
        node->setPos(position);

        BoardProfile currentProf = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();

        auto getEffectiveAlias = [&](const QString& addr) -> QString {
            if (m_projectModel) {
                QString norm = BoardProfile::normalizeAddressKey(addr);
                if (m_projectModel->pinAliases().contains(norm) && !m_projectModel->pinAliases().value(norm).isEmpty()) {
                    return m_projectModel->pinAliases().value(norm);
                }
                if (m_projectModel->pinAliases().contains(addr) && !m_projectModel->pinAliases().value(addr).isEmpty()) {
                    return m_projectModel->pinAliases().value(addr);
                }
            }
            PinInfo p = currentProf.getPinInfo(addr);
            return p.alias;
        };

        // Auto-assign next unused channel and configure alias/title for I/O nodes
        if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherDin = qobject_cast<DigitalInputNode*>(n)) {
                            QString a = otherDin->address();
                            if (a.startsWith("%I", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int ch = a.mid(2).toInt(&ok);
                                if (ok) usedChannels.insert(ch);
                            }
                        }
                    }
                }
            }
            int maxDin = currentProf.limits().digitalInputs > 0 ? currentProf.limits().digitalInputs : 32;
            int chosenCh = 0;
            for (int i = 0; i < maxDin; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("%I%1").arg(chosenCh);
            PinInfo p = currentProf.getPinInfo(addr);
            din->setAlias(getEffectiveAlias(addr));
            din->setProperty("debounceMs", p.debounceMs);
            din->setProperty("mode", p.mode);
            din->setAddress(addr);
        } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherDout = qobject_cast<DigitalOutputNode*>(n)) {
                            QString a = otherDout->address();
                            if (a.startsWith("%Q", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int ch = a.mid(2).toInt(&ok);
                                if (ok) usedChannels.insert(ch);
                            }
                        }
                    }
                }
            }
            int maxDout = currentProf.limits().digitalOutputs > 0 ? currentProf.limits().digitalOutputs : 32;
            int chosenCh = 0;
            for (int i = 0; i < maxDout; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("%Q%1").arg(chosenCh);
            PinInfo p = currentProf.getPinInfo(addr);
            dout->setAlias(getEffectiveAlias(addr));
            dout->setProperty("outputType", p.mode);
            dout->setAddress(addr);
        } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherAin = qobject_cast<AnalogInputNode*>(n)) {
                            usedChannels.insert(otherAin->channel());
                        }
                    }
                }
            }
            int maxAin = currentProf.limits().analogInputs > 0 ? currentProf.limits().analogInputs : 16;
            int chosenCh = 0;
            for (int i = 0; i < maxAin; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("AIN%1").arg(chosenCh);
            ain->setAlias(getEffectiveAlias(addr));
            ain->setChannel(chosenCh);
        } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
            QSet<int> usedChannels;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherAout = qobject_cast<AnalogOutputNode*>(n)) {
                            usedChannels.insert(otherAout->channel());
                        }
                    }
                }
            }
            int maxAout = currentProf.limits().analogOutputs > 0 ? currentProf.limits().analogOutputs : 16;
            int chosenCh = 0;
            for (int i = 0; i < maxAout; ++i) {
                if (!usedChannels.contains(i)) {
                    chosenCh = i;
                    break;
                }
            }
            QString addr = QString("AOUT%1").arg(chosenCh);
            aout->setAlias(getEffectiveAlias(addr));
            aout->setChannel(chosenCh);
        } else if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherBreg = qobject_cast<BoolRegisterNode*>(n)) {
                            QString a = otherBreg->address();
                            if (a.startsWith("%M", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherBreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherBreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int maxM = currentProf.limits().boolRegs > 0 ? currentProf.limits().boolRegs : 256;
            int chosenIdx = 0;
            for (int i = 0; i < maxM; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("B_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            breg->setAddress(QString("%%M%1").arg(chosenIdx));
            breg->setAlias(QString("B_REG%1").arg(aliasNum));
        } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherIreg = qobject_cast<IntRegisterNode*>(n)) {
                            bool ok = false;
                            int idx = otherIreg->address().toInt(&ok);
                            if (ok) usedIndices.insert(idx);
                            if (!otherIreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherIreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int chosenIdx = 0;
            for (int i = 0; i < 256; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("I_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            ireg->setAddress(QString::number(chosenIdx));
            ireg->setAlias(QString("I_REG%1").arg(aliasNum));
        } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherFreg = qobject_cast<FloatRegisterNode*>(n)) {
                            QString a = otherFreg->address();
                            if (a.startsWith("%R", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            } else {
                                bool ok = false;
                                int idx = a.toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherFreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherFreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int maxF = currentProf.limits().floats > 0 ? currentProf.limits().floats : 64;
            int chosenIdx = 0;
            for (int i = 0; i < maxF; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("F_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            freg->setAddress(QString("%%R%1").arg(chosenIdx));
            freg->setAlias(QString("F_REG%1").arg(aliasNum));
        } else if (auto* creg = qobject_cast<ComplexRegisterNode*>(node)) {
            QSet<int> usedIndices;
            QSet<QString> existingAliases;
            if (m_projectModel) {
                for (NodeGraph* g : m_projectModel->graphs()) {
                    if (!g) continue;
                    for (NodeBase* n : g->nodes()) {
                        if (auto* otherCreg = qobject_cast<ComplexRegisterNode*>(n)) {
                            QString a = otherCreg->address();
                            if (a.startsWith("%C", Qt::CaseInsensitive)) {
                                bool ok = false;
                                int idx = a.mid(2).toInt(&ok);
                                if (ok) usedIndices.insert(idx);
                            }
                            if (!otherCreg->alias().trimmed().isEmpty()) {
                                existingAliases.insert(otherCreg->alias().trimmed().toUpper());
                            }
                        }
                    }
                }
            }
            int chosenIdx = 0;
            for (int i = 0; i < 64; ++i) {
                if (!usedIndices.contains(i)) {
                    chosenIdx = i;
                    break;
                }
            }
            int aliasNum = 1;
            while (existingAliases.contains(QString("C_REG%1").arg(aliasNum))) {
                aliasNum++;
            }
            creg->setAddress(QString("%%C%1").arg(chosenIdx));
            creg->setAlias(QString("C_REG%1").arg(aliasNum));
        }

        m_currentScene->addNode(node);

        // Keep NodeGraph model synchronized
        if (m_projectModel->currentGraph()) {
            m_projectModel->currentGraph()->addNode(node);
        }

        if (m_currentScene->isInModuleEditMode()) {
            if (auto* mDef = m_currentScene->getEditingModule()) {
                if (auto* pinIn = qobject_cast<PortInputNode*>(node)) {
                    connect(pinIn, &PortInputNode::portChanged, this, [mDef]() {
                        if (mDef->graph()) mDef->syncFromGraph(mDef->graph());
                    });
                } else if (auto* pinOut = qobject_cast<PortOutputNode*>(node)) {
                    connect(pinOut, &PortOutputNode::portChanged, this, [mDef]() {
                        if (mDef->graph()) mDef->syncFromGraph(mDef->graph());
                    });
                }
                if (mDef->graph()) {
                    mDef->syncFromGraph(mDef->graph());
                }
            }
        }

        m_consolePanel->logInfo(QString("Placed element: %1 (%2)").arg(nodeType, node->title()));
        syncCircuitUsage();
        commitUndoPostState(QString("Add %1").arg(nodeType));
    }
}

void LogicElementsUI::syncCustomNodesFromProfile(const BoardProfile& profile)
{
    NodeFactory* factory = NodeFactory::instance();
    if (!factory) return;

    for (const auto& cdef : factory->getRegisteredCustomNodes()) {
        factory->unregisterCustomNode(cdef.typeId);
    }

    for (const auto& def : profile.customNodes()) {
        factory->registerCustomNode(def);
    }

    if (m_nodePalettePanel) {
        m_nodePalettePanel->populateNodeTree();
    }
}

void LogicElementsUI::synchronizeAllNodeAliases(const BoardProfile& prof)
{
    if (!m_projectModel) return;

    const auto& projectOverrides = m_projectModel->pinAliases();

    auto getEffectiveAlias = [&](const QString& addr) -> QString {
        // Priority 1: Check project alias overrides (normalized and direct key)
        QString norm = BoardProfile::normalizeAddressKey(addr);
        if (projectOverrides.contains(norm) && !projectOverrides.value(norm).isEmpty()) {
            return projectOverrides.value(norm);
        }
        if (projectOverrides.contains(addr) && !projectOverrides.value(addr).isEmpty()) {
            return projectOverrides.value(addr);
        }
        // Priority 2: Board profile default alias
        PinInfo p = prof.getPinInfo(addr);
        return p.alias;
    };

    for (NodeGraph* graph : m_projectModel->graphs()) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            if (!node) continue;
            if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
                QString eff = getEffectiveAlias(din->address());
                din->setAlias(eff);
                din->setAddress(din->address());
                din->update();
            } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
                QString eff = getEffectiveAlias(dout->address());
                dout->setAlias(eff);
                dout->setAddress(dout->address());
                dout->update();
            } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
                QString addr = ain->address();
                if (addr.isEmpty()) addr = QString("AIN%1").arg(ain->channel());
                QString eff = getEffectiveAlias(addr);
                ain->setAlias(eff);
                ain->updateAppearance();
                ain->update();
            } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
                QString addr = aout->address();
                if (addr.isEmpty()) addr = QString("AOUT%1").arg(aout->channel());
                QString eff = getEffectiveAlias(addr);
                aout->setAlias(eff);
                aout->updateAppearance();
                aout->update();
            }
        }
    }

    for (auto* view : allGraphicsViews()) {
        if (view->scene()) view->scene()->update();
        if (view->viewport()) view->viewport()->update();
    }
}

void LogicElementsUI::importCustomNodes()
{
    QString initialDir = getLastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this, "Import Custom Node(s)", initialDir, "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    setLastOpenLocation(fileName);

    QString error;
    QList<CustomNodeDefinition> imported = CustomNodeDefinition::loadPackageFromFile(fileName, &error);
    if (imported.isEmpty()) {
        CustomNodeDefinition single = CustomNodeDefinition::loadFromFile(fileName, &error);
        if (!single.typeId.isEmpty()) {
            imported.append(single);
        }
    }

    if (imported.isEmpty()) {
        QMessageBox::critical(this, "Import Error", QString("Failed to load custom node(s):\n%1").arg(error.isEmpty() ? "No valid definitions found." : error));
        return;
    }

    BoardProfile prof = m_boardPanel->currentProfile();
    int addedCount = 0;
    for (const auto& def : imported) {
        prof.addCustomNode(def);
        addedCount++;
    }
    m_boardPanel->setProfile(prof);
    syncCustomNodesFromProfile(prof);

    m_consolePanel->logInfo(QString("Imported %1 custom node(s) into current board profile '%2'.").arg(addedCount).arg(prof.name()));
    QMessageBox::information(this, "Import Successful", QString("Successfully imported %1 custom node(s).").arg(addedCount));
}

void LogicElementsUI::exportCustomNodes()
{
    const BoardProfile& prof = m_boardPanel->currentProfile();
    const QList<CustomNodeDefinition>& nodes = prof.customNodes();
    if (nodes.isEmpty()) {
        QMessageBox::information(this, "Export Custom Nodes", "The current board profile has no custom nodes to export.");
        return;
    }

    QString defaultName = QString("%1_custom_nodes.json").arg(prof.targetArch().toLower());
    QString initialPath = QDir(getLastSaveLocation()).filePath(defaultName);
    QString fileName = QFileDialog::getSaveFileName(this, "Export Custom Nodes Package", initialPath, "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    setLastSaveLocation(fileName);

    QString error;
    if (CustomNodeDefinition::savePackageToFile(fileName, nodes, &error)) {
        m_consolePanel->logInfo(QString("Exported %1 custom node(s) to %2").arg(nodes.size()).arg(fileName));
        QMessageBox::information(this, "Export Successful", QString("Successfully exported %1 custom node(s) to:\n%2").arg(nodes.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Error", QString("Failed to export custom nodes:\n%1").arg(error));
    }
}

void LogicElementsUI::onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes)
{
    if (nodes.isEmpty()) return;

    BoardProfile prof = m_boardPanel->currentProfile();
    int added = 0;
    for (const auto& def : nodes) {
        prof.addCustomNode(def);
        added++;
    }
    m_boardPanel->setProfile(prof);
    syncCustomNodesFromProfile(prof);

    m_consolePanel->logInfo(QString("Hardware discovery: received %1 custom node(s) from target board.").arg(added));
}
