#include "stdafx.h"
#include "BoardProfile.h"
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>
#include <QtCore/QStandardPaths>
#include <QtCore/QDir>
#include <QtCore/QSettings>
#include <QtCore/QRegularExpression>

BoardProfile::BoardProfile()
    : m_name("Generic PLC")
    , m_firmwareVersion("1.0")
    , m_protocolVersion(1)
{
}

BoardProfile::BoardProfile(const QString& name)
    : m_name(name)
    , m_firmwareVersion("1.0")
    , m_protocolVersion(1)
{
}

void BoardProfile::setPinMapping(bool isOutput, const QString& address, const QString& alias, const QString& pin, const QString& desc, const QString& mode, int debounceMs)
{
    QString norm = normalizeAddressKey(address);
    PinInfo info;
    info.address = norm;
    info.alias = alias;
    info.pin = pin;
    info.desc = desc;
    info.mode = mode.isEmpty() ? (isOutput ? "Push-Pull" : "Pull-Up") : mode;
    info.debounceMs = debounceMs;

    if (isOutput) {
        m_outputPins[norm] = info;
    } else {
        m_inputPins[norm] = info;
    }
}

QString BoardProfile::normalizeAddressKey(const QString& addr)
{
    QString trimmed = addr.trimmed();
    while (trimmed.startsWith('%')) {
        trimmed = trimmed.mid(1).trimmed();
    }
    if (trimmed.startsWith("DIN", Qt::CaseInsensitive)) {
        return QString("%I%1").arg(trimmed.mid(3).trimmed());
    }
    if (trimmed.startsWith("Input ", Qt::CaseInsensitive)) {
        return QString("%I%1").arg(trimmed.mid(6).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("Input", Qt::CaseInsensitive)) {
        return QString("%I%1").arg(trimmed.mid(5).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("I", Qt::CaseInsensitive) && trimmed.length() > 1 && trimmed[1].isDigit()) {
        return QString("%I%1").arg(trimmed.mid(1).trimmed());
    }

    if (trimmed.startsWith("DOUT", Qt::CaseInsensitive)) {
        return QString("%Q%1").arg(trimmed.mid(4).trimmed());
    }
    if (trimmed.startsWith("Output ", Qt::CaseInsensitive)) {
        return QString("%Q%1").arg(trimmed.mid(7).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("Output", Qt::CaseInsensitive)) {
        return QString("%Q%1").arg(trimmed.mid(6).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("Q", Qt::CaseInsensitive) && trimmed.length() > 1 && trimmed[1].isDigit()) {
        return QString("%Q%1").arg(trimmed.mid(1).trimmed());
    }

    if (trimmed.startsWith("Analog In ", Qt::CaseInsensitive)) {
        return QString("AIN%1").arg(trimmed.mid(10).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("Analog Out ", Qt::CaseInsensitive)) {
        return QString("AOUT%1").arg(trimmed.mid(11).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("Analog ", Qt::CaseInsensitive)) {
        return QString("AIN%1").arg(trimmed.mid(7).trimmed().split(' ').first());
    }
    if (trimmed.startsWith("AIN", Qt::CaseInsensitive)) {
        return trimmed.toUpper();
    }
    if (trimmed.startsWith("AOUT", Qt::CaseInsensitive)) {
        return trimmed.toUpper();
    }
    if (trimmed.startsWith("AI", Qt::CaseInsensitive) && trimmed.length() > 2 && trimmed[2].isDigit()) {
        return QString("AIN%1").arg(trimmed.mid(2).trimmed());
    }
    if (trimmed.startsWith("AO", Qt::CaseInsensitive) && trimmed.length() > 2 && trimmed[2].isDigit()) {
        return QString("AOUT%1").arg(trimmed.mid(2).trimmed());
    }

    return addr.trimmed();
}

void BoardProfile::setPinAlias(const QString& addr, const QString& alias)
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        m_inputPins[norm].alias = alias;
    } else if (m_inputPins.contains(addr)) {
        m_inputPins[addr].alias = alias;
    } else if (m_outputPins.contains(norm)) {
        m_outputPins[norm].alias = alias;
    } else if (m_outputPins.contains(addr)) {
        m_outputPins[addr].alias = alias;
    } else if (m_analogPins.contains(norm)) {
        m_analogPins[norm].alias = alias;
    } else if (m_analogPins.contains(addr)) {
        m_analogPins[addr].alias = alias;
    } else if (m_analogOutputPins.contains(norm)) {
        m_analogOutputPins[norm].alias = alias;
    } else if (m_analogOutputPins.contains(addr)) {
        m_analogOutputPins[addr].alias = alias;
    } else if (norm.startsWith("%I") || addr.startsWith("%I")) {
        PinInfo info;
        info.address = norm;
        info.alias = alias;
        info.mode = "Pull-Up";
        info.debounceMs = 20;
        m_inputPins[norm] = info;
    } else if (norm.startsWith("%Q") || addr.startsWith("%Q")) {
        PinInfo info;
        info.address = norm;
        info.alias = alias;
        info.mode = "Push-Pull";
        m_outputPins[norm] = info;
    } else if (norm.startsWith("AOUT") || addr.startsWith("AOUT")) {
        PinInfo info;
        info.address = norm;
        info.alias = alias;
        m_analogOutputPins[norm] = info;
    } else if (norm.startsWith("AIN") || addr.startsWith("AIN")) {
        PinInfo info;
        info.address = norm;
        info.alias = alias;
        m_analogPins[norm] = info;
    }
}

void BoardProfile::setPinDebounce(const QString& addr, int debounceMs)
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        m_inputPins[norm].debounceMs = debounceMs;
    } else if (m_inputPins.contains(addr)) {
        m_inputPins[addr].debounceMs = debounceMs;
    } else if (norm.startsWith("%I") || addr.startsWith("%I")) {
        PinInfo info;
        info.address = norm;
        info.alias = "";
        info.mode = "Pull-Up";
        info.debounceMs = debounceMs;
        m_inputPins[norm] = info;
    }
}

int BoardProfile::getPinDebounce(const QString& addr) const
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        return m_inputPins[norm].debounceMs;
    }
    if (m_inputPins.contains(addr)) {
        return m_inputPins[addr].debounceMs;
    }
    return 20;
}

void BoardProfile::setPinMode(const QString& addr, const QString& mode)
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        m_inputPins[norm].mode = mode;
    } else if (m_inputPins.contains(addr)) {
        m_inputPins[addr].mode = mode;
    } else if (m_outputPins.contains(norm)) {
        m_outputPins[norm].mode = mode;
    } else if (m_outputPins.contains(addr)) {
        m_outputPins[addr].mode = mode;
    } else if (norm.startsWith("%I") || addr.startsWith("%I")) {
        PinInfo info;
        info.address = norm;
        info.mode = mode;
        info.debounceMs = 20;
        m_inputPins[norm] = info;
    } else if (norm.startsWith("%Q") || addr.startsWith("%Q")) {
        PinInfo info;
        info.address = norm;
        info.mode = mode;
        m_outputPins[norm] = info;
    }
}

QString BoardProfile::getPinMode(const QString& addr) const
{
    if (m_inputPins.contains(addr)) {
        return m_inputPins[addr].mode.isEmpty() ? "Pull-Up" : m_inputPins[addr].mode;
    }
    if (m_outputPins.contains(addr)) {
        return m_outputPins[addr].mode.isEmpty() ? "Push-Pull" : m_outputPins[addr].mode;
    }
    return "";
}

void BoardProfile::setAnalogPinMapping(const QString& address, const QString& alias, const QString& pin, const QString& desc)
{
    QString norm = normalizeAddressKey(address);
    PinInfo info;
    info.address = norm;
    info.alias = alias;
    info.pin = pin;
    info.desc = desc;
    if (norm.startsWith("AOUT", Qt::CaseInsensitive)) {
        m_analogOutputPins[norm] = info;
    } else {
        m_analogPins[norm] = info;
    }
}

PinInfo BoardProfile::getPinInfo(const QString& addressOrAlias) const
{
    QString norm = normalizeAddressKey(addressOrAlias);

    // Search inputs
    if (m_inputPins.contains(norm)) {
        return m_inputPins[norm];
    }
    if (m_inputPins.contains(addressOrAlias)) {
        return m_inputPins[addressOrAlias];
    }
    for (const auto& info : m_inputPins) {
        if (info.alias.compare(addressOrAlias, Qt::CaseInsensitive) == 0) {
            return info;
        }
    }
    // Search outputs
    if (m_outputPins.contains(norm)) {
        return m_outputPins[norm];
    }
    if (m_outputPins.contains(addressOrAlias)) {
        return m_outputPins[addressOrAlias];
    }
    for (const auto& info : m_outputPins) {
        if (info.alias.compare(addressOrAlias, Qt::CaseInsensitive) == 0) {
            return info;
        }
    }
    // Search analog input pins
    if (m_analogPins.contains(norm)) {
        return m_analogPins[norm];
    }
    if (m_analogPins.contains(addressOrAlias)) {
        return m_analogPins[addressOrAlias];
    }
    for (const auto& info : m_analogPins) {
        if (info.alias.compare(addressOrAlias, Qt::CaseInsensitive) == 0) {
            return info;
        }
    }
    // Search analog output pins
    if (m_analogOutputPins.contains(norm)) {
        return m_analogOutputPins[norm];
    }
    if (m_analogOutputPins.contains(addressOrAlias)) {
        return m_analogOutputPins[addressOrAlias];
    }
    for (const auto& info : m_analogOutputPins) {
        if (info.alias.compare(addressOrAlias, Qt::CaseInsensitive) == 0) {
            return info;
        }
    }
    PinInfo empty;
    empty.address = norm.isEmpty() ? addressOrAlias : norm;
    if (empty.address.startsWith("%I")) {
        empty.mode = "Pull-Up";
        empty.debounceMs = 20;
    } else if (empty.address.startsWith("%Q")) {
        empty.mode = "Push-Pull";
    }
    return empty;
}

QString BoardProfile::resolvePinAlias(const QString& aliasOrAddr) const
{
    QString norm = normalizeAddressKey(aliasOrAddr);
    if (m_inputPins.contains(norm) || m_outputPins.contains(norm) || m_analogPins.contains(norm) || m_analogOutputPins.contains(norm)) {
        return norm;
    }
    if (aliasOrAddr.startsWith("%I") || aliasOrAddr.startsWith("%Q") ||
        aliasOrAddr.startsWith("%M") || aliasOrAddr.startsWith("%R") ||
        aliasOrAddr.startsWith("AIN", Qt::CaseInsensitive) ||
        aliasOrAddr.startsWith("AOUT", Qt::CaseInsensitive)) {
        return aliasOrAddr;
    }

    // Check inputs
    for (const auto& info : m_inputPins) {
        if (info.alias.compare(aliasOrAddr, Qt::CaseInsensitive) == 0) {
            return info.address;
        }
    }
    // Check outputs
    for (const auto& info : m_outputPins) {
        if (info.alias.compare(aliasOrAddr, Qt::CaseInsensitive) == 0) {
            return info.address;
        }
    }
    // Check analog inputs
    for (const auto& info : m_analogPins) {
        if (info.alias.compare(aliasOrAddr, Qt::CaseInsensitive) == 0) {
            return info.address;
        }
    }
    // Check analog outputs
    for (const auto& info : m_analogOutputPins) {
        if (info.alias.compare(aliasOrAddr, Qt::CaseInsensitive) == 0) {
            return info.address;
        }
    }
    return aliasOrAddr;
}

QString BoardProfile::getPinAlias(const QString& addr) const
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        return m_inputPins[norm].alias;
    }
    if (m_inputPins.contains(addr)) {
        return m_inputPins[addr].alias;
    }
    if (m_outputPins.contains(norm)) {
        return m_outputPins[norm].alias;
    }
    if (m_outputPins.contains(addr)) {
        return m_outputPins[addr].alias;
    }
    if (m_analogPins.contains(norm)) {
        return m_analogPins[norm].alias;
    }
    if (m_analogPins.contains(addr)) {
        return m_analogPins[addr].alias;
    }
    if (m_analogOutputPins.contains(norm)) {
        return m_analogOutputPins[norm].alias;
    }
    if (m_analogOutputPins.contains(addr)) {
        return m_analogOutputPins[addr].alias;
    }
    return "";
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
    QJsonDocument doc(toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool BoardProfile::loadFromJson(const QJsonObject& root)
{
    QJsonObject dev = root["device"].toObject();
    m_name = dev["name"].toString(m_name);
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
        info.address = it.key();
        info.alias = p["alias"].toString();
        info.pin = p["pin"].toString();
        info.desc = p["desc"].toString();
        info.mode = p["mode"].toString("Pull-Up");
        info.debounceMs = p["debounce_ms"].toInt(20);
        m_inputPins[info.address] = info;
    }

    for (auto it = outObj.begin(); it != outObj.end(); ++it) {
        QJsonObject p = it.value().toObject();
        PinInfo info;
        info.address = it.key();
        info.alias = p["alias"].toString();
        info.pin = p["pin"].toString();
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
        info.address = it.key();
        info.alias = p["alias"].toString();
        info.pin = p["pin"].toString();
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
        info.address = it.key();
        info.alias = p["alias"].toString();
        info.pin = p["pin"].toString();
        info.desc = p["desc"].toString();
        m_analogOutputPins[info.address] = info;
    }

    auto calcMaxIdx = [](const QMap<QString, PinInfo>& pins) -> int {
        int maxIdx = -1;
        for (auto it = pins.begin(); it != pins.end(); ++it) {
            QString addr = it.key();
            int num = 0;
            int factor = 1;
            int i = addr.length() - 1;
            bool foundDigit = false;
            while (i >= 0 && addr[i].isDigit()) {
                num += (addr[i].toLatin1() - '0') * factor;
                factor *= 10;
                --i;
                foundDigit = true;
            }
            if (foundDigit && num > maxIdx) {
                maxIdx = num;
            }
        }
        return std::max(static_cast<int>(pins.size()), maxIdx + 1);
    };

    if (lim.contains("digital_inputs")) {
        m_limits.digitalInputs = lim["digital_inputs"].toInt(calcMaxIdx(m_inputPins));
    } else {
        m_limits.digitalInputs = calcMaxIdx(m_inputPins);
    }

    if (lim.contains("digital_outputs")) {
        m_limits.digitalOutputs = lim["digital_outputs"].toInt(calcMaxIdx(m_outputPins));
    } else {
        m_limits.digitalOutputs = calcMaxIdx(m_outputPins);
    }

    if (lim.contains("analog_inputs")) {
        m_limits.analogInputs = lim["analog_inputs"].toInt(calcMaxIdx(m_analogPins));
    } else {
        m_limits.analogInputs = calcMaxIdx(m_analogPins);
    }

    if (lim.contains("analog_outputs")) {
        m_limits.analogOutputs = lim["analog_outputs"].toInt(calcMaxIdx(m_analogOutputPins));
    } else {
        m_limits.analogOutputs = calcMaxIdx(m_analogOutputPins);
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
    dev["firmware_version"] = m_firmwareVersion;
    dev["protocol_version"] = m_protocolVersion;
    root["device"] = dev;

    // Limits block contains unified RAM workspace and configuration slots
    // (Physical I/O capacities are derived directly from pin_map)
    QJsonObject lim;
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

void BoardProfile::addCustomNode(const CustomNodeDefinition& node)
{
    removeCustomNode(node.typeId);
    m_customNodes.append(node);
}

void BoardProfile::removeCustomNode(const QString& typeId)
{
    for (int i = 0; i < m_customNodes.size(); ++i) {
        if (m_customNodes[i].typeId.compare(typeId, Qt::CaseInsensitive) == 0) {
            m_customNodes.removeAt(i);
            break;
        }
    }
}

void BoardProfile::clearCustomNodes()
{
    m_customNodes.clear();
}

const CustomNodeDefinition* BoardProfile::findCustomNode(const QString& typeId) const
{
    for (const auto& def : m_customNodes) {
        if (def.typeId.compare(typeId, Qt::CaseInsensitive) == 0) {
            return &def;
        }
    }
    return nullptr;
}

bool BoardProfile::hasCustomNode(const QString& typeId) const
{
    return findCustomNode(typeId) != nullptr;
}

BoardProfile BoardProfile::fromCapsPayload(const LogicElements::CapsPayload& caps)
{
    BoardProfile prof;
    char nameBuf[33] = {0};
    memcpy(nameBuf, caps.platform_name, 32);
    prof.setName(QString::fromLatin1(nameBuf));
    prof.setFirmwareVersion(QString("%1.%2").arg(caps.firmware_major).arg(caps.firmware_minor));
    prof.setProtocolVersion(caps.protocol_version);

    BoardLimits lim;
    lim.digitalInputs = caps.max_digital_in;
    lim.digitalOutputs = caps.max_digital_out;
    lim.analogInputs = caps.max_analog_in;
    lim.boolRegs = caps.max_bool_regs > 0 ? caps.max_bool_regs : LogicElements::LE_ARCH_MAX_BOOL_REGS;
    lim.intRegs = 64;
    lim.floats = caps.max_floats > 0 ? caps.max_floats : LogicElements::LE_ARCH_MAX_FLOATS;
    lim.complexRegs = (caps.feature_flags & LogicElements::CAP_COMPLEX) ? 32 : 0;
    lim.workspaceBytes = caps.workspace_bytes > 0 ? caps.workspace_bytes : 2048;
    lim.configSlots = caps.config_slots;
    lim.slotSizeBytes = caps.slot_size_bytes > 0 ? caps.slot_size_bytes : 2048;
    lim.activeSlot = caps.active_slot;

    // Resolve calibrated timing cost model from matching profile if known
    auto knownProfiles = builtinProfiles();
    for (auto it = knownProfiles.begin(); it != knownProfiles.end(); ++it) {
        if (it.value().name().compare(prof.name(), Qt::CaseInsensitive) == 0) {
            lim.nsPerAbstractCycle = it.value().limits().nsPerAbstractCycle;
            break;
        }
    }

    BoardFeatures feat;
    feat.protection = (caps.feature_flags & LogicElements::CAP_PROTECTION) != 0;
    feat.serialBus = (caps.feature_flags & LogicElements::CAP_SERIAL_BUS) != 0;
    feat.dsp = (caps.feature_flags & LogicElements::CAP_DSP) != 0;
    feat.complex = (caps.feature_flags & LogicElements::CAP_COMPLEX) != 0;
    feat.analog = (caps.feature_flags & LogicElements::CAP_ANALOG) != 0;
    feat.fpu = (caps.feature_flags & LogicElements::CAP_FPU) != 0 || (caps.max_floats > 0);
    prof.setFeatures(feat);

    prof.setLimits(lim);

    // Generate default address entries
    for (int i = 0; i < lim.digitalInputs; ++i) {
        prof.setPinMapping(false, QString("%I%1").arg(i), QString("IN%1").arg(i), QString("P_IN%1").arg(i));
    }
    for (int i = 0; i < lim.digitalOutputs; ++i) {
        prof.setPinMapping(true, QString("%Q%1").arg(i), QString("OUT%1").arg(i), QString("P_OUT%1").arg(i));
    }
    for (int i = 0; i < lim.analogInputs; ++i) {
        prof.setAnalogPinMapping(QString("AIN%1").arg(i), QString("AIN%1").arg(i), QString("P_AIN%1").arg(i));
    }
    int numAout = (lim.analogOutputs > 0 && lim.analogOutputs <= 16) ? (lim.analogOutputs > 2 ? 2 : lim.analogOutputs) : 2;
    for (int i = 0; i < numAout; ++i) {
        prof.setAnalogPinMapping(QString("AOUT%1").arg(i), QString("AOUT%1").arg(i), QString("P_AOUT%1").arg(i));
    }

    return prof;
}

QMap<QString, BoardProfile> BoardProfile::builtinProfiles()
{
    QMap<QString, BoardProfile> map;
    map["STM32F401RE-Nucleo"] = createDefaultSTM32();
    map["STM32F746G-DISCO"] = createDefaultSTM32F746();
    map["RP2040-Pico"] = createDefaultRP2040();
    map["RP2350-Pico2-W"] = createDefaultRP2350();
    map["RPi_Zero_W_BareMetal"] = createDefaultRPiZero();
    map["ATmega328P-Arduino"] = createDefaultAVR();
    map["Desktop-Simulator"] = createDefaultSimulator();
    return map;
}

BoardProfile BoardProfile::createDefaultSTM32()
{
    BoardProfile p("STM32F401RE-Nucleo");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 6;
    lim.analogOutputs = 2;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 32;
    lim.workspaceBytes = 2048;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 3;
    lim.slotSizeBytes = 2048;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 600;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    p.setPinMapping(false, "%I0", "USER_BUTTON", "PC13", "Onboard User Pushbutton (active-low)");
    p.setPinMapping(false, "%I1", "LIMIT_SW_FWD", "PA0", "Forward Limit Switch");
    p.setPinMapping(false, "%I2", "LIMIT_SW_REV", "PA1", "Reverse Limit Switch");
    p.setPinMapping(false, "%I3", "ESTOP", "PA4", "Emergency Stop Contact");
    for (int i = 4; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), "", QString("PC%1").arg(i), QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%Q0", "USER_LED", "PA5", "Green Onboard LED (LD2)");
    p.setPinMapping(true, "%Q1", "MOTOR_FWD", "PB0", "Motor Forward Relay");
    p.setPinMapping(true, "%Q2", "MOTOR_REV", "PB7", "Motor Reverse Relay");
    p.setPinMapping(true, "%Q3", "ALARM_BUZZER", "PB6", "Fault Alarm Buzzer");
    for (int i = 4; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), "", QString("PB%1").arg(i), QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("AIN0", "AIN_A0", "PA0", "Arduino Header A0 / ADC1_IN0");
    p.setAnalogPinMapping("AIN1", "AIN_A1", "PA1", "Arduino Header A1 / ADC1_IN1");
    p.setAnalogPinMapping("AIN2", "AIN_A2", "PA4", "Arduino Header A2 / ADC1_IN4");
    p.setAnalogPinMapping("AIN3", "AIN_A3", "PB0", "Arduino Header A3 / ADC1_IN8");
    p.setAnalogPinMapping("AIN4", "AIN_A4", "PC1", "Arduino Header A4 / ADC1_IN11");
    p.setAnalogPinMapping("AIN5", "AIN_A5", "PC0", "Arduino Header A5 / ADC1_IN10");
    p.setAnalogPinMapping("AOUT0", "AOUT0", "PA4", "Arduino Header A2 / DAC1_OUT");
    p.setAnalogPinMapping("AOUT1", "AOUT1", "PA5", "Arduino Header D13 / DAC2_OUT");

    // Built-in Board Designer Custom Nodes
    CustomNodeDefinition pwm;
    pwm.typeId = "PWM_Generator";
    pwm.displayName = "PWM Generator";
    pwm.category = "STM32 Peripherals";
    pwm.description = "Hardware timer-driven PWM pulse generator for motor and LED control.";
    pwm.color = QColor("#388E3C");
    pwm.customOpcode = LogicElements::OP_EXT_CALL;
    pwm.functionId = 1;
    pwm.cFunction = "bsp_stm32_pwm_set";
    pwm.cHeader = "<bsp_pwm.h>";
    pwm.addInput("Enable", DataType::Boolean);
    pwm.addInput("DutyCycle", DataType::Float, 50.0);
    pwm.addOutput("Active", DataType::Boolean);
    CustomPropertyDef pPwmTimer;
    pPwmTimer.key = "timer_channel";
    pPwmTimer.label = "Timer Channel";
    pPwmTimer.type = "enum";
    pPwmTimer.defaultValue = "TIM1_CH1";
    pPwmTimer.enumOptions = QStringList() << "TIM1_CH1" << "TIM2_CH1" << "TIM3_CH1";
    pwm.addProperty(pPwmTimer);
    CustomPropertyDef pPwmFreq;
    pPwmFreq.key = "frequency_hz";
    pPwmFreq.label = "Frequency";
    pPwmFreq.type = "float";
    pPwmFreq.defaultValue = 1000.0;
    pPwmFreq.minVal = 1.0;
    pPwmFreq.maxVal = 100000.0;
    pPwmFreq.unit = "Hz";
    pwm.addProperty(pPwmFreq);
    p.addCustomNode(pwm);

    CustomNodeDefinition enc;
    enc.typeId = "QuadratureEncoder";
    enc.displayName = "Quadrature Encoder";
    enc.category = "STM32 Peripherals";
    enc.description = "Hardware timer in quadrature encoder mode for motor feedback.";
    enc.color = QColor("#0288D1");
    enc.customOpcode = LogicElements::OP_EXT_CALL;
    enc.functionId = 2;
    enc.cFunction = "bsp_stm32_encoder_read";
    enc.cHeader = "<bsp_encoder.h>";
    enc.addInput("Reset", DataType::Boolean);
    enc.addOutput("Count", DataType::Integer);
    enc.addOutput("Speed", DataType::Float);
    CustomPropertyDef pEncCpr;
    pEncCpr.key = "cpr";
    pEncCpr.label = "Counts Per Rev (CPR)";
    pEncCpr.type = "int";
    pEncCpr.defaultValue = 1024;
    pEncCpr.minVal = 1.0;
    pEncCpr.maxVal = 65535.0;
    enc.addProperty(pEncCpr);
    p.addCustomNode(enc);

    return p;
}

BoardProfile BoardProfile::createDefaultSTM32F746()
{
    BoardProfile p("STM32F746G-DISCO");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 6;
    lim.analogOutputs = 16;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 32;
    lim.workspaceBytes = 65536;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 2;
    lim.slotSizeBytes = 16384;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 150;
    lim.slotNvramBytes = 4096;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.fpu = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    // Pin mappings matching stm32f746g_disco.leconfig
    p.setPinMapping(false, "%I0", "BTN_USER", "PI11", "Onboard Blue Pushbutton B1 (active-high)");
    p.setPinMapping(false, "%I1", "LIMIT_SW_FWD", "PJ1", "Arduino Header D2 Digital Input");
    p.setPinMapping(false, "%I2", "LIMIT_SW_REV", "PG15", "Arduino Header D4 Digital Input");
    p.setPinMapping(false, "%I3", "ESTOP", "PI3", "Arduino Header D7 Emergency Stop");
    p.setPinMapping(false, "%I4", "TOUCH_START", "LCD_TOUCH", "Screen Soft Button: START");
    p.setPinMapping(false, "%I5", "TOUCH_STOP", "LCD_TOUCH", "Screen Soft Button: STOP");
    p.setPinMapping(false, "%I6", "TOUCH_TRIP", "LCD_TOUCH", "Screen Soft Button: TRIP INJECT");
    for (int i = 7; i < 16; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), QString("IN%1").arg(i), "", QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%Q0", "LED_USER", "PI1", "Onboard Green LED LD1");
    p.setPinMapping(true, "%Q1", "RELAY_MOTOR", "PI2", "Arduino Header D8 Motor Contactor");
    p.setPinMapping(true, "%Q2", "RELAY_AUX", "PB14", "Arduino Header D12 Auxiliary Relay");
    p.setPinMapping(true, "%Q3", "ALARM_BEACON", "PI0", "Arduino Header D5 Alarm Indicator");
    for (int i = 4; i < 16; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), QString("OUT%1").arg(i), "", QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("%AIN0", "POT_INPUT", "PA0", "Arduino Header A0 (ADC1_IN0, 0-3.3V)");
    p.setAnalogPinMapping("%AIN1", "ADC_CH1", "PF10", "Arduino Header A1 (ADC3_IN8, 0-3.3V)");
    p.setAnalogPinMapping("%AIN2", "ADC_CH2", "PF9", "Arduino Header A2 (ADC3_IN7, 0-3.3V)");
    p.setAnalogPinMapping("%AIN3", "ADC_CH3", "PF8", "Arduino Header A3 (ADC3_IN6, 0-3.3V)");
    p.setAnalogPinMapping("%AIN4", "ADC_CH4", "PA4", "Analog Input 4 (0-3.3V)");
    p.setAnalogPinMapping("%AIN5", "ADC_CH5", "PA5", "Analog Input 5 (0-3.3V)");

    p.setAnalogPinMapping("%AOUT0", "DAC0", "PA4", "Analog Output 0 (DAC1_OUT)");
    p.setAnalogPinMapping("%AOUT1", "DAC1", "PA5", "Analog Output 1 (DAC2_OUT)");
    for (int i = 2; i < 16; ++i) {
        p.setAnalogPinMapping(QString("%AOUT%1").arg(i), QString("AOUT%1").arg(i), "", QString("Analog Output %1").arg(i));
    }

    // Custom nodes
    CustomNodeDefinition lcd;
    lcd.typeId = "DISCO_LCD_BarGraph";
    lcd.displayName = "LCD Bar Graph";
    lcd.category = "DISCO Display";
    lcd.description = "Animated horizontal bar graph on 480x272 TFT LCD";
    lcd.customOpcode = LogicElements::OP_EXT_CALL;
    lcd.functionId = 1;
    lcd.color = QColor("#00838F");
    lcd.addInput("Value", DataType::Float, 0.0);
    lcd.addInput("Min", DataType::Float, 0.0);
    lcd.addInput("Max", DataType::Float, 100.0);
    lcd.addOutput("OverRange", DataType::Boolean);
    CustomPropertyDef barY;
    barY.key = "bar_y";
    barY.label = "Screen Y (px)";
    barY.type = "int";
    barY.defaultValue = 180;
    lcd.addProperty(barY);
    p.addCustomNode(lcd);

    CustomNodeDefinition buzzer;
    buzzer.typeId = "DISCO_Audio_Buzzer";
    buzzer.displayName = "Alarm Annunciator";
    buzzer.category = "DISCO Sound";
    buzzer.description = "Audible alarm tone generator via WM8994 audio codec";
    buzzer.customOpcode = LogicElements::OP_EXT_CALL;
    buzzer.functionId = 3;
    buzzer.color = QColor("#D32F2F");
    buzzer.addInput("Trigger", DataType::Boolean, false);
    buzzer.addOutput("Active", DataType::Boolean);
    p.addCustomNode(buzzer);

    return p;
}

BoardProfile BoardProfile::createDefaultRP2040()
{
    BoardProfile p("RaspberryPi-Pico-RP2040");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 3;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 64;
    lim.workspaceBytes = 4096;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 4;
    lim.slotSizeBytes = 4096;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 400;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 2;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    p.setPinMapping(false, "%I0", "BUTTON_A", "GP14", "User Button A");
    p.setPinMapping(false, "%I1", "BUTTON_B", "GP15", "User Button B");
    p.setPinMapping(false, "%I2", "SENSOR_PROX", "GP16", "Proximity Sensor Input");
    p.setPinMapping(false, "%I3", "ESTOP", "GP17", "Emergency Stop Contact");
    for (int i = 4; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), "", QString("GP%1").arg(i), QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%Q0", "ONBOARD_LED", "GP25", "Raspberry Pi Pico Green LED");
    p.setPinMapping(true, "%Q1", "RELAY_1", "GP18", "Output Relay Channel 1");
    p.setPinMapping(true, "%Q2", "RELAY_2", "GP19", "Output Relay Channel 2");
    p.setPinMapping(true, "%Q3", "STATUS_LED", "GP20", "External Red Status LED");
    for (int i = 4; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), "", QString("GP%1").arg(i + 4), QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("AIN0", "ADC0", "GP26", "ADC Channel 0 (GP26)");
    p.setAnalogPinMapping("AIN1", "ADC1", "GP27", "ADC Channel 1 (GP27)");
    p.setAnalogPinMapping("AIN2", "ADC2", "GP28", "ADC Channel 2 (GP28)");

    // Built-in RP2040 Custom Nodes
    CustomNodeDefinition pio;
    pio.typeId = "PIO_PulseTrain";
    pio.displayName = "PIO Pulse Train";
    pio.category = "RP2040 PIO";
    pio.description = "Programmable I/O hardware pulse train generator for stepper drives.";
    pio.color = QColor("#C2185B");
    pio.customOpcode = LogicElements::OP_EXT_CALL;
    pio.functionId = 10;
    pio.cFunction = "bsp_rp2040_pio_pulse";
    pio.cHeader = "<bsp_pio.h>";
    pio.addInput("Trigger", DataType::Boolean);
    pio.addInput("Frequency", DataType::Float, 1000.0);
    pio.addOutput("Busy", DataType::Boolean);
    p.addCustomNode(pio);

    CustomNodeDefinition temp;
    temp.typeId = "OnboardTempSensor";
    temp.displayName = "Onboard Temp Sensor";
    temp.category = "RP2040 Sensors";
    temp.description = "RP2040 internal ADC channel 4 temperature sensor.";
    temp.color = QColor("#E64A19");
    temp.customOpcode = LogicElements::OP_EXT_CALL;
    temp.functionId = 11;
    temp.cFunction = "bsp_rp2040_read_temp";
    temp.addOutput("TempC", DataType::Float);
    p.addCustomNode(temp);

    return p;
}

BoardProfile BoardProfile::createDefaultRP2350()
{
    BoardProfile p("Raspberry Pi Pico 2 W RP2350");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 24;
    lim.digitalOutputs = 24;
    lim.analogInputs = 4;
    lim.boolRegs = 256;
    lim.intRegs = 128;
    lim.floats = 128;
    lim.complexRegs = 128;
    lim.workspaceBytes = 262144; // 256 kB unified RAM workspace
    lim.maxAliases = 64;
    lim.timers = 32;
    lim.counters = 16;
    lim.configSlots = 4;
    lim.slotSizeBytes = 1048576; // 1 MB flash program slot
    lim.dspFilters = 32;
    lim.nsPerAbstractCycle = 250;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    p.setPinMapping(false, "%I0", "BTN_A", "GP14", "Pushbutton A (Pull-up)");
    p.setPinMapping(false, "%I1", "BTN_B", "GP15", "Pushbutton B (Pull-up)");
    p.setPinMapping(false, "%I2", "SENSOR_1", "GP22", "Digital Proximity Sensor 1");
    p.setPinMapping(false, "%I3", "SENSOR_2", "GP13", "Digital Proximity Sensor 2");
    for (int i = 4; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), "", QString("GP%1").arg(i), QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%Q0", "LED_0", "GP2", "External LED / Relay 0");
    p.setPinMapping(true, "%Q1", "RELAY_1", "GP3", "External Relay Channel 1");
    p.setPinMapping(true, "%Q2", "RELAY_2", "GP7", "External Relay Channel 2");
    for (int i = 3; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), "", QString("GP%1").arg(i + 8), QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("AIN0", "ADC0", "GP26", "Analog channel 0 (12-bit)");
    p.setAnalogPinMapping("AIN1", "ADC1", "GP27", "Analog channel 1 (12-bit)");
    p.setAnalogPinMapping("AIN2", "ADC2", "GP28", "Analog channel 2 (12-bit)");
    p.setAnalogPinMapping("AIN3", "ADC3", "GP29", "Analog channel 3 (12-bit)");

    // Built-in RP2350 PIO Stepper Custom Node
    CustomNodeDefinition stepper;
    stepper.typeId = "RP2350_PIO_Stepper";
    stepper.displayName = "PIO Stepper Driver";
    stepper.category = "RP2350 Peripherals";
    stepper.description = "Deterministic PIO state machine step/dir generator";
    stepper.color = QColor("#E91E63");
    stepper.customOpcode = LogicElements::OP_EXT_CALL;
    stepper.functionId = 1;
    stepper.addInput("StepEnable", DataType::Boolean, false);
    stepper.addInput("Direction", DataType::Boolean, true);
    stepper.addOutput("StepActive", DataType::Boolean);
    CustomPropertyDef prop;
    prop.key = "step_rate_hz";
    prop.label = "Step Rate (Hz)";
    prop.type = "int";
    prop.defaultValue = 5000;
    prop.minVal = 100;
    prop.maxVal = 100000;
    stepper.addProperty(prop);
    p.addCustomNode(stepper);

    return p;
}

BoardProfile BoardProfile::createDefaultAVR()
{
    BoardProfile p("Arduino-Uno-ATmega328P");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 6;
    lim.digitalOutputs = 6;
    lim.analogInputs = 6;
    lim.boolRegs = 32;
    lim.intRegs = 16;
    lim.floats = 16;
    lim.complexRegs = 8;
    lim.workspaceBytes = 512;
    lim.maxAliases = 16;
    lim.timers = 4;
    lim.counters = 2;
    lim.configSlots = 2;
    lim.slotSizeBytes = 512;
    lim.dspFilters = 4;
    lim.nsPerAbstractCycle = 3000;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = false;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 0;
    feat.spiDevices = 0;
    p.setFeatures(feat);

    p.setPinMapping(false, "%I0", "BTN_START", "D2", "Digital Pin 2");
    p.setPinMapping(false, "%I1", "BTN_STOP", "D3", "Digital Pin 3");
    p.setPinMapping(false, "%I2", "LIMIT_SW", "D4", "Digital Pin 4");
    for (int i = 3; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), "", QString("D%1").arg(i + 2), QString("Digital Pin %1").arg(i + 2));
    }

    p.setPinMapping(true, "%Q0", "PIN13_LED", "D13", "Builtin LED (D13)");
    p.setPinMapping(true, "%Q1", "RELAY_OUT", "D8", "Digital Pin 8");
    for (int i = 2; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), "", QString("D%1").arg(i + 7), QString("Digital Pin %1").arg(i + 7));
    }

    p.setAnalogPinMapping("AIN0", "A0", "PC0", "Analog In 0 (PC0)");
    p.setAnalogPinMapping("AIN1", "A1", "PC1", "Analog In 1 (PC1)");
    p.setAnalogPinMapping("AIN2", "A2", "PC2", "Analog In 2 (PC2)");
    p.setAnalogPinMapping("AIN3", "A3", "PC3", "Analog In 3 (PC3)");
    p.setAnalogPinMapping("AIN4", "A4", "PC4", "Analog In 4 (PC4)");
    p.setAnalogPinMapping("AIN5", "A5", "PC5", "Analog In 5 (PC5)");

    // Built-in AVR Custom Nodes
    CustomNodeDefinition pwmAvr;
    pwmAvr.typeId = "HardwarePWM";
    pwmAvr.displayName = "Hardware PWM";
    pwmAvr.category = "AVR Peripherals";
    pwmAvr.description = "ATmega328P 8-bit timer hardware PWM output.";
    pwmAvr.color = QColor("#5E35B1");
    pwmAvr.customOpcode = LogicElements::OP_EXT_CALL;
    pwmAvr.functionId = 20;
    pwmAvr.cFunction = "bsp_avr_pwm_write";
    pwmAvr.addInput("Duty", DataType::Integer, 128);
    pwmAvr.addOutput("Active", DataType::Boolean);
    p.addCustomNode(pwmAvr);

    return p;
}

BoardProfile BoardProfile::createDefaultSimulator()
{
    BoardProfile p("Desktop-Simulator-HAL");
    p.setFirmwareVersion("2.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 64;
    lim.digitalOutputs = 64;
    lim.analogInputs = 16;
    lim.boolRegs = 256;
    lim.intRegs = 64;
    lim.floats = 128;
    lim.timers = 32;
    lim.counters = 16;
    lim.configSlots = 4;
    lim.slotSizeBytes = 4096;
    lim.complexRegs = 64;
    lim.workspaceBytes = 4096;
    lim.maxAliases = 32;
    lim.nsPerAbstractCycle = 50;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    for (int i = 0; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%I%1").arg(i), "", QString("SIM_IN%1").arg(i), QString("Simulated Input %1").arg(i));
    }
    for (int i = 0; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%Q%1").arg(i), "", QString("SIM_OUT%1").arg(i), QString("Simulated Output %1").arg(i));
    }
    for (int i = 0; i < lim.analogInputs; ++i) {
        p.setAnalogPinMapping(QString("AIN%1").arg(i), "", QString("SIM_AIN%1").arg(i), QString("Simulated Analog Input %1").arg(i));
    }
    for (int i = 0; i < lim.analogOutputs; ++i) {
        p.setAnalogPinMapping(QString("AOUT%1").arg(i), "", QString("SIM_AOUT%1").arg(i), QString("Simulated Analog Output %1").arg(i));
    }

    // Built-in Simulator Custom Nodes
    CustomNodeDefinition sig;
    sig.typeId = "SignalGenerator";
    sig.displayName = "Signal Generator";
    sig.category = "Simulator Peripherals";
    sig.description = "Virtual waveform signal generator for testing and simulation.";
    sig.color = QColor("#00897B");
    sig.customOpcode = LogicElements::OP_EXT_CALL;
    sig.functionId = 30;
    sig.cFunction = "sim_signal_gen";
    sig.addInput("Enable", DataType::Boolean);
    sig.addInput("Frequency", DataType::Float, 5.0);
    sig.addOutput("Waveform", DataType::Float);
    p.addCustomNode(sig);

    return p;
}

BoardProfile BoardProfile::createDefaultRPiZero()
{
    BoardProfile p("RPi_Zero_W_BareMetal");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(3);

    BoardLimits lim;
    lim.digitalInputs = 8;
    lim.digitalOutputs = 8;
    lim.analogInputs = 4;
    lim.analogOutputs = 4;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 128;
    lim.complexRegs = 32;
    lim.workspaceBytes = 65536;
    lim.configSlots = 4;
    lim.slotSizeBytes = 16384;
    lim.nsPerAbstractCycle = 50; // ARM1176JZF-S @ 1 GHz with VFPv2 hardware float
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.fpu = true;
    feat.i2cDevices = 1;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    // Digital Inputs
    p.setPinMapping("%I0", "DIN_0", "P_IN0", "GPIO 17 (Header Pin 11)");
    p.setPinMapping("%I1", "DIN_1", "P_IN1", "GPIO 27 (Header Pin 13)");
    p.setPinMapping("%I2", "DIN_2", "P_IN2", "GPIO 22 (Header Pin 15)");
    p.setPinMapping("%I3", "DIN_3", "P_IN3", "GPIO 23 (Header Pin 16)");
    p.setPinMapping("%I4", "DIN_4", "P_IN4", "GPIO 24 (Header Pin 18)");
    p.setPinMapping("%I5", "DIN_5", "P_IN5", "GPIO 25 (Header Pin 22)");
    p.setPinMapping("%I6", "DIN_6", "P_IN6", "GPIO 5 (Header Pin 29)");
    p.setPinMapping("%I7", "DIN_7", "P_IN7", "GPIO 6 (Header Pin 31)");

    // Digital Outputs
    p.setPinMapping("%Q0", "ACT_LED", "P_OUT0", "Onboard Green ACT LED (GPIO 47) + GPIO 18 (Pin 12)");
    p.setPinMapping("%Q1", "DOUT_1", "P_OUT1", "GPIO 12 (Header Pin 32)");
    p.setPinMapping("%Q2", "DOUT_2", "P_OUT2", "GPIO 13 (Header Pin 33)");
    p.setPinMapping("%Q3", "DOUT_3", "P_OUT3", "GPIO 16 (Header Pin 36)");
    p.setPinMapping("%Q4", "DOUT_4", "P_OUT4", "GPIO 19 (Header Pin 35)");
    p.setPinMapping("%Q5", "DOUT_5", "P_OUT5", "GPIO 20 (Header Pin 38)");
    p.setPinMapping("%Q6", "DOUT_6", "P_OUT6", "GPIO 21 (Header Pin 40)");
    p.setPinMapping("%Q7", "DOUT_7", "P_OUT7", "GPIO 26 (Header Pin 37)");

    // Analog Inputs
    p.setAnalogPinMapping("%AIN0", "ADC0", "P_AIN0", "Virtual / SPI ADC Channel 0");
    p.setAnalogPinMapping("%AIN1", "ADC1", "P_AIN1", "Virtual / SPI ADC Channel 1");
    p.setAnalogPinMapping("%AIN2", "ADC2", "P_AIN2", "Virtual / SPI ADC Channel 2");
    p.setAnalogPinMapping("%AIN3", "ADC3", "P_AIN3", "Virtual / SPI ADC Channel 3");

    // Custom Nodes
    CustomNodeDefinition sqrtNode;
    sqrtNode.typeId = "BCM2835_VFP_Sqrt";
    sqrtNode.displayName = "VFPv2 HW Sqrt";
    sqrtNode.category = "BCM2835 Hardware";
    sqrtNode.description = "ARM1176JZF-S VFPv2 hardware square root (VSQRT.F32)";
    sqrtNode.functionId = 129;
    sqrtNode.addInput("In", DataType::Float, 0.0);
    sqrtNode.addOutput("Out", DataType::Float);
    p.addCustomNode(sqrtNode);

    return p;
}

bool BoardProfile::validateCircuit(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                                   int timersUsed, int countersUsed, int bytecodeSize,
                                   bool usesProtection, bool usesSerialBus, QStringList& errors,
                                   int ainUsed, bool usesDsp, int dspFiltersUsed,
                                   int complexRegsUsed, int intRegsUsed, int ramWorkspaceBytesUsed,
                                   bool usesComplex, int scanRateHz, uint32_t abstractCycles,
                                   uint16_t safetyMarginPct) const
{
    errors.clear();
    if (dinUsed > m_limits.digitalInputs) {
        errors.append(QString("Digital Inputs exceed limit: %1 used, %2 max allowed on %3")
                      .arg(dinUsed).arg(m_limits.digitalInputs).arg(m_name));
    }
    if (doutUsed > m_limits.digitalOutputs) {
        errors.append(QString("Digital Outputs exceed limit: %1 used, %2 max allowed on %3")
                      .arg(doutUsed).arg(m_limits.digitalOutputs).arg(m_name));
    }
    if (ainUsed > m_limits.analogInputs) {
        errors.append(QString("Analog Inputs exceed limit: %1 used, %2 max allowed on %3")
                      .arg(ainUsed).arg(m_limits.analogInputs).arg(m_name));
    }
    // Architectural Wire-Format Limits (internal registers %M, %R, %I, %C are dynamic within RAM)
    if (boolRegsUsed > LogicElements::LE_ARCH_MAX_BOOL_REGS) {
        errors.append(QString("Boolean Registers (%M) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(boolRegsUsed).arg(LogicElements::LE_ARCH_MAX_BOOL_REGS));
    }
    if (intRegsUsed > LogicElements::LE_ARCH_MAX_INT_REGS) {
        errors.append(QString("Integer Registers (%I) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(intRegsUsed).arg(LogicElements::LE_ARCH_MAX_INT_REGS));
    }
    if (floatsUsed > LogicElements::LE_ARCH_MAX_FLOATS) {
        errors.append(QString("Float Registers (%R) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(floatsUsed).arg(LogicElements::LE_ARCH_MAX_FLOATS));
    }
    if (complexRegsUsed > LogicElements::LE_ARCH_MAX_COMPLEX) {
        errors.append(QString("Complex Registers (%C) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(complexRegsUsed).arg(LogicElements::LE_ARCH_MAX_COMPLEX));
    }
    // Note: Timers and Counters are state structures allocated dynamically in the RAM workspace (state image),
    // bounded by ramWorkspaceBytesUsed <= limits.workspaceBytes, rather than an arbitrary hardware peripheral limit.
    if (dspFiltersUsed > m_limits.dspFilters) {
        errors.append(QString("DSP Filters exceed limit: %1 used, %2 max allowed on %3")
                      .arg(dspFiltersUsed).arg(m_limits.dspFilters).arg(m_name));
    }
    if (bytecodeSize > m_limits.slotSizeBytes) {
        errors.append(QString("Bytecode size (%1 bytes) exceeds flash slot capacity (%2 bytes) on %3")
                      .arg(bytecodeSize).arg(m_limits.slotSizeBytes).arg(m_name));
    }
    if (ramWorkspaceBytesUsed > m_limits.workspaceBytes) {
        errors.append(QString("Circuit requires %1 bytes of RAM (RAM Workspace usage exceeds budget %2 bytes) on %3")
                      .arg(ramWorkspaceBytesUsed).arg(m_limits.workspaceBytes).arg(m_name));
    }
    if (usesProtection && !m_features.protection) {
        errors.append(QString("Circuit uses Protection & Control relay elements (Diff87/Dist21/Phasor), which are DISABLED on %1")
                      .arg(m_name));
    }
    if (usesSerialBus && !m_features.serialBus) {
        errors.append(QString("Circuit uses I2C/SPI Serial Bus elements, which are DISABLED on %1")
                      .arg(m_name));
    }
    if (usesDsp && !m_features.dsp) {
        errors.append(QString("Circuit uses Digital Signal Processing (DSP) elements (Filters/Slew/RMS), which are DISABLED on %1")
                      .arg(m_name));
    }
    if (usesComplex && !m_features.complex) {
        errors.append(QString("Circuit uses Complex Math elements (Phasor/Rect2Polar/Polar2Rect), which are DISABLED on %1")
                      .arg(m_name));
    }
    if (ainUsed > 0 && !m_features.analog) {
        errors.append(QString("Circuit uses Analog Inputs, which are DISABLED on %1")
                      .arg(m_name));
    }

    // Deterministic Timing Budget Check
    if (scanRateHz > 0 && abstractCycles > 0 && m_limits.nsPerAbstractCycle > 0) {
        double estUs = m_limits.estimateScanTimeUs(abstractCycles, safetyMarginPct);
        double periodUs = 1000000.0 / (double)scanRateHz;
        if (estUs > periodUs) {
            double maxHz = m_limits.maxAchievableRateHz(abstractCycles, safetyMarginPct);
            errors.append(QString("Declared scan rate %1 Hz (period %2 µs) exceeds estimated execution time %3 µs on %4. Lower scan_rate_hz to at most %5 Hz.")
                          .arg(scanRateHz).arg(periodUs, 0, 'f', 1).arg(estUs, 0, 'f', 1).arg(m_name).arg(static_cast<int>(maxHz)));
        }
    }

    return errors.isEmpty();
}

QString BoardProfile::defaultConfigsDirectory()
{
    return AppSettings::configsDirectory();
}

QString BoardProfile::userConfigsDirectory()
{
    AppSettings::ensureDirectoriesAndMigrate();
    QString dir = AppSettings::value("boardConfigsDir", defaultConfigsDirectory()).toString();
    if (dir.isEmpty() || dir.contains("Documents/LogicElements", Qt::CaseInsensitive) || dir.contains("Documents\\LogicElements", Qt::CaseInsensitive) || dir.contains("LogicElements/Configs", Qt::CaseInsensitive) || dir.contains("LogicElements\\Configs", Qt::CaseInsensitive)) {
        dir = defaultConfigsDirectory();
        AppSettings::setValue("boardConfigsDir", dir);
    }
    QDir().mkpath(dir);
    return dir;
}

void BoardProfile::setUserConfigsDirectory(const QString& path)
{
    AppSettings::setValue("boardConfigsDir", path);
    QDir().mkpath(path);
}

QMap<QString, BoardProfile> BoardProfile::loadUserConfigs(const QString& dirPath)
{
    QString dir = dirPath.isEmpty() ? userConfigsDirectory() : dirPath;
    QMap<QString, BoardProfile> profiles;

    auto scanDir = [&](const QString& scanPath, auto& self) -> void {
        QDir configDir(scanPath);
        if (!configDir.exists()) return;

        QStringList filters;
        filters << "*.leconfig" << "*.json";
        for (const QFileInfo& fi : configDir.entryInfoList(filters, QDir::Files, QDir::Name)) {
            BoardProfile p;
            if (p.loadFromFile(fi.absoluteFilePath())) {
                QString key = p.name().trimmed().isEmpty() ? fi.baseName() : p.name().trimmed();
                profiles[key] = p;
            }
        }

        for (const QFileInfo& subDir : configDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            self(subDir.absoluteFilePath(), self);
        }
    };

    scanDir(dir, scanDir);

    // If loading default user configs, also discover standard board profiles from LogicElements/ports and examples
    if (dirPath.isEmpty()) {
        QString appDir = QCoreApplication::applicationDirPath();
        QStringList searchBases = {
            QDir(appDir).filePath("../../LogicElements/ports"),
            QDir(appDir).filePath("../../LogicElements/examples"),
            QDir(appDir).filePath("../../LogicElements-RPiZero/profiles"),
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/ports",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/examples",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements-RPiZero/profiles"
        };
        for (const QString& base : searchBases) {
            scanDir(base, scanDir);
        }
    }

    return profiles;
}

bool BoardProfile::saveUserConfig(const BoardProfile& profile, const QString& fileName, const QString& dirPath)
{
    QString dir = dirPath.isEmpty() ? userConfigsDirectory() : dirPath;
    QDir().mkpath(dir);
    QString fname = fileName;
    if (fname.isEmpty()) {
        fname = profile.name().trimmed();
        if (fname.isEmpty()) fname = "MyBoard";
        fname.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
        fname += ".leconfig";
    }
    if (!fname.endsWith(".leconfig", Qt::CaseInsensitive) && !fname.endsWith(".json", Qt::CaseInsensitive)) {
        fname += ".leconfig";
    }
    QString fullPath = QDir(dir).filePath(fname);
    return profile.saveToFile(fullPath);
}

