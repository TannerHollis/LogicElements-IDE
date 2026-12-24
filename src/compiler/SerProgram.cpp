#include "stdafx.h"
#include "SerProgram.h"
#include "RecordedLevel.h"
#include "../circuit/Circuit.h"
#include "le_loader.h"
#include "../models/RecordingConfig.h"
#include <algorithm>
#include <cstring>

bool SerProgram::runsOn(const QList<le_ser_channel_t>& board) const
{
    return !compiled.isEmpty() && compiled.size() == watched.size() &&
           std::equal(compiled.cbegin(), compiled.cend(), board.cbegin(), board.cend(), [](const auto& a, const auto& b) {
               return a.address == b.address && a.trigger_mode == b.trigger_mode;
           });
}

SerProgram serProgram(const Circuit& circuit, const SerConfig& config, const QMap<QString, QString>& pinAliases)
{
    SerProgram program;
    program.capacity = config.capacity;
    if (config.off) return program;

    for (const CircuitElement& element : circuit.elements) {
        if (!element.isSerEnabled()) continue;
        SerProgram::Signal signal{element.compilerName(), recordedLabel(element, pinAliases),
                                  element.getProperty("address").toString().trimmed(), element.serTrigger()};

        // A pin can be on several sheets. It is still one signal.
        const bool isPin = signal.address.startsWith("%DIN") || signal.address.startsWith("%DOUT");
        auto same = std::find_if(program.watched.begin(), program.watched.end(),
                                 [&](const auto& other) { return isPin && other.address == signal.address; });
        if (same == program.watched.end()) {
            program.watched.append(signal);
        } else if (same->edge != signal.edge) {
            same->edge = "both";
        }
    }
    return program;
}

int readCompiledSer(const QByteArray& binary, SerProgram& program)
{
    le_chunked_view_t view;
    const le_ser_channel_t* channels = nullptr;
    uint16_t count = 0, capacity = 0;
    program.compiled.clear();
    if (le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(binary.constData()), static_cast<size_t>(binary.size()), &view) != LE_OK ||
        !view.serc || le_ser_parse_chunk(view.serc, view.serc_len, &channels, &count, &capacity) != LE_OK) {
        return 0;
    }
    program.compiled.resize(count);
    std::memcpy(program.compiled.data(), channels, count * sizeof(le_ser_channel_t));
    return static_cast<int>(le_ser_pool_bytes(capacity));
}
