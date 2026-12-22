#pragma once

#include "../Common.h"
#include "../nodes/CustomNodeDefinition.h"
#include <QtCore/QString>
#include <QtCore/QMap>
#include <QtCore/QStringList>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonDocument>

struct BoardLimits {
    int digitalInputs = 16;
    int digitalOutputs = 16;
    int analogInputs = 16;
    int analogOutputs = 16;
    int boolRegs = 128;
    int intRegs = 64;
    int floats = 64;
    int complexRegs = 64;
    int timers = 16;
    int counters = 8;
    int configSlots = 3;
    int slotSizeBytes = 2048;
    int nvramTotalBytes = 16384; // Storage for kept values (LE_NVRAM_TOTAL_BYTES)
    int nvramBlockSize = 4096;   // Its erase sector (LE_NVRAM_BLOCK_SIZE)
    int activeSlot = 0;            // Live-board: currently active config slot (never an upload target)
    int dspFilters = 16;
    int workspaceBytes = 4096;
    int maxAliases = 32;
    uint32_t nsPerAbstractCycle = 600; // Calibrated nanoseconds per abstract cycle cost model

    double estimateScanTimeUs(uint32_t abstractCycles, uint16_t safetyMarginPct = 150) const {
        if (nsPerAbstractCycle == 0 || abstractCycles == 0) return 0.0;
        return (double)abstractCycles * (double)nsPerAbstractCycle * ((double)safetyMarginPct / 100.0) / 1000.0;
    }

    double maxAchievableRateHz(uint32_t abstractCycles, uint16_t safetyMarginPct = 150) const {
        double estUs = estimateScanTimeUs(abstractCycles, safetyMarginPct);
        if (estUs <= 0.0) return 0.0;
        return 1000000.0 / estUs;
    }
};

struct BoardFeatures {
    bool protection = true;
    bool serialBus = true;
    bool dsp = true;
    bool complex = true;
    bool analog = true;
    bool fpu = true;
    bool eventRecorder = true;
    bool ser = true; // lists the changes of signals. Only a connected board can say no.
    bool safeOutputs = true; // outputs take their safe values when the program stops
    int i2cDevices = 4;
    int spiDevices = 4;
};

struct PinInfo {
    QString address; // "%DIN0", "%DOUT0", "%AIN0", "%AOUT0"
    QString alias;   // What the pin is called: the name that the project gives it, or else the one from the board
    QString boardAlias; // "ESTOP", "OUT0", the name from the board
    QString pin;     // "PC13", "PA5", "PA0"
    QString desc;    // "Emergency Stop Contact"
    QString mode;    // Hardware configuration set by board designer: "Pull-Up", "Pull-Down", "Floating", "Push-Pull", "Open-Drain"
    int debounceMs = 20; // Input debounce time in ms set by circuit designer in Project Settings
    int boardDebounceMs = 20; // The one from the board
};

enum class PinKind { DigitalInput, DigitalOutput, AnalogInput, AnalogOutput };

class BoardProfile {
public:
    BoardProfile();
    explicit BoardProfile(const QString& name);

    QString name() const { return m_name; }
    void setName(const QString& name) { m_name = name; }

    /** What the firmware of this board calls itself, if the config says so. */
    QString platformName() const { return m_platformName; }
    void setPlatformName(const QString& name) { m_platformName = name; }

    QString targetArch() const {
        if (m_name.contains("STM32", Qt::CaseInsensitive)) return "STM32";
        if (m_name.contains("RP2040", Qt::CaseInsensitive)) return "RP2040";
        if (m_name.contains("AVR", Qt::CaseInsensitive)) return "AVR";
        return "Generic";
    }

    QString firmwareVersion() const { return m_firmwareVersion; }
    void setFirmwareVersion(const QString& ver) { m_firmwareVersion = ver; }

    int protocolVersion() const { return m_protocolVersion; }
    void setProtocolVersion(int ver) { m_protocolVersion = ver; }

    BoardLimits limits() const { return m_limits; }
    void setLimits(const BoardLimits& limits) { m_limits = limits; }

    BoardFeatures features() const { return m_features; }
    void setFeatures(const BoardFeatures& features) { m_features = features; }

    int workspaceBytes() const { return m_limits.workspaceBytes; }
    void setWorkspaceBytes(int bytes) { m_limits.workspaceBytes = bytes; }

    // Live-board: index of the currently active config slot (never a valid upload target).
    int activeSlot() const { return m_limits.activeSlot; }
    void setActiveSlot(int slot) { m_limits.activeSlot = slot; }

    bool supportsComplex() const { return m_features.complex; }
    void setSupportsComplex(bool s) { m_features.complex = s; }

    bool supportsAnalog() const { return m_features.analog; }
    void setSupportsAnalog(bool s) { m_features.analog = s; }

    const QMap<QString, PinInfo>& inputPins() const { return m_inputPins; }
    const QMap<QString, PinInfo>& outputPins() const { return m_outputPins; }
    const QMap<QString, PinInfo>& analogPins() const { return m_analogPins; }
    const QMap<QString, PinInfo>& analogOutputPins() const { return m_analogOutputPins; }

    void setPinMapping(bool isOutput, const QString& address, const QString& alias, const QString& pin, const QString& desc = "", const QString& mode = "", int debounceMs = 20);
    void setAnalogPinMapping(const QString& address, const QString& alias, const QString& pin, const QString& desc = "");
    static QString normalizeAddressKey(const QString& addr);
    PinInfo getPinInfo(const QString& addressOrAlias) const;
    QString resolvePinAlias(const QString& aliasOrAddr) const;
    QString getPinAlias(const QString& addr) const;
    /// Give a pin another name than the board does. An empty one brings back the name from the board.
    void setPinAlias(const QString& addr, const QString& alias);
    void setPinDebounce(const QString& addr, int debounceMs);
    int getPinDebounce(const QString& addr) const;
    void setPinMode(const QString& addr, const QString& mode);
    QString getPinMode(const QString& addr) const;

    // The pins of the board by number
    static QString pinAddress(PinKind kind, int index);
    static QString pinLabel(PinKind kind, int index); // "Input 4"
    static bool parsePinAddress(const QString& addr, PinKind* kind, int* index);
    int pinCount(PinKind kind) const;
    bool hasPin(const QString& addr) const;
    /// What people see: the name of the pin, or its label if it has none.
    QString pinName(PinKind kind, int index) const;

    // What the project changes about the pins. The rest comes from the board.
    QMap<QString, QString> nameOverrides() const;
    QMap<QString, int> debounceOverrides() const;
    /// Pins that this board doesn't have are left out.
    void applyOverrides(const QMap<QString, QString>& names, const QMap<QString, int>& debounces);
    /// The board as it comes, without anything from the project.
    BoardProfile withoutOverrides() const;
    /// Say what the board calls a pin, without changing what the project calls it.
    void setBoardAlias(const QString& addr, const QString& alias);
    void setBoardDebounce(const QString& addr, int debounceMs);

    bool loadFromFile(const QString& filePath);
    bool saveToFile(const QString& filePath) const;
    bool loadFromJson(const QJsonObject& root);
    static BoardProfile fromJson(const QJsonObject& root) {
        BoardProfile p;
        p.loadFromJson(root);
        return p;
    }
    QJsonObject toJson() const;

    static BoardProfile fromCapsPayload(const LogicElements::CapsPayload& caps);

    // Standard Reference Profiles
    static QMap<QString, BoardProfile> builtinProfiles();
    static BoardProfile createDefaultSTM32();
    static BoardProfile createDefaultSTM32F746();
    static BoardProfile createDefaultRP2040();
    static BoardProfile createDefaultRP2350();
    static BoardProfile createDefaultRPiZero();
    static BoardProfile createDefaultAVR();
    static BoardProfile createDefaultSimulator();
    /// No product: stands for a relay with 32 analog inputs
    static BoardProfile createDefaultGenericRelay();

    // User Board Configs Directory Management
    static QString defaultConfigsDirectory();
    static QString userConfigsDirectory();
    static void setUserConfigsDirectory(const QString& path);
    static QMap<QString, BoardProfile> loadUserConfigs(const QString& dirPath = QString());
    /// The config or built-in board with this name
    static bool findByName(const QString& name, BoardProfile& found);
    static bool saveUserConfig(const BoardProfile& profile, const QString& fileName = QString(), const QString& dirPath = QString());

    // Circuit capacity check
    bool validateCircuit(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                         int timersUsed, int countersUsed, int bytecodeSize,
                         bool usesProtection, bool usesSerialBus, QStringList& errors,
                         int ainUsed = 0, bool usesDsp = false, int dspFiltersUsed = 0,
                         int complexRegsUsed = 0, int intRegsUsed = 0, int ramWorkspaceBytesUsed = 0,
                         bool usesComplex = false, int scanRateHz = 0, uint32_t abstractCycles = 0,
                         uint16_t safetyMarginPct = 150, int aoutUsed = 0) const;

    // Board Designer Custom Nodes
    const QList<CustomNodeDefinition>& customNodes() const { return m_customNodes; }
    void addCustomNode(const CustomNodeDefinition& node);
    void removeCustomNode(const QString& typeId);
    void clearCustomNodes();
    const CustomNodeDefinition* findCustomNode(const QString& typeId) const;
    bool hasCustomNode(const QString& typeId) const;
    void setCustomNodes(const QList<CustomNodeDefinition>& nodes) { m_customNodes = nodes; }

private:
    PinInfo* findPin(const QString& addr);

    QString m_name;
    QString m_platformName;
    QString m_firmwareVersion;
    int m_protocolVersion;
    BoardLimits m_limits;
    BoardFeatures m_features;
    QMap<QString, PinInfo> m_inputPins;
    QMap<QString, PinInfo> m_outputPins;
    QMap<QString, PinInfo> m_analogPins;
    QMap<QString, PinInfo> m_analogOutputPins;
    QList<CustomNodeDefinition> m_customNodes;
};
