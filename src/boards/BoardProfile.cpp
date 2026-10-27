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


// BoardProfile JSON and file serialization implementations (loadFromFile, saveToFile, loadFromJson, toJson)
// are decomposed into BoardProfile_Serialization.cpp.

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

// NOTE: Built-in board profiles (createDefaultSTM32, createDefaultSTM32F746, createDefaultRP2040,
// createDefaultRP2350, createDefaultAVR, createDefaultSimulator, createDefaultRPiZero, builtinProfiles)
// are implemented in DefaultBoardProfiles.cpp.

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
            errors.append(QString("Declared scan rate %1 Hz (period %2 Âµs) exceeds estimated execution time %3 Âµs on %4. Lower scan_rate_hz to at most %5 Hz.")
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
            QDir(appDir).filePath("../../LogicElements-STM32F746G-DISCO/profiles"),
            QDir(appDir).filePath("../../LogicElements-Pico2W/profiles"),
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/ports",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/examples",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements-RPiZero/profiles",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements-STM32F746G-DISCO/profiles",
            "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements-Pico2W/profiles"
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

