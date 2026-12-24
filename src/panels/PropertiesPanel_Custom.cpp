#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../elements/CustomNode.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/ElementSpec.h"
#include "../elements/LogicNodes.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>

// The rows of elements that the project defines, such as modules and custom nodes, whose settings are known only here

namespace {

/** A setting of a custom node, as its definition describes it */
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

/** A parameter of a module, whose value belongs to the instance */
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

/** The width or height of a module, which can't be less than its pins and title need */
SettingSpec moduleSize(const QString& key, const QString& label, double least, std::function<QVariant(const NodeBase&)> get, std::function<void(NodeBase&, const QVariant&)> set)
{
    SettingSpec s;
    s.key = key;
    s.label = label;
    s.low = least;
    s.high = 5000;
    s.step = 20;
    s.decimals = 0;
    s.suffix = " px";
    s.bindable = false;
    s.get = std::move(get);
    s.set = std::move(set);
    return s;
}

/** The pins of a code block, as "a (float), b (bool)" */
QString pinList(const QVariantList& pins)
{
    QStringList names;
    for (const QVariant& pin : pins) names << QString("%1 (%2)").arg(pin.toMap().value("name").toString(), pin.toMap().value("type").toString());
    return names.isEmpty() ? PropertiesPanel::tr("(none)") : names.join(", ");
}

/** The first three lines that say something */
QString codeSnippet(const QString& code)
{
    const QStringList lines = code.trimmed().split('\n');
    QStringList snippet;
    for (const QString& line : lines) {
        const QString text = line.trimmed();
        if (!text.isEmpty() && !text.startsWith("//")) snippet << text;
        if (snippet.size() == 3) break;
    }
    return snippet.isEmpty() ? lines.first().trimmed() : snippet.join("; ");
}

/** The variables that the code can use */
QString variablesInScope(const NodeBase& node)
{
    const QString sheet = node.graph() ? node.graph()->name() : QString();
    const VariableManager* variables = VariableManager::instance();
    QStringList names;
    for (const VariableDefinition* variable : variables->getVisibleVariables(sheet.isEmpty() ? variables->activeCircuit() : sheet, variables->activeModule()))
        if (!variable->name().isEmpty()) names << variable->name();
    return names.isEmpty() ? PropertiesPanel::tr("(none)") : QString("%1 in scope (%2)").arg(names.size()).arg(names.join(", "));
}

} // namespace

void PropertiesPanel::addCustomNodeRows(CustomNode* node)
{
    const CustomNodeDefinition& definition = node->definition();
    if (!definition.category.isEmpty()) addTableRow("Category", definition.category);
    if (!definition.bspFunction.isEmpty())
        addTableRow("BSP Function", QString("%1 (0x%2)").arg(definition.bspFunction).arg(definition.functionId, 2, 16, QChar('0')));
    if (!definition.targetHardware.isEmpty()) addTableRow("Target HW", definition.targetHardware);
    if (!definition.properties.isEmpty()) addTableRow("Status", "Not sent to the board yet. Use an input for a value that the firmware needs.");
    for (const CustomPropertyDef& property : definition.properties) addSettingRow(node, customSetting(property));
}

void PropertiesPanel::addModuleRows(NodeBase* node)
{
    auto* module = qobject_cast<ModuleNode*>(node);
    if (!module) return;

    const QSizeF least = module->minimumSize();
    addSettingRow(node, moduleSize("width", "Width", least.width(), [](const NodeBase& n) { return QVariant(n.boundingRect().width()); },
                                   [](NodeBase& n, const QVariant& v) { static_cast<ModuleNode&>(n).setCustomSize(v.toDouble(), n.boundingRect().height()); }));
    addSettingRow(node, moduleSize("height", "Height", least.height(), [](const NodeBase& n) { return QVariant(n.boundingRect().height()); },
                                   [](NodeBase& n, const QVariant& v) { static_cast<ModuleNode&>(n).setCustomSize(n.boundingRect().width(), v.toDouble()); }));

    QPushButton* reset = new QPushButton("Reset to Minimum Size");
    connect(reset, &QPushButton::clicked, this, [this, module]() {
        module->resetToMinimumSize();
        notifyNodeChanged("width", module->boundingRect().width());
        notifyNodeChanged("height", module->boundingRect().height());
        scheduleUpdateProperties();
    });
    addTableRow("Dimensions", reset);

    if (!module->definition()) return;
    const QList<VariableDefinition*> parameters = module->definition()->parameters();
    if (parameters.isEmpty()) addTableRow("Parameters", "None");
    for (const VariableDefinition* parameter : parameters)
        if (parameter) addSettingRow(node, parameterSetting(*parameter));
}

void PropertiesPanel::addCodeBlockRows(NodeBase* node)
{
    auto* block = qobject_cast<CodeBlockNode*>(node);
    if (!block) return;

    SettingSpec title;
    title.key = "title";
    title.label = "Title";
    title.kind = SettingSpec::Kind::Text;
    title.bindable = false;
    title.names = true;
    addSettingRow(node, title.through(&NodeBase::title, &NodeBase::setTitle));

    auto* edit = new QPushButton(tr("Open HDL Block Editor..."), this);
    edit->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold; padding: 5px 12px; border-radius: 3px; font-size: 11px; border: none;")
                            .arg(ThemeManager::instance()->currentTheme().primaryAccent.name()));
    connect(edit, &QPushButton::clicked, this, [this, block]() {
        block->openCodeBlockEditor();
        updateProperties();
    });
    addTableRow(tr("HDL Editor"), edit);
    addTableRow(tr("Declared Inputs"), pinList(block->inputsList()));
    addTableRow(tr("Declared Outputs"), pinList(block->outputsList()));
    addTableRow(tr("Code Snippet"), codeSnippet(block->code()));
    addTableRow(tr("In-Scope Variables"), variablesInScope(*block));
}

void PropertiesPanel::addVariableRows(NodeBase* node)
{
    // A variable on the page isn't an element for the palette, so its settings are described here
    static const QVector<SettingSpec> settings = [] {
        SettingSpec name, type, initial, retentive;
        name.key = "variableName";
        name.label = "Variable Name";
        name.kind = SettingSpec::Kind::Text;
        name.bindable = false;
        type.key = "dataType";
        type.label = "Data Type";
        type.kind = SettingSpec::Kind::Word;
        type.choices = QStringList{"Boolean", "Integer", "Float", "Double"};
        type.bindable = false;
        initial.key = "initialValue";
        initial.label = "Initial Value";
        initial.kind = SettingSpec::Kind::Text;
        retentive.key = "retentive";
        retentive.label = retentive.checkText = "Retentive";
        retentive.kind = SettingSpec::Kind::Check;
        return QVector<SettingSpec>{name, type, initial, retentive};
    }();
    for (const SettingSpec& setting : settings) addSettingRow(node, setting);
}

void PropertiesPanel::addNoteRow(NodeBase* node, const SettingSpec& setting)
{
    auto* edit = new QPlainTextEdit(setting.get(*node).toString());
    edit->setObjectName("regionNote");
    edit->setPlaceholderText(setting.special);
    edit->setTabChangesFocus(true);
    connect(edit, &QPlainTextEdit::textChanged, this, [this, node, setting, edit]() { applySetting(node, setting, edit->toPlainText()); });
    addTableRow(setting.label, edit);
    m_propertiesTable->setRowHeight(m_propertiesTable->rowCount() - 1, 110);
}
