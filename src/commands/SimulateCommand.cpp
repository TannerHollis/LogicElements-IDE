#include "stdafx.h"
#include "Command.h"
#include "EditedProject.h"
#include "OpenedProject.h"
#include "SignalFinder.h"
#include "SimulationSteps.h"
#include "../boards/BoardProfile.h"
#include "../compiler/CircuitCompiler.h"
#include "../models/NodeGraph.h"
#include "../simulation/SimulatedProgram.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {

constexpr int LongestMs = 600000, MostRows = 500;

/** A signal in the simulation, with what it has been */
struct Trace
{
    Signal signal;
    bool isWatched = false;
    quint16 place = 0;
    std::complex<double> value;
    double least = 0, most = 0; ///< Of a phasor, its size

    bool isBoolean() const { return signal.type == DataType::Boolean; }
};

struct Change
{
    double ms;
    qsizetype trace;
    bool value;
};

double rounded(double value) { return QString::number(value, 'g', 6).toDouble(); }
double roundedMs(double ms) { return std::round(ms * 1000) / 1000; }

QJsonValue shown(const Trace& trace)
{
    if (trace.isBoolean()) return trace.value.real() != 0;
    if (trace.signal.type != DataType::Complex) return rounded(trace.value.real());
    return QJsonArray{rounded(std::abs(trace.value)), std::round(std::arg(trace.value) * 57.29577951308232 * 100) / 100};
}

/** One run: the project, what happens to its inputs, and what comes of it */
class Simulation
{
public:
    explicit Simulation(const QJsonObject& given)
        : m_project(given["project"].toString())
        , m_finder(m_project)
        , m_steps(SimulationSteps::read(given["steps"].toArray()))
        , m_forMs(given["for_ms"].toInt())
        , m_everyMs(given["every_ms"].toInt())
    {
        if (m_forMs < 1 || m_forMs > LongestMs) throw CommandError(QString("for_ms has to be from 1 to %1.").arg(LongestMs));
        if (given.contains("every_ms") && m_everyMs < 1) throw CommandError("every_ms has to be 1 or more.");
        if (m_everyMs == 0) m_everyMs = qMax(1, m_forMs / 20);
        if (m_forMs / m_everyMs > MostRows) throw CommandError(QString("every_ms would give %1 rows. The most is %2.").arg(m_forMs / m_everyMs).arg(MostRows));

        for (const QJsonValue& name : given["watch"].toArray()) watch(name.toString());
        if (m_traces.isEmpty()) watchOutputs();
        for (qsizetype i = 0; i < m_steps.size(); ++i) prepare(i);
    }

    CommandResult run(const QJsonObject& given)
    {
        const CompileResult compiled = compile();
        if (!compiled.success) return {whetherItCompiles(compiled), false};
        try {
            SimulatedProgram program(compiled.binaryData);
            for (Trace& trace : m_traces) place(trace, program);
            const qint64 scans = std::max<qint64>(1, qint64(m_forMs) * 1000 / program.periodUs());
            for (qint64 i = 0; i < scans; ++i) scan(program, double(i) * program.periodUs() / 1000);
            return {answer(given, scans, program.periodUs())};
        } catch (const CommandError&) {
            throw;
        } catch (const std::runtime_error& error) {
            throw CommandError(QString::fromUtf8(error.what()));
        }
    }

private:
    qsizetype trace(const QString& name)
    {
        const auto known = std::find_if(m_traces.begin(), m_traces.end(), [&](const Trace& each) { return each.signal.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0; });
        if (known != m_traces.end()) return known - m_traces.begin();
        Trace added;
        added.signal = m_finder.find(name);
        m_traces.append(added);
        return m_traces.size() - 1;
    }

    void watch(const QString& name) { m_traces[trace(name)].isWatched = true; }

    /** The pins of the board that the sheets use, by the name that the list of pins has */
    QStringList pinsOf(const QString& type) const
    {
        QStringList names;
        const BoardProfile board = m_project.model().boardProfile();
        for (const NodeGraph* graph : m_project.model().allGraphs()) {
            for (const NodeBase* each : graph->nodes()) {
                if (each->nodeType() != type) continue;
                const QString address = BoardProfile::normalizeAddressKey(each->getProperty("address").toString()), name = board.getPinInfo(address).alias;
                names << (name.isEmpty() ? address : name);
            }
        }
        names.removeDuplicates();
        return names;
    }

    void watchOutputs()
    {
        for (const QString& name : pinsOf("DigitalOutput") + pinsOf("AnalogOutput")) watch(name);
        if (m_traces.isEmpty()) throw CommandError("The project uses no output of its board. Say in watch what to follow.");
    }

    void prepare(qsizetype index)
    {
        const SimulationStep& step = m_steps[index];
        const auto fail = [&](const QString& why) { throw CommandError(QString("Step %1: %2").arg(index + 1).arg(why)); };
        try {
            if (step.when.isEmpty()) m_due.insert({step.atMs, index});
            else if (const Trace& waited = m_traces[trace(step.when)]; !waited.isBoolean()) fail(QString("%1 isn't on or off, so when can't wait for it.").arg(step.when));
            for (const auto& [name, value] : step.set) {
                Trace& input = m_traces[trace(name)];
                if (!input.signal.canBeSet) fail(QString("%1 can't be set. Only inputs of the board can, and registers without a wire.").arg(name));
                if (value.isBoolean != input.isBoolean()) fail(QString("%1 needs %2.").arg(name, input.isBoolean() ? "true or false" : "a number or a wave"));
                if (input.isBoolean()) input.isWatched = true; // so that the changes tell the whole story
            }
        } catch (const CommandError& error) {
            if (error.text().startsWith("Step ")) throw;
            fail(error.text());
        }
    }

    /** As for the board, and then with a name for each signal, which may take a little more than the board has */
    CompileResult compile()
    {
        const ProjectModel& project = m_project.model();
        BoardProfile board = project.boardProfile();
        const CompileResult asItIs = CircuitCompiler().compile(&project, board, project.optLevel());
        QList<CircuitProbe> probes;
        for (Trace& each : m_traces) {
            if (!each.signal.address.isEmpty()) continue;
            m_probes[&each - m_traces.data()] = CircuitProbe::nameOf(probes.size());
            probes.append(each.signal.probe);
        }
        if (!asItIs.success || probes.isEmpty()) return asItIs;

        const int more = int(probes.size());
        BoardLimits limits = board.limits();
        for (int BoardLimits::*count : {&BoardLimits::boolRegs, &BoardLimits::intRegs, &BoardLimits::floats, &BoardLimits::complexRegs, &BoardLimits::maxAliases}) limits.*count += more;
        limits.slotSizeBytes += 1024 + 64 * more;
        limits.workspaceBytes += 1024 + 64 * more;
        board.setLimits(limits);
        return CircuitCompiler().compile(&project, board, project.optLevel(), probes);
    }

    void place(Trace& trace, const SimulatedProgram& program)
    {
        if (!trace.signal.address.isEmpty()) {
            trace.place = SimulatedProgram::placeOfPin(trace.signal.address);
            return;
        }
        const std::optional<quint16> found = program.find(m_probes.value(&trace - m_traces.data()));
        if (!found) throw CommandError(QString("%1 isn't in the program.").arg(trace.signal.name));
        trace.place = *found;
    }

    void scan(SimulatedProgram& program, double ms)
    {
        while (!m_due.empty() && m_due.begin()->first <= ms + 1e-6) {
            for (const auto& [name, value] : m_steps[m_due.begin()->second].set) m_inputs[trace(name)] = value;
            m_due.erase(m_due.begin());
        }
        for (auto it = m_inputs.cbegin(); it != m_inputs.cend(); ++it) program.set(m_traces[it.key()].place, it->at(ms / 1000));
        try {
            program.scan();
        } catch (const std::runtime_error& error) {
            throw CommandError(QString("At %1 ms: %2").arg(roundedMs(ms)).arg(QString::fromUtf8(error.what())));
        }

        for (qsizetype i = 0; i < m_traces.size(); ++i) {
            Trace& each = m_traces[i];
            const std::complex<double> before = each.value;
            each.value = program.value(each.place);
            if (each.isBoolean()) {
                if (each.value == before) continue;
                const bool on = each.value.real() != 0;
                if (each.isWatched) m_changes.append({ms, i, on});
                for (qsizetype s = 0; s < m_steps.size(); ++s) {
                    if (!m_steps[s].when.isEmpty() && m_steps[s].is == on && trace(m_steps[s].when) == i) m_due.insert({ms + m_steps[s].afterMs, s});
                }
                continue;
            }
            const double size = each.signal.type == DataType::Complex ? std::abs(each.value) : each.value.real();
            each.least = ms > 0 ? qMin(each.least, size) : size;
            each.most = ms > 0 ? qMax(each.most, size) : size;
        }
        if (ms + 1e-6 >= m_nextRow) {
            addRow(ms);
            m_nextRow += m_everyMs;
        }
    }

    void addRow(double ms)
    {
        QJsonObject row;
        for (const Trace& each : m_traces) {
            if (each.isWatched && !each.isBoolean()) row[each.signal.name] = shown(each);
        }
        if (row.isEmpty()) return;
        row["ms"] = roundedMs(ms);
        m_rows.append(row);
    }

    QJsonObject answer(const QJsonObject& given, qint64 scans, int periodUs) const
    {
        const int from = given["offset"].toInt(), limit = given["limit"].toInt(100);
        QJsonArray changes; // only those that are shown take time to write
        for (qsizetype i = 0; i < m_changes.size(); ++i) {
            const Change& each = m_changes[i];
            changes.append(i >= from && i - from < limit ? QJsonValue(QJsonObject{{"ms", roundedMs(each.ms)}, {"signal", m_traces[each.trace].signal.name}, {"value", each.value}}) : QJsonValue());
        }
        QJsonObject result = partOf(changes, "changes", given, 100, "watch less");
        QJsonObject atEnd;
        QJsonArray ranges;
        for (const Trace& each : m_traces) {
            if (!each.isWatched) continue;
            atEnd[each.signal.name] = shown(each);
            if (!each.isBoolean()) ranges.append(QJsonObject{{"signal", each.signal.name}, {"min", rounded(each.least)}, {"max", rounded(each.most)}});
        }
        result["at_end"] = atEnd;
        if (!ranges.isEmpty()) {
            result["ranges"] = ranges;
            result["values"] = m_rows;
        }
        result["scans"] = double(scans);
        result["time_for_a_scan_us"] = periodUs;
        if (const QStringList left = neverSet(); !left.isEmpty()) result["never_set"] = QJsonArray::fromStringList(left);
        return result;
    }

    /** The inputs that stayed off or at 0, which may not be what was meant */
    QStringList neverSet() const
    {
        QStringList names;
        for (const QString& name : pinsOf("DigitalInput") + pinsOf("AnalogInput")) {
            const QString address = m_finder.find(name).address;
            const bool isSet = std::any_of(m_inputs.keyBegin(), m_inputs.keyEnd(), [&](qsizetype input) { return m_traces[input].signal.address == address; });
            if (!isSet) names << name;
        }
        return names;
    }

    mutable EditedProject m_project; // it is never saved
    SignalFinder m_finder;
    QList<SimulationStep> m_steps;
    int m_forMs, m_everyMs;
    QList<Trace> m_traces;
    QHash<qsizetype, QString> m_probes;       ///< The names in the program, by trace
    QMap<qsizetype, InputValue> m_inputs;     ///< What the inputs have now, by trace
    std::multimap<double, qsizetype> m_due;   ///< The steps to come, by their time. Those of one time stay in order
    QList<Change> m_changes;
    double m_nextRow = 0;
    QJsonArray m_rows;
};

} // namespace

CommandResult simulateProject(const QJsonObject& given)
{
    return Simulation(given).run(given);
}
