#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QCheckBox>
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
#include "EventTabWidget.h"
#include "../comms/EventRecordReader.h"
#include "../compiler/RecordedLevel.h"
#include <functional>

class BoardComms;
class ProjectModel;

namespace LogicElements {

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

    void setProjectModel(ProjectModel* model);
    void setBoardComms(BoardComms* comms);

    // Helpers for open tabs
    void openEventInTab(const QString& eventId);
    void closeEventTab(int tabIndex);
    QTabWidget* eventTabWidget() const { return m_eventTabs; }
    QListWidget* eventsListWidget() const { return m_eventsList; }
    QListWidget* signalsListWidget() const { return m_signalsList; }
    QComboBox* rateCombo() const { return m_rateCombo; }
    QPushButton* pauseButton() const { return m_pauseBtn; }

    // Adds a record with made-up values for the channels of the project, marked as simulated
    void triggerSimulatedEvent();

    // Where to look up the names of recorded signals. With true, it may compile the project first.
    void setNameSource(std::function<QList<RecordedLevel>(bool compile)> source) { m_nameSource = std::move(source); }

    // Without names, signals are called by their registers
    static RecordedEventData eventFromRecord(const BoardRecord& record, const RecordedLevel* names);

    QString boardState() const;
    QPushButton* armButton() const { return m_armBtn; }
    QCheckBox* autoArmCheck() const { return m_autoArmCheck; }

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
    void onArmClicked();
    void onRecordRead(const BoardRecord& record);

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

    std::function<QList<RecordedLevel>(bool)> m_nameSource;
    QString m_readError;

    // UI Widgets
    QLabel* m_statusBadge = nullptr;
    QComboBox* m_rateCombo = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QPushButton* m_pollNowBtn = nullptr;
    QPushButton* m_armBtn = nullptr;
    QCheckBox* m_autoArmCheck = nullptr;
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
