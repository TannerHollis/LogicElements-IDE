#include "stdafx.h"
#include "CircuitCompiler.h"
#include "CompilerLibrary.h"
#include "ModuleExpansion.h"
#include "ElementExpansion.h"
#include "CompilerNames.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../circuit/CanvasCircuit.h"
#include "../nodes/NodeBase.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../nodes/NodeFactory.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>
#include <QtCore/QRandomGenerator>
#include <iostream>
#include "le_binary.h"
#include "le_loader.h"
#include "le_process_image.h"
#include "../models/RecordingConfig.h"

namespace {

CompileResult failed(const QString& message)
{
    CompileResult result;
    result.errorMessage = message;
    return result;
}

CircuitCompiler::Options optionsOf(const ProjectModel& project, int optLevel)
{
    CircuitCompiler::Options opts;
    opts.optLevel = optLevel;
    opts.emitChunkedContainer = project.emitChunkedContainer();
    opts.simplifyBoolean = project.simplifyBoolean();
    opts.fuseInstructions = project.fuseInstructions();
    opts.enableMultiRate = project.enableMultiRate();
    opts.rateMedDiv = project.rateMedDiv();
    opts.rateSlowDiv = project.rateSlowDiv();
    opts.signBinary = project.signBinary();
    opts.ed25519SecretKeyHex = project.ed25519SecretKeyHex();
    return opts;
}

/** The aliases without those of pins that only the project's former board has */
QMap<QString, QString> aliasesOn(const BoardProfile& board, QMap<QString, QString> aliases)
{
    for (const QString& address : aliases.keys()) {
        PinKind kind;
        int index = 0;
        if (BoardProfile::parsePinAddress(address, &kind, &index) && !board.hasPin(address)) aliases.remove(address);
    }
    return aliases;
}

/** The board with the custom elements of the circuit, which it may not describe itself */
QString boardJsonFor(const Circuit& circuit, const BoardProfile& board)
{
    QJsonObject json = board.toJson();
    QJsonArray customNodes = json.value("custom_nodes").toArray();
    QSet<QString> described;
    for (const auto& node : customNodes) described.insert(node.toObject().value("type_id").toString());
    const auto describe = [&](const CustomNodeDefinition& node) {
        if (described.contains(node.typeId)) return;
        customNodes.append(node.toJson());
        described.insert(node.typeId);
    };
    for (const CircuitElement& element : circuit.elements) {
        const QString type = element.nodeType();
        if (element.custom) describe(*element.custom);
        else if (board.hasCustomNode(type)) describe(*board.findCustomNode(type));
        else if (NodeFactory::instance()->isCustomNodeType(type)) describe(NodeFactory::instance()->getCustomNodeDefinition(type));
    }
    if (!customNodes.isEmpty()) json["custom_nodes"] = customNodes;
    return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
}

le_compiler_options_t libraryOptions(int optLevel, const CircuitCompiler::Options* options)
{
    le_compiler_options_t library = le_compiler_options_init(static_cast<le_opt_level_t>(optLevel));
    if (options) {
        library.emit_chunked_container = options->emitChunkedContainer ? 1 : 0;
        library.simplify_boolean = options->simplifyBoolean ? 1 : 0;
        library.fuse_instructions = options->fuseInstructions ? 1 : 0;
        library.enable_multi_rate = options->enableMultiRate ? 1 : 0;
        library.rate_med_div = options->rateMedDiv > 0 ? options->rateMedDiv : 48;
        library.rate_slow_div = options->rateSlowDiv > 0 ? options->rateSlowDiv : 480;
    }
    return library;
}

/** Signs the program with this key of 64 bytes, if both are there. Otherwise the result stays unsigned. */
void sign(CompileResult& result, const QString& secretKeyHex, const CompilerLibrary& compiler)
{
    const QByteArray key = QByteArray::fromHex(secretKeyHex.trimmed().toLatin1());
    if (key.size() != 64 || result.binaryData.isEmpty()) return;

    QByteArray signedProgram(result.binaryData.size() + 512, '\0');
    size_t size = 0;
    const int rc = compiler.sign(reinterpret_cast<const uint8_t*>(result.binaryData.constData()), static_cast<size_t>(result.binaryData.size()),
                                 reinterpret_cast<const uint8_t*>(key.constData()), reinterpret_cast<uint8_t*>(signedProgram.data()),
                                 static_cast<size_t>(signedProgram.size()), &size);
    if (rc != 0 || size == 0) return;
    signedProgram.resize(static_cast<int>(size));
    result.binaryData = signedProgram;
    result.isSigned = true;
    result.signatureHex = QString::fromLatin1(key.mid(32).toHex()); // the second half of the key is the public one
}

/** The numbers that the library reports, one by one */
void readStatistics(const le_compile_result_t& res, CompileResult& result)
{
    result.instructionCount = res.instruction_count;
    result.dinCount = res.din_count;
    result.doutCount = res.dout_count;
    result.ainCount = res.ain_count;
    result.aoutCount = res.aout_count;
    result.boolRegCount = res.bool_reg_count;
    result.floatCount = res.float_count;
    result.complexCount = res.complex_count;
    result.intCount = res.int_count;
    result.timerCount = 0;
    result.counterCount = 0;
    result.aliasCount = res.alias_count;
    result.crc32 = res.crc32;
    result.userBoolCount = res.user_bool_count;
    result.tempBoolCount = res.temp_bool_count;
    result.userFloatCount = res.user_float_count;
    result.tempFloatCount = res.temp_float_count;
    result.userComplexCount = res.user_complex_count;
    result.tempComplexCount = res.temp_complex_count;
    result.userIntCount = res.user_int_count;
    result.tempIntCount = res.temp_int_count;
    result.eliminatedInstructions = res.eliminated_instructions;
    result.eliminatedRegisters = res.eliminated_registers;

    result.abstractCycles = res.abstract_cycles;
    result.estimatedExecUs = res.estimated_exec_us;
    result.keptRoomBytes = static_cast<int>(res.kept_room_bytes);
    result.keptValuesBytes = static_cast<int>(res.kept_values_bytes);
    result.keptChangesBytes = static_cast<int>(res.kept_changes_bytes);
    result.keptRecordsBytes = static_cast<int>(res.kept_records_bytes);
    result.keepsValues = res.keeps_values != 0;
    result.keepsChanges = res.keeps_changes != 0;
    result.keepsRecords = res.keeps_records != 0;
}

} // namespace

bool CircuitCompiler::generateEd25519Keypair(QString& outPublicKeyHex, QString& outSecretKeyHex, const QByteArray& seed32)
try {
    QByteArray seed = seed32;
    if (seed.size() != 32) {
        seed.resize(32);
        for (int i = 0; i < 32; i += 4) {
            quint32 r = QRandomGenerator::global()->generate();
            memcpy(seed.data() + i, &r, 4);
        }
    }
    uint8_t pk[32];
    uint8_t sk[64];
    int rc = CompilerLibrary::current()->makeKeys(pk, sk, reinterpret_cast<const uint8_t*>(seed.constData()));
    if (rc != 0) return false;

    outPublicKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(pk), 32).toHex());
    outSecretKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk), 64).toHex());
    return true;
} catch (const CompilerProblem&) {
    return false;
}

quint32 CircuitCompiler::computeCrc32(const quint8* data, size_t length)
{
    if (!data || length == 0) return 0;
    quint32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

CompileResult CircuitCompiler::compile(const ProjectModel* project, const BoardProfile& board, int optLevel, const QList<CircuitProbe>& probes)
{
    if (!project) {
        return failed("Project model is null.");
    }

    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;
    for (NodeGraph* g : project->graphs()) {
        if (g) {
            allNodes.append(g->nodes());
            allConnections.append(g->connections());
        }
    }

    Options opts = optionsOf(*project, optLevel);
    opts.probes = probes;
    return compile(allNodes, allConnections, board, optLevel, project->pinAliases(), {}, project->scanRateHz(), project->safetyMarginPct(), project->eventRecorderConfig(), project->serConfig(), project, &opts);
}

CompileResult CircuitCompiler::compile(const NodeGraph* graph, const BoardProfile& board, int optLevel, int scanRateHz, int safetyMarginPct)
{
    if (!graph) {
        return failed("Node graph is null.");
    }
    return compile(graph->nodes(), graph->connections(), board, optLevel, {}, {}, scanRateHz, safetyMarginPct);
}

CompileResult CircuitCompiler::compile(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board, int optLevel, const QMap<QString, QString>& allAliases, const QMap<QString, QVariant>& variables, int scanRateHz, int safetyMarginPct, const EventRecorderConfig& eventRecCfg, const SerConfig& serCfg, const ProjectModel* project, const Options* customOptions)
{
    const QMap<QString, QString> aliases = aliasesOn(board, allAliases);

    // From here on the circuit is plain data
    Circuit circuit = circuitOf(nodes, connections);
    if (project) circuit.variables = project->variables();
    QString problem;
    if (!validateScopeAliases(circuit, "Project", aliases, problem)) return failed(problem);
    if (!expandModules(circuit, moduleCircuitsOf(nodes, project), aliases, problem)) {
        return failed(problem.startsWith("Duplicate Alias Error") ? problem : "Module elaboration failed: " + problem);
    }
    const QString unsupported = unsupportedElements(circuit);
    if (!unsupported.isEmpty()) return failed(unsupported);
    if (customOptions) addProbes(circuit, customOptions->probes);

    const QString circuitJson = graphToJson(circuit, board, "LogicElements_Project", aliases, variables, scanRateHz, safetyMarginPct, eventRecCfg, serCfg);
    const QString boardJson = boardJsonFor(circuit, board);
    const Options ofProject = project ? optionsOf(*project, optLevel) : Options();
    const Options* optsToUse = customOptions ? customOptions : project ? &ofProject : nullptr;

    CompileResult result = compileJson(circuitJson, boardJson, optLevel, optsToUse);
    result.recordedLevels = recordedLevels(circuit, eventRecCfg, aliases);
    readCompiledLevels(result.binaryData, result.recordedLevels);
    result.ser = serProgram(circuit, serCfg, aliases);
    readCompiledSer(result.binaryData, result.ser);
    return result;
}

CompileResult CircuitCompiler::compileJson(const QString& circuitJson, const QString& boardProfileJson, int optLevel, const Options* customOptions)
try {
    const std::shared_ptr<const CompilerLibrary> compiler = CompilerLibrary::current();
    CompileResult result;
    result.compiler = compiler->description();
    CompilerLibrary::Output output;
    le_compile_result_t& res = output.result;
    QByteArray cBytes = withCompilerNames(circuitJson.toUtf8());
    QByteArray bBytes = withCompilerNames(boardProfileJson.toUtf8());

    const le_compiler_options_t options = libraryOptions(optLevel, customOptions);
    const int rc = compiler->compile(cBytes.constData(), bBytes.isEmpty() ? nullptr : bBytes.constData(), options, output);

    result.success = (rc == 0 && res.success == 1);
    if (res.error_message) {
        result.errorMessage = QString::fromUtf8(res.error_message);
    }
    if (res.warnings) {
        result.warnings = QString::fromUtf8(res.warnings).split('\n', Qt::SkipEmptyParts);
    }
    if (res.binary_data && res.binary_size > 0) {
        result.binaryData = QByteArray(reinterpret_cast<const char*>(res.binary_data), static_cast<int>(res.binary_size));
    }
    if (res.c_header_code) {
        result.cHeaderCode = QString::fromUtf8(res.c_header_code);
    }
    if (res.disassembly_text) {
        result.disassemblyText = QString::fromUtf8(res.disassembly_text);
    }
    if (res.json_circuit) {
        result.jsonCircuit = QString::fromUtf8(res.json_circuit);
    }

    if (result.binaryData.size() >= 4) {
        uint32_t magic = 0;
        memcpy(&magic, result.binaryData.constData(), 4);
        result.isChunkedContainer = (magic == 0x4C454232); // ASCII "LEB2"
    }

    if (customOptions && customOptions->signBinary) {
        sign(result, customOptions->ed25519SecretKeyHex, *compiler);
        if (result.isSigned) {
            result.disassemblyText = disassemble(result.binaryData, res.user_bool_count, res.user_float_count, res.user_int_count, boardProfileJson);
        }
    }

    if (customOptions && customOptions->enableMultiRate) {
        result.multiRateEnabled = true;
        result.rateMedDiv = options.rate_med_div;
        result.rateSlowDiv = options.rate_slow_div;
    }

    readStatistics(res, result);
    QJsonDocument cDoc = QJsonDocument::fromJson(cBytes);
    if (!cDoc.isNull() && cDoc.isObject()) {
        result.scanRateHz = cDoc.object().value("scan_rate_hz").toInt(0);
        result.safetyMarginPct = cDoc.object().value("safety_margin_pct").toInt(150);
    }

    le_header_t header;
    if (readMemory(result.binaryData, header, result.memory) != LE_OK && result.success) {
        result.warnings << "This IDE can't read the programs of this compiler, so it can't simulate them or show their memory. A newer IDE may.";
    }

    compiler->freeResult(&res);
    return result;
} catch (const CompilerProblem& problem) {
    return failed(problem.text());
}

le_status_t CircuitCompiler::readMemory(const QByteArray& program, le_header_t& header, ProgramMemory& memory)
{
    le_chunked_view_t view;
    const le_status_t status = le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(program.constData()), static_cast<size_t>(program.size()), &view);
    if (status != LE_OK) return status;
    memcpy(&header, view.head, sizeof(header));
    memory.registers = static_cast<int>(le_process_image_regs_len(&header));
    memory.states = static_cast<int>(header.state_img_len);
    QList<RecordedLevel> none;
    memory.eventRecorder = readCompiledLevels(program, none);
    SerProgram noSignals;
    memory.ser = readCompiledSer(program, noSignals);
    return LE_OK;
}

QString CircuitCompiler::disassemble(const QByteArray& lebinData, int userBoolCount, int userFloatCount, int userIntCount, const QString& boardProfileJson)
try {
    const std::shared_ptr<const CompilerLibrary> compiler = CompilerLibrary::current();
    char* disText = nullptr;
    char* errText = nullptr;
    QByteArray boardBytes = boardProfileJson.toUtf8();
    int rc = compiler->disassemble(
        reinterpret_cast<const uint8_t*>(lebinData.constData()),
        static_cast<size_t>(lebinData.size()),
        userBoolCount,
        userFloatCount,
        userIntCount,
        boardBytes.isEmpty() ? nullptr : boardBytes.constData(),
        &disText,
        &errText
    );

    if (rc != 0 || !disText) {
        QString err = errText ? QString::fromUtf8(errText) : QString("Disassembly failed");
        if (errText) compiler->freeBuffer(errText);
        return err;
    }

    QString result = QString::fromUtf8(disText);
    compiler->freeBuffer(disText);
    return result;
} catch (const CompilerProblem& problem) {
    return problem.text();
}
