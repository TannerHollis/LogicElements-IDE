#include "stdafx.h"
#include "SerViewerDialog.h"
#include "../comms/BoardComms.h"
#include "../comms/RegisterName.h"
#include "../comms/SerReader.h"
#include <algorithm>

namespace LogicElements {

void SerViewerDialog::setBoardComms(BoardComms* comms)
{
    if (m_comms) {
        disconnect(m_comms, nullptr, this, nullptr);
        disconnect(m_comms->serReader(), nullptr, this, nullptr);
    }
    m_comms = comms;
    if (m_comms) {
        connect(m_comms, &BoardComms::processImageUpdated, this, &SerViewerDialog::onLiveProcessImageReceived);
        SerReader* reader = m_comms->serReader();
        connect(reader, &SerReader::changesRead, this, &SerViewerDialog::onChangesRead);
        connect(reader, &SerReader::statusChanged, this, [this]() {
            m_readError.clear();
            if (!comparesStates()) forgetStates();
            updateStatusBar();
        });
        connect(reader, &SerReader::readFailed, this, [this](const QString& message) {
            m_readError = message;
            updateStatusBar();
        });
    }
    updateStatusBar();
}

bool SerViewerDialog::comparesStates() const
{
    if (!m_comms) return true;
    const SerReader::Board board = m_comms->serReader()->board();
    return board == SerReader::Board::NoList || board == SerReader::Board::NotWatching;
}

void SerViewerDialog::pollDevice()
{
    if (m_isOffline || !m_comms || !m_comms->isConnected()) return;
    m_comms->serReader()->poll();
    if (comparesStates()) m_comms->requestProcessImage();
}

void SerViewerDialog::findNames()
{
    const SerReader* reader = m_comms->serReader();
    const QList<le_ser_channel_t>& channels = reader->channels();
    const int program = reader->status().program_id;
    auto find = [&](bool compile) {
        const QList<SerProgram> known = m_nameSource ? m_nameSource(compile) : QList<SerProgram>();
        const auto it = std::find_if(known.cbegin(), known.cend(), [&](const SerProgram& p) { return p.runsOn(channels); });
        m_names.clear();
        if (it == known.cend()) return false;
        for (const SerProgram::Signal& signal : it->watched) m_names.append(signal.label);
        return true;
    };
    // Compiling takes a moment, so it is tried once for each program
    if (!find(false) && program != m_compiledFor) {
        m_compiledFor = program;
        find(true);
    }
}

void SerViewerDialog::onChangesRead(const QList<SerChange>& changes)
{
    if (m_isOffline) { // a saved session was opened while they were on their way
        m_comms->serReader()->forget();
        return;
    }
    findNames();
    QList<SerEventItem> items;
    for (const SerChange& change : changes) {
        SerEventItem item;
        item.sequenceId = change.event.sequence_id;
        item.timestampUs = change.epochUs;
        item.dateTime = QDateTime::fromMSecsSinceEpoch(change.epochUs / 1000);
        item.address = registerName(change.event.address);
        item.alias = m_names.value(change.event.channel, item.address);
        item.value = change.event.value;
        item.direction = item.value ? "Rising" : "Falling";
        item.byBoard = true;
        // From the board's own clock, so that it is exact. A board that restarted begins at 0 again.
        const quint64 now = change.event.timestamp_us;
        if (m_lastBoardUs != 0 && now >= m_lastBoardUs) item.deltaMs = static_cast<double>(now - m_lastBoardUs) / 1000.0;
        m_lastBoardUs = now;
        items.append(item);
    }
    addEvents(items);
}

void SerViewerDialog::onClearBoardClicked()
{
    if (m_comms && !m_isOffline) m_comms->serReader()->clearBoard();
}

QString SerViewerDialog::boardState() const
{
    if (!m_comms || !m_comms->isConnected()) return tr("No board connected");
    if (!m_readError.isEmpty()) return m_readError;
    const SerReader* reader = m_comms->serReader();
    switch (reader->board()) {
        case SerReader::Board::Unknown:     return tr("Asking the board");
        case SerReader::Board::NoList:      return tr("The firmware of this board keeps no list. Times are from this computer, and short pulses can be missed");
        case SerReader::Board::NotWatching: return tr("The program on the board has no marked signals. Times are from this computer, and short pulses can be missed");
        case SerReader::Board::Ready:       break;
    }
    QString text = tr("The board watches %1 signals and holds %2 of %3 changes")
                       .arg(reader->status().channel_count).arg(reader->status().count).arg(reader->status().capacity);
    if (reader->missed() > 0) text += tr(" | %1 older changes were replaced before the IDE read them").arg(reader->missed());
    if (!m_events.isEmpty() && m_events.last().byBoard && m_names.isEmpty()) text += tr(" | No names: the open project isn't the program on the board");
    return text;
}

} // namespace LogicElements
