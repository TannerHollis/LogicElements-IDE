#include "stdafx.h"
#include "BoardComms.h"
#include "../utils/Logger.h"
#include "le_comms.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtCore/QtEndian>
#include <QtCore/QThread>

void BoardComms::uploadProgramViaThread(const QByteArray& lebinData, const QString& portName, quint32 baudRate, int targetSlot)
{
    if (lebinData.isEmpty()) {
        emit uploadFinished(false, "Binary data is empty.");
        return;
    }

    bool wasConnected = isConnected();
    bool wasMonitoring = m_monitoringEnabled;
    if (wasMonitoring) {
        m_telemetryTimer->stop();
    }

    if (m_serial && m_serial->isOpen()) {
        disconnect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
        m_serial->close();
        connect(m_serial, &QSerialPort::errorOccurred, this, &BoardComms::onSerialError);
    }

    // Resolve the actual slot to program. An explicit >= 0 target wins; otherwise
    // auto-select a non-active slot from the last GET_CAPS (the device rejects the
    // active slot with NACK 0x06). Fall back to slot 1 when caps are unknown.
    quint8 chosenSlot;
    bool autoSelected;
    if (targetSlot >= 0) {
        chosenSlot = static_cast<quint8>(targetSlot);
        autoSelected = false;
    } else {
        autoSelected = true;
        chosenSlot = static_cast<quint8>(safeSlot(m_lastProfile));
        emit uploadProgress(0, QString("Auto-selecting slot %1 (active slot %2)...").arg(chosenSlot).arg(m_lastProfile.activeSlot()));
    }

    QThread* worker = QThread::create([this, lebinData, portName, baudRate, chosenSlot, autoSelected, wasConnected, wasMonitoring]() {
        // On Windows, the serial port handle may take 20-100ms to be released by the kernel driver.
        // Retry opening the port up to 5 times.
        le_host_comms_t* client = nullptr;
        for (int attempt = 0; attempt < 5; ++attempt) {
            client = le_host_open(portName.toUtf8().constData(), baudRate);
            if (client) break;
            QThread::msleep(60);
        }

        if (!client) {
            QMetaObject::invokeMethod(this, [this, wasConnected, wasMonitoring, portName, baudRate]() {
                if (wasConnected) {
                    QTimer::singleShot(100, this, [this, portName, baudRate, wasMonitoring]() {
                        connectToPort(portName, baudRate);
                        if (wasMonitoring) setLiveMonitoringEnabled(true);
                    });
                }
                emit uploadFinished(false, "Could not open serial port for upload (access denied or device busy).");
            }, Qt::QueuedConnection);
            return;
        }

        char err[256] = {0};
        int rc = le_host_upload_program(
            client,
            chosenSlot,                                       // stage into a stored, non-active user slot
            reinterpret_cast<const uint8_t*>(lebinData.constData()),
            static_cast<size_t>(lebinData.size()),
            64,
            [](size_t uploaded, size_t total, void* udata) {
                auto* self = static_cast<BoardComms*>(udata);
                int pct = total > 0 ? static_cast<int>((uploaded * 100) / total) : 0;
                QString msg = QString("Uploaded %1 / %2 bytes (%3%)").arg(uploaded).arg(total).arg(pct);
                QMetaObject::invokeMethod(self, [self, pct, msg]() {
                    emit self->uploadProgress(pct, msg);
                }, Qt::QueuedConnection);
            },
            this,
            err,
            sizeof(err)
        );

        int activateRc = 0;
        if (rc == 0) {
            // Upload no longer auto-runs: the program is now committed to the
            // target slot only. Activate that slot into the VM, then start it.
            activateRc = le_host_activate_slot(client, chosenSlot, 1000);
            le_host_control(client, 1, 1000); // 1 = START
        }

        le_host_close(client);
        QThread::msleep(80); // Ensure handle fully released before main thread reconnects

        QMetaObject::invokeMethod(this, [this, rc, activateRc, chosenSlot, autoSelected, err, wasConnected, wasMonitoring, portName, baudRate]() {
            if (wasConnected) {
                QTimer::singleShot(100, this, [this, portName, baudRate, wasMonitoring]() {
                    connectToPort(portName, baudRate);
                    if (wasMonitoring) setLiveMonitoringEnabled(true);
                });
            }
            if (rc == 0) {
                emit uploadProgress(100, "Upload completed successfully.");
                if (activateRc != 0) {
                    emit uploadFinished(true, QString("Program uploaded and verified to slot %1%2, but failed to activate on the microcontroller (activation error %3).")
                                                .arg(chosenSlot).arg(autoSelected ? " (auto-selected)" : "").arg(activateRc));
                } else {
                    emit uploadFinished(true, QString("Program uploaded, verified, activated (slot %1%2), and started on microcontroller!")
                                                .arg(chosenSlot).arg(autoSelected ? " (auto-selected)" : ""));
                }
            } else {
                QString errStr = (err[0] != '\0') ? QString::fromUtf8(err) : QString("Error code %1").arg(rc);
                emit uploadFinished(false, QString("Upload failed: %1").arg(errStr));
            }
        }, Qt::QueuedConnection);
    });

    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

int BoardComms::safeSlot(const BoardProfile& board)
{
    const int slots_ = board.limits().configSlots;
    return slots_ > 1 ? (board.activeSlot() + 1) % slots_ : 0;
}

void BoardComms::uploadProgram(const QByteArray& lebinData, int targetSlot, bool run)
{
    if (lebinData.isEmpty()) {
        emit uploadFinished(false, "Binary data is empty.");
        return;
    }

    if (!isConnected()) {
        emit uploadFinished(false, "Device not connected.");
        return;
    }

    if (m_uploadState != UPLOAD_IDLE) {
        emit uploadFinished(false, "Upload is already in progress.");
        return;
    }

    if (lebinData.size() > MAX_UPLOAD_BYTES) {
        emit uploadFinished(false, QString("The program has %1 bytes. The protocol can transfer %2 at most.").arg(lebinData.size()).arg(MAX_UPLOAD_BYTES));
        return;
    }

    // Pause live telemetry polling while uploading so packets do not interleave
    m_wasMonitoringBeforeUpload = m_monitoringEnabled;
    if (m_wasMonitoringBeforeUpload) {
        m_telemetryTimer->stop();
    }

    m_uploadTargetSlot = static_cast<quint8>(targetSlot >= 0 ? targetSlot : safeSlot(m_lastProfile));
    m_uploadBuffer = lebinData;
    m_uploadOffset = 0;
    m_uploadRun = run;
    m_uploadStopFirst = m_lastProfile.limits().configSlots <= 1;
    m_uploadStopped = false;

    // [4-byte total size][1-byte target slot]
    QByteArray begin(5, 0);
    qToLittleEndian(static_cast<quint32>(m_uploadBuffer.size()), begin.data());
    begin[4] = static_cast<char>(m_uploadTargetSlot);
    emit uploadProgress(0, QString("Initiating transfer to slot %1...").arg(m_uploadTargetSlot));
    sendUploadStep(UPLOAD_WAITING_BEGIN_ACK, LE_CMD_PROG_BEGIN, begin, 4000);
}

void BoardComms::sendUploadStep(UploadState next, quint8 cmd, const QByteArray& payload, int timeoutMs)
{
    m_uploadState = next;
    m_uploadSeq = sendRequest(cmd, payload);
    m_uploadTimeoutTimer->start(timeoutMs);
}

void BoardComms::continueUpload()
{
    switch (m_uploadState) {
        case UPLOAD_WAITING_BEGIN_ACK:
        case UPLOAD_WAITING_CHUNK_ACK:
            if (m_uploadOffset < m_uploadBuffer.size()) {
                const QByteArray data = m_uploadBuffer.mid(m_uploadOffset, CHUNK_SIZE);
                QByteArray chunk(4, 0);
                qToLittleEndian(static_cast<quint32>(m_uploadOffset), chunk.data());
                m_uploadOffset += data.size();
                const int percent = (m_uploadOffset * 100) / m_uploadBuffer.size();
                emit uploadProgress(percent, QString("Uploading: %1 / %2 bytes (%3%)").arg(m_uploadOffset).arg(m_uploadBuffer.size()).arg(percent));
                sendUploadStep(UPLOAD_WAITING_CHUNK_ACK, LE_CMD_PROG_CHUNK, chunk + data);
                break;
            }
            if (m_uploadStopFirst) {
                // Everything has arrived. Only now does the program in the only slot have to stop.
                emit uploadProgress(100, "Stopping the program that this one replaces...");
                sendUploadStep(UPLOAD_WAITING_STOP_ACK, LE_CMD_CONTROL, QByteArray(1, 2));
                break;
            }
            [[fallthrough]];
        case UPLOAD_WAITING_STOP_ACK:
            m_uploadStopped = m_uploadStopFirst;
            emit uploadProgress(100, "Verifying CRC32 and committing to flash...");
            sendUploadStep(UPLOAD_WAITING_END_ACK, LE_CMD_PROG_END, {});
            break;
        case UPLOAD_WAITING_END_ACK:
            if (!m_uploadRun) {
                finishUpload(true, m_uploadStopFirst
                    ? QString("The program is stored in slot %1. The board is stopped.").arg(m_uploadTargetSlot)
                    : QString("The program is stored in slot %1. The board still uses slot %2.").arg(m_uploadTargetSlot).arg(m_lastProfile.activeSlot()));
                break;
            }
            emit uploadProgress(100, QString("Activating config slot %1...").arg(m_uploadTargetSlot));
            sendUploadStep(UPLOAD_WAITING_ACTIVATE_ACK, LE_CMD_SELECT_SLOT, QByteArray(1, static_cast<char>(m_uploadTargetSlot)));
            break;
        case UPLOAD_WAITING_ACTIVATE_ACK:
            emit uploadProgress(100, "Starting PLC execution...");
            sendUploadStep(UPLOAD_WAITING_START_ACK, LE_CMD_CONTROL, QByteArray(1, 1));
            break;
        case UPLOAD_WAITING_START_ACK:
            m_uploadStopped = false;
            finishUpload(true, QString("The program is stored in slot %1, and the board is running it.").arg(m_uploadTargetSlot));
            break;
        case UPLOAD_IDLE:
            break;
    }
}

void BoardComms::finishUpload(bool success, const QString& message)
{
    QString text = message;
    if (!success && (m_uploadState == UPLOAD_WAITING_ACTIVATE_ACK || m_uploadState == UPLOAD_WAITING_START_ACK)) {
        text = QString("The program is stored in slot %1, but the board didn't confirm that it runs it. %2").arg(m_uploadTargetSlot).arg(message);
    }
    if (!success && (m_uploadStopped || m_uploadState == UPLOAD_WAITING_STOP_ACK)) text += " The board may be stopped. Check it before you leave.";
    m_uploadState = UPLOAD_IDLE;
    m_uploadStopped = false;
    m_uploadTimeoutTimer->stop();
    if (m_wasMonitoringBeforeUpload) setLiveMonitoringEnabled(true);
    emit uploadFinished(success, text);
    if (success) queryCapabilities(); // the active slot may be another one
}

QString BoardComms::uploadNackDescription(quint8 code, quint8 subCode)
{
    switch (code) {
        case 0x01: return "program too large for the target slot";
        case 0x02: return "chunk offset out of bounds";
        case 0x03: return "no transfer currently open";
        case 0x04: return "transfer truncated before commit (garbage rejected, target slot intact)";
        case 0x05: {
            switch (subCode) {
                case 1:  return "commit rejected: null pointer error during loader validation";
                case 2:  return "commit rejected: invalid binary magic header (expected 'LEB2')";
                case 3:  return "commit rejected: unsupported bytecode version";
                case 4:  return "commit rejected: CRC-32 checksum mismatch";
                case 5:  return "commit rejected: hardware capacity exceeded (terminal I/O or unified RAM workspace limit)";
                case 6:  return "commit rejected: payload table or address out of bounds";
                case 7:  return "commit rejected: unrecognized instruction opcode";
                case 10: return "commit rejected: timing budget exceeded (worst-case scan exceeds fixed scan period)";
                case 12: return "commit rejected: target slot is currently active and executing";
                case 13: return "commit rejected: non-volatile flash storage write failed";
                default: return "commit/validation rejected (garbage rejected, target slot intact)";
            }
        }
        case 0x06: return "target is the active slot - choose a different, non-running slot";
        case 0x07: return "invalid slot index";
        default:   return "unknown rejection";
    }
}

void BoardComms::activateSlot(quint8 slot)
{
    if (!isConnected()) {
        emit slotActivated(false, slot, "Device not connected.");
        return;
    }

    m_pendingSlotActivation = slot;
    m_slotSeq = sendRequest(LE_CMD_SELECT_SLOT, QByteArray(1, static_cast<char>(slot)));
}
