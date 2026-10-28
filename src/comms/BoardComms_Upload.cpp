#include "stdafx.h"
#include "BoardComms.h"
#include "../utils/Logger.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtCore/QThread>

QString BoardComms::findCliExecutable()
{
    // 1. Check adjacent to current application binary
    QString appDir = QCoreApplication::applicationDirPath();
    QString candidate = QDir(appDir).filePath("le.exe");
    if (QFile::exists(candidate)) {
        return QDir::toNativeSeparators(candidate);
    }

    // 2. Check candidate build directories relative to application binary
    QStringList relativeCandidates = {
        "../../LogicElements/build/Release/le.exe",
        "../../LogicElements/build/Debug/le.exe",
        "../LogicElements/build/Release/le.exe",
        "../LogicElements/build/Debug/le.exe",
        "../../../LogicElements/build/Release/le.exe",
        "../../../LogicElements/build/Debug/le.exe",
        "../../build/Release/le.exe",
        "../../build/Debug/le.exe"
    };
    for (const QString& rel : relativeCandidates) {
        QString full = QDir(appDir).filePath(rel);
        if (QFile::exists(full)) {
            return QDir::toNativeSeparators(QFileInfo(full).canonicalFilePath());
        }
    }

    // 3. Check known development source tree location
#ifdef QT_DEBUG
    QString devDebug = "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/build/Debug/le.exe";
    if (QFile::exists(devDebug)) {
        return QDir::toNativeSeparators(devDebug);
    }
#endif
    QString devRelease = "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/build/Release/le.exe";
    if (QFile::exists(devRelease)) {
        return QDir::toNativeSeparators(devRelease);
    }

    QString devDebugFallback = "C:/Users/tanne/OneDrive/Documents/GitHub/LogicElements/build/Debug/le.exe";
    if (QFile::exists(devDebugFallback)) {
        return QDir::toNativeSeparators(devDebugFallback);
    }

    // 4. Check system PATH
    QString pathExe = QStandardPaths::findExecutable("le");
    if (!pathExe.isEmpty()) {
        return QDir::toNativeSeparators(pathExe);
    }

    pathExe = QStandardPaths::findExecutable("le.exe");
    if (!pathExe.isEmpty()) {
        return QDir::toNativeSeparators(pathExe);
    }

    return QString();
}

void BoardComms::uploadProgramViaCli(const QString& lebinFilePath, const QString& portName, quint32 baudRate, int targetSlot)
{
    QString cliPath = findCliExecutable();
    if (cliPath.isEmpty()) {
        emit uploadFinished(false, "CLI executable 'le.exe' not found.");
        return;
    }

    if (!QFile::exists(lebinFilePath)) {
        emit uploadFinished(false, QString("Binary file not found: %1").arg(lebinFilePath));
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

    emit uploadProgress(0, "Launching le.exe upload...");

    if (!m_cliProcess) {
        m_cliProcess = new QProcess(this);
    } else if (m_cliProcess->state() != QProcess::NotRunning) {
        m_cliProcess->kill();
        m_cliProcess->waitForFinished(500);
    }

    m_cliProcess->disconnect(this);

    QStringList args;
    args << "upload" << lebinFilePath << "--port" << portName << "--baud" << QString::number(baudRate);
    if (targetSlot >= 0) {
        // Explicit slot requested by the caller. Omit --slot (targetSlot < 0) so the
        // CLI auto-selects a non-active slot (the board rejects the active one).
        args << "--slot" << QString::number(targetSlot);
    }
    args << "--run";

    connect(m_cliProcess, &QProcess::readyReadStandardOutput, this, [this]() {
        if (!m_cliProcess) return;
        QByteArray outputBytes = m_cliProcess->readAllStandardOutput();
        QString text = QString::fromUtf8(outputBytes);
        emit cliOutputReceived(text);

        static const QRegularExpression progressRe(R"((\d{1,3})%\s*(?:\(([^)]+)\))?)");
        auto match = progressRe.match(text);
        if (match.hasMatch()) {
            int pct = match.captured(1).toInt();
            QString detail = match.captured(2).trimmed();
            QString msg = detail.isEmpty() ? QString("Uploading: %1%").arg(pct)
                                          : QString("Uploading: %1% (%2)").arg(pct).arg(detail);
            emit uploadProgress(pct, msg);
        }
    });

    connect(m_cliProcess, &QProcess::readyReadStandardError, this, [this]() {
        if (!m_cliProcess) return;
        QByteArray errBytes = m_cliProcess->readAllStandardError();
        QString text = QString::fromUtf8(errBytes);
        emit cliOutputReceived(text);
    });

    connect(m_cliProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, wasConnected, wasMonitoring, portName, baudRate, lebinFilePath](int exitCode, QProcess::ExitStatus exitStatus) {
        bool success = (exitStatus == QProcess::NormalExit && exitCode == 0);

        if (lebinFilePath.contains(QDir::tempPath()) && QFile::exists(lebinFilePath)) {
            QFile::remove(lebinFilePath);
        }

        if (wasConnected) {
            QTimer::singleShot(100, this, [this, portName, baudRate, wasMonitoring]() {
                connectToPort(portName, baudRate);
                if (wasMonitoring) {
                    setLiveMonitoringEnabled(true);
                }
            });
        }

        if (success) {
            emit uploadProgress(100, "Upload completed successfully.");
            emit uploadFinished(true, "Program uploaded, verified, and running via le CLI!");
        } else {
            emit uploadFinished(false, QString("Upload failed via le CLI (exit code %1).").arg(exitCode));
        }
    });

    // 100ms yield before starting process to allow Windows COM driver to release handle
    QTimer::singleShot(100, this, [this, cliPath, args]() {
        if (m_cliProcess) {
            m_cliProcess->setWorkingDirectory(QFileInfo(cliPath).absolutePath());
            m_cliProcess->start(cliPath, args);
        }
    });
}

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
        int cfg = m_haveCaps ? m_lastProfile.limits().configSlots : 0;
        int act = m_haveCaps ? m_lastProfile.activeSlot() : 0;
        chosenSlot = (cfg > 1) ? static_cast<quint8>((act + 1) % cfg) : static_cast<quint8>(1);
        emit uploadProgress(0, QString("Auto-selecting slot %1 (active slot %2)...").arg(chosenSlot).arg(act));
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

void BoardComms::uploadProgram(const QByteArray& lebinData, int targetSlot)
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

    // Pause live telemetry polling while uploading so packets do not interleave
    m_wasMonitoringBeforeUpload = m_monitoringEnabled;
    if (m_wasMonitoringBeforeUpload) {
        m_telemetryTimer->stop();
    }

    // Resolve target slot (Auto selects non-active slot from profile)
    if (targetSlot >= 0) {
        m_uploadTargetSlot = static_cast<quint8>(targetSlot);
    } else {
        int cfg = m_haveCaps ? m_lastProfile.limits().configSlots : 0;
        int act = m_haveCaps ? m_lastProfile.activeSlot() : 0;
        m_uploadTargetSlot = (cfg > 1) ? static_cast<quint8>((act + 1) % cfg) : static_cast<quint8>(1);
    }

    m_uploadBuffer = lebinData;
    m_uploadOffset = 0;
    m_uploadAutoRun = true;

    // Send CMD_PROG_BEGIN: [4-byte total size][1-byte target slot]
    quint8 beginPayload[5];
    quint32 totalSize = static_cast<quint32>(m_uploadBuffer.size());
    beginPayload[0] = static_cast<quint8>(totalSize & 0xFF);
    beginPayload[1] = static_cast<quint8>((totalSize >> 8) & 0xFF);
    beginPayload[2] = static_cast<quint8>((totalSize >> 16) & 0xFF);
    beginPayload[3] = static_cast<quint8>((totalSize >> 24) & 0xFF);
    beginPayload[4] = m_uploadTargetSlot;

    m_uploadState = UPLOAD_WAITING_BEGIN_ACK;
    emit uploadProgress(0, QString("Initiating transfer to slot %1...").arg(m_uploadTargetSlot));
    sendPacket(LogicElements::CMD_PROG_BEGIN, ++m_seq, beginPayload, 5);
    m_uploadTimeoutTimer->start(4000);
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
    quint8 payload[1] = { slot };
    sendPacket(LogicElements::CMD_SELECT_SLOT, ++m_seq, payload, 1);
}

void BoardComms::activateSlotViaCli(const QString& portName, quint8 slot, quint32 baudRate)
{
    QString cliPath = findCliExecutable();
    if (cliPath.isEmpty()) {
        emit slotActivated(false, slot, "CLI executable 'le.exe' not found.");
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

    emit uploadProgress(100, QString("Activating config slot %1...").arg(slot));

    if (!m_cliProcess) {
        m_cliProcess = new QProcess(this);
    } else if (m_cliProcess->state() != QProcess::NotRunning) {
        m_cliProcess->kill();
        m_cliProcess->waitForFinished(500);
    }

    m_cliProcess->disconnect(this);

    // `le control --port <port> select <slot>` switches the live config.
    QStringList args;
    args << "control" << "--port" << portName << "--baud" << QString::number(baudRate)
         << "select" << QString::number(slot);

    connect(m_cliProcess, &QProcess::readyReadStandardOutput, this, [this]() {
        if (!m_cliProcess) return;
        emit cliOutputReceived(QString::fromUtf8(m_cliProcess->readAllStandardOutput()));
    });
    connect(m_cliProcess, &QProcess::readyReadStandardError, this, [this]() {
        if (!m_cliProcess) return;
        emit cliOutputReceived(QString::fromUtf8(m_cliProcess->readAllStandardError()));
    });

    connect(m_cliProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, wasConnected, wasMonitoring, portName, baudRate, slot](int exitCode, QProcess::ExitStatus exitStatus) {
        bool success = (exitStatus == QProcess::NormalExit && exitCode == 0);
        if (wasConnected) {
            QTimer::singleShot(100, this, [this, portName, baudRate, wasMonitoring]() {
                connectToPort(portName, baudRate);
                if (wasMonitoring) setLiveMonitoringEnabled(true);
            });
        }
        if (success) {
            emit slotActivated(true, slot, QString("Config slot %1 activated.").arg(slot));
        } else {
            emit slotActivated(false, slot, QString("Failed to activate config slot %1 (exit code %2).").arg(slot).arg(exitCode));
        }
    });

    QTimer::singleShot(100, this, [this, cliPath, args]() {
        if (m_cliProcess) {
            m_cliProcess->setWorkingDirectory(QFileInfo(cliPath).absolutePath());
            m_cliProcess->start(cliPath, args);
        }
    });
}
