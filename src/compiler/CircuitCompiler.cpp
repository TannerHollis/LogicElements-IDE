#include "stdafx.h"
#include "CircuitCompiler.h"
#include "ElementExpansion.h"
#include "CompilerNames.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../circuit/CanvasCircuit.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../elements/CustomNode.h"
#include "../nodes/NodeFactory.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../elements/PortNodes.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>
#include <QtCore/QRandomGenerator>
#include <iostream>
#include "le_compiler.h"
#include "le_binary.h"
#include "le_loader.h"

bool CircuitCompiler::generateEd25519Keypair(QString& outPublicKeyHex, QString& outSecretKeyHex, const QByteArray& seed32)
{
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
    int rc = le_compiler_keygen(pk, sk, reinterpret_cast<const uint8_t*>(seed.constData()));
    if (rc != 0) return false;

    outPublicKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(pk), 32).toHex());
    outSecretKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk), 64).toHex());
    return true;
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


CompileResult CircuitCompiler::compile(const ProjectModel* project, const BoardProfile& board, int optLevel)
{
    if (!project) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Project model is null.";
        return res;
    }

    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;
    for (NodeGraph* g : project->graphs()) {
        if (g) {
            allNodes.append(g->nodes());
            allConnections.append(g->connections());
        }
    }

    Options opts;
    opts.optLevel = optLevel;
    opts.emitChunkedContainer = project->emitChunkedContainer();
    opts.simplifyBoolean = project->simplifyBoolean();
    opts.fuseInstructions = project->fuseInstructions();
    opts.enableMultiRate = project->enableMultiRate();
    opts.rateMedDiv = project->rateMedDiv();
    opts.rateSlowDiv = project->rateSlowDiv();
    opts.signBinary = project->signBinary();
    opts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();

    return compile(allNodes, allConnections, board, optLevel, project->pinAliases(), {}, project->scanRateHz(), project->safetyMarginPct(), project->eventRecorderConfig(), project->serConfig(), project, &opts);
}

CompileResult CircuitCompiler::compile(const NodeGraph* graph, const BoardProfile& board, int optLevel, int scanRateHz, int safetyMarginPct)
{
    if (!graph) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Node graph is null.";
        return res;
    }
    return compile(graph->nodes(), graph->connections(), board, optLevel, {}, {}, scanRateHz, safetyMarginPct);
}

// Note: validateScopeAliases and elaborateModules have been extracted to CircuitCompiler_Elaboration.cpp

CompileResult CircuitCompiler::compile(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board, int optLevel, const QMap<QString, QString>& allAliases, const QMap<QString, QVariant>& variables, int scanRateHz, int safetyMarginPct, const EventRecorderConfig& eventRecCfg, const SerConfig& serCfg, const ProjectModel* project, const Options* customOptions)
{
    // The project keeps names for pins that only its former board has
    QMap<QString, QString> aliases = allAliases;
    for (const QString& address : allAliases.keys()) {
        PinKind kind;
        int index = 0;
        if (BoardProfile::parsePinAddress(address, &kind, &index) && !board.hasPin(address)) aliases.remove(address);
    }

    QString scopeAliasErr;
    if (!validateScopeAliases(nodes, "Project", aliases, scopeAliasErr)) {
        CompileResult res;
        res.success = false;
        res.errorMessage = scopeAliasErr;
        return res;
    }

    QList<NodeBase*> effectiveNodes = nodes;
    QList<NodeConnection*> effectiveConnections = connections;
    QList<QGraphicsItem*> allocatedObjects;

    bool hasModules = false;
    for (NodeBase* n : nodes) {
        if (n && (qobject_cast<ModuleNode*>(n) || n->nodeType().compare("Module", Qt::CaseInsensitive) == 0)) {
            hasModules = true;
            break;
        }
    }

    auto cleanupAllocated = [&allocatedObjects]() {
        QList<NodeConnection*> connsToDelete;
        QList<QGraphicsItem*> otherToDelete;
        for (auto* item : allocatedObjects) {
            if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
                connsToDelete.append(conn);
            } else if (item) {
                otherToDelete.append(item);
            }
        }
        for (auto* c : connsToDelete) delete c;
        for (auto* n : otherToDelete) delete n;
        allocatedObjects.clear();
    };

    if (hasModules) {
        QString elabError;
        if (!elaborateModules(nodes, connections, project, effectiveNodes, effectiveConnections, allocatedObjects, elabError, aliases)) {
            CompileResult res;
            res.success = false;
            res.errorMessage = elabError.startsWith("Duplicate Alias Error") ? elabError : QString("Module elaboration failed: %1").arg(elabError);
            cleanupAllocated();
            return res;
        }
    }

    // From here on the circuit is plain data, and the copies of the modules' elements aren't needed any more
    const Circuit circuit = circuitOf(effectiveNodes, effectiveConnections);
    cleanupAllocated();

    const QString unsupported = unsupportedElements(circuit);
    if (!unsupported.isEmpty()) {
        CompileResult res;
        res.success = false;
        res.errorMessage = unsupported;
        return res;
    }

    QString circuitJson = graphToJson(circuit, board, "LogicElements_Project", aliases, variables, scanRateHz, safetyMarginPct, eventRecCfg, serCfg);

    QJsonObject boardJsonObj = board.toJson();
    QJsonArray customNodesArr = boardJsonObj.value("custom_nodes").toArray();
    QSet<QString> existingCustomTypes;
    for (const auto& cnVal : customNodesArr) {
        existingCustomTypes.insert(cnVal.toObject().value("type_id").toString());
    }
    for (const CircuitElement& element : circuit.elements) {
        const CustomNodeDefinition* customDef = nullptr;
        CustomNodeDefinition localDef;
        if (element.custom) {
            customDef = element.custom.get();
        } else if (board.hasCustomNode(element.nodeType())) {
            customDef = board.findCustomNode(element.nodeType());
        } else if (NodeFactory::instance()->isCustomNodeType(element.nodeType())) {
            localDef = NodeFactory::instance()->getCustomNodeDefinition(element.nodeType());
            customDef = &localDef;
        }
        if (customDef && !existingCustomTypes.contains(customDef->typeId)) {
            customNodesArr.append(customDef->toJson());
            existingCustomTypes.insert(customDef->typeId);
        }
    }
    if (!customNodesArr.isEmpty()) {
        boardJsonObj["custom_nodes"] = customNodesArr;
    }
    QString boardJson = QString::fromUtf8(QJsonDocument(boardJsonObj).toJson(QJsonDocument::Compact));

    Options localOpts;
    const Options* optsToUse = customOptions;
    if (!optsToUse && project) {
        localOpts.optLevel = optLevel;
        localOpts.emitChunkedContainer = project->emitChunkedContainer();
        localOpts.simplifyBoolean = project->simplifyBoolean();
        localOpts.fuseInstructions = project->fuseInstructions();
        localOpts.enableMultiRate = project->enableMultiRate();
        localOpts.rateMedDiv = project->rateMedDiv();
        localOpts.rateSlowDiv = project->rateSlowDiv();
        localOpts.signBinary = project->signBinary();
        localOpts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();
        optsToUse = &localOpts;
    }

    CompileResult result = compileJson(circuitJson, boardJson, optLevel, optsToUse);
    result.recordedLevels = recordedLevels(circuit, eventRecCfg, aliases);
    readCompiledLevels(result.binaryData, result.recordedLevels);
    result.ser = serProgram(circuit, serCfg, aliases);
    readCompiledSer(result.binaryData, result.ser);
    return result;
}

CompileResult CircuitCompiler::compileJson(const QString& circuitJson, const QString& boardProfileJson, int optLevel, const Options* customOptions)
{
    CompileResult result;
    le_compile_result_t res;
    QByteArray cBytes = withCompilerNames(circuitJson.toUtf8());
    QByteArray bBytes = withCompilerNames(boardProfileJson.toUtf8());

    le_compiler_options_t options = le_compiler_options_init(static_cast<le_opt_level_t>(optLevel));
    if (customOptions) {
        options.emit_chunked_container = customOptions->emitChunkedContainer ? 1 : 0;
        options.simplify_boolean = customOptions->simplifyBoolean ? 1 : 0;
        options.fuse_instructions = customOptions->fuseInstructions ? 1 : 0;
        options.enable_multi_rate = customOptions->enableMultiRate ? 1 : 0;
        options.rate_med_div = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        options.rate_slow_div = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

    int rc = le_compile_json_ex(
        cBytes.constData(),
        bBytes.isEmpty() ? nullptr : bBytes.constData(),
        &options,
        &res
    );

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

    if (customOptions && customOptions->signBinary && !customOptions->ed25519SecretKeyHex.trimmed().isEmpty() && result.binaryData.size() > 0) {
        QByteArray sk = QByteArray::fromHex(customOptions->ed25519SecretKeyHex.trimmed().toLatin1());
        if (sk.size() == 64) {
            QByteArray signedBuf;
            signedBuf.resize(result.binaryData.size() + 512);
            size_t outSize = 0;
            int sRc = le_compiler_sign_container(
                reinterpret_cast<const uint8_t*>(result.binaryData.constData()),
                static_cast<size_t>(result.binaryData.size()),
                reinterpret_cast<const uint8_t*>(sk.constData()),
                reinterpret_cast<uint8_t*>(signedBuf.data()),
                static_cast<size_t>(signedBuf.size()),
                &outSize
            );
            if (sRc == 0 && outSize > 0) {
                signedBuf.resize(static_cast<int>(outSize));
                result.binaryData = signedBuf;
                result.isSigned = true;
                if (sk.size() >= 32) {
                    result.signatureHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk.constData() + 32), 32).toHex());
                }
                result.disassemblyText = disassemble(result.binaryData, res.user_bool_count, res.user_float_count, res.user_int_count, boardProfileJson);
            }
        }
    }

    if (customOptions && customOptions->enableMultiRate) {
        result.multiRateEnabled = true;
        result.rateMedDiv = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        result.rateSlowDiv = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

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
    QJsonDocument cDoc = QJsonDocument::fromJson(cBytes);
    if (!cDoc.isNull() && cDoc.isObject()) {
        result.scanRateHz = cDoc.object().value("scan_rate_hz").toInt(0);
        result.safetyMarginPct = cDoc.object().value("safety_margin_pct").toInt(150);
    }

    result.registerArenaBytes = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(result.dinCount),
        static_cast<quint16>(result.doutCount),
        static_cast<quint16>(result.boolRegCount),
        static_cast<quint16>(result.floatCount),
        static_cast<quint16>(result.intCount),
        static_cast<quint16>(result.complexCount),
        static_cast<quint16>(result.ainCount),
        static_cast<quint16>(result.aoutCount)
    );
    le_header_t hdr;
    if (result.binaryData.size() > 0 &&
        le_loader_validate(reinterpret_cast<const uint8_t*>(result.binaryData.constData()),
                           static_cast<size_t>(result.binaryData.size()), &hdr) == LE_OK) {
        result.stateImageBytes = hdr.state_img_len;
    }
    QList<RecordedLevel> none;
    result.eventRecorderBytes = readCompiledLevels(result.binaryData, none);
    SerProgram noSignals;
    result.serBytes = readCompiledSer(result.binaryData, noSignals);
    result.totalRamWorkspaceBytes = result.registerArenaBytes + result.stateImageBytes + result.eventRecorderBytes + result.serBytes;

    le_compile_result_free(&res);
    return result;
}

QString CircuitCompiler::disassemble(const QByteArray& lebinData, int userBoolCount, int userFloatCount, int userIntCount, const QString& boardProfileJson)
{
    char* disText = nullptr;
    char* errText = nullptr;
    QByteArray boardBytes = boardProfileJson.toUtf8();
    int rc = le_disassemble_bin(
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
        if (errText) le_compiler_free_buffer(errText);
        return err;
    }

    QString result = QString::fromUtf8(disText);
    le_compiler_free_buffer(disText);
    return result;
}
