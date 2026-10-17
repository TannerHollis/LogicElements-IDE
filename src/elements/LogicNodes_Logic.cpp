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

