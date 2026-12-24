#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../boards/BoardProfile.h"
#include "../styles/ThemeManager.h"
#include "DspPlotWidget.h"
#include "DspFilterDesignerDialog.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QHBoxLayout>
#include <cmath>
#include <algorithm>

using namespace LogicElements;


// The plots of the measurement and protection elements; their rows come from their descriptions

void PropertiesPanel::addPidPlot(NodeBase* node)
{
    const double scanSec = 1.0 / m_scanRateHz; // the PID runs in every scan
    addSpecPlot([node, scanSec](DspPlotWidget* plot) {
        plot->setPidStepResponse(node->getProperty("kp", 1.0).toDouble(), node->getProperty("ki", 0.1).toDouble(), node->getProperty("kd", 0.05).toDouble(), scanSec,
                                 node->getProperty("min_output", 0.0).toDouble(), node->getProperty("max_output", 100.0).toDouble());
    }, 140);
}

void PropertiesPanel::addOvercurrentPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        plot->setOvercurrentData(node->getProperty("pickup", 1.0).toDouble(), node->getProperty("time_dial", 1.0).toDouble(),
                                 node->getProperty("curve_type", "IEC Very Inverse").toString(), node->getProperty("param_a", 13.5).toDouble(),
                                 node->getProperty("param_b", 0.0).toDouble(), node->getProperty("param_p", 1.0).toDouble());
    }, 140);
}

void PropertiesPanel::addDifferentialPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        auto value = [node](const char* key, const char* old, double standard) { return node->getProperty(key, node->getProperty(old, standard)).toDouble(); };
        plot->setDiff87Data(value("o87p", "pickup", 0.30), value("slp1", "slope1", 0.25), value("slp2", "slope2", 0.60), node->getProperty("irs1", 1.50).toDouble(),
                            node->getProperty("u87p", 0.0).toDouble(), node->getProperty("slope_from").toString().compare("Zero", Qt::CaseInsensitive) == 0);
    }, 140);
}

void PropertiesPanel::addMhoPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        plot->setDist21Data(node->getProperty("reach", 10.0).toDouble(), node->getProperty("line_angle", node->getProperty("angle", 75.0)).toDouble(),
                            node->getProperty("offset", 0.0).toDouble(), node->getProperty("offset_angle", 75.0).toDouble());
    }, 140);
}

void PropertiesPanel::addNumberRow(NodeBase* node, const QString& label, const QString& key, double low, double high,
                                   const QString& suffix, const QString& special, bool optional, int decimals)
{
    const QVariant value = node->getProperty(key);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(decimals); // before the range, which it rounds
    spin->setRange(low, high);
    spin->setSuffix(suffix);
    spin->setSpecialValueText(special);
    spin->setValue(value.isValid() && !value.toString().isEmpty() ? value.toDouble() : low);
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key, low, optional](double v) {
        if (m_updating) return;
        const QVariant set = optional && v <= low ? QVariant(QString()) : QVariant(v);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
    });
    addBoundTableRow(label, key, spin);
}

void PropertiesPanel::addChoiceRow(NodeBase* node, const QString& label, const QString& key, const QStringList& choices, bool changesRows)
{
    auto* combo = new QComboBox();
    combo->addItems(choices);
    combo->setCurrentIndex(qMax(0, combo->findText(node->getProperty(key).toString(), Qt::MatchFixedString)));
    connect(combo, &QComboBox::currentTextChanged, this, [this, node, key, changesRows](const QString& text) {
        if (m_updating) return;
        node->setProperty(key, text);
        notifyNodeChanged(key, text);
        if (changesRows) scheduleUpdateProperties();
    });
    addBoundTableRow(label, key, combo);
}

void PropertiesPanel::addCheckRow(NodeBase* node, const QString& label, const QString& key, const QString& text)
{
    auto* check = new QCheckBox(text);
    check->setChecked(node->getProperty(key).toBool());
    connect(check, &QCheckBox::toggled, this, [this, node, key](bool on) {
        if (m_updating) return;
        node->setProperty(key, on);
        notifyNodeChanged(key, on);
    });
    addBoundTableRow(label, key, check);
}

void PropertiesPanel::populateSpecProperties(NodeBase* node, const ElementSpec& spec)
{
    if (!node) return;
    for (const SettingSpec& s : spec.settings) {
        if (s.label.isEmpty() || (s.shown && !s.shown(*node))) continue;
        switch (s.kind) {
        case SettingSpec::Kind::Word: addSpecChoiceRow(node, s); break;
        case SettingSpec::Kind::Check: addSpecCheckRow(node, s); break;
        case SettingSpec::Kind::Text: addSpecTextRow(node, s); break;
        case SettingSpec::Kind::Number:
            if (s.decimals == 0) addWholeRow(node, s);
            else addSpecNumberRow(node, s);
            break;
        }
    }
}

void PropertiesPanel::addSpecNumberRow(NodeBase* node, const SettingSpec& setting)
{
    const QVariant value = ElementSpecs::valueOf(setting, *node);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(setting.decimals); // before the range, which it rounds
    spin->setRange(setting.low, setting.high);
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(setting.step);
    spin->setValue(value.isValid() && !value.toString().isEmpty() ? value.toDouble() : setting.value.isValid() ? setting.value.toDouble() : setting.low);
    const QString key = setting.key;
    const double low = setting.low;
    const bool optional = setting.optional;
    const auto fix = setting.fix;
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key, low, optional, fix](double v) {
        if (m_updating) return;
        QVariant set = optional && v <= low ? QVariant(QString()) : QVariant(v);
        if (fix) set = fix(set);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
    });
    addBoundTableRow(setting.label, key, spin);
}

void PropertiesPanel::addSpecTextRow(NodeBase* node, const SettingSpec& setting)
{
    auto* edit = new QLineEdit(ElementSpecs::valueOrDefault(setting, *node).toString());
    edit->setPlaceholderText(setting.special);
    const QString key = setting.key;
    connect(edit, &QLineEdit::textChanged, this, [this, node, key](const QString& text) {
        if (m_updating) return;
        node->setProperty(key, text);
        notifyNodeChanged(key, text);
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, edit);
    else addTableRow(setting.label, edit);
}

void PropertiesPanel::addSpecPlot(std::function<void(DspPlotWidget*)> draw, int height)
{
    auto* plot = new DspPlotWidget();
    draw(plot);
    // Drawn again after each change of a setting; gone with the plot when the rows are made again
    connect(this, &PropertiesPanel::propertyChanged, plot, [plot, draw]() { draw(plot); });
    addPlotTableRow(plot, height);
}

void PropertiesPanel::addSpecCheckRow(NodeBase* node, const SettingSpec& setting)
{
    auto* check = new QCheckBox(setting.checkText);
    check->setChecked(ElementSpecs::valueOrDefault(setting, *node).toBool());
    const QString key = setting.key;
    connect(check, &QCheckBox::toggled, this, [this, node, key, changesRows = setting.changesRows](bool on) {
        if (m_updating) return;
        node->setProperty(key, on);
        notifyNodeChanged(key, on);
        if (changesRows) scheduleUpdateProperties();
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, check, [node, key](const QVariant& v) { node->setProperty(key, v.toBool()); });
    else addTableRow(setting.label, check);
}

void PropertiesPanel::addSpecChoiceRow(NodeBase* node, const SettingSpec& setting)
{
    if (setting.choiceValues.isEmpty() && setting.bindable) {
        addChoiceRow(node, setting.label, setting.key, setting.choices, setting.changesRows);
        return;
    }
    auto* combo = new QComboBox();
    for (int i = 0; i < setting.choices.size(); ++i)
        combo->addItem(setting.choices[i], i < setting.choiceValues.size() ? setting.choiceValues[i] : QVariant(setting.choices[i]));
    const QVariant now = ElementSpecs::valueOf(setting, *node);
    int index = setting.choiceValues.isEmpty() ? combo->findText(now.toString(), Qt::MatchFixedString) : -1;
    for (int i = 0; index < 0 && i < combo->count(); ++i)
        if (combo->itemData(i).toString().compare(now.toString(), Qt::CaseInsensitive) == 0) index = i;
    combo->setCurrentIndex(qMax(0, index));
    const QString key = setting.key;
    const bool changesRows = setting.changesRows;
    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, combo, key, changesRows](int i) {
        if (m_updating || i < 0) return;
        const QVariant value = combo->itemData(i);
        node->setProperty(key, value);
        node->update();
        notifyNodeChanged(key, value);
        if (changesRows) scheduleUpdateProperties();
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, combo);
    else addTableRow(setting.label, combo);
}

void PropertiesPanel::addWholeRow(NodeBase* node, const SettingSpec& setting)
{
    auto* spin = new QSpinBox();
    spin->setRange(int(setting.low), int(setting.high));
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(int(setting.step));
    spin->setValue(ElementSpecs::valueOrDefault(setting, *node).toInt());
    const QString key = setting.key;
    const bool changesRows = setting.changesRows;
    const auto fix = setting.fix;
    connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, key, changesRows, fix](int v) {
        if (m_updating) return;
        const QVariant set = fix ? fix(v) : QVariant(v);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
        if (changesRows) scheduleUpdateProperties();
    });
    addBoundTableRow(setting.label, key, spin);
}

void PropertiesPanel::addDistancePlot(NodeBase* node)
{
    auto* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        auto shapeOf = [node](const char* key) {
            const QString s = node->getProperty(key).toString();
            return s.compare("Quadrilateral", Qt::CaseInsensitive) == 0 ? 2 : s.compare("Both", Qt::CaseInsensitive) == 0 ? 3 : s.compare("Off", Qt::CaseInsensitive) == 0 ? 0 : 1;
        };
        DspPlotWidget::DistanceZone z;
        z.lineAngle = node->getProperty("line_angle", 84.0).toDouble();
        z.reverse = node->getProperty("direction").toString().compare("Reverse", Qt::CaseInsensitive) == 0;
        z.tilt = node->getProperty("tilt", -3.0).toDouble();
        z.shape[0] = shapeOf("shape_phase");
        z.shape[1] = shapeOf("shape_ground");
        z.reach[0] = node->getProperty("reach_phase", 6.24).toDouble();
        z.reach[1] = node->getProperty("reach_ground", 6.24).toDouble();
        z.resistance[0] = node->getProperty("resistance_phase", 6.24).toDouble();
        z.resistance[1] = node->getProperty("resistance_ground", 12.48).toDouble();
        plot->setDistanceData(z);
    };
    connect(node, &NodeBase::propertyChanged, plot, updatePlot);
    updatePlot();
    addPlotTableRow(plot, 160);
}

