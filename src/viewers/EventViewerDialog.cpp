#include "stdafx.h"
#include "EventViewerDialog.h"
#include "../comms/BoardComms.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"

#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonArray>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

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

    QString trigDesc = m_eventData.triggerAlias.isEmpty() ? m_eventData.triggerAddress : QString("%1 (%2)").arg(m_eventData.triggerAlias, m_eventData.triggerAddress);
    QString summaryText = QString("Trigger: %1 | Edge: %2 | Rate: %3 Hz | Total Signals: %4")
                          .arg(trigDesc)
                          .arg(m_eventData.triggerEdge.toUpper())
                          .arg(m_eventData.sampleRateHz)
                          .arg(m_eventData.signalList.size());

    auto* summaryLabel = new QLabel(summaryText, this);
    summaryLabel->setStyleSheet("color: #00E5FF; font-weight: bold; font-size: 11px;");
    topBar->addWidget(summaryLabel);

    topBar->addStretch();

    auto* addPlotBtn = new QPushButton("+ Add Graph Display", this);
    addPlotBtn->setToolTip("Add another modular waveform graph display to this event view");
    addPlotBtn->setStyleSheet(
        "QPushButton { background-color: #0E639C; color: #FFFFFF; font-weight: bold; "
        "padding: 4px 12px; border-radius: 3px; font-size: 11px; }"
        "QPushButton:hover { background-color: #1177BB; }"
    );
    connect(addPlotBtn, &QPushButton::clicked, this, &EventTabWidget::onAddPlotClicked);
    topBar->addWidget(addPlotBtn);

    mainLayout->addLayout(topBar);

    // Scroll Area holding stacked modular plots
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setStyleSheet("QScrollArea { border: none; background-color: transparent; }");

    m_plotsContainer = new QWidget(scrollArea);
    m_plotsLayout = new QVBoxLayout(m_plotsContainer);
    m_plotsLayout->setContentsMargins(0, 0, 0, 0);
    m_plotsLayout->setSpacing(8);
    m_plotsLayout->addStretch();

    scrollArea->setWidget(m_plotsContainer);
    mainLayout->addWidget(scrollArea, 1);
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

// =============================================================================
// EventViewerDialog Implementation
// =============================================================================

EventViewerDialog::EventViewerDialog(QWidget* parent, BoardComms* comms, ProjectModel* model)
    : QDialog(parent)
    , m_comms(comms)
    , m_projectModel(model)
{
    setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setWindowTitle("Event Recorder (Oscillography / Waveform Capture) Viewer");
    resize(1200, 720);

    setupUi();

    m_pollTimer = new QTimer(this);
    connect(m_pollTimer, &QTimer::timeout, this, &EventViewerDialog::pollDevice);
    m_pollTimer->start(500); // Default 500ms polling

    if (m_comms) {
        setBoardComms(m_comms);
    }

    updateStatusBar();
}

EventViewerDialog::~EventViewerDialog()
{
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
}

void EventViewerDialog::setBoardComms(BoardComms* comms)
{
    if (m_comms) {
        disconnect(m_comms, &BoardComms::processImageUpdated, this, &EventViewerDialog::onLiveProcessImageReceived);
    }
    m_comms = comms;
    if (m_comms) {
        connect(m_comms, &BoardComms::processImageUpdated, this, &EventViewerDialog::onLiveProcessImageReceived);
    }
    updateStatusBar();
}

void EventViewerDialog::setupUi()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    // 1. Top Control Bar (Polling, Pause, Arm, Session Export/Import)
    auto* topBar = new QHBoxLayout();
    topBar->setSpacing(8);

    m_statusBadge = new QLabel("Live Mode", this);
    m_statusBadge->setStyleSheet(
        "background-color: #0E639C; color: #FFFFFF; font-weight: bold; "
        "padding: 4px 10px; border-radius: 3px; font-size: 11px;"
    );
    topBar->addWidget(m_statusBadge);

    auto* rateLabel = new QLabel("Polling Rate:", this);
    rateLabel->setStyleSheet("color: #CCCCCC; font-weight: bold;");
    topBar->addWidget(rateLabel);

    m_rateCombo = new QComboBox(this);
    m_rateCombo->addItem("500 ms", 500);
    m_rateCombo->addItem("1.0 s", 1000);
    m_rateCombo->addItem("2.0 s", 2000);
    m_rateCombo->addItem("5.0 s", 5000);
    m_rateCombo->setCurrentIndex(0); // 500ms default
    connect(m_rateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &EventViewerDialog::onRateChanged);
    topBar->addWidget(m_rateCombo);

    m_pauseBtn = new QPushButton("Pause", this);
    m_pauseBtn->setToolTip("Pause or resume periodic event polling");
    connect(m_pauseBtn, &QPushButton::clicked, this, &EventViewerDialog::onTogglePauseClicked);
    topBar->addWidget(m_pauseBtn);

    m_pollNowBtn = new QPushButton("Poll Now", this);
    m_pollNowBtn->setToolTip("Trigger a single manual query for completed event captures");
    connect(m_pollNowBtn, &QPushButton::clicked, this, &EventViewerDialog::pollDevice);
    topBar->addWidget(m_pollNowBtn);

    m_armBtn = new QPushButton("Arm Capture", this);
    m_armBtn->setToolTip("Re-arm the event recorder for another trigger capture");
    connect(m_armBtn, &QPushButton::clicked, this, [this]() {
        m_isArmed = true;
        updateStatusBar();
    });
    topBar->addWidget(m_armBtn);

    m_simEventBtn = new QPushButton("Simulate Trigger", this);
    m_simEventBtn->setToolTip("Simulate an event trigger and capture waveforms using current project channels");
    connect(m_simEventBtn, &QPushButton::clicked, this, &EventViewerDialog::triggerSimulatedEvent);
    topBar->addWidget(m_simEventBtn);

    topBar->addStretch();

    m_goLiveBtn = new QPushButton("Resume Live", this);
    m_goLiveBtn->setToolTip("Switch back to live device monitoring from offline session");
    m_goLiveBtn->setVisible(false);
    connect(m_goLiveBtn, &QPushButton::clicked, this, [this]() {
        setOffline(false);
    });
    topBar->addWidget(m_goLiveBtn);

    m_exportBtn = new QPushButton("Export Session...", this);
    m_exportBtn->setToolTip("Export on-screen view, modular graph plots, and all signal data (*.leevr)");
    connect(m_exportBtn, &QPushButton::clicked, this, &EventViewerDialog::onExportClicked);
    topBar->addWidget(m_exportBtn);

    m_importBtn = new QPushButton("Import Session...", this);
    m_importBtn->setToolTip("Load an offline event session file (*.leevr)");
    connect(m_importBtn, &QPushButton::clicked, this, &EventViewerDialog::onImportClicked);
    topBar->addWidget(m_importBtn);

    mainLayout->addLayout(topBar);

    // 2. Main Horizontal Splitter (Sidebar on Left, Multi-Event Tabs on Right)
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(4);

    // Left Sidebar: Recorded Events + Elements / Signals List
    auto* sidebarWidget = new QWidget(splitter);
    sidebarWidget->setMinimumWidth(260);
    sidebarWidget->setMaximumWidth(380);
    auto* sidebarLayout = new QVBoxLayout(sidebarWidget);
    sidebarLayout->setContentsMargins(0, 0, 4, 0);
    sidebarLayout->setSpacing(6);

    // Section 1: Recorded Events
    auto* eventsHeader = new QLabel("Recorded Events:", sidebarWidget);
    eventsHeader->setStyleSheet("font-weight: bold; color: #E0E0E0; font-size: 11px;");
    sidebarLayout->addWidget(eventsHeader);

    m_eventsList = new QListWidget(sidebarWidget);
    m_eventsList->setStyleSheet(
        "QListWidget { background-color: #202024; color: #E0E0E0; border: 1px solid #33333C; border-radius: 3px; }"
        "QListWidget::item { padding: 6px; border-bottom: 1px solid #2B2B32; }"
        "QListWidget::item:selected { background-color: #0E639C; color: #FFFFFF; }"
    );
    connect(m_eventsList, &QListWidget::itemSelectionChanged, this, &EventViewerDialog::onEventSelected);
    connect(m_eventsList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (item) openEventInTab(item->data(Qt::UserRole).toString());
    });
    sidebarLayout->addWidget(m_eventsList, 1);

    auto* openTabBtn = new QPushButton("Open in Tab", sidebarWidget);
    connect(openTabBtn, &QPushButton::clicked, this, [this]() {
        auto* item = m_eventsList->currentItem();
        if (item) openEventInTab(item->data(Qt::UserRole).toString());
    });
    sidebarLayout->addWidget(openTabBtn);

    // Section 2: Elements / Signals in Event
    auto* signalsHeader = new QLabel("Event Signals (Drag onto Graph):", sidebarWidget);
    signalsHeader->setStyleSheet("font-weight: bold; color: #E0E0E0; font-size: 11px; margin-top: 6px;");
    sidebarLayout->addWidget(signalsHeader);

    auto* dragHint = new QLabel("Drag signals onto any graph plot to display waveform", sidebarWidget);
    dragHint->setWordWrap(true);
    dragHint->setStyleSheet("color: #9E9E9E; font-size: 10px; font-style: italic;");
    sidebarLayout->addWidget(dragHint);

    m_signalsList = new QListWidget(sidebarWidget);
    m_signalsList->setDragEnabled(true);
    m_signalsList->setDragDropMode(QAbstractItemView::DragOnly);
    m_signalsList->setStyleSheet(
        "QListWidget { background-color: #202024; color: #E0E0E0; border: 1px solid #33333C; border-radius: 3px; }"
        "QListWidget::item { padding: 5px; border-bottom: 1px solid #2B2B32; font-size: 11px; }"
        "QListWidget::item:selected { background-color: #094771; color: #FFFFFF; }"
    );
    connect(m_signalsList, &QListWidget::itemDoubleClicked, this, &EventViewerDialog::onAddSelectedSignalToActivePlot);
    sidebarLayout->addWidget(m_signalsList, 2);

    m_addSignalBtn = new QPushButton("+ Add Signal to Active Graph", sidebarWidget);
    m_addSignalBtn->setToolTip("Shortcut to add the selected signal to the active graph plot");
    connect(m_addSignalBtn, &QPushButton::clicked, this, &EventViewerDialog::onAddSelectedSignalToActivePlot);
    sidebarLayout->addWidget(m_addSignalBtn);

    splitter->addWidget(sidebarWidget);

    // Right Side: Multi-Event Tabs Area
    m_eventTabs = new QTabWidget(splitter);
    m_eventTabs->setTabsClosable(true);
    m_eventTabs->setMovable(true);
    m_eventTabs->setStyleSheet(
        "QTabWidget::pane { border: 1px solid #33333C; background-color: #1A1A1E; }"
        "QTabBar::tab { background-color: #252528; color: #9E9E9E; padding: 6px 14px; border: 1px solid #33333C; border-bottom: none; }"
        "QTabBar::tab:selected { background-color: #1A1A1E; color: #FFFFFF; border-top: 2px solid #00E5FF; }"
    );
    connect(m_eventTabs, &QTabWidget::tabCloseRequested, this, &EventViewerDialog::closeEventTab);
    splitter->addWidget(m_eventTabs);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    mainLayout->addWidget(splitter, 1);

    // Bottom Stats Bar
    auto* bottomBar = new QHBoxLayout();
    m_statsLabel = new QLabel("Events: 0 captured | State: Armed", this);
    m_statsLabel->setStyleSheet("color: #9E9E9E; font-size: 11px;");
    bottomBar->addWidget(m_statsLabel);
    bottomBar->addStretch();
    mainLayout->addLayout(bottomBar);
}

int EventViewerDialog::pollingIntervalMs() const
{
    return m_rateCombo ? m_rateCombo->currentData().toInt() : 500;
}

void EventViewerDialog::setPollingIntervalMs(int ms)
{
    if (!m_rateCombo) return;
    for (int i = 0; i < m_rateCombo->count(); ++i) {
        if (m_rateCombo->itemData(i).toInt() == ms) {
            m_rateCombo->setCurrentIndex(i);
            return;
        }
    }
}

void EventViewerDialog::setPaused(bool paused)
{
    m_isPaused = paused;
    if (m_pauseBtn) {
        m_pauseBtn->setText(m_isPaused ? "Resume" : "Pause");
    }
    if (m_pollTimer) {
        if (m_isPaused || m_isOffline) {
            m_pollTimer->stop();
        } else {
            m_pollTimer->start(pollingIntervalMs());
        }
    }
    updateStatusBar();
}

void EventViewerDialog::setOffline(bool offline, const QString& sessionName)
{
    m_isOffline = offline;
    m_sessionName = sessionName;
    if (m_goLiveBtn) {
        m_goLiveBtn->setVisible(m_isOffline);
    }
    if (m_pollTimer) {
        if (m_isOffline || m_isPaused) {
            m_pollTimer->stop();
        } else {
            m_pollTimer->start(pollingIntervalMs());
        }
    }
    updateStatusBar();
}

void EventViewerDialog::onRateChanged(int index)
{
    Q_UNUSED(index);
    if (m_pollTimer && !m_isPaused && !m_isOffline) {
        m_pollTimer->start(pollingIntervalMs());
    }
    updateStatusBar();
}

void EventViewerDialog::onTogglePauseClicked()
{
    setPaused(!m_isPaused);
}

void EventViewerDialog::pollDevice()
{
    if (m_isOffline) return;

    if (m_comms && m_comms->isConnected()) {
        m_comms->requestProcessImage();
    }
}

void EventViewerDialog::onLiveProcessImageReceived(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_isOffline || (din.isEmpty() && dout.isEmpty() && boolRegs.isEmpty())) return;

    int dinCount = m_projectModel ? m_projectModel->boardProfile().limits().digitalInputs : 16;
    int doutCount = m_projectModel ? m_projectModel->boardProfile().limits().digitalOutputs : 16;
    int boolCount = m_projectModel ? m_projectModel->boardProfile().limits().boolRegs : 128;
    if (dinCount <= 0) dinCount = 16;
    if (doutCount <= 0) doutCount = 16;
    if (boolCount <= 0) boolCount = 128;

    QByteArray curDin = din;
    QByteArray curDout = dout;
    QByteArray curBool = boolRegs;

    // Backward compatibility: if only 1 combined array was passed (e.g. from unit tests)
    if (curDout.isEmpty() && curBool.isEmpty() && !curDin.isEmpty()) {
        int dinBytes = (dinCount + 7) / 8;
        int doutBytes = (doutCount + 7) / 8;
        int boolBytes = (boolCount + 7) / 8;

        QByteArray splitDin(dinBytes, 0);
        QByteArray splitDout(doutBytes, 0);
        QByteArray splitBool(boolBytes, 0);

        auto getBit = [&](int bitIdx) -> bool {
            if (bitIdx < 0 || bitIdx >= curDin.size() * 8) return false;
            return (curDin.at(bitIdx >> 3) & (1U << (bitIdx & 7))) != 0;
        };
        auto setBit = [](QByteArray& ba, int bitIdx, bool val) {
            if (val) ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] | (1U << (bitIdx & 7)));
            else     ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] & ~(1U << (bitIdx & 7)));
        };

        for (int i = 0; i < dinCount; ++i) setBit(splitDin, i, getBit(i));
        for (int i = 0; i < doutCount; ++i) setBit(splitDout, i, getBit(dinCount + i));
        for (int i = 0; i < boolCount; ++i) setBit(splitBool, i, getBit(dinCount + doutCount + i));

        curDin = splitDin;
        curDout = splitDout;
        curBool = splitBool;
    }

    // Check if armed and if trigger condition fired
    if (m_isArmed && m_projectModel) {
        const auto& cfg = m_projectModel->eventRecorderConfig();
        if (cfg.enabled) {
            QString trigAddr = cfg.trigger;
            bool hasOld = false, oldVal = false;
            bool hasNew = false, newVal = false;

            if (trigAddr.startsWith("%I") && !m_prevDin.isEmpty()) {
                int bitIdx = trigAddr.mid(2).toInt();
                int byteIdx = bitIdx / 8;
                int bitOffset = bitIdx % 8;
                if (byteIdx < curDin.size() && byteIdx < m_prevDin.size()) {
                    oldVal = (m_prevDin.at(byteIdx) & (1 << bitOffset)) != 0;
                    newVal = (curDin.at(byteIdx) & (1 << bitOffset)) != 0;
                    hasOld = hasNew = true;
                }
            } else if (trigAddr.startsWith("%Q") && !m_prevDout.isEmpty()) {
                int bitIdx = trigAddr.mid(2).toInt();
                int byteIdx = bitIdx / 8;
                int bitOffset = bitIdx % 8;
                if (byteIdx < curDout.size() && byteIdx < m_prevDout.size()) {
                    oldVal = (m_prevDout.at(byteIdx) & (1 << bitOffset)) != 0;
                    newVal = (curDout.at(byteIdx) & (1 << bitOffset)) != 0;
                    hasOld = hasNew = true;
                }
            } else if (trigAddr.startsWith("%M") && !m_prevBoolRegs.isEmpty()) {
                int bitIdx = trigAddr.mid(2).toInt();
                int byteIdx = bitIdx / 8;
                int bitOffset = bitIdx % 8;
                if (byteIdx < curBool.size() && byteIdx < m_prevBoolRegs.size()) {
                    oldVal = (m_prevBoolRegs.at(byteIdx) & (1 << bitOffset)) != 0;
                    newVal = (curBool.at(byteIdx) & (1 << bitOffset)) != 0;
                    hasOld = hasNew = true;
                }
            }

            if (hasOld && hasNew) {
                bool fired = false;
                if (cfg.triggerEdge == "rising" && !oldVal && newVal) fired = true;
                else if (cfg.triggerEdge == "falling" && oldVal && !newVal) fired = true;
                else if (cfg.triggerEdge == "both" && (oldVal != newVal)) fired = true;

                if (fired) {
                    m_isArmed = false;
                    triggerSimulatedEvent(); // Record event capture
                }
            }
        }
    }

    m_prevDin = curDin;
    m_prevDout = curDout;
    m_prevBoolRegs = curBool;
    m_prevImage = din;
}

void EventViewerDialog::addEvent(const RecordedEventData& eventData)
{
    m_events.append(eventData);
    updateEventsListUI();

    // Select this event and open in tab if it's the first
    if (m_events.size() == 1) {
        m_eventsList->setCurrentRow(0);
        openEventInTab(eventData.id);
    }

    updateStatusBar();
}

void EventViewerDialog::clearEvents()
{
    m_events.clear();
    m_eventTabs->clear();
    m_eventsList->clear();
    m_signalsList->clear();
    updateStatusBar();
}

void EventViewerDialog::updateEventsListUI()
{
    m_eventsList->clear();
    for (const auto& ev : m_events) {
        auto* item = new QListWidgetItem(m_eventsList);
        item->setText(QString("%1\n%2 (%3 samples)").arg(ev.title).arg(ev.timestamp.toString("HH:mm:ss.zzz")).arg(ev.preTriggerSamples + ev.postTriggerSamples));
        item->setData(Qt::UserRole, ev.id);
    }
}

void EventViewerDialog::onEventSelected()
{
    auto* item = m_eventsList->currentItem();
    if (!item) return;

    QString evId = item->data(Qt::UserRole).toString();
    for (const auto& ev : m_events) {
        if (ev.id == evId) {
            updateSignalsListUI(ev);
            break;
        }
    }
}

void EventViewerDialog::updateSignalsListUI(const RecordedEventData& ev)
{
    m_signalsList->clear();
    for (const auto& sig : ev.signalList) {
        auto* item = new QListWidgetItem(m_signalsList);
        QString typeBadge = sig.isDigital ? "[Digital]" : "[Analog]";
        QString disp = sig.alias.isEmpty() ? QString("%1 %2").arg(typeBadge, sig.address) : QString("%1 %2 (%3)").arg(typeBadge, sig.alias, sig.address);
        item->setText(disp);
        item->setData(Qt::UserRole, sig.address);
        item->setToolTip(QString("Address: %1 | Type: %2 | Samples: %3").arg(sig.address, sig.isDigital ? "Digital" : "Analog").arg(sig.values.size()));
    }
}

EventTabWidget* EventViewerDialog::tabWidgetForEventId(const QString& eventId) const
{
    for (int i = 0; i < m_eventTabs->count(); ++i) {
        auto* tab = qobject_cast<EventTabWidget*>(m_eventTabs->widget(i));
        if (tab && tab->eventId() == eventId) {
            return tab;
        }
    }
    return nullptr;
}

void EventViewerDialog::openEventInTab(const QString& eventId)
{
    // If tab already open, switch to it
    for (int i = 0; i < m_eventTabs->count(); ++i) {
        auto* tab = qobject_cast<EventTabWidget*>(m_eventTabs->widget(i));
        if (tab && tab->eventId() == eventId) {
            m_eventTabs->setCurrentIndex(i);
            return;
        }
    }

    // Find event data
    for (const auto& ev : m_events) {
        if (ev.id == eventId) {
            auto* newTab = new EventTabWidget(ev, m_eventTabs);
            int idx = m_eventTabs->addTab(newTab, ev.title);
            m_eventTabs->setCurrentIndex(idx);
            updateSignalsListUI(ev);
            return;
        }
    }
}

void EventViewerDialog::closeEventTab(int tabIndex)
{
    if (tabIndex >= 0 && tabIndex < m_eventTabs->count()) {
        QWidget* w = m_eventTabs->widget(tabIndex);
        m_eventTabs->removeTab(tabIndex);
        delete w;
    }
}

void EventViewerDialog::onAddSelectedSignalToActivePlot()
{
    auto* sigItem = m_signalsList->currentItem();
    if (!sigItem) return;

    QString addr = sigItem->data(Qt::UserRole).toString();
    auto* tab = qobject_cast<EventTabWidget*>(m_eventTabs->currentWidget());
    if (tab) {
        auto* plot = tab->activePlot();
        if (plot) {
            plot->addSignal(addr);
        }
    }
}

void EventViewerDialog::triggerSimulatedEvent()
{
    qint64 nowUs = QDateTime::currentMSecsSinceEpoch() * 1000;
    RecordedEventData ev;
    ev.id = QString("EVT_%1").arg(m_eventCounter++);
    ev.timestamp = QDateTime::currentDateTime();
    ev.triggerTimeUs = nowUs;
    ev.levelId = 1;
    ev.sampleRateHz = 1000; // 1 kHz
    ev.preTriggerSamples = 8;
    ev.postTriggerSamples = 24;

    QString trigAddr = "%I0";
    QString trigEdge = "rising";

    if (m_projectModel) {
        const auto& cfg = m_projectModel->eventRecorderConfig();
        if (!cfg.trigger.isEmpty()) trigAddr = cfg.trigger;
        if (!cfg.triggerEdge.isEmpty()) trigEdge = cfg.triggerEdge;
    }

    ev.triggerAddress = trigAddr;
    ev.triggerEdge = trigEdge;
    ev.triggerAlias = m_projectModel ? m_projectModel->pinAliases().value(trigAddr, "ESTOP") : "ESTOP";
    ev.title = QString("Event #%1: %2 (%3)").arg(m_eventCounter - 1).arg(ev.triggerAlias, trigAddr);

    int totalSamples = ev.preTriggerSamples + ev.postTriggerSamples;

    // Determine monitored signal addresses from project settings and canvas
    QStringList addresses;
    if (m_projectModel) {
        const auto& cfg = m_projectModel->eventRecorderConfig();
        if (!cfg.levels.isEmpty() && !cfg.levels[0].registers.isEmpty()) {
            addresses = cfg.levels[0].registers;
        }
        for (NodeGraph* g : m_projectModel->graphs()) {
            if (!g) continue;
            for (NodeBase* n : g->nodes()) {
                if (!n || !n->isEventRecEnabledForLevel(1)) continue;
                QString addr = n->property("address").toString().trimmed();
                if (addr.isEmpty()) addr = m_projectModel->boardProfile().resolvePinAlias(n->title());
                if (addr.isEmpty()) addr = n->title();
                if (!addr.isEmpty() && !addresses.contains(addr)) {
                    addresses.append(addr);
                }
            }
        }
    }
    if (!addresses.contains(trigAddr)) {
        addresses.prepend(trigAddr);
    }
    if (addresses.size() <= 1) {
        QStringList fallbacks = {"%Q0", "%M0", "%AIN0", "%R0"};
        for (const QString& fb : fallbacks) {
            if (!addresses.contains(fb)) addresses.append(fb);
        }
    }
    for (const QString& addr : addresses) {
        EventSignalData sig;
        sig.address = addr;
        sig.isDigital = !addr.startsWith("%AIN") && !addr.startsWith("%R");
        sig.alias = m_projectModel ? m_projectModel->pinAliases().value(addr, addr) : addr;
        sig.name = QString("%1 (%2)").arg(sig.alias, sig.address);

        for (int s = 0; s < totalSamples; ++s) {
            qint64 t = nowUs + static_cast<qint64>((s - ev.preTriggerSamples) * (1000000.0 / ev.sampleRateHz));
            sig.timestampsUs.append(t);

            if (sig.isDigital) {
                if (addr == trigAddr) {
                    sig.values.append(s >= ev.preTriggerSamples ? 1.0f : 0.0f);
                } else if (addr == "%Q0") {
                    sig.values.append(s >= ev.preTriggerSamples + 2 ? 1.0f : 0.0f);
                } else {
                    sig.values.append((s % 4 < 2) ? 1.0f : 0.0f);
                }
            } else {
                if (addr == "%AIN0") {
                    float base = 120.0f;
                    float ripple = (s >= ev.preTriggerSamples) ? 25.0f : 5.0f;
                    sig.values.append(base + ripple * std::sin(s * 0.35f));
                } else {
                    float ramp = static_cast<float>(s * 2.5f);
                    sig.values.append(ramp);
                }
            }
        }
        ev.signalList.append(sig);
    }

    addEvent(ev);
}

void EventViewerDialog::updateStatusBar()
{
    if (m_statusBadge) {
        if (m_isOffline) {
            m_statusBadge->setText(QString("Offline Session%1").arg(m_sessionName.isEmpty() ? "" : QString(": %1").arg(m_sessionName)));
            m_statusBadge->setStyleSheet(
                "background-color: #6C757D; color: #FFFFFF; font-weight: bold; "
                "padding: 4px 10px; border-radius: 3px; font-size: 11px;"
            );
        } else if (m_isPaused) {
            m_statusBadge->setText("Live (Paused)");
            m_statusBadge->setStyleSheet(
                "background-color: #D32F2F; color: #FFFFFF; font-weight: bold; "
                "padding: 4px 10px; border-radius: 3px; font-size: 11px;"
            );
        } else {
            bool connected = m_comms && m_comms->isConnected();
            m_statusBadge->setText(connected ? QString("Live (%1)").arg(m_comms->currentPortName()) : "Live (Ready)");
            m_statusBadge->setStyleSheet(
                QString("background-color: %1; color: #FFFFFF; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px;")
                .arg(connected ? "#0E639C" : "#2E7D32")
            );
        }
    }

    if (m_statsLabel) {
        QString pollState = m_isOffline ? "Offline" : (m_isPaused ? "Paused" : QString("%1 ms").arg(pollingIntervalMs()));
        m_statsLabel->setText(QString("Events: %1 captured | State: %2 | Polling: %3")
                              .arg(m_events.size()).arg(m_isArmed ? "Armed" : "Triggered / Idle").arg(pollState));
    }
}

bool EventViewerDialog::exportSession(const QString& filePath)
{
    QJsonObject root;
    root["format"] = "LogicElements_EVR_Session";
    root["version"] = 1;
    root["export_time"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    root["total_events"] = m_events.size();

    if (m_projectModel) {
        root["project_name"] = m_projectModel->projectName();
        root["target_device"] = m_projectModel->targetDevice();
    }

    // 1. All Events and All Signal Samples (seen and unseen)
    QJsonArray evArray;
    for (const auto& ev : m_events) {
        evArray.append(ev.toJson());
    }
    root["events"] = evArray;

    // 2. Open Tabs and Modular Graph States
    QJsonArray tabsArr;
    for (int i = 0; i < m_eventTabs->count(); ++i) {
        auto* tab = qobject_cast<EventTabWidget*>(m_eventTabs->widget(i));
        if (tab) {
            tabsArr.append(tab->saveState());
        }
    }
    root["open_tabs"] = tabsArr;
    root["active_tab_index"] = m_eventTabs->currentIndex();

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    emit sessionExported(filePath);
    return true;
}

bool EventViewerDialog::importSession(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();
    if (root.value("format").toString() != "LogicElements_EVR_Session") {
        return false;
    }

    clearEvents();

    // 1. Load All Recorded Events
    QJsonArray evArray = root.value("events").toArray();
    for (const auto& val : evArray) {
        if (val.isObject()) {
            m_events.append(RecordedEventData::fromJson(val.toObject()));
        }
    }

    updateEventsListUI();

    // 2. Re-create Open Tabs and Modular Graphs
    QJsonArray tabsArr = root.value("open_tabs").toArray();
    for (const auto& val : tabsArr) {
        if (val.isObject()) {
            QJsonObject tabObj = val.toObject();
            QString evId = tabObj.value("event_id").toString();

            // Find event data
            for (const auto& ev : m_events) {
                if (ev.id == evId) {
                    auto* tab = new EventTabWidget(ev, m_eventTabs);
                    tab->restoreState(tabObj);
                    m_eventTabs->addTab(tab, ev.title);
                    break;
                }
            }
        }
    }

    int activeIdx = root.value("active_tab_index").toInt(0);
    if (activeIdx >= 0 && activeIdx < m_eventTabs->count()) {
        m_eventTabs->setCurrentIndex(activeIdx);
    }

    // Set first event in list if available
    if (!m_events.isEmpty()) {
        m_eventsList->setCurrentRow(0);
        onEventSelected();
    }

    setOffline(true, QFileInfo(filePath).fileName());
    emit sessionImported(filePath);
    return true;
}

void EventViewerDialog::onExportClicked()
{
    QString fileName = QFileDialog::getSaveFileName(
        this, "Export Event Session", "event_session.leevr", "Event Session Files (*.leevr *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (exportSession(fileName)) {
        QMessageBox::information(this, "Session Exported", QString("Successfully exported event session to:\n%1").arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Failed", QString("Failed to export event session to %1").arg(fileName));
    }
}

void EventViewerDialog::onImportClicked()
{
    QString fileName = QFileDialog::getOpenFileName(
        this, "Import Event Session", "", "Event Session Files (*.leevr *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (importSession(fileName)) {
        QMessageBox::information(this, "Session Imported", QString("Successfully imported offline event session from:\n%1").arg(fileName));
    } else {
        QMessageBox::critical(this, "Import Failed", QString("Failed to load event session from %1").arg(fileName));
    }
}

void EventViewerDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
}

} // namespace LogicElements
