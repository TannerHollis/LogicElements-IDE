#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>

// =============================================================================
// Hardware I/O & Variables
// =============================================================================

static QString cleanAddressDisplay(const QString& defaultPrefix, const QString& addr, const QString& alias)
{
    QString cleanAddr = addr.trimmed();
    while (cleanAddr.startsWith('%')) {
        cleanAddr = cleanAddr.mid(1).trimmed();
    }
    if (cleanAddr.startsWith("I", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Input %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("Q", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Output %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("M", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Bool Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("R", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Float Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("DIN", Qt::CaseInsensitive)) {
        cleanAddr = QString("Input %1").arg(cleanAddr.mid(3).trimmed());
    } else if (cleanAddr.startsWith("DOUT", Qt::CaseInsensitive)) {
        cleanAddr = QString("Output %1").arg(cleanAddr.mid(4).trimmed());
    } else if (cleanAddr.startsWith("AIN", Qt::CaseInsensitive)) {
        cleanAddr = QString("Analog In %1").arg(cleanAddr.mid(3).trimmed());
    } else if (!cleanAddr.contains(' ') && (cleanAddr.toInt() != 0 || cleanAddr == "0")) {
        cleanAddr = QString("%1 %2").arg(defaultPrefix, cleanAddr);
    }
    cleanAddr.remove('%');
    if (!alias.trimmed().isEmpty()) {
        return QString("%1 [%2]").arg(cleanAddr, alias.trimmed());
    }
    return cleanAddr;
}

DigitalInputNode::DigitalInputNode(QGraphicsItem* parent)
    : NodeBase("DigitalInput", parent)
{
    addOutputPin("Out", DataType::Boolean);
    setTitle("Input 0");
    setProperty("address", "%I0");
    setProperty("alias", "");
    setBackgroundColor(QColor(46, 125, 50)); // Forest Green
}

void DigitalInputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    if (!alias().trimmed().isEmpty()) {
        setTitle(alias().trimmed());
    } else {
        setTitle(cleanAddressDisplay("Input", addr, ""));
    }
}

QString DigitalInputNode::address() const
{
    return getProperty("address").toString();
}

void DigitalInputNode::setAlias(const QString& alias)
{
    setProperty("alias", alias);
    if (!alias.trimmed().isEmpty()) {
        setTitle(alias.trimmed());
    } else {
        setTitle(cleanAddressDisplay("Input", address(), ""));
    }
}

QString DigitalInputNode::alias() const
{
    return getProperty("alias").toString();
}

bool DigitalInputNode::isInverted() const
{
    return getProperty("inverted").toBool();
}

void DigitalInputNode::setInverted(bool inv)
{
    setProperty("inverted", inv);
}

DigitalOutputNode::DigitalOutputNode(QGraphicsItem* parent)
    : NodeBase("DigitalOutput", parent)
{
    addInputPin("In", DataType::Boolean);
    setTitle("Output 0");
    setProperty("address", "%Q0");
    setProperty("alias", "");
    setProperty("safe_state", 0);
    setBackgroundColor(QColor(21, 101, 192)); // Cobalt Blue
}

void DigitalOutputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    if (!alias().trimmed().isEmpty()) {
        setTitle(alias().trimmed());
    } else {
        setTitle(cleanAddressDisplay("Output", addr, ""));
    }
}

QString DigitalOutputNode::address() const
{
    return getProperty("address").toString();
}

void DigitalOutputNode::setAlias(const QString& alias)
{
    setProperty("alias", alias);
    if (!alias.trimmed().isEmpty()) {
        setTitle(alias.trimmed());
    } else {
        setTitle(cleanAddressDisplay("Output", address(), ""));
    }
}

QString DigitalOutputNode::alias() const
{
    return getProperty("alias").toString();
}

int DigitalOutputNode::safeState() const
{
    return getProperty("safe_state").toInt();
}

void DigitalOutputNode::setSafeState(int state)
{
    setProperty("safe_state", state);
}

AnalogInputNode::AnalogInputNode(QGraphicsItem* parent)
    : NodeBase("AnalogInput", parent)
{
    addOutputPin("Val", DataType::Integer);
    setProperty("channel", 0);
    setProperty("address", "AIN0");
    setProperty("mode", "raw");
    setProperty("raw_min", 0.0);
    setProperty("raw_max", 4095.0);
    setProperty("scale_min", 0.0);
    setProperty("scale_max", 100.0);
    setProperty("units", "%");
    setProperty("clamp", true);
    setProperty("alias", "");
    setBackgroundColor(QColor(0, 137, 123)); // Teal
    updateAppearance();
}

int AnalogInputNode::channel() const
{
    return getProperty("channel").toInt();
}

void AnalogInputNode::setChannel(int ch)
{
    setProperty("channel", ch);
    setProperty("address", QString("AIN%1").arg(ch));
    updateAppearance();
}

QString AnalogInputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("AIN%1").arg(channel());
    }
    return a;
}

void AnalogInputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    QString clean = addr.trimmed();
    while (clean.startsWith('%')) clean = clean.mid(1).trimmed();
    if (clean.startsWith("AIN", Qt::CaseInsensitive)) {
        bool ok = false;
        int ch = clean.mid(3).toInt(&ok);
        if (ok) {
            setProperty("channel", ch);
        }
    }
    updateAppearance();
}

QString AnalogInputNode::mode() const
{
    return getProperty("mode").toString();
}

void AnalogInputNode::setMode(const QString& m)
{
    setProperty("mode", m);
    updateAppearance();
}

double AnalogInputNode::rawMin() const
{
    return getProperty("raw_min").toDouble();
}

void AnalogInputNode::setRawMin(double val)
{
    setProperty("raw_min", val);
    updateAppearance();
}

double AnalogInputNode::rawMax() const
{
    return getProperty("raw_max").toDouble();
}

void AnalogInputNode::setRawMax(double val)
{
    setProperty("raw_max", val);
    updateAppearance();
}

double AnalogInputNode::scaleMin() const
{
    return getProperty("scale_min").toDouble();
}

void AnalogInputNode::setScaleMin(double val)
{
    setProperty("scale_min", val);
    updateAppearance();
}

double AnalogInputNode::scaleMax() const
{
    return getProperty("scale_max").toDouble();
}

void AnalogInputNode::setScaleMax(double val)
{
    setProperty("scale_max", val);
    updateAppearance();
}

QString AnalogInputNode::units() const
{
    return getProperty("units").toString();
}

void AnalogInputNode::setUnits(const QString& u)
{
    setProperty("units", u);
    updateAppearance();
}

bool AnalogInputNode::clamp() const
{
    return getProperty("clamp").toBool();
}

void AnalogInputNode::setClamp(bool c)
{
    setProperty("clamp", c);
    updateAppearance();
}

QString AnalogInputNode::alias() const
{
    return getProperty("alias").toString();
}

void AnalogInputNode::setAlias(const QString& al)
{
    setProperty("alias", al);
    updateAppearance();
}

void AnalogInputNode::updateAppearance()
{
    int ch = channel();
    QString m = mode();
    QString al = alias();

    if (!outputPins().isEmpty()) {
        outputPins().first()->setDataType(m == "float" ? DataType::Float : DataType::Integer);
    }

    if (!al.trimmed().isEmpty()) {
        setTitle(al.trimmed());
    } else {
        setTitle(QString("Analog In %1").arg(ch));
    }

    QString toolTipText = QString("Analog In %1").arg(ch);
    if (m == "float") {
        toolTipText += QString(" [Scaled %1..%2 %3]").arg(scaleMin(), 0, 'f', 1).arg(scaleMax(), 0, 'f', 1).arg(units());
    } else {
        toolTipText += " [Raw ADC counts]";
    }
    if (!al.trimmed().isEmpty()) {
        toolTipText += QString(" (%1)").arg(al.trimmed());
    }
    setToolTip(toolTipText);
}

void AnalogInputNode::syncConfiguration()
{
    updateAppearance();
}

AnalogOutputNode::AnalogOutputNode(QGraphicsItem* parent)
    : NodeBase("AnalogOutput", parent)
{
    addInputPin("Val", DataType::Float);
    setProperty("channel", 0);
    setProperty("address", "AOUT0");
    setProperty("alias", "");
    setProperty("safe_value", 0.0);
    setBackgroundColor(QColor(0, 105, 92)); // Dark Teal / Cyan
    updateAppearance();
}

int AnalogOutputNode::channel() const
{
    return getProperty("channel").toInt();
}

void AnalogOutputNode::setChannel(int ch)
{
    setProperty("channel", ch);
    setProperty("address", QString("AOUT%1").arg(ch));
    updateAppearance();
}

QString AnalogOutputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("AOUT%1").arg(channel());
    }
    return a;
}

void AnalogOutputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    QString clean = addr.trimmed();
    while (clean.startsWith('%')) clean = clean.mid(1).trimmed();
    if (clean.startsWith("AOUT", Qt::CaseInsensitive)) {
        bool ok = false;
        int ch = clean.mid(4).toInt(&ok);
        if (ok) {
            setProperty("channel", ch);
        }
    }
    updateAppearance();
}

QString AnalogOutputNode::alias() const
{
    return getProperty("alias").toString();
}

void AnalogOutputNode::setAlias(const QString& al)
{
    setProperty("alias", al);
    updateAppearance();
}

double AnalogOutputNode::safeValue() const
{
    return getProperty("safe_value").toDouble();
}

void AnalogOutputNode::setSafeValue(double val)
{
    setProperty("safe_value", val);
}

void AnalogOutputNode::updateAppearance()
{
    int ch = channel();
    QString al = alias();

    if (!al.trimmed().isEmpty()) {
        setTitle(al.trimmed());
    } else {
        setTitle(QString("Analog Out %1").arg(ch));
    }

    QString toolTipText = QString("Analog Out %1 (DAC / Scaled Float)").arg(ch);
    if (!al.trimmed().isEmpty()) {
        toolTipText += QString(" (%1)").arg(al.trimmed());
    }
    setToolTip(toolTipText);
}

void AnalogOutputNode::syncConfiguration()
{
    updateAppearance();
}

static std::atomic<int> s_nextBoolRegId{1};
static std::atomic<int> s_nextIntRegId{1};
static std::atomic<int> s_nextFloatRegId{1};
static std::atomic<int> s_nextComplexRegId{1};

BoolRegisterNode::BoolRegisterNode(QGraphicsItem* parent)
    : NodeBase("BoolRegister", parent)
{
    addInputPin("In", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    int regIdx = s_nextBoolRegId.fetch_add(1);
    QString defaultAlias = QString("B_REG%1").arg(regIdx);
    setProperty("address", "%M0");
    setProperty("alias", defaultAlias);
    setProperty("register_mode", "Normal");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(230, 81, 0)); // Amber
}

void BoolRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString BoolRegisterNode::address() const
{
    return getProperty("address").toString();
}

void BoolRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("B_REG%1").arg(nodeId()) : trimmed);
}

QString BoolRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

QString BoolRegisterNode::registerMode() const
{
    return getProperty("register_mode").toString();
}

void BoolRegisterNode::setRegisterMode(const QString& mode)
{
    setProperty("register_mode", mode);
}

IntRegisterNode::IntRegisterNode(QGraphicsItem* parent)
    : NodeBase("IntRegister", parent)
{
    addInputPin("In", DataType::Integer);
    addOutputPin("Out", DataType::Integer);
    int regIdx = s_nextIntRegId.fetch_add(1);
    QString defaultAlias = QString("I_REG%1").arg(regIdx);
    setProperty("address", QString::number(regIdx - 1));
    setProperty("alias", defaultAlias);
    setProperty("initial_value", 0);
    setProperty("units", "");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(106, 27, 154)); // Purple
}

void IntRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString IntRegisterNode::address() const
{
    return getProperty("address").toString();
}

void IntRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("I_REG%1").arg(nodeId()) : trimmed);
}

QString IntRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

int IntRegisterNode::initialValue() const
{
    return getProperty("initial_value").toInt();
}

void IntRegisterNode::setInitialValue(int val)
{
    setProperty("initial_value", val);
}

QString IntRegisterNode::units() const
{
    return getProperty("units").toString();
}

void IntRegisterNode::setUnits(const QString& u)
{
    setProperty("units", u);
}

FloatRegisterNode::FloatRegisterNode(QGraphicsItem* parent)
    : NodeBase("FloatRegister", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    int regIdx = s_nextFloatRegId.fetch_add(1);
    QString defaultAlias = QString("F_REG%1").arg(regIdx);
    setProperty("address", "%R0");
    setProperty("alias", defaultAlias);
    setProperty("initial_value", 0.0);
    setProperty("units", "");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(0, 131, 143)); // Cyan
}

void FloatRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString FloatRegisterNode::address() const
{
    return getProperty("address").toString();
}

void FloatRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("F_REG%1").arg(nodeId()) : trimmed);
}

QString FloatRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

double FloatRegisterNode::initialValue() const
{
    return getProperty("initial_value").toDouble();
}

void FloatRegisterNode::setInitialValue(double val)
{
    setProperty("initial_value", val);
}

QString FloatRegisterNode::units() const
{
    return getProperty("units").toString();
}

void FloatRegisterNode::setUnits(const QString& u)
{
    setProperty("units", u);
}

ComplexRegisterNode::ComplexRegisterNode(QGraphicsItem* parent)
    : NodeBase("ComplexRegister", parent)
{
    addInputPin("In", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    int regIdx = s_nextComplexRegId.fetch_add(1);
    QString defaultAlias = QString("C_REG%1").arg(regIdx);
    setProperty("address", "%C0");
    setProperty("alias", defaultAlias);
    setTitle(defaultAlias);
    setBackgroundColor(QColor(230, 81, 0)); // Amber / Orange
}

void ComplexRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString ComplexRegisterNode::address() const
{
    return getProperty("address").toString();
}

void ComplexRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("C_REG%1").arg(nodeId()) : trimmed);
}

QString ComplexRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

ConstantNode::ConstantNode(QGraphicsItem* parent)
    : NodeBase("Constant", parent)
{
    addOutputPin("Out", DataType::Boolean);
    setTitle("TRUE");
    setProperty("value", true);
    setProperty("dataType", static_cast<int>(DataType::Boolean));
    setBackgroundColor(QColor(84, 110, 122)); // Slate Grey
}

void ConstantNode::setValue(const QVariant& val)
{
    DataType dt = dataType();
    if (dt == DataType::Float) {
        bool ok = false;
        double d = val.toDouble(&ok);
        if (!ok) {
            QString s = val.toString().trimmed();
            if (!s.isEmpty()) {
                d = s.toDouble(&ok);
                if (!ok) {
                    setProperty("value", s);
                    setTitle(s);
                    return;
                }
            }
        }
        if (!ok) d = val.toBool() ? 1.0 : 0.0;
        setProperty("value", d);
        setTitle(QString::number(d, 'f', 1));
    } else if (dt == DataType::Integer) {
        bool ok = false;
        int i = val.toInt(&ok);
        if (!ok) {
            QString s = val.toString().trimmed();
            if (!s.isEmpty()) {
                i = s.toInt(&ok);
                if (!ok) {
                    setProperty("value", s);
                    setTitle(s);
                    return;
                }
            }
        }
        if (!ok) i = val.toBool() ? 1 : 0;
        setProperty("value", i);
        setTitle(QString::number(i));
    } else {
        bool b = false;
        if (val.typeId() == QMetaType::Bool) {
            b = val.toBool();
        } else if (val.typeId() == QMetaType::Int || val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Float) {
            b = (val.toDouble() != 0.0);
        } else {
            QString s = val.toString().trimmed().toLower();
            b = (s == "true" || s == "1" || s == "1.0" || s == "high");
        }
        setProperty("value", b);
        setTitle(b ? "TRUE" : "FALSE");
    }
}

QVariant ConstantNode::value() const
{
    return getProperty("value");
}

DataType ConstantNode::dataType() const
{
    if (m_properties.contains("dataType")) {
        return static_cast<DataType>(getProperty("dataType").toInt());
    }
    QVariant v = value();
    if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) return DataType::Float;
    if (v.typeId() == QMetaType::Int) return DataType::Integer;
    return DataType::Boolean;
}

void ConstantNode::setDataType(DataType type)
{
    setProperty("dataType", static_cast<int>(type));
    if (!outputPins().isEmpty()) {
        outputPins().first()->setDataType(type);
    }

    // Normalize value to match the newly selected data type
    QVariant curVal = value();
    if (type == DataType::Float) {
        bool ok = false;
        double d = curVal.toDouble(&ok);
        if (!ok) d = curVal.toBool() ? 1.0 : 0.0;
        setValue(d);
    } else if (type == DataType::Integer) {
        bool ok = false;
        int i = curVal.toInt(&ok);
        if (!ok) i = curVal.toBool() ? 1 : 0;
        setValue(i);
    } else {
        bool b = curVal.toBool();
        setValue(b);
    }
}

void ConstantNode::syncConfiguration()
{
    if (m_properties.contains("dataType")) {
        DataType dt = DataType::Boolean;
        QVariant dtVal = m_properties["dataType"];
        if (dtVal.typeId() == QMetaType::QString) {
            QString s = dtVal.toString().trimmed().toLower();
            if (s == "float") dt = DataType::Float;
            else if (s == "integer" || s == "int") dt = DataType::Integer;
            else if (s == "boolean" || s == "bool") dt = DataType::Boolean;
            else dt = static_cast<DataType>(dtVal.toInt());
        } else {
            dt = static_cast<DataType>(dtVal.toInt());
        }
        setDataType(dt);
    }
    if (m_properties.contains("value")) {
        setValue(m_properties["value"]);
    }
}

// =============================================================================
// Combinational Logic Gates
// =============================================================================

AndNode::AndNode(QGraphicsItem* parent)
    : NodeBase("AND", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("AND");
    setProperty("input_count", 2);
    setBackgroundColor(QColor(30, 136, 229));
}

OrNode::OrNode(QGraphicsItem* parent)
    : NodeBase("OR", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("OR");
    setProperty("input_count", 2);
    setBackgroundColor(QColor(30, 136, 229));
}

NotNode::NotNode(QGraphicsItem* parent)
    : NodeBase("NOT", parent)
{
    addInputPin("In", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("NOT");
    setBackgroundColor(QColor(30, 136, 229));
}

XorNode::XorNode(QGraphicsItem* parent)
    : NodeBase("XOR", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("XOR");
    setProperty("input_count", 2);
    setBackgroundColor(QColor(30, 136, 229));
}

NandNode::NandNode(QGraphicsItem* parent)
    : NodeBase("NAND", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("NAND");
    setProperty("input_count", 2);
    setBackgroundColor(QColor(30, 136, 229));
}

NorNode::NorNode(QGraphicsItem* parent)
    : NodeBase("NOR", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("NOR");
    setProperty("input_count", 2);
    setBackgroundColor(QColor(30, 136, 229));
}

MuxNode::MuxNode(QGraphicsItem* parent)
    : NodeBase("MUX", parent)
{
    addInputPin("A", DataType::Boolean);
    addInputPin("B", DataType::Boolean);
    addInputPin("Sel", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    setTitle("MUX");
    setBackgroundColor(QColor(30, 136, 229));
}

// =============================================================================
// Edge Detectors & Latches
// =============================================================================

RTrigNode::RTrigNode(QGraphicsItem* parent)
    : NodeBase("RTRIG", parent)
{
    addInputPin("CLK", DataType::Boolean);
    addOutputPin("Q", DataType::Boolean);
    setTitle("RTRIG");
    setBackgroundColor(QColor(142, 36, 170)); // Purple
}

FTrigNode::FTrigNode(QGraphicsItem* parent)
    : NodeBase("FTRIG", parent)
{
    addInputPin("CLK", DataType::Boolean);
    addOutputPin("Q", DataType::Boolean);
    setTitle("FTRIG");
    setBackgroundColor(QColor(142, 36, 170));
}

EventRecTriggerNode::EventRecTriggerNode(QGraphicsItem* parent)
    : NodeBase("EVENT_REC_TRIG", parent)
{
    addInputPin("TRIG", DataType::Boolean);
    addOutputPin("ACTIVE", DataType::Boolean);
    setTitle("REC TRIG");
    setProperty("target_level", 0); // 0 = All Levels, 1 = Level 1, 2 = Level 2, 3 = Level 3
    setProperty("trigger_edge", "rising"); // rising, falling, both
    setEventRecTrigger(true);
    setBackgroundColor(QColor(0, 150, 136)); // Teal/Emerald
}

int EventRecTriggerNode::targetLevel() const
{
    return getProperty("target_level", 0).toInt();
}

void EventRecTriggerNode::setTargetLevel(int lvl)
{
    setProperty("target_level", lvl);
    QString lvlStr = (lvl == 0) ? "ALL" : QString("L%1").arg(lvl);
    setTitle(QString("REC TRIG %1").arg(lvlStr));
}

QString EventRecTriggerNode::triggerEdge() const
{
    QString edge = getProperty("trigger_edge", "rising").toString().toLower();
    return edge.isEmpty() ? "rising" : edge;
}

void EventRecTriggerNode::setTriggerEdge(const QString& edge)
{
    setProperty("trigger_edge", edge);
}

LatchNode::LatchNode(QGraphicsItem* parent)
    : NodeBase("Latch", parent)
{
    addInputPin("S", DataType::Boolean);
    addInputPin("R", DataType::Boolean);
    addOutputPin("Q", DataType::Boolean);
    setTitle("Latch");
    setProperty("dominant", "Reset Dominant");
    setBackgroundColor(QColor(142, 36, 170));
}

QString LatchNode::dominance() const
{
    QString dom = getProperty("dominant").toString();
    return dom.isEmpty() ? "Reset Dominant" : dom;
}

void LatchNode::setDominance(const QString& dom)
{
    setProperty("dominant", dom);
    update();
}

// =============================================================================
// Timers and Counters
// =============================================================================

TonNode::TonNode(QGraphicsItem* parent)
    : NodeBase("TON", parent)
{
    addInputPin("IN", DataType::Boolean);
    addInputPin("PT", DataType::Integer);
    addOutputPin("Q", DataType::Boolean);
    addOutputPin("ET", DataType::Integer);
    setTitle("TON [1000ms]");
    setProperty("preset_ms", 1000);
    setBackgroundColor(QColor(239, 108, 0)); // Orange
}

void TonNode::setPresetMs(uint32_t ms)
{
    setProperty("preset_ms", static_cast<quint32>(ms));
    setTitle(QString("TON [%1ms]").arg(ms));
}

uint32_t TonNode::presetMs() const
{
    return getProperty("preset_ms").toUInt();
}

TofNode::TofNode(QGraphicsItem* parent)
    : NodeBase("TOF", parent)
{
    addInputPin("IN", DataType::Boolean);
    addInputPin("PT", DataType::Integer);
    addOutputPin("Q", DataType::Boolean);
    addOutputPin("ET", DataType::Integer);
    setTitle("TOF [1000ms]");
    setProperty("preset_ms", 1000);
    setBackgroundColor(QColor(239, 108, 0));
}

void TofNode::setPresetMs(uint32_t ms)
{
    setProperty("preset_ms", static_cast<quint32>(ms));
    setTitle(QString("TOF [%1ms]").arg(ms));
}

uint32_t TofNode::presetMs() const
{
    return getProperty("preset_ms").toUInt();
}

TpNode::TpNode(QGraphicsItem* parent)
    : NodeBase("TP", parent)
{
    addInputPin("IN", DataType::Boolean);
    addInputPin("PT", DataType::Integer);
    addOutputPin("Q", DataType::Boolean);
    addOutputPin("ET", DataType::Integer);
    setTitle("TP [1000ms]");
    setProperty("preset_ms", 1000);
    setBackgroundColor(QColor(239, 108, 0));
}

void TpNode::setPresetMs(uint32_t ms)
{
    setProperty("preset_ms", static_cast<quint32>(ms));
    setTitle(QString("TP [%1ms]").arg(ms));
}

uint32_t TpNode::presetMs() const
{
    return getProperty("preset_ms").toUInt();
}

CtuNode::CtuNode(QGraphicsItem* parent)
    : NodeBase("CTU", parent)
{
    addInputPin("CU", DataType::Boolean);
    addInputPin("Reset", DataType::Boolean);
    addInputPin("PV", DataType::Integer);
    addOutputPin("Q", DataType::Boolean);
    addOutputPin("CV", DataType::Integer);
    setTitle("CTU [PV: 10]");
    setProperty("preset", 10);
    setBackgroundColor(QColor(239, 108, 0));
}

void CtuNode::setPresetValue(int32_t pv)
{
    setProperty("preset", pv);
    setTitle(QString("CTU [PV: %1]").arg(pv));
}

int32_t CtuNode::presetValue() const
{
    return getProperty("preset").toInt();
}

bool CtuNode::autoReset() const
{
    return getProperty("auto_reset").toBool();
}

void CtuNode::setAutoReset(bool ar)
{
    setProperty("auto_reset", ar);
}

CtdNode::CtdNode(QGraphicsItem* parent)
    : NodeBase("CTD", parent)
{
    addInputPin("CD", DataType::Boolean);
    addInputPin("Load", DataType::Boolean);
    addInputPin("PV", DataType::Integer);
    addOutputPin("Q", DataType::Boolean);
    addOutputPin("CV", DataType::Integer);
    setTitle("CTD [PV: 10]");
    setProperty("preset", 10);
    setBackgroundColor(QColor(239, 108, 0));
}

void CtdNode::setPresetValue(int32_t pv)
{
    setProperty("preset", pv);
    setTitle(QString("CTD [PV: %1]").arg(pv));
}

int32_t CtdNode::presetValue() const
{
    return getProperty("preset").toInt();
}

bool CtdNode::autoReset() const
{
    return getProperty("auto_reset").toBool();
}

void CtdNode::setAutoReset(bool ar)
{
    setProperty("auto_reset", ar);
}

CtudNode::CtudNode(QGraphicsItem* parent)
    : NodeBase("CTUD", parent)
{
    addInputPin("CU", DataType::Boolean);
    addInputPin("CD", DataType::Boolean);
    addInputPin("Reset", DataType::Boolean);
    addInputPin("Load", DataType::Boolean);
    addInputPin("PV", DataType::Integer);
    addOutputPin("QU", DataType::Boolean);
    addOutputPin("QD", DataType::Boolean);
    addOutputPin("CV", DataType::Integer);
    setTitle("CTUD [PV: 10]");
    setProperty("preset", 10);
    setBackgroundColor(QColor(239, 108, 0));
}

void CtudNode::setPresetValue(int32_t pv)
{
    setProperty("preset", pv);
    setTitle(QString("CTUD [PV: %1]").arg(pv));
}

int32_t CtudNode::presetValue() const
{
    return getProperty("preset").toInt();
}

bool CtudNode::autoReset() const
{
    return getProperty("auto_reset").toBool();
}

void CtudNode::setAutoReset(bool ar)
{
    setProperty("auto_reset", ar);
}

// =============================================================================
// Float Arithmetic Operations
// =============================================================================

AddNode::AddNode(QGraphicsItem* parent)
    : NodeBase("ADD", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("ADD (+)");
    setBackgroundColor(QColor(0, 150, 136)); // Teal
}

SubtractNode::SubtractNode(QGraphicsItem* parent)
    : NodeBase("SUBTRACT", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("SUB (-)");
    setBackgroundColor(QColor(0, 150, 136));
}

MultiplyNode::MultiplyNode(QGraphicsItem* parent)
    : NodeBase("MULTIPLY", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("MUL (*)");
    setBackgroundColor(QColor(0, 150, 136));
}

DivideNode::DivideNode(QGraphicsItem* parent)
    : NodeBase("DIVIDE", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("DIV (/)");
    setBackgroundColor(QColor(0, 150, 136));
}

NegNode::NegNode(QGraphicsItem* parent)
    : NodeBase("NEG", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("NEG (-x)");
    setBackgroundColor(QColor(0, 150, 136));
}

AbsNode::AbsNode(QGraphicsItem* parent)
    : NodeBase("ABS", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("ABS (|x|)");
    setBackgroundColor(QColor(0, 150, 136));
}

MinNode::MinNode(QGraphicsItem* parent)
    : NodeBase("MIN", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("MIN");
    setBackgroundColor(QColor(0, 150, 136));
}

MaxNode::MaxNode(QGraphicsItem* parent)
    : NodeBase("MAX", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("MAX");
    setBackgroundColor(QColor(0, 150, 136));
}

ClampNode::ClampNode(QGraphicsItem* parent)
    : NodeBase("CLAMP", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("Min", DataType::Float);
    addInputPin("Max", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("CLAMP");
    setProperty("min_val", 0.0);
    setProperty("max_val", 100.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double ClampNode::minVal() const
{
    QVariant v = getProperty("min_val");
    return v.isValid() ? v.toDouble() : 0.0;
}

void ClampNode::setMinVal(double val)
{
    setProperty("min_val", val);
}

double ClampNode::maxVal() const
{
    QVariant v = getProperty("max_val");
    return v.isValid() ? v.toDouble() : 100.0;
}

void ClampNode::setMaxVal(double val)
{
    setProperty("max_val", val);
}

ScaleNode::ScaleNode(QGraphicsItem* parent)
    : NodeBase("SCALE", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("InMin", DataType::Float);
    addInputPin("InMax", DataType::Float);
    addInputPin("OutMin", DataType::Float);
    addInputPin("OutMax", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("SCALE");
    setProperty("in_min", 0.0);
    setProperty("in_max", 100.0);
    setProperty("out_min", 0.0);
    setProperty("out_max", 1000.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double ScaleNode::inMin() const
{
    QVariant v = getProperty("in_min");
    return v.isValid() ? v.toDouble() : 0.0;
}

void ScaleNode::setInMin(double val)
{
    setProperty("in_min", val);
}

double ScaleNode::inMax() const
{
    QVariant v = getProperty("in_max");
    return v.isValid() ? v.toDouble() : 100.0;
}

void ScaleNode::setInMax(double val)
{
    setProperty("in_max", val);
}

double ScaleNode::outMin() const
{
    QVariant v = getProperty("out_min");
    return v.isValid() ? v.toDouble() : 0.0;
}

void ScaleNode::setOutMin(double val)
{
    setProperty("out_min", val);
}

double ScaleNode::outMax() const
{
    QVariant v = getProperty("out_max");
    return v.isValid() ? v.toDouble() : 1000.0;
}

void ScaleNode::setOutMax(double val)
{
    setProperty("out_max", val);
}

// =============================================================================
// Trigonometric & Algebraic Functions
// =============================================================================

SqrtNode::SqrtNode(QGraphicsItem* parent)
    : NodeBase("SQRT", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("SQRT (√x)");
    setBackgroundColor(QColor(0, 150, 136));
}

SinNode::SinNode(QGraphicsItem* parent)
    : NodeBase("SIN", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("SIN");
    setBackgroundColor(QColor(0, 150, 136));
}

CosNode::CosNode(QGraphicsItem* parent)
    : NodeBase("COS", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("COS");
    setBackgroundColor(QColor(0, 150, 136));
}

TanNode::TanNode(QGraphicsItem* parent)
    : NodeBase("TAN", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("TAN");
    setBackgroundColor(QColor(0, 150, 136));
}

AsinNode::AsinNode(QGraphicsItem* parent)
    : NodeBase("ASIN", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("ASIN");
    setBackgroundColor(QColor(0, 150, 136));
}

AcosNode::AcosNode(QGraphicsItem* parent)
    : NodeBase("ACOS", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("ACOS");
    setBackgroundColor(QColor(0, 150, 136));
}

AtanNode::AtanNode(QGraphicsItem* parent)
    : NodeBase("ATAN", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("ATAN");
    setBackgroundColor(QColor(0, 150, 136));
}

Atan2Node::Atan2Node(QGraphicsItem* parent)
    : NodeBase("ATAN2", parent)
{
    addInputPin("A", DataType::Float); // Y
    addInputPin("B", DataType::Float); // X
    addOutputPin("Out", DataType::Float);
    setTitle("ATAN2 (y, x)");
    setBackgroundColor(QColor(0, 150, 136));
}

PowNode::PowNode(QGraphicsItem* parent)
    : NodeBase("POW", parent)
{
    addInputPin("A", DataType::Float); // Base
    addInputPin("B", DataType::Float); // Exponent
    addOutputPin("Out", DataType::Float);
    setTitle("POW (xʸ)");
    setBackgroundColor(QColor(0, 150, 136));
}

ExpNode::ExpNode(QGraphicsItem* parent)
    : NodeBase("EXP", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("EXP (eˣ)");
    setBackgroundColor(QColor(0, 150, 136));
}

LogNode::LogNode(QGraphicsItem* parent)
    : NodeBase("LOG", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("LN (ln x)");
    setBackgroundColor(QColor(0, 150, 136));
}

Log10Node::Log10Node(QGraphicsItem* parent)
    : NodeBase("LOG10", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("LOG10 (log₁₀ x)");
    setBackgroundColor(QColor(0, 150, 136));
}

FmaNode::FmaNode(QGraphicsItem* parent)
    : NodeBase("FMA", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addInputPin("C", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("FMA (A*B+C)");
    setBackgroundColor(QColor(0, 150, 136));
}

FmsNode::FmsNode(QGraphicsItem* parent)
    : NodeBase("FMS", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addInputPin("C", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("FMS (C-A*B)");
    setBackgroundColor(QColor(0, 150, 136));
}

// =============================================================================
// Comparators (Float -> Bool)
// =============================================================================

CmpGtNode::CmpGtNode(QGraphicsItem* parent)
    : NodeBase("CMP_GT", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle("> GT");
    setBackgroundColor(QColor(92, 107, 115));
}

CmpLtNode::CmpLtNode(QGraphicsItem* parent)
    : NodeBase("CMP_LT", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle("< LT");
    setBackgroundColor(QColor(92, 107, 115));
}

CmpGeNode::CmpGeNode(QGraphicsItem* parent)
    : NodeBase("CMP_GE", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle(">= GE");
    setBackgroundColor(QColor(92, 107, 115));
}

CmpLeNode::CmpLeNode(QGraphicsItem* parent)
    : NodeBase("CMP_LE", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle("<= LE");
    setBackgroundColor(QColor(92, 107, 115));
}

CmpEqNode::CmpEqNode(QGraphicsItem* parent)
    : NodeBase("CMP_EQ", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle("== EQ");
    setBackgroundColor(QColor(92, 107, 115));
}

CmpNeNode::CmpNeNode(QGraphicsItem* parent)
    : NodeBase("CMP_NE", parent)
{
    addInputPin("A", DataType::Float);
    addInputPin("B", DataType::Float);
    addOutputPin("Out", DataType::Boolean);
    setTitle("!= NE");
    setBackgroundColor(QColor(92, 107, 115));
}

// =============================================================================
// Protection & Control Relays
// =============================================================================

PidNode::PidNode(QGraphicsItem* parent)
    : NodeBase("PID", parent)
{
    addInputPin("SP", DataType::Float);
    addInputPin("PV", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("PID Loop");
    setProperty("kp", 1.0);
    setProperty("ki", 0.1);
    setProperty("kd", 0.05);
    setProperty("sample_time_ms", 100);
    setProperty("min_output", 0.0);
    setProperty("max_output", 100.0);
    setBackgroundColor(QColor(0, 150, 136)); // Teal (DSP)
}

double PidNode::kp() const
{
    QVariant v = getProperty("kp");
    return v.isValid() ? v.toDouble() : 1.0;
}

void PidNode::setKp(double val)
{
    setProperty("kp", val);
}

double PidNode::ki() const
{
    QVariant v = getProperty("ki");
    return v.isValid() ? v.toDouble() : 0.1;
}

void PidNode::setKi(double val)
{
    setProperty("ki", val);
}

double PidNode::kd() const
{
    QVariant v = getProperty("kd");
    return v.isValid() ? v.toDouble() : 0.05;
}

void PidNode::setKd(double val)
{
    setProperty("kd", val);
}

int PidNode::sampleTimeMs() const
{
    QVariant v = getProperty("sample_time_ms");
    return v.isValid() ? v.toInt() : 100;
}

void PidNode::setSampleTimeMs(int ms)
{
    setProperty("sample_time_ms", ms);
}

double PidNode::minOutput() const
{
    QVariant v = getProperty("min_output");
    return v.isValid() ? v.toDouble() : 0.0;
}

void PidNode::setMinOutput(double val)
{
    setProperty("min_output", val);
}

double PidNode::maxOutput() const
{
    QVariant v = getProperty("max_output");
    return v.isValid() ? v.toDouble() : 100.0;
}

void PidNode::setMaxOutput(double val)
{
    setProperty("max_output", val);
}

OvercurrentNode::OvercurrentNode(QGraphicsItem* parent)
    : NodeBase("OVERCURRENT_51", parent)
{
    addInputPin("Current", DataType::Complex);
    addInputPin("Enable", DataType::Boolean);
    addOutputPin("Trip", DataType::Boolean);
    setTitle("51 Overcurrent");
    setProperty("pickup", 1.0);
    setProperty("time_dial", 1.0);
    setProperty("curve_type", "IEC Very Inverse");
    setProperty("param_a", 13.5);
    setProperty("param_b", 0.0);
    setProperty("param_p", 1.0);
    setProperty("reset_time_s", 0.0);
    setBackgroundColor(QColor(198, 40, 40));
}

double OvercurrentNode::pickup() const
{
    QVariant v = getProperty("pickup");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setPickup(double val)
{
    setProperty("pickup", val);
}

double OvercurrentNode::timeDial() const
{
    QVariant v = getProperty("time_dial");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setTimeDial(double val)
{
    setProperty("time_dial", val);
}

QString OvercurrentNode::curveType() const
{
    QVariant v = getProperty("curve_type");
    return v.isValid() ? v.toString() : "IEC Very Inverse";
}

void OvercurrentNode::setCurveType(const QString& curve)
{
    setProperty("curve_type", curve);
}

double OvercurrentNode::paramA() const
{
    QVariant v = getProperty("param_a");
    return v.isValid() ? v.toDouble() : 13.5;
}

void OvercurrentNode::setParamA(double val)
{
    setProperty("param_a", val);
}

double OvercurrentNode::paramB() const
{
    QVariant v = getProperty("param_b");
    return v.isValid() ? v.toDouble() : 0.0;
}

void OvercurrentNode::setParamB(double val)
{
    setProperty("param_b", val);
}

double OvercurrentNode::paramP() const
{
    QVariant v = getProperty("param_p");
    return v.isValid() ? v.toDouble() : 1.0;
}

void OvercurrentNode::setParamP(double val)
{
    setProperty("param_p", val);
}

double OvercurrentNode::resetTimeS() const
{
    QVariant v = getProperty("reset_time_s");
    return v.isValid() ? v.toDouble() : 0.0;
}

void OvercurrentNode::setResetTimeS(double val)
{
    setProperty("reset_time_s", val);
}

Phasor1PNode::Phasor1PNode(QGraphicsItem* parent)
    : NodeBase("PHASOR_1P", parent)
{
    addInputPin("Sample", DataType::Float);
    addInputPin("Sync", DataType::Complex);
    addInputPin("Freq", DataType::Float);
    addOutputPin("Phasor", DataType::Complex);
    setTitle("Phasor 1P");
    setProperty("samples_per_cycle", 16);
    setProperty("self_sync", false);
    setBackgroundColor(QColor(198, 40, 40));
}

int Phasor1PNode::samplesPerCycle() const
{
    QVariant v = getProperty("samples_per_cycle");
    return v.isValid() ? v.toInt() : 16;
}

void Phasor1PNode::setSamplesPerCycle(int spc)
{
    setProperty("samples_per_cycle", spc);
}

bool Phasor1PNode::selfSync() const
{
    QVariant v = getProperty("self_sync");
    return v.isValid() ? v.toBool() : false;
}

void Phasor1PNode::setSelfSync(bool self)
{
    setProperty("self_sync", self);
}

Phasor3PNode::Phasor3PNode(QGraphicsItem* parent)
    : NodeBase("PHASOR_3P", parent)
{
    addInputPin("Sa", DataType::Float);
    addInputPin("Sb", DataType::Float);
    addInputPin("Sc", DataType::Float);
    addInputPin("Sync", DataType::Complex);
    addInputPin("Freq", DataType::Float);
    addOutputPin("Pa", DataType::Complex);
    addOutputPin("Pb", DataType::Complex);
    addOutputPin("Pc", DataType::Complex);
    setTitle("Phasor 3P");
    setProperty("samples_per_cycle", 16);
    setProperty("self_sync", false);
    setBackgroundColor(QColor(198, 40, 40));
}

int Phasor3PNode::samplesPerCycle() const
{
    QVariant v = getProperty("samples_per_cycle");
    return v.isValid() ? v.toInt() : 16;
}

void Phasor3PNode::setSamplesPerCycle(int spc)
{
    setProperty("samples_per_cycle", spc);
}

bool Phasor3PNode::selfSync() const
{
    QVariant v = getProperty("self_sync");
    return v.isValid() ? v.toBool() : false;
}

void Phasor3PNode::setSelfSync(bool self)
{
    setProperty("self_sync", self);
}

FreqEstNode::FreqEstNode(QGraphicsItem* parent)
    : NodeBase("FREQ_EST", parent)
{
    addInputPin("Sample", DataType::Float);
    addOutputPin("Freq", DataType::Float);
    addOutputPin("Lock", DataType::Boolean);
    setTitle("81 Frequency");
    setProperty("nominal_freq_hz", 60.0);
    setProperty("hysteresis", 0.05);
    setProperty("min_freq_hz", 45.0);
    setProperty("max_freq_hz", 75.0);
    setProperty("filter_alpha", 0.1);
    setBackgroundColor(QColor(198, 40, 40));
}

double FreqEstNode::nominalFreqHz() const
{
    QVariant v = getProperty("nominal_freq_hz");
    return v.isValid() ? v.toDouble() : 60.0;
}

void FreqEstNode::setNominalFreqHz(double val)
{
    setProperty("nominal_freq_hz", val);
}

double FreqEstNode::hysteresis() const
{
    QVariant v = getProperty("hysteresis");
    return v.isValid() ? v.toDouble() : 0.05;
}

void FreqEstNode::setHysteresis(double val)
{
    setProperty("hysteresis", val);
}

double FreqEstNode::minFreqHz() const
{
    QVariant v = getProperty("min_freq_hz");
    return v.isValid() ? v.toDouble() : 45.0;
}

void FreqEstNode::setMinFreqHz(double val)
{
    setProperty("min_freq_hz", val);
}

double FreqEstNode::maxFreqHz() const
{
    QVariant v = getProperty("max_freq_hz");
    return v.isValid() ? v.toDouble() : 75.0;
}

void FreqEstNode::setMaxFreqHz(double val)
{
    setProperty("max_freq_hz", val);
}

double FreqEstNode::filterAlpha() const
{
    QVariant v = getProperty("filter_alpha");
    return v.isValid() ? v.toDouble() : 0.1;
}

void FreqEstNode::setFilterAlpha(double val)
{
    setProperty("filter_alpha", val);
}

SymCompNode::SymCompNode(QGraphicsItem* parent)
    : NodeBase("SYM_COMP", parent)
{
    addInputPin("Ia", DataType::Complex);
    addInputPin("Ib", DataType::Complex);
    addInputPin("Ic", DataType::Complex);
    addOutputPin("I1", DataType::Complex);
    addOutputPin("I2", DataType::Complex);
    addOutputPin("I0", DataType::Complex);
    setTitle("Sym Components");
    setBackgroundColor(QColor(198, 40, 40));
}

Diff87Node::Diff87Node(QGraphicsItem* parent)
    : NodeBase("DIFF_87", parent)
{
    setTitle("87 Differential");
    setProperty("input_count", 2);
    setProperty("o87p", 0.30);
    setProperty("slp1", 0.25);
    setProperty("irs1", 1.50);
    setProperty("slp2", 0.60);
    // Backwards-compat aliases
    setProperty("pickup", 0.30);
    setProperty("slope1", 0.25);
    setProperty("slope2", 0.60);
    setBackgroundColor(QColor(198, 40, 40));

    rebuildInputPins(2);
    addOutputPin("Trip", DataType::Boolean);
}

void Diff87Node::rebuildInputPins(int count)
{
    if (count < 2) count = 2;
    if (count > 30) count = 30;

    for (NodePin* pin : m_inputPins) {
        if (pin) {
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    }
    m_inputPins.clear();

    for (int k = 0; k < count; ++k) {
        QString pinName;
        if (k < 26) {
            pinName = QString(QChar('A' + k));
        } else {
            pinName = QString("In%1").arg(k);
        }
        addInputPin(pinName, DataType::Complex);
    }
}

int Diff87Node::inputCount() const
{
    QVariant v = getProperty("input_count");
    return v.isValid() ? v.toInt() : 2;
}

void Diff87Node::setInputCount(int count)
{
    if (count < 2) count = 2;
    if (count > 30) count = 30;
    if (inputCount() != count) {
        setProperty("input_count", count);
        rebuildInputPins(count);
    }
}

double Diff87Node::o87p() const
{
    QVariant v = getProperty("o87p");
    if (v.isValid()) return v.toDouble();
    v = getProperty("pickup");
    return v.isValid() ? v.toDouble() : 0.30;
}

void Diff87Node::setO87p(double val)
{
    setProperty("o87p", val);
    setProperty("pickup", val);
}

double Diff87Node::slp1() const
{
    QVariant v = getProperty("slp1");
    if (v.isValid()) return v.toDouble();
    v = getProperty("slope1");
    return v.isValid() ? v.toDouble() : 0.25;
}

void Diff87Node::setSlp1(double val)
{
    setProperty("slp1", val);
    setProperty("slope1", val);
}

double Diff87Node::irs1() const
{
    QVariant v = getProperty("irs1");
    return v.isValid() ? v.toDouble() : 1.50;
}

void Diff87Node::setIrs1(double val)
{
    setProperty("irs1", val);
}

double Diff87Node::slp2() const
{
    QVariant v = getProperty("slp2");
    if (v.isValid()) return v.toDouble();
    v = getProperty("slope2");
    return v.isValid() ? v.toDouble() : 0.60;
}

void Diff87Node::setSlp2(double val)
{
    setProperty("slp2", val);
    setProperty("slope2", val);
}

Dist21Node::Dist21Node(QGraphicsItem* parent)
    : NodeBase("DIST_21", parent)
{
    addInputPin("V", DataType::Complex);
    addInputPin("I", DataType::Complex);
    addInputPin("Offset_On", DataType::Boolean);
    addOutputPin("Trip", DataType::Boolean);
    setTitle("21 Distance Zone");
    setProperty("reach", 10.0);
    setProperty("line_angle", 75.0);
    setProperty("offset", 0.0);
    setProperty("offset_angle", 75.0);
    setProperty("prefault_v_threshold", 0.5);
    setProperty("prefault_duration_ms", 80);
    // Backwards-compat
    setProperty("angle", 75.0);
    setProperty("delay_ms", 80);
    setBackgroundColor(QColor(198, 40, 40));
}

double Dist21Node::reach() const
{
    QVariant v = getProperty("reach");
    return v.isValid() ? v.toDouble() : 10.0;
}

void Dist21Node::setReach(double val)
{
    setProperty("reach", val);
}

double Dist21Node::lineAngle() const
{
    QVariant v = getProperty("line_angle");
    if (v.isValid()) return v.toDouble();
    v = getProperty("angle");
    return v.isValid() ? v.toDouble() : 75.0;
}

void Dist21Node::setLineAngle(double val)
{
    setProperty("line_angle", val);
    setProperty("angle", val);
}

double Dist21Node::offset() const
{
    QVariant v = getProperty("offset");
    return v.isValid() ? v.toDouble() : 0.0;
}

void Dist21Node::setOffset(double val)
{
    setProperty("offset", val);
}

double Dist21Node::offsetAngle() const
{
    QVariant v = getProperty("offset_angle");
    return v.isValid() ? v.toDouble() : 75.0;
}

void Dist21Node::setOffsetAngle(double val)
{
    setProperty("offset_angle", val);
}

double Dist21Node::prefaultVThreshold() const
{
    QVariant v = getProperty("prefault_v_threshold");
    return v.isValid() ? v.toDouble() : 0.5;
}

void Dist21Node::setPrefaultVThreshold(double val)
{
    setProperty("prefault_v_threshold", val);
}

int Dist21Node::prefaultDurationMs() const
{
    QVariant v = getProperty("prefault_duration_ms");
    if (v.isValid()) return v.toInt();
    v = getProperty("delay_ms");
    return v.isValid() ? v.toInt() : 80;
}

void Dist21Node::setPrefaultDurationMs(int ms)
{
    setProperty("prefault_duration_ms", ms);
    setProperty("delay_ms", ms);
}

PhaseCompNode::PhaseCompNode(QGraphicsItem* parent)
    : NodeBase("PHASE_COMP", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addInputPin("C", DataType::Complex);
    addOutputPin("A", DataType::Complex);
    addOutputPin("B", DataType::Complex);
    addOutputPin("C", DataType::Complex);
    setTitle("87T Phase Comp");
    setProperty("compensation", 6);
    setBackgroundColor(QColor(198, 40, 40));
}

int PhaseCompNode::compensation() const
{
    QVariant v = getProperty("compensation");
    return v.isValid() ? v.toInt() : 6;
}

void PhaseCompNode::setCompensation(int comp)
{
    setProperty("compensation", comp);
}

// =============================================================================
// Complex Arithmetic Operations
// =============================================================================

CAddNode::CAddNode(QGraphicsItem* parent)
    : NodeBase("CADD", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    setTitle("C_ADD");
    setBackgroundColor(QColor(230, 81, 0));
}

CSubNode::CSubNode(QGraphicsItem* parent)
    : NodeBase("CSUB", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    setTitle("C_SUB");
    setBackgroundColor(QColor(230, 81, 0));
}

CMulNode::CMulNode(QGraphicsItem* parent)
    : NodeBase("CMUL", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    setTitle("C_MUL");
    setBackgroundColor(QColor(230, 81, 0));
}

CDivNode::CDivNode(QGraphicsItem* parent)
    : NodeBase("CDIV", parent)
{
    addInputPin("A", DataType::Complex);
    addInputPin("B", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    setTitle("C_DIV");
    setBackgroundColor(QColor(230, 81, 0));
}

// =============================================================================
// Phasor & Complex Conversions
// =============================================================================

Complex2PolarNode::Complex2PolarNode(QGraphicsItem* parent)
    : NodeBase("COMPLEX2POLAR", parent)
{
    addInputPin("In", DataType::Complex);
    addOutputPin("Mag", DataType::Float);
    addOutputPin("Ang", DataType::Float);
    setTitle("Complex -> Polar");
    setBackgroundColor(QColor(230, 81, 0));
}

Complex2RectNode::Complex2RectNode(QGraphicsItem* parent)
    : NodeBase("COMPLEX2RECT", parent)
{
    addInputPin("In", DataType::Complex);
    addOutputPin("Real", DataType::Float);
    addOutputPin("Imag", DataType::Float);
    setTitle("Complex -> Rect");
    setBackgroundColor(QColor(230, 81, 0));
}

Rect2ComplexNode::Rect2ComplexNode(QGraphicsItem* parent)
    : NodeBase("RECT2COMPLEX", parent)
{
    addInputPin("Real", DataType::Float);
    addInputPin("Imag", DataType::Float);
    addOutputPin("Out", DataType::Complex);
    setTitle("Rect -> Complex");
    setBackgroundColor(QColor(230, 81, 0));
}

Polar2ComplexNode::Polar2ComplexNode(QGraphicsItem* parent)
    : NodeBase("POLAR2COMPLEX", parent)
{
    addInputPin("Mag", DataType::Float);
    addInputPin("Ang", DataType::Float);
    addOutputPin("Out", DataType::Complex);
    setTitle("Polar -> Complex");
    setBackgroundColor(QColor(230, 81, 0));
}

Rect2PolarNode::Rect2PolarNode(QGraphicsItem* parent)
    : NodeBase("RECT2POLAR", parent)
{
    addInputPin("Real", DataType::Float);
    addInputPin("Imag", DataType::Float);
    addOutputPin("Mag", DataType::Float);
    addOutputPin("Ang", DataType::Float);
    setTitle("Rect -> Polar");
    setBackgroundColor(QColor(230, 81, 0));
}

Polar2RectNode::Polar2RectNode(QGraphicsItem* parent)
    : NodeBase("POLAR2RECT", parent)
{
    addInputPin("Mag", DataType::Float);
    addInputPin("Ang", DataType::Float);
    addOutputPin("Real", DataType::Float);
    addOutputPin("Imag", DataType::Float);
    setTitle("Polar -> Rect");
    setBackgroundColor(QColor(230, 81, 0));
}

PhasorShiftNode::PhasorShiftNode(QGraphicsItem* parent)
    : NodeBase("PHASOR_SHIFT", parent)
{
    addInputPin("Real", DataType::Float);
    addInputPin("Imag", DataType::Float);
    addInputPin("Delta", DataType::Float);
    addOutputPin("Real", DataType::Float);
    addOutputPin("Imag", DataType::Float);
    setTitle("Phasor Shift");
    setBackgroundColor(QColor(230, 81, 0));
}

// =============================================================================
// Serial Bus Elements
// =============================================================================

I2CNode::I2CNode(QGraphicsItem* parent)
    : NodeBase("I2C", parent)
{
    addInputPin("Trigger", DataType::Boolean);
    addOutputPin("Status", DataType::Boolean);
    addOutputPin("Data", DataType::Float);
    setTitle("I2C Master");
    setProperty("dev_addr", "0x48");
    setProperty("reg", 0);
    setProperty("speed", "100 kHz (Standard)");
    setProperty("poll_rate_ms", 100);
    setBackgroundColor(QColor(0, 137, 123)); // Dark Cyan
}

QString I2CNode::devAddr() const
{
    return getProperty("dev_addr").toString();
}

void I2CNode::setDevAddr(const QString& addr)
{
    setProperty("dev_addr", addr);
}

int I2CNode::reg() const
{
    return getProperty("reg").toInt();
}

void I2CNode::setReg(int r)
{
    setProperty("reg", r);
}

QString I2CNode::speed() const
{
    return getProperty("speed").toString();
}

void I2CNode::setSpeed(const QString& spd)
{
    setProperty("speed", spd);
}

int I2CNode::pollRateMs() const
{
    return getProperty("poll_rate_ms").toInt();
}

void I2CNode::setPollRateMs(int ms)
{
    setProperty("poll_rate_ms", ms);
}

SpiNode::SpiNode(QGraphicsItem* parent)
    : NodeBase("SPI", parent)
{
    addInputPin("Trigger", DataType::Boolean);
    addOutputPin("Status", DataType::Boolean);
    addOutputPin("Data", DataType::Float);
    setTitle("SPI Master");
    setProperty("cs_pin", 10);
    setProperty("speed", "4 MHz");
    setProperty("mode", 0);
    setProperty("poll_rate_ms", 0);
    setBackgroundColor(QColor(0, 137, 123));
}

int SpiNode::csPin() const
{
    return getProperty("cs_pin").toInt();
}

void SpiNode::setCsPin(int pin)
{
    setProperty("cs_pin", pin);
}

QString SpiNode::speed() const
{
    return getProperty("speed").toString();
}

void SpiNode::setSpeed(const QString& spd)
{
    setProperty("speed", spd);
}

int SpiNode::mode() const
{
    return getProperty("mode").toInt();
}

void SpiNode::setMode(int m)
{
    setProperty("mode", m);
}

int SpiNode::pollRateMs() const
{
    return getProperty("poll_rate_ms").toInt();
}

void SpiNode::setPollRateMs(int ms)
{
    setProperty("poll_rate_ms", ms);
}

// =============================================================================
// Digital Signal Processing (DSP) & Filters
// =============================================================================

LpfNode::LpfNode(QGraphicsItem* parent)
    : NodeBase("LPF", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Low-Pass Filter");
    setProperty("alpha", 0.2);
    setBackgroundColor(QColor(0, 150, 136));
}

double LpfNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.2;
}

void LpfNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

BiquadNode::BiquadNode(QGraphicsItem* parent)
    : NodeBase("BIQUAD", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Biquad IIR Filter");
    setProperty("b0", 0.25);
    setProperty("b1", 0.5);
    setProperty("b2", 0.25);
    setProperty("a1", 0.0);
    setProperty("a2", 0.0);
    setProperty("filter_type", "Lowpass");
    setBackgroundColor(QColor(0, 150, 136));
}

double BiquadNode::b0() const
{
    QVariant v = getProperty("b0");
    return v.isValid() ? v.toDouble() : 0.25;
}

void BiquadNode::setB0(double v)
{
    setProperty("b0", v);
}

double BiquadNode::b1() const
{
    QVariant v = getProperty("b1");
    return v.isValid() ? v.toDouble() : 0.5;
}

void BiquadNode::setB1(double v)
{
    setProperty("b1", v);
}

double BiquadNode::b2() const
{
    QVariant v = getProperty("b2");
    return v.isValid() ? v.toDouble() : 0.25;
}

void BiquadNode::setB2(double v)
{
    setProperty("b2", v);
}

double BiquadNode::a1() const
{
    QVariant v = getProperty("a1");
    return v.isValid() ? v.toDouble() : 0.0;
}

void BiquadNode::setA1(double v)
{
    setProperty("a1", v);
}

double BiquadNode::a2() const
{
    QVariant v = getProperty("a2");
    return v.isValid() ? v.toDouble() : 0.0;
}

void BiquadNode::setA2(double v)
{
    setProperty("a2", v);
}

QString BiquadNode::filterType() const
{
    return getProperty("filter_type").toString();
}

void BiquadNode::setFilterType(const QString& type)
{
    setProperty("filter_type", type);
}

// -----------------------------------------------------------------------------
// FirFilterNode
// -----------------------------------------------------------------------------

FirFilterNode::FirFilterNode(QGraphicsItem* parent)
    : NodeBase("FIR_FILTER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("FIR Filter");
    setProperty("taps", 16);
    setProperty("filter_type", "Lowpass");
    setProperty("cutoff_hz", 100.0);
    setProperty("cutoff2_hz", 200.0);
    setProperty("window_type", "Hamming");
    setBackgroundColor(QColor(0, 150, 136));
    designFilter(1000.0);
}

int FirFilterNode::taps() const
{
    QVariant v = getProperty("taps");
    int val = v.isValid() ? v.toInt() : 16;
    return qBound(2, val, 128);
}

void FirFilterNode::setTaps(int count)
{
    setProperty("taps", qBound(2, count, 128));
}

QString FirFilterNode::coefficients() const
{
    return getProperty("coefficients").toString();
}

void FirFilterNode::setCoefficients(const QString& coeffs)
{
    setProperty("coefficients", coeffs);
}

QVector<double> FirFilterNode::parsedCoefficients() const
{
    QVector<double> result;
    QString s = coefficients();
    const QStringList parts = s.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
    for (const QString& p : parts) {
        bool ok = false;
        double val = p.toDouble(&ok);
        if (ok) result.append(val);
    }
    if (result.isEmpty()) {
        int n = taps();
        result.resize(n);
        double uniform = 1.0 / n;
        for (int i = 0; i < n; ++i) result[i] = uniform;
    }
    return result;
}

void FirFilterNode::setParsedCoefficients(const QVector<double>& coeffs)
{
    QStringList strList;
    strList.reserve(coeffs.size());
    for (double c : coeffs) {
        strList.append(QString::number(c, 'g', 6));
    }
    setCoefficients(strList.join(", "));
    setTaps(coeffs.size());
}

QString FirFilterNode::filterType() const
{
    return getProperty("filter_type").toString();
}

void FirFilterNode::setFilterType(const QString& type)
{
    setProperty("filter_type", type);
}

double FirFilterNode::cutoffHz() const
{
    QVariant v = getProperty("cutoff_hz");
    return v.isValid() ? v.toDouble() : 100.0;
}

void FirFilterNode::setCutoffHz(double hz)
{
    setProperty("cutoff_hz", hz);
}

double FirFilterNode::cutoff2Hz() const
{
    QVariant v = getProperty("cutoff2_hz");
    return v.isValid() ? v.toDouble() : 200.0;
}

void FirFilterNode::setCutoff2Hz(double hz)
{
    setProperty("cutoff2_hz", hz);
}

QString FirFilterNode::windowType() const
{
    return getProperty("window_type").toString();
}

void FirFilterNode::setWindowType(const QString& win)
{
    setProperty("window_type", win);
}

void FirFilterNode::designFilter(double sampleRateHz)
{
    if (sampleRateHz <= 0.0) sampleRateHz = 1000.0;
    int N = taps();
    if (N < 2) N = 2;
    if (N > 128) N = 128;

    QString fType = filterType().toLower();
    QString wType = windowType().toLower();

    // Highpass and Bandstop symmetric FIR filters mathematically require an odd number of taps (Type I)
    // to avoid an inherent zero at Nyquist.
    if ((fType.contains("high") || fType.contains("stop") || fType.contains("notch")) && (N % 2 == 0)) {
        if (N < 127) N += 1;
        else N -= 1;
        setTaps(N);
    }

    QVector<double> h(N, 0.0);

    if (fType.contains("moving") || fType.contains("average")) {
        double val = 1.0 / N;
        for (int i = 0; i < N; ++i) h[i] = val;
        setParsedCoefficients(h);
        return;
    }

    double fc1 = qBound(0.001, cutoffHz() / sampleRateHz, 0.499);
    double fc2 = qBound(0.001, cutoff2Hz() / sampleRateHz, 0.499);
    if (fc2 < fc1) std::swap(fc1, fc2);

    double M = (N - 1) / 2.0;
    constexpr double PI = 3.14159265358979323846;

    auto sinc = [PI](double x) -> double {
        if (std::abs(x) < 1e-9) return 1.0;
        return std::sin(PI * x) / (PI * x);
    };

    // Lowpass prototype or combination
    for (int n = 0; n < N; ++n) {
        double nm = n - M;
        if (fType.contains("high")) {
            // Highpass = delta[n-M] - Lowpass(fc1)
            double lp = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            double delta = (std::abs(nm) < 1e-9) ? 1.0 : 0.0;
            h[n] = delta - lp;
        } else if (fType.contains("bandpass") || fType.contains("band-pass")) {
            // Bandpass = Lowpass(fc2) - Lowpass(fc1)
            double lp2 = 2.0 * fc2 * sinc(2.0 * fc2 * nm);
            double lp1 = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            h[n] = lp2 - lp1;
        } else if (fType.contains("stop") || fType.contains("notch")) {
            // Bandstop = delta[n-M] - (Lowpass(fc2) - Lowpass(fc1))
            double lp2 = 2.0 * fc2 * sinc(2.0 * fc2 * nm);
            double lp1 = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
            double delta = (std::abs(nm) < 1e-9) ? 1.0 : 0.0;
            h[n] = delta - (lp2 - lp1);
        } else {
            // Default: Lowpass
            h[n] = 2.0 * fc1 * sinc(2.0 * fc1 * nm);
        }

        // Apply Window
        double w = 1.0;
        if (wType.contains("hann")) {
            w = 0.5 - 0.5 * std::cos(2.0 * PI * n / (N - 1));
        } else if (wType.contains("blackman")) {
            w = 0.42 - 0.5 * std::cos(2.0 * PI * n / (N - 1)) + 0.08 * std::cos(4.0 * PI * n / (N - 1));
        } else if (wType.contains("rect")) {
            w = 1.0;
        } else {
            // Default: Hamming
            w = 0.54 - 0.46 * std::cos(2.0 * PI * n / (N - 1));
        }
        h[n] *= w;
    }

    // Normalization
    if (fType.contains("high")) {
        // Normalize gain at Nyquist (frequency = pi, where (-1)^n)
        double sumNyquist = 0.0;
        for (int n = 0; n < N; ++n) {
            sumNyquist += h[n] * ((n % 2 == 0) ? 1.0 : -1.0);
        }
        if (std::abs(sumNyquist) > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= sumNyquist;
        }
    } else if (fType.contains("bandpass") || fType.contains("band-pass")) {
        // Normalize peak gain at center frequency (fc1 + fc2) / 2
        double centerFreq = (fc1 + fc2) / 2.0;
        double realSum = 0.0, imagSum = 0.0;
        for (int n = 0; n < N; ++n) {
            double angle = 2.0 * PI * centerFreq * n;
            realSum += h[n] * std::cos(angle);
            imagSum -= h[n] * std::sin(angle);
        }
        double mag = std::sqrt(realSum * realSum + imagSum * imagSum);
        if (mag > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= mag;
        }
    } else {
        // Lowpass or Bandstop: Normalize DC gain (sum = 1.0)
        double sum = 0.0;
        for (double v : h) sum += v;
        if (std::abs(sum) > 1e-6) {
            for (int n = 0; n < N; ++n) h[n] /= sum;
        }
    }

    setParsedCoefficients(h);
}

MovingAvgNode::MovingAvgNode(QGraphicsItem* parent)
    : NodeBase("MOVING_AVG", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Moving Average");
    setProperty("window_size", 8);
    setBackgroundColor(QColor(0, 150, 136));
}

int MovingAvgNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 8;
}

void MovingAvgNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

RateLimiterNode::RateLimiterNode(QGraphicsItem* parent)
    : NodeBase("RATE_LIMITER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Rate Limiter");
    setProperty("rising_rate", 10.0);
    setProperty("falling_rate", 10.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double RateLimiterNode::risingRate() const
{
    QVariant v = getProperty("rising_rate");
    return v.isValid() ? v.toDouble() : 10.0;
}

void RateLimiterNode::setRisingRate(double r)
{
    setProperty("rising_rate", r);
}

double RateLimiterNode::fallingRate() const
{
    QVariant v = getProperty("falling_rate");
    return v.isValid() ? v.toDouble() : 10.0;
}

void RateLimiterNode::setFallingRate(double r)
{
    setProperty("falling_rate", r);
}

DeadbandNode::DeadbandNode(QGraphicsItem* parent)
    : NodeBase("DEADBAND", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Deadband");
    setProperty("threshold", 1.0);
    setProperty("center", 0.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double DeadbandNode::threshold() const
{
    QVariant v = getProperty("threshold");
    return v.isValid() ? v.toDouble() : 1.0;
}

void DeadbandNode::setThreshold(double t)
{
    setProperty("threshold", t);
}

double DeadbandNode::center() const
{
    QVariant v = getProperty("center");
    return v.isValid() ? v.toDouble() : 0.0;
}

void DeadbandNode::setCenter(double c)
{
    setProperty("center", c);
}

WashoutNode::WashoutNode(QGraphicsItem* parent)
    : NodeBase("WASHOUT", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Washout Filter");
    setProperty("alpha", 0.95);
    setBackgroundColor(QColor(0, 150, 136));
}

double WashoutNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.95;
}

void WashoutNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

PeakDetectorNode::PeakDetectorNode(QGraphicsItem* parent)
    : NodeBase("PEAK_DETECTOR", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Peak Detector");
    setProperty("decay_rate", 0.995);
    setBackgroundColor(QColor(0, 150, 136));
}

double PeakDetectorNode::decayRate() const
{
    QVariant v = getProperty("decay_rate");
    return v.isValid() ? v.toDouble() : 0.995;
}

void PeakDetectorNode::setDecayRate(double d)
{
    setProperty("decay_rate", d);
}

RmsNode::RmsNode(QGraphicsItem* parent)
    : NodeBase("RMS", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("True RMS Meter");
    setProperty("window_size", 16);
    setBackgroundColor(QColor(0, 150, 136));
}

int RmsNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 16;
}

void RmsNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

// =============================================================================
// Advanced DSP & Filtering
// =============================================================================

MedianFilterNode::MedianFilterNode(QGraphicsItem* parent)
    : NodeBase("MEDIAN_FILTER", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Median Filter");
    setProperty("window_size", 5);
    setBackgroundColor(QColor(0, 150, 136));
}

int MedianFilterNode::windowSize() const
{
    QVariant v = getProperty("window_size");
    return v.isValid() ? v.toInt() : 5;
}

void MedianFilterNode::setWindowSize(int size)
{
    setProperty("window_size", size);
}

DerivativeNode::DerivativeNode(QGraphicsItem* parent)
    : NodeBase("DERIVATIVE", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("Derivative");
    setProperty("alpha", 0.8);
    setProperty("gain", 1.0);
    setBackgroundColor(QColor(0, 150, 136));
}

double DerivativeNode::alpha() const
{
    QVariant v = getProperty("alpha");
    return v.isValid() ? v.toDouble() : 0.8;
}

void DerivativeNode::setAlpha(double a)
{
    setProperty("alpha", a);
}

double DerivativeNode::gain() const
{
    QVariant v = getProperty("gain");
    return v.isValid() ? v.toDouble() : 1.0;
}

void DerivativeNode::setGain(double g)
{
    setProperty("gain", g);
}

ZeroCrossingNode::ZeroCrossingNode(QGraphicsItem* parent)
    : NodeBase("ZERO_CROSSING", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Freq", DataType::Float);
    setTitle("Zero Crossing");
    setProperty("hysteresis", 0.05);
    setBackgroundColor(QColor(0, 150, 136));
}

double ZeroCrossingNode::hysteresis() const
{
    QVariant v = getProperty("hysteresis");
    return v.isValid() ? v.toDouble() : 0.05;
}

void ZeroCrossingNode::setHysteresis(double h)
{
    setProperty("hysteresis", h);
}

// =============================================================================
// Data Processing Elements
// =============================================================================

Lut1DNode::Lut1DNode(QGraphicsItem* parent)
    : NodeBase("LUT_1D", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("1D Lookup Table");
    setProperty("points", "0:0, 100:100");
    setBackgroundColor(QColor(69, 90, 100));
}

QString Lut1DNode::points() const
{
    QVariant v = getProperty("points");
    return v.isValid() ? v.toString() : QString("0:0, 100:100");
}

void Lut1DNode::setPoints(const QString& pts)
{
    setProperty("points", pts);
}

TotalizerNode::TotalizerNode(QGraphicsItem* parent)
    : NodeBase("TOTALIZER", parent)
{
    addInputPin("Rate", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Total", DataType::Float);
    setTitle("Totalizer");
    setProperty("time_base", 60.0);
    setProperty("time_base_sec", 60.0);
    setProperty("scale", 1.0);
    setProperty("scale_factor", 1.0);
    setProperty("max_limit", 0.0);
    setBackgroundColor(QColor(69, 90, 100));
}

double TotalizerNode::timeBase() const
{
    QVariant v = getProperty("time_base_sec");
    if (!v.isValid()) v = getProperty("time_base");
    return v.isValid() ? v.toDouble() : 60.0;
}

void TotalizerNode::setTimeBase(double tb)
{
    setProperty("time_base", tb);
    setProperty("time_base_sec", tb);
}

double TotalizerNode::scale() const
{
    QVariant v = getProperty("scale_factor");
    if (!v.isValid()) v = getProperty("scale");
    return v.isValid() ? v.toDouble() : 1.0;
}

void TotalizerNode::setScale(double s)
{
    setProperty("scale", s);
    setProperty("scale_factor", s);
}

double TotalizerNode::maxLimit() const
{
    QVariant v = getProperty("max_limit");
    return v.isValid() ? v.toDouble() : 0.0;
}

void TotalizerNode::setMaxLimit(double lim)
{
    setProperty("max_limit", lim);
}

MinMaxHoldNode::MinMaxHoldNode(QGraphicsItem* parent)
    : NodeBase("MIN_MAX_HOLD", parent)
{
    addInputPin("In", DataType::Float);
    addInputPin("Reset", DataType::Boolean);
    addOutputPin("Out", DataType::Float);
    setTitle("Min/Max Hold");
    setProperty("mode", 0);
    setBackgroundColor(QColor(69, 90, 100));
}

int MinMaxHoldNode::mode() const
{
    QVariant v = getProperty("mode");
    return v.isValid() ? v.toInt() : 0;
}

void MinMaxHoldNode::setMode(int m)
{
    setProperty("mode", m);
}

TagNode::TagNode(DataType dataType, const QString& typeName, QGraphicsItem* parent)
    : NodeBase(typeName, parent)
{
    setProperty("tag_name", "TAG_1");
    setProperty("direction", "receive");
    setProperty("data_type", static_cast<int>(dataType));

    if (dataType == DataType::Boolean) {
        setBackgroundColor(QColor(126, 87, 194));
    } else if (dataType == DataType::Integer) {
        setBackgroundColor(QColor(0, 137, 123));
    } else if (dataType == DataType::Complex) {
        setBackgroundColor(QColor(156, 39, 176));
    } else {
        setBackgroundColor(QColor(251, 140, 0));
    }

    updateAppearance();
}

QString TagNode::tagName() const
{
    return getProperty("tag_name").toString();
}

void TagNode::setTagName(const QString& name)
{
    setProperty("tag_name", name);
    updateAppearance();
}

QString TagNode::direction() const
{
    return getProperty("direction").toString().toLower();
}

void TagNode::setDirection(const QString& dir)
{
    setProperty("direction", dir.toLower());
    updateAppearance();
}

DataType TagNode::tagDataType() const
{
    return static_cast<DataType>(getProperty("data_type").toInt());
}

void TagNode::setTagDataType(DataType dt)
{
    setProperty("data_type", static_cast<int>(dt));
    if (dt == DataType::Boolean) {
        setBackgroundColor(QColor(126, 87, 194));
    } else if (dt == DataType::Integer) {
        setBackgroundColor(QColor(0, 137, 123));
    } else if (dt == DataType::Complex) {
        setBackgroundColor(QColor(156, 39, 176));
    } else {
        setBackgroundColor(QColor(251, 140, 0));
    }
    updateAppearance();
}

void TagNode::updateAppearance()
{
    QString name = tagName();
    if (name.isEmpty()) name = "UNNAMED";
    QString dir = direction();
    DataType dt = tagDataType();

    if (dir == "send") {
        if (inputPins().isEmpty() || !outputPins().isEmpty()) {
            clearPins();
            addInputPin("In", dt);
        } else if (!inputPins().isEmpty()) {
            inputPins().first()->setDataType(dt);
        }
        setTitle(QString("[%1 >>]").arg(name));
    } else { // receive
        if (outputPins().isEmpty() || !inputPins().isEmpty()) {
            clearPins();
            addOutputPin("Out", dt);
        } else if (!outputPins().isEmpty()) {
            outputPins().first()->setDataType(dt);
        }
        setTitle(QString("[>> %1]").arg(name));
    }
}

void TagNode::syncConfiguration()
{
    updateAppearance();
}

QList<TagNode::TagTargetInfo> TagNode::findMatchingReceivers() const
{
    QList<TagTargetInfo> result;
    QString myName = tagName().trimmed();
    if (myName.isEmpty()) return result;

    auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene());
    ProjectModel* pm = ngScene ? ngScene->projectModel() : nullptr;
    if (!pm && graph()) {
        pm = qobject_cast<ProjectModel*>(graph()->parent());
    }

    QSet<TagNode*> visited;

    if (pm) {
        for (NodeGraph* g : pm->graphs()) {
            if (!g) continue;
            for (NodeBase* nb : g->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isReceiver() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, g->name() });
                        }
                    }
                }
            }
        }
        for (ModuleDefinition* m : pm->modules()) {
            if (!m || !m->graph()) continue;
            for (NodeBase* nb : m->graph()->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isReceiver() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, QString("Module: %1").arg(m->moduleName()) });
                        }
                    }
                }
            }
        }
    }

    if (scene()) {
        QString currentSheet = "Current Sheet";
        if (ngScene && pm) {
            for (NodeGraph* g : pm->graphs()) {
                if (g && g->nodes().contains(const_cast<TagNode*>(this))) {
                    currentSheet = g->name();
                    break;
                }
            }
        }
        for (QGraphicsItem* item : scene()->items()) {
            if (auto* other = qobject_cast<TagNode*>(item->toGraphicsObject())) {
                if (other != this && other->isReceiver() &&
                    other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                    if (!visited.contains(other)) {
                        visited.insert(other);
                        result.append({ other, currentSheet });
                    }
                }
            }
        }
    }

    return result;
}

QList<TagNode::TagTargetInfo> TagNode::findMatchingSenders() const
{
    QList<TagTargetInfo> result;
    QString myName = tagName().trimmed();
    if (myName.isEmpty()) return result;

    auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene());
    ProjectModel* pm = ngScene ? ngScene->projectModel() : nullptr;
    if (!pm && graph()) {
        pm = qobject_cast<ProjectModel*>(graph()->parent());
    }

    QSet<TagNode*> visited;

    if (pm) {
        for (NodeGraph* g : pm->graphs()) {
            if (!g) continue;
            for (NodeBase* nb : g->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isSender() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, g->name() });
                        }
                    }
                }
            }
        }
        for (ModuleDefinition* m : pm->modules()) {
            if (!m || !m->graph()) continue;
            for (NodeBase* nb : m->graph()->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isSender() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, QString("Module: %1").arg(m->moduleName()) });
                        }
                    }
                }
            }
        }
    }

    if (scene()) {
        QString currentSheet = "Current Sheet";
        if (ngScene && pm) {
            for (NodeGraph* g : pm->graphs()) {
                if (g && g->nodes().contains(const_cast<TagNode*>(this))) {
                    currentSheet = g->name();
                    break;
                }
            }
        }
        for (QGraphicsItem* item : scene()->items()) {
            if (auto* other = qobject_cast<TagNode*>(item->toGraphicsObject())) {
                if (other != this && other->isSender() &&
                    other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                    if (!visited.contains(other)) {
                        visited.insert(other);
                        result.append({ other, currentSheet });
                    }
                }
            }
        }
    }

    return result;
}

void TagNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    if (scene() && scene()->selectedItems().size() > 1) {
        NodeBase::contextMenuEvent(event);
        return;
    }

    setSelected(true);

    QMenu contextMenu;

    if (isSender()) {
        QList<TagTargetInfo> recs = findMatchingReceivers();
        if (recs.isEmpty()) {
            QAction* act = contextMenu.addAction(QString("Go to Receiver (No matching receivers for '%1')").arg(tagName()));
            act->setEnabled(false);
        } else if (recs.size() == 1) {
            TagTargetInfo r = recs.first();
            QAction* act = contextMenu.addAction(QString("Go to Receiver: %1 ('%2')").arg(tagName(), r.sheetName));
            connect(act, &QAction::triggered, this, [this, r]() {
                emit tagNavigationRequested(r.node);
            });
        } else {
            QMenu* sub = contextMenu.addMenu(QString("Go to Receiver (%1 locations)...").arg(recs.size()));
            for (const auto& r : recs) {
                QString text = QString("Sheet '%1' at (%2, %3)").arg(r.sheetName).arg(qRound(r.node->pos().x())).arg(qRound(r.node->pos().y()));
                QAction* act = sub->addAction(text);
                connect(act, &QAction::triggered, this, [this, r]() {
                    emit tagNavigationRequested(r.node);
                });
            }
        }
    } else { // Receiver
        QList<TagTargetInfo> senders = findMatchingSenders();
        if (senders.isEmpty()) {
            QAction* act = contextMenu.addAction(QString("Go to Publisher (No matching publisher for '%1')").arg(tagName()));
            act->setEnabled(false);
        } else if (senders.size() == 1) {
            TagTargetInfo s = senders.first();
            QAction* act = contextMenu.addAction(QString("Go to Publisher: %1 ('%2')").arg(tagName(), s.sheetName));
            connect(act, &QAction::triggered, this, [this, s]() {
                emit tagNavigationRequested(s.node);
            });
        } else {
            QMenu* sub = contextMenu.addMenu(QString("Go to Publisher (%1 found)...").arg(senders.size()));
            for (const auto& s : senders) {
                QString text = QString("Sheet '%1' at (%2, %3)").arg(s.sheetName).arg(qRound(s.node->pos().x())).arg(qRound(s.node->pos().y()));
                QAction* act = sub->addAction(text);
                connect(act, &QAction::triggered, this, [this, s]() {
                    emit tagNavigationRequested(s.node);
                });
            }
        }
    }

    contextMenu.addSeparator();

    QAction* toggleDirAct = contextMenu.addAction(isSender() ? "Switch to Receive (Subscriber)" : "Switch to Send (Publisher)");
    connect(toggleDirAct, &QAction::triggered, this, [this]() {
        setDirection(isSender() ? "receive" : "send");
    });

    contextMenu.addSeparator();

    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    contextMenu.addSeparator();
    QAction* deleteAction = contextMenu.addAction("Delete");
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");

    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(cutAction, &QAction::triggered, this, &NodeBase::cutRequested);
    connect(deleteAction, &QAction::triggered, this, &NodeBase::deleteRequested);
    connect(propertiesAction, &QAction::triggered, this, &NodeBase::propertiesRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}

void TagNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    if (isReceiver()) {
        QList<TagTargetInfo> senders = findMatchingSenders();
        if (!senders.isEmpty()) {
            emit tagNavigationRequested(senders.first().node);
            event->accept();
            return;
        }
    } else if (isSender()) {
        QList<TagTargetInfo> recs = findMatchingReceivers();
        if (recs.size() == 1) {
            emit tagNavigationRequested(recs.first().node);
            event->accept();
            return;
        }
    }
    NodeBase::mouseDoubleClickEvent(event);
}

BoolTagNode::BoolTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Boolean, "BoolTag", parent)
{
}

IntTagNode::IntTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Integer, "IntTag", parent)
{
}

FloatTagNode::FloatTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Float, "FloatTag", parent)
{
}

ComplexTagNode::ComplexTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Complex, "ComplexTag", parent)
{
}

// =============================================================================
// Visual Organization Elements (Regions)
// =============================================================================

RegionNode::RegionNode(QGraphicsItem* parent)
    : NodeBase("REGION", parent)
{
    setZValue(-10.0);
    setProperty("width", 320.0);
    setProperty("height", 200.0);
    setProperty("subtitle", QString("Region"));
    m_title = "Region";
    updateNodeSize();
}

QString RegionNode::subtitle() const
{
    QString sub = getProperty("subtitle").toString().trimmed();
    return sub.isEmpty() ? m_title : sub;
}

void RegionNode::setSubtitle(const QString& sub)
{
    QString clean = sub.trimmed().isEmpty() ? QString("Region") : sub.trimmed();
    setProperty("subtitle", clean);
    NodeBase::setTitle(clean);
}

void RegionNode::setTitle(const QString& title)
{
    QString clean = title.trimmed().isEmpty() ? QString("Region") : title.trimmed();
    setProperty("subtitle", clean);
    NodeBase::setTitle(clean);
}

qreal RegionNode::regionWidth() const
{
    return qMax(140.0, getProperty("width", 320.0).toDouble());
}

void RegionNode::setRegionWidth(qreal w)
{
    setProperty("width", qMax(140.0, w));
    updateNodeSize();
}

qreal RegionNode::regionHeight() const
{
    return qMax(100.0, getProperty("height", 200.0).toDouble());
}

void RegionNode::setRegionHeight(qreal h)
{
    setProperty("height", qMax(100.0, h));
    updateNodeSize();
}

void RegionNode::setRegionSize(qreal w, qreal h)
{
    setProperty("width", qMax(140.0, w));
    setProperty("height", qMax(100.0, h));
    updateNodeSize();
}

void RegionNode::syncConfiguration()
{
    QString sub = getProperty("subtitle").toString().trimmed();
    if (!sub.isEmpty() && sub != m_title) {
        m_title = sub;
    }
    updateNodeSize();
}

void RegionNode::updateNodeSize()
{
    QSizeF newSize(regionWidth(), regionHeight());
    if (m_nodeSize != newSize) {
        prepareGeometryChange();
        m_nodeSize = newSize;
        update();
    }
}

QRectF RegionNode::boundingRect() const
{
    return QRectF(0, 0, regionWidth(), regionHeight());
}

QPainterPath RegionNode::shape() const
{
    // Hollow shape: top header bar (28px), 6px perimeter border, and 18x18 bottom-right resize grip.
    // This allows clicks inside the region interior to pass through to inner circuit elements and wires.
    QRectF r = boundingRect();
    QPainterPath p;
    p.setFillRule(Qt::WindingFill);
    // Header bar
    p.addRect(QRectF(0, 0, r.width(), 28.0));
    // Left border
    p.addRect(QRectF(0, 28.0, 6.0, qMax(0.0, r.height() - 28.0)));
    // Right border
    p.addRect(QRectF(qMax(0.0, r.width() - 6.0), 28.0, 6.0, qMax(0.0, r.height() - 28.0)));
    // Bottom border
    p.addRect(QRectF(0, qMax(0.0, r.height() - 6.0), r.width(), 6.0));
    // Bottom-right resize grip
    p.addRect(QRectF(qMax(0.0, r.width() - 18.0), qMax(0.0, r.height() - 18.0), 18.0, 18.0));
    return p.simplified();
}

bool RegionNode::isInResizeGrip(const QPointF& localPos) const
{
    QRectF r = boundingRect();
    QRectF grip(r.width() - 18.0, r.height() - 18.0, 18.0, 18.0);
    return grip.contains(localPos);
}

void RegionNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)

    QRectF rect = boundingRect();
    const auto& theme = ThemeManager::instance()->currentTheme();

    painter->save();

    // Subtle translucent body fill
    QColor bodyFill = theme.surfaceVariantBg;
    bodyFill.setAlpha(theme.isDark ? 45 : 60);
    painter->setBrush(QBrush(bodyFill));

    QColor borderCol = isSelected() ? theme.primaryAccent : theme.borderColor;
    QPen borderPen(borderCol, isSelected() ? 2.0 : 1.5, isSelected() ? Qt::SolidLine : Qt::DashLine);
    painter->setPen(borderPen);
    painter->drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    // Header band for the top-left subtitle
    constexpr qreal headerH = 28.0;
    QRectF headerRect(1.0, 1.0, rect.width() - 2.0, headerH);
    QColor headerFill = theme.surfaceVariantBg;
    headerFill.setAlpha(theme.isDark ? 190 : 210);
    painter->setBrush(QBrush(headerFill));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(headerRect, 7, 7);

    // Subtle divider line below header
    painter->setPen(QPen(borderCol, 1.0));
    painter->drawLine(QPointF(1.0, headerH), QPointF(rect.width() - 1.0, headerH));

    // Top-left subtitle text
    painter->setPen(QPen(theme.textPrimary));
    painter->setFont(QFont("Segoe UI", 9, QFont::Bold));
    QRectF textRect(12.0, 0.0, rect.width() - 24.0, headerH);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, subtitle());

    // Bottom-right resize grip lines
    painter->setPen(QPen(theme.textSecondary, 1.2));
    qreal rx = rect.width() - 5.0;
    qreal ry = rect.height() - 5.0;
    painter->drawLine(QPointF(rx - 8.0, ry), QPointF(rx, ry - 8.0));
    painter->drawLine(QPointF(rx - 4.0, ry), QPointF(rx, ry - 4.0));

    painter->restore();
}

void RegionNode::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isInResizeGrip(event->pos())) {
        m_resizing = true;
        m_resizeStartMouseScene = event->scenePos();
        m_resizeStartSize = QSizeF(regionWidth(), regionHeight());
        setSelected(true);
        event->accept();
        return;
    }
    NodeBase::mousePressEvent(event);
}

void RegionNode::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing) {
        QPointF delta = event->scenePos() - m_resizeStartMouseScene;
        qreal newW = qMax(140.0, m_resizeStartSize.width() + delta.x());
        qreal newH = qMax(100.0, m_resizeStartSize.height() + delta.y());
        if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
            if (ngs->snapToGrid() && ngs->gridSize() > 0) {
                int gs = ngs->gridSize();
                newW = qRound(newW / gs) * gs;
                newH = qRound(newH / gs) * gs;
            }
        }
        setRegionSize(newW, newH);
        event->accept();
        return;
    }
    NodeBase::mouseMoveEvent(event);
}

void RegionNode::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_resizing && event->button() == Qt::LeftButton) {
        m_resizing = false;
        emit propertyChanged("width", regionWidth());
        emit propertyChanged("height", regionHeight());
        event->accept();
        return;
    }
    NodeBase::mouseReleaseEvent(event);
}

void RegionNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    bool ok = false;
    QString newSub = QInputDialog::getText(nullptr, "Edit Region Subtitle",
                                           "Region Subtitle:", QLineEdit::Normal,
                                           subtitle(), &ok);
    if (ok && !newSub.trimmed().isEmpty()) {
        setSubtitle(newSub.trimmed());
    }
    event->accept();
}

void RegionNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    setSelected(true);
    QMenu menu;
    QAction* editSubAct = menu.addAction("Edit Region Subtitle...");
    menu.addSeparator();
    QAction* deleteAct = menu.addAction("Delete Region");
    menu.addSeparator();
    QAction* propsAct = menu.addAction("Properties");

    QAction* chosen = menu.exec(event->screenPos());
    if (chosen == editSubAct) {
        bool ok = false;
        QString newSub = QInputDialog::getText(nullptr, "Edit Region Subtitle",
                                               "Region Subtitle:", QLineEdit::Normal,
                                               subtitle(), &ok);
        if (ok && !newSub.trimmed().isEmpty()) {
            setSubtitle(newSub.trimmed());
        }
    } else if (chosen == deleteAct) {
        emit deleteRequested();
    } else if (chosen == propsAct) {
        emit propertiesRequested();
    }
    event->accept();
}

