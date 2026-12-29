#include "stdafx.h"
#include "CompilationController.h"
#include "SheetController.h"
#include "../boards/BoardChange.h"
#include "../boards/BoardPanel.h"
#include "../canvas/NodeGraphicsView.h"
#include "../circuit/CanvasCircuit.h"
#include "../compiler/ModuleExpansion.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../models/RecordingConfig.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../panels/ConsolePanel.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include <QtCore/QCryptographicHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTabWidget>
#include <algorithm>
#include <numeric>

namespace {

/** The same circuit, with its elements in the order of their names */
Circuit sortedByName(const Circuit& circuit)
{
    QList<int> order(circuit.elements.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&circuit](int a, int b) { return circuit.elements.at(a).compilerName() < circuit.elements.at(b).compilerName(); });

    Circuit sorted;
    sorted.variables = circuit.variables;
    QList<int> places(order.size()); // the new place of each element
    for (const int place : std::as_const(order)) {
        places[place] = static_cast<int>(sorted.elements.size());
        sorted.elements.append(circuit.elements.at(place));
    }
    for (const CircuitWire& wire : circuit.wires)
        sorted.wires.append(CircuitWire{{places.at(wire.from.element), wire.from.pin}, {places.at(wire.to.element), wire.to.pin}});
    return sorted;
}

} // namespace

CompilationController::CompilationController(ProjectModel* project, SheetController* sheets, DockLayoutManager* docks, QLabel* statusLabel, QObject* parent)
    : QObject(parent)
    , m_projectModel(project)
    , m_sheets(sheets)
    , m_docks(docks)
    , m_panels(docks->panels())
    , m_statusLabel(statusLabel)
    , m_circuitTimer(new QTimer(this))
{
    m_circuitTimer->setSingleShot(true);
    m_circuitTimer->setInterval(400); // a pause in typing: the check takes up to 0.1 s in a large project
    connect(m_circuitTimer, &QTimer::timeout, this, &CompilationController::syncCircuitUsage);
    connect(m_circuitTimer, &QTimer::timeout, this, &CompilationController::circuitSettled);
}

CompileResult CompilationController::compileCircuit()
{
    const Sheets sheets = collectSheets();
    if (sheets.nodes.isEmpty()) {
        m_panels.console->logWarning("Cannot compile: No elements found in project sheets.");
        return CompileResult();
    }
    m_panels.console->logInfo(QString("Compiling project (%1 sheet%2, %3)...")
        .arg(m_sheets->tabWidget()->count()).arg(m_sheets->tabWidget()->count() == 1 ? "" : "s").arg(sheets.size()));

    const BoardProfile board = m_panels.board->currentProfile();
    m_latestResult = compileFor(sheets, board);
    m_usedFeatures = usedFeaturesOf(sheets.nodes, m_latestResult);
    keepStatistics(statisticsOf(m_latestResult, board.name()));
    keepProgram(m_latestResult);
    m_panels.disassembly->setDisassembly(m_latestResult.disassemblyText, pinNames());
    if (m_latestResult.success) reportSuccess(m_latestResult);
    else reportFailure(m_latestResult, sheets, board);

    emit compilationFinished(m_latestResult.success, m_latestResult);
    return m_latestResult;
}

// --- What a compile is of

QString CompilationController::Sheets::size() const
{
    return QString("%1 elements, %2 connections").arg(nodes.size()).arg(connections.size());
}

CompilationController::Sheets CompilationController::collectSheets() const
{
    Sheets sheets;
    const QTabWidget* tabs = m_sheets->tabWidget();
    for (int i = 0; i < tabs->count(); ++i) {
        const auto* view = qobject_cast<NodeGraphicsView*>(tabs->widget(i)); // the page of a module is another widget
        if (!view || !view->scene()) continue;
        for (QGraphicsItem* item : view->scene()->items()) {
            if (auto* node = dynamic_cast<NodeBase*>(item)) sheets.nodes.append(node);
            else if (auto* connection = dynamic_cast<NodeConnection*>(item)) sheets.connections.append(connection);
        }
    }
    return sheets;
}

CompileResult CompilationController::compileFor(const Sheets& sheets, const BoardProfile& board) const
{
    return CircuitCompiler().compile(sheets.nodes, sheets.connections, board,
                              m_projectModel->optLevel(), m_projectModel->pinAliases(), {},
                              m_projectModel->scanRateHz(), m_projectModel->safetyMarginPct(),
                              m_projectModel->eventRecorderConfig(), m_projectModel->serConfig(), m_projectModel);
}

CompilationController::UsedFeatures CompilationController::usedFeaturesOf(const QList<NodeBase*>& allNodes, const CompileResult& res)
{
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = (res.complexCount > 0);
    int dspCount = 0;
    for (NodeBase* n : allNodes) {
        if (!n) continue;
        QString t = n->nodeType().toUpper();
        if (ElementSpecs::usesProtection(t)) usesProt = true;
        if (t == "I2C" || t == "SPI") usesBus = true;
        if (ElementSpecs::usesDsp(t)) {
            usesDsp = true;
            dspCount++;
        }
        if (ElementSpecs::usesComplex(t)) {
            usesComplex = true;
        }
    }
    return {usesProt, usesBus, usesDsp, usesComplex, dspCount};
}

QStringList CompilationController::conflictsWith(const BoardProfile& board) const
{
    return conflicts(m_latestResult, m_usedFeatures, board);
}

QStringList CompilationController::conflicts(const CompileResult& res, const UsedFeatures& used, const BoardProfile& board)
{
    QStringList errors;
    board.validateCircuit(res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
                          res.timerCount, res.counterCount, res.binaryData.size(),
                          used.protection, used.serialBus, errors, res.ainCount,
                          used.dsp, used.dspFilters,
                          res.complexCount, res.intCount, res.memory.total(), used.complex,
                          res.scanRateHz, res.abstractCycles, res.safetyMarginPct, res.aoutCount);
    return errors;
}

QStringList CompilationController::checkBoard(const BoardProfile& board) const
{
    const Sheets sheets = collectSheets();
    if (sheets.nodes.isEmpty()) return {};
    const CompileResult res = compileFor(sheets, board);
    QStringList problems;
    if (!res.success) {
        for (const QString& line : res.errorMessage.split('\n', Qt::SkipEmptyParts)) problems << line.trimmed();
        if (problems.isEmpty()) problems << QString("It doesn't compile.");
    } else {
        problems = conflicts(res, usedFeaturesOf(sheets.nodes, res), board);
    }
    static const QRegularExpression prefix("^\\s*Board Validation Error:\\s*");
    for (QString& problem : problems) problem.remove(prefix);
    return problems;
}

QString CompilationController::fingerprint() const
{
    // What the compiler gets: the sheets with their modules expanded, but not where things are drawn
    const Sheets drawn = collectSheets();
    const BoardProfile board = m_panels.board->currentProfile();
    const QMap<QString, QString> aliases = m_projectModel->pinAliases();

    // The order of the elements names the copies in a module, and a click on the sheet can change it
    Circuit circuit = sortedByName(circuitOf(drawn.nodes, drawn.connections));
    ModuleCircuits modules = moduleCircuitsOf(drawn.nodes, m_projectModel);
    for (ModuleCircuit& module : modules) module.circuit = sortedByName(module.circuit);
    const Circuit sheets = circuit;
    QString problem;
    if (!expandModules(circuit, modules, aliases, problem)) circuit = sheets; // the problem says which circuit it is then

    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(problem.toUtf8());
    if (!circuit.elements.isEmpty()) {
        const QString json = CircuitCompiler::graphToJson(circuit, board, QString(), aliases, {},
                                                          m_projectModel->scanRateHz(),
                                                          m_projectModel->safetyMarginPct(),
                                                          m_projectModel->eventRecorderConfig(),
                                                          m_projectModel->serConfig());
        // The wires have no names to sort them by, so sort the lists as text
        QJsonObject root = QJsonDocument::fromJson(json.toUtf8()).object();
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (!it.value().isArray()) continue;
            QStringList items;
            for (const QJsonValue& v : it.value().toArray())
                items << QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact));
            items.sort();
            it.value() = items.join('\n');
        }
        hash.addData(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
    hash.addData(QByteArray::number(m_projectModel->optLevel()));

    QSet<QString> types;
    for (const CircuitElement& element : std::as_const(circuit.elements)) types.insert(element.nodeType());
    // The board, with only the custom elements that the circuit uses: the others don't change the program
    QJsonObject id = QJsonDocument::fromJson(BoardChange::identity(board)).object();
    id.remove("custom");
    QStringList used;
    for (const CustomNodeDefinition& def : board.customNodes())
        if (types.contains(def.typeId)) used << QString("%1=%2").arg(def.typeId).arg(def.functionId);
    used.sort();
    id["custom"] = used.join(',');
    hash.addData(QJsonDocument(id).toJson(QJsonDocument::Compact));
    return QString::fromLatin1(hash.result().toHex());
}

// --- What came out of it

CompileStats CompilationController::statisticsOf(const CompileResult& res, const QString& boardName) const
{
    CompileStats stats;
    stats.valid = true;
    stats.succeeded = res.success;
    stats.compiledAt = QDateTime::currentDateTime();
    stats.boardName = boardName;
    stats.fingerprint = fingerprint();
    stats.din = res.dinCount; stats.dout = res.doutCount; stats.ain = res.ainCount; stats.aout = res.aoutCount;
    stats.boolRegs = res.boolRegCount; stats.floatRegs = res.floatCount; stats.intRegs = res.intCount; stats.complexRegs = res.complexCount;
    stats.timers = res.timerCount; stats.counters = res.counterCount; stats.dspFilters = m_usedFeatures.dspFilters;
    stats.programBytes = res.binaryData.size(); stats.workspaceBytes = res.memory.total();
    stats.keptRoomBytes = res.keptRoomBytes; stats.keptValuesBytes = res.keptValuesBytes;
    stats.keptChangesBytes = res.keptChangesBytes; stats.keptRecordsBytes = res.keptRecordsBytes;
    stats.keepsValues = res.keepsValues; stats.keepsChanges = res.keepsChanges; stats.keepsRecords = res.keepsRecords;
    stats.usesProtection = m_usedFeatures.protection; stats.usesSerialBus = m_usedFeatures.serialBus;
    stats.usesDsp = m_usedFeatures.dsp; stats.usesComplex = m_usedFeatures.complex;
    stats.instructions = res.instructionCount;
    stats.crc32 = res.crc32;
    stats.optLevel = m_projectModel->optLevel();
    if (res.success && res.abstractCycles > 0) {
        stats.hasTiming = true;
        stats.scanPeriodUs = res.scanRateHz > 0 ? static_cast<quint32>(1000000 / res.scanRateHz) : 0;
        stats.worstCaseUs = static_cast<quint32>(qMax(0.0, res.estimatedExecUs));
        stats.marginUs = stats.scanPeriodUs > stats.worstCaseUs ? stats.scanPeriodUs - stats.worstCaseUs : 0;
        stats.marginPct = stats.scanPeriodUs > 0 ? static_cast<quint16>(stats.marginUs * 100 / stats.scanPeriodUs) : 0;
        stats.feasible = stats.scanPeriodUs == 0 || stats.worstCaseUs <= stats.scanPeriodUs;
        stats.abstractCycles = res.abstractCycles;
        stats.safetyMarginPct = static_cast<quint16>(res.safetyMarginPct);
    }
    return stats;
}

// What it found stays with the project
void CompilationController::keepStatistics(const CompileStats& stats)
{
    const CompileStats& before = m_projectModel->compileStats();
    const bool changed = !before.valid || before.fingerprint != stats.fingerprint || before.crc32 != stats.crc32
                         || before.succeeded != stats.succeeded;
    m_projectModel->setCompileStats(stats);
    if (changed) m_projectModel->setModified(true); // saved with the project
    m_panels.board->showStatistics(stats, false);
}

void CompilationController::keepProgram(const CompileResult& res)
{
    if (!res.success) {
        m_latestBinary.clear();
        m_latestCHeader.clear();
        return;
    }
    m_latestBinary = res.binaryData;
    m_latestCHeader = res.cHeaderCode;
    m_recordedLevels = res.recordedLevels + m_recordedLevels;
    while (m_recordedLevels.size() > 30) m_recordedLevels.removeLast();
    if (!res.ser.compiled.isEmpty()) m_serPrograms.prepend(res.ser);
    while (m_serPrograms.size() > 10) m_serPrograms.removeLast();
}

void CompilationController::clearResults()
{
    m_latestBinary.clear();
    m_latestCHeader.clear();
    m_projectModel->setCompileStats({});
    m_panels.board->clearResults();
}

/** The names that the project gives the pins, and then those of the board */
QMap<QString, QString> CompilationController::pinNames() const
{
    QMap<QString, QString> names = m_projectModel->pinAliases();
    const auto add = [&names](const auto& pins) {
        for (const auto& pin : pins) {
            if (!pin.alias.isEmpty() && !names.contains(pin.address)) names[pin.address] = pin.alias;
        }
    };
    const BoardProfile& board = m_panels.board->currentProfile();
    add(board.inputPins());
    add(board.outputPins());
    add(board.analogPins());
    add(board.analogOutputPins());
    return names;
}

// --- Telling the user

namespace {

QString optimizationNote(const CompileResult& res)
{
    if (res.eliminatedInstructions <= 0 && res.eliminatedRegisters <= 0) return QString();
    return QString(" [Optimized: -%1 instrs, -%2 regs]").arg(res.eliminatedInstructions).arg(res.eliminatedRegisters);
}

QString timingNote(const CompileResult& res)
{
    if (res.abstractCycles <= 0) return QString();
    QString note = QString(" | Timing: %1 abstract cycles").arg(res.abstractCycles);
    if (res.estimatedExecUs > 0.0) note += QString(", est. scan %1 µs").arg(res.estimatedExecUs, 0, 'f', 1);
    if (res.scanRateHz > 0) {
        const double periodUs = 1000000.0 / res.scanRateHz;
        const double marginUs = periodUs - res.estimatedExecUs;
        note += QString(" (Fixed %1 Hz, %2 µs period, margin: %3 µs / %4%)")
                    .arg(res.scanRateHz)
                    .arg(periodUs, 0, 'f', 1)
                    .arg(marginUs, 0, 'f', 1)
                    .arg(marginUs > 0 ? (marginUs / periodUs * 100.0) : 0.0, 0, 'f', 1);
    }
    return note;
}

QString containerNote(const CompileResult& res)
{
    const QString container = res.isChunkedContainer ? "v13 Chunked Container (LEB2)" : "v12 Flat Container (LEB1)";
    const QString signature = res.isSigned ? QString(" | Signed [Ed25519: %1...]").arg(res.signatureHex.left(16)) : " | Unsigned";
    const QString rates = res.multiRateEnabled ? QString(" | Multi-Rate: Fast (%1 instrs), Med (/%2), Slow (/%3)").arg(res.rateFastCount).arg(res.rateMedDiv).arg(res.rateSlowDiv) : "";
    return QString("  Container Format: %1%2%3").arg(container, signature, rates);
}

} // namespace

void CompilationController::reportSuccess(const CompileResult& res)
{
    m_docks->disasmDock()->raise();

    const int opt = m_projectModel->optLevel();
    const QString crc = QString("%1").arg(res.crc32, 8, 16, QChar('0')).toUpper();
    ConsolePanel* console = m_panels.console;
    console->logInfo(QString("Compilation SUCCEEDED (-O%1): %2 instructions, %3 bytes (.lebin), CRC32: 0x%4%5%6")
                         .arg(opt).arg(res.instructionCount).arg(res.binaryData.size())
                         .arg(crc, optimizationNote(res), timingNote(res)));
    console->logInfo(containerNote(res));
    console->logInfo("  " + res.compiler);
    m_panels.board->updateSecurityStatus(res.isSigned, res.isChunkedContainer);
    m_panels.board->updateMultiRateCadence(res.multiRateEnabled, res.scanRateHz, res.rateMedDiv, res.rateSlowDiv);
    for (const QString& w : res.warnings) {
        console->logWarning((w.startsWith("Warning:") || w.startsWith("[")) ? w : QString("Warning: %1").arg(w));
    }
    m_statusLabel->setText(QString("Compiled (-O%1): %2 instructions, CRC32: 0x%3%4")
                               .arg(opt).arg(res.instructionCount).arg(crc, optimizationNote(res)));
}

void CompilationController::reportFailure(const CompileResult& res, const Sheets& sheets, const BoardProfile& board)
{
    m_docks->consoleDock()->show();
    m_docks->consoleDock()->raise();

    const int opt = m_projectModel->optLevel();
    ConsolePanel* console = m_panels.console;
    console->logError(QString("COMPILATION FAILED [%1 | -O%2]:").arg(board.name()).arg(opt));
    for (const QString& line : res.errorMessage.split('\n', Qt::SkipEmptyParts)) console->logError(QString("  [Error] %1").arg(line.trimmed()));
    for (const QString& w : res.warnings) console->logWarning(QString("  [Warning] %1").arg(w.trimmed()));

    const int tabs = m_sheets->tabWidget()->count();
    console->logInfo(QString("  Circuit Scope: %1 sheet%2, %3 | Target: %4 (%5)")
                         .arg(tabs).arg(tabs == 1 ? "" : "s").arg(sheets.size(), board.name(), board.targetArch()));
    for (const QString& conflict : conflictsWith(board)) console->logError(QString("  [Hardware Budget Exceeded] %1").arg(conflict));
    m_statusLabel->setText(QString("Compilation FAILED (-O%1) — See System Log for details").arg(opt));
}

// Note: watchCircuit() and syncCircuitUsage() are in CompilationController_Usage.cpp.
