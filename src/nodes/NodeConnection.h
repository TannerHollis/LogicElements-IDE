#pragma once

#include "../circuit/DataType.h"
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QGraphicsPathItem>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtCore/QList>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtCore/QRectF>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtCore/QVariant>
#include <QtWidgets/QWidget>

class NodePin;

class NodeGraph;

class NodeConnection : public QGraphicsPathItem
{
public:
    explicit NodeConnection(NodePin* startPin, NodePin* endPin, QGraphicsItem* parent = nullptr);
    ~NodeConnection();

    // Connection properties
    NodePin* startPin() const { return m_startPin; }
    NodePin* endPin() const { return m_endPin; }
    
    // Visual properties
    QColor color() const { return m_color; }
    void setColor(const QColor& color);
    
    qreal width() const { return m_width; }
    void setWidth(qreal width);
    void updateColor();
    
    bool isSignalActive() const { return m_signalActive; }
    void setSignalActive(bool active);
    
    // Connection management
    void removePin(NodePin* pin);
    void updatePath();
    void registerGraph(NodeGraph* graph);
    void unregisterGraph(NodeGraph* graph);
    
    // Validation
    bool isValid() const;
    
    // Geometry
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
    
    // Interaction
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;

private:
    void setupConnection();
    QPainterPath createConnectionPath() const;
    QColor getDefaultColor() const;
    bool isDataTypeCompatible(DataType from, DataType to) const;
    
    NodePin* m_startPin;
    NodePin* m_endPin;
    
    QColor m_color;
    qreal m_width;
    
    // Visual state
    bool m_hovered;
    bool m_selected;
    bool m_signalActive;
    
    QList<NodeGraph*> m_registeredGraphs;
    
    // Constants
    static constexpr qreal DEFAULT_WIDTH = 2.0;
    static constexpr qreal HOVER_WIDTH = 3.0;
    static constexpr qreal SELECTED_WIDTH = 4.0;
};
