#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollArea>
#include <QtCore/QString>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QJsonObject>
#include "WaveformPlotWidget.h"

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
    QList<EventSignalData> signalList; // empty for a trigger that an older version of the IDE saw while polling
    bool simulated = false;            // the values were made up by Simulate Trigger
    bool unnamed = false;              // no project matched the board, so signals are called by their registers

    bool hasWaveform() const { return !signalList.isEmpty(); }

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

} // namespace LogicElements
