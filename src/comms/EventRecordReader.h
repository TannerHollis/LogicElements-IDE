#pragma once

#include "le_event_rec.h"
#include <QtCore/QByteArray>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QSet>
#include <QtCore/QTimer>

class BoardComms;

/** One completed record as the board sent it. Decode the rows with le_host_event_value. */
struct BoardRecord
{
    le_event_rec_status_t status{};
    QByteArray rows;
    QDateTime triggeredAt; // by the clock of this computer
};

/**
 * Reads the records of the board's event recorder, one request at a time.
 *
 * Replies are matched by sequence number, so this shares the connection with live monitoring.
 * The board keeps a record until arm() is called.
 */
class EventRecordReader : public QObject
{
    Q_OBJECT

public:
    enum class Board {
        Unknown,      // not asked yet
        NoRecorder,   // the firmware doesn't know the commands
        NotRecording, // the running program has no recorder
        Ready
    };

    explicit EventRecordReader(BoardComms* comms);

    void poll(); // asks for the state of every level, then reads the records that are new
    void arm();  // waits for the next trigger on every level whose record was read
    void setAutoArm(bool on) { m_autoArm = on; }
    bool autoArm() const { return m_autoArm; }
    void forget() { m_read.clear(); } // reads the records on the board again

    Board board() const { return m_board; }
    const QList<le_event_rec_status_t>& levels() const { return m_levels; }
    bool wasRead(const le_event_rec_status_t& status) const { return m_read.contains(key(status)); }
    bool canArm() const;
    int progress() const; // percent of the record being read, or -1

    void reset(); // call when the connection changes
    bool handlePacket(quint8 cmd, quint8 seq, const QByteArray& payload); // true if it was a reply to this reader

signals:
    void statusChanged();
    void recordRead(const BoardRecord& record);
    void readFailed(const QString& message);

private:
    static QString key(const le_event_rec_status_t& status);
    void send(quint8 cmd, const QByteArray& payload);
    void transmit();
    void askStatus(int index);
    void askData();
    void next();
    void stop();
    void fail(const QString& message);

    BoardComms* m_comms;
    QTimer m_timeout;
    Board m_board = Board::Unknown;
    QList<le_event_rec_status_t> m_levels;
    QList<le_event_rec_status_t> m_incoming;
    QSet<QString> m_read;
    QList<quint8> m_toArm;
    BoardRecord m_record;
    bool m_autoArm = false;

    quint8 m_cmd = 0; // request waiting for its reply, or 0
    quint8 m_seq = 0;
    QByteArray m_payload;
    int m_attempts = 0;
};
