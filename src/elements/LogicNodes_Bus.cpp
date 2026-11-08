#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include <QtGui/QColor>

// =============================================================================
// Serial Bus Elements (I2C Master, SPI Master)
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
