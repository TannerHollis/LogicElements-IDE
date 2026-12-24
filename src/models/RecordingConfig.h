#pragma once

#include <QtCore/QList>
#include <QtCore/QString>

/** One of the three rates of the event recorder. */
struct EventRecLevelConfig
{
    int levelId = 1;
    bool enabled = true;
    int rateDiv = 1;          // Decimation divider (1 = full rate, 2 = half rate, etc.)
    int length = 32;          // Total sample buffer capacity
    int preTrigger = 8;       // Pre-trigger samples to capture before event trigger

    bool operator==(const EventRecLevelConfig& other) const
    {
        return levelId == other.levelId && enabled == other.enabled && rateDiv == other.rateDiv &&
               length == other.length && preTrigger == other.preTrigger;
    }
};

struct EventRecorderConfig
{
    bool enabled = false;     // Marks or trigger blocks on the sheets also turn the recorder on
    bool off = false;         // Switched off in the settings, whatever is on the sheets
    QString trigger;          // Only used where no trigger block is on the sheets (element name, alias, or address)
    QString triggerEdge = "rising"; // "rising", "falling", "both"
    QList<EventRecLevelConfig> levels;

    EventRecorderConfig()
    {
        EventRecLevelConfig l1; l1.levelId = 1; l1.enabled = true; l1.rateDiv = 1; l1.length = 32; l1.preTrigger = 8;
        EventRecLevelConfig l2; l2.levelId = 2; l2.enabled = false; l2.rateDiv = 4; l2.length = 32; l2.preTrigger = 8;
        EventRecLevelConfig l3; l3.levelId = 3; l3.enabled = false; l3.rateDiv = 8; l3.length = 32; l3.preTrigger = 8;
        levels.append(l1);
        levels.append(l2);
        levels.append(l3);
    }

    bool operator==(const EventRecorderConfig& other) const
    {
        return enabled == other.enabled && off == other.off && trigger == other.trigger &&
               triggerEdge == other.triggerEdge && levels == other.levels;
    }
    bool operator!=(const EventRecorderConfig& other) const { return !(*this == other); }
};

/** The sequence of events: which changes of signals the board lists, with their times. */
struct SerConfig
{
    bool off = false;  // leaves the marked signals out of the program
    int capacity = 64; // changes that the board keeps

    bool operator==(const SerConfig& other) const { return off == other.off && capacity == other.capacity; }
    bool operator!=(const SerConfig& other) const { return !(*this == other); }
};
