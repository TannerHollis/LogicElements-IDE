#include "stdafx.h"
#include "LogicNodes.h"
#include "../boards/BoardProfile.h"
#include "../nodes/NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>
#include <cmath>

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
    } else if (cleanAddr.startsWith("B", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Bool Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("F", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Float Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("AOUT", Qt::CaseInsensitive)) {
        cleanAddr = QString("Analog Out %1").arg(cleanAddr.mid(4).trimmed());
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
    setProperty("address", "%DIN0");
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
    setProperty("address", "%DOUT0");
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
    setProperty("address", "%AIN0");
    setProperty("mode", "raw");
    setProperty("raw_min", 0.0);
    setProperty("raw_max", 3.3); // volts: what the firmware of the boards supplies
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
    setProperty("address", QString("%AIN%1").arg(ch));
    updateAppearance();
}

QString AnalogInputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("%AIN%1").arg(channel());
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
        toolTipText += " [Unscaled]";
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
    setProperty("address", "%AOUT0");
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
    setProperty("address", QString("%AOUT%1").arg(ch));
    updateAppearance();
}

QString AnalogOutputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("%AOUT%1").arg(channel());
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

// Memory register implementations (BoolRegisterNode, IntRegisterNode, FloatRegisterNode, ComplexRegisterNode)
// are decomposed into LogicNodes_Registers.cpp.

// Constant node implementations (ConstantNode) are decomposed into LogicNodes_Constant.cpp.

// System and user-defined TagNode implementations (TagNode, BoolTagNode, IntTagNode, FloatTagNode, ComplexTagNode)
// are decomposed into LogicNodes_Tags.cpp.

// =============================================================================
// For the compiler
// =============================================================================

namespace {

/** The name of an element for the compiler */
QString compilerName(const NodeBase& node)
{
    return !node.nodeId().isEmpty() ? node.nodeId() : node.title();
}

/** The board pin of an I/O element: its address, or else the pin the board names like the element, or like its alias.
 *  Empty: none of them */
QString boardPin(const NodeBase& node, const BoardProfile& board)
{
    QString address = node.getProperty("address").toString().trimmed();
    if (address.isEmpty()) address = board.resolvePinAlias(compilerName(node));
    const QString alias = node.getProperty("alias").toString().trimmed();
    if (address.isEmpty() && !alias.isEmpty()) address = board.resolvePinAlias(alias);
    return address;
}

} // namespace

void DigitalInputNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    QString address = boardPin(*this, circuit.board);
    if (address.isEmpty()) address = QString("%DIN%1").arg(circuit.nextDin++);
    el["type"] = "DIGITALINPUT";
    el["address"] = address;
    circuit.addresses[this] = address;
}

void DigitalOutputNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    QString address = boardPin(*this, circuit.board);
    if (address.isEmpty()) address = QString("%DOUT%1").arg(circuit.nextDout++);
    el["type"] = "DIGITALOUTPUT";
    el["address"] = address;
    el["safe_state"] = getProperty("safe_state", 0).toInt() != 0 ? 1 : 0;
    circuit.addresses[this] = address;
}

void AnalogInputNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    const int channel = getProperty("channel").toInt();
    QString address = getProperty("address").toString().trimmed();
    if (address.isEmpty()) address = QString("%AIN%1").arg(channel);
    el["type"] = "ANALOGINPUT";
    el["channel"] = channel;
    circuit.addresses[this] = address;

    const QString mode = getProperty("mode").toString().toLower();
    el["mode"] = mode.isEmpty() ? "raw" : mode;
    if (mode != "float" && mode != "scaled") return;
    const double rawMin = getProperty("raw_min").toDouble();
    const double rawMax = getProperty("raw_max").toDouble();
    el["raw_min"] = rawMin;
    el["raw_max"] = rawMax == 0.0 && rawMin == 0.0 ? 4095.0 : rawMax; // an empty range: the counts of a 12-bit ADC
    el["scale_min"] = getProperty("scale_min").toDouble();
    el["scale_max"] = getProperty("scale_max").toDouble();
    const QString units = getProperty("units").toString().trimmed();
    el["units"] = units.isEmpty() ? "%" : units;
    el["clamp"] = getProperty("clamp", true).toBool();
}

void AnalogOutputNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    QString address = boardPin(*this, circuit.board);
    if (address.isEmpty()) address = QString("%AOUT%1").arg(getProperty("channel").toInt());
    el["type"] = "ANALOGOUTPUT";
    el["address"] = address;
    el["safe_value"] = getProperty("safe_value", 0.0).toDouble();
    circuit.addresses[this] = address;
}
