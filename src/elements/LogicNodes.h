#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"

// =============================================================================
// Hardware I/O & Variables
// =============================================================================

class DigitalInputNode : public NodeBase
{
    Q_OBJECT
public:
    explicit DigitalInputNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    bool isInverted() const;
    void setInverted(bool inv);
};

using InputNode = DigitalInputNode;

class DigitalOutputNode : public NodeBase
{
    Q_OBJECT
public:
    explicit DigitalOutputNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    int safeState() const;
    void setSafeState(int state);
};

using OutputNode = DigitalOutputNode;

class AnalogInputNode : public NodeBase
{
    Q_OBJECT
public:
    explicit AnalogInputNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;

    int channel() const;
    void setChannel(int ch);

    QString address() const;
    void setAddress(const QString& addr);

    QString mode() const; // "raw" or "float"
    void setMode(const QString& m);

    double rawMin() const;
    void setRawMin(double val);

    double rawMax() const;
    void setRawMax(double val);

    double scaleMin() const;
    void setScaleMin(double val);

    double scaleMax() const;
    void setScaleMax(double val);

    QString units() const;
    void setUnits(const QString& u);

    bool clamp() const;
    void setClamp(bool c);

    QString alias() const;
    void setAlias(const QString& alias);
    bool isAliasable() const override { return true; }

    void updateAppearance();
    void syncConfiguration() override;
};

class AnalogOutputNode : public NodeBase
{
    Q_OBJECT
public:
    explicit AnalogOutputNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;

    int channel() const;
    void setChannel(int ch);

    QString address() const;
    void setAddress(const QString& addr);

    QString alias() const;
    void setAlias(const QString& alias);
    bool isAliasable() const override { return true; }

    double safeValue() const;
    void setSafeValue(double val);

    void updateAppearance();
    void syncConfiguration() override;
};

class BoolRegisterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit BoolRegisterNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    bool hasEditableTitle() const override { return false; }
    QString registerMode() const;
    void setRegisterMode(const QString& mode);
};

class IntRegisterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit IntRegisterNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    bool hasEditableTitle() const override { return false; }
    int initialValue() const;
    void setInitialValue(int val);
    QString units() const;
    void setUnits(const QString& u);
};

class FloatRegisterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit FloatRegisterNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    bool hasEditableTitle() const override { return false; }
    double initialValue() const;
    void setInitialValue(double val);
    QString units() const;
    void setUnits(const QString& u);
};

class ComplexRegisterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit ComplexRegisterNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setAddress(const QString& addr);
    QString address() const;
    void setAlias(const QString& alias);
    QString alias() const;
    bool isAliasable() const override { return true; }
    bool hasEditableTitle() const override { return false; }
};

class ConstantNode : public NodeBase
{
    Q_OBJECT
public:
    explicit ConstantNode(QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;
    void setValue(const QVariant& val);
    QVariant value() const;
    DataType dataType() const;
    void setDataType(DataType type);
    void updateTitle();
    void syncConfiguration() override;

    void setProperty(const QString& name, const QVariant& value) override;
    void setPropertyVariable(const QString& propertyName, const QString& variableName) override;
    void clearPropertyVariable(const QString& propertyName) override;

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
};

// =============================================================================
// Combinational Logic Gates
// =============================================================================








// =============================================================================
// Edge Detectors & Latches
// =============================================================================





// =============================================================================
// Timers and Counters
// =============================================================================







// =============================================================================
// Float Arithmetic Operations
// =============================================================================











// =============================================================================
// Trigonometric & Algebraic Functions
// =============================================================================















// =============================================================================
// Comparators (Float -> Bool)
// =============================================================================







// =============================================================================
// Protection & Control Relays
// =============================================================================










// =============================================================================
// Complex Arithmetic Operations
// =============================================================================





// =============================================================================
// Phasor & Complex Conversions
// =============================================================================








// =============================================================================
// Digital Signal Processing (DSP) & Filters
// =============================================================================













// =============================================================================
// Data Processing Elements
// =============================================================================




// =============================================================================
// Serial Bus Elements
// =============================================================================

class I2CNode : public NodeBase
{
    Q_OBJECT
public:
    explicit I2CNode(QGraphicsItem* parent = nullptr);
    QString devAddr() const;
    void setDevAddr(const QString& addr);
    int reg() const;
    void setReg(int r);
    QString speed() const;
    void setSpeed(const QString& spd);
    int pollRateMs() const;
    void setPollRateMs(int ms);
};

class SpiNode : public NodeBase
{
    Q_OBJECT
public:
    explicit SpiNode(QGraphicsItem* parent = nullptr);
    int csPin() const;
    void setCsPin(int pin);
    QString speed() const;
    void setSpeed(const QString& spd);
    int mode() const;
    void setMode(int m);
    int pollRateMs() const;
    void setPollRateMs(int ms);
};

class TagNode : public NodeBase
{
    Q_OBJECT
public:
    explicit TagNode(DataType dataType = DataType::Boolean, const QString& typeName = "Tag", QGraphicsItem* parent = nullptr);
    void writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const override;

    QString tagName() const;
    void setTagName(const QString& name);
    bool isAliasable() const override { return true; }

    QString direction() const; // "send" or "receive"
    void setDirection(const QString& dir);
    bool isSender() const { return direction().compare("send", Qt::CaseInsensitive) == 0; }
    bool isReceiver() const { return direction().compare("receive", Qt::CaseInsensitive) == 0; }

    DataType tagDataType() const;
    void setTagDataType(DataType dt);

    void updateAppearance();
    void syncConfiguration() override;

    struct TagTargetInfo {
        TagNode* node = nullptr;
        QString sheetName;
    };

    QList<TagTargetInfo> findMatchingReceivers() const;
    QList<TagTargetInfo> findMatchingSenders() const;

protected:
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
};

class BoolTagNode : public TagNode
{
    Q_OBJECT
public:
    explicit BoolTagNode(QGraphicsItem* parent = nullptr);
};

class IntTagNode : public TagNode
{
    Q_OBJECT
public:
    explicit IntTagNode(QGraphicsItem* parent = nullptr);
};

class FloatTagNode : public TagNode
{
    Q_OBJECT
public:
    explicit FloatTagNode(QGraphicsItem* parent = nullptr);
};

class ComplexTagNode : public TagNode
{
    Q_OBJECT
public:
    explicit ComplexTagNode(QGraphicsItem* parent = nullptr);
};

// =============================================================================
// Visual Organization Elements (Regions)
// =============================================================================

class RegionNode : public NodeBase
{
    Q_OBJECT
public:
    explicit RegionNode(QGraphicsItem* parent = nullptr);

    QString subtitle() const;
    void setSubtitle(const QString& sub);

    /// Text at the foot of the region, over as many lines as it needs. Empty for none.
    QString note() const;
    void setNote(const QString& text);

    qreal regionWidth() const;
    void setRegionWidth(qreal w);

    qreal regionHeight() const;
    void setRegionHeight(qreal h);

    void setRegionSize(qreal w, qreal h);

    bool hasEditableTitle() const override { return true; }
    void setTitle(const QString& title) override;
    void syncConfiguration() override;

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;

protected:
    void updateNodeSize() override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;

private:
    bool isInResizeGrip(const QPointF& localPos) const;
    bool m_resizing = false;
    QPointF m_resizeStartMouseScene;
    QSizeF m_resizeStartSize;
};

