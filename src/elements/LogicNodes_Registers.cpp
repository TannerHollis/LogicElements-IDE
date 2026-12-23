#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include <QtCore/QJsonObject>
#include <atomic>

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
    setProperty("address", "%B0");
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
    return getProperty("initialValue", 0).toInt();
}

void IntRegisterNode::setInitialValue(int val)
{
    setProperty("initialValue", val);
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
    setProperty("address", "%F0");
    setProperty("alias", defaultAlias);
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
    return getProperty("initialValue", 0.0).toDouble();
}

void FloatRegisterNode::setInitialValue(double val)
{
    setProperty("initialValue", val);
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

// =============================================================================
// For the compiler
// =============================================================================

/** Writes a register: its address, as %<letter><n> where only the number is given, and whether the board keeps it */
static void writeRegister(const NodeBase& node, QJsonObject& el, CircuitWriting& circuit, const char* type, char letter)
{
    el["type"] = type;
    QString address = node.getProperty("address").toString().trimmed();
    if (!address.isEmpty()) {
        bool number = false;
        const int index = address.toInt(&number);
        if (number) address = QString("%%1%2").arg(letter).arg(index);
        circuit.addresses[&node] = address;
    }
    // The board restores it when it loads the program, if its firmware saved it
    if (node.getProperty("retentive").toBool()) el["retentive"] = true;
}

void BoolRegisterNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    writeRegister(*this, el, circuit, "BOOLREGISTER", 'B');
}

void IntRegisterNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    writeRegister(*this, el, circuit, "INTREGISTER", 'N');
    if (getProperty("initialValue").isValid()) el["value"] = getProperty("initialValue").toInt();
}

void FloatRegisterNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    writeRegister(*this, el, circuit, "FLOATREGISTER", 'F');
    if (getProperty("initialValue").isValid()) el["value"] = getProperty("initialValue").toDouble();
}

void ComplexRegisterNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    writeRegister(*this, el, circuit, "COMPLEXREGISTER", 'C');
}
