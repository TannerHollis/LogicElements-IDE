#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/ElementSpec.h"
#include "../nodes/NodeBase.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>

// The rows of settings: one editor for each kind, made from the description of the setting

namespace {

/** The value of a setting in a node. Not valid: not set */
QVariant valueNow(const NodeBase& node, const SettingSpec& setting)
{
    return setting.get ? setting.get(node) : ElementSpecs::valueOf(setting, node);
}

QVariant valueOrDefault(const NodeBase& node, const SettingSpec& setting)
{
    const QVariant value = valueNow(node, setting);
    return value.isValid() ? value : setting.value;
}

/** The place of the value among the choices, or else the first one */
int choiceNow(const NodeBase& node, const SettingSpec& setting)
{
    const QString now = valueNow(node, setting).toString();
    for (int i = 0; i < setting.choices.size(); ++i) {
        const QString choice = setting.choiceValues.isEmpty() ? setting.choices[i] : setting.choiceValues.value(i).toString();
        if (choice.compare(now, Qt::CaseInsensitive) == 0) return i;
    }
    return 0;
}

} // namespace

void PropertiesPanel::addSettingRow(NodeBase* node, const SettingSpec& setting)
{
    QWidget* editor = nullptr;
    switch (setting.kind) {
    case SettingSpec::Kind::Word: editor = makeChoiceEditor(node, setting); break;
    case SettingSpec::Kind::Check: editor = makeCheckEditor(node, setting); break;
    case SettingSpec::Kind::Text: editor = makeTextEditor(node, setting); break;
    case SettingSpec::Kind::Number: editor = setting.decimals == 0 ? makeWholeEditor(node, setting) : makeNumberEditor(node, setting); break;
    }
    editor->setToolTip(setting.tip);
    if (setting.bindable) addBoundTableRow(setting.label, setting.key, editor);
    else addTableRow(setting.label, editor);
}

void PropertiesPanel::applySetting(NodeBase* node, const SettingSpec& setting, const QVariant& value)
{
    if (m_updating) return;
    if (setting.set) setting.set(*node, value);
    else node->setProperty(setting.key, value);
    notifyNodeChanged(setting.key, value);
    if (setting.names && m_headerTitleLabel) {
        const QString name = valueNow(*node, setting).toString(); // a register trims its name
        m_headerTitleLabel->setText(name.isEmpty() ? node->nodeType() : name);
    }
    if (setting.changesRows) scheduleUpdateProperties();
}

QWidget* PropertiesPanel::makeNumberEditor(NodeBase* node, const SettingSpec& setting)
{
    const QVariant value = valueNow(*node, setting);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(setting.decimals); // before the range, which it rounds
    spin->setRange(setting.low, setting.high);
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(setting.step);
    spin->setValue(value.isValid() && !value.toString().isEmpty() ? value.toDouble() : setting.value.isValid() ? setting.value.toDouble() : setting.low);
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, setting](double v) {
        const QVariant chosen = setting.optional && v <= setting.low ? QVariant(QString()) : QVariant(v);
        applySetting(node, setting, setting.fix ? setting.fix(chosen) : chosen);
    });
    return spin;
}

QWidget* PropertiesPanel::makeWholeEditor(NodeBase* node, const SettingSpec& setting)
{
    auto* spin = new QSpinBox();
    spin->setRange(int(setting.low), int(setting.high));
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(int(setting.step));
    spin->setValue(valueOrDefault(*node, setting).toInt());
    connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, setting](int v) {
        applySetting(node, setting, setting.fix ? setting.fix(v) : QVariant(v));
    });
    return spin;
}

QWidget* PropertiesPanel::makeChoiceEditor(NodeBase* node, const SettingSpec& setting)
{
    auto* combo = new QComboBox();
    for (int i = 0; i < setting.choices.size(); ++i) combo->addItem(setting.choices[i], setting.choiceValues.value(i, setting.choices[i]));
    combo->setCurrentIndex(choiceNow(*node, setting));
    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, setting, combo](int i) {
        if (i >= 0) applySetting(node, setting, combo->itemData(i));
    });
    return combo;
}

QWidget* PropertiesPanel::makeCheckEditor(NodeBase* node, const SettingSpec& setting)
{
    auto* check = new QCheckBox(setting.checkText);
    check->setChecked(valueOrDefault(*node, setting).toBool());
    connect(check, &QCheckBox::toggled, this, [this, node, setting](bool on) { applySetting(node, setting, on); });
    return check;
}

QWidget* PropertiesPanel::makeTextEditor(NodeBase* node, const SettingSpec& setting)
{
    auto* edit = new QLineEdit(valueOrDefault(*node, setting).toString());
    edit->setPlaceholderText(setting.special);
    connect(edit, &QLineEdit::textChanged, this, [this, node, setting](const QString& text) { applySetting(node, setting, text); });
    if (setting.bindable) {
        // A text such as @NAME names a variable, and the row then shows which one
        connect(edit, &QLineEdit::editingFinished, this, [this, node, key = setting.key]() {
            if (!m_updating && node->hasPropertyVariable(key)) scheduleUpdateProperties();
        });
    }
    return edit;
}
