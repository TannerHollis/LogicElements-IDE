#include "stdafx.h"
#include "EventViewerDialog.h"
#include "../comms/BoardComms.h"
#include "../comms/EventRecordReader.h"
#include "../compiler/RecordedLevel.h"
#include "le_addr.h"
#include "le_ser.h"
#include <QtCore/QUuid>
#include <algorithm>
#include <cmath>

namespace LogicElements {

namespace {

QString registerName(quint16 address)
{
    // Boolean, integer, and float registers take up two regions each
    const struct { quint16 base, mask; const char* prefix; } regions[] = {
        {REGION_DIN, 0x0FFF, "%I"},       {REGION_DOUT, 0x0FFF, "%Q"},    {REGION_AIN, 0x0FFF, "%AIN"},
        {REGION_AOUT, 0x0FFF, "%AOUT"},   {REGION_BOOL_REG, 0x1FFF, "%M"}, {REGION_INT_REG, 0x1FFF, "%N"},
        {REGION_FLOAT, 0x1FFF, "%R"},     {REGION_CMPLX, 0x0FFF, "%C"},
    };
    for (const auto& region : regions) {
        if ((address & ~region.mask) == region.base) return region.prefix + QString::number(address & region.mask);
    }
    return "constant " + QString::number(address & 0x0FFF);
}

QString edgeName(int edge)
{
    return edge == LE_SER_EDGE_RISING ? "rising" : edge == LE_SER_EDGE_FALLING ? "falling" : "both";
}

QString named(const EventSignalData& signal)
{
    return signal.alias == signal.address ? signal.address : QString("%1 (%2)").arg(signal.alias, signal.address);
}

} // namespace

RecordedEventData EventViewerDialog::eventFromRecord(const BoardRecord& record, const RecordedLevel* names)
{
    const le_event_rec_status_t& status = record.status;
    const auto* rows = reinterpret_cast<const uint8_t*>(record.rows.constData());

    RecordedEventData ev;
    ev.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.timestamp = record.triggeredAt;
    ev.triggerTimeUs = static_cast<qint64>(status.trigger_time_us);
    ev.triggerAddress = registerName(status.trigger_address);
    ev.triggerAlias = names ? names->triggerLabel : ev.triggerAddress;
    ev.triggerEdge = edgeName(status.trigger_edge);
    ev.levelId = status.level_id;
    ev.preTriggerSamples = status.trigger_row;
    ev.postTriggerSamples = status.sample_count - status.trigger_row;
    ev.unnamed = names == nullptr;
    ev.title = QString("Level %1, record %2: %3").arg(status.level_id).arg(status.record_id).arg(ev.triggerAlias);

    QStringList keys;
    for (int c = 0; c < status.channel_count; ++c) {
        const quint16 address = status.channels[c];
        const bool isComplex = (address & LE_ADDR_REGION_MASK) == REGION_CMPLX;
        EventSignalData real;
        real.isDigital = LE_ADDR_IS_DIN(address) || LE_ADDR_IS_DOUT(address) || LE_ADDR_IS_BOOL(address);
        real.address = registerName(address);
        while (keys.contains(real.address)) real.address += "'"; // two elements can share a register
        keys.append(real.address);
        real.alias = names ? names->channels.at(c).label : real.address;

        EventSignalData imaginary;
        for (int r = 0; r < status.sample_count; ++r) {
            uint64_t time = 0;
            double value = 0.0, imag = 0.0;
            if (!le_host_event_value(&status, rows, static_cast<uint16_t>(r), static_cast<uint16_t>(c), &time, &value, &imag)) break;
            real.timestampsUs.append(static_cast<qint64>(time));
            real.values.append(value);
            if (isComplex) imaginary.values.append(imag);
        }
        if (isComplex) {
            imaginary.isDigital = false;
            imaginary.timestampsUs = real.timestampsUs;
            imaginary.address = real.address + ".im";
            imaginary.alias = real.alias + ".im";
            real.address += ".re";
            real.alias += ".re";
        }
        real.name = named(real);
        ev.signalList.append(real);
        if (isComplex) {
            imaginary.name = named(imaginary);
            ev.signalList.append(imaginary);
        }
    }

    double periodUs = static_cast<double>(status.scan_period_us) * status.rate_div;
    if (periodUs <= 0.0 && !ev.signalList.isEmpty() && ev.signalList.first().timestampsUs.size() > 1) {
        const auto& times = ev.signalList.first().timestampsUs; // paced by the board, so take the average
        periodUs = static_cast<double>(times.last() - times.first()) / (times.size() - 1);
    }
    ev.sampleRateHz = periodUs > 0.0 ? qRound(1e6 / periodUs) : 0;
    return ev;
}

void EventViewerDialog::setBoardComms(BoardComms* comms)
{
    if (m_comms) disconnect(m_comms->eventRecords(), nullptr, this, nullptr);
    m_comms = comms;
    if (m_comms) {
        EventRecordReader* reader = m_comms->eventRecords();
        reader->setAutoArm(m_autoArmCheck->isChecked());
        connect(reader, &EventRecordReader::recordRead, this, &EventViewerDialog::onRecordRead);
        connect(reader, &EventRecordReader::statusChanged, this, [this]() {
            m_readError.clear();
            updateStatusBar();
        });
        connect(reader, &EventRecordReader::readFailed, this, [this](const QString& message) {
            m_readError = message;
            updateStatusBar();
        });
    }
    updateStatusBar();
}

void EventViewerDialog::pollDevice()
{
    if (m_isOffline) return;
    if (m_comms) m_comms->eventRecords()->poll();
    updateStatusBar();
}

void EventViewerDialog::onArmClicked()
{
    if (m_comms && !m_isOffline) m_comms->eventRecords()->arm();
}

void EventViewerDialog::onRecordRead(const BoardRecord& record)
{
    if (m_isOffline) { // a saved session was opened while the record was on its way
        m_comms->eventRecords()->forget();
        return;
    }

    // The board only knows register numbers. They have names if a compiled project uses the same ones.
    QList<RecordedLevel> known;
    auto find = [&](bool compile) -> const RecordedLevel* {
        known = m_nameSource ? m_nameSource(compile) : QList<RecordedLevel>();
        auto it = std::find_if(known.cbegin(), known.cend(), [&](const RecordedLevel& l) { return l.runsOn(record.status); });
        return it == known.cend() ? nullptr : &*it;
    };
    const RecordedLevel* names = find(false);
    if (!names) names = find(true);
    addEvent(eventFromRecord(record, names));
}

QString EventViewerDialog::boardState() const
{
    if (!m_comms || !m_comms->isConnected()) return tr("No board connected");
    if (!m_readError.isEmpty()) return m_readError;
    const EventRecordReader* reader = m_comms->eventRecords();
    switch (reader->board()) {
        case EventRecordReader::Board::Unknown:      return tr("Asking the board");
        case EventRecordReader::Board::NoRecorder:   return tr("The firmware of this board has no event recorder");
        case EventRecordReader::Board::NotRecording: return tr("The program on the board doesn't record anything");
        case EventRecordReader::Board::Ready:        break;
    }

    QStringList parts;
    for (const auto& level : reader->levels()) {
        QString state = tr("off");
        if (level.state == LE_EVENT_REC_ARMED) state = tr("waiting for the trigger");
        else if (level.state == LE_EVENT_REC_CAPTURING) state = tr("recording");
        else if (level.state == LE_EVENT_REC_COMPLETE) state = reader->wasRead(level) ? tr("stopped, record read") : tr("record ready");
        parts << tr("Level %1: %2").arg(level.level_id).arg(state);
    }
    if (reader->progress() >= 0) parts << tr("Reading: %1%").arg(reader->progress());
    return parts.join(" | ");
}

} // namespace LogicElements
