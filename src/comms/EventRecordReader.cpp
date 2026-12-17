#include "stdafx.h"
#include "EventRecordReader.h"
#include "BoardComms.h"
#include <cstring>

namespace {
constexpr int REPLY_TIMEOUT_MS = 500;
constexpr int MAX_ATTEMPTS = 3;
constexpr quint8 NACK_UNKNOWN_COMMAND = 0xFF;
}

EventRecordReader::EventRecordReader(BoardComms* comms)
    : QObject(comms)
    , m_comms(comms)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(REPLY_TIMEOUT_MS);
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        if (!m_comms->isConnected() || m_comms->isUploading()) {
            stop();
        } else if (m_attempts < MAX_ATTEMPTS) {
            transmit();
        } else {
            fail(tr("The board didn't answer. The IDE asks again at the next poll."));
        }
    });
}

QString EventRecordReader::key(const le_event_rec_status_t& status)
{
    return QString("%1:%2:%3").arg(status.level_id).arg(status.record_id).arg(status.trigger_time_us);
}

bool EventRecordReader::canArm() const
{
    for (const auto& level : m_levels) {
        if (level.state == LE_EVENT_REC_COMPLETE && wasRead(level)) return true;
    }
    return false;
}

int EventRecordReader::progress() const
{
    if (m_cmd != LE_CMD_READ_EVENT) return -1;
    return static_cast<int>(100LL * m_record.rows.size() / le_host_event_record_bytes(&m_record.status));
}

void EventRecordReader::reset()
{
    stop();
    m_toArm.clear();
    m_levels.clear();
    m_board = Board::Unknown;
    emit statusChanged();
}

void EventRecordReader::poll()
{
    if (m_cmd || m_board == Board::NoRecorder || !m_comms->isConnected() || m_comms->isUploading()) return;
    askStatus(0);
}

void EventRecordReader::arm()
{
    for (const auto& level : m_levels) {
        if (level.state == LE_EVENT_REC_COMPLETE && wasRead(level) && !m_toArm.contains(level.index)) {
            m_toArm.append(level.index);
        }
    }
    if (!m_cmd && m_comms->isConnected() && !m_comms->isUploading()) next();
}

void EventRecordReader::send(quint8 cmd, const QByteArray& payload)
{
    m_cmd = cmd;
    m_payload = payload;
    m_attempts = 0;
    transmit();
}

void EventRecordReader::transmit()
{
    ++m_attempts;
    m_timeout.start();
    m_seq = m_comms->sendRequest(m_cmd, m_payload);
}

void EventRecordReader::askStatus(int index)
{
    if (index == 0) m_incoming.clear();
    send(LE_CMD_GET_EVENT_STATUS, QByteArray(1, static_cast<char>(index)));
}

void EventRecordReader::askData()
{
    const quint32 offset = static_cast<quint32>(m_record.rows.size());
    QByteArray request(LE_EVENT_DATA_HEADER, 0);
    request[0] = static_cast<char>(m_record.status.index);
    std::memcpy(request.data() + 1, &m_record.status.record_id, 4);
    std::memcpy(request.data() + 5, &offset, 4);
    send(LE_CMD_READ_EVENT, request);
}

void EventRecordReader::stop()
{
    m_timeout.stop();
    m_cmd = 0;
}

void EventRecordReader::fail(const QString& message)
{
    stop();
    m_toArm.clear();
    emit readFailed(message);
}

/** Starts the next step after a finished one: a new record first, then the levels to arm. */
void EventRecordReader::next()
{
    for (const auto& level : m_levels) {
        if (level.state != LE_EVENT_REC_COMPLETE || wasRead(level) || le_host_event_record_bytes(&level) == 0) continue;
        m_record = BoardRecord();
        m_record.status = level;
        m_record.triggeredAt = QDateTime::currentDateTime().addMSecs(
            -static_cast<qint64>((level.board_time_us - level.trigger_time_us) / 1000));
        askData();
        return;
    }
    if (!m_toArm.isEmpty()) {
        send(LE_CMD_ARM_EVENT, QByteArray(1, static_cast<char>(m_toArm.first())));
    }
}

bool EventRecordReader::handlePacket(quint8 cmd, quint8 seq, const QByteArray& payload)
{
    if (!m_cmd || seq != m_seq) return false;

    if (cmd == LE_CMD_NACK) {
        const quint8 code = payload.isEmpty() ? 0 : static_cast<quint8>(payload.at(0));
        const bool statusRequest = m_cmd == LE_CMD_GET_EVENT_STATUS;
        stop();
        m_toArm.clear();
        if (code == NACK_UNKNOWN_COMMAND) {
            m_levels.clear();
            m_board = Board::NoRecorder;
        } else if (!statusRequest) {
            m_levels.clear(); // another record took its place, or a new program was loaded
        }
        emit statusChanged();
        return true;
    }

    if (m_cmd == LE_CMD_GET_EVENT_STATUS && cmd == LE_CMD_EVENT_STATUS) {
        le_event_rec_status_t status;
        if (payload.size() < static_cast<int>(sizeof(status))) return true; // asked again after the timeout
        std::memcpy(&status, payload.constData(), sizeof(status));
        if (status.version != LE_EVENT_REC_STATUS_VERSION) {
            fail(tr("The board uses a version of the event recorder that the IDE doesn't know."));
            return true;
        }
        if (status.channel_count > LE_EVENT_REC_MAX_CHANNELS || status.index != m_incoming.size()) return true;
        stop();
        if (status.level_count > 0) m_incoming.append(status);
        if (m_incoming.size() < status.level_count) {
            askStatus(static_cast<int>(m_incoming.size()));
            return true;
        }
        m_levels = m_incoming;
        m_board = m_levels.isEmpty() ? Board::NotRecording : Board::Ready;
        next();
        emit statusChanged();
        return true;
    }

    if (m_cmd == LE_CMD_READ_EVENT && cmd == LE_CMD_EVENT_DATA) {
        const qsizetype total = le_host_event_record_bytes(&m_record.status);
        if (payload.size() <= LE_EVENT_DATA_HEADER || !payload.startsWith(m_payload) ||
            m_record.rows.size() + payload.size() - LE_EVENT_DATA_HEADER > total) {
            return true;
        }
        stop();
        m_record.rows.append(payload.mid(LE_EVENT_DATA_HEADER));
        if (m_record.rows.size() < total) {
            askData();
        } else {
            m_read.insert(key(m_record.status));
            emit recordRead(m_record);
            if (m_autoArm) arm();
            if (!m_cmd) next();
        }
        emit statusChanged();
        return true;
    }

    if (m_cmd == LE_CMD_ARM_EVENT && cmd == LE_CMD_ACK) {
        const quint8 index = m_toArm.takeFirst();
        stop();
        for (auto& level : m_levels) {
            if (level.index == index) level.state = LE_EVENT_REC_ARMED;
        }
        next();
        emit statusChanged();
        return true;
    }
    return false;
}
