#include "stdafx.h"
#include "BoardComms.h"
#include "EventRecordReader.h"
#include "SerReader.h"
#include <QtCore/QDebug>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>
#include <QtCore/QCoreApplication>
#include <QtCore/QRegularExpression>

BoardComms::BoardComms(QObject* parent)
    : QObject(parent)
    , m_serial(new QSerialPort(this))
    , m_eventRecords(new EventRecordReader(this))
    , m_serReader(new SerReader(this))
    , m_telemetryTimer(new QTimer(this))
    , m_uploadTimeoutTimer(new QTimer(this))
    , m_stabilizeTimer(new QTimer(this))
    , m_capsRetryTimer(new QTimer(this))
    , m_capsRetryCount(0)
    , m_cliProcess(nullptr)
    , m_monitoringEnabled(false)
    , m_seq(0)
    , m_rxState(STATE_SYNC)
    , m_rxCmd(0)
    , m_rxSeq(0)
    , m_rxLen(0)
    , m_rxIdx(0)
    , m_rxCrc(0)
    , m_uploadState(UPLOAD_IDLE)
    , m_uploadOffset(0)
    , m_uploadTargetSlot(0)
    , m_wasMonitoringBeforeUpload(false)
    , m_pendingSlotActivation(-1)
{
    connect(m_serial, &QSerialPort::readyRead, this, &BoardComms::onReadyRead);
    connect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
    connect(m_telemetryTimer, &QTimer::timeout, this, &BoardComms::onTelemetryTimerTimeout);

    m_uploadTimeoutTimer->setSingleShot(true);
    m_uploadTimeoutTimer->setInterval(3000);
    connect(m_uploadTimeoutTimer, &QTimer::timeout, this, &BoardComms::onUploadTimeout);

    m_stabilizeTimer->setSingleShot(true);
    connect(m_stabilizeTimer, &QTimer::timeout, this, &BoardComms::onStabilizeTimeout);

    m_capsRetryTimer->setInterval(500);
    connect(m_capsRetryTimer, &QTimer::timeout, this, &BoardComms::onCapsRetryTimeout);

    connect(this, &BoardComms::connected, m_eventRecords, &EventRecordReader::reset);
    connect(this, &BoardComms::disconnected, m_eventRecords, &EventRecordReader::reset);
    connect(this, &BoardComms::connected, m_serReader, &SerReader::reset);
    connect(this, &BoardComms::disconnected, m_serReader, &SerReader::reset);
}

BoardComms::~BoardComms()
{
    blockSignals(true);
    setLiveMonitoringEnabled(false);
    if (m_stabilizeTimer) {
        m_stabilizeTimer->stop();
    }
    if (m_capsRetryTimer) {
        m_capsRetryTimer->stop();
    }
    if (m_uploadTimeoutTimer) {
        m_uploadTimeoutTimer->stop();
    }
    if (m_telemetryTimer) {
        m_telemetryTimer->stop();
    }
    if (m_cliProcess) {
        if (m_cliProcess->state() != QProcess::NotRunning) {
            m_cliProcess->kill();
            m_cliProcess->waitForFinished(500);
        }
    }
    if (m_serial) {
        m_serial->disconnect(this);
        if (m_serial->isOpen()) {
            m_serial->close();
        }
    }
}

QStringList BoardComms::availablePorts()
{
    QStringList list;
    const auto ports = QSerialPortInfo::availablePorts();
    for (const auto& p : ports) {
        list.append(p.portName());
    }
    return list;
}

bool BoardComms::connectToPort(const QString& portName, qint32 baudRate)
{
    if (m_serial->isOpen()) {
        disconnect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
        m_serial->close();
        connect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
        QThread::msleep(50);
    }

    m_stabilizeTimer->stop();
    m_capsRetryTimer->stop();
    m_capsRetryCount = 0;
    m_haveCaps = false;
    m_lastProfile = BoardProfile();

    m_serial->setPortName(portName);
    m_serial->setBaudRate(baudRate);
    m_serial->setDataBits(QSerialPort::Data8);
    m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(QSerialPort::OneStop);
    m_serial->setFlowControl(QSerialPort::NoFlowControl);

    if (m_serial->open(QIODevice::ReadWrite)) {
        // Assert DTR and RTS for USB CDC on Windows (RP2040 Pico stdio_usb, STM32 VCP)
        m_serial->setDataTerminalReady(true);
        m_serial->setRequestToSend(true);
        m_serial->clear(QSerialPort::AllDirections);
        m_rxState = STATE_SYNC;
        m_rxElapsedTimer.invalidate();

        // 100ms stabilization delay before initial query handshake
        m_stabilizeTimer->start(100);
        emit connecting(portName);
        return true;
    } else {
        emit commsError(QString("Failed to open %1: %2").arg(portName, m_serial->errorString()));
        return false;
    }
}

void BoardComms::disconnectFromPort()
{
    const bool wasOpen = isPortOpen();
    m_stabilizeTimer->stop();
    m_capsRetryTimer->stop();
    m_capsRetryCount = 0;
    m_haveCaps = false;
    m_lastProfile = BoardProfile();
    m_pendingSlotActivation = -1;
    setLiveMonitoringEnabled(false);

    if (m_serial && m_serial->isOpen()) {
        disconnect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
        m_serial->close();
        connect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
    }
    if (wasOpen) emit disconnected();
    if (m_uploadState != UPLOAD_IDLE) {
        m_wasMonitoringBeforeUpload = false;
        finishUpload(false, "The connection to the board was lost during the upload.");
    }
}

bool BoardComms::isPortOpen() const
{
    return m_loopback || (m_serial && m_serial->isOpen());
}

QString BoardComms::currentPortName() const
{
    return m_serial ? m_serial->portName() : "";
}

quint16 BoardComms::crc16Update(quint16 crc, quint8 byte)
{
    return le_host_crc16(crc, &byte, 1);
}

quint16 BoardComms::computeCrc16(const quint8* data, size_t length)
{
    return le_host_crc16(0xFFFF, data, length);
}

QByteArray BoardComms::buildPacket(quint8 cmd, quint8 seq, const QByteArray& payload)
{
    quint16 len = static_cast<quint16>(payload.size());
    QByteArray packet(5 + len + 2, 0);

    packet[0] = static_cast<char>(LE_COMMS_SYNC_BYTE);
    packet[1] = static_cast<char>(cmd);
    packet[2] = static_cast<char>(seq);
    packet[3] = static_cast<char>(len & 0xFF);
    packet[4] = static_cast<char>((len >> 8) & 0xFF);

    if (len > 0) {
        std::memcpy(packet.data() + 5, payload.constData(), len);
    }

    uint16_t crc = le_host_crc16(0xFFFF, reinterpret_cast<const uint8_t*>(packet.constData() + 1), 4 + len);
    packet[5 + len]     = static_cast<char>(crc & 0xFF);
    packet[5 + len + 1] = static_cast<char>((crc >> 8) & 0xFF);

    return packet;
}

void BoardComms::sendPacket(quint8 cmd, quint8 seq, const quint8* payload, quint16 len)
{
    if (!isPortOpen()) return;
    QByteArray p = buildPacket(cmd, seq, QByteArray(reinterpret_cast<const char*>(payload), len));
    if (m_loopback) m_loopback(p);
    else m_serial->write(p);
}

quint8 BoardComms::sendRequest(quint8 cmd, const QByteArray& payload)
{
    const quint8 seq = ++m_seq;
    sendPacket(cmd, seq, reinterpret_cast<const quint8*>(payload.constData()), static_cast<quint16>(payload.size()));
    return seq;
}

void BoardComms::ping()
{
    sendPacket(LogicElements::CMD_PING, ++m_seq, nullptr, 0);
}

void BoardComms::onStabilizeTimeout()
{
    queryCapabilities(); // the answer makes it a connection
}

void BoardComms::onCapsRetryTimeout()
{
    if (m_haveCaps || !isPortOpen()) {
        m_capsRetryTimer->stop();
        return;
    }

    if (m_capsRetryCount < CAPS_RETRIES) {
        m_capsRetryCount++;
        sendPacket(LogicElements::CMD_GET_CAPS, ++m_seq, nullptr, 0);
    } else {
        const QString port = currentPortName();
        disconnectFromPort();
        emit noAnswer(port);
    }
}

void BoardComms::queryCapabilities()
{
    if (!isPortOpen()) return;
    sendPacket(LogicElements::CMD_GET_CAPS, ++m_seq, nullptr, 0);
    if (!m_haveCaps && !m_capsRetryTimer->isActive()) {
        m_capsRetryTimer->start();
    }
}

void BoardComms::queryCustomNodes()
{
    if (!isConnected()) return;
    sendPacket(LogicElements::CMD_GET_CUSTOM_NODES, ++m_seq, nullptr, 0);
}

// Firmware upload, CLI execution, slot activation, and upload NACK diagnosis routines
// are decomposed into BoardComms_Upload.cpp.

void BoardComms::startPLC()
{
    quint8 action = 1; // START
    sendPacket(LogicElements::CMD_CONTROL, ++m_seq, &action, 1);
}

void BoardComms::stopPLC()
{
    quint8 action = 2; // STOP
    sendPacket(LogicElements::CMD_CONTROL, ++m_seq, &action, 1);
}

void BoardComms::resetPLC()
{
    quint8 action = 3; // RESET
    sendPacket(LogicElements::CMD_CONTROL, ++m_seq, &action, 1);
}

void BoardComms::forceIO(quint16 addr, bool value)
{
    quint8 payload[3];
    payload[0] = static_cast<quint8>(addr & 0xFF);
    payload[1] = static_cast<quint8>((addr >> 8) & 0xFF);
    payload[2] = value ? 1 : 0;
    sendPacket(LogicElements::CMD_FORCE_IO, ++m_seq, payload, 3);
}

void BoardComms::pulseRegister(quint16 addr, quint32 durationMs)
{
    quint8 payload[6];
    payload[0] = static_cast<quint8>(addr & 0xFF);
    payload[1] = static_cast<quint8>((addr >> 8) & 0xFF);
    payload[2] = static_cast<quint8>(durationMs & 0xFF);
    payload[3] = static_cast<quint8>((durationMs >> 8) & 0xFF);
    payload[4] = static_cast<quint8>((durationMs >> 16) & 0xFF);
    payload[5] = static_cast<quint8>((durationMs >> 24) & 0xFF);
    sendPacket(LogicElements::CMD_PULSE, ++m_seq, payload, 6);
}

void BoardComms::pulseAlias(const QString& aliasName, float durationSec)
{
    if (aliasName.isEmpty()) return;
    float secs = durationSec > 0.0f ? durationSec : 1.0f;
    sendCliCommand(QString("pulse %1 %2").arg(aliasName).arg(secs));
}

void BoardComms::requestProcessImage()
{
    sendPacket(LogicElements::CMD_GET_IMAGE, ++m_seq, nullptr, 0);
}

void BoardComms::queryTiming()
{
    m_waitingForTiming = true;
    sendPacket(LogicElements::CMD_GET_TIMING, ++m_seq, nullptr, 0);
}

void BoardComms::setLiveMonitoringEnabled(bool enabled, int intervalMs)
{
    m_monitoringEnabled = enabled;
    if (enabled && isConnected()) {
        m_telemetryTimer->start(intervalMs);
    } else {
        m_telemetryTimer->stop();
    }
}

void BoardComms::sendCliCommand(const QString& cmd)
{
    if (isConnected()) {
        QByteArray data = cmd.toUtf8();
        // Send a single CR carriage return ('\r').
        // Sending CRLF ("\r\n") causes microcontroller shells that treat \r and \n separately
        // to execute the command on '\r' and then execute an extra empty command on '\n',
        // resulting in duplicate 'LE> ' prompts.
        data.append('\r');
        m_serial->write(data);
    }
}

void BoardComms::onReadyRead()
{
    if (!m_serial || !m_serial->isOpen()) return;
    if (m_rxState != STATE_SYNC && m_rxElapsedTimer.isValid() && m_rxElapsedTimer.elapsed() > 300) {
        // Automatic state recovery if inter-byte packet stream was interrupted/dropped
        m_rxState = STATE_SYNC;
    }
    m_rxElapsedTimer.restart();
    processIncomingBytes(m_serial->readAll());
}

void BoardComms::processIncomingBytes(const QByteArray& bytes)
{
    for (int i = 0; i < bytes.size(); ++i) {
        parseIncomingByte(static_cast<quint8>(bytes.at(i)));
    }
}

void BoardComms::parseIncomingByte(quint8 byte)
{
    switch (m_rxState) {
        case STATE_SYNC:
            if (byte == LogicElements::COMMS_SYNC_BYTE) {
                m_rxState = STATE_CMD;
            } else if (byte >= 32 || byte == '\n' || byte == '\t' || byte == 0x08) {
                // Pass printable characters to CLI terminal
                emit cliOutputReceived(QString(QChar(byte)));
            } else if (byte == '\r') {
                // Drop '\r' in CRLF stream so QTextEdit does not treat both '\r' and '\n'
                // as separate line breaks, which causes every line to be double-spaced.
            }
            break;

        case STATE_CMD:
            m_rxCmd = byte;
            m_rxState = STATE_SEQ;
            break;

        case STATE_SEQ:
            m_rxSeq = byte;
            m_rxState = STATE_LEN_LO;
            break;

        case STATE_LEN_LO:
            m_rxLen = byte;
            m_rxState = STATE_LEN_HI;
            break;

        case STATE_LEN_HI:
            m_rxLen |= ((quint16)byte << 8);
            m_rxIdx = 0;
            m_rxPayload.clear();
            if (m_rxLen > 1024) {
                // Sanity check: invalid length -> reset
                m_rxState = STATE_SYNC;
            } else if (m_rxLen == 0) {
                m_rxState = STATE_CRC_LO;
            } else {
                m_rxPayload.resize(m_rxLen);
                m_rxState = STATE_PAYLOAD;
            }
            break;

        case STATE_PAYLOAD:
            m_rxPayload[m_rxIdx++] = static_cast<char>(byte);
            if (m_rxIdx >= m_rxLen) {
                m_rxState = STATE_CRC_LO;
            }
            break;

        case STATE_CRC_LO:
            m_rxCrc = byte;
            m_rxState = STATE_CRC_HI;
            break;

        case STATE_CRC_HI:
            m_rxCrc |= ((quint16)byte << 8);
            m_rxState = STATE_SYNC;

            // Verify CRC16
            quint16 calcCrc = 0xFFFF;
            uint8_t hdr[4] = { m_rxCmd, m_rxSeq, static_cast<uint8_t>(m_rxLen & 0xFF), static_cast<uint8_t>((m_rxLen >> 8) & 0xFF) };
            calcCrc = le_host_crc16(calcCrc, hdr, 4);
            if (!m_rxPayload.isEmpty()) {
                calcCrc = le_host_crc16(calcCrc, reinterpret_cast<const uint8_t*>(m_rxPayload.constData()), m_rxPayload.size());
            }

            if (calcCrc == m_rxCrc) {
                handleCompletePacket(m_rxCmd, m_rxSeq, m_rxPayload);
            } else {
                qWarning() << "BoardComms: CRC16 mismatch on incoming packet!";
            }
            break;
    }
}

// Note: handleCompletePacket() is implemented in BoardComms_Packet.cpp.

void BoardComms::onSerialError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::NoError && error != QSerialPort::TimeoutError) {
        QString errStr = m_serial ? m_serial->errorString() : "Serial device communication error";
        emit commsError(errStr);
        // The cable was pulled. Not from within the signal of the port that this closes.
        if (error == QSerialPort::ResourceError) QTimer::singleShot(0, this, &BoardComms::disconnectFromPort);
    }
}

void BoardComms::onTelemetryTimerTimeout()
{
    if (isConnected() && m_uploadState == UPLOAD_IDLE) {
        requestProcessImage();
    }
}

void BoardComms::onUploadTimeout()
{
    if (m_uploadState != UPLOAD_IDLE) finishUpload(false, "The board stopped answering during the upload.");
}
