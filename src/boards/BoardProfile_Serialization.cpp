#include "stdafx.h"
#include "BoardProfile.h"
#include "../compiler/CompilerNames.h"
#include "../Common.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>
#include <algorithm>

/// How many pins a board has if its config only describes them
static int countPins(const QMap<QString, PinInfo>& pins)
{
    int count = static_cast<int>(pins.size());
    for (auto it = pins.begin(); it != pins.end(); ++it) {
        PinKind kind;
        int index = 0;
        if (BoardProfile::parsePinAddress(it.key(), &kind, &index)) count = std::max(count, index + 1);
    }
    return count;
}

bool BoardProfile::loadFromFile(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open board profile file:" << filePath;
        return false;
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return false;
    }
    return loadFromJson(doc.object());
}

bool BoardProfile::saveToFile(const QString& filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "Failed to save board profile file:" << filePath;
        return false;
    }
    // le.exe reads these files too, and knows only the names of the compiler
    file.write(QJsonDocument::fromJson(withCompilerNames(QJsonDocument(toJson()).toJson())).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool BoardProfile::loadFromJson(const QJsonObject& root)
{
    QJsonObject dev = root["device"].toObject();
    m_name = dev["name"].toString(m_name);
    m_platformName = dev["platform_name"].toString();
    m_firmwareVersion = dev["firmware_version"].toString("1.0");
    m_protocolVersion = dev["protocol_version"].toInt(1);

    QJsonObject lim = root["limits"].toObject();

    // Parse pin mappings first so limits can be derived if not explicitly specified
    m_inputPins.clear();
    m_outputPins.clear();
    m_analogPins.clear();
    m_analogOutputPins.clear();
    QJsonObject pinMap = root["pin_map"].toObject();

    // Digital inputs & outputs (hierarchical "digital" or flat "inputs"/"outputs")
    QJsonObject inObj;
    QJsonObject outObj;
    if (pinMap.contains("digital") && pinMap["digital"].isObject()) {
        QJsonObject dig = pinMap["digital"].toObject();
        inObj = dig["inputs"].toObject();
        outObj = dig["outputs"].toObject();
    } else {
        inObj = pinMap["inputs"].toObject();
        outObj = pinMap["outputs"].toObject();
    }

    for (auto it = inObj.begin(); it != inObj.end(); ++it) {
        QJsonObject p = it.value().toObject();
        PinInfo info;
        info.address = idePinAddress(it.key());
        info.alias = info.boardAlias = p["alias"].toString();
        info.pin = p["pin"].toVariant().toString(); // an Arduino has numbers
        info.desc = p["desc"].toString();
        info.mode = p["mode"].toString("Pull-Up");
        info.debounceMs = info.boardDebounceMs = p["debounce_ms"].toInt(20);
        m_inputPins[info.address] = info;
    }

    for (auto it = outObj.begin(); it != outObj.end(); ++it) {
        QJsonObject p = it.value().toObject();
        PinInfo info;
        info.address = idePinAddress(it.key());
        info.alias = info.boardAlias = p["alias"].toString();
        info.pin = p["pin"].toVariant().toString(); // an Arduino has numbers
        info.desc = p["desc"].toString();
        info.mode = p["mode"].toString("Push-Pull");
        m_outputPins[info.address] = info;
    }

    // Analog inputs & outputs (hierarchical "analog" or flat "analogs"/"analog_outputs")
    QJsonObject ainObj;
    QJsonObject aoutObj;
    if (pinMap.contains("analog") && pinMap["analog"].isObject() &&
        (pinMap["analog"].toObject().contains("inputs") || pinMap["analog"].toObject().contains("outputs"))) {
        QJsonObject an = pinMap["analog"].toObject();
        ainObj = an["inputs"].toObject();
        aoutObj = an["outputs"].toObject();
    } else {
        if (pinMap.contains("analogs")) {
            ainObj = pinMap["analogs"].toObject();
        } else if (pinMap.contains("analog")) {
            ainObj = pinMap["analog"].toObject();
        } else if (pinMap.contains("analog_inputs")) {
            ainObj = pinMap["analog_inputs"].toObject();
        }
        if (pinMap.contains("analog_outputs")) {
            aoutObj = pinMap["analog_outputs"].toObject();
        }
    }

    for (auto it = ainObj.begin(); it != ainObj.end(); ++it) {
        QJsonObject p = it.value().toObject();
        PinInfo info;
        info.address = normalizeAddressKey(it.key()); // configs write %AIN0
        info.alias = info.boardAlias = p["alias"].toString();
        info.pin = p["pin"].toVariant().toString(); // an Arduino has numbers
        info.desc = p["desc"].toString();
        if (info.address.startsWith("AOUT", Qt::CaseInsensitive)) {
            m_analogOutputPins[info.address] = info;
        } else {
            m_analogPins[info.address] = info;
        }
    }

    for (auto it = aoutObj.begin(); it != aoutObj.end(); ++it) {
        QJsonObject p = it.value().toObject();
        PinInfo info;
        info.address = normalizeAddressKey(it.key()); // configs write %AIN0
        info.alias = info.boardAlias = p["alias"].toString();
        info.pin = p["pin"].toVariant().toString(); // an Arduino has numbers
        info.desc = p["desc"].toString();
        m_analogOutputPins[info.address] = info;
    }

    if (lim.contains("digital_inputs")) {
        m_limits.digitalInputs = lim["digital_inputs"].toInt(countPins(m_inputPins));
    } else {
        m_limits.digitalInputs = countPins(m_inputPins);
    }

    if (lim.contains("digital_outputs")) {
        m_limits.digitalOutputs = lim["digital_outputs"].toInt(countPins(m_outputPins));
    } else {
        m_limits.digitalOutputs = countPins(m_outputPins);
    }

    if (lim.contains("analog_inputs")) {
        m_limits.analogInputs = lim["analog_inputs"].toInt(countPins(m_analogPins));
    } else {
        m_limits.analogInputs = countPins(m_analogPins);
    }

    if (lim.contains("analog_outputs")) {
        m_limits.analogOutputs = lim["analog_outputs"].toInt(countPins(m_analogOutputPins));
    } else {
        m_limits.analogOutputs = countPins(m_analogOutputPins);
    }

    // Dynamic internal registers default to architectural limits unless explicitly specified
    if (lim.contains("coils")) {
        m_limits.boolRegs = lim["coils"].toInt(LogicElements::LE_ARCH_MAX_BOOL_REGS);
    } else if (lim.contains("bool_registers")) {
        m_limits.boolRegs = lim["bool_registers"].toInt(LogicElements::LE_ARCH_MAX_BOOL_REGS);
    } else if (lim.contains("bool_regs")) {
        m_limits.boolRegs = lim["bool_regs"].toInt(LogicElements::LE_ARCH_MAX_BOOL_REGS);
    } else {
        m_limits.boolRegs = LogicElements::LE_ARCH_MAX_BOOL_REGS;
    }

    if (lim.contains("int_regs")) {
        m_limits.intRegs = lim["int_regs"].toInt(LogicElements::LE_ARCH_MAX_INT_REGS);
    } else {
        m_limits.intRegs = LogicElements::LE_ARCH_MAX_INT_REGS;
    }

    if (lim.contains("floats")) {
        m_limits.floats = lim["floats"].toInt(LogicElements::LE_ARCH_MAX_FLOATS);
    } else if (lim.contains("float_registers")) {
        m_limits.floats = lim["float_registers"].toInt(LogicElements::LE_ARCH_MAX_FLOATS);
    } else {
        m_limits.floats = LogicElements::LE_ARCH_MAX_FLOATS;
    }

    if (lim.contains("complex_registers")) {
        m_limits.complexRegs = lim["complex_registers"].toInt(LogicElements::LE_ARCH_MAX_COMPLEX);
    } else if (lim.contains("complex_regs")) {
        m_limits.complexRegs = lim["complex_regs"].toInt(LogicElements::LE_ARCH_MAX_COMPLEX);
    } else {
        m_limits.complexRegs = LogicElements::LE_ARCH_MAX_COMPLEX;
    }

    m_limits.timers = lim["timers"].toInt(16);
    m_limits.counters = lim["counters"].toInt(8);
    m_limits.configSlots = lim["config_slots"].toInt(3);
    m_limits.slotSizeBytes = lim["slot_size_bytes"].toInt(2048);
    m_limits.slotNvramBytes = lim["slot_nvram_bytes"].toInt(4096);
    m_limits.activeSlot = lim["active_slot"].toInt(0);
    m_limits.dspFilters = lim["dsp_filters"].toInt(16);
    m_limits.workspaceBytes = lim["workspace_bytes"].toInt(2048);
    m_limits.maxAliases = lim["max_aliases"].toInt(32);
    m_limits.nsPerAbstractCycle = static_cast<uint32_t>(lim["ns_per_abstract_cycle"].toInt(600));

    QJsonObject feat = root["features"].toObject();
    m_features.protection = feat["protection"].toBool(true);
    m_features.serialBus = feat["serial_bus"].toBool(true);
    m_features.dsp = feat["dsp"].toBool(true);
    m_features.complex = feat["complex"].toBool(true);
    m_features.analog = feat["analog"].toBool(true);
    m_features.fpu = feat.contains("fpu") ? feat["fpu"].toBool(true) : true;
    m_features.eventRecorder = feat["event_recorder"].toBool(true);
    m_features.safeOutputs = feat["safe_outputs"].toBool(true);
    m_features.i2cDevices = feat["i2c_devices"].toInt(4);
    m_features.spiDevices = feat["spi_devices"].toInt(4);

    m_customNodes.clear();
    if (root.contains("custom_nodes")) {
        m_customNodes = CustomNodeDefinition::listFromJson(root["custom_nodes"].toArray());
    }

    return true;
}

QJsonObject BoardProfile::toJson() const
{
    QJsonObject root;
    QJsonObject dev;
    dev["name"] = m_name;
    if (!m_platformName.isEmpty()) dev["platform_name"] = m_platformName;
    dev["firmware_version"] = m_firmwareVersion;
    dev["protocol_version"] = m_protocolVersion;
    root["device"] = dev;

    // Limits block contains unified RAM workspace and configuration slots
    // (Physical I/O capacities are derived directly from pin_map)
    QJsonObject lim;
    // unless the config doesn't describe every pin
    const auto writeCount = [&](const char* key, int count, const QMap<QString, PinInfo>& pins) {
        if (count != countPins(pins)) lim[QLatin1String(key)] = count;
    };
    writeCount("digital_inputs", m_limits.digitalInputs, m_inputPins);
    writeCount("digital_outputs", m_limits.digitalOutputs, m_outputPins);
    writeCount("analog_inputs", m_limits.analogInputs, m_analogPins);
    writeCount("analog_outputs", m_limits.analogOutputs, m_analogOutputPins);
    lim["workspace_bytes"] = m_limits.workspaceBytes;
    lim["config_slots"] = m_limits.configSlots;
    lim["slot_size_bytes"] = m_limits.slotSizeBytes;
    lim["slot_nvram_bytes"] = m_limits.slotNvramBytes;
    lim["active_slot"] = m_limits.activeSlot;
    lim["max_aliases"] = m_limits.maxAliases;
    lim["ns_per_abstract_cycle"] = static_cast<qint64>(m_limits.nsPerAbstractCycle);
    root["limits"] = lim;

    QJsonObject feat;
    feat["protection"] = m_features.protection;
    feat["serial_bus"] = m_features.serialBus;
    feat["dsp"] = m_features.dsp;
    feat["complex"] = m_features.complex;
    feat["analog"] = m_features.analog;
    feat["fpu"] = m_features.fpu;
    feat["event_recorder"] = m_features.eventRecorder;
    feat["safe_outputs"] = m_features.safeOutputs;
    feat["i2c_devices"] = m_features.i2cDevices;
    feat["spi_devices"] = m_features.spiDevices;
    root["features"] = feat;

    QJsonObject inObj;
    for (auto it = m_inputPins.begin(); it != m_inputPins.end(); ++it) {
        QJsonObject p;
        p["alias"] = it.value().alias;
        if (!it.value().pin.isEmpty()) p["pin"] = it.value().pin;
        p["desc"] = it.value().desc;
        if (!it.value().mode.isEmpty()) p["mode"] = it.value().mode;
        if (it.value().debounceMs != 20) p["debounce_ms"] = it.value().debounceMs;
        inObj[it.key()] = p;
    }

    QJsonObject outObj;
    for (auto it = m_outputPins.begin(); it != m_outputPins.end(); ++it) {
        QJsonObject p;
        p["alias"] = it.value().alias;
        if (!it.value().pin.isEmpty()) p["pin"] = it.value().pin;
        p["desc"] = it.value().desc;
        if (!it.value().mode.isEmpty()) p["mode"] = it.value().mode;
        outObj[it.key()] = p;
    }

    QJsonObject ainObj;
    for (auto it = m_analogPins.begin(); it != m_analogPins.end(); ++it) {
        QJsonObject p;
        p["alias"] = it.value().alias;
        if (!it.value().pin.isEmpty()) p["pin"] = it.value().pin;
        p["desc"] = it.value().desc;
        ainObj[it.key()] = p;
    }

    QJsonObject aoutObj;
    for (auto it = m_analogOutputPins.begin(); it != m_analogOutputPins.end(); ++it) {
        QJsonObject p;
        p["alias"] = it.value().alias;
        if (!it.value().pin.isEmpty()) p["pin"] = it.value().pin;
        p["desc"] = it.value().desc;
        aoutObj[it.key()] = p;
    }

    QJsonObject pinMap;
    QJsonObject digObj;
    digObj["inputs"] = inObj;
    digObj["outputs"] = outObj;
    pinMap["digital"] = digObj;

    QJsonObject anObj;
    anObj["inputs"] = ainObj;
    anObj["outputs"] = aoutObj;
    pinMap["analog"] = anObj;

    root["pin_map"] = pinMap;

    if (!m_customNodes.isEmpty()) {
        root["custom_nodes"] = CustomNodeDefinition::listToJson(m_customNodes);
    }

    return root;
}
