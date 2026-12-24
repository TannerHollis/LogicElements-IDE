#include "stdafx.h"
#include "../circuit/CanvasCircuit.h"
#include "../compiler/ModuleExpansion.h"
#include "../elements/ElementSpec.h"
#include "CompilationController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../models/ProjectModel.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardChange.h"
#include <QtCore/QCryptographicHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include "../panels/ConsolePanel.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "../models/RecordingConfig.h"
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QDockWidget>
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

CompilationController::CompilationController(QObject* parent)
    : QObject(parent)
{
}

void CompilationController::setContext(QTabWidget* tabWidget,
                                        ProjectModel* projectModel,
                                        BoardPanel* boardPanel,
                                        ConsolePanel* consolePanel,
                                        InteractiveDisassemblyViewer* disasmViewer,
                                        QDockWidget* disasmDock,
                                        QDockWidget* consoleDock,
                                        QLabel* statusLabel,
                                        CircuitCompiler* compiler)
{
    m_tabWidget = tabWidget;
    m_projectModel = projectModel;
    m_boardPanel = boardPanel;
    m_consolePanel = consolePanel;
    m_disasmViewer = disasmViewer;
    m_disasmDock = disasmDock;
    m_consoleDock = consoleDock;
    m_statusLabel = statusLabel;
    m_compiler = compiler;
}

CompileResult CompilationController::compileCircuit()
{
    CompileResult emptyRes;
    emptyRes.success = false;

    if (!m_tabWidget || !m_compiler) {
        if (m_consolePanel) m_consolePanel->logError("Compilation failed: Compiler or view context not set.");
        return emptyRes;
    }

    // Collect all nodes and connections across all open project sheets
    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;
    collectSheets(allNodes, allConnections);

    if (allNodes.isEmpty()) {
        if (m_consolePanel) m_consolePanel->logWarning("Cannot compile: No elements found in project sheets.");
        return emptyRes;
    }

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Compiling project (%1 sheet%2, %3 elements, %4 connections)...")
            .arg(m_tabWidget->count())
            .arg(m_tabWidget->count() == 1 ? "" : "s")
            .arg(allNodes.size())
            .arg(allConnections.size()));
    }

    int opt = m_projectModel ? m_projectModel->optLevel() : 2;
    BoardProfile currentProfile = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();

    CompileResult res = compileFor(allNodes, allConnections, currentProfile);

    // Update board panel usage bars
    m_usedFeatures = usedFeaturesOf(allNodes, res);
    const bool usesProt = m_usedFeatures.protection, usesBus = m_usedFeatures.serialBus;
    const bool usesDsp = m_usedFeatures.dsp, usesComplex = m_usedFeatures.complex;
    const int dspCount = m_usedFeatures.dspFilters;
    m_latestResult = res;

    // What it found stays with the project
    CompileStats stats;
    stats.valid = true;
    stats.succeeded = res.success;
    stats.compiledAt = QDateTime::currentDateTime();
    stats.boardName = currentProfile.name();
    stats.fingerprint = fingerprint();
    stats.din = res.dinCount; stats.dout = res.doutCount; stats.ain = res.ainCount; stats.aout = res.aoutCount;
    stats.boolRegs = res.boolRegCount; stats.floatRegs = res.floatCount; stats.intRegs = res.intCount; stats.complexRegs = res.complexCount;
    stats.timers = res.timerCount; stats.counters = res.counterCount; stats.dspFilters = dspCount;
    stats.programBytes = res.binaryData.size(); stats.workspaceBytes = res.memory.total();
    stats.keptRoomBytes = res.keptRoomBytes; stats.keptValuesBytes = res.keptValuesBytes;
    stats.keptChangesBytes = res.keptChangesBytes; stats.keptRecordsBytes = res.keptRecordsBytes;
    stats.keepsValues = res.keepsValues; stats.keepsChanges = res.keepsChanges; stats.keepsRecords = res.keepsRecords;
    stats.usesProtection = usesProt; stats.usesSerialBus = usesBus; stats.usesDsp = usesDsp; stats.usesComplex = usesComplex;
    stats.instructions = res.instructionCount;
    stats.crc32 = res.crc32;
    stats.optLevel = opt;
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
    if (m_projectModel) {
        const CompileStats& before = m_projectModel->compileStats();
        const bool changed = !before.valid || before.fingerprint != stats.fingerprint || before.crc32 != stats.crc32
                             || before.succeeded != stats.succeeded;
        m_projectModel->setCompileStats(stats);
        if (changed) m_projectModel->setModified(true); // saved with the project
    }
    if (m_boardPanel) m_boardPanel->showStatistics(stats, false);

    QMap<QString, QString> allAliases;
    if (m_projectModel) {
        allAliases = m_projectModel->pinAliases();
    }
    if (m_boardPanel) {
        const auto& prof = m_boardPanel->currentProfile();
        for (const auto& pin : prof.inputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.outputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogOutputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
    }

    if (res.success) {
        m_latestBinary = res.binaryData;
        m_recordedLevels = res.recordedLevels + m_recordedLevels;
        while (m_recordedLevels.size() > 30) m_recordedLevels.removeLast();
        if (!res.ser.compiled.isEmpty()) m_serPrograms.prepend(res.ser);
        while (m_serPrograms.size() > 10) m_serPrograms.removeLast();
        m_latestCHeader = res.cHeaderCode;
        if (m_disasmViewer) {
            m_disasmViewer->setDisassembly(res.disassemblyText, allAliases);
        }
        if (m_disasmDock) {
            m_disasmDock->raise();
        }

        QString optMsg;
        if (res.eliminatedInstructions > 0 || res.eliminatedRegisters > 0) {
            optMsg = QString(" [Optimized: -%1 instrs, -%2 regs]").arg(res.eliminatedInstructions).arg(res.eliminatedRegisters);
        }
        QString timingMsg;
        if (res.abstractCycles > 0) {
            timingMsg = QString(" | Timing: %1 abstract cycles").arg(res.abstractCycles);
            if (res.estimatedExecUs > 0.0) {
                timingMsg += QString(", est. scan %1 µs").arg(res.estimatedExecUs, 0, 'f', 1);
            }
            if (res.scanRateHz > 0) {
                double periodUs = 1000000.0 / res.scanRateHz;
                double marginUs = periodUs - res.estimatedExecUs;
                timingMsg += QString(" (Fixed %1 Hz, %2 µs period, margin: %3 µs / %4%)")
                             .arg(res.scanRateHz)
                             .arg(periodUs, 0, 'f', 1)
                             .arg(marginUs, 0, 'f', 1)
                             .arg(marginUs > 0 ? (marginUs / periodUs * 100.0) : 0.0, 0, 'f', 1);
            }
        }
        QString crcStr = QString("%1").arg(res.crc32, 8, 16, QChar('0')).toUpper();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Compilation SUCCEEDED (-O%1): %2 instructions, %3 bytes (.lebin), CRC32: 0x%4%5%6")
                                    .arg(opt)
                                    .arg(res.instructionCount).arg(res.binaryData.size())
                                    .arg(crcStr)
                                    .arg(optMsg)
                                    .arg(timingMsg));

            QString containerType = res.isChunkedContainer ? "v13 Chunked Container (LEB2)" : "v12 Flat Container (LEB1)";
            QString secMsg = res.isSigned ? QString(" | Signed [Ed25519: %1...]").arg(res.signatureHex.left(16)) : " | Unsigned";
            QString mrMsg = res.multiRateEnabled ? QString(" | Multi-Rate: Fast (%1 instrs), Med (/%2), Slow (/%3)").arg(res.rateFastCount).arg(res.rateMedDiv).arg(res.rateSlowDiv) : "";
            m_consolePanel->logInfo(QString("  Container Format: %1%2%3").arg(containerType, secMsg, mrMsg));
        }

        if (m_boardPanel) {
            m_boardPanel->updateSecurityStatus(res.isSigned, res.isChunkedContainer);
            m_boardPanel->updateMultiRateCadence(res.multiRateEnabled, res.scanRateHz, res.rateMedDiv, res.rateSlowDiv);
        }
        if (m_consolePanel) {
            for (const QString& w : res.warnings) {
                m_consolePanel->logWarning((w.startsWith("Warning:") || w.startsWith("[")) ? w : QString("Warning: %1").arg(w));
            }
        }
        if (m_statusLabel) {
            m_statusLabel->setText(QString("Compiled (-O%1): %2 instructions, CRC32: 0x%3%4")
                                   .arg(opt)
                                   .arg(res.instructionCount).arg(crcStr)
                                   .arg(optMsg));
        }
    } else {
        m_latestBinary.clear();
        m_latestCHeader.clear();
        if (m_disasmViewer) {
            m_disasmViewer->setDisassembly(res.disassemblyText, allAliases);
        }

        if (m_consoleDock) {
            m_consoleDock->show();
            m_consoleDock->raise();
        }

        if (m_consolePanel) {
            m_consolePanel->logError(QString("COMPILATION FAILED [%1 | -O%2]:")
                                     .arg(currentProfile.name())
                                     .arg(opt));

            QStringList errLines = res.errorMessage.split('\n', Qt::SkipEmptyParts);
            for (const QString& line : errLines) {
                m_consolePanel->logError(QString("  [Error] %1").arg(line.trimmed()));
            }

            for (const QString& w : res.warnings) {
                m_consolePanel->logWarning(QString("  [Warning] %1").arg(w.trimmed()));
            }

            m_consolePanel->logInfo(QString("  Circuit Scope: %1 sheet%2, %3 elements, %4 connections | Target: %5 (%6)")
                                    .arg(m_tabWidget->count())
                                    .arg(m_tabWidget->count() == 1 ? "" : "s")
                                    .arg(allNodes.size())
                                    .arg(allConnections.size())
                                    .arg(currentProfile.name())
                                    .arg(currentProfile.targetArch()));

            for (const QString& conflict : conflictsWith(currentProfile)) {
                m_consolePanel->logError(QString("  [Hardware Budget Exceeded] %1").arg(conflict));
            }
        }

        if (m_statusLabel) {
            m_statusLabel->setText(QString("Compilation FAILED (-O%1) — See System Log for details").arg(opt));
        }
    }

    emit compilationFinished(res.success, res);
    return res;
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
    QList<NodeBase*> nodes;
    QList<NodeConnection*> connections;
    collectSheets(nodes, connections);
    if (nodes.isEmpty() || !m_compiler) return {};
    const CompileResult res = compileFor(nodes, connections, board);
    QStringList problems;
    if (!res.success) {
        for (const QString& line : res.errorMessage.split('\n', Qt::SkipEmptyParts)) problems << line.trimmed();
        if (problems.isEmpty()) problems << QString("It doesn't compile.");
    } else {
        problems = conflicts(res, usedFeaturesOf(nodes, res), board);
    }
    static const QRegularExpression prefix("^\\s*Board Validation Error:\\s*");
    for (QString& problem : problems) problem.remove(prefix);
    return problems;
}

QString CompilationController::fingerprint() const
{
    // What the compiler gets: the sheets with their modules expanded, but not where things are drawn
    QList<NodeBase*> nodes;
    QList<NodeConnection*> connections;
    collectSheets(nodes, connections);
    const BoardProfile board = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();
    const QMap<QString, QString> aliases = m_projectModel ? m_projectModel->pinAliases() : QMap<QString, QString>{};

    // The order of the elements names the copies in a module, and a click on the sheet can change it
    Circuit circuit = sortedByName(circuitOf(nodes, connections));
    ModuleCircuits modules = moduleCircuitsOf(nodes, m_projectModel);
    for (ModuleCircuit& module : modules) module.circuit = sortedByName(module.circuit);
    const Circuit sheets = circuit;
    QString problem;
    if (!expandModules(circuit, modules, aliases, problem)) circuit = sheets; // the problem says which circuit it is then

    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(problem.toUtf8());
    if (!circuit.elements.isEmpty()) {
        const QString json = CircuitCompiler::graphToJson(circuit, board, QString(), aliases, {},
                                                          m_projectModel ? m_projectModel->scanRateHz() : 0,
                                                          m_projectModel ? m_projectModel->safetyMarginPct() : 150,
                                                          m_projectModel ? m_projectModel->eventRecorderConfig() : EventRecorderConfig{},
                                                          m_projectModel ? m_projectModel->serConfig() : SerConfig{});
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
    if (m_projectModel) hash.addData(QByteArray::number(m_projectModel->optLevel()));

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

void CompilationController::collectSheets(QList<NodeBase*>& allNodes, QList<NodeConnection*>& allConnections) const
{
    if (!m_tabWidget) return;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) continue;
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (view && view->scene()) {
            for (QGraphicsItem* item : view->scene()->items()) {
                NodeBase* n = dynamic_cast<NodeBase*>(item);
                if (n && !allNodes.contains(n)) {
                    allNodes.append(n);
                }
                NodeConnection* c = dynamic_cast<NodeConnection*>(item);
                if (c && !allConnections.contains(c)) {
                    allConnections.append(c);
                }
            }
        }
    }
}

CompileResult CompilationController::compileFor(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections,
                                                const BoardProfile& board) const
{
    return m_compiler->compile(
        nodes,
        connections,
        board,
        m_projectModel ? m_projectModel->optLevel() : 2,
        m_projectModel ? m_projectModel->pinAliases() : QMap<QString, QString>{},
        {},
        m_projectModel ? m_projectModel->scanRateHz() : 0,
        m_projectModel ? m_projectModel->safetyMarginPct() : 150,
        m_projectModel ? m_projectModel->eventRecorderConfig() : EventRecorderConfig{},
        m_projectModel ? m_projectModel->serConfig() : SerConfig{},
        m_projectModel);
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
