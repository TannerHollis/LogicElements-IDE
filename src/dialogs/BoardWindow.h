#pragma once

#include <QtWidgets/QDialog>
#include <QtCore/QStringList>

class QComboBox;
class QPushButton;
class QProgressBar;
class QLabel;
class QGroupBox;

/** How far the board on the cable is */
enum class BoardLink { Closed, Waiting, Connected };

/**
 * Connect & Upload: one place for the board on the cable. It connects, says whether the board is the project's,
 * shows the last compile, and uploads to a slot that doesn't run. Starting the new program is a step of its own.
 * The window only shows what it is told; the main window does the work.
 */
class BoardWindow : public QDialog
{
    Q_OBJECT

public:
    explicit BoardWindow(QWidget* parent = nullptr);

    /** What the window shows. The main window fills it in whenever something changes. */
    struct State
    {
        BoardLink link = BoardLink::Closed;
        QString port;
        QString projectBoard;
        QString connectedBoard;   // empty until the board has answered
        QString firmware;
        int slotCount = 0;
        int runningSlot = -1;
        QStringList problems;     // the program can't go on this board
        QStringList differences;  // it may be the wrong board
        bool compiled = false;
        bool compileFailed = false;
        bool outdated = false;
        QString program;          // what the last compile made
        bool uploading = false;
    };
    void showState(const State& state);
    const State& state() const { return m_state; }

    QComboBox* portCombo() const { return m_portCombo; }
    QPushButton* refreshButton() const { return m_refreshBtn; }
    QPushButton* connectButton() const { return m_connectBtn; }
    QPushButton* readBoardButton() const { return m_readBoardBtn; }
    QComboBox* slotCombo() const { return m_slotCombo; }
    QPushButton* uploadButton() const { return m_uploadBtn; }
    QPushButton* startSlotButton() const { return m_startSlotBtn; }
    QPushButton* runButton() const { return m_runBtn; }
    QPushButton* stopButton() const { return m_stopBtn; }
    QPushButton* resetButton() const { return m_resetBtn; }
    QProgressBar* progressBar() const { return m_progress; }
    QLabel* linkLabel() const { return m_linkLabel; }
    QLabel* verdictLabel() const { return m_verdictLabel; }
    QLabel* programLabel() const { return m_programLabel; }
    QLabel* uploadNote() const { return m_uploadNote; }

signals:
    /** Start the program that the chosen slot holds */
    void startSlotRequested(int slot);
    void compileRequested();

private:
    void updateStartButton();
    static QString list(const QStringList& items);

    State m_state;
    QComboBox* m_portCombo = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_connectBtn = nullptr;
    QLabel* m_linkLabel = nullptr;
    QLabel* m_projectBoardLabel = nullptr;
    QLabel* m_connectedBoardLabel = nullptr;
    QLabel* m_verdictLabel = nullptr;
    QPushButton* m_readBoardBtn = nullptr;
    QLabel* m_programLabel = nullptr;
    QPushButton* m_compileBtn = nullptr;
    QComboBox* m_slotCombo = nullptr;
    QLabel* m_uploadNote = nullptr;
    QPushButton* m_uploadBtn = nullptr;
    QPushButton* m_startSlotBtn = nullptr;
    QProgressBar* m_progress = nullptr;
    QPushButton* m_runBtn = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QPushButton* m_resetBtn = nullptr;
};
