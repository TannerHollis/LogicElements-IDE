#pragma once

#include "../circuit/DataType.h"
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtCore/QDebug>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtGui/QPainter>
#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QRectF>
#include <QtCore/QSizeF>
#include <QtCore/QString>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtCore/QVariant>
#include <QtWidgets/QWidget>
#include "../circuit/ElementData.h"

class NodePin;

class QMenu;
class NodeGraph;

/**
 * An element on the canvas: its drawing, its pins, and what the user does with them.
 * What it is, such as its settings, is in ElementData, which works without a canvas.
 */
class NodeBase : public QObject, public QGraphicsItem, public ElementData
{
    Q_OBJECT

public:
    explicit NodeBase(const QString& nodeType, QGraphicsItem* parent = nullptr);
    virtual ~NodeBase();

    // Node properties
    void setNodeType(const QString& type) { m_nodeType = type; }
    void setNodeId(const QString& id) { m_nodeId = id; }

    // Operator quick-switching support
    void switchOperation(const QString& targetType);
    void setArithmeticDataType(DataType dt);
    DataType arithmeticDataType() const;
    int gateInputCount() const;
    void setGateInputCount(int count);
    virtual void syncConfiguration();
    
    // Visual properties
    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor& color);
    
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& color);
    
    virtual void setTitle(const QString& title);
    /** A title that the element makes of its settings, such as "TON [500ms]". It stays without effect on one that was
     *  given a name */
    void makeTitle(const QString& title);
    
    // Identification & Alias capabilities
    virtual bool isAliasable() const { return false; }
    virtual bool hasEditableTitle() const { return false; }
    
    // Pin management
    QList<NodePin*> inputPins() const { return m_inputPins; }
    QList<NodePin*> outputPins() const { return m_outputPins; }
    NodePin* getPinByName(const QString& name, PinType pinType) const;
    void addInputPin(const QString& name, DataType dataType);
    void addOutputPin(const QString& name, DataType dataType);
    void clearPins();
    /** Gives it the pins that its settings ask for, as its description says. A pin that stays keeps its wires, the
     *  others go with theirs. Returns those that stay with another data type */
    QList<NodePin*> matchPins();
    
    // Properties
    virtual void setProperty(const QString& name, const QVariant& value);
    
    // Variable Property Bindings (variables used in place of property values)
    virtual void setPropertyVariable(const QString& propertyName, const QString& variableName);
    virtual void clearPropertyVariable(const QString& propertyName);
    void setPropertyVariableBindings(const QMap<QString, QString>& bindings);

    // SER & Event Recorder Layer Features
    void setSerEnabled(bool enabled);
    void setSerTrigger(const QString& trigger);

    void setEventRecEnabled(bool enabled);
    void setEventRecLevelEnabled(int level, bool enabled);
    void setEventRecLevelsMask(uint8_t mask);
    void setEventRecLevel(int level);
    void setEventRecTrigger(bool trigger);
    
    // Graph association
    NodeGraph* graph() const { return m_graph; }
    /** Puts it on a page, whose variables its settings can name from then on */
    void setGraph(NodeGraph* graph);
    VariableManager* variables() const override;
    /** For a node that needs them before it is on a page, such as one that is read from a file */
    void setVariables(VariableManager* variables);
    
    // Geometry
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
    
    // Interaction
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    
    // Pin positioning
    // Pin positioning and hit testing
    QPointF getInputPinPosition(const QString& pinName) const;
    QPointF getOutputPinPosition(const QString& pinName) const;
    NodePin* getPinAtPosition(const QPointF& position) const;
    
    // Node operations
    virtual void processInputs() {}
    virtual void updateOutputs() {}
    virtual bool validateConnections() const;

    /** What can be done with this element, or with all that are selected */
    void fillContextMenu(QMenu& menu);

signals:
    void selectionChanged(NodeBase* node);
    void propertyChanged(const QString& name, const QVariant& value);
    void pinConnectionChanged(NodePin* pin);
    void connectionStarted(NodeBase* node, NodePin* pin);
    void connectionFinished(NodePin* startPin, NodePin* endPin);
    void connectionCancelled();
    void copyRequested();
    void cutRequested();
    void deleteRequested();
    void propertiesRequested();
    void createModuleRequested();
    void createRegionRequested();
    void tagNavigationRequested(NodeBase* targetNode);

protected slots:
    void onPinClicked(NodePin* pin, QGraphicsSceneMouseEvent* event);
    void onPinDataTypeChanged(DataType newDataType);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    
    virtual void setupNode();
    virtual void updateNodeSize();
    void layoutPins();
    
    
    // Pin management helpers
    NodePin* getInputPin(const QString& name) const;
    NodePin* getOutputPin(const QString& name) const;
    
    QColor m_backgroundColor;
    QColor m_borderColor;
    QSizeF m_nodeSize;
    
    QList<NodePin*> m_inputPins;
    QList<NodePin*> m_outputPins;
    
    // Layout
    NodeGraph* m_graph = nullptr;
    QPointer<VariableManager> m_variables;
    QString m_madeTitle;
    qreal m_titleHeight;
    qreal m_pinSpacing;
    
    // Constants
    static constexpr qreal MIN_WIDTH = 120.0;
    static constexpr qreal MIN_HEIGHT = 80.0;
    static constexpr qreal TITLE_HEIGHT = 30.0;
    static constexpr qreal PIN_SPACING = 25.0;
    static constexpr qreal BORDER_WIDTH = 2.0;

private:
    void updateVisualState();
    QColor getDefaultBackgroundColor() const;
    QColor getDefaultBorderColor() const;
    
    // Visual state
    bool m_hovered;
    bool m_selected;
    bool m_dragging;
    QPointF m_dragStartPos;
    
    // Connection state
    bool m_drawingConnection;
    NodePin* m_connectionStartPin;
};

/** An element is a QObject and a QGraphicsItem, and Qt can print both: without this, GCC can't choose */
inline QDebug operator<<(QDebug debug, const NodeBase* node) { return debug << static_cast<const QObject*>(node); }
