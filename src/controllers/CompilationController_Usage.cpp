#include "stdafx.h"
#include "CompilationController.h"
#include "../boards/BoardPanel.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "le_process_image.h"
#include <QtCore/QTimer>

namespace {

/** What the elements on the sheets take of the board, before a compile says it exactly */
struct ElementCounts
{
    int din = 0, dout = 0, ain = 0, aout = 0;
    int boolRegs = 0, floatRegs = 0, intRegs = 0, complexRegs = 0;
    int timers = 0, counters = 0, dspFilters = 0;
    bool protection = false, serialBus = false, complex = false;

    int instructions() const { return din + dout + boolRegs + floatRegs + intRegs + complexRegs + timers + counters + dspFilters; }
    int stateBytes() const { return timers * 16 + counters * 8 + dspFilters * 24; }
};

bool isFilter(const QString& type)
{
    static const QSet<QString> others = {"MOVING_AVG", "RATE_LIMITER", "DEADBAND", "WASHOUT", "PEAK_DETECTOR", "RMS", "MEDIAN",
                                         "DERIVATIVE", "ZERO_CROSSING", "LUT_1D", "LUT", "TOTALIZER", "MIN_MAX_HOLD"};
    return type.contains("FILTER") || others.contains(type);
}

ElementCounts countElements(const QList<NodeBase*>& nodes)
{
    ElementCounts n;
    for (const NodeBase* node : nodes) {
        const QString t = node->nodeType().toUpper();
        if (t == "INPUT" || t == "DIGITALINPUT") n.din++;
        else if (t == "OUTPUT" || t == "DIGITALOUTPUT") n.dout++;
        else if (t == "AIN" || t == "ANALOGINPUT") n.ain++;
        else if (t == "AOUT" || t == "ANALOGOUTPUT") n.aout++;
        else if (t == "BOOLREGISTER" || t == "BOOL_REGISTER") n.boolRegs++;
        else if (t == "FLOATREGISTER" || t == "FLOAT_REGISTER") n.floatRegs++;
        else if (t == "INTREGISTER" || t == "INTEGERREGISTER" || t == "INT_REGISTER") n.intRegs++;
        else if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER") { n.complexRegs++; n.complex = true; }
        else if (t == "TON" || t == "TOF" || t == "TP") n.timers++;
        else if (t == "CTU" || t == "CTD" || t == "CTUD") n.counters++;

        if (ElementSpecs::usesProtection(t)) n.protection = true;
        if (t == "I2C" || t == "SPI") n.serialBus = true;
        if (isFilter(t)) n.dspFilters++;
        if (ElementSpecs::usesComplex(t)) n.complex = true;
    }
    return n;
}

int registerBytes(const ElementCounts& n)
{
    le_header_t header{};
    header.digital_in_count = static_cast<quint16>(n.din);
    header.digital_out_count = static_cast<quint16>(n.dout);
    header.bool_reg_count = static_cast<quint16>(n.boolRegs);
    header.float_reg_count = static_cast<quint16>(n.floatRegs);
    header.int_reg_count = static_cast<quint16>(n.intRegs);
    header.complex_reg_count = static_cast<quint16>(n.complexRegs);
    header.analog_in_count = static_cast<quint16>(n.ain);
    header.analog_out_count = static_cast<quint16>(n.aout);
    return static_cast<int>(le_process_image_regs_len(&header));
}

} // namespace

void CompilationController::watchCircuit(NodeGraph* graph)
{
    if (!graph) return;
    connect(graph, &NodeGraph::graphChanged, this, &CompilationController::circuitChanged, Qt::UniqueConnection);
    connect(graph, &NodeGraph::graphChanged, m_projectModel, &ProjectModel::markModified, Qt::UniqueConnection);
}

void CompilationController::circuitChanged()
{
    m_circuitTimer->start();
}

void CompilationController::syncCircuitUsage()
{
    // After a compile the meters show what it found, with a * once the circuit is another
    const CompileStats& stats = m_projectModel->compileStats();
    if (stats.valid) m_panels.board->showStatistics(stats, fingerprint() != stats.fingerprint);
    else showEstimate();
    emit usageSynced();
}

void CompilationController::showEstimate()
{
    const ElementCounts n = countElements(collectSheets().nodes);
    const int programBytes = static_cast<int>(sizeof(le_header_t)) + n.instructions() * static_cast<int>(sizeof(le_instruction_t));
    m_panels.board->updateUsage(n.din, n.dout, n.boolRegs, n.floatRegs, n.timers, n.counters, programBytes,
                                n.protection, n.serialBus, n.ain, n.intRegs, n.complexRegs, registerBytes(n) + n.stateBytes(),
                                n.dspFilters > 0, n.dspFilters, n.complex, n.aout);
    m_panels.board->showEstimate();
}
