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

// =============================================================================
// Trigonometric & Algebraic Functions
// =============================================================================

// =============================================================================
// Comparators (Float -> Bool)
// =============================================================================

// Note: Complex arithmetic operations (CADD, CSUB, CMUL, CDIV) and phasor/complex conversions
// (COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT)
// have been decomposed into LogicNodes_Complex.cpp.

