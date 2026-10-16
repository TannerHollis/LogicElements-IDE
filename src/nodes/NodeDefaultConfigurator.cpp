#include "stdafx.h"
#include "NodeDefaultConfigurator.h"
#include "NodeBase.h"
#include "../boards/BoardProfile.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../elements/LogicNodes.h"
#include <QtCore/QSet>

QString NodeDefaultConfigurator::getEffectiveAlias(const QString& addr,
                                                   const BoardProfile& profile,
                                                   const ProjectModel* projectModel)
{
    if (projectModel) {
        QString norm = BoardProfile::normalizeAddressKey(addr);
        if (projectModel->pinAliases().contains(norm) && !projectModel->pinAliases().value(norm).isEmpty()) {
            return projectModel->pinAliases().value(norm);
        }
        if (projectModel->pinAliases().contains(addr) && !projectModel->pinAliases().value(addr).isEmpty()) {
            return projectModel->pinAliases().value(addr);
        }
    }
    PinInfo p = profile.getPinInfo(addr);
    return p.alias;
}

void NodeDefaultConfigurator::configureNode(NodeBase* node,
                                            const BoardProfile& profile,
                                            const ProjectModel* projectModel)
{
    if (!node) return;

    if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
        QSet<int> usedChannels;
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
        int maxDin = profile.limits().digitalInputs > 0 ? profile.limits().digitalInputs : 32;
        int chosenCh = 0;
        for (int i = 0; i < maxDin; ++i) {
            if (!usedChannels.contains(i)) {
                chosenCh = i;
                break;
            }
        }
        QString addr = QString("%I%1").arg(chosenCh);
        PinInfo p = profile.getPinInfo(addr);
        din->setAlias(getEffectiveAlias(addr, profile, projectModel));
        din->setProperty("debounceMs", p.debounceMs);
        din->setProperty("mode", p.mode);
        din->setAddress(addr);
    } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
        QSet<int> usedChannels;
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
        int maxDout = profile.limits().digitalOutputs > 0 ? profile.limits().digitalOutputs : 32;
        int chosenCh = 0;
        for (int i = 0; i < maxDout; ++i) {
            if (!usedChannels.contains(i)) {
                chosenCh = i;
                break;
            }
        }
        QString addr = QString("%Q%1").arg(chosenCh);
        PinInfo p = profile.getPinInfo(addr);
        dout->setAlias(getEffectiveAlias(addr, profile, projectModel));
        dout->setProperty("outputType", p.mode);
        dout->setAddress(addr);
    } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
        QSet<int> usedChannels;
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
                if (!g) continue;
                for (NodeBase* n : g->nodes()) {
                    if (auto* otherAin = qobject_cast<AnalogInputNode*>(n)) {
                        usedChannels.insert(otherAin->channel());
                    }
                }
            }
        }
        int maxAin = profile.limits().analogInputs > 0 ? profile.limits().analogInputs : 16;
        int chosenCh = 0;
        for (int i = 0; i < maxAin; ++i) {
            if (!usedChannels.contains(i)) {
                chosenCh = i;
                break;
            }
        }
        QString addr = QString("AIN%1").arg(chosenCh);
        ain->setAlias(getEffectiveAlias(addr, profile, projectModel));
        ain->setChannel(chosenCh);
    } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
        QSet<int> usedChannels;
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
                if (!g) continue;
                for (NodeBase* n : g->nodes()) {
                    if (auto* otherAout = qobject_cast<AnalogOutputNode*>(n)) {
                        usedChannels.insert(otherAout->channel());
                    }
                }
            }
        }
        int maxAout = profile.limits().analogOutputs > 0 ? profile.limits().analogOutputs : 16;
        int chosenCh = 0;
        for (int i = 0; i < maxAout; ++i) {
            if (!usedChannels.contains(i)) {
                chosenCh = i;
                break;
            }
        }
        QString addr = QString("AOUT%1").arg(chosenCh);
        aout->setAlias(getEffectiveAlias(addr, profile, projectModel));
        aout->setChannel(chosenCh);
    } else if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
        QSet<int> usedIndices;
        QSet<QString> existingAliases;
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
        int maxM = profile.limits().boolRegs > 0 ? profile.limits().boolRegs : 256;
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
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
        int maxF = profile.limits().floats > 0 ? profile.limits().floats : 64;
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
        if (projectModel) {
            for (NodeGraph* g : projectModel->graphs()) {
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
}
