#pragma once

#include "../models/RecordingConfig.h"
#include "le_ser.h"
#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>

struct Circuit;

/**
 * The signals whose changes the board lists, worked out from the marks on the sheets.
 *
 * The settings page, the compiler, and the viewer all start from this, so that they agree on
 * which signals are watched and in which order.
 */
struct SerProgram
{
    struct Signal {
        QString element; // name of the element in the circuit JSON
        QString label;   // what the user calls it
        QString address; // empty if the element has none
        QString edge;    // "rising", "falling", or "both"
    };

    int capacity = 64;
    QList<Signal> watched;

    QList<le_ser_channel_t> compiled; // registers the compiler chose, in the order of watched

    int ramBytes() const { return watched.isEmpty() ? 0 : static_cast<int>(le_ser_pool_bytes(static_cast<uint16_t>(capacity))); }
    bool runsOn(const QList<le_ser_channel_t>& board) const; // true if the board watches the same registers
};

/** The marked signals, or none if the list is switched off. */
SerProgram serProgram(const Circuit& circuit, const SerConfig& config, const QMap<QString, QString>& pinAliases = {});

/** Fills in SerProgram::compiled from a compiled program, and returns the RAM that the list needs. */
int readCompiledSer(const QByteArray& binary, SerProgram& program);
