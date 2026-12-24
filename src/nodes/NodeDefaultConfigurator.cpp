#include "stdafx.h"
#include "NodeDefaultConfigurator.h"
#include "NodeBase.h"
#include "../boards/BoardProfile.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../elements/ElementSpec.h"
#include "../elements/BoardPinNodes.h"
#include <QtCore/QSet>
#include <functional>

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

void NodeDefaultConfigurator::nameBoardPins(const ProjectModel* project, const BoardProfile& board)
{
    for (const NodeGraph* graph : project->allGraphs()) {
        for (NodeBase* node : graph->nodes()) {
            withPin(node, [&](auto* pin) {
                pin->setAlias(getEffectiveAlias(pin->address(), board, project));
                pin->update();
            });
        }
    }
}

namespace {

/** The registers of one data type: how a new one gets its place and its name */
struct RegisterKind
{
    QString letter;    ///< %B0
    QString alias;     ///< B_REG1
    int count;         ///< How many the board has
    bool plainAddress; ///< Written as a number alone, as whole numbers always were
};

/** The kind of a register. Without a letter: the type isn't a register */
RegisterKind registerKind(const QString& type, const BoardProfile& profile)
{
    const auto limit = [](int count, int standard) { return count > 0 ? count : standard; };
    if (type == "BoolRegister") return {"%B", "B_REG", limit(profile.limits().boolRegs, 256), false};
    if (type == "IntRegister") return {"%N", "I_REG", 256, true};
    if (type == "FloatRegister") return {"%F", "F_REG", limit(profile.limits().floats, 64), false};
    if (type == "ComplexRegister") return {"%C", "C_REG", 64, false};
    return {};
}

void forEachNode(const ProjectModel* project, const std::function<void(const NodeBase&)>& visit)
{
    if (!project) return;
    for (const NodeGraph* graph : project->graphs()) {
        if (!graph) continue;
        for (const NodeBase* node : graph->nodes())
            if (node) visit(*node);
    }
}

int firstFree(const QSet<int>& used)
{
    int index = 0;
    while (used.contains(index)) ++index;
    return index;
}

/** The first pin that the project doesn't use yet. After the last one of the board, this is a pin that the board doesn't have,
 *  which the inspector and the compiler report. Taking one twice would go unnoticed. */
QString freePin(PinKind kind, const ProjectModel* project)
{
    QSet<int> used;
    forEachNode(project, [&](const NodeBase& other) {
        PinKind otherKind;
        int index = 0;
        if (BoardProfile::parsePinAddress(other.getProperty("address").toString(), &otherKind, &index) && otherKind == kind) used.insert(index);
    });
    return BoardProfile::pinAddress(kind, firstFree(used));
}

/** Gives a register the first free place and a name that no other of its type has */
void configureRegister(NodeBase* node, const RegisterKind& kind, const ProjectModel* project)
{
    QSet<int> usedPlaces;
    QSet<QString> usedNames;
    forEachNode(project, [&](const NodeBase& other) {
        if (other.nodeType() != node->nodeType()) return;
        QString address = other.getProperty("address").toString();
        if (address.startsWith(kind.letter, Qt::CaseInsensitive)) address = address.mid(kind.letter.size());
        bool isNumber = false;
        const int place = address.toInt(&isNumber);
        if (isNumber) usedPlaces.insert(place);
        usedNames.insert(other.getProperty("alias").toString().trimmed().toUpper());
    });

    int place = firstFree(usedPlaces);
    if (place >= kind.count) place = 0;
    int number = 1;
    while (usedNames.contains(kind.alias + QString::number(number))) ++number;

    node->setProperty("address", (kind.plainAddress ? QString() : kind.letter) + QString::number(place));
    const SettingSpec* alias = ElementSpecs::find(node->nodeType())->setting("alias");
    alias->set(*node, kind.alias + QString::number(number)); // the title too
}

} // namespace

void NodeDefaultConfigurator::configureNode(NodeBase* node,
                                            const BoardProfile& profile,
                                            const ProjectModel* projectModel)
{
    if (!node) return;

    const RegisterKind registers = registerKind(node->nodeType(), profile);
    if (!registers.letter.isEmpty()) {
        configureRegister(node, registers, projectModel);
        return;
    }

    if (auto* din = qobject_cast<DigitalInputNode*>(node)) {
        const QString addr = freePin(PinKind::DigitalInput, projectModel);
        const PinInfo p = profile.getPinInfo(addr);
        din->setAlias(getEffectiveAlias(addr, profile, projectModel));
        din->setProperty("debounceMs", p.debounceMs);
        din->setProperty("mode", p.mode);
        din->setAddress(addr);
    } else if (auto* dout = qobject_cast<DigitalOutputNode*>(node)) {
        const QString addr = freePin(PinKind::DigitalOutput, projectModel);
        dout->setAlias(getEffectiveAlias(addr, profile, projectModel));
        dout->setProperty("outputType", profile.getPinInfo(addr).mode);
        dout->setAddress(addr);
    } else if (auto* ain = qobject_cast<AnalogInputNode*>(node)) {
        const QString addr = freePin(PinKind::AnalogInput, projectModel);
        ain->setAlias(getEffectiveAlias(addr, profile, projectModel));
        ain->setAddress(addr);
    } else if (auto* aout = qobject_cast<AnalogOutputNode*>(node)) {
        const QString addr = freePin(PinKind::AnalogOutput, projectModel);
        aout->setAlias(getEffectiveAlias(addr, profile, projectModel));
        aout->setAddress(addr);
    }
}
