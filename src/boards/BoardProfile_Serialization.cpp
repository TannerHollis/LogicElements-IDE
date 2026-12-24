#include "stdafx.h"
#include "BoardProfile.h"
#include "../compiler/CompilerNames.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>
#include <algorithm>
#include <initializer_list>

namespace {

/// How many pins a board has if its config only describes them
int countPins(const QMap<QString, PinInfo>& pins)
{
    int count = static_cast<int>(pins.size());
    for (auto it = pins.begin(); it != pins.end(); ++it) {
        PinKind kind;
        int index = 0;
        if (BoardProfile::parsePinAddress(it.key(), &kind, &index)) count = std::max(count, index + 1);
    }
    return count;
}

struct PinMaps
{
    QJsonObject inputs;
    QJsonObject outputs;
};

/** The digital pins: under "digital", or else in lists of their own */
PinMaps digitalPinsOf(const QJsonObject& pinMap)
{
    const QJsonObject from = pinMap["digital"].isObject() ? pinMap["digital"].toObject() : pinMap;
    return {from["inputs"].toObject(), from["outputs"].toObject()};
}

/** The analog pins: under "analog", or else in lists of their own, of which "analog" can be the one of the inputs */
PinMaps analogPinsOf(const QJsonObject& pinMap)
{
    const QJsonObject analog = pinMap["analog"].toObject();
    if (analog.contains("inputs") || analog.contains("outputs")) return {analog["inputs"].toObject(), analog["outputs"].toObject()};
    const char* inputs = pinMap.contains("analogs") ? "analogs" : pinMap.contains("analog") ? "analog" : "analog_inputs";
    return {pinMap[QLatin1String(inputs)].toObject(), pinMap["analog_outputs"].toObject()};
}

PinInfo readPin(const QString& key, const QJsonObject& json, const QString& usualMode = QString())
{
    PinInfo info;
    info.address = BoardProfile::normalizeAddressKey(key);
    info.alias = info.boardAlias = json["alias"].toString();
    info.pin = json["pin"].toVariant().toString(); // an Arduino has numbers
    info.desc = json["desc"].toString();
    if (!usualMode.isEmpty()) info.mode = json["mode"].toString(usualMode);
    return info;
}

QJsonObject writePins(const QMap<QString, PinInfo>& pins, bool digital)
{
    QJsonObject written;
    for (auto it = pins.begin(); it != pins.end(); ++it) {
        const PinInfo& pin = it.value();
        QJsonObject p;
        p["alias"] = pin.alias;
        if (!pin.pin.isEmpty()) p["pin"] = pin.pin;
        p["desc"] = pin.desc;
        if (digital && !pin.mode.isEmpty()) p["mode"] = pin.mode;
        written[it.key()] = p;
    }
    return written;
}

/** The first of these limits that the config has, or else the usual one. Older configs have other names. */
int limitOf(const QJsonObject& limits, std::initializer_list<const char*> names, int usual)
{
    for (const char* name : names) {
        if (limits.contains(QLatin1String(name))) return limits[QLatin1String(name)].toInt(usual);
    }
    return usual;
}

BoardFeatures readFeatures(const QJsonObject& feat, BoardFeatures features)
{
    features.protection = feat["protection"].toBool(true);
    features.serialBus = feat["serial_bus"].toBool(true);
    features.dsp = feat["dsp"].toBool(true);
    features.complex = feat["complex"].toBool(true);
    features.analog = feat["analog"].toBool(true);
    features.fpu = feat["fpu"].toBool(true);
    features.eventRecorder = feat["event_recorder"].toBool(true);
    features.safeOutputs = feat["safe_outputs"].toBool(true);
    features.i2cDevices = feat["i2c_devices"].toInt(4);
    features.spiDevices = feat["spi_devices"].toInt(4);
    return features;
}

} // namespace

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
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented)); // le.exe reads these files too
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

    readPinMap(root["pin_map"].toObject());
    readLimits(root["limits"].toObject()); // after the pins, which it counts
    m_features = readFeatures(root["features"].toObject(), m_features);
    m_customNodes = CustomNodeDefinition::listFromJson(root["custom_nodes"].toArray());
    return true;
}

void BoardProfile::readPinMap(const QJsonObject& pinMap)
{
    m_inputPins.clear();
    m_outputPins.clear();
    m_analogPins.clear();
    m_analogOutputPins.clear();

    const PinMaps digital = digitalPinsOf(pinMap);
    for (auto it = digital.inputs.begin(); it != digital.inputs.end(); ++it) {
        PinInfo info = readPin(it.key(), it.value().toObject(), "Pull-Up");
        info.debounceMs = info.boardDebounceMs = it.value().toObject()["debounce_ms"].toInt(20);
        m_inputPins[info.address] = info;
    }
    for (auto it = digital.outputs.begin(); it != digital.outputs.end(); ++it) {
        const PinInfo info = readPin(it.key(), it.value().toObject(), "Push-Pull");
        m_outputPins[info.address] = info;
    }

    const PinMaps analog = analogPinsOf(pinMap);
    for (auto it = analog.inputs.begin(); it != analog.inputs.end(); ++it) {
        const PinInfo info = readPin(it.key(), it.value().toObject());
        (info.address.startsWith("%AOUT") ? m_analogOutputPins : m_analogPins)[info.address] = info;
    }
    for (auto it = analog.outputs.begin(); it != analog.outputs.end(); ++it) {
        const PinInfo info = readPin(it.key(), it.value().toObject());
        m_analogOutputPins[info.address] = info;
    }
}

void BoardProfile::readLimits(const QJsonObject& lim)
{
    m_limits.digitalInputs = limitOf(lim, {"digital_inputs"}, countPins(m_inputPins));
    m_limits.digitalOutputs = limitOf(lim, {"digital_outputs"}, countPins(m_outputPins));
    m_limits.analogInputs = limitOf(lim, {"analog_inputs"}, countPins(m_analogPins));
    m_limits.analogOutputs = limitOf(lim, {"analog_outputs"}, countPins(m_analogOutputPins));

    // The architecture limits the registers, unless the config says less
    m_limits.boolRegs = limitOf(lim, {"coils", "bool_registers", "bool_regs"}, LE_ARCH_MAX_BOOL_REGS);
    m_limits.intRegs = limitOf(lim, {"int_regs"}, LE_ARCH_MAX_INT_REGS);
    m_limits.floats = limitOf(lim, {"floats", "float_registers"}, LE_ARCH_MAX_FLOATS);
    m_limits.complexRegs = limitOf(lim, {"complex_registers", "complex_regs"}, LE_ARCH_MAX_COMPLEX);

    m_limits.timers = lim["timers"].toInt(16);
    m_limits.counters = lim["counters"].toInt(8);
    m_limits.configSlots = lim["config_slots"].toInt(3);
    m_limits.slotSizeBytes = lim["slot_size_bytes"].toInt(2048);
    m_limits.nvramTotalBytes = lim["nvram_total_bytes"].toInt(16384);
    m_limits.nvramBlockSize = lim["nvram_block_size"].toInt(4096);
    m_limits.activeSlot = lim["active_slot"].toInt(0);
    m_limits.dspFilters = lim["dsp_filters"].toInt(16);
    m_limits.workspaceBytes = lim["workspace_bytes"].toInt(2048);
    m_limits.maxAliases = lim["max_aliases"].toInt(32);
    m_limits.nsPerAbstractCycle = static_cast<uint32_t>(lim["ns_per_abstract_cycle"].toInt(600));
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
    lim["nvram_total_bytes"] = m_limits.nvramTotalBytes;
    lim["nvram_block_size"] = m_limits.nvramBlockSize;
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

    QJsonObject inputs = writePins(m_inputPins, true);
    for (auto it = m_inputPins.begin(); it != m_inputPins.end(); ++it) {
        if (it.value().debounceMs == 20) continue; // the usual time
        QJsonObject pin = inputs[it.key()].toObject();
        pin["debounce_ms"] = it.value().debounceMs;
        inputs[it.key()] = pin;
    }
    root["pin_map"] = QJsonObject{
        {"digital", QJsonObject{{"inputs", inputs}, {"outputs", writePins(m_outputPins, true)}}},
        {"analog", QJsonObject{{"inputs", writePins(m_analogPins, false)}, {"outputs", writePins(m_analogOutputPins, false)}}}};

    if (!m_customNodes.isEmpty()) {
        root["custom_nodes"] = CustomNodeDefinition::listToJson(m_customNodes);
    }

    return root;
}
