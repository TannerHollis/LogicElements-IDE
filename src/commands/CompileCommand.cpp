#include "stdafx.h"
#include "Command.h"
#include "OpenedProject.h"
#include "../compiler/CircuitCompiler.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeDefaultConfigurator.h"
#include "../nodes/NodeFactory.h"
#include "../serialization/JsonSerializer.h"
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSaveFile>

namespace {

QJsonArray linesOf(const QString& text)
{
    QJsonArray lines;
    for (const QString& line : text.split('\n', Qt::SkipEmptyParts)) lines.append(line.trimmed());
    return lines;
}

QJsonObject programOf(const CompileResult& compiled)
{
    return {{"compiler", compiled.compiler}, {"bytes", compiled.binaryData.size()}, {"instructions", compiled.instructionCount},
            {"crc32", QString("%1").arg(compiled.crc32, 8, 16, QChar('0')).toUpper()}};
}

QJsonObject timingOf(const CompileResult& compiled)
{
    QJsonObject timing{{"estimated_scan_us", qRound(compiled.estimatedExecUs * 10) / 10.0}};
    if (compiled.scanRateHz > 0) {
        const double period = 1e6 / compiled.scanRateHz;
        timing["scan_rate_hz"] = compiled.scanRateHz;
        timing["time_for_a_scan_us"] = qRound(period * 10) / 10.0;
        timing["share_of_scan_percent"] = qRound(compiled.estimatedExecUs / period * 1000) / 10.0;
    }
    return timing;
}

QJsonObject usedOf(const CompileResult& compiled, const BoardLimits& limits)
{
    QJsonObject used;
    const auto add = [&](const QString& what, int count, int of) { if (count > 0) used[what] = QString("%1 of %2").arg(count).arg(of); };
    add("digital_inputs", compiled.dinCount, limits.digitalInputs);
    add("digital_outputs", compiled.doutCount, limits.digitalOutputs);
    add("analog_inputs", compiled.ainCount, limits.analogInputs);
    add("analog_outputs", compiled.aoutCount, limits.analogOutputs);
    add("bool_registers", compiled.boolRegCount, limits.boolRegs);
    add("float_registers", compiled.floatCount, limits.floats);
    add("int_registers", compiled.intCount, limits.intRegs);
    add("complex_registers", compiled.complexCount, limits.complexRegs);
    add("timers", compiled.timerCount, limits.timers);
    add("counters", compiled.counterCount, limits.counters);
    add("program_bytes", int(compiled.binaryData.size()), limits.slotSizeBytes);
    add("memory_bytes", compiled.memory.total(), limits.workspaceBytes);
    return used;
}

CompileResult compile(const OpenedProject& opened)
{
    ProjectModel project;
    opened.openIn(project);
    return CircuitCompiler().compile(&project, project.boardProfile(), project.optLevel());
}

/** Only a file that can't be a project, or anything else than a program */
void checkOutput(const QString& path)
{
    if (!path.endsWith(".lebin", Qt::CaseInsensitive)) throw CommandError("The name of the output has to end with .lebin.");
    if (!QFileInfo(path).absoluteDir().exists()) throw CommandError(QString("There is no folder %1.").arg(QDir::toNativeSeparators(QFileInfo(path).absolutePath())));
}

} // namespace

QJsonObject whetherItCompiles(const CompileResult& compiled)
{
    QJsonObject result{{"compiles", compiled.success}};
    if (!compiled.warnings.isEmpty()) result["warnings"] = QJsonArray::fromStringList(compiled.warnings);
    if (!compiled.success) result["errors"] = linesOf(compiled.errorMessage);
    return result;
}

QJsonObject whetherItCompiles(const OpenedProject& project) { return whetherItCompiles(compile(project)); }

CommandResult compileProject(const QJsonObject& given)
{
    const QString output = given["output"].toString().trimmed();
    if (!output.isEmpty()) checkOutput(output);
    const OpenedProject opened(given["project"].toString());

    const CompileResult compiled = compile(opened);
    const BoardProfile& board = opened.snapshot().board;
    QJsonObject result = whetherItCompiles(compiled);
    result["board"] = board.name();
    if (!compiled.success) return {result, false};
    result["program"] = programOf(compiled);
    result["timing"] = timingOf(compiled);
    result["used"] = usedOf(compiled, board.limits());
    if (!output.isEmpty()) {
        QSaveFile file(output);
        if (!file.open(QIODevice::WriteOnly) || file.write(compiled.binaryData) != compiled.binaryData.size() || !file.commit())
            throw CommandError(QString("%1 can't be written: %2").arg(QDir::toNativeSeparators(output), file.errorString()));
        result["output"] = QDir::toNativeSeparators(QFileInfo(output).absoluteFilePath());
    }
    return {result};
}
