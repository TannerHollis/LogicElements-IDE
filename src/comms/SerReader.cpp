#include "stdafx.h"
#include "SerReader.h"
#include "BoardComms.h"
#include "le_comms.h"
#include <QtCore/QDateTime>
#include <cstring>

namespace {
constexpr int REPLY_TIMEOUT_MS = 500;
constexpr int MAX_ATTEMPTS = 3;
constexpr quint8 NACK_UNKNOWN_COMMAND = 0xFF;
constexpr qint64 CLOCK_STEP_US = 50000; // smaller differences are the time that a reply took

QByteArray number(quint32 value)
{
    return QByteArray(reinterpret_cast<const char*>(&value), sizeof(value)); // both sides are little-endian
}
}

SerReader::SerReader(BoardComms* comms)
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

void SerReader::reset()
{
    // The last number stays. If the same board comes back, reading goes on from there.
    stop();
    m_clear = false;
    m_haveChannels = false;
    m_board = Board::Unknown;
    emit statusChanged();
}

void SerReader::forget()
{
    stop();
    m_lastId = 0;
    m_missed = 0;
    m_boardTimeUs = 0;
}

void SerReader::poll()
{
    if (m_cmd || m_board == Board::NoList || !m_comms->isConnected() || m_comms->isUploading()) return;
    send(LE_CMD_GET_SER_STATUS, {});
}

void SerReader::clearBoard()
{
    if (m_board != Board::Ready || m_lastId == 0) return;
    m_clear = true;
    if (!m_cmd && m_comms->isConnected() && !m_comms->isUploading()) next();
}

void SerReader::send(quint8 cmd, const QByteArray& payload)
{
    m_cmd = cmd;
    m_payload = payload;
    m_attempts = 0;
    transmit();
}

void SerReader::transmit()
{
    ++m_attempts;
    m_timeout.start();
    m_seq = m_comms->sendRequest(m_cmd, m_payload);
}

void SerReader::stop()
{
    m_timeout.stop();
    m_cmd = 0;
}

void SerReader::fail(const QString& message)
{
    stop();
    m_clear = false;
    emit readFailed(message);
}

/** Starts the next step after a finished one: the signals, then the new changes, then clearing. */
void SerReader::next()
{
    if (!m_haveChannels) {
        send(LE_CMD_GET_SER_CHANNELS, QByteArray(1, static_cast<char>(m_channels.size())));
    } else if (m_status.count > 0 && m_lastId < m_status.last_id) {
        send(LE_CMD_READ_SER, number(m_lastId));
    } else if (m_clear) {
        send(LE_CMD_CLEAR_SER, number(m_lastId));
    }
}

bool SerReader::takeStatus(const QByteArray& payload)
{
    le_ser_status_t status;
    if (payload.size() < static_cast<int>(sizeof(status))) return false;
    std::memcpy(&status, payload.constData(), sizeof(status));
    if (status.version != LE_SER_STATUS_VERSION) {
        fail(tr("The board uses a version of the list of changes that the IDE doesn't know."));
        return true;
    }
    stop();

    // A board that restarted, or another board, starts its clock and its numbers again
    const qint64 offset = QDateTime::currentMSecsSinceEpoch() * 1000 - static_cast<qint64>(status.board_time_us);
    const qint64 difference = qAbs(offset - m_offsetUs);
    const qint64 drift = 1000000 + static_cast<qint64>(status.board_time_us - m_boardTimeUs) / 2000;
    const bool known = m_boardTimeUs != 0 && status.board_time_us >= m_boardTimeUs && difference < drift;
    if (!known || status.last_id < m_lastId) {
        m_lastId = 0;
        m_missed = 0;
        m_haveChannels = false;
    }
    if (!known || difference > CLOCK_STEP_US) m_offsetUs = offset;
    m_boardTimeUs = status.board_time_us;

    // Compare the oldest change that is left with the one that should come next
    const quint32 oldest = status.last_id - status.count + 1;
    if (m_lastId == 0) {
        m_missed = status.lost;
    } else if (oldest > m_lastId + 1) {
        m_missed += qMin(oldest - m_lastId - 1, status.lost); // somebody else may have cleared the list
    }
    if (oldest > m_lastId + 1) m_lastId = oldest - 1;

    if (status.program_id != m_status.program_id || status.channel_count != m_status.channel_count) m_haveChannels = false;
    if (!m_haveChannels) m_channels.clear();
    m_status = status;
    m_board = status.channel_count > 0 ? Board::Ready : Board::NotWatching;
    if (m_board == Board::Ready) next();
    emit statusChanged();
    return true;
}

bool SerReader::takeChannels(const QByteArray& payload)
{
    const int count = static_cast<int>((payload.size() - 1) / sizeof(le_ser_channel_t));
    if (count < 1 || static_cast<quint8>(payload.at(0)) != m_channels.size() || m_channels.size() + count > m_status.channel_count) return false;
    const qsizetype first = m_channels.size();
    m_channels.resize(first + count);
    std::memcpy(m_channels.data() + first, payload.constData() + 1, count * sizeof(le_ser_channel_t));
    m_haveChannels = m_channels.size() == m_status.channel_count;
    stop();
    next();
    return true;
}

bool SerReader::takeChanges(const QByteArray& payload)
{
    if (!payload.startsWith(m_payload)) return false;
    QList<SerChange> changes;
    for (qsizetype at = m_payload.size(); at + static_cast<qsizetype>(sizeof(le_ser_event_t)) <= payload.size(); at += sizeof(le_ser_event_t)) {
        SerChange change;
        std::memcpy(&change.event, payload.constData() + at, sizeof(change.event));
        if (change.event.sequence_id <= m_lastId) return false;
        if (change.event.sequence_id > m_lastId + 1) m_missed += change.event.sequence_id - m_lastId - 1;
        m_lastId = change.event.sequence_id;
        change.epochUs = static_cast<qint64>(change.event.timestamp_us) + m_offsetUs;
        changes.append(change);
    }
    stop();
    if (changes.isEmpty()) m_lastId = m_status.last_id; // cleared in the meantime
    if (!changes.isEmpty()) emit changesRead(changes);
    if (!m_cmd) next();
    emit statusChanged();
    return true;
}

bool SerReader::handlePacket(quint8 cmd, quint8 seq, const QByteArray& payload)
{
    if (!m_cmd || seq != m_seq) return false;

    if (cmd == LE_CMD_NACK) {
        const quint8 code = payload.isEmpty() ? 0 : static_cast<quint8>(payload.at(0));
        stop();
        m_clear = false;
        m_haveChannels = false; // another program was loaded in the meantime
        if (code == NACK_UNKNOWN_COMMAND) m_board = Board::NoList;
        emit statusChanged();
        return true;
    }

    // A reply that makes no sense is asked for again after the timeout
    if (m_cmd == LE_CMD_GET_SER_STATUS && cmd == LE_CMD_SER_STATUS) {
        takeStatus(payload);
    } else if (m_cmd == LE_CMD_GET_SER_CHANNELS && cmd == LE_CMD_SER_CHANNELS) {
        takeChannels(payload);
    } else if (m_cmd == LE_CMD_READ_SER && cmd == LE_CMD_SER_DATA) {
        takeChanges(payload);
    } else if (m_cmd == LE_CMD_CLEAR_SER && cmd == LE_CMD_ACK) {
        stop();
        m_clear = false;
        m_missed = 0;
        emit statusChanged();
    } else {
        return false;
    }
    return true;
}
