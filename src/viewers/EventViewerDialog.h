#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollArea>
#include <QtCore/QTimer>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QJsonObject>
#include "WaveformPlotWidget.h"

class BoardComms;
class ProjectModel;

namespace LogicElements {

struct RecordedEventData {
    QString id;
    QString title;
    QDateTime timestamp;
    qint64 triggerTimeUs = 0;
    QString triggerAddress;
    QString triggerAlias;
    QString triggerEdge; // "rising", "falling", "both"
    int levelId = 1;
    int sampleRateHz = 1000;
    int preTriggerSamples = 8;
    int postTriggerSamples = 24;
    QList<EventSignalData> signalList;

    QJsonObject toJson() const;
    static RecordedEventData fromJson(const QJsonObject& obj);
};

// Represents the contents of an open event tab
class EventTabWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EventTabWidget(const RecordedEventData& eventData, QWidget* parent = nullptr);
    ~EventTabWidget() override = default;

    const RecordedEventData& eventData() const { return m_eventData; }
    QString eventId() const { return m_eventData.id; }

    WaveformPlotWidget* addGraphPlot(const QString& title = QString());
    void removeGraphPlot(WaveformPlotWidget* plot);
    QList<WaveformPlotWidget*> graphPlots() const { return m_plots; }
    WaveformPlotWidget* activePlot() const;

    // Exact state saving/restoring
    QJsonObject saveState() const;
    void restoreState(const QJsonObject& obj);

signals:
    void graphPlotsChanged();

private slots:
    void onAddPlotClicked();

private:
    void setupUi();

    RecordedEventData m_eventData;
    QWidget* m_plotsContainer = nullptr;
    QVBoxLayout* m_plotsLayout = nullptr;
    QList<WaveformPlotWidget*> m_plots;
    int m_nextPlotIndex = 1;
};

class EventViewerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit EventViewerDialog(QWidget* parent = nullptr, BoardComms* comms = nullptr, ProjectModel* model = nullptr);
    ~EventViewerDialog() override;

    void addEvent(const RecordedEventData& eventData);
    void clearEvents();
    int eventCount() const { return m_events.size(); }
    const QList<RecordedEventData>& events() const { return m_events; }

    bool isPaused() const { return m_isPaused; }
    void setPaused(bool paused);

    int pollingIntervalMs() const;
    void setPollingIntervalMs(int ms);

    bool isOffline() const { return m_isOffline; }
    void setOffline(bool offline, const QString& sessionName = QString());

    bool exportSession(const QString& filePath);
    bool importSession(const QString& filePath);

    void setProjectModel(ProjectModel* model) { m_projectModel = model; }
    void setBoardComms(BoardComms* comms);

    // Helpers for open tabs
    void openEventInTab(const QString& eventId);
    void closeEventTab(int tabIndex);
    QTabWidget* eventTabWidget() const { return m_eventTabs; }
    QListWidget* eventsListWidget() const { return m_eventsList; }
    QListWidget* signalsListWidget() const { return m_signalsList; }
    QComboBox* rateCombo() const { return m_rateCombo; }
    QPushButton* pauseButton() const { return m_pauseBtn; }

    // Creates a simulated event capture based on current project model
    void triggerSimulatedEvent();

signals:
    void sessionExported(const QString& filePath);
    void sessionImported(const QString& filePath);

public slots:
    void pollDevice();
    void onExportClicked();
    void onImportClicked();
    void onTogglePauseClicked();
    void onRateChanged(int index);
    void onEventSelected();
    void onAddSelectedSignalToActivePlot();
    void onLiveProcessImageReceived(const QByteArray& din, const QByteArray& dout = QByteArray(), const QByteArray& boolRegs = QByteArray());

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void updateStatusBar();
    void updateEventsListUI();
    void updateSignalsListUI(const RecordedEventData& ev);
    EventTabWidget* tabWidgetForEventId(const QString& eventId) const;

    BoardComms* m_comms = nullptr;
    ProjectModel* m_projectModel = nullptr;

    QTimer* m_pollTimer = nullptr;
    bool m_isPaused = false;
    bool m_isOffline = false;
    QString m_sessionName;

    QList<RecordedEventData> m_events;
    int m_eventCounter = 1;

    // Previous telemetry state for trigger detection
    QByteArray m_prevImage;
    QByteArray m_prevDin;
    QByteArray m_prevDout;
    QByteArray m_prevBoolRegs;
    bool m_isArmed = true;

    // UI Widgets
    QLabel* m_statusBadge = nullptr;
    QComboBox* m_rateCombo = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QPushButton* m_pollNowBtn = nullptr;
    QPushButton* m_armBtn = nullptr;
    QPushButton* m_simEventBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_goLiveBtn = nullptr;
    QLabel* m_statsLabel = nullptr;

    QListWidget* m_eventsList = nullptr;
    QListWidget* m_signalsList = nullptr;
    QPushButton* m_addSignalBtn = nullptr;
    QTabWidget* m_eventTabs = nullptr;
};

} // namespace LogicElements
