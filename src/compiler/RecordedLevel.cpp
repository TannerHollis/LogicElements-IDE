#include "stdafx.h"
#include "RecordedLevel.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "le_loader.h"
#include <algorithm>

namespace {

QString addressOf(const NodeBase* node)
{
    return node->getProperty("address").toString().trimmed();
}

int sampleSize(const NodeBase* node)
{
    const QString type = node->nodeType().toUpper();
    if (type.contains("COMPLEX")) return 8;
    if (type.contains("FLOAT") || type.contains("INTREG") || type.contains("ANALOG")) return 4;
    return 1;
}

bool isTriggerBlock(const NodeBase* node)
{
    return node->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0;
}

struct Trigger {
    int level; // 0 = every level
    QString name, label, address, edge;
};

} // namespace

QString recordedElementName(const NodeBase* node)
{
    return node->nodeId().isEmpty() ? node->title() : node->nodeId();
}

QString recordedLabel(const NodeBase* node, const QMap<QString, QString>& pinAliases)
{
    const QString address = addressOf(node);
    for (const QString& name : {node->getProperty("alias").toString().trimmed(), pinAliases.value(address), node->title()}) {
        if (!name.isEmpty()) return name;
    }
    return recordedElementName(node);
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

QList<RecordedLevel> recordedLevels(const QList<NodeBase*>& nodes,
                                    const QList<NodeConnection*>& connections,
                                    const EventRecorderConfig& config,
                                    const QMap<QString, QString>& pinAliases)
{
    bool records = config.enabled;
    QList<Trigger> triggers;
    for (const NodeBase* node : nodes) {
        if (!node) continue;
        records = records || node->isEventRecEnabled() || node->isEventRecTrigger();
        if (!isTriggerBlock(node)) continue;

        for (const NodeConnection* wire : connections) {
            if (!wire || !wire->startPin() || !wire->endPin()) continue;
            const NodePin* in = wire->startPin()->pinType() == PinType::Input ? wire->startPin() : wire->endPin();
            const NodePin* out = in == wire->startPin() ? wire->endPin() : wire->startPin();
            const auto* source = dynamic_cast<const NodeBase*>(out->parentItem());
            if (in->parentItem() != node || !source) continue;

            QString label = recordedLabel(source, pinAliases);
            if (source->outputPins().size() > 1) label += "." + out->name();
            const QString edge = node->getProperty("trigger_edge").toString().toLower();
            triggers.append({node->getProperty("target_level").toInt(), recordedElementName(source) + "." + out->name().toLower(),
                             label, addressOf(source), edge.isEmpty() ? QString("rising") : edge});
            break;
        }
    }
    if (!records || config.off) return {};

    // Project files can also name a trigger. It only counts where no block does.
    Trigger fromFile;
    for (const NodeBase* node : nodes) {
        if (!node || isTriggerBlock(node)) continue;
        const QStringList names = {recordedElementName(node), addressOf(node), node->getProperty("alias").toString().trimmed(), node->title()};
        if (node->isEventRecTrigger() || (!config.trigger.isEmpty() && names.contains(config.trigger))) {
            fromFile = {0, recordedElementName(node), recordedLabel(node, pinAliases), addressOf(node), config.triggerEdge};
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
        for (const NodeBase* node : nodes) {
            if (node && !isTriggerBlock(node) && node->isEventRecEnabledForLevel(level.levelId)) {
                level.channels.append({recordedElementName(node), recordedLabel(node, pinAliases), addressOf(node), sampleSize(node)});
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
