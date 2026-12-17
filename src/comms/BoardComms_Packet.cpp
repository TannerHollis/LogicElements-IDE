#include "stdafx.h"
#include "BoardComms.h"
#include "EventRecordReader.h"
#include "../boards/BoardProfile.h"
#include "../elements/CustomNode.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QTimer>
#include <QtCore/QDebug>

void BoardComms::handleCompletePacket(quint8 cmd, quint8 seq, const QByteArray& payload)
{
    if (m_eventRecords->handlePacket(cmd, seq, payload)) return;

    switch (cmd) {
        case LogicElements::CMD_CAPS_DATA: {
            if (payload.size() >= static_cast<int>(sizeof(LogicElements::CapsPayload))) {
                m_capsRetryTimer->stop();
                const LogicElements::CapsPayload* caps = reinterpret_cast<const LogicElements::CapsPayload*>(payload.constData());
                BoardProfile prof = BoardProfile::fromCapsPayload(*caps);
                m_lastProfile = prof;
                m_haveCaps = true;
                setActiveChannelCounts(prof.limits().digitalInputs, prof.limits().digitalOutputs, prof.limits().boolRegs);
                emit capsReceived(prof);
                // Delay 50ms before requesting custom nodes so packet frames don't collide
                QTimer::singleShot(50, this, [this]() {
                    if (isConnected()) {
                        queryCustomNodes();
                    }
                });
            }
            break;
        }

        case LogicElements::CMD_CUSTOM_NODES_DATA: {
            QJsonDocument doc = QJsonDocument::fromJson(payload);
            if (!doc.isNull()) {
                QList<CustomNodeDefinition> nodes;
                if (doc.isArray()) {
                    nodes = CustomNodeDefinition::listFromJson(doc.array());
                } else if (doc.isObject()) {
                    if (doc.object().contains("nodes")) {
                        nodes = CustomNodeDefinition::listFromJson(doc.object()["nodes"].toArray());
                    } else {
                        nodes.append(CustomNodeDefinition::fromJson(doc.object()));
                    }
                }
                emit customNodesReceived(nodes);
            }
            break;
        }

        case LogicElements::CMD_IMAGE_DATA: {
            if (m_waitingForTiming && payload.size() >= 21) {
                m_waitingForTiming = false;
                LiveTimingReport rep;
                const quint8* d = reinterpret_cast<const quint8*>(payload.constData());
                memcpy(&rep.scanPeriodUs, d, 4);
                memcpy(&rep.worstCaseUs, d + 4, 4);
                memcpy(&rep.marginUs, d + 8, 4);
                memcpy(&rep.abstractCycles, d + 12, 4);
                memcpy(&rep.marginPct, d + 16, 2);
                memcpy(&rep.safetyMarginPct, d + 18, 2);
                rep.feasible = (d[20] != 0);
                emit timingReportReceived(rep);
                break;
            }

            // Unpack bit stream from image.regs in unified RAM pool:
            // Bit 0..din_count-1: DIN
            // Bit din_count..din_count+dout_count-1: DOUT
            // Bit din_count+dout_count..: BOOL
            quint16 dinCount = m_activeDinCount > 0 ? m_activeDinCount : 16;
            quint16 doutCount = m_activeDoutCount > 0 ? m_activeDoutCount : 16;
            quint16 boolCount = m_activeBoolCount > 0 ? m_activeBoolCount : 128;

            int dinBytes = (dinCount + 7) / 8;
            int doutBytes = (doutCount + 7) / 8;
            int boolBytes = (boolCount + 7) / 8;

            QByteArray din(dinBytes, 0);
            QByteArray dout(doutBytes, 0);
            QByteArray boolRegs(boolBytes, 0);

            const quint8* raw = reinterpret_cast<const quint8*>(payload.constData());
            int totalBits = payload.size() * 8;

            auto getBit = [&](int bitIdx) -> bool {
                if (bitIdx < 0 || bitIdx >= totalBits) return false;
                return (raw[bitIdx >> 3] & (1U << (bitIdx & 7))) != 0;
            };

            auto setBit = [](QByteArray& ba, int bitIdx, bool val) {
                if (val) {
                    ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] | (1U << (bitIdx & 7)));
                } else {
                    ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] & ~(1U << (bitIdx & 7)));
                }
            };

            for (int i = 0; i < dinCount; ++i) {
                setBit(din, i, getBit(i));
            }
            for (int i = 0; i < doutCount; ++i) {
                setBit(dout, i, getBit(dinCount + i));
            }
            for (int i = 0; i < boolCount; ++i) {
                setBit(boolRegs, i, getBit(dinCount + doutCount + i));
            }

            emit processImageUpdated(din, dout, boolRegs);
            break;
        }

        case LogicElements::CMD_ACK: {
            emit packetAckReceived(cmd, 0);

            if (m_uploadState == UPLOAD_WAITING_BEGIN_ACK) {
                m_uploadState = UPLOAD_SENDING_CHUNKS;
                m_uploadOffset = 0;
            }

            if (m_uploadState == UPLOAD_SENDING_CHUNKS || m_uploadState == UPLOAD_WAITING_CHUNK_ACK) {
                if (m_uploadOffset < m_uploadBuffer.size()) {
                    int remaining = m_uploadBuffer.size() - m_uploadOffset;
                    int chunkSize = qMin(remaining, CHUNK_SIZE);

                    QByteArray chunkPayload;
                    chunkPayload.resize(2 + chunkSize);
                    chunkPayload[0] = static_cast<char>(m_uploadOffset & 0xFF);
                    chunkPayload[1] = static_cast<char>((m_uploadOffset >> 8) & 0xFF);
                    memcpy(chunkPayload.data() + 2, m_uploadBuffer.constData() + m_uploadOffset, chunkSize);

                    m_uploadOffset += chunkSize;
                    m_uploadState = UPLOAD_WAITING_CHUNK_ACK;

                    int percent = (m_uploadOffset * 100) / m_uploadBuffer.size();
                    emit uploadProgress(percent, QString("Uploading: %1 / %2 bytes (%3%)")
                                                    .arg(m_uploadOffset).arg(m_uploadBuffer.size()).arg(percent));

                    sendPacket(LogicElements::CMD_PROG_CHUNK, ++m_seq,
                               reinterpret_cast<const quint8*>(chunkPayload.constData()),
                               static_cast<quint16>(chunkPayload.size()));
                    m_uploadTimeoutTimer->start();
                } else {
                    // All chunks sent -> send CMD_PROG_END
                    m_uploadState = UPLOAD_WAITING_END_ACK;
                    emit uploadProgress(100, "Verifying CRC32 and committing to flash...");
                    sendPacket(LogicElements::CMD_PROG_END, ++m_seq, nullptr, 0);
                    m_uploadTimeoutTimer->start();
                }
            } else if (m_uploadState == UPLOAD_WAITING_END_ACK) {
                // Program verified & committed to flash slot! Now activate it into the VM
                m_uploadState = UPLOAD_WAITING_ACTIVATE_ACK;
                emit uploadProgress(100, QString("Activating config slot %1...").arg(m_uploadTargetSlot));
                quint8 slotPayload[1] = { m_uploadTargetSlot };
                sendPacket(LogicElements::CMD_SELECT_SLOT, ++m_seq, slotPayload, 1);
                m_uploadTimeoutTimer->start(3000);
            } else if (m_uploadState == UPLOAD_WAITING_ACTIVATE_ACK) {
                // Slot activated! Now start execution if auto-run requested
                if (m_uploadAutoRun) {
                    m_uploadState = UPLOAD_WAITING_START_ACK;
                    emit uploadProgress(100, "Starting PLC execution...");
                    quint8 action = 1; // 1 = START
                    sendPacket(LogicElements::CMD_CONTROL, ++m_seq, &action, 1);
                    m_uploadTimeoutTimer->start(3000);
                } else {
                    m_uploadState = UPLOAD_IDLE;
                    m_uploadTimeoutTimer->stop();
                    if (m_wasMonitoringBeforeUpload) {
                        setLiveMonitoringEnabled(true);
                    }
                    emit uploadProgress(100, "Upload completed successfully.");
                    emit uploadFinished(true, QString("Program uploaded, verified, and committed to slot %1!")
                                                .arg(m_uploadTargetSlot));
                    queryCapabilities();
                }
            } else if (m_uploadState == UPLOAD_WAITING_START_ACK) {
                // PLC execution started!
                m_uploadState = UPLOAD_IDLE;
                m_uploadTimeoutTimer->stop();
                if (m_wasMonitoringBeforeUpload) {
                    setLiveMonitoringEnabled(true);
                }
                emit uploadProgress(100, "Program running.");
                emit uploadFinished(true, QString("Program uploaded, verified, activated (slot %1), and started on microcontroller!")
                                            .arg(m_uploadTargetSlot));
                queryCapabilities();
            } else if (m_pendingSlotActivation >= 0) {
                quint8 activated = static_cast<quint8>(m_pendingSlotActivation);
                m_pendingSlotActivation = -1;
                emit slotActivated(true, activated, QString("Config slot %1 activated on the microcontroller.").arg(activated));
                queryCapabilities();
            }
            break;
        }

        case LogicElements::CMD_NACK: {
            m_uploadTimeoutTimer->stop();
            quint8 nackCode = payload.isEmpty() ? 0 : static_cast<quint8>(payload.at(0));
            quint8 subCode = (payload.size() >= 2) ? static_cast<quint8>(payload.at(1)) : 0;
            QString desc = uploadNackDescription(nackCode, subCode);
            QString codeStr = (subCode != 0)
                ? QString("NACK %1:%2").arg(nackCode).arg(subCode)
                : QString("NACK %1").arg(nackCode);

            if (m_uploadState != UPLOAD_IDLE) {
                m_uploadState = UPLOAD_IDLE;
                if (m_wasMonitoringBeforeUpload) {
                    setLiveMonitoringEnabled(true);
                }
                emit uploadFinished(false, QString("Microcontroller rejected program (%1): %2.")
                                            .arg(codeStr).arg(desc));
            } else if (m_pendingSlotActivation >= 0) {
                quint8 slot = static_cast<quint8>(m_pendingSlotActivation);
                m_pendingSlotActivation = -1;
                emit slotActivated(false, slot, QString("Microcontroller rejected slot activation (%1): %2.")
                                                .arg(codeStr).arg(desc));
            }
            break;
        }
    }
}
