#include "stdafx.h"
#include "PortNodes.h"
#include "../nodes/NodePin.h"
#include "../styles/ThemeManager.h"
#include <QtGui/QPainter>

PortInputNode::PortInputNode(QGraphicsItem* parent)
    : NodeBase("PortInput", parent)
{
    setTitle("in1");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
    
    setProperty("port_name", "in1");
    setProperty("data_type", static_cast<int>(DataType::Boolean));
    
    addOutputPin("out", DataType::Boolean);
    updateNodeSize();
    layoutPins();
}

QString PortInputNode::portName() const
{
    return getProperty("port_name", title()).toString();
}

void PortInputNode::setTitle(const QString& title)
{
    NodeBase::setTitle(title);
    if (getProperty("port_name").toString() != title) {
        setProperty("port_name", title);
        syncConfiguration();
    }
}

void PortInputNode::setPortName(const QString& name)
{
    setProperty("port_name", name);
    NodeBase::setTitle(name);
    syncConfiguration();
}

DataType PortInputNode::portDataType() const
{
    return static_cast<DataType>(getProperty("data_type", static_cast<int>(DataType::Boolean)).toInt());
}

void PortInputNode::setPortDataType(DataType dt)
{
    setProperty("data_type", static_cast<int>(dt));
    syncConfiguration();
}

void PortInputNode::syncConfiguration()
{
    QString name = getProperty("port_name", "in1").toString();
    if (!name.isEmpty() && title() != name) {
        NodeBase::setTitle(name);
    }
    
    DataType dt = portDataType();
    if (!m_outputPins.isEmpty() && m_outputPins.first()) {
        m_outputPins.first()->setDataType(dt);
    }
    updateNodeSize();
    layoutPins();
    update();
    emit portChanged();
}

void PortInputNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    NodeBase::paint(painter, option, widget);
    
    // Draw port input direction indicator on top-right
    const auto& theme = ThemeManager::instance()->currentTheme();
    QRectF rect = boundingRect();
    QRectF badgeRect(rect.width() - 28, 4, 22, 14);
    painter->save();
    painter->setBrush(QBrush(theme.primaryAccent));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(badgeRect, 3, 3);
    painter->setFont(QFont("Segoe UI", 7, QFont::Bold));
    painter->setPen(QColor(255, 255, 255));
    painter->drawText(badgeRect, Qt::AlignCenter, "IN");
    painter->restore();
}

PortOutputNode::PortOutputNode(QGraphicsItem* parent)
    : NodeBase("PortOutput", parent)
{
    setTitle("out1");
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
    
    setProperty("port_name", "out1");
    setProperty("data_type", static_cast<int>(DataType::Boolean));
    
    addInputPin("in", DataType::Boolean);
    updateNodeSize();
    layoutPins();
}

QString PortOutputNode::portName() const
{
    return getProperty("port_name", title()).toString();
}

void PortOutputNode::setTitle(const QString& title)
{
    NodeBase::setTitle(title);
    if (getProperty("port_name").toString() != title) {
        setProperty("port_name", title);
        syncConfiguration();
    }
}

void PortOutputNode::setPortName(const QString& name)
{
    setProperty("port_name", name);
    NodeBase::setTitle(name);
    syncConfiguration();
}

DataType PortOutputNode::portDataType() const
{
    return static_cast<DataType>(getProperty("data_type", static_cast<int>(DataType::Boolean)).toInt());
}

void PortOutputNode::setPortDataType(DataType dt)
{
    setProperty("data_type", static_cast<int>(dt));
    syncConfiguration();
}

void PortOutputNode::syncConfiguration()
{
    QString name = getProperty("port_name", "out1").toString();
    if (!name.isEmpty() && title() != name) {
        NodeBase::setTitle(name);
    }
    
    DataType dt = portDataType();
    if (!m_inputPins.isEmpty() && m_inputPins.first()) {
        m_inputPins.first()->setDataType(dt);
    }
    updateNodeSize();
    layoutPins();
    update();
    emit portChanged();
}

void PortOutputNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    NodeBase::paint(painter, option, widget);
    
    // Draw port output direction indicator on top-right
    const auto& theme = ThemeManager::instance()->currentTheme();
    QRectF rect = boundingRect();
    QRectF badgeRect(rect.width() - 28, 4, 22, 14);
    painter->save();
    painter->setBrush(QBrush(theme.primaryAccent));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(badgeRect, 3, 3);
    painter->setFont(QFont("Segoe UI", 7, QFont::Bold));
    painter->setPen(QColor(255, 255, 255));
    painter->drawText(badgeRect, Qt::AlignCenter, "OUT");
    painter->restore();
}

