#include "stdafx.h"
#include "ElementSpec.h"
#include "../utils/HelpManager.h"

QStringList ElementSpec::keys() const
{
    QStringList keys;
    for (const SettingSpec& s : settings)
        if (!keys.contains(s.key)) keys << s.key;
    return keys;
}

const SettingSpec* ElementSpec::setting(const QString& key) const
{
    for (const SettingSpec& s : settings)
        if (s.key == key) return &s;
    return nullptr;
}

bool ElementSpec::usesProtection() const
{
    return category == "Protection & Control";
}

bool ElementSpec::usesComplex() const
{
    for (const QVector<PinSpec>* pins : {&inputs, &outputs})
        for (const PinSpec& p : *pins)
            if (p.type == DataType::Complex) return true;
    return false;
}

namespace ElementSpecs {

const QVector<ElementSpec>& all()
{
    static const QVector<ElementSpec> specs = [] {
        QVector<ElementSpec> list;
        addProtection(list);
        return list;
    }();
    return specs;
}

const ElementSpec* find(const QString& type)
{
    for (const ElementSpec& spec : all())
        if (spec.type.compare(type, Qt::CaseInsensitive) == 0) return &spec;
    return nullptr;
}

void writeSettings(const ElementSpec& spec, const NodeBase& node, QJsonObject& el)
{
    el["type"] = spec.type;
    for (const QString& key : spec.keys()) {
        const QVariant value = node.getProperty(key);
        if (!value.isValid() || value.toString().isEmpty()) continue; // the compiler knows what to use instead
        switch (spec.setting(key)->kind) {
        case SettingSpec::Kind::Word: el[key] = value.toString(); break;
        case SettingSpec::Kind::Check: el[key] = value.toBool() ? 1.0 : 0.0; break; // the compiler reads settings as numbers
        case SettingSpec::Kind::Number: el[key] = value.toDouble(); break;
        }
    }
}

bool usesProtection(const QString& type)
{
    // Elements that have no description yet
    static const QSet<QString> others{"PID", "OVERCURRENT", "OVERCURRENT_51", "PHASOR_1P", "PHASOR_3P", "FREQ_EST", "SYM_COMP", "DIFF_87", "DIST_21", "PHASE_COMP"};
    const ElementSpec* spec = find(type);
    return spec ? spec->usesProtection() : others.contains(type.toUpper());
}

bool usesComplex(const QString& type)
{
    static const QSet<QString> others{"COMPLEXREGISTER", "COMPLEX_REGISTER", "RECT2POLAR", "POLAR2RECT", "PHASOR_SHIFT", "PHASOR_1P", "PHASOR_3P",
                                      "OVERCURRENT", "OVERCURRENT_51", "SYM_COMP", "DIFF_87", "DIST_21", "PHASE_COMP"};
    const ElementSpec* spec = find(type);
    return spec ? spec->usesComplex() : others.contains(type.toUpper());
}

QString typeName(DataType type)
{
    switch (type) {
    case DataType::Boolean: return "Bool";
    case DataType::Integer: return "Integer";
    case DataType::Float: return "Float";
    case DataType::Complex: return "Complex Phasor";
    default: return "Any";
    }
}

/** 60 as "60.0", 6.24 as "6.24" */
static QString decimalText(double value)
{
    QString text = QString::number(value, 'g', 10);
    return text.contains('.') || text.contains('e') ? text : text + ".0";
}

ElementDocInfo toDoc(const ElementSpec& spec)
{
    ElementDocInfo d;
    d.typeId = spec.type;
    d.displayName = spec.name;
    d.category = spec.category;
    d.standard = spec.standard;
    d.summary = spec.summary;
    d.detailedDescription = spec.details;
    d.formulaOrTiming = spec.formula;
    for (const PinSpec& p : spec.inputs) d.inputs.append({p.name, typeName(p.type), p.help});
    for (const PinSpec& p : spec.outputs) d.outputs.append({p.name, typeName(p.type), p.help});
    for (const SettingSpec& s : spec.settings) {
        if (s.help.isEmpty()) continue;
        const QString type = s.kind == SettingSpec::Kind::Word ? "String" : s.kind == SettingSpec::Kind::Check ? "Bool"
                           : s.decimals == 0 ? "Integer" : "Float";
        const QString value = !s.docDefault.isEmpty() ? s.docDefault
                            : s.kind == SettingSpec::Kind::Check ? (s.value.toBool() ? "true" : "false")
                            : s.kind == SettingSpec::Kind::Number && s.decimals > 0 ? decimalText(s.value.toDouble())
                            : s.value.toString();
        d.parameters.append({s.docName.isEmpty() ? s.key : s.docName, type, value, s.help});
    }
    d.markdownFile = "ELEMENTS.md";
    d.markdownAnchor = spec.anchor;
    d.exampleJson = spec.example;
    return d;
}

} // namespace ElementSpecs

SpecNode::SpecNode(const ElementSpec& spec, QGraphicsItem* parent)
    : NodeBase(spec.type, parent)
{
    for (const PinSpec& p : spec.inputs) addInputPin(p.name, p.type);
    for (const PinSpec& p : spec.outputs) addOutputPin(p.name, p.type);
    setTitle(spec.title);
    for (const SettingSpec& s : spec.settings)
        if (s.value.isValid() && !getProperty(s.key).isValid()) setProperty(s.key, s.value);
    setBackgroundColor(spec.color);
}
