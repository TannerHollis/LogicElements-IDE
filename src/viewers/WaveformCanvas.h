#pragma once

#include <QtWidgets/QWidget>
#include <QtGui/QColor>
#include <QtCore/QMap>
#include <QtCore/QVector>
#include <QtCore/QStringList>
#include <QtCore/QPoint>
#include "WaveformPlotWidget.h"

namespace LogicElements {

class WaveformCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit WaveformCanvas(QWidget* parent = nullptr);

    void setSignals(const QMap<QString, EventSignalData>& signalMap,
                    const QStringList& activeAddresses,
                    const QMap<QString, QColor>& colors,
                    const QMap<QString, bool>& visibility,
                    qint64 triggerTimeUs);

    void setHoverCursorUs(qint64 timeUs);

    qint64 triggerTimeUs() const { return m_triggerTimeUs; }
    qint64 hoverTimeUs() const { return m_hoverTimeUs; }
    bool hasHover() const { return m_hasHover; }
    const QStringList& activeAddresses() const { return m_activeAddresses; }
    const QMap<QString, EventSignalData>& signalMap() const { return m_signals; }
    const QMap<QString, QColor>& colors() const { return m_colors; }
    const QMap<QString, bool>& visibility() const { return m_visibility; }

signals:
    void signalDropped(const QString& signalAddress);
    void hoverTimeChanged(qint64 timeUs);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    QMap<QString, EventSignalData> m_signals;
    QStringList m_activeAddresses;
    QMap<QString, QColor> m_colors;
    QMap<QString, bool> m_visibility;
    qint64 m_triggerTimeUs = 0;
    qint64 m_hoverTimeUs = -1;
    bool m_hasHover = false;
    QPoint m_mousePos;
};

} // namespace LogicElements
