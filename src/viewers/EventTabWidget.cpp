#include "stdafx.h"
#include "EventTabWidget.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollArea>
#include <QtCore/QJsonArray>

namespace LogicElements {

QJsonObject RecordedEventData::toJson() const
{
    QJsonObject obj;
    obj["id"] = id;
    obj["title"] = title;
    obj["timestamp"] = timestamp.isValid() ? timestamp.toString(Qt::ISODateWithMs) : "";
    obj["trigger_time_us"] = triggerTimeUs;
    obj["trigger_address"] = triggerAddress;
    obj["trigger_alias"] = triggerAlias;
    obj["trigger_edge"] = triggerEdge;
    obj["level_id"] = levelId;
    obj["sample_rate_hz"] = sampleRateHz;
    obj["pre_trigger"] = preTriggerSamples;
    obj["post_trigger"] = postTriggerSamples;
    obj["simulated"] = simulated;
    obj["unnamed"] = unnamed;

    QJsonArray sigArr;
    for (const auto& sig : signalList) {
        sigArr.append(sig.toJson());
    }
    obj["signals"] = sigArr;
    return obj;
}

RecordedEventData RecordedEventData::fromJson(const QJsonObject& obj)
{
    RecordedEventData ev;
    ev.id = obj.value("id").toString();
    ev.title = obj.value("title").toString();
    QString tsStr = obj.value("timestamp").toString();
    if (!tsStr.isEmpty()) {
        ev.timestamp = QDateTime::fromString(tsStr, Qt::ISODateWithMs);
    }
    ev.triggerTimeUs = obj.value("trigger_time_us").toVariant().toLongLong();
    ev.triggerAddress = obj.value("trigger_address").toString();
    ev.triggerAlias = obj.value("trigger_alias").toString();
    ev.triggerEdge = obj.value("trigger_edge").toString("rising");
    ev.levelId = obj.value("level_id").toInt(1);
    ev.sampleRateHz = obj.value("sample_rate_hz").toInt(1000);
    ev.preTriggerSamples = obj.value("pre_trigger").toInt(8);
    ev.postTriggerSamples = obj.value("post_trigger").toInt(24);
    // Sessions saved before this key existed hold nothing but simulated waveforms
    ev.simulated = obj.value("simulated").toBool(true);
    ev.unnamed = obj.value("unnamed").toBool();

    QJsonArray sigArr = obj.value("signals").toArray();
    for (const auto& v : sigArr) {
        if (v.isObject()) {
            ev.signalList.append(EventSignalData::fromJson(v.toObject()));
        }
    }
    return ev;
}

// =============================================================================
// EventTabWidget Implementation
// =============================================================================

EventTabWidget::EventTabWidget(const RecordedEventData& eventData, QWidget* parent)
    : QWidget(parent)
    , m_eventData(eventData)
{
    setupUi();
    // Start with 1 modular plot (clean and blank by default)
    addGraphPlot();
}

void EventTabWidget::setupUi()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(6);

    // Tab Top Bar (Event Metadata Summary + "+ Add Graph" button)
    auto* topBar = new QHBoxLayout();
    topBar->setContentsMargins(4, 2, 4, 4);

    QString trigDesc = (m_eventData.triggerAlias.isEmpty() || m_eventData.triggerAlias == m_eventData.triggerAddress) ? m_eventData.triggerAddress : QString("%1 (%2)").arg(m_eventData.triggerAlias, m_eventData.triggerAddress);
    QString summaryText = QString("Trigger: %1 | Edge: %2").arg(trigDesc, m_eventData.triggerEdge.toUpper());
    if (m_eventData.hasWaveform()) {
        summaryText += QString(" | Level: %1 | Rate: %2 Hz | Total Signals: %3").arg(m_eventData.levelId).arg(m_eventData.sampleRateHz).arg(m_eventData.signalList.size());
    }

    auto* summaryLabel = new QLabel(summaryText, this);
    summaryLabel->setProperty("role", "heading");
    topBar->addWidget(summaryLabel);

    topBar->addStretch();

    auto* addPlotBtn = new QPushButton("+ Add Graph Display", this);
    addPlotBtn->setToolTip("Add another modular waveform graph display to this event view");
    connect(addPlotBtn, &QPushButton::clicked, this, &EventTabWidget::onAddPlotClicked);
    addPlotBtn->setVisible(m_eventData.hasWaveform());
    topBar->addWidget(addPlotBtn);

    mainLayout->addLayout(topBar);

    QString warning;
    if (m_eventData.simulated) {
        warning = tr("<b>Simulated.</b> These values are made up. They don't come from a board.");
    } else if (!m_eventData.hasWaveform()) {
        warning = tr("<b>No waveform.</b> An older version of the IDE saw this trigger, at the time of the computer.");
    } else if (m_eventData.unnamed) {
        warning = tr("<b>No names.</b> The open project isn't the one that runs on the board, so the signals are called by their registers.");
    }
    if (!warning.isEmpty()) {
        auto* notice = new QLabel(warning, this);
        notice->setObjectName("eventNotice");
        notice->setWordWrap(true);
        notice->setStyleSheet("background-color: #FFF3CD; color: #664D03; padding: 6px 10px;");
        mainLayout->addWidget(notice);
    }

    // Scroll Area holding stacked modular plots
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);

    m_plotsContainer = new QWidget(scrollArea);
    m_plotsLayout = new QVBoxLayout(m_plotsContainer);
    m_plotsLayout->setContentsMargins(0, 0, 0, 0);
    m_plotsLayout->setSpacing(8);
    m_plotsLayout->addStretch();

    scrollArea->setWidget(m_plotsContainer);
    scrollArea->setVisible(m_eventData.hasWaveform());
    mainLayout->addWidget(scrollArea, 1);
    if (!m_eventData.hasWaveform()) mainLayout->addStretch();
}

void EventTabWidget::onAddPlotClicked()
{
    addGraphPlot();
}

WaveformPlotWidget* EventTabWidget::addGraphPlot(const QString& title)
{
    int idx = m_nextPlotIndex++;
    auto* plot = new WaveformPlotWidget(idx, m_plotsContainer);
    if (!title.isEmpty()) {
        plot->setPlotTitle(title);
    }
    plot->setAvailableSignals(m_eventData.signalList, m_eventData.triggerTimeUs);

    connect(plot, &WaveformPlotWidget::removePlotRequested, this, &EventTabWidget::removeGraphPlot);
    connect(plot, &WaveformPlotWidget::plotStateChanged, this, &EventTabWidget::graphPlotsChanged);

    // Insert before bottom stretch
    m_plotsLayout->insertWidget(m_plots.size(), plot);
    m_plots.append(plot);

    emit graphPlotsChanged();
    return plot;
}

void EventTabWidget::removeGraphPlot(WaveformPlotWidget* plot)
{
    if (!plot) return;
    if (m_plots.size() <= 1) {
        // Keep at least one modular graph
        plot->clearPlotSignals();
        return;
    }

    m_plots.removeAll(plot);
    m_plotsLayout->removeWidget(plot);
    plot->deleteLater();

    emit graphPlotsChanged();
}

WaveformPlotWidget* EventTabWidget::activePlot() const
{
    return m_plots.isEmpty() ? nullptr : m_plots.last();
}

QJsonObject EventTabWidget::saveState() const
{
    QJsonObject obj;
    obj["event_id"] = m_eventData.id;

    QJsonArray plotsArr;
    for (auto* plot : m_plots) {
        plotsArr.append(plot->saveState());
    }
    obj["plots"] = plotsArr;
    return obj;
}

void EventTabWidget::restoreState(const QJsonObject& obj)
{
    // Clear existing plots
    for (auto* plot : m_plots) {
        m_plotsLayout->removeWidget(plot);
        plot->deleteLater();
    }
    m_plots.clear();
    m_nextPlotIndex = 1;

    QJsonArray plotsArr = obj.value("plots").toArray();
    for (const auto& v : plotsArr) {
        if (v.isObject()) {
            auto* plot = addGraphPlot();
            plot->restoreState(v.toObject());
        }
    }

    if (m_plots.isEmpty()) {
        addGraphPlot();
    }
}

} // namespace LogicElements
