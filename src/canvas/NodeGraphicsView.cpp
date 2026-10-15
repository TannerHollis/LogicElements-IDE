#include "stdafx.h"
#include "NodeGraphicsView.h"
#include "NodeGraphicsScene.h"
#include "ConnectionManager.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeBase.h"
#include <QtGui/QWheelEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtCore/QDebug>
#include <QtCore/QDateTime>
#include <QtWidgets/QScrollBar>
#include <QtOpenGLWidgets/QOpenGLWidget>
#include <QtGui/QSurfaceFormat>

NodeGraphicsView::NodeGraphicsView(QWidget* parent)
    : QGraphicsView(parent)
    , m_currentZoom(1.0)
    , m_minZoom(0.1)
    , m_maxZoom(5.0)
    , m_zoomStep(0.1)
    , m_panning(false)
    , m_gridVisible(true)
    , m_snapToGrid(true)
    , m_updateTimer(nullptr)
    , m_hardwareAccelerated(false)
    , m_msaaSamples(4)
    , m_lastInteractionTime(0)
    , m_lastFrameTime(0)
    , m_lastLowFpsPromptTime(0)
    , m_currentFps(60.0)
    , m_lowFpsThreshold(30.0)
    , m_lowFpsCooldownMs(120000)
{
    setupView();
}

NodeGraphicsView::NodeGraphicsView(NodeGraphicsScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent)
    , m_currentZoom(1.0)
    , m_minZoom(0.1)
    , m_maxZoom(5.0)
    , m_zoomStep(0.1)
    , m_panning(false)
    , m_gridVisible(true)
    , m_snapToGrid(true)
    , m_updateTimer(nullptr)
    , m_hardwareAccelerated(false)
    , m_msaaSamples(4)
    , m_lastInteractionTime(0)
    , m_lastFrameTime(0)
    , m_lastLowFpsPromptTime(0)
    , m_currentFps(60.0)
    , m_lowFpsThreshold(30.0)
    , m_lowFpsCooldownMs(120000)
{
    setupView();
}

NodeGraphicsView::~NodeGraphicsView()
{
    if (m_updateTimer) {
        delete m_updateTimer;
    }
}

void NodeGraphicsView::setupView()
{
    // Configure hardware acceleration based on persistent application settings
    bool hwEnabled = AppSettings::hardwareAccelerationEnabled();
    int msaa = AppSettings::msaaSamples();
    setHardwareAcceleration(hwEnabled, msaa);
    // Set view properties for better rendering
    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    
    // Configure viewport update mode to redraw viewport cleanly without tearing or clipping artifacts
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    
    setDragMode(QGraphicsView::NoDrag);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    
    // Enable mouse tracking for coordinate display
    setMouseTracking(true);
    
    // Set background
    setBackgroundBrush(QColor(40, 40, 40));
    
    // Setup update timer for smooth operations
    m_updateTimer = new QTimer(this);
    m_updateTimer->setSingleShot(true);
    m_updateTimer->setInterval(16); // ~60 FPS
    
    // Connect scene signals if available
    NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(this->scene());
    if (scene) {
        connect(scene, &NodeGraphicsScene::nodeSelected, this, [this](NodeBase* node) {
            // TODO: Handle node selection
        });
    }
}

void NodeGraphicsView::zoomIn()
{
    updateZoom(m_currentZoom + m_zoomStep);
}

void NodeGraphicsView::zoomOut()
{
    updateZoom(m_currentZoom - m_zoomStep);
}

void NodeGraphicsView::zoomFit()
{
    if (!scene()) return;
    
    QRectF sceneRect = scene()->itemsBoundingRect();
    if (sceneRect.isEmpty()) {
        sceneRect = QRectF(-200, -150, 400, 300);
    } else {
        sceneRect = sceneRect.adjusted(-60, -60, 60, 60);
    }
    
    fitInView(sceneRect, Qt::KeepAspectRatio);
    if (transform().m11() > 1.2) {
        resetTransform();
        scale(1.0, 1.0);
        centerOn(sceneRect.center());
    }
    m_currentZoom = transform().m11();
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::zoomToSelection()
{
    if (!scene()) return;
    
    QList<QGraphicsItem*> selectedItems = scene()->selectedItems();
    if (selectedItems.isEmpty()) {
        zoomFit();
        return;
    }
    
    QRectF selectionRect;
    for (QGraphicsItem* item : selectedItems) {
        selectionRect = selectionRect.united(item->boundingRect());
    }
    
    fitInView(selectionRect, Qt::KeepAspectRatio);
    m_currentZoom = transform().m11();
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::resetZoom()
{
    updateZoom(1.0);
}

void NodeGraphicsView::panTo(const QPointF& position)
{
    centerOn(position);
    emit panChanged(mapToScene(viewport()->rect().center()));
}

void NodeGraphicsView::centerOnContent()
{
    if (!scene()) return;
    
    QRectF sceneRect = scene()->itemsBoundingRect();
    if (!sceneRect.isEmpty()) {
        centerOn(sceneRect.center());
    }
}

void NodeGraphicsView::setGridVisible(bool visible)
{
    m_gridVisible = visible;
    NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(this->scene());
    if (scene) {
        scene->setGridVisible(visible);
    }
}

bool NodeGraphicsView::isGridVisible() const
{
    return m_gridVisible;
}

void NodeGraphicsView::setSnapToGrid(bool snap)
{
    m_snapToGrid = snap;
    NodeGraphicsScene* scene = qobject_cast<NodeGraphicsScene*>(this->scene());
    if (scene) {
        scene->setSnapToGrid(snap);
    }
}

bool NodeGraphicsView::snapToGrid() const
{
    return m_snapToGrid;
}

QPointF NodeGraphicsView::currentPan() const
{
    return mapToScene(viewport()->rect().center());
}

void NodeGraphicsView::updateZoom(qreal zoom)
{
    zoom = qBound(m_minZoom, zoom, m_maxZoom);
    
    if (qAbs(zoom - m_currentZoom) < 0.001) {
        return;
    }
    
    m_currentZoom = zoom;
    setTransform(QTransform::fromScale(zoom, zoom));
    emit zoomChanged(m_currentZoom);
}

void NodeGraphicsView::updatePan(const QPointF& pan)
{
    emit panChanged(pan);
}

void NodeGraphicsView::wheelEvent(QWheelEvent* event)
{
    recordInteraction();
    // Default behavior: zoom with mouse wheel
    const qreal scaleFactor = 1.15;
    qreal newZoom = m_currentZoom;
    
    if (event->angleDelta().y() > 0) {
        newZoom *= scaleFactor;
    } else {
        newZoom /= scaleFactor;
    }
    
    updateZoom(newZoom);
    event->accept();
}

void NodeGraphicsView::mousePressEvent(QMouseEvent* event)
{
    recordInteraction();
    if (event->button() == Qt::MiddleButton || 
        (event->button() == Qt::LeftButton && event->modifiers() & Qt::Key_Space)) {
        // Start panning
        m_panning = true;
        m_lastPanPoint = event->pos();
        m_panStart = mapToScene(event->pos());
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton) {
        QPointF scenePos = mapToScene(event->pos());
        NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
        
        bool isInteractingWithItemOrPin = false;
        if (nodeScene && nodeScene->connectionManager()) {
            if (nodeScene->connectionManager()->isDrawingConnection()) {
                isInteractingWithItemOrPin = true;
            } else if (nodeScene->connectionManager()->findPinAtPosition(scenePos) != nullptr) {
                isInteractingWithItemOrPin = true;
            }
        }
        
        if (!isInteractingWithItemOrPin && scene()) {
            QGraphicsItem* item = scene()->itemAt(scenePos, transform());
            if (item != nullptr) {
                isInteractingWithItemOrPin = true;
            }
        }

        if (isInteractingWithItemOrPin) {
            setDragMode(QGraphicsView::NoDrag);
        } else {
            setDragMode(QGraphicsView::RubberBandDrag);
        }
    }
    
    QGraphicsView::mousePressEvent(event);
}

void NodeGraphicsView::mouseMoveEvent(QMouseEvent* event)
{
    recordInteraction();
    // Update mouse position for status bar
    QPointF scenePos = mapToScene(event->pos());
    emit mousePositionChanged(scenePos);
    
    if (m_panning) {
        // Handle panning
        QPoint delta = event->pos() - m_lastPanPoint;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        m_lastPanPoint = event->pos();
        event->accept();
        return;
    }
    
    QGraphicsView::mouseMoveEvent(event);
}

void NodeGraphicsView::mouseReleaseEvent(QMouseEvent* event)
{
    recordInteraction();
    if (m_panning && (event->button() == Qt::MiddleButton || 
                     (event->button() == Qt::LeftButton && event->modifiers() & Qt::Key_Space))) {
        // End panning
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        updatePan(mapToScene(viewport()->rect().center()));
        event->accept();
        return;
    }
    
    QGraphicsView::mouseReleaseEvent(event);

    // Reset drag mode to NoDrag so rubber banding does not capture subsequent drags
    if (dragMode() == QGraphicsView::RubberBandDrag) {
        setDragMode(QGraphicsView::NoDrag);
    }
}

void NodeGraphicsView::keyPressEvent(QKeyEvent* event)
{
    recordInteraction();
    // Check if any node is currently in editing mode
    bool nodeEditing = false;
    for (QGraphicsItem* item : scene()->items()) {
        if (item->hasFocus() && item->type() == QGraphicsItem::UserType + 1) { // NodeBase type
            nodeEditing = true;
            break;
        }
    }
    
    // If a node is editing, pass all key events to the scene first
    if (nodeEditing) {
        QGraphicsView::keyPressEvent(event);
        if (event->isAccepted()) {
            return; // Node handled the event
        }
    }
    
    switch (event->key()) {
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        zoomIn();
        event->accept();
        break;
    case Qt::Key_Minus:
        zoomOut();
        event->accept();
        break;
    case Qt::Key_0:
        if (event->modifiers() & Qt::ControlModifier) {
            resetZoom();
            event->accept();
        } else {
            // Pass to scene if no modifier (for node editing)
            QGraphicsView::keyPressEvent(event);
        }
        break;
    case Qt::Key_F:
        if (event->modifiers() & Qt::ControlModifier) {
            zoomFit();
            event->accept();
        } else {
            // Pass to scene if no modifier (for node editing)
            QGraphicsView::keyPressEvent(event);
        }
        break;
    case Qt::Key_Delete:
        // Pass Delete key to scene for connection/node deletion
        QGraphicsView::keyPressEvent(event);
        break;
    default:
        QGraphicsView::keyPressEvent(event);
        break;
    }
}

void NodeGraphicsView::drawBackground(QPainter* painter, const QRectF& rect)
{
    if (!painter || !painter->isActive() || !painter->paintEngine() || !painter->paintEngine()->isActive()) {
        return;
    }
    if (rect.isEmpty() || !rect.isValid()) {
        return;
    }

    recordFrame();
    if (auto* sc = qobject_cast<NodeGraphicsScene*>(scene())) {
        sc->renderBackground(painter, rect);
    } else {
        QGraphicsView::drawBackground(painter, rect);
    }
}

void NodeGraphicsView::recordInteraction()
{
    m_lastInteractionTime = QDateTime::currentMSecsSinceEpoch();
}

void NodeGraphicsView::recordFrame()
{
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_lastInteractionTime == 0 || (now - m_lastInteractionTime > 1500)) {
        m_lastFrameTime = now;
        return;
    }

    if (m_lastFrameTime > 0) {
        qint64 delta = now - m_lastFrameTime;
        if (delta >= 1 && delta <= 500) {
            m_recentDeltas.append(delta);
            if (m_recentDeltas.size() > 20) {
                m_recentDeltas.removeFirst();
            }

            if (m_recentDeltas.size() >= 15) {
                qint64 sum = 0;
                for (qint64 d : m_recentDeltas) sum += d;
                double avgDelta = static_cast<double>(sum) / m_recentDeltas.size();
                if (avgDelta > 0.0) {
                    m_currentFps = 1000.0 / avgDelta;
                    checkLowFpsCondition();
                }
            }
        }
    }
    m_lastFrameTime = now;
}

void NodeGraphicsView::checkLowFpsCondition()
{
    // Strictly only when hardware acceleration is disabled
    if (m_hardwareAccelerated || AppSettings::hardwareAccelerationEnabled()) {
        return;
    }

    if (m_currentFps < m_lowFpsThreshold) {
        if (AppSettings::lowFpsPromptEnabled() && !AppSettings::suppressLowFpsPrompt()) {
            qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - m_lastLowFpsPromptTime >= m_lowFpsCooldownMs) {
                m_lastLowFpsPromptTime = now;
                emit lowFpsDetected(m_currentFps);
            }
        }
    }
}

void NodeGraphicsView::simulateFpsForTest(double fps)
{
    m_recentDeltas.clear();
    double delta = (fps > 0.0) ? (1000.0 / fps) : 1000.0;
    for (int i = 0; i < 20; ++i) {
        m_recentDeltas.append(static_cast<qint64>(delta));
    }
    m_currentFps = fps;
    checkLowFpsCondition();
}

void NodeGraphicsView::setHardwareAcceleration(bool enable, int msaaSamples)
{
    m_msaaSamples = (msaaSamples >= 0) ? msaaSamples : AppSettings::msaaSamples();
    m_hardwareAccelerated = enable;

    if (enable) {
        auto* glWidget = new QOpenGLWidget();
        QSurfaceFormat format = QSurfaceFormat::defaultFormat();
        if (m_msaaSamples > 0) {
            format.setSamples(m_msaaSamples);
        }
        format.setDepthBufferSize(24);
        format.setStencilBufferSize(8);
        glWidget->setFormat(format);
        setViewport(glWidget);
    } else {
        setViewport(new QWidget());
    }

    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setMouseTracking(true);
    if (viewport()) {
        viewport()->setMouseTracking(true);
    }

    emit hardwareAccelerationToggled(m_hardwareAccelerated);
}
