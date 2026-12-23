#include "stdafx.h"
#include "CircuitCompiler.h"
#include "../boards/BoardProfile.h"
#include "../circuit/Circuit.h"
#include <QtCore/QMap>
#include <QtCore/QString>

bool CircuitCompiler::validateScopeAliases(const Circuit& circuit,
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
    for (const CircuitElement& element : circuit.elements) {
        const QString typeUpper = element.nodeType().toUpper();
        if (typeUpper == "REGION" || element.isModule() || element.isPortInput() || element.isPortOutput()) {
            continue;
        }

        bool isIoNode = (typeUpper == "DIGITALINPUT" || typeUpper == "INPUT" ||
                         typeUpper == "DIGITALOUTPUT" || typeUpper == "OUTPUT" ||
                         typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT" ||
                         typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT");

        const QString al = element.nameForOthers();
        if (al.isEmpty()) continue;

        QString upperAl = al.toUpper();
        QString nodeDesc = QString("%1 '%2'").arg(element.nodeType(), !element.title().isEmpty() ? element.title() : element.nodeId());

        // An input can be read at several places. They all have the name of the pin.
        QString input;
        if (typeUpper == "DIGITALINPUT" || typeUpper == "INPUT" || typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT") {
            input = BoardProfile::normalizeAddressKey(element.getProperty("address").toString()).toUpper();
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
            bool isHwIoAddr = mappedPinAddr.startsWith("%DIN") || mappedPinAddr.startsWith("%DOUT") ||
                              mappedPinAddr.startsWith("%AIN") || mappedPinAddr.startsWith("%AOUT");
            if (isHwIoAddr) {
                QString nodeHwAddr = element.getProperty("address").toString().trimmed().toUpper();
                if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    nodeHwAddr = QString("%AIN%1").arg(element.getProperty("channel").toInt());
                } else if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT")) {
                    nodeHwAddr = QString("%AOUT%1").arg(element.getProperty("channel").toInt());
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
