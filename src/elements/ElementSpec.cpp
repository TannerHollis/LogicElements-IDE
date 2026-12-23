#include "stdafx.h"
#include "ElementSpec.h"
#include "../utils/HelpManager.h"
#include "../nodes/NodePin.h"
#include "../canvas/NodeGraphicsScene.h"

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
    if (category == "Complex Math & Phasors") return true; // the runtime has the conversions only with complex numbers, real pins or not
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
        addMathAndLogic(list);
        addTimersAndSignals(list);
        addFilters(list);
        addComplex(list);
        addMeasurement(list);
        addOwnClasses(list);
        return list;
    }();
    return specs;
}

const ElementSpec* find(const QString& type)
{
    static const QHash<QString, const ElementSpec*> byName = [] {
        QHash<QString, const ElementSpec*> names;
        for (const ElementSpec& spec : all()) {
            names.insert(spec.type.toUpper(), &spec);
            if (!spec.nodeType.isEmpty()) names.insert(spec.nodeType.toUpper(), &spec);
            for (const QString& alias : spec.aliases) names.insert(alias.toUpper(), &spec);
        }
        return names;
    }();
    return byName.value(type.toUpper());
}

QVariant valueOf(const SettingSpec& setting, const ElementData& node)
{
    QVariant value = node.getProperty(setting.key);
    for (int i = 0; !value.isValid() && i < setting.oldKeys.size(); ++i) value = node.getProperty(setting.oldKeys[i]);
    return value;
}

QVariant valueOrDefault(const SettingSpec& setting, const ElementData& node)
{
    const QVariant value = valueOf(setting, node);
    return value.isValid() ? value : setting.value;
}

static bool same(const QVariant& a, const QVariant& b)
{
    if (a.typeId() == QMetaType::QString || b.typeId() == QMetaType::QString) return a.toString().compare(b.toString(), Qt::CaseInsensitive) == 0;
    return std::abs(a.toDouble() - b.toDouble()) <= 1e-9;
}

void writeSettings(const ElementSpec& spec, const ElementData& node, QJsonObject& el)
{
    el["type"] = !spec.jsonType.isEmpty() ? spec.jsonType : node.nodeType().toUpper();
    QSet<QString> done;
    for (const SettingSpec& s : spec.settings) {
        if (s.send == SettingSpec::Send::Never || done.contains(s.key)) continue;
        done.insert(s.key);
        if (s.sentWhen && !s.sentWhen(node)) continue;
        QVariant value = valueOf(s, node);
        const bool set = value.isValid() && !value.toString().isEmpty();
        if (!set) {
            if (s.send != SettingSpec::Send::Always || !s.value.isValid()) continue; // the compiler knows what to use instead
            value = s.value;
        }
        if (s.send == SettingSpec::Send::IfChanged && same(value, s.value)) continue;
        SettingSpec::Format format = s.format;
        if (format == SettingSpec::Format::Auto) {
            format = s.kind == SettingSpec::Kind::Word || s.kind == SettingSpec::Kind::Text ? SettingSpec::Format::Text : s.kind == SettingSpec::Kind::Check ? SettingSpec::Format::Bool
                   : s.decimals == 0 ? SettingSpec::Format::Int : SettingSpec::Format::Double;
        }
        const QString name = s.json.isEmpty() ? s.key : s.json;
        switch (format) {
        case SettingSpec::Format::Int: el[name] = value.toInt(); break;
        case SettingSpec::Format::Double: el[name] = value.toDouble(); break;
        case SettingSpec::Format::Bool: el[name] = value.toBool(); break;
        case SettingSpec::Format::Lower: el[name] = value.toString().toLower(); break;
        default: el[name] = value.toString(); break;
        }
    }
    if (spec.save) spec.save(node, el);
}

bool usesProtection(const QString& type)
{
    const ElementSpec* spec = find(type);
    return spec && spec->usesProtection();
}

bool usesDsp(const QString& type)
{
    const ElementSpec* spec = find(type);
    return spec && spec->dsp;
}

bool usesComplex(const QString& type)
{
    // Elements that have no description yet
    static const QSet<QString> others{"COMPLEXREGISTER", "COMPLEX_REGISTER"};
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
    d.displayName = spec.helpName.isEmpty() ? spec.name : spec.helpName;
    d.category = spec.helpCategory.isEmpty() ? spec.category : spec.helpCategory;
    d.standard = spec.standard;
    d.summary = spec.helpSummary.isEmpty() ? spec.summary : spec.helpSummary;
    d.detailedDescription = spec.details;
    d.formulaOrTiming = spec.formula;
    auto pin = [](const PinSpec& p) { return PinDocInfo{p.docName.isEmpty() ? p.name : p.docName, p.docType.isEmpty() ? typeName(p.type) : p.docType, p.help}; };
    for (const PinSpec& p : spec.inputs) if (!p.help.isEmpty()) d.inputs.append(pin(p));
    for (const PinSpec& p : spec.outputs) if (!p.help.isEmpty()) d.outputs.append(pin(p));
    for (const SettingSpec& s : spec.settings) {
        if (s.help.isEmpty()) continue;
        const QString type = !s.docType.isEmpty() ? s.docType : s.kind == SettingSpec::Kind::Word || s.kind == SettingSpec::Kind::Text ? "String" : s.kind == SettingSpec::Kind::Check ? "Bool"
                           : s.decimals == 0 ? "Integer" : "Float";
        const QString value = !s.docDefault.isEmpty() ? s.docDefault
                            : s.kind == SettingSpec::Kind::Check ? (s.value.toBool() ? "true" : "false")
                            : s.kind == SettingSpec::Kind::Number && s.decimals > 0 ? decimalText(s.value.toDouble())
                            : s.value.toString();
        d.parameters.append({!s.docName.isEmpty() ? s.docName : !s.json.isEmpty() ? s.json : s.key, type, value, s.help});
    }
    d.markdownFile = spec.docFile;
    d.markdownAnchor = spec.anchor;
    d.exampleJson = spec.example;
    d.exampleDisasm = spec.disasm;
    return d;
}

} // namespace ElementSpecs

SpecNode::SpecNode(const ElementSpec& spec, QGraphicsItem* parent)
    : NodeBase(spec.nodeType.isEmpty() ? spec.type : spec.nodeType, parent)
{
    if (!spec.pinsOf) {
        for (const PinSpec& p : spec.inputs) addInputPin(p.name, p.type);
        for (const PinSpec& p : spec.outputs) addOutputPin(p.name, p.type);
    }
    for (const SettingSpec& s : spec.settings)
        if (s.stored && s.value.isValid() && !getProperty(s.key).isValid()) setProperty(s.key, s.value);
    for (const auto& [key, value] : spec.properties) setProperty(key, value);
    if (spec.pinsOf) matchPins(spec); // after the settings it depends on
    setTitle(spec.title); // after the settings, which may make a title of their own
    if (spec.made) spec.made(*this);
    setBackgroundColor(spec.color);
}

void SpecNode::setProperty(const QString& name, const QVariant& value)
{
    NodeBase::setProperty(name, value);
    const ElementSpec* now = spec();
    if (now && now->titleOf && now->titleFrom.contains(name)) setTitle(now->titleOf(*this));
    if (now && now->pinsOf && now->pinsFrom.contains(name)) matchPins(*now);
}

void SpecNode::syncConfiguration()
{
    NodeBase::syncConfiguration();
    if (const ElementSpec* now = spec(); now && now->pinsOf) matchPins(*now);
}

void SpecNode::matchPins(const ElementSpec& spec)
{
    QVector<PinSpec> inputs, outputs;
    spec.pinsOf(*this, inputs, outputs);
    auto match = [this](QList<NodePin*>& pins, const QVector<PinSpec>& wanted, bool input) {
        QList<NodePin*> old = pins;
        pins.clear();
        for (const PinSpec& p : wanted) {
            const auto same = std::find_if(old.begin(), old.end(), [&p](const NodePin* pin) { return pin->name() == p.name; });
            if (same != old.end()) {
                pins.append(*same);
                old.erase(same);
            } else if (input) {
                addInputPin(p.name, p.type);
            } else {
                addOutputPin(p.name, p.type);
            }
        }
        for (NodePin* pin : old) {
            if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto wires = pin->connections();
                for (NodeConnection* wire : wires) sheet->removeConnection(wire);
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    };
    match(m_inputPins, inputs, true);
    match(m_outputPins, outputs, false);
    updateNodeSize();
    layoutPins();
    update();
}
