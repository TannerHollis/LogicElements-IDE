#pragma once

#include "../Common.h"

class NodeGraph;
class BoardProfile;
class QJsonObject;
class NodeBase;

/** What the elements of one circuit share while each is written into the JSON for the compiler */
struct CircuitWriting
{
    explicit CircuitWriting(const BoardProfile& board) : board(board) {}
    const BoardProfile& board;
    QMap<const NodeBase*, QString> addresses; ///< Of the I/O and registers, for the elements that read them
    int nextDin = 0;                          ///< The next digital input, for one without an address
    int nextDout = 0;
};

class NodeBase : public QObject, public QGraphicsItem
{
    Q_OBJECT

public:
    explicit NodeBase(const QString& nodeType, QGraphicsItem* parent = nullptr);
    virtual ~NodeBase();

    /** Writes the element into the JSON for the compiler: its type and settings. Its name is already there */
    virtual void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const;

    // Node properties
    QString nodeType() const { return m_nodeType; }
    void setNodeType(const QString& type) { m_nodeType = type; }
    QString nodeId() const { return m_nodeId; }
    void setNodeId(const QString& id) { m_nodeId = id; }

    // Operator quick-switching support
    bool isBooleanGate() const;
    bool isArithmeticOp() const;
    bool isComparator() const;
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
    
    QString title() const { return m_title; }
    virtual void setTitle(const QString& title);
    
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
    
    // Properties
    QVariantMap properties() const { return m_properties; }
    virtual void setProperty(const QString& name, const QVariant& value);
    virtual QVariant getProperty(const QString& name, const QVariant& defaultValue = QVariant()) const;
    QVariant getRawProperty(const QString& name) const { return m_properties.value(name); }
    
    // Variable Property Bindings (variables used in place of property values)
    virtual void setPropertyVariable(const QString& propertyName, const QString& variableName);
    QString getPropertyVariable(const QString& propertyName) const;
    bool hasPropertyVariable(const QString& propertyName) const;
    virtual void clearPropertyVariable(const QString& propertyName);
    QMap<QString, QString> propertyVariableBindings() const { return m_propertyVariables; }
    void setPropertyVariableBindings(const QMap<QString, QString>& bindings);

    // SER & Event Recorder Layer Features
    bool isSerEnabled() const;
    void setSerEnabled(bool enabled);
    QString serTrigger() const;
    void setSerTrigger(const QString& trigger);

    bool isEventRecEnabled() const;
    void setEventRecEnabled(bool enabled);
    bool isEventRecEnabledForLevel(int level) const;
    void setEventRecLevelEnabled(int level, bool enabled);
    uint8_t eventRecLevelsMask() const;
    void setEventRecLevelsMask(uint8_t mask);
    QList<int> eventRecLevels() const;
    int eventRecLevel() const;
    void setEventRecLevel(int level);
    bool isEventRecTrigger() const;
    void setEventRecTrigger(bool trigger);
    
    // Graph association
    NodeGraph* graph() const { return m_graph; }
    void setGraph(NodeGraph* graph) { m_graph = graph; }
    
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
    
    // Node properties (protected so derived classes can access)
    QString m_nodeType;
    QString m_nodeId;
    QString m_title;
    
    QColor m_backgroundColor;
    QColor m_borderColor;
    QSizeF m_nodeSize;
    
    QList<NodePin*> m_inputPins;
    QList<NodePin*> m_outputPins;
    
    QVariantMap m_properties;
    QMap<QString, QString> m_propertyVariables;

    // Layout
    NodeGraph* m_graph = nullptr;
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
