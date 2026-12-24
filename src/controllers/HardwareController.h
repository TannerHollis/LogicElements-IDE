#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <memory>
#include "DockLayoutManager.h"
#include "../boards/BoardMatch.h"
#include "../boards/BoardProfile.h"
#include "../dialogs/BoardWindow.h"

class BoardComms;
class CompilationController;
class ProjectModel;
class QWidget;
class SheetController;
class ToolBarManager;
struct CompileResult;
struct CompileStats;
struct LiveTimingReport;

/**
 * @brief The board on the cable: connects, uploads, starts and stops it, shows its values, and says what it answers
 * in Connect & Upload, the toolbar, the status bar and the console.
 */
class HardwareController : public QObject
{
    Q_OBJECT

public:
    explicit HardwareController(QWidget* window, BoardComms* comms = nullptr, ProjectModel* project = nullptr, const IdePanels& panels = {},
                                CompilationController* compilation = nullptr, SheetController* sheets = nullptr,
                                ToolBarManager* toolBars = nullptr, QObject* parent = nullptr);
    ~HardwareController() override;

    /** Connect & Upload */
    BoardWindow* boardWindow() const { return m_boardWindow.get(); }
    void openBoardWindow();
    /** What Connect & Upload and the toolbar say about the board, the program and the slots */
    void updateBoardWindow();
    void updateHardwareToolbarState(bool connected);
    /** Project's board, and what is on the cable, in the status bar. */
    void updateBoardStatus();
    /** The choice in Connect & Upload, where -1 leaves it to the IDE */
    int resolveTargetSlot(int requestedSlot) const;
    bool isTargetSlotRunning(int requestedSlot) const;

    /** Ends the connection for good, because the IDE closes. Nothing is shown any more */
    void shutDown();

public slots:
    void refreshPorts();
    void connectOrDisconnect();
    void queryBoard();
    void queryTiming();
    void runPLC();
    void stopPLC();
    void resetPLC();
    /** Asks first, because the board holds the output on against its program. */
    void pulseOutput(const QString& address, float seconds);
    void toggleLiveMonitoring(bool enabled);
    void sendTerminalCommand();
    void uploadCircuit();
    /** Asks, then lets the board start the program in another slot */
    void startSlot(int slot);
    void runSilSimulation();

private:
    void connectBoardWindow();
    void connectComms();
    void connectPanels();

    void onCommsConnecting(const QString& port);
    void onNoAnswer(const QString& port);
    void onCommsConnected(const QString& port);
    void onCommsDisconnected();
    void onCommsError(const QString& error);
    void onCapsReceived(const BoardProfile& profile);
    void onUploadProgress(int percent, const QString& message);
    void onPulseRefused();
    void onUploadFinished(bool success, const QString& message);
    void onSlotActivated(bool success, const QString& message);
    void onTimingReport(const LiveTimingReport& report);
    void onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs);
    void onCliOutputReceived(const QString& text);

    void offerSlots(const BoardProfile& board);
    BoardWindow::State boardWindowState() const;
    static QStringList shortages(const CompileStats& program, const BoardLimits& board);
    static QString boardButtonText(const BoardWindow::State& state);
    BoardMatch checkProgram(const CompileResult& program) const;
    enum class UploadChoice { Cancel, Store, StoreAndRun };
    bool confirmPulse(const QString& output, float seconds) const;
    UploadChoice askHowToUpload(const CompileResult& program, int slot, const QStringList& differences);

    bool isConnected() const;
    void logInfo(const QString& message) const;
    void logWarning(const QString& message) const;
    void logError(const QString& message) const;

    QWidget* m_parentWindow;
    BoardComms* m_comms;
    ProjectModel* m_projectModel;
    IdePanels m_panels;
    CompilationController* m_compilation;
    SheetController* m_sheets;
    ToolBarManager* m_toolBars;
    std::unique_ptr<BoardWindow> m_boardWindow;
};
