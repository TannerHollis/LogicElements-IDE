#pragma once

#include "ElementSpec.h"
#include "../nodes/CustomNodeDefinition.h"

class VariableDefinition;

// The settings of elements that a project defines. ElementSpecs has those of the others

/** A setting of a custom node, as its definition describes it */
SettingSpec customSetting(const CustomPropertyDef& property);
/** A parameter of a module, whose value belongs to the instance */
SettingSpec parameterSetting(const VariableDefinition& parameter);
