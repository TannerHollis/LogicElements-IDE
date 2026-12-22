#pragma once

#include <QtCore/QDateTime>
#include <QtCore/QJsonObject>
#include <QtCore/QString>

/**
 * What the last compile found, kept with the project so that it is still there when the project opens again.
 * The fingerprint says which circuit it belongs to: when the circuit's differs, the numbers are out of date.
 */
struct CompileStats
{
    bool valid = false;
    bool succeeded = false;
    QDateTime compiledAt;
    QString boardName;
    QString fingerprint;

    // What the program uses
    int din = 0, dout = 0, ain = 0, aout = 0;
    int boolRegs = 0, floatRegs = 0, intRegs = 0, complexRegs = 0;
    int timers = 0, counters = 0, dspFilters = 0;
    int programBytes = 0, workspaceBytes = 0;
    // What the board keeps through a restart, and the room for it
    int keptRoomBytes = 0, keptValuesBytes = 0, keptChangesBytes = 0, keptRecordsBytes = 0;
    bool keepsValues = false, keepsChanges = false, keepsRecords = false;
    bool usesProtection = false, usesSerialBus = false, usesDsp = false, usesComplex = false;
    int instructions = 0;
    quint32 crc32 = 0;
    int optLevel = 2;

    // One scan: worked out by the compiler, or measured on the board
    bool hasTiming = false;
    bool measured = false;
    QDateTime measuredAt;
    quint32 scanPeriodUs = 0, worstCaseUs = 0, marginUs = 0, abstractCycles = 0;
    quint16 marginPct = 0, safetyMarginPct = 150;
    bool feasible = true;

    QJsonObject toJson() const;
    static CompileStats fromJson(const QJsonObject& json);
};
