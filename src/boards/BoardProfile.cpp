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

// Pin mapping, address normalization, alias resolution, debounce, and pin modes
// are decomposed into BoardProfile_Pins.cpp.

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
    prof.setPlatformName(prof.name());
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

    // The board can't send its names, its speed, or its number of analog outputs. A config for it can have them.
    BoardProfile known;
    const bool isKnown = findByName(prof.name(), known);
    if (isKnown) lim.nsPerAbstractCycle = known.limits().nsPerAbstractCycle;
    lim.analogOutputs = isKnown ? known.limits().analogOutputs : 2;

    BoardFeatures feat;
    feat.protection = (caps.feature_flags & LogicElements::CAP_PROTECTION) != 0;
    feat.serialBus = (caps.feature_flags & LogicElements::CAP_SERIAL_BUS) != 0;
    feat.dsp = (caps.feature_flags & LogicElements::CAP_DSP) != 0;
    feat.complex = (caps.feature_flags & LogicElements::CAP_COMPLEX) != 0;
    feat.analog = (caps.feature_flags & LogicElements::CAP_ANALOG) != 0;
    feat.fpu = (caps.feature_flags & LogicElements::CAP_FPU) != 0 || (caps.max_floats > 0);
    feat.eventRecorder = (caps.feature_flags & LogicElements::CAP_EVENT_REC) != 0;
    feat.ser = (caps.feature_flags & LogicElements::CAP_SER) != 0;
    feat.safeOutputs = (caps.feature_flags & LogicElements::CAP_SAFE_OUTPUTS) != 0;
    prof.setFeatures(feat);

    prof.setLimits(lim);

    const auto name = [&](PinKind kind, int index, const char* prefix) {
        const QString alias = isKnown ? known.getPinAlias(pinAddress(kind, index)) : QString();
        return alias.isEmpty() ? QLatin1String(prefix) + QString::number(index) : alias;
    };
    for (int i = 0; i < lim.digitalInputs; ++i) {
        prof.setPinMapping(false, pinAddress(PinKind::DigitalInput, i), name(PinKind::DigitalInput, i, "IN"), QString("P_IN%1").arg(i));
    }
    for (int i = 0; i < lim.digitalOutputs; ++i) {
        prof.setPinMapping(true, pinAddress(PinKind::DigitalOutput, i), name(PinKind::DigitalOutput, i, "OUT"), QString("P_OUT%1").arg(i));
    }
    for (int i = 0; i < lim.analogInputs; ++i) {
        prof.setAnalogPinMapping(pinAddress(PinKind::AnalogInput, i), name(PinKind::AnalogInput, i, "AIN"), QString("P_AIN%1").arg(i));
    }
    for (int i = 0; i < lim.analogOutputs; ++i) {
        prof.setAnalogPinMapping(pinAddress(PinKind::AnalogOutput, i), name(PinKind::AnalogOutput, i, "AOUT"), QString("P_AOUT%1").arg(i));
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
                                   uint16_t safetyMarginPct, int aoutUsed) const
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
    if (aoutUsed > m_limits.analogOutputs) {
        errors.append(QString("Analog Outputs exceed limit: %1 used, %2 max allowed on %3")
                      .arg(aoutUsed).arg(m_limits.analogOutputs).arg(m_name));
    }
    // Architectural Wire-Format Limits (internal registers %B, %F, %N, %C are dynamic within RAM)
    if (boolRegsUsed > LogicElements::LE_ARCH_MAX_BOOL_REGS) {
        errors.append(QString("Boolean Registers (%B) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(boolRegsUsed).arg(LogicElements::LE_ARCH_MAX_BOOL_REGS));
    }
    if (intRegsUsed > LogicElements::LE_ARCH_MAX_INT_REGS) {
        errors.append(QString("Integer Registers (%N) exceed architectural wire-format limit: %1 used, %2 max allowed")
                      .arg(intRegsUsed).arg(LogicElements::LE_ARCH_MAX_INT_REGS));
    }
    if (floatsUsed > LogicElements::LE_ARCH_MAX_FLOATS) {
        errors.append(QString("Float Registers (%F) exceed architectural wire-format limit: %1 used, %2 max allowed")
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
            errors.append(QString("Declared scan rate %1 Hz is too fast for %4: the period is %2 µs, and the estimated execution time is %3 µs. Lower scan_rate_hz to at most %5 Hz.")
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
        // The repositories sit next to this one. The program is two or three levels below
        // their common folder, depending on the output folder (x64/Release or Release).
        const QDir appDir(QCoreApplication::applicationDirPath());
        for (const char* parent : {"../../", "../../../"}) {
            for (const char* base : {"LogicElements/ports", "LogicElements/examples", "LogicElements-RPiZero/profiles",
                                     "LogicElements-STM32F746G-DISCO/profiles", "LogicElements-Pico2W/profiles"}) {
                scanDir(QDir::cleanPath(appDir.filePath(QString(parent) + base)), scanDir);
            }
        }
    }

    return profiles;
}

bool BoardProfile::findByName(const QString& name, BoardProfile& found)
{
    const QString wanted = name.trimmed();
    if (wanted.isEmpty()) return false;
    for (const auto& profiles : {loadUserConfigs(), builtinProfiles()}) {
        if (profiles.contains(wanted)) {
            found = profiles[wanted];
            return true;
        }
        for (auto it = profiles.begin(); it != profiles.end(); ++it) {
            if (it.key().compare(wanted, Qt::CaseInsensitive) == 0 || it.value().name().compare(wanted, Qt::CaseInsensitive) == 0) {
                found = it.value();
                return true;
            }
        }
    }
    return false;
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

