#pragma once

#include <QtCore/QObject>
#include <QtCore/QByteArray>
#include <QtCore/QString>
#include "../compiler/CircuitCompiler.h"

class QTabWidget;
class QLabel;
class QDockWidget;
class ProjectModel;
class BoardPanel;
class ConsolePanel;
class InteractiveDisassemblyViewer;

class CompilationController : public QObject
{
    Q_OBJECT

public:
    explicit CompilationController(QObject* parent = nullptr);
    ~CompilationController() override = default;

    void setContext(QTabWidget* tabWidget,
                    ProjectModel* projectModel,
                    BoardPanel* boardPanel,
                    ConsolePanel* consolePanel,
                    InteractiveDisassemblyViewer* disasmViewer,
                    QDockWidget* disasmDock,
                    QDockWidget* consoleDock,
                    QLabel* statusLabel,
                    CircuitCompiler* compiler);

    CompileResult compileCircuit();

    /** Why the last compiled program can't run on this board. Empty if it can. */
    QStringList conflictsWith(const BoardProfile& board) const;
    /** Compiles the sheets for another board, without telling anyone, and says why they don't fit there. */
    QStringList checkBoard(const BoardProfile& board) const;
    /** Says which circuit a compile was of: it changes with what the program does, not with where things are drawn. */
    QString fingerprint() const;

    const QByteArray& latestBinary() const { return m_latestBinary; }
    void setLatestBinary(const QByteArray& bin) { m_latestBinary = bin; }
    void clearLatestBinary() { m_latestBinary.clear(); }

    const QString& latestCHeader() const { return m_latestCHeader; }
    void setLatestCHeader(const QString& hdr) { m_latestCHeader = hdr; }
    // What the programs compiled in this session record, newest first
    const QList<RecordedLevel>& recordedLevels() const { return m_recordedLevels; }
    const QList<SerProgram>& serPrograms() const { return m_serPrograms; }

    void clearLatestCHeader() { m_latestCHeader.clear(); }

signals:
    void compilationFinished(bool success, const CompileResult& result);

private:
    QTabWidget* m_tabWidget = nullptr;
    ProjectModel* m_projectModel = nullptr;
    BoardPanel* m_boardPanel = nullptr;
    ConsolePanel* m_consolePanel = nullptr;
    InteractiveDisassemblyViewer* m_disasmViewer = nullptr;
    QDockWidget* m_disasmDock = nullptr;
    QDockWidget* m_consoleDock = nullptr;
    QLabel* m_statusLabel = nullptr;
    CircuitCompiler* m_compiler = nullptr;

    struct UsedFeatures {
        bool protection = false;
        bool serialBus = false;
        bool dsp = false;
        bool complex = false;
        int dspFilters = 0;
    };
    UsedFeatures m_usedFeatures;

    void collectSheets(QList<NodeBase*>& nodes, QList<NodeConnection*>& connections) const;
    CompileResult compileFor(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board) const;
    static UsedFeatures usedFeaturesOf(const QList<NodeBase*>& nodes, const CompileResult& res);
    static QStringList conflicts(const CompileResult& res, const UsedFeatures& used, const BoardProfile& board);
    CompileResult m_latestResult;
    QByteArray m_latestBinary;
    QString m_latestCHeader;
    QList<RecordedLevel> m_recordedLevels;
    QList<SerProgram> m_serPrograms;
};
