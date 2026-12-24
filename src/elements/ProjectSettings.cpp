#include "stdafx.h"
#include "ProjectSettings.h"
#include "../modules/ModuleNode.h"
#include "../variables/VariableDefinition.h"

SettingSpec customSetting(const CustomPropertyDef& property)
{
    const QString type = property.type.toLower();
    SettingSpec s;
    s.key = property.key;
    s.label = property.label.isEmpty() ? property.key : property.label;
    s.low = property.minVal;
    s.high = property.maxVal;
    if (type == "bool" || type == "boolean") {
        s.kind = SettingSpec::Kind::Check;
    } else if (type == "int" || type == "integer" || type == "float" || type == "double") {
        s.decimals = type.startsWith("int") ? 0 : 3;
        s.value = 0.0;
        if (!property.unit.isEmpty()) s.suffix = " " + property.unit;
    } else if (type == "enum" && !property.enumOptions.isEmpty()) {
        s.kind = SettingSpec::Kind::Word;
        s.choices = property.enumOptions;
        s.bindable = false;
    } else {
        s.kind = SettingSpec::Kind::Text;
    }
    return s;
}

SettingSpec parameterSetting(const VariableDefinition& parameter)
{
    const QString name = parameter.name();
    SettingSpec s;
    s.key = s.label = name;
    switch (parameter.dataType()) {
    case DataType::Boolean:
        s.kind = SettingSpec::Kind::Check;
        break;
    case DataType::Integer:
        s.decimals = 0;
        s.low = -1e9;
        s.high = 1e9;
        break;
    case DataType::Float:
        s.decimals = 4;
        s.low = -1e12;
        s.high = 1e12;
        break;
    default:
        s.kind = SettingSpec::Kind::Text;
        break;
    }
    s.tip = QString("Parameter: %1\nType: %2\nDefault: %3").arg(name, dataTypeToString(parameter.dataType()), parameter.defaultValue().toString());
    if (!parameter.description().isEmpty()) s.tip += QString("\nDescription: %1").arg(parameter.description());
    s.get = [name, standard = parameter.defaultValue()](const NodeBase& node) { return static_cast<const ModuleNode&>(node).instanceOverrides().value(name, standard); };
    s.set = [name](NodeBase& node, const QVariant& value) {
        static_cast<ModuleNode&>(node).setParameterOverride(name, value);
        node.setProperty(name, value);
    };
    return s;
}
