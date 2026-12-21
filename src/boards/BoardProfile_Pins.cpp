#include "stdafx.h"
#include "BoardProfile.h"
#include <QtCore/QHash>
#include <QtCore/QRegularExpression>

void BoardProfile::setPinMapping(bool isOutput, const QString& address, const QString& alias, const QString& pin, const QString& desc, const QString& mode, int debounceMs)
{
    QString norm = normalizeAddressKey(address);
    PinInfo info;
    info.address = norm;
    info.alias = info.boardAlias = alias;
    info.pin = pin;
    info.desc = desc;
    info.mode = mode.isEmpty() ? (isOutput ? "Push-Pull" : "Pull-Up") : mode;
    info.debounceMs = info.boardDebounceMs = debounceMs;

    if (isOutput) {
        m_outputPins[norm] = info;
    } else {
        m_inputPins[norm] = info;
    }
}

QString BoardProfile::normalizeAddressKey(const QString& addr)
{
    // The names of the library: %DIN3, %DOUT3, %AIN3, %AOUT3, and %B3, %N3, %F3, %C3 for registers.
    // Older projects and boards wrote %I3, IN3, Input 3, %Q3, OUT3, AIN3, %AI3, %AQ3, %M3, or %R3.
    static const QRegularExpression pin(R"(^\s*%*\s*(ANALOG OUT|ANALOG IN|ANALOG|OUTPUT|INPUT|DOUT|AOUT|DIN|AIN|OUT|DO|DI|IN|AI|AO|AQ|I|Q)\s*\[?\s*(\d+)\s*\]?(\s.*)?$)",
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reg(R"(^\s*%\s*(M|R|B|N|F|C)\s*\[?\s*(\d+)\s*\]?\s*$)", QRegularExpression::CaseInsensitiveOption);
    static const QHash<QString, QString> names{
        {"INPUT", "%DIN"}, {"DIN", "%DIN"}, {"DI", "%DIN"}, {"IN", "%DIN"}, {"I", "%DIN"},
        {"OUTPUT", "%DOUT"}, {"DOUT", "%DOUT"}, {"DO", "%DOUT"}, {"OUT", "%DOUT"}, {"Q", "%DOUT"},
        {"ANALOG IN", "%AIN"}, {"ANALOG", "%AIN"}, {"AIN", "%AIN"}, {"AI", "%AIN"},
        {"ANALOG OUT", "%AOUT"}, {"AOUT", "%AOUT"}, {"AO", "%AOUT"}, {"AQ", "%AOUT"},
        {"M", "%B"}, {"B", "%B"}, {"N", "%N"}, {"R", "%F"}, {"F", "%F"}, {"C", "%C"}};
    for (const QRegularExpression* each : {&pin, &reg}) {
        const auto match = each->match(addr);
        if (match.hasMatch()) return names.value(match.captured(1).toUpper()) + QString::number(match.captured(2).toInt());
    }
    return addr.trimmed();
}

PinInfo* BoardProfile::findPin(const QString& addr)
{
    const QString norm = normalizeAddressKey(addr);
    for (QMap<QString, PinInfo>* pins : {&m_inputPins, &m_outputPins, &m_analogPins, &m_analogOutputPins}) {
        for (const QString& key : {norm, addr}) {
            const auto it = pins->find(key);
            if (it != pins->end()) return &it.value();
        }
    }
    // A pin that the config doesn't describe
    PinKind kind;
    int index = 0;
    if (!parsePinAddress(addr, &kind, &index)) return nullptr;
    PinInfo info;
    info.address = norm;
    if (kind == PinKind::DigitalInput) info.mode = "Pull-Up";
    if (kind == PinKind::DigitalOutput) info.mode = "Push-Pull";
    QMap<QString, PinInfo>& pins = kind == PinKind::DigitalInput    ? m_inputPins
                                   : kind == PinKind::DigitalOutput ? m_outputPins
                                   : kind == PinKind::AnalogInput   ? m_analogPins
                                                                    : m_analogOutputPins;
    return &pins.insert(norm, info).value();
}

void BoardProfile::setPinAlias(const QString& addr, const QString& alias)
{
    if (PinInfo* pin = findPin(addr)) pin->alias = alias.trimmed().isEmpty() ? pin->boardAlias : alias;
}

void BoardProfile::setBoardAlias(const QString& addr, const QString& alias)
{
    PinInfo* pin = findPin(addr);
    if (!pin) return;
    const bool overridden = pin->alias != pin->boardAlias;
    pin->boardAlias = alias;
    if (!overridden) pin->alias = alias;
}

void BoardProfile::setBoardDebounce(const QString& addr, int debounceMs)
{
    if (PinInfo* pin = hasPin(addr) ? findPin(addr) : nullptr) pin->boardDebounceMs = pin->debounceMs = debounceMs;
}

QString BoardProfile::pinAddress(PinKind kind, int index)
{
    static const char* const prefixes[] = {"%DIN", "%DOUT", "%AIN", "%AOUT"};
    return QLatin1String(prefixes[static_cast<int>(kind)]) + QString::number(index);
}

QString BoardProfile::pinLabel(PinKind kind, int index)
{
    static const char* const labels[] = {"Input ", "Output ", "Analog In ", "Analog Out "};
    return QLatin1String(labels[static_cast<int>(kind)]) + QString::number(index);
}

bool BoardProfile::parsePinAddress(const QString& addr, PinKind* kind, int* index)
{
    const QString norm = normalizeAddressKey(addr).toUpper();
    for (PinKind each : {PinKind::DigitalInput, PinKind::DigitalOutput, PinKind::AnalogInput, PinKind::AnalogOutput}) {
        const QString prefix = pinAddress(each, 0).chopped(1);
        if (!norm.startsWith(prefix)) continue;
        bool number = false;
        const int value = norm.mid(prefix.size()).toInt(&number);
        if (!number || value < 0) continue;
        *kind = each;
        *index = value;
        return true;
    }
    return false;
}

int BoardProfile::pinCount(PinKind kind) const
{
    switch (kind) {
    case PinKind::DigitalInput: return m_limits.digitalInputs;
    case PinKind::DigitalOutput: return m_limits.digitalOutputs;
    case PinKind::AnalogInput: return m_limits.analogInputs;
    case PinKind::AnalogOutput: return m_limits.analogOutputs;
    }
    return 0;
}

bool BoardProfile::hasPin(const QString& addr) const
{
    PinKind kind;
    int index = 0;
    return parsePinAddress(addr, &kind, &index) && index < pinCount(kind);
}

QString BoardProfile::pinName(PinKind kind, int index) const
{
    const QString name = getPinAlias(pinAddress(kind, index)).trimmed();
    return name.isEmpty() ? pinLabel(kind, index) : name;
}

QMap<QString, QString> BoardProfile::nameOverrides() const
{
    QMap<QString, QString> names;
    for (const auto* pins : {&m_inputPins, &m_outputPins, &m_analogPins, &m_analogOutputPins}) {
        for (const PinInfo& pin : *pins) {
            if (pin.alias != pin.boardAlias) names[normalizeAddressKey(pin.address)] = pin.alias;
        }
    }
    return names;
}

QMap<QString, int> BoardProfile::debounceOverrides() const
{
    QMap<QString, int> debounces;
    for (const PinInfo& pin : m_inputPins) {
        if (pin.debounceMs != pin.boardDebounceMs) debounces[normalizeAddressKey(pin.address)] = pin.debounceMs;
    }
    return debounces;
}

void BoardProfile::applyOverrides(const QMap<QString, QString>& names, const QMap<QString, int>& debounces)
{
    for (auto it = names.begin(); it != names.end(); ++it) {
        if (hasPin(it.key()) && !it.value().trimmed().isEmpty()) setPinAlias(it.key(), it.value());
    }
    for (auto it = debounces.begin(); it != debounces.end(); ++it) {
        if (hasPin(it.key())) setPinDebounce(it.key(), it.value());
    }
}

BoardProfile BoardProfile::withoutOverrides() const
{
    BoardProfile board = *this;
    for (auto* pins : {&board.m_inputPins, &board.m_outputPins, &board.m_analogPins, &board.m_analogOutputPins}) {
        for (PinInfo& pin : *pins) {
            pin.alias = pin.boardAlias;
            pin.debounceMs = pin.boardDebounceMs;
        }
    }
    return board;
}

void BoardProfile::setPinDebounce(const QString& addr, int debounceMs)
{
    QString norm = normalizeAddressKey(addr);
    if (m_inputPins.contains(norm)) {
        m_inputPins[norm].debounceMs = debounceMs;
    } else if (m_inputPins.contains(addr)) {
        m_inputPins[addr].debounceMs = debounceMs;
    } else if (norm.startsWith("%DIN")) {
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
    } else if (norm.startsWith("%DIN")) {
        PinInfo info;
        info.address = norm;
        info.mode = mode;
        info.debounceMs = 20;
        m_inputPins[norm] = info;
    } else if (norm.startsWith("%DOUT")) {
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
    info.alias = info.boardAlias = alias;
    info.pin = pin;
    info.desc = desc;
    if (norm.startsWith("%AOUT")) {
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
    if (empty.address.startsWith("%DIN")) {
        empty.mode = "Pull-Up";
        empty.debounceMs = 20;
    } else if (empty.address.startsWith("%DOUT")) {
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
    static const QRegularExpression address(R"(^%(DIN|DOUT|AIN|AOUT|B|N|F|C)\d+$)");
    if (address.match(norm).hasMatch()) {
        return norm;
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
