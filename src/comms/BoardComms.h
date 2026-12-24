#pragma once

#include "../Common.h"
#include "../boards/BoardProfile.h"
#include "le_comms.h"
#include "le_host_comms.h"
#ifdef LE_SLOT_PHANTOM
#undef LE_SLOT_PHANTOM
#endif
#include <QtCore/QObject>
#include <QtCore/QByteArray>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtCore/QProcess>
#include <QtCore/QThread>
#include <QtCore/QElapsedTimer>
#include <QtSerialPort/QSerialPort>
#include <QtSerialPort/QSerialPortInfo>
#include <functional>

struct LiveTimingReport {
    quint32 scanPeriodUs = 0;
    quint32 worstCaseUs = 0;
    quint32 marginUs = 0;
    quint32 abstractCycles = 0;
    quint16 marginPct = 0;
    quint16 safetyMarginPct = 0;
    bool feasible = false;
};

class EventRecordReader;
class SerReader;

class BoardComms : public QObject
{
    Q_OBJECT

public:
    explicit BoardComms(QObject* parent = nullptr);
    ~BoardComms();

    static QStringList availablePorts();

    bool connectToPort(const QString& portName, qint32 baudRate = 115200);
    void disconnectFromPort();
    bool isPortOpen() const;
    /** A LogicElements board has answered. An open port alone isn't a connection. */
    bool isConnected() const { return isPortOpen() && m_haveCaps; }
    QString currentPortName() const;
    QSerialPort* serialPort() const { return m_serial; }

    // Talks to a board in this process instead of the serial port. Feed its answers to processIncomingBytes().
    void setLoopback(std::function<void(const QByteArray&)> board) { m_loopback = std::move(board); }

    // Commands
    void ping();
    void queryCapabilities();
    void queryCustomNodes();
    void queryTiming();
    /** Stores the program in a slot. The board only switches to it and starts it if asked to. */
    void uploadProgram(const QByteArray& lebinData, int targetSlot = -1, bool run = false);
    /** The slot to upload to if the user doesn't choose one: not the one that runs, unless the board has no other. */
    static int safeSlot(const BoardProfile& board);
    static constexpr int MAX_UPLOAD_BYTES = 65536; // the protocol counts the position in 16 bits
    void startPLC();
    void stopPLC();
    void resetPLC();
    void forceIO(quint16 addr, bool value);
    void pulseRegister(quint16 addr, quint32 durationMs = 1000);
    void requestProcessImage();
    quint8 sendRequest(quint8 cmd, const QByteArray& payload); // returns the sequence number that the reply carries
    EventRecordReader* eventRecords() const { return m_eventRecords; }
    SerReader* serReader() const { return m_serReader; }
    bool isUploading() const { return m_uploadState != UPLOAD_IDLE; }

    // Program Upload (Decoupled CLI & Threaded)
    // targetSlot selects the user storage slot the program is committed to. Use the
    // default of -1 to let the board/CLI auto-select a NON-active slot (le upload does
    // this when --slot is omitted; the threaded fallback uses caps.active_slot).
    // Passing an explicit slot is required when the caller knows a safe target; the
    // device rejects the currently active slot (NACK 0x06) and upload no longer
    // auto-runs (activate + start are separate steps).
    static QString cliName(); // le.exe on Windows, le elsewhere
    static QString findCliExecutable();
    void uploadProgramViaCli(const QString& lebinFilePath, const QString& portName, quint32 baudRate = 115200, int targetSlot = -1);
    void uploadProgramViaThread(const QByteArray& lebinData, const QString& portName, quint32 baudRate = 115200, int targetSlot = -1);

    // Slot activation / switching (le_host_activate_slot / `le control ... select <slot>`)
    void activateSlotViaCli(const QString& portName, quint8 slot, quint32 baudRate = 115200);
    void activateSlot(quint8 slot);
    static QString uploadNackDescription(quint8 code, quint8 subCode = 0);
    void handleCompletePacket(quint8 cmd, quint8 seq, const QByteArray& payload);

    // Live Telemetry Polling
    void setLiveMonitoringEnabled(bool enabled, int intervalMs = 100);
    bool isLiveMonitoringEnabled() const { return m_monitoringEnabled; }
    void setActiveChannelCounts(quint16 din, quint16 dout, quint16 boolc = 128) {
        m_activeDinCount = din;
        m_activeDoutCount = dout;
        m_activeBoolCount = boolc;
    }
    quint16 activeDinCount() const { return m_activeDinCount; }
    quint16 activeDoutCount() const { return m_activeDoutCount; }
    quint16 activeBoolCount() const { return m_activeBoolCount; }
    const BoardProfile& lastProfile() const { return m_lastProfile; }

    // Raw CLI terminal communication
    void sendCliCommand(const QString& cmd);

    // Protocol framing and CRC helpers
    static quint16 crc16Update(quint16 crc, quint8 byte);
    static quint16 computeCrc16(const quint8* data, size_t length);
    static QByteArray buildPacket(quint8 cmd, quint8 seq, const QByteArray& payload);

    // Feed raw bytes into RX state machine (for testing or pipe/socket)
    void processIncomingBytes(const QByteArray& bytes);

signals:
    void connecting(const QString& port);
    void connected(const QString& port);
    void noAnswer(const QString& port); // follows disconnected()
    void disconnected();
    void commsError(const QString& error);
    void capsReceived(const BoardProfile& profile);
    void customNodesReceived(const QList<CustomNodeDefinition>& nodes);
    void uploadProgress(int percent, const QString& message);
    void uploadFinished(bool success, const QString& message);
    void processImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs);
    void cliOutputReceived(const QString& text);
    void packetAckReceived(quint8 cmd, quint8 ackCode);
    void timingReportReceived(const LiveTimingReport& report);
    void slotActivated(bool success, quint8 slot, const QString& message);
    void pulseRefused();

private slots:
    void onReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);
    void onTelemetryTimerTimeout();
    void onUploadTimeout();
    void onStabilizeTimeout();
    void onCapsRetryTimeout();

private:
    enum UploadState {
        UPLOAD_IDLE,
        UPLOAD_WAITING_BEGIN_ACK,
        UPLOAD_WAITING_CHUNK_ACK,
        UPLOAD_WAITING_STOP_ACK, // only on a board with one slot
        UPLOAD_WAITING_END_ACK,
        UPLOAD_WAITING_ACTIVATE_ACK,
        UPLOAD_WAITING_START_ACK
    };

    void sendPacket(quint8 cmd, quint8 seq, const quint8* payload, quint16 len);
    void parseIncomingByte(quint8 byte);
    void sendUploadStep(UploadState next, quint8 cmd, const QByteArray& payload, int timeoutMs = 3000);
    void continueUpload();
    void finishUpload(bool success, const QString& message);

    QSerialPort* m_serial;
    std::function<void(const QByteArray&)> m_loopback;
    EventRecordReader* m_eventRecords;
    SerReader* m_serReader;
    QTimer* m_telemetryTimer;
    QTimer* m_uploadTimeoutTimer;
    QTimer* m_stabilizeTimer;
    QTimer* m_capsRetryTimer;
    int m_capsRetryCount = 0;
    QProcess* m_cliProcess;
    bool m_monitoringEnabled;
    bool m_waitingForTiming = false;
    bool m_haveCaps = false;
    BoardProfile m_lastProfile;
    quint8 m_seq;
    quint16 m_activeDinCount = 16;
    quint16 m_activeDoutCount = 16;
    quint16 m_activeBoolCount = 128;

    // RX State Machine
    enum RxState {
        STATE_SYNC,
        STATE_CMD,
        STATE_SEQ,
        STATE_LEN_LO,
        STATE_LEN_HI,
        STATE_PAYLOAD,
        STATE_CRC_LO,
        STATE_CRC_HI
    };

    RxState m_rxState;
    quint8 m_rxCmd;
    quint8 m_rxSeq;
    quint16 m_rxLen;
    quint16 m_rxIdx;
    QByteArray m_rxPayload;
    quint16 m_rxCrc;
    QElapsedTimer m_rxElapsedTimer;

    UploadState m_uploadState;
    QByteArray m_uploadBuffer;
    int m_uploadOffset;
    quint8 m_uploadTargetSlot;
    quint8 m_uploadSeq = 0;         // the reply to this packet moves the upload on
    bool m_uploadRun = false;
    bool m_uploadStopFirst = false; // the program that runs is in the only slot
    bool m_uploadStopped = false;
    bool m_wasMonitoringBeforeUpload;
    int m_pendingSlotActivation;
    quint8 m_slotSeq = 0;
    int m_pulseSeq = -1;            // the last pulse, until the board answers
    static constexpr int CHUNK_SIZE = 64;
    static constexpr int CAPS_RETRIES = 10; // 5 seconds, for a board that restarts when its port opens
};
