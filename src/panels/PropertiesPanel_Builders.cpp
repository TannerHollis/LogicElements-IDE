#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/CustomNode.h"
#include "../elements/ElementSpec.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableNode.h"
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtWidgets/QTableWidget>

// Which rows an element has. They come from its description (ElementSpec), one for each setting with a label.
// What can't be data, such as a plot, is a function of the panel, and the tables below say where it goes.

struct PropertiesPanel::RowHooks
{
    using Rows = void (PropertiesPanel::*)(NodeBase*);
    using SettingRow = void (PropertiesPanel::*)(NodeBase*, const SettingSpec&);

    static Rows before(const QString& type);                         ///< Rows above those of the settings
    static SettingRow inPlaceOf(const QString& type, const QString& key); ///< The row of a setting that needs an editor of its own
    static Rows after(const QString& type);                          ///< Rows below them
};

PropertiesPanel::RowHooks::Rows PropertiesPanel::RowHooks::before(const QString& type)
{
    using P = PropertiesPanel;
    static const QHash<QString, Rows> rows{
        // The rows that change an element into another one of its family
        {"ADD", &P::addArithmeticTypeRow}, {"SUB", &P::addArithmeticTypeRow}, {"MUL", &P::addArithmeticTypeRow},
        {"DIV", &P::addArithmeticTypeRow}, {"MIN", &P::addArithmeticTypeRow}, {"MAX", &P::addArithmeticTypeRow},
        {"CMP_GT", &P::addComparisonTypeRow}, {"CMP_LT", &P::addComparisonTypeRow}, {"CMP_GE", &P::addComparisonTypeRow},
        {"CMP_LE", &P::addComparisonTypeRow}, {"CMP_EQ", &P::addComparisonTypeRow}, {"CMP_NE", &P::addComparisonTypeRow},
        {"AND", &P::addGateTypeRow}, {"OR", &P::addGateTypeRow}, {"XOR", &P::addGateTypeRow},
        {"NAND", &P::addGateTypeRow}, {"NOR", &P::addGateTypeRow}, {"NOT", &P::addGateTypeRow},
        {"RTRIG", &P::addTriggerTypeRow}, {"FTRIG", &P::addTriggerTypeRow},
        // The filters design their coefficients in editors of their own
        {"LPF", &P::addLpfRows}, {"BIQUAD", &P::addBiquadRows}, {"FIR_FILTER", &P::addFirRows},
        {"I2C", &P::addI2cDeviceRows}, {"SPI", &P::addSpiDeviceRows},
        {"HDL_BLOCK", &P::addCodeBlockRows}, {"CODE_BLOCK", &P::addCodeBlockRows}};
    return rows.value(type, nullptr);
}

PropertiesPanel::RowHooks::SettingRow PropertiesPanel::RowHooks::inPlaceOf(const QString& type, const QString& key)
{
    using P = PropertiesPanel;
    static const QHash<QString, SettingRow> rows{
        {"DigitalInput.address", &P::addPinRow}, {"DigitalOutput.address", &P::addPinRow},
        {"AnalogInput.address", &P::addPinRow}, {"AnalogOutput.address", &P::addPinRow},
        {"Constant.value", &P::addConstantValueRow},
        {"REGION.note", &P::addNoteRow}};
    return rows.value(type + "." + key, nullptr);
}

PropertiesPanel::RowHooks::Rows PropertiesPanel::RowHooks::after(const QString& type)
{
    using P = PropertiesPanel;
    static const QHash<QString, Rows> rows{
        {"DISTANCE_21", &P::addDistancePlot}, {"DIST_21", &P::addMhoPlot}, {"DIFF_87", &P::addDifferentialPlot},
        {"OVERCURRENT_51", &P::addOvercurrentPlot}, {"PID", &P::addPidPlot}, {"RATE_LIMITER", &P::addRateLimiterPlot},
        {"DEADBAND", &P::addDeadbandPlot}, {"WASHOUT", &P::addWashoutPlot}, {"MOVING_AVG", &P::addMovingAveragePlot},
        {"LUT_1D", &P::addLutPlot},
        {"DigitalOutput", &P::addPulseRow},
        {"BoolTag", &P::addTagLinkRows}, {"IntTag", &P::addTagLinkRows}, {"FloatTag", &P::addTagLinkRows},
        {"ComplexTag", &P::addTagLinkRows}, {"Tag", &P::addTagLinkRows},
        {"Module", &P::addModuleRows}};
    return rows.value(type, nullptr);
}

void PropertiesPanel::populateTable()
{
    NodeBase* node = m_currentNode;
    if (!node || !m_propertiesTable) return;

    const ElementSpec* spec = ElementSpecs::find(node->nodeType());
    if (auto* custom = qobject_cast<CustomNode*>(node)) addCustomNodeRows(custom);
    else if (spec) addElementRows(node, *spec);
    else if (qobject_cast<VariableNode*>(node)) addVariableRows(node);
    else addPropertyRows(node);

    if (spec && spec->type == "REGION") return; // a box on the page: no signal to record, and no pins
    addRecorderRows(node);
    addPinSummary(node);
}

void PropertiesPanel::addElementRows(NodeBase* node, const ElementSpec& spec)
{
    if (const auto rows = RowHooks::before(spec.type)) (this->*rows)(node);
    for (const SettingSpec& setting : spec.settings) {
        if (setting.label.isEmpty() || (setting.shown && !setting.shown(*node))) continue;
        if (const auto row = RowHooks::inPlaceOf(spec.type, setting.key)) (this->*row)(node, setting);
        else addSettingRow(node, setting);
    }
    if (const auto rows = RowHooks::after(spec.type)) (this->*rows)(node);
}

void PropertiesPanel::addPropertyRows(NodeBase* node)
{
    // What the page shows already, or what makes no sense without its element
    static const QSet<QString> hidden{"title", "nodeId", "nodeType", "address", "alias", "debounceMs", "mode", "outputType", "channel", "safe_state",
                                      "raw_min", "raw_max", "rawMin", "rawMax", "scaleMin", "scaleMax", "scale_min", "scale_max", "units", "clamp", "inverted",
                                      "initial_value", "initialValue", "register_mode", "registerMode", "retentive", "tag_name", "tagName",
                                      "data_type", "tagDataType", "dataType", "value"};
    for (const QString& key : node->properties().keys()) {
        if (hidden.contains(key)) continue;
        SettingSpec setting;
        setting.key = setting.label = key;
        setting.kind = SettingSpec::Kind::Text;
        setting.get = [key](const NodeBase& n) { return n.getRawProperty(key); };
        addSettingRow(node, setting);
    }
}

void PropertiesPanel::addPinSummary(NodeBase* node)
{
    const auto summary = [](const QList<NodePin*>& pins) {
        QStringList names;
        for (NodePin* pin : pins) names << QString("%1 [%2]").arg(pin->name(), dataTypeToString(pin->dataType()));
        return names.isEmpty() ? QString("None") : names.join(", ");
    };
    addTableRow("Input Pins", summary(node->inputPins()));
    addTableRow("Output Pins", summary(node->outputPins()));
}
