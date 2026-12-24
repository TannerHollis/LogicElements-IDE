#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/ElementSpec.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeBase.h"
#include <cmath>

// The rows that change an element into another one of its family, and the value of a constant

void PropertiesPanel::addTypeRow(NodeBase* node, const QString& label, const QVector<QPair<QString, QString>>& types)
{
    SettingSpec row;
    row.key = "nodeType";
    row.label = label;
    row.kind = SettingSpec::Kind::Word;
    row.bindable = false;
    row.changesRows = true;
    for (const auto& [type, name] : types) {
        row.choices << name;
        row.choiceValues << type;
    }
    row.get = [](const NodeBase& n) { return QVariant(n.nodeType()); };
    row.set = [](NodeBase& n, const QVariant& type) { n.switchOperation(type.toString()); };
    addSettingRow(node, row);
}

void PropertiesPanel::addArithmeticTypeRow(NodeBase* node)
{
    addTypeRow(node, "Operation", {{"ADD", "Add (+)"}, {"SUBTRACT", "Subtract (-)"}, {"MULTIPLY", "Multiply (*)"}, {"DIVIDE", "Divide (/)"},
                                   {"MIN", "Minimum"}, {"MAX", "Maximum"}});
}

void PropertiesPanel::addComparisonTypeRow(NodeBase* node)
{
    addTypeRow(node, "Comparison", {{"CMP_GT", "> (Greater Than)"}, {"CMP_LT", "< (Less Than)"}, {"CMP_GE", ">= (Greater Equal)"},
                                    {"CMP_LE", "<= (Less Equal)"}, {"CMP_EQ", "== (Equal)"}, {"CMP_NE", "!= (Not Equal)"}});
}

void PropertiesPanel::addGateTypeRow(NodeBase* node)
{
    QVector<QPair<QString, QString>> gates{{"AND", "AND Gate"}, {"OR", "OR Gate"}, {"XOR", "XOR Gate"}, {"NAND", "NAND Gate"}, {"NOR", "NOR Gate"}};
    if (node->nodeType().toUpper() == "NOT") gates.prepend({"NOT", "NOT Gate"}); // the others have more inputs than it
    addTypeRow(node, "Operation", gates);
}

void PropertiesPanel::addTriggerTypeRow(NodeBase* node)
{
    addTableRow("Trigger / Latch", node->nodeType());
}

void PropertiesPanel::addConstantValueRow(NodeBase* node, const SettingSpec& setting)
{
    const auto* constant = qobject_cast<ConstantNode*>(node);
    if (!constant) return;
    SettingSpec row = setting;
    if (constant->dataType() == DataType::Boolean) {
        row.kind = SettingSpec::Kind::Word;
        row.choices = QStringList{"0 (False / Low)", "1 (True / High)"};
        row.choiceValues = QVariantList{false, true};
        row.get = [](const NodeBase& n) { return QVariant(n.getProperty("value").toInt() != 0); };
    } else {
        const bool isFloat = constant->dataType() == DataType::Float;
        row.special = isFloat ? "e.g. 3.1415, @MY_VAR" : "e.g. 42, @MY_VAR";
        row.get = [isFloat](const NodeBase& n) {
            const QVariant value = n.getRawProperty("value"); // the name of a variable stays a name
            if (!isFloat || (value.typeId() != QMetaType::Double && value.typeId() != QMetaType::Float)) return QVariant(value.toString());
            const double number = value.toDouble();
            return QVariant(std::floor(number) == number ? QString::number(number, 'f', 1) : QString::number(number, 'g', 6));
        };
    }
    addSettingRow(node, row);
}
