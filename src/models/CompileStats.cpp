#include "stdafx.h"
#include "CompileStats.h"

QJsonObject CompileStats::toJson() const
{
    if (!valid) return {};
    QJsonObject usage{
        {"din", din}, {"dout", dout}, {"ain", ain}, {"aout", aout},
        {"bool_regs", boolRegs}, {"float_regs", floatRegs}, {"int_regs", intRegs}, {"complex_regs", complexRegs},
        {"timers", timers}, {"counters", counters}, {"dsp_filters", dspFilters},
        {"program_bytes", programBytes}, {"workspace_bytes", workspaceBytes},
        {"kept_room_bytes", keptRoomBytes}, {"kept_values_bytes", keptValuesBytes},
        {"kept_changes_bytes", keptChangesBytes}, {"kept_records_bytes", keptRecordsBytes},
        {"keeps_values", keepsValues}, {"keeps_changes", keepsChanges}, {"keeps_records", keepsRecords},
        {"uses_protection", usesProtection}, {"uses_serial_bus", usesSerialBus}, {"uses_dsp", usesDsp}, {"uses_complex", usesComplex},
    };
    QJsonObject json{
        {"succeeded", succeeded},
        {"compiled_at", compiledAt.toString(Qt::ISODate)},
        {"board", boardName},
        {"fingerprint", fingerprint},
        {"instructions", instructions},
        {"crc32", QString("%1").arg(crc32, 8, 16, QChar('0')).toUpper()},
        {"opt_level", optLevel},
        {"usage", usage},
    };
    if (hasTiming) {
        QJsonObject timing{
            {"scan_period_us", qint64(scanPeriodUs)}, {"worst_case_us", qint64(worstCaseUs)}, {"margin_us", qint64(marginUs)},
            {"abstract_cycles", qint64(abstractCycles)}, {"margin_pct", marginPct}, {"safety_margin_pct", safetyMarginPct},
            {"feasible", feasible}, {"measured", measured},
        };
        if (measured) timing["measured_at"] = measuredAt.toString(Qt::ISODate);
        json["timing"] = timing;
    }
    return json;
}

CompileStats CompileStats::fromJson(const QJsonObject& json)
{
    CompileStats s;
    if (json.isEmpty() || !json.contains("fingerprint")) return s;
    s.valid = true;
    s.succeeded = json["succeeded"].toBool();
    s.compiledAt = QDateTime::fromString(json["compiled_at"].toString(), Qt::ISODate);
    s.boardName = json["board"].toString();
    s.fingerprint = json["fingerprint"].toString();
    s.instructions = json["instructions"].toInt();
    s.crc32 = json["crc32"].toString().toUInt(nullptr, 16);
    s.optLevel = json["opt_level"].toInt(2);
    const QJsonObject u = json["usage"].toObject();
    s.din = u["din"].toInt(); s.dout = u["dout"].toInt(); s.ain = u["ain"].toInt(); s.aout = u["aout"].toInt();
    s.boolRegs = u["bool_regs"].toInt(); s.floatRegs = u["float_regs"].toInt();
    s.intRegs = u["int_regs"].toInt(); s.complexRegs = u["complex_regs"].toInt();
    s.timers = u["timers"].toInt(); s.counters = u["counters"].toInt(); s.dspFilters = u["dsp_filters"].toInt();
    s.programBytes = u["program_bytes"].toInt(); s.workspaceBytes = u["workspace_bytes"].toInt();
    s.keptRoomBytes = u["kept_room_bytes"].toInt(); s.keptValuesBytes = u["kept_values_bytes"].toInt();
    s.keptChangesBytes = u["kept_changes_bytes"].toInt(); s.keptRecordsBytes = u["kept_records_bytes"].toInt();
    s.keepsValues = u["keeps_values"].toBool(); s.keepsChanges = u["keeps_changes"].toBool(); s.keepsRecords = u["keeps_records"].toBool();
    s.usesProtection = u["uses_protection"].toBool(); s.usesSerialBus = u["uses_serial_bus"].toBool();
    s.usesDsp = u["uses_dsp"].toBool(); s.usesComplex = u["uses_complex"].toBool();
    if (json.contains("timing")) {
        const QJsonObject t = json["timing"].toObject();
        s.hasTiming = true;
        s.scanPeriodUs = quint32(t["scan_period_us"].toInteger());
        s.worstCaseUs = quint32(t["worst_case_us"].toInteger());
        s.marginUs = quint32(t["margin_us"].toInteger());
        s.abstractCycles = quint32(t["abstract_cycles"].toInteger());
        s.marginPct = quint16(t["margin_pct"].toInt());
        s.safetyMarginPct = quint16(t["safety_margin_pct"].toInt(150));
        s.feasible = t["feasible"].toBool(true);
        s.measured = t["measured"].toBool();
        if (s.measured) s.measuredAt = QDateTime::fromString(t["measured_at"].toString(), Qt::ISODate);
    }
    return s;
}
