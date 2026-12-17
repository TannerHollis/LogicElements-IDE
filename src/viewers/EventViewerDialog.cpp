#include "stdafx.h"
#include "EventViewerDialog.h"
#include "../comms/BoardComms.h"
#include "../models/ProjectModel.h"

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

void EventViewerDialog::setProjectModel(ProjectModel* model)
{
    m_projectModel = model;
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
    rateLabel->setProperty("role", "heading");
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
    m_pollNowBtn->setToolTip("Ask the board for new records now");
    connect(m_pollNowBtn, &QPushButton::clicked, this, &EventViewerDialog::pollDevice);
    topBar->addWidget(m_pollNowBtn);

    m_armBtn = new QPushButton("Arm Again", this);
    m_armBtn->setToolTip("Let the board drop the records that were read, and wait for the next trigger");
    connect(m_armBtn, &QPushButton::clicked, this, &EventViewerDialog::onArmClicked);
    topBar->addWidget(m_armBtn);

    m_autoArmCheck = new QCheckBox("Arm automatically", this);
    m_autoArmCheck->setToolTip("Arm again as soon as a record was read");
    connect(m_autoArmCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_comms) return;
        m_comms->eventRecords()->setAutoArm(on);
        if (on) onArmClicked();
    });
    topBar->addWidget(m_autoArmCheck);

    m_simEventBtn = new QPushButton("Simulate Trigger", this);
    m_simEventBtn->setToolTip("Add a record with made-up values, to try out the graphs");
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
    eventsHeader->setProperty("role", "heading");
    sidebarLayout->addWidget(eventsHeader);

    m_eventsList = new QListWidget(sidebarWidget);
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
    signalsHeader->setProperty("role", "heading");
    sidebarLayout->addWidget(signalsHeader);

    auto* dragHint = new QLabel("Drag signals onto any graph plot to display waveform", sidebarWidget);
    dragHint->setWordWrap(true);
    dragHint->setProperty("role", "muted");
    sidebarLayout->addWidget(dragHint);

    m_signalsList = new QListWidget(sidebarWidget);
    m_signalsList->setDragEnabled(true);
    m_signalsList->setDragDropMode(QAbstractItemView::DragOnly);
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
    connect(m_eventTabs, &QTabWidget::tabCloseRequested, this, &EventViewerDialog::closeEventTab);
    splitter->addWidget(m_eventTabs);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    mainLayout->addWidget(splitter, 1);

    // Bottom Stats Bar
    auto* bottomBar = new QHBoxLayout();
    m_statsLabel = new QLabel(this);
    m_statsLabel->setProperty("role", "muted");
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
    if (m_comms) m_comms->eventRecords()->forget();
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
        const QString content = !ev.hasWaveform() ? QString("no waveform")
            : QString(ev.simulated ? "simulated, %1 samples" : "%1 samples").arg(ev.preTriggerSamples + ev.postTriggerSamples);
        item->setText(QString("%1\n%2 (%3)").arg(ev.title, ev.timestamp.toString("HH:mm:ss.zzz"), content));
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
        QString disp = (sig.alias.isEmpty() || sig.alias == sig.address) ? QString("%1 %2").arg(typeBadge, sig.address) : QString("%1 %2 (%3)").arg(typeBadge, sig.alias, sig.address);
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
            const QString port = connected ? m_comms->currentPortName() : QString();
            m_statusBadge->setText(!connected ? QString("Not connected") : port.isEmpty() ? QString("Live") : QString("Live (%1)").arg(port));
            m_statusBadge->setStyleSheet(
                QString("background-color: %1; color: #FFFFFF; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px;")
                .arg(connected ? "#2E7D32" : "#6C757D")
            );
        }
    }

    if (m_statsLabel) {
        QString pollState = m_isOffline ? "Offline" : (m_isPaused ? "Paused" : QString("%1 ms").arg(pollingIntervalMs()));
        m_statsLabel->setText(QString("Events: %1 | %2 | Polling: %3").arg(m_events.size()).arg(m_isOffline ? tr("Saved session") : boardState(), pollState));
    }
    if (m_armBtn) {
        m_armBtn->setEnabled(!m_isOffline && m_comms && m_comms->isConnected() && m_comms->eventRecords()->canArm());
    }
}

void EventViewerDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
}

// Note: everything that talks to the board is implemented in EventViewerDialog_Board.cpp.
// triggerSimulatedEvent(), exportSession(), importSession(),
// onExportClicked(), and onImportClicked() are implemented in EventViewerDialog_Session.cpp.

} // namespace LogicElements
