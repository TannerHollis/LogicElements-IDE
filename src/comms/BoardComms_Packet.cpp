#include "stdafx.h"
#include "BoardComms.h"
#include "EventRecordReader.h"
#include "SerReader.h"
#include "../boards/BoardProfile.h"
#include "../elements/CustomNode.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QTimer>
#include <QtCore/QDebug>

void BoardComms::handleCompletePacket(quint8 cmd, quint8 seq, const QByteArray& payload)
{
    if (m_eventRecords->handlePacket(cmd, seq, payload) || m_serReader->handlePacket(cmd, seq, payload)) return;

    switch (cmd) {
        case LogicElements::CMD_CAPS_DATA: {
            if (payload.size() >= static_cast<int>(sizeof(LogicElements::CapsPayload))) {
                m_capsRetryTimer->stop();
                const LogicElements::CapsPayload* caps = reinterpret_cast<const LogicElements::CapsPayload*>(payload.constData());
                BoardProfile prof = BoardProfile::fromCapsPayload(*caps);
                prof.setCustomNodes(m_lastProfile.customNodes()); // they arrive separately
                m_lastProfile = prof;
                const bool first = !m_haveCaps;
                m_haveCaps = true;
                if (first) {
                    if (m_monitoringEnabled) m_telemetryTimer->start();
                    emit connected(currentPortName());
                }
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
                m_lastProfile.setCustomNodes(nodes);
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
            if (seq == m_pulseSeq) m_pulseSeq = -1;
            // Other commands get an ACK too. It must not move the upload on.
            if (m_uploadState != UPLOAD_IDLE && seq == m_uploadSeq) {
                continueUpload();
            } else if (m_pendingSlotActivation >= 0 && seq == m_slotSeq) {
                quint8 activated = static_cast<quint8>(m_pendingSlotActivation);
                m_pendingSlotActivation = -1;
                emit slotActivated(true, activated, QString("Config slot %1 activated on the microcontroller.").arg(activated));
                queryCapabilities();
            }
            break;
        }

        case LogicElements::CMD_NACK: {
            quint8 nackCode = payload.isEmpty() ? 0 : static_cast<quint8>(payload.at(0));
            quint8 subCode = (payload.size() >= 2) ? static_cast<quint8>(payload.at(1)) : 0;
            QString desc = uploadNackDescription(nackCode, subCode);
            QString codeStr = (subCode != 0)
                ? QString("NACK %1:%2").arg(nackCode).arg(subCode)
                : QString("NACK %1").arg(nackCode);

            if (m_uploadState == UPLOAD_WAITING_ACTIVATE_ACK && seq == m_uploadSeq) {
                finishUpload(false, "It refused to switch to that slot.");
            } else if (m_uploadState != UPLOAD_IDLE && seq == m_uploadSeq) {
                finishUpload(false, QString("Microcontroller rejected program (%1): %2.").arg(codeStr, desc));
            } else if (m_pendingSlotActivation >= 0 && seq == m_slotSeq) {
                quint8 slot = static_cast<quint8>(m_pendingSlotActivation);
                m_pendingSlotActivation = -1;
                emit slotActivated(false, slot, QString("Microcontroller rejected slot activation (%1): %2.")
                                                .arg(codeStr).arg(desc));
            } else if (seq == m_pulseSeq) {
                m_pulseSeq = -1;
                emit pulseRefused();
            }
            break;
        }
    }
}
