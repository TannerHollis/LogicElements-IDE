#include "stdafx.h"
#include "SerViewerDialog.h"
#include "../comms/BoardComms.h"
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

class NumericTableWidgetItem : public QTableWidgetItem
{
public:
    NumericTableWidgetItem(const QString& text, qint64 numVal)
        : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, numVal);
    }

    NumericTableWidgetItem(const QString& text, double doubleVal)
        : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, doubleVal);
    }

    bool operator<(const QTableWidgetItem& other) const override
    {
        QVariant v1 = data(Qt::UserRole);
        QVariant v2 = other.data(Qt::UserRole);
        if (v1.isValid() && v2.isValid()) {
            if (v1.typeId() == QMetaType::Double || v2.typeId() == QMetaType::Double) {
                return v1.toDouble() < v2.toDouble();
            }
            return v1.toLongLong() < v2.toLongLong();
        }
        return text() < other.text();
    }
};

QJsonObject SerEventItem::toJson() const
{
    QJsonObject obj;
    obj["sequence_id"] = static_cast<qint64>(sequenceId);
    obj["timestamp_us"] = timestampUs;
    obj["datetime"] = dateTime.isValid() ? dateTime.toString(Qt::ISODateWithMs) : "";
    obj["address"] = address;
    obj["alias"] = alias;
    obj["direction"] = direction;
    obj["value"] = value;
    obj["delta_ms"] = deltaMs;
    return obj;
}

SerEventItem SerEventItem::fromJson(const QJsonObject& obj)
{
    SerEventItem item;
    item.sequenceId = static_cast<quint32>(obj.value("sequence_id").toInt(0));
    item.timestampUs = obj.value("timestamp_us").toVariant().toLongLong();
    QString dtStr = obj.value("datetime").toString();
    if (!dtStr.isEmpty()) {
        item.dateTime = QDateTime::fromString(dtStr, Qt::ISODateWithMs);
    }
    item.address = obj.value("address").toString();
    item.alias = obj.value("alias").toString();
    item.direction = obj.value("direction").toString("Rising");
    item.value = obj.value("value").toInt(0);
    item.deltaMs = obj.value("delta_ms").toDouble(0.0);
    return item;
}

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

void SerViewerDialog::setBoardComms(BoardComms* comms)
{
    if (m_comms) {
        disconnect(m_comms, &BoardComms::processImageUpdated, this, &SerViewerDialog::onLiveProcessImageReceived);
    }
    m_comms = comms;
    if (m_comms) {
        connect(m_comms, &BoardComms::processImageUpdated, this, &SerViewerDialog::onLiveProcessImageReceived);
    }
    updateStatusBar();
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
    rateLabel->setStyleSheet("color: #CCCCCC; font-weight: bold;");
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
    m_pauseBtn->setToolTip("Pause or resume periodic SER polling");
    connect(m_pauseBtn, &QPushButton::clicked, this, &SerViewerDialog::onTogglePauseClicked);
    topBar->addWidget(m_pauseBtn);

    m_pollNowBtn = new QPushButton("Poll Now", this);
    m_pollNowBtn->setToolTip("Trigger a single manual poll query");
    connect(m_pollNowBtn, &QPushButton::clicked, this, &SerViewerDialog::pollDevice);
    topBar->addWidget(m_pollNowBtn);

    m_clearBtn = new QPushButton("Clear Events", this);
    m_clearBtn->setToolTip("Clear the captured events list");
    connect(m_clearBtn, &QPushButton::clicked, this, &SerViewerDialog::onClearClicked);
    topBar->addWidget(m_clearBtn);

    topBar->addStretch();

    m_goLiveBtn = new QPushButton("Resume Live", this);
    m_goLiveBtn->setToolTip("Switch back to live device monitoring from offline mode");
    m_goLiveBtn->setVisible(false);
    connect(m_goLiveBtn, &QPushButton::clicked, this, [this]() {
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
    searchLabel->setStyleSheet("color: #CCCCCC;");
    filterBar->addWidget(searchLabel);

    m_searchFilter = new QLineEdit(this);
    m_searchFilter->setPlaceholderText("Search by Alias, Address, or Tag...");
    m_searchFilter->setClearButtonEnabled(true);
    connect(m_searchFilter, &QLineEdit::textChanged, this, &SerViewerDialog::applyFilters);
    filterBar->addWidget(m_searchFilter, 2);

    auto* dirLabel = new QLabel("Direction:", this);
    dirLabel->setStyleSheet("color: #CCCCCC;");
    filterBar->addWidget(dirLabel);

    m_directionFilter = new QComboBox(this);
    m_directionFilter->addItem("All Directions");
    m_directionFilter->addItem("Rising Only (0 -> 1)");
    m_directionFilter->addItem("Falling Only (1 -> 0)");
    connect(m_directionFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SerViewerDialog::applyFilters);
    filterBar->addWidget(m_directionFilter, 1);

    auto* typeLabel = new QLabel("Type:", this);
    typeLabel->setStyleSheet("color: #CCCCCC;");
    filterBar->addWidget(typeLabel);

    m_typeFilter = new QComboBox(this);
    m_typeFilter->addItem("All Types");
    m_typeFilter->addItem("Inputs (%I)");
    m_typeFilter->addItem("Outputs (%Q)");
    m_typeFilter->addItem("Internal Coils (%M)");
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
    m_table->horizontalHeader()->resizeSection(1, 190); // Timestamp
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
    m_table->setStyleSheet(
        "QTableWidget { background-color: #1E1E1E; color: #E0E0E0; gridline-color: #2D2D30; "
        "alternate-background-color: #252526; selection-background-color: #094771; }"
        "QHeaderView::section { background-color: #2D2D30; color: #FFFFFF; padding: 5px; "
        "border: 1px solid #3E3E42; font-weight: bold; }"
    );
    mainLayout->addWidget(m_table, 1);

    // 4. Status Bar & Stats
    auto* bottomBar = new QHBoxLayout();
    m_statsLabel = new QLabel("Events: 0 recorded (0 displayed) | Polling: Active", this);
    m_statsLabel->setStyleSheet("color: #9E9E9E; font-size: 11px;");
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

void SerViewerDialog::pollDevice()
{
    if (m_isOffline) return;

    if (m_comms && m_comms->isConnected()) {
        m_comms->requestProcessImage();
    }
}

void SerViewerDialog::onLiveProcessImageReceived(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_isOffline || (din.isEmpty() && dout.isEmpty() && boolRegs.isEmpty())) return;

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

        if (!m_prevDin.isEmpty()) processTransitions(m_prevDin, splitDin, dinCount, "%I");
        if (!m_prevDout.isEmpty()) processTransitions(m_prevDout, splitDout, doutCount, "%Q");
        if (!m_prevBoolRegs.isEmpty()) processTransitions(m_prevBoolRegs, splitBool, boolCount, "%M");

        m_prevDin = splitDin;
        m_prevDout = splitDout;
        m_prevBoolRegs = splitBool;
        m_prevImage = din;
        return;
    }

    if (!m_prevDin.isEmpty()) processTransitions(m_prevDin, din, dinCount, "%I");
    if (!m_prevDout.isEmpty()) processTransitions(m_prevDout, dout, doutCount, "%Q");
    if (!m_prevBoolRegs.isEmpty()) processTransitions(m_prevBoolRegs, boolRegs, boolCount, "%M");

    m_prevDin = din;
    m_prevDout = dout;
    m_prevBoolRegs = boolRegs;
}

QString SerViewerDialog::resolveAlias(const QString& address) const
{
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

void SerViewerDialog::populateTableRow(int row, const SerEventItem& item)
{
    // 0. Seq #
    auto* seqItem = new NumericTableWidgetItem(QString::number(item.sequenceId), static_cast<qint64>(item.sequenceId));
    seqItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 0, seqItem);

    // 1. Timestamp
    QString timeText = item.dateTime.isValid() ? item.dateTime.toString("HH:mm:ss.zzz") : QString("+%1 us").arg(item.timestampUs);
    auto* timeItem = new NumericTableWidgetItem(timeText, item.timestampUs);
    timeItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->setItem(row, 1, timeItem);

    // 2. Alias
    QString aliasText = item.alias.isEmpty() ? item.address : item.alias;
    auto* aliasItem = new QTableWidgetItem(aliasText);
    aliasItem->setFont(QFont("Segoe UI", 9, QFont::Bold));
    m_table->setItem(row, 2, aliasItem);

    // 3. Address
    auto* addrItem = new QTableWidgetItem(item.address);
    addrItem->setTextAlignment(Qt::AlignCenter);
    addrItem->setForeground(QColor("#00E5FF"));
    m_table->setItem(row, 3, addrItem);

    // 4. Direction
    auto* dirItem = new QTableWidgetItem(item.direction == "Rising" ? "Rising (0 -> 1)" : "Falling (1 -> 0)");
    dirItem->setTextAlignment(Qt::AlignCenter);
    if (item.direction == "Rising") {
        dirItem->setForeground(QColor("#00E676")); // Accent green
    } else {
        dirItem->setForeground(QColor("#FF5252")); // Accent coral/red
    }
    m_table->setItem(row, 4, dirItem);

    // 5. Value
    auto* valItem = new NumericTableWidgetItem(QString::number(item.value), static_cast<qint64>(item.value));
    valItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 5, valItem);

    // 6. Delta (ms)
    QString deltaText = QString("%1 ms").arg(QString::number(item.deltaMs, 'f', 2));
    auto* deltaItem = new NumericTableWidgetItem(deltaText, item.deltaMs);
    deltaItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_table->setItem(row, 6, deltaItem);
}

void SerViewerDialog::clearEvents()
{
    m_events.clear();
    m_table->setRowCount(0);
    m_lastTimestampUs = 0;
    m_prevDin.clear();
    m_prevDout.clear();
    m_prevBoolRegs.clear();
    m_prevImage.clear();
    updateStatusBar();
}

void SerViewerDialog::onClearClicked()
{
    clearEvents();
}

void SerViewerDialog::applyFilters()
{
    QString query = m_searchFilter ? m_searchFilter->text().trimmed().toLower() : "";
    int dirIndex = m_directionFilter ? m_directionFilter->currentIndex() : 0;
    int typeIndex = m_typeFilter ? m_typeFilter->currentIndex() : 0;

    int visibleCount = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        bool match = true;

        // Search text check
        if (!query.isEmpty()) {
            QString alias = m_table->item(r, 2) ? m_table->item(r, 2)->text().toLower() : "";
            QString addr = m_table->item(r, 3) ? m_table->item(r, 3)->text().toLower() : "";
            if (!alias.contains(query) && !addr.contains(query)) {
                match = false;
            }
        }

        // Direction check (1 = Rising, 2 = Falling)
        if (match && dirIndex > 0) {
            QString dir = m_table->item(r, 4) ? m_table->item(r, 4)->text() : "";
            if (dirIndex == 1 && !dir.contains("Rising")) match = false;
            if (dirIndex == 2 && !dir.contains("Falling")) match = false;
        }

        // Type check (1 = Inputs %I, 2 = Outputs %Q, 3 = Internal %M)
        if (match && typeIndex > 0) {
            QString addr = m_table->item(r, 3) ? m_table->item(r, 3)->text() : "";
            if (typeIndex == 1 && !addr.startsWith("%I")) match = false;
            if (typeIndex == 2 && !addr.startsWith("%Q")) match = false;
            if (typeIndex == 3 && !addr.startsWith("%M")) match = false;
        }

        m_table->setRowHidden(r, !match);
        if (match) visibleCount++;
    }

    if (m_statsLabel) {
        QString pollState = m_isOffline ? "Offline" : (m_isPaused ? "Paused" : QString("%1 ms").arg(pollingIntervalMs()));
        m_statsLabel->setText(QString("Events: %1 recorded (%2 displayed) | Polling: %3")
                              .arg(m_events.size()).arg(visibleCount).arg(pollState));
    }
}

void SerViewerDialog::updateStatusBar()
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
            m_statusBadge->setText(connected ? QString("Live (%1)").arg(m_comms->currentPortName()) : "Live (Disconnected)");
            m_statusBadge->setStyleSheet(
                QString("background-color: %1; color: #FFFFFF; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px;")
                .arg(connected ? "#0E639C" : "#E65100")
            );
        }
    }

    applyFilters();
}

bool SerViewerDialog::exportSession(const QString& filePath)
{
    QJsonObject root;
    root["format"] = "LogicElements_SER_Session";
    root["version"] = 1;
    root["export_time"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    root["total_events"] = m_events.size();

    if (m_projectModel) {
        root["project_name"] = m_projectModel->projectName();
        root["target_device"] = m_projectModel->targetDevice();
    }

    QJsonArray evArray;
    for (const auto& ev : m_events) {
        evArray.append(ev.toJson());
    }
    root["events"] = evArray;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    emit sessionExported(filePath);
    return true;
}

bool SerViewerDialog::importSession(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();
    if (root.value("format").toString() != "LogicElements_SER_Session") {
        return false;
    }

    clearEvents();

    QJsonArray evArray = root.value("events").toArray();
    QList<SerEventItem> loaded;
    for (const auto& val : evArray) {
        if (val.isObject()) {
            loaded.append(SerEventItem::fromJson(val.toObject()));
        }
    }

    addEvents(loaded);
    setOffline(true, QFileInfo(filePath).fileName());
    emit sessionImported(filePath);
    return true;
}

void SerViewerDialog::onExportClicked()
{
    QString fileName = QFileDialog::getSaveFileName(
        this, "Export SER Session", "ser_session.leser", "SER Session Files (*.leser *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (exportSession(fileName)) {
        QMessageBox::information(this, "Session Exported", QString("Successfully exported %1 SER events to:\n%2").arg(m_events.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Failed", QString("Failed to export SER session to %1").arg(fileName));
    }
}

void SerViewerDialog::onImportClicked()
{
    QString fileName = QFileDialog::getOpenFileName(
        this, "Import SER Session", "", "SER Session Files (*.leser *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (importSession(fileName)) {
        QMessageBox::information(this, "Session Imported", QString("Successfully imported %1 offline SER events from:\n%2").arg(m_events.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Import Failed", QString("Failed to load SER session from %1").arg(fileName));
    }
}

void SerViewerDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
}

} // namespace LogicElements
