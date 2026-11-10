#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include <QtGui/QColor>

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
