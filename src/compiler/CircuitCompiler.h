#pragma once

#include "../models/RecordingConfig.h"
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include "../boards/BoardProfile.h"
#include "CircuitProbes.h"
#include "RecordedLevel.h"
#include "SerProgram.h"
#include "le_binary.h"
#include "le_types.h"
#include <QtCore/QString>
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QMap>

class NodeGraph;
class NodeBase;
class NodeConnection;
class QGraphicsItem;
struct Circuit;

/** What a program takes of the board's RAM workspace, in bytes. */
struct ProgramMemory
{
    int registers = 0;
    int states = 0; // timers, filters, and other elements that remember something
    int eventRecorder = 0;
    int ser = 0;
    int total() const { return registers + states + eventRecorder + ser; }
};

struct CompileResult {
    bool success = false;
    QString errorMessage;
    QStringList warnings;
    QString compiler;          // Its version, and where it is from

    QByteArray binaryData;      // .lebin format
    QString jsonCircuit;       // Standard LogicElements circuit JSON
    QString cHeaderCode;       // Embedded C source array
    QString disassemblyText;   // Human-readable disassembly listing

    // Statistics
    int instructionCount = 0;
    int dinCount = 0;
    int doutCount = 0;
    int ainCount = 0;
    int aoutCount = 0;
    int boolRegCount = 0;
    int intCount = 0;
    int floatCount = 0;
    int complexCount = 0;
    int timerCount = 0;
    int counterCount = 0;
    int aliasCount = 0;
    quint32 crc32 = 0;

    // Register Breakdown: User (Permanent) vs Temporary
    int userBoolCount = 0;
    int tempBoolCount = 0;
    int userFloatCount = 0;
    int tempFloatCount = 0;
    int userComplexCount = 0;
    int tempComplexCount = 0;
    int userIntCount = 0;
    int tempIntCount = 0;

    ProgramMemory memory;

    // What the board keeps through a restart (le_nvram_plan), and the room for it
    int keptRoomBytes = 0;
    int keptValuesBytes = 0, keptChangesBytes = 0, keptRecordsBytes = 0;
    bool keepsValues = false, keepsChanges = false, keepsRecords = false;

    // What the event recorder records, with the registers the compiler chose
    QList<RecordedLevel> recordedLevels;
    SerProgram ser;

    // Optimization metrics
    int eliminatedInstructions = 0;
    int eliminatedRegisters = 0;

    // Timing analysis (deterministic fixed-rate execution)
    uint32_t abstractCycles = 0;
    double estimatedExecUs = 0.0;
    int scanRateHz = 0;
    int safetyMarginPct = 150;

    // Container Format & Cryptography
    bool isChunkedContainer = false;
    bool isSigned = false;
    QString signatureHex;

    // Multi-rate execution metrics
    bool multiRateEnabled = false;
    int rateFastCount = 0;
    int rateMedCount = 0;
    int rateMedDiv = 0;
    int rateSlowDiv = 0;
};

class ProjectModel;

class CircuitCompiler
{
public:
    struct Options {
        int optLevel = 2;
        bool emitChunkedContainer = true;
        bool simplifyBoolean = true;
        bool fuseInstructions = true;
        bool enableMultiRate = false;
        int rateMedDiv = 48;
        int rateSlowDiv = 480;
        bool signBinary = false;
        QString ed25519SecretKeyHex;
        QList<CircuitProbe> probes; ///< Outputs that a simulation reads. None for a board
    };

    CircuitCompiler() = default;

    CompileResult compile(const ProjectModel* project, const BoardProfile& board, int optLevel = 2, const QList<CircuitProbe>& probes = {});
    CompileResult compile(const NodeGraph* graph, const BoardProfile& board, int optLevel = 2, int scanRateHz = 0, int safetyMarginPct = 150);
    CompileResult compile(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board, int optLevel = 2, const QMap<QString, QString>& aliases = {}, const QMap<QString, QVariant>& variables = {}, int scanRateHz = 0, int safetyMarginPct = 150, const EventRecorderConfig& eventRecCfg = {}, const SerConfig& serCfg = {}, const ProjectModel* project = nullptr, const Options* customOptions = nullptr);
    static CompileResult compileJson(const QString& circuitJson, const QString& boardProfileJson = QString(), int optLevel = 2, const Options* customOptions = nullptr);

    static bool generateEd25519Keypair(QString& outPublicKeyHex, QString& outSecretKeyHex, const QByteArray& seed32 = QByteArray());

    /** Whether each alias of a circuit names one element or pin only. Otherwise false, and errorMessage says which */
    static bool validateScopeAliases(const Circuit& circuit,
                                     const QString& scopeName,
                                     const QMap<QString, QString>& pinAliases,
                                     QString& errorMessage);

    /** A circuit, without modules, as the compiler of the library reads it */
    static QString graphToJson(const Circuit& circuit,
                               const BoardProfile& board,
                               const QString& projectName = "LogicElements_Project",
                               const QMap<QString, QString>& aliases = {},
                               const QMap<QString, QVariant>& variables = {},
                               int scanRateHz = 0,
                               int safetyMarginPct = 150,
                               const EventRecorderConfig& eventRecCfg = {},
                               const SerConfig& serCfg = {});
    static QString disassemble(const QByteArray& lebinData,
                               int userBoolCount = -1,
                               int userFloatCount = -1,
                               int userIntCount = -1,
                               const QString& boardProfileJson = QString());
    /**
     * The memory that a compiled program takes on its board, or a status other than LE_OK if it's damaged.
     * Unlike le_loader_validate, it doesn't compare the program with the limits of the library in this program.
     */
    static le_status_t readMemory(const QByteArray& program, le_header_t& header, ProgramMemory& memory);

    static quint32 computeCrc32(const quint8* data, size_t length);
};
