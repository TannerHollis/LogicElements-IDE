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
    setTitle("SQRT (âˆšx)");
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
    setTitle("POW (xÊ¸)");
    setBackgroundColor(QColor(0, 150, 136));
}

ExpNode::ExpNode(QGraphicsItem* parent)
    : NodeBase("EXP", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    setTitle("EXP (eË£)");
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
    setTitle("LOG10 (logâ‚â‚€ x)");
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

// Note: Complex arithmetic operations (CADD, CSUB, CMUL, CDIV) and phasor/complex conversions
// (COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT)
// have been decomposed into LogicNodes_Complex.cpp.


