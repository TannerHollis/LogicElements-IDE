#include "stdafx.h"
#include "SerViewerDialog.h"
#include "../comms/BoardComms.h"
#include "../comms/SerReader.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"

#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

namespace LogicElements {

// Note: SerEventItem serialization, NumericTableWidgetItem, populateTableRow(),
// applyFilters(), exportSession(), importSession(), onExportClicked(), and onImportClicked()
// are implemented in SerViewerDialog_Session.cpp. SerViewerDialog_Board.cpp reads the list of the board.

SerViewerDialog::SerViewerDialog(QWidget* parent, BoardComms* comms, ProjectModel* model)
    : QDialog(parent)
    , m_comms(comms)
    , m_projectModel(model)
{
    setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setWindowTitle("Sequence of Events Recorder (SER) Viewer");
    resize(1050, 620);

    m_sessionStartUs = QDateTime::currentMSecsSinceEpoch() * 1000;

    setupUi();

    m_pollTimer = new QTimer(this);
    connect(m_pollTimer, &QTimer::timeout, this, &SerViewerDialog::pollDevice);
    m_pollTimer->start(500); // Default 500ms polling

    if (m_comms) {
        setBoardComms(m_comms);
    }

    updateStatusBar();
}

SerViewerDialog::~SerViewerDialog()
{
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
}

void SerViewerDialog::setupUi()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    // 1. Top Control Bar (Polling, Pause, Session Export/Import)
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
    connect(m_rateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SerViewerDialog::onRateChanged);
    topBar->addWidget(m_rateCombo);

    m_pauseBtn = new QPushButton("Pause", this);
    m_pauseBtn->setToolTip("Stop or start asking the board. It goes on noting changes meanwhile");
    connect(m_pauseBtn, &QPushButton::clicked, this, &SerViewerDialog::onTogglePauseClicked);
    topBar->addWidget(m_pauseBtn);

    m_pollNowBtn = new QPushButton("Poll Now", this);
    m_pollNowBtn->setToolTip("Ask the board for new changes now");
    connect(m_pollNowBtn, &QPushButton::clicked, this, &SerViewerDialog::pollDevice);
    topBar->addWidget(m_pollNowBtn);

    m_clearBtn = new QPushButton("Clear Events", this);
    m_clearBtn->setToolTip("Empty this window. The board keeps its list");
    connect(m_clearBtn, &QPushButton::clicked, this, &SerViewerDialog::onClearClicked);
    topBar->addWidget(m_clearBtn);

    m_clearBoardBtn = new QPushButton("Clear Board", this);
    m_clearBoardBtn->setToolTip("Remove the changes that were read from the board's list");
    connect(m_clearBoardBtn, &QPushButton::clicked, this, &SerViewerDialog::onClearBoardClicked);
    topBar->addWidget(m_clearBoardBtn);

    topBar->addStretch();

    m_goLiveBtn = new QPushButton("Resume Live", this);
    m_goLiveBtn->setToolTip("Switch back to live device monitoring from offline mode");
    m_goLiveBtn->setVisible(false);
    connect(m_goLiveBtn, &QPushButton::clicked, this, [this]() {
        clearEvents(); // the saved session makes room for what the board has
        if (m_comms) m_comms->serReader()->forget();
        setOffline(false);
    });
    topBar->addWidget(m_goLiveBtn);

    m_exportBtn = new QPushButton("Export Session...", this);
    m_exportBtn->setToolTip("Save the current SER session to an offline file (*.leser)");
    connect(m_exportBtn, &QPushButton::clicked, this, &SerViewerDialog::onExportClicked);
    topBar->addWidget(m_exportBtn);

    m_importBtn = new QPushButton("Import Session...", this);
    m_importBtn->setToolTip("Load an offline SER session file (*.leser)");
    connect(m_importBtn, &QPushButton::clicked, this, &SerViewerDialog::onImportClicked);
    topBar->addWidget(m_importBtn);

    mainLayout->addLayout(topBar);

    // 2. Filter & Search Bar
    auto* filterBar = new QHBoxLayout();
    filterBar->setSpacing(8);

    auto* searchLabel = new QLabel("Filter:", this);
    filterBar->addWidget(searchLabel);

    m_searchFilter = new QLineEdit(this);
    m_searchFilter->setPlaceholderText("Search by Alias, Address, or Tag...");
    m_searchFilter->setClearButtonEnabled(true);
    connect(m_searchFilter, &QLineEdit::textChanged, this, &SerViewerDialog::applyFilters);
    filterBar->addWidget(m_searchFilter, 2);

    auto* dirLabel = new QLabel("Direction:", this);
    filterBar->addWidget(dirLabel);

    m_directionFilter = new QComboBox(this);
    m_directionFilter->addItem("All Directions");
    m_directionFilter->addItem("Rising Only (0 -> 1)");
    m_directionFilter->addItem("Falling Only (1 -> 0)");
    connect(m_directionFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SerViewerDialog::applyFilters);
    filterBar->addWidget(m_directionFilter, 1);

    auto* typeLabel = new QLabel("Type:", this);
    filterBar->addWidget(typeLabel);

    m_typeFilter = new QComboBox(this);
    m_typeFilter->addItem("All Types");
    m_typeFilter->addItem("Inputs (%DIN)");
    m_typeFilter->addItem("Outputs (%DOUT)");
    m_typeFilter->addItem("Internal Coils (%B)");
    connect(m_typeFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SerViewerDialog::applyFilters);
    filterBar->addWidget(m_typeFilter, 1);

    mainLayout->addLayout(filterBar);

    // 3. Grid-like Display (Table Widget)
    m_table = new QTableWidget(this);
    m_table->setColumnCount(7);
    QStringList headers;
    headers << "Seq #" << "Timestamp" << "Alias / Tag" << "Address" << "Direction" << "Value" << "Delta (ms)";
    m_table->setHorizontalHeaderLabels(headers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->resizeSection(0, 75);  // Seq
    m_table->horizontalHeader()->resizeSection(1, 170); // Timestamp
    m_table->horizontalHeader()->resizeSection(2, 210); // Alias
    m_table->horizontalHeader()->resizeSection(3, 90);  // Address
    m_table->horizontalHeader()->resizeSection(4, 150); // Direction
    m_table->horizontalHeader()->resizeSection(5, 75);  // Value
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    mainLayout->addWidget(m_table, 1);

    // 4. Status Bar & Stats
    auto* bottomBar = new QHBoxLayout();
    m_statsLabel = new QLabel("Events: 0 recorded (0 displayed) | Polling: Active", this);
    m_statsLabel->setProperty("role", "muted");
    bottomBar->addWidget(m_statsLabel);
    bottomBar->addStretch();

    mainLayout->addLayout(bottomBar);
}

int SerViewerDialog::pollingIntervalMs() const
{
    return m_rateCombo ? m_rateCombo->currentData().toInt() : 500;
}

void SerViewerDialog::setPollingIntervalMs(int ms)
{
    if (!m_rateCombo) return;
    for (int i = 0; i < m_rateCombo->count(); ++i) {
        if (m_rateCombo->itemData(i).toInt() == ms) {
            m_rateCombo->setCurrentIndex(i);
            return;
        }
    }
}

void SerViewerDialog::setPaused(bool paused)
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

void SerViewerDialog::setOffline(bool offline, const QString& sessionName)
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

void SerViewerDialog::onRateChanged(int index)
{
    Q_UNUSED(index);
    if (m_pollTimer && !m_isPaused && !m_isOffline) {
        m_pollTimer->start(pollingIntervalMs());
    }
    updateStatusBar();
}

void SerViewerDialog::onTogglePauseClicked()
{
    setPaused(!m_isPaused);
}

void SerViewerDialog::triggerPollNow()
{
    pollDevice();
}

void SerViewerDialog::onLiveProcessImageReceived(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_isOffline || !comparesStates() || (din.isEmpty() && dout.isEmpty() && boolRegs.isEmpty())) return;

    qint64 nowUs = QDateTime::currentMSecsSinceEpoch() * 1000;

    int dinCount = m_projectModel ? m_projectModel->boardProfile().limits().digitalInputs : 16;
    int doutCount = m_projectModel ? m_projectModel->boardProfile().limits().digitalOutputs : 16;
    int boolCount = m_projectModel ? m_projectModel->boardProfile().limits().boolRegs : 128;
    if (dinCount <= 0) dinCount = 16;
    if (doutCount <= 0) doutCount = 16;
    if (boolCount <= 0) boolCount = 128;

    auto processTransitions = [&](const QByteArray& prevBytes, const QByteArray& currBytes,
                                   int bitLimit, const QString& prefix) {
        if (prevBytes.isEmpty()) return;
        int checkBytes = qMin(prevBytes.size(), currBytes.size());
        for (int b = 0; b < checkBytes; ++b) {
            quint8 oldByte = static_cast<quint8>(prevBytes.at(b));
            quint8 newByte = static_cast<quint8>(currBytes.at(b));
            quint8 changed = oldByte ^ newByte;
            if (changed == 0) continue;

            for (int bit = 0; bit < 8; ++bit) {
                int bitIndex = b * 8 + bit;
                if (bitIndex >= bitLimit) break;
                if (changed & (1 << bit)) {
                    bool newVal = (newByte & (1 << bit)) != 0;

                    SerEventItem ev;
                    ev.sequenceId = m_nextSeq++;
                    ev.timestampUs = nowUs;
                    ev.dateTime = QDateTime::currentDateTime();
                    ev.value = newVal ? 1 : 0;
                    ev.direction = newVal ? "Rising" : "Falling";
                    ev.address = QString("%1%2").arg(prefix).arg(bitIndex);
                    ev.alias = resolveAlias(ev.address);
                    if (m_lastTimestampUs > 0) {
                        ev.deltaMs = (ev.timestampUs - m_lastTimestampUs) / 1000.0;
                    } else {
                        ev.deltaMs = 0.0;
                    }
                    m_lastTimestampUs = ev.timestampUs;

                    addEvent(ev);
                }
            }
        }
    };

    // Backward compatibility: if only 1 combined array was passed (e.g. from unit tests)
    if (dout.isEmpty() && boolRegs.isEmpty() && !din.isEmpty()) {
        int dinBytes = (dinCount + 7) / 8;
        int doutBytes = (doutCount + 7) / 8;
        int boolBytes = (boolCount + 7) / 8;

        QByteArray splitDin(dinBytes, 0);
        QByteArray splitDout(doutBytes, 0);
        QByteArray splitBool(boolBytes, 0);

        auto getBit = [&](int bitIdx) -> bool {
            if (bitIdx < 0 || bitIdx >= din.size() * 8) return false;
            return (din.at(bitIdx >> 3) & (1U << (bitIdx & 7))) != 0;
        };
        auto setBit = [](QByteArray& ba, int bitIdx, bool val) {
            if (val) ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] | (1U << (bitIdx & 7)));
            else     ba[bitIdx >> 3] = static_cast<char>(ba[bitIdx >> 3] & ~(1U << (bitIdx & 7)));
        };

        for (int i = 0; i < dinCount; ++i) setBit(splitDin, i, getBit(i));
        for (int i = 0; i < doutCount; ++i) setBit(splitDout, i, getBit(dinCount + i));
        for (int i = 0; i < boolCount; ++i) setBit(splitBool, i, getBit(dinCount + doutCount + i));

        if (!m_prevDin.isEmpty()) processTransitions(m_prevDin, splitDin, dinCount, "%DIN");
        if (!m_prevDout.isEmpty()) processTransitions(m_prevDout, splitDout, doutCount, "%DOUT");
        if (!m_prevBoolRegs.isEmpty()) processTransitions(m_prevBoolRegs, splitBool, boolCount, "%B");

        m_prevDin = splitDin;
        m_prevDout = splitDout;
        m_prevBoolRegs = splitBool;
        return;
    }

    if (!m_prevDin.isEmpty()) processTransitions(m_prevDin, din, dinCount, "%DIN");
    if (!m_prevDout.isEmpty()) processTransitions(m_prevDout, dout, doutCount, "%DOUT");
    if (!m_prevBoolRegs.isEmpty()) processTransitions(m_prevBoolRegs, boolRegs, boolCount, "%B");

    m_prevDin = din;
    m_prevDout = dout;
    m_prevBoolRegs = boolRegs;
}

QString SerViewerDialog::resolveAlias(const QString& address) const
{
    if (address.startsWith("%B")) return address; // the compiler numbers registers itself, so the project can't tell
    if (m_projectModel) {
        if (m_projectModel->pinAliases().contains(address)) {
            return m_projectModel->pinAliases().value(address);
        }
        for (NodeGraph* g : m_projectModel->graphs()) {
            if (!g) continue;
            for (NodeBase* n : g->nodes()) {
                if (!n) continue;
                QString nAddr = n->property("address").toString().trimmed();
                if (nAddr.isEmpty()) {
                    nAddr = m_projectModel->boardProfile().resolvePinAlias(n->title());
                    if (nAddr.isEmpty()) {
                        nAddr = m_projectModel->boardProfile().resolvePinAlias(n->property("alias").toString().trimmed());
                    }
                }
                if (nAddr.compare(address, Qt::CaseInsensitive) == 0) {
                    QString al = n->property("alias").toString().trimmed();
                    if (!al.isEmpty()) return al;
                    if (!n->title().isEmpty() && !n->title().startsWith("%")) return n->title();
                }
            }
        }
        const BoardProfile& prof = m_projectModel->boardProfile();
        PinInfo info = prof.getPinInfo(address);
        if (!info.alias.isEmpty()) {
            return info.alias;
        }
    }
    return address;
}

void SerViewerDialog::addEvent(const SerEventItem& event)
{
    m_events.append(event);
    if (event.sequenceId >= m_nextSeq) {
        m_nextSeq = event.sequenceId + 1;
    }
    m_lastTimestampUs = event.timestampUs;

    bool sortingWasEnabled = m_table->isSortingEnabled();
    m_table->setSortingEnabled(false);

    int row = m_table->rowCount();
    m_table->insertRow(row);
    populateTableRow(row, event);

    m_table->setSortingEnabled(sortingWasEnabled);
    applyFilters();
}

void SerViewerDialog::addEvents(const QList<SerEventItem>& events)
{
    bool sortingWasEnabled = m_table->isSortingEnabled();
    m_table->setSortingEnabled(false);

    for (const auto& ev : events) {
        m_events.append(ev);
        if (ev.sequenceId >= m_nextSeq) {
            m_nextSeq = ev.sequenceId + 1;
        }
        m_lastTimestampUs = ev.timestampUs;
        int row = m_table->rowCount();
        m_table->insertRow(row);
        populateTableRow(row, ev);
    }

    m_table->setSortingEnabled(sortingWasEnabled);
    applyFilters();
}

void SerViewerDialog::clearEvents()
{
    m_events.clear();
    m_table->setRowCount(0);
    m_lastTimestampUs = 0;
    m_lastBoardUs = 0;
    forgetStates();
    updateStatusBar();
}

void SerViewerDialog::forgetStates()
{
    m_prevDin.clear();
    m_prevDout.clear();
    m_prevBoolRegs.clear();
}

void SerViewerDialog::onClearClicked()
{
    clearEvents();
}

void SerViewerDialog::updateStatusBar()
{
    if (m_clearBoardBtn) {
        const SerReader* reader = m_comms ? m_comms->serReader() : nullptr;
        m_clearBoardBtn->setEnabled(!m_isOffline && reader && m_comms->isConnected() &&
                                    reader->board() == SerReader::Board::Ready && reader->status().count > 0);
    }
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
            const QString port = connected ? m_comms->currentPortName() : tr("Disconnected");
            m_statusBadge->setText(port.isEmpty() ? tr("Live") : tr("Live (%1)").arg(port));
            m_statusBadge->setStyleSheet(
                QString("background-color: %1; color: #FFFFFF; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px;")
                .arg(connected ? "#0E639C" : "#E65100")
            );
        }
    }

    applyFilters();
}

void SerViewerDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
}

} // namespace LogicElements
