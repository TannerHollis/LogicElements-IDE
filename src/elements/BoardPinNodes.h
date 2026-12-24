#pragma once

#include "LogicNodes.h"

/** Calls the action with the element if it is a pin of the board */
template <typename Action>
void withPin(NodeBase* node, Action action)
{
    if (auto* in = qobject_cast<DigitalInputNode*>(node)) action(in);
    else if (auto* out = qobject_cast<DigitalOutputNode*>(node)) action(out);
    else if (auto* analogIn = qobject_cast<AnalogInputNode*>(node)) action(analogIn);
    else if (auto* analogOut = qobject_cast<AnalogOutputNode*>(node)) action(analogOut);
}
