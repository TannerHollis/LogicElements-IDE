#include "stdafx.h"
#include "RecordedLevel.h"
#include "../circuit/Circuit.h"
#include "le_loader.h"
#include "../models/RecordingConfig.h"
#include <algorithm>

namespace {

QString addressOf(const ElementData& element)
{
    return element.getProperty("address").toString().trimmed();
}

int sampleSize(const ElementData& element)
{
    const QString type = element.nodeType().toUpper();
    if (type.contains("COMPLEX")) return 8;
    if (type.contains("FLOAT") || type.contains("INTREG") || type.contains("ANALOG")) return 4;
    return 1;
}

bool isTriggerBlock(const ElementData& element)
{
    return element.nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0;
}

struct Trigger {
    int level; // 0 = every level
    QString name, label, address, edge;
};

} // namespace

QString recordedLabel(const ElementData& element, const QMap<QString, QString>& pinAliases)
{
    const QString address = addressOf(element);
    for (const QString& name : {element.getProperty("alias").toString().trimmed(), pinAliases.value(address), element.title()}) {
        if (!name.isEmpty()) return name;
    }
    return element.compilerName();
}

int RecordedLevel::sampleBytes() const
{
    if (channels.isEmpty() || trigger.isEmpty()) return 0;
    int row = 8; // board time
    for (const Channel& channel : channels) row += channel.bytes;
    return row * length;
}

bool RecordedLevel::runsOn(const le_event_rec_status_t& status) const
{
    return compiled.enabled && compiled.level_id == status.level_id &&
           compiled.trigger_address == status.trigger_address && compiled.trigger_edge == status.trigger_edge &&
           compiled.rate_div == status.rate_div && compiled.capacity == status.capacity &&
           compiled.pre_trigger == status.pre_trigger && compiled.channel_count == status.channel_count &&
           std::equal(compiled.channels, compiled.channels + compiled.channel_count, status.channels);
}

QList<RecordedLevel> recordedLevels(const Circuit& circuit,
                                    const EventRecorderConfig& config,
                                    const QMap<QString, QString>& pinAliases)
{
    bool records = config.enabled;
    QList<Trigger> triggers;
    for (const CircuitElement& element : circuit.elements) {
        records = records || element.isEventRecEnabled() || element.isEventRecTrigger();
        if (!isTriggerBlock(element)) continue;

        for (const CircuitWire& wire : circuit.wires) {
            if (&circuit.elementAt(wire.to) != &element) continue;
            const CircuitElement& source = circuit.elementAt(wire.from);
            QString label = recordedLabel(source, pinAliases);
            if (source.outputs.size() > 1) label += "." + wire.from.pin;
            const QString edge = element.getProperty("trigger_edge").toString().toLower();
            triggers.append({element.getProperty("target_level").toInt(), source.compilerName() + "." + wire.from.pin.toLower(),
                             label, addressOf(source), edge.isEmpty() ? QString("rising") : edge});
            break;
        }
    }
    if (!records || config.off) return {};

    // Project files can also name a trigger. It only counts where no block does.
    Trigger fromFile;
    for (const CircuitElement& element : circuit.elements) {
        if (isTriggerBlock(element)) continue;
        const QStringList names = {element.compilerName(), addressOf(element), element.getProperty("alias").toString().trimmed(), element.title()};
        if (element.isEventRecTrigger() || (!config.trigger.isEmpty() && names.contains(config.trigger))) {
            fromFile = {0, element.compilerName(), recordedLabel(element, pinAliases), addressOf(element), config.triggerEdge};
            break;
        }
    }

    QList<RecordedLevel> levels;
    for (const EventRecLevelConfig& settings : config.levels) {
        if (!settings.enabled) continue;
        RecordedLevel level;
        level.levelId = settings.levelId;
        level.rateDiv = settings.rateDiv;
        level.length = settings.length;
        level.preTrigger = settings.preTrigger;
        for (const CircuitElement& element : circuit.elements) {
            if (!isTriggerBlock(element) && element.isEventRecEnabledForLevel(level.levelId)) {
                level.channels.append({element.compilerName(), recordedLabel(element, pinAliases), addressOf(element), sampleSize(element)});
            }
        }

        auto use = [&](const Trigger& trigger) {
            level.trigger = trigger.name;
            level.triggerLabel = trigger.label;
            level.triggerAddress = trigger.address;
            level.triggerEdge = trigger.edge;
        };
        use(fromFile);
        for (int target : {0, level.levelId}) {
            auto it = std::find_if(triggers.cbegin(), triggers.cend(), [&](const Trigger& t) { return t.level == target; });
            if (it != triggers.cend()) use(*it);
        }
        levels.append(level);
    }
    return levels;
}

int readCompiledLevels(const QByteArray& program, QList<RecordedLevel>& levels)
{
    le_chunked_view_t view;
    le_event_rec_cfg_t config;
    if (le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(program.constData()), static_cast<size_t>(program.size()), &view) != LE_OK ||
        !view.evrc || le_event_rec_parse_chunk(view.evrc, view.evrc_len, &config) != LE_OK) {
        return 0;
    }
    for (int i = 0; i < config.active_levels; ++i) {
        for (RecordedLevel& level : levels) {
            if (level.levelId == config.levels[i].level_id && level.channels.size() == config.levels[i].channel_count) {
                level.compiled = config.levels[i];
            }
        }
    }
    return static_cast<int>(le_event_rec_pool_bytes(&config));
}
