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

    // The first pin that the project doesn't use yet. After the last one of the board, this is a pin that the board doesn't have,
    // which the inspector and the compiler report. Taking one twice would go unnoticed.
    const auto freePin = [&](PinKind kind) {
        QSet<int> used;
        if (projectModel) {
            for (NodeGraph* graph : projectModel->graphs()) {
                if (!graph) continue;
                for (NodeBase* other : graph->nodes()) {
                    PinKind otherKind;
                    int index = 0;
                    if (other && BoardProfile::parsePinAddress(other->getProperty("address").toString(), &otherKind, &index) && otherKind == kind) {
                        used.insert(index);
                    }
                }
            }
        }
        int index = 0;
        while (used.contains(index)) ++index;
        return index;
    };

    if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
        const QString addr = BoardProfile::pinAddress(PinKind::DigitalInput, freePin(PinKind::DigitalInput));
        const PinInfo p = profile.getPinInfo(addr);
        din->setAlias(getEffectiveAlias(addr, profile, projectModel));
        din->setProperty("debounceMs", p.debounceMs);
        din->setProperty("mode", p.mode);
        din->setAddress(addr);
    } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
        const QString addr = BoardProfile::pinAddress(PinKind::DigitalOutput, freePin(PinKind::DigitalOutput));
        dout->setAlias(getEffectiveAlias(addr, profile, projectModel));
        dout->setProperty("outputType", profile.getPinInfo(addr).mode);
        dout->setAddress(addr);
    } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
        const int channel = freePin(PinKind::AnalogInput);
        ain->setAlias(getEffectiveAlias(BoardProfile::pinAddress(PinKind::AnalogInput, channel), profile, projectModel));
        ain->setChannel(channel);
    } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
        const int channel = freePin(PinKind::AnalogOutput);
        aout->setAlias(getEffectiveAlias(BoardProfile::pinAddress(PinKind::AnalogOutput, channel), profile, projectModel));
        aout->setChannel(channel);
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
