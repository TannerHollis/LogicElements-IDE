#pragma once

#include "../models/RecordingConfig.h"
#include "le_event_rec.h"
#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>

class ElementData;
struct Circuit;

/**
 * One level of the event recorder, worked out from the marks and the trigger blocks on the sheets.
 *
 * The settings page, the memory budget, the compiler, and the event viewer all start from this,
 * so that they agree on what is recorded.
 */
struct RecordedLevel
{
    struct Channel {
        QString element; // name of the element in the circuit JSON
        QString label;   // what the user calls it
        QString address; // empty if the element has none
        int bytes = 1;   // size of one sample
    };

    int levelId = 1;
    int rateDiv = 1;
    int length = 32;
    int preTrigger = 8;
    QList<Channel> channels;

    QString trigger; // "element" or "element.port" in the circuit JSON, empty if nothing triggers it
    QString triggerLabel;
    QString triggerAddress;
    QString triggerEdge = "rising";

    le_event_level_cfg_t compiled{}; // registers the compiler chose, valid if compiled.enabled

    int sampleBytes() const;
    bool runsOn(const le_event_rec_status_t& status) const; // true if the board uses the same settings and registers
};

/** What the user calls the signal of an element. */
QString recordedLabel(const ElementData& element, const QMap<QString, QString>& pinAliases);

/** The enabled levels, or nothing if the project doesn't record. */
QList<RecordedLevel> recordedLevels(const Circuit& circuit,
                                    const EventRecorderConfig& config,
                                    const QMap<QString, QString>& pinAliases = {});

/** Fills in RecordedLevel::compiled from a compiled program, and returns the RAM its samples need. */
int readCompiledLevels(const QByteArray& program, QList<RecordedLevel>& levels);
