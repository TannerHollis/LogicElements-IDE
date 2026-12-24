#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QString>
#include "DockLayoutManager.h"
#include "../compiler/CircuitCompiler.h"
#include "../models/CompileStats.h"

class NodeGraph;
class ProjectModel;
class QLabel;
class QTimer;
class SheetController;

/**
 * @brief Compiles the sheets of the project and keeps what came out, says how much of the board the circuit uses,
 * and brings that up to date after each change of the circuit.
 */
class CompilationController : public QObject
{
    Q_OBJECT

public:
    CompilationController(ProjectModel* project, SheetController* sheets, DockLayoutManager* docks, QLabel* statusLabel, QObject* parent = nullptr);

    CompileResult compileCircuit();

    /** Why the last compiled program can't run on this board. Empty if it can. */
    QStringList conflictsWith(const BoardProfile& board) const;
    /** Compiles the sheets for another board, without telling anyone, and says why they don't fit there. */
    QStringList checkBoard(const BoardProfile& board) const;
    /** Says which circuit a compile was of: it changes with what the program does, not with where things are drawn. */
    QString fingerprint() const;

    const QByteArray& latestBinary() const { return m_latestBinary; }
    void setLatestBinary(const QByteArray& bin) { m_latestBinary = bin; }
    const QString& latestCHeader() const { return m_latestCHeader; }
    // What the programs compiled in this session record, newest first
    const QList<RecordedLevel>& recordedLevels() const { return m_recordedLevels; }
    const QList<SerProgram>& serPrograms() const { return m_serPrograms; }
    /** Forget the compiled program and the timing: they belong to another project or board. */
    void clearResults();

    /** After each change of this graph the project has to be saved, and soon after it syncCircuitUsage() runs */
    void watchCircuit(NodeGraph* graph);
    /** Something that the program depends on has changed. A burst of changes counts as one */
    void circuitChanged();
    /** The meters of the board panel: the last compile, with a * once the circuit has changed, or an estimate */
    void syncCircuitUsage();

signals:
    void compilationFinished(bool success, const CompileResult& result);
    void usageSynced();
    /** A pause after changes of the circuit */
    void circuitSettled();

private:
    struct UsedFeatures {
        bool protection = false;
        bool serialBus = false;
        bool dsp = false;
        bool complex = false;
        int dspFilters = 0;
    };
    struct Sheets {
        QList<NodeBase*> nodes;
        QList<NodeConnection*> connections;
        QString size() const;
    };

    Sheets collectSheets() const;
    CompileResult compileFor(const Sheets& sheets, const BoardProfile& board) const;
    static UsedFeatures usedFeaturesOf(const QList<NodeBase*>& nodes, const CompileResult& res);
    static QStringList conflicts(const CompileResult& res, const UsedFeatures& used, const BoardProfile& board);

    CompileStats statisticsOf(const CompileResult& res, const QString& boardName) const;
    void keepStatistics(const CompileStats& stats);
    QMap<QString, QString> pinNames() const;
    void keepProgram(const CompileResult& res);
    void reportSuccess(const CompileResult& res);
    void reportFailure(const CompileResult& res, const Sheets& sheets, const BoardProfile& board);
    void showEstimate();

    ProjectModel* m_projectModel;
    SheetController* m_sheets;
    DockLayoutManager* m_docks;
    IdePanels m_panels;
    QLabel* m_statusLabel;
    QTimer* m_circuitTimer;

    UsedFeatures m_usedFeatures;
    CompileResult m_latestResult;
    QByteArray m_latestBinary;
    QString m_latestCHeader;
    QList<RecordedLevel> m_recordedLevels;
    QList<SerProgram> m_serPrograms;
};
