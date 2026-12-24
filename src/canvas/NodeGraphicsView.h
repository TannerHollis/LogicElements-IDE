#pragma once

#include <QtWidgets/QGraphicsView>
#include <QtGui/QKeyEvent>
#include <QtCore/QList>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QTimer>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QWidget>

class NodeGraphicsScene;

class NodeGraphicsView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit NodeGraphicsView(QWidget* parent = nullptr);
    explicit NodeGraphicsView(NodeGraphicsScene* scene, QWidget* parent = nullptr);
    ~NodeGraphicsView();

    // Zoom controls
    void zoomIn();
    void zoomOut();
    void zoomFit();
    void zoomToSelection();
    void resetZoom();
    
    // Pan controls
    void panTo(const QPointF& position);
    void centerOnContent();
    
    // Grid controls
    void setGridVisible(bool visible);
    bool isGridVisible() const;
    
    void setSnapToGrid(bool snap);
    bool snapToGrid() const;
    
    // View state
    qreal currentZoom() const { return m_currentZoom; }
    QPointF currentPan() const;

    // Hardware acceleration controls
    void setHardwareAcceleration(bool enable, int msaaSamples = -1);
    bool isHardwareAccelerated() const { return m_hardwareAccelerated; }
    int msaaSamples() const { return m_msaaSamples; }

    // Frame rate tracking & detection
    double currentFps() const { return m_currentFps; }
    double lowFpsThreshold() const { return m_lowFpsThreshold; }
    void setLowFpsThreshold(double threshold) { m_lowFpsThreshold = threshold; }
    qint64 lowFpsCooldownMs() const { return m_lowFpsCooldownMs; }
    void setLowFpsCooldownMs(qint64 ms) { m_lowFpsCooldownMs = ms; }
    void recordFrame();
    void recordInteraction();
    void simulateFpsForTest(double fps);

signals:
    void zoomChanged(qreal zoom);
    void panChanged(const QPointF& pan);
    void mousePositionChanged(const QPointF& scenePos);
    void lowFpsDetected(double currentFps);
    void hardwareAccelerationToggled(bool enabled);

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    void setupView();
    void updateZoom(qreal zoom);
    void updatePan(const QPointF& pan);
    void checkLowFpsCondition();
    
    // Zoom properties
    qreal m_currentZoom;
    qreal m_minZoom;
    qreal m_maxZoom;
    qreal m_zoomStep;
    
    // Pan properties
    bool m_panning;
    QPoint m_lastPanPoint;
    QPointF m_panStart;
    
    // Grid properties
    bool m_gridVisible;
    bool m_snapToGrid;
    
    // Performance & Hardware Acceleration
    QTimer* m_updateTimer;
    bool m_hardwareAccelerated;
    int m_msaaSamples;
    qint64 m_lastInteractionTime;
    qint64 m_lastFrameTime;
    qint64 m_lastLowFpsPromptTime;
    QList<qint64> m_recentDeltas;
    double m_currentFps;
    double m_lowFpsThreshold;
    qint64 m_lowFpsCooldownMs;
};
