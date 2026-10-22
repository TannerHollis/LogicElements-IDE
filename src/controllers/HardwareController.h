#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QByteArray>
#include "../boards/BoardProfile.h"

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
    int resolveTargetSlot(int requestedSlot) const;
    bool isTargetSlotRunning(int requestedSlot) const;

public slots:
    void refreshPorts();
    void connectOrDisconnect();
    void queryBoard();
    void runPLC();
    void stopPLC();
    void resetPLC();
    void toggleLiveMonitoring(bool enabled);
    void sendTerminalCommand();
    void uploadCircuit();
    void runSilSimulation();

    void onCommsConnected(const QString& port);
    void onCommsDisconnected();
    void onCommsError(const QString& error);
    void onCapsReceived(const BoardProfile& profile);
    void onUploadProgress(int percent, const QString& message);
    void onUploadFinished(bool success, const QString& message);
    void onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs);
    void onCliOutputReceived(const QString& text);

signals:
    void customNodesSyncRequested(const BoardProfile& profile);

private:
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
