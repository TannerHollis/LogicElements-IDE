#pragma once

#include "le_ser.h"
#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QTimer>

class BoardComms;

/** One change as the board noted it. */
struct SerChange
{
    le_ser_event_t event{};
    qint64 epochUs = 0; // time of day, by the clock of this computer
};

/**
 * Follows the board's list of changes, one request at a time.
 *
 * Each poll asks for the changes after the last one it has. Reading doesn't take them from the
 * board, and changes keep their numbers, so nothing is lost or read twice when the connection drops.
 */
class SerReader : public QObject
{
    Q_OBJECT

public:
    enum class Board {
        Unknown,     // not asked yet
        NoList,      // the firmware doesn't know the commands
        NotWatching, // the running program has no marked signals
        Ready
    };

    explicit SerReader(BoardComms* comms);

    void poll();
    void clearBoard(); // drops the changes on the board that were read
    void forget();     // reads the changes on the board again

    Board board() const { return m_board; }
    const le_ser_status_t& status() const { return m_status; }
    const QList<le_ser_channel_t>& channels() const { return m_channels; }
    quint32 missed() const { return m_missed; } // changes that newer ones replaced before they were read

    void reset(); // call when the connection changes
    bool handlePacket(quint8 cmd, quint8 seq, const QByteArray& payload); // true if it was a reply to this reader

signals:
    void statusChanged();
    void changesRead(const QList<SerChange>& changes);
    void readFailed(const QString& message);

private:
    void send(quint8 cmd, const QByteArray& payload);
    void transmit();
    void stop();
    void fail(const QString& message);
    void next();
    bool takeStatus(const QByteArray& payload);
    bool takeChannels(const QByteArray& payload);
    bool takeChanges(const QByteArray& payload);

    BoardComms* m_comms;
    QTimer m_timeout;
    Board m_board = Board::Unknown;
    le_ser_status_t m_status{};
    QList<le_ser_channel_t> m_channels;
    bool m_haveChannels = false;
    bool m_clear = false;
    quint32 m_lastId = 0;      // newest change that was read
    quint32 m_missed = 0;
    qint64 m_offsetUs = 0;     // time of day minus board time
    quint64 m_boardTimeUs = 0; // at the last status, 0 = never

    quint8 m_cmd = 0; // request waiting for its reply, or 0
    quint8 m_seq = 0;
    QByteArray m_payload;
    int m_attempts = 0;
};
