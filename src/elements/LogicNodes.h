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

class TonNode : public NodeBase
{
    Q_OBJECT
public:
    explicit TonNode(QGraphicsItem* parent = nullptr);
    void setPresetMs(uint32_t ms);
    uint32_t presetMs() const;
};

class TofNode : public NodeBase
{
    Q_OBJECT
public:
    explicit TofNode(QGraphicsItem* parent = nullptr);
    void setPresetMs(uint32_t ms);
    uint32_t presetMs() const;
};

class TpNode : public NodeBase
{
    Q_OBJECT
public:
    explicit TpNode(QGraphicsItem* parent = nullptr);
    void setPresetMs(uint32_t ms);
    uint32_t presetMs() const;
};

class CtuNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CtuNode(QGraphicsItem* parent = nullptr);
    void setPresetValue(int32_t pv);
    int32_t presetValue() const;
    bool autoReset() const;
    void setAutoReset(bool ar);
};

class CtdNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CtdNode(QGraphicsItem* parent = nullptr);
    void setPresetValue(int32_t pv);
    int32_t presetValue() const;
    bool autoReset() const;
    void setAutoReset(bool ar);
};

class CtudNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CtudNode(QGraphicsItem* parent = nullptr);
    void setPresetValue(int32_t pv);
    int32_t presetValue() const;
    bool autoReset() const;
    void setAutoReset(bool ar);
};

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

class PidNode : public NodeBase
{
    Q_OBJECT
public:
    explicit PidNode(QGraphicsItem* parent = nullptr);
    double kp() const;
    void setKp(double val);
    double ki() const;
    void setKi(double val);
    double kd() const;
    void setKd(double val);
    int sampleTimeMs() const;
    void setSampleTimeMs(int ms);
    double minOutput() const;
    void setMinOutput(double val);
    double maxOutput() const;
    void setMaxOutput(double val);
};

class OvercurrentNode : public NodeBase
{
    Q_OBJECT
public:
    explicit OvercurrentNode(QGraphicsItem* parent = nullptr);
    double pickup() const;
    void setPickup(double val);
    double timeDial() const;
    void setTimeDial(double val);
    QString curveType() const;
    void setCurveType(const QString& curve);
    double paramA() const;
    void setParamA(double val);
    double paramB() const;
    void setParamB(double val);
    double paramP() const;
    void setParamP(double val);
    double resetTimeS() const;
    void setResetTimeS(double val);
};

class Phasor1PNode : public NodeBase
{
    Q_OBJECT
public:
    static constexpr int MaxHarmonic = 31;
    explicit Phasor1PNode(QGraphicsItem* parent = nullptr);
    int samplesPerCycle() const;
    void setSamplesPerCycle(int spc);
    bool selfSync() const;
    void setSelfSync(bool self);
};

class Phasor3PNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Phasor3PNode(QGraphicsItem* parent = nullptr);
    int samplesPerCycle() const;
    void setSamplesPerCycle(int spc);
    bool selfSync() const;
    void setSelfSync(bool self);
};

class FreqEstNode : public NodeBase
{
    Q_OBJECT
public:
    explicit FreqEstNode(QGraphicsItem* parent = nullptr);
    double nominalFreqHz() const;
    void setNominalFreqHz(double val);
    double hysteresis() const;
    void setHysteresis(double val);
    double minFreqHz() const;
    void setMinFreqHz(double val);
    double maxFreqHz() const;
    void setMaxFreqHz(double val);
    double filterAlpha() const;
    void setFilterAlpha(double val);
};

class SymCompNode : public NodeBase
{
    Q_OBJECT
public:
    explicit SymCompNode(QGraphicsItem* parent = nullptr);
};

class Diff87Node : public NodeBase
{
    Q_OBJECT
public:
    explicit Diff87Node(QGraphicsItem* parent = nullptr);
    int inputCount() const;
    void setInputCount(int count);
    /** Whether it also has the pins for harmonics, enable, block, and the measured currents. */
    bool hasMorePins() const;
    /** Settings beyond the slopes, with their defaults. The compiler only gets those that aren't at their default. */
    static QList<QPair<QString, QVariant>> moreSettings();
    void syncConfiguration() override;
    double o87p() const;
    void setO87p(double val);
    double slp1() const;
    void setSlp1(double val);
    double irs1() const;
    void setIrs1(double val);
    double slp2() const;
    void setSlp2(double val);

    // Backwards-compatibility aliases
    double slope1() const { return slp1(); }
    void setSlope1(double val) { setSlp1(val); }
    double slope2() const { return slp2(); }
    void setSlope2(double val) { setSlp2(val); }
    double pickup() const { return o87p(); }
    void setPickup(double val) { setO87p(val); }
};

class Dist21Node : public NodeBase
{
    Q_OBJECT
public:
    explicit Dist21Node(QGraphicsItem* parent = nullptr);
    double reach() const;
    void setReach(double val);
    double lineAngle() const;
    void setLineAngle(double val);
    double offset() const;
    void setOffset(double val);
    double offsetAngle() const;
    void setOffsetAngle(double val);
    double prefaultVThreshold() const;
    void setPrefaultVThreshold(double val);
    int prefaultDurationMs() const;
    void setPrefaultDurationMs(int ms);

    // Backwards-compatibility aliases
    double angle() const { return lineAngle(); }
    void setAngle(double val) { setLineAngle(val); }
    int delayMs() const { return prefaultDurationMs(); }
    void setDelayMs(int ms) { setPrefaultDurationMs(ms); }
};

class PhaseCompNode : public NodeBase
{
    Q_OBJECT
public:
    explicit PhaseCompNode(QGraphicsItem* parent = nullptr);
    int compensation() const;
    void setCompensation(int comp);
};

// =============================================================================
// Complex Arithmetic Operations
// =============================================================================

class CAddNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CAddNode(QGraphicsItem* parent = nullptr);
};

class CSubNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CSubNode(QGraphicsItem* parent = nullptr);
};

class CMulNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CMulNode(QGraphicsItem* parent = nullptr);
};

class CDivNode : public NodeBase
{
    Q_OBJECT
public:
    explicit CDivNode(QGraphicsItem* parent = nullptr);
};

// =============================================================================
// Phasor & Complex Conversions
// =============================================================================

class Complex2PolarNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Complex2PolarNode(QGraphicsItem* parent = nullptr);
};

class Complex2RectNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Complex2RectNode(QGraphicsItem* parent = nullptr);
};

class Rect2ComplexNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Rect2ComplexNode(QGraphicsItem* parent = nullptr);
};

class Polar2ComplexNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Polar2ComplexNode(QGraphicsItem* parent = nullptr);
};

class Rect2PolarNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Rect2PolarNode(QGraphicsItem* parent = nullptr);
};

class Polar2RectNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Polar2RectNode(QGraphicsItem* parent = nullptr);
};

class PhasorShiftNode : public NodeBase
{
    Q_OBJECT
public:
    explicit PhasorShiftNode(QGraphicsItem* parent = nullptr);
};

// =============================================================================
// Digital Signal Processing (DSP) & Filters
// =============================================================================

class LpfNode : public NodeBase
{
    Q_OBJECT
public:
    explicit LpfNode(QGraphicsItem* parent = nullptr);
    double alpha() const;
    void setAlpha(double a);
};

class BiquadNode : public NodeBase
{
    Q_OBJECT
public:
    explicit BiquadNode(QGraphicsItem* parent = nullptr);
    double b0() const;
    void setB0(double v);
    double b1() const;
    void setB1(double v);
    double b2() const;
    void setB2(double v);
    double a1() const;
    void setA1(double v);
    double a2() const;
    void setA2(double v);
    QString filterType() const;
    void setFilterType(const QString& type);
    /** Calculates the coefficients from the filter type, design_hz, design_q, and design_gain_db. */
    void designFilter(double sampleRateHz);
};

class FirFilterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit FirFilterNode(QGraphicsItem* parent = nullptr);
    int taps() const;
    void setTaps(int count);
    QString coefficients() const;
    void setCoefficients(const QString& coeffs);
    QVector<double> parsedCoefficients() const;
    void setParsedCoefficients(const QVector<double>& coeffs);
    QString filterType() const;
    void setFilterType(const QString& type);
    double cutoffHz() const;
    void setCutoffHz(double hz);
    double cutoff2Hz() const;
    void setCutoff2Hz(double hz);
    QString windowType() const;
    void setWindowType(const QString& win);
    void designFilter(double sampleRateHz = 1000.0);
};

class MovingAvgNode : public NodeBase
{
    Q_OBJECT
public:
    explicit MovingAvgNode(QGraphicsItem* parent = nullptr);
    int windowSize() const;
    void setWindowSize(int size);
};

class RateLimiterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit RateLimiterNode(QGraphicsItem* parent = nullptr);
    double risingRate() const;
    void setRisingRate(double r);
    double fallingRate() const;
    void setFallingRate(double r);
};

class DeadbandNode : public NodeBase
{
    Q_OBJECT
public:
    explicit DeadbandNode(QGraphicsItem* parent = nullptr);
    double threshold() const;
    void setThreshold(double t);
    double center() const;
    void setCenter(double c);
};

class WashoutNode : public NodeBase
{
    Q_OBJECT
public:
    explicit WashoutNode(QGraphicsItem* parent = nullptr);
    double alpha() const;
    void setAlpha(double a);
};

class PeakDetectorNode : public NodeBase
{
    Q_OBJECT
public:
    explicit PeakDetectorNode(QGraphicsItem* parent = nullptr);
    double decayRate() const;
    void setDecayRate(double d);
};

class RmsNode : public NodeBase
{
    Q_OBJECT
public:
    explicit RmsNode(QGraphicsItem* parent = nullptr);
    int windowSize() const;
    void setWindowSize(int size);
};

class MedianFilterNode : public NodeBase
{
    Q_OBJECT
public:
    explicit MedianFilterNode(QGraphicsItem* parent = nullptr);
    int windowSize() const;
    void setWindowSize(int size);
};

class DerivativeNode : public NodeBase
{
    Q_OBJECT
public:
    explicit DerivativeNode(QGraphicsItem* parent = nullptr);
    double alpha() const;
    void setAlpha(double a);
    double gain() const;
    void setGain(double g);
};

class ZeroCrossingNode : public NodeBase
{
    Q_OBJECT
public:
    explicit ZeroCrossingNode(QGraphicsItem* parent = nullptr);
    double hysteresis() const;
    void setHysteresis(double h);
};

// =============================================================================
// Data Processing Elements
// =============================================================================

class Lut1DNode : public NodeBase
{
    Q_OBJECT
public:
    explicit Lut1DNode(QGraphicsItem* parent = nullptr);
    QString points() const;
    void setPoints(const QString& pts);
};

class TotalizerNode : public NodeBase
{
    Q_OBJECT
public:
    explicit TotalizerNode(QGraphicsItem* parent = nullptr);
    double timeBase() const;
    void setTimeBase(double tb);
    double timeBaseSec() const { return timeBase(); }
    void setTimeBaseSec(double tb) { setTimeBase(tb); }
    double scale() const;
    void setScale(double s);
    double scaleFactor() const { return scale(); }
    void setScaleFactor(double s) { setScale(s); }
    double maxLimit() const;
    void setMaxLimit(double lim);
};

class MinMaxHoldNode : public NodeBase
{
    Q_OBJECT
public:
    explicit MinMaxHoldNode(QGraphicsItem* parent = nullptr);
    int mode() const;
    void setMode(int m);
};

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

