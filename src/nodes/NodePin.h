#pragma once

#include "../circuit/DataType.h"
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QString>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtCore/QVariant>
#include <QtWidgets/QWidget>

class NodeBase;

class NodePin : public QObject, public QGraphicsItem
{
    Q_OBJECT

signals:
    void dataTypeChanged(DataType newDataType);

public:
    explicit NodePin(const QString& name, PinType type, DataType dataType, QGraphicsItem* parent = nullptr);
    ~NodePin();

    NodeBase* parentNode() const;

    // Pin properties
    QString name() const { return m_name; }
    PinType pinType() const { return m_pinType; }
    DataType dataType() const { return m_dataType; }
    void setDataType(DataType dataType);
    
    // Visual properties
    QColor color() const { return m_color; }
    void setColor(const QColor& color);
    
    bool isHovered() const { return m_hovered; }
    void setHovered(bool hovered);
    
    bool isHighlighted() const { return m_highlighted; }
    void setHighlighted(bool highlighted);
    
    bool isSignalActive() const { return m_signalActive; }
    void setSignalActive(bool active);
    
    // Connection management
    bool canConnectTo(const NodePin* other) const;
    bool isConnected() const { return !m_connections.isEmpty(); }
    bool isDataTypeCompatible(DataType from, DataType to) const;
    QList<class NodeConnection*> connections() const { return m_connections; }
    NodeConnection* getFirstConnection() const { return m_connections.isEmpty() ? nullptr : m_connections.first(); }
    
    void addConnection(class NodeConnection* connection);
    void removeConnection(class NodeConnection* connection);
    
    // Geometry
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
    
    // Interaction
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    
    // Pin position helpers
    QPointF getConnectionPoint() const;
    QPointF getConnectionPoint(const QPointF& direction) const;

    // Constants
    static constexpr qreal PIN_RADIUS = 6.0;  // Reduced from 12.0
    static constexpr qreal PIN_HOVER_RADIUS = 8.0;  // Reduced from 16.0

signals:
    void pinClicked(NodePin* pin, QGraphicsSceneMouseEvent* event);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    void updateVisualState();
    QColor getDefaultColor() const;
    
    QString m_name;
    PinType m_pinType;
    DataType m_dataType;
    QColor m_color;
    
    QList<class NodeConnection*> m_connections;
    
    // Visual state
    bool m_hovered;
    bool m_selected;
    bool m_highlighted;
    bool m_signalActive;
};
