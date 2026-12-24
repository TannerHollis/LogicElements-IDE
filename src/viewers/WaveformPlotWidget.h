#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QVBoxLayout>
#include <QtGui/QColor>
#include <QtCore/QMap>
#include <QtCore/QVector>
#include <QtCore/QStringList>
#include <QtCore/QJsonObject>

namespace LogicElements {

struct EventSignalData {
    QString name;           // e.g. "%DIN0 (ESTOP)"
    QString address;        // e.g. "%DIN0"
    QString alias;          // e.g. "ESTOP"
    bool isDigital = true;
    QVector<qint64> timestampsUs;
    QVector<double> values; // an integer register doesn't fit a float

    QJsonObject toJson() const;
    static EventSignalData fromJson(const QJsonObject& obj);
};

class WaveformCanvas;

class WaveformPlotWidget : public QWidget
{
    Q_OBJECT

public:
    explicit WaveformPlotWidget(int plotIndex, QWidget* parent = nullptr);
    ~WaveformPlotWidget() override = default;

    int plotIndex() const { return m_plotIndex; }
    void setPlotTitle(const QString& title);
    QString plotTitle() const;

    WaveformCanvas* canvas() const { return m_canvas; }

    void setAvailableSignals(const QList<EventSignalData>& allSignals, qint64 triggerTimeUs);
    void addSignal(const QString& address, const QColor& color = QColor(), bool visible = true);
    void removeSignal(const QString& address);
    bool hasSignal(const QString& address) const;
    void clearPlotSignals();

    QStringList activeSignalAddresses() const { return m_activeAddresses; }
    QColor signalColor(const QString& address) const;
    void setSignalColor(const QString& address, const QColor& color);
    bool isSignalVisible(const QString& address) const;
    void setSignalVisible(const QString& address, bool visible);

    // Serialization for exact screen recreation
    QJsonObject saveState() const;
    void restoreState(const QJsonObject& obj);

signals:
    void removePlotRequested(WaveformPlotWidget* plot);
    void signalAdded(const QString& address);
    void signalRemoved(const QString& address);
    void plotStateChanged();

private slots:
    void onColorPickerClicked(const QString& address);
    void onToggleVisibilityClicked(const QString& address);

private:
    void updateLegend();
    QWidget* createLegendEntry(const QString& address);
    void syncCanvas();
    QColor defaultColorForIndex(int idx) const;

    int m_plotIndex = 1;
    QLabel* m_titleLabel = nullptr;
    QPushButton* m_closeBtn = nullptr;
    QWidget* m_legendContainer = nullptr;
    QHBoxLayout* m_legendLayout = nullptr;
    WaveformCanvas* m_canvas = nullptr;

    QMap<QString, EventSignalData> m_allSignals;
    qint64 m_triggerTimeUs = 0;

    QStringList m_activeAddresses;
    QMap<QString, QColor> m_colors;
    QMap<QString, bool> m_visibility;
};

} // namespace LogicElements
