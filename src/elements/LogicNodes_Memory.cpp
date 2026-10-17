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

