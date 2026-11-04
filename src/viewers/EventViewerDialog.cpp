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

// RecordedEventData and EventTabWidget implementations are in EventTabWidget.cpp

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

void EventViewerDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
}

// Note: triggerSimulatedEvent(), exportSession(), importSession(),
// onExportClicked(), and onImportClicked() are implemented in EventViewerDialog_Session.cpp.

} // namespace LogicElements
