#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QByteArray>
#include "../boards/BoardProfile.h"
#include "../boards/BoardMatch.h"

class QWidget;
class QComboBox;
class QPushButton;
class QProgressBar;
class QLabel;
class QAction;
class QTextEdit;
class QLineEdit;
class BoardComms;
class BoardPanel;
class ConsolePanel;
class CompilationController;
class NodeGraphicsScene;

class HardwareController : public QObject
{
    Q_OBJECT

public:
    explicit HardwareController(QWidget* window, QObject* parent = nullptr);
    ~HardwareController() override = default;

    void setContext(BoardComms* comms,
                    BoardPanel* boardPanel,
                    ConsolePanel* consolePanel,
                    CompilationController* compilationController,
                    QComboBox* portCombo,
                    QComboBox* slotCombo,
                    QPushButton* connectBtn,
                    QPushButton* queryBoardBtn,
                    QPushButton* uploadBtn,
                    QPushButton* runBtn,
                    QPushButton* stopBtn,
                    QPushButton* resetBtn,
                    QAction* monitorAction,
                    QProgressBar* uploadProgressBar,
                    QLabel* boardStatusLabel,
                    QLabel* statusLabel,
                    QTextEdit* terminalOutput,
                    QLineEdit* terminalInput);

    void setCurrentScene(NodeGraphicsScene* scene) { m_currentScene = scene; }

    void updateHardwareToolbarState(bool connected);
    /** Project's board, and what is on the cable, in the status bar. */
    void updateBoardStatus();
    /** The choice in the toolbar, where -1 leaves it to the IDE */
    int resolveTargetSlot(int requestedSlot) const;
    bool isTargetSlotRunning(int requestedSlot) const;

public slots:
    void refreshPorts();
    void connectOrDisconnect();
    void queryBoard();
    void runPLC();
    void stopPLC();
    void resetPLC();
    /** Asks first, because the board holds the output on against its program. */
    void pulseOutput(const QString& address, float seconds);
    void toggleLiveMonitoring(bool enabled);
    void sendTerminalCommand();
    void uploadCircuit();
    void runSilSimulation();

    void onCommsConnecting(const QString& port);
    void onNoAnswer(const QString& port);
    void onCommsConnected(const QString& port);
    void onCommsDisconnected();
    void onCommsError(const QString& error);
    void onCapsReceived(const BoardProfile& profile);
    void onUploadProgress(int percent, const QString& message);
    void onPulseRefused();
    void onUploadFinished(bool success, const QString& message);
    void onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs);
    void onCliOutputReceived(const QString& text);

private:
    BoardMatch checkProgram(const CompileResult& program) const;
    enum class UploadChoice { Cancel, Store, StoreAndRun };
    bool confirmPulse(const QString& output, float seconds) const;
    UploadChoice askHowToUpload(const CompileResult& program, int slot, const QStringList& differences);

    QWidget* m_parentWindow = nullptr;
    BoardComms* m_comms = nullptr;
    BoardPanel* m_boardPanel = nullptr;
    ConsolePanel* m_consolePanel = nullptr;
    CompilationController* m_compilationController = nullptr;
    NodeGraphicsScene* m_currentScene = nullptr;

    QComboBox* m_portCombo = nullptr;
    QComboBox* m_slotCombo = nullptr;
    QPushButton* m_connectBtn = nullptr;
    QPushButton* m_queryBoardBtn = nullptr;
    QPushButton* m_uploadBtn = nullptr;
    QPushButton* m_runBtn = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QPushButton* m_resetBtn = nullptr;
    QAction* m_monitorAction = nullptr;
    QProgressBar* m_uploadProgressBar = nullptr;
    QLabel* m_boardStatusLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QTextEdit* m_terminalOutput = nullptr;
    QLineEdit* m_terminalInput = nullptr;
};
