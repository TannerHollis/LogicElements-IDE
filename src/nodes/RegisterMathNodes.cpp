#include "stdafx.h"
#include "NodeFactory.h"
#include "NodeBase.h"
#include "../elements/LogicNodes.h"

void NodeFactory::registerMathNodes()
{
    // =========================================================================
    // 5. Float Math & Comparators
    // =========================================================================























}

// Note: Numeric & Boolean Comparators (CMP_GT, CMP_LT, CMP_GE, CMP_LE, CMP_EQ, CMP_NE)
// are registered in RegisterComparatorNodes.cpp.
//
// Note: Complex Math & Phasor elements (CADD, CSUB, CMUL, CDIV, COMPLEX2POLAR, COMPLEX2RECT,
// RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT) are registered in RegisterComplexNodes.cpp.
