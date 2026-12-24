#pragma once

#include "../settings/AppSettings.h"
#include "OverlayMode.h"
#include <QtGui/QPaintEngine>
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneDragDropEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtGui/QPainter>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QString>

class NodeBase;
class NodeConnection;

// Forward declarations
class NodePin;
class ModuleDefinition;
class SelectionManager;
class ConnectionManager;
class GridRenderer;
class EventHandler;
class ProjectModel;
class ModuleCanvasCoordinator;

class NodeGraphicsScene : public QGraphicsScene
{
    Q_OBJECT

public:
    enum class AlignType {
        Left,
        Right,
        Top,
        Bottom,
        CenterHorizontal,
        CenterVertical
    };

    enum class DistributeType {
        Horizontal,
        Vertical
    };

public:
    explicit NodeGraphicsScene(QObject* parent = nullptr);
    ~NodeGraphicsScene();

    // Grid settings
    void setGridVisible(bool visible);
    bool isGridVisible() const { return m_gridVisible; }
    
    void setGridSize(int size);
    int gridSize() const { return m_gridSize; }
    
    void setSnapToGrid(bool snap);
    bool snapToGrid() const { return m_snapToGrid; }

    void setGridStyle(AppSettings::GridStyle style);
    AppSettings::GridStyle gridStyle() const;

    // Layer / Overlay mode
    void setOverlayMode(OverlayMode mode);
    OverlayMode overlayMode() const { return m_overlayMode; }
    void setEventRecorderLevel(int level);
    int eventRecorderLevel() const { return m_eventRecorderLevel; }

    // Direct background rendering helper
    void renderBackground(QPainter* painter, const QRectF& rect)
    {
        if (!painter || !painter->isActive() || !painter->paintEngine() || !painter->paintEngine()->isActive()) return;
        drawBackground(painter, rect);
    }
    void applyTheme(const QColor& canvasBg);

    // Scene management
    void addNode(NodeBase* node);
    void removeNode(NodeBase* node);
    void addConnection(NodeConnection* connection);
    void removeConnection(NodeConnection* connection);
    
    // Selection management
    QList<NodeBase*> selectedNodes() const;
    QList<NodeConnection*> selectedConnections() const;
    void clearSelection();
    
    // Clipboard operations
    void copySelection();
    void cutSelection();
    void pasteAtPosition(const QPointF& position);
    QPointF currentCursorScenePosition() const;
    bool canPaste() const;
    
    // Module operations
    void createModuleFromSelection();
    void enterModuleEditMode(ModuleDefinition* module);
    void exitModuleEditMode();
    void setModuleEditMode(bool editMode, ModuleDefinition* module = nullptr);
    bool isInModuleEditMode() const;
    ModuleDefinition* getEditingModule() const;
    ModuleCanvasCoordinator* moduleCoordinator() const { return m_moduleCoordinator; }
    
    // Coordinate snapping
    QPointF snapToGrid(const QPointF& point) const;
    
    // Alignment and Organization
    void alignSelectedNodes(AlignType type);
    void distributeSelectedNodes(DistributeType type);
    void snapSelectedNodesToGrid();

    // Project Model reference
    void setProjectModel(ProjectModel* model) { m_projectModel = model; }
    ProjectModel* projectModel() const { return m_projectModel; }

    // Scene bounds
    QRectF getContentBounds() const;

    // Connection manager
    ConnectionManager* connectionManager() const { return m_connectionManager; }
    bool isDrawingConnection() const;

signals:
    void selectionChanged();
    void nodeSelected(NodeBase* node);
    void nodeDeselected(NodeBase* node);
    void nodeDoubleClicked(NodeBase* node);
    void nodeRemoved(NodeBase* node);
    void tagNavigationRequested(NodeBase* targetNode);
    void navigateToNodeRequested(NodeBase* targetNode);
    void connectionStarted(NodeBase* node, NodePin* pin);
    void connectionFinished(NodePin* startPin, NodePin* endPin);
    void connectionCancelled();
    void connectionCreated(NodeConnection* connection);
    void connectionRemoved(NodeConnection* connection);
    void nodeRequested(const QString& nodeType, const QPointF& position);
    void createModuleRequested();
    void editModulePropertiesRequested(ModuleDefinition* module);
    void createRegionRequested(const QPointF& fallbackPos);
    void nodesPasted(const QList<NodeBase*>& pastedNodes);
    void overlayModeChanged(OverlayMode mode);
    void eventRecorderLevelChanged(int level);
    void beforeStateModified();
    void stateModified(const QString& actionDescription);

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    void dragEnterEvent(QGraphicsSceneDragDropEvent* event) override;
    void dragMoveEvent(QGraphicsSceneDragDropEvent* event) override;
    void dropEvent(QGraphicsSceneDragDropEvent* event) override;

public slots:
    void onNodeClicked(NodeBase* node, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = Qt::NoModifier);

private slots:
    void onNodeDoubleClicked(NodeBase* node);
    void onConnectionClicked(NodeConnection* connection, Qt::MouseButton button);
    void onPinClicked(NodePin* pin, Qt::MouseButton button);
    void onEmptyAreaClicked(QPointF scenePos, Qt::MouseButton button);
    void onMouseMoved(QPointF scenePos, Qt::KeyboardModifiers modifiers);
    void onDragStarted(QPointF scenePos);
    void onDragMoved(QPointF scenePos);
    void onDragEnded(QPointF scenePos);
    void onConnectionStarted(NodeBase* node, NodePin* pin);
    void onConnectionFinished(NodePin* startPin, NodePin* endPin);
    void onConnectionCancelled();

private:
    QPointF calculateSelectionCenter(const QList<NodeBase*>& nodes) const;
    void loadModuleContent(ModuleDefinition* module);
    void saveModuleContent(ModuleDefinition* module);
    void handleModuleBoundaryNode(NodeBase* node);
    void handleModuleBoundaryNodeRemoval(NodeBase* node);

public:
    void updateSelection(); // Made public so NodeConnection can call it

private:
    void drawGrid(QPainter* painter, const QRectF& rect);
    void clearPinHighlighting();
    
    // Event handling
    EventHandler* m_eventHandler;
    
    // Grid management
    GridRenderer* m_gridRenderer;
    
    // Connection management
    ConnectionManager* m_connectionManager;
    
    // Selection tracking
    SelectionManager* m_selectionManager;
    
    // Module editing state
    bool m_moduleEditMode;
    ModuleDefinition* m_editingModule;
    ModuleCanvasCoordinator* m_moduleCoordinator = nullptr;
    ProjectModel* m_projectModel = nullptr;
    
    // Grid settings
    bool m_gridVisible;
    int m_gridSize;
    bool m_snapToGrid;
    OverlayMode m_overlayMode = OverlayMode::Normal;
    int m_eventRecorderLevel = 1;
};
