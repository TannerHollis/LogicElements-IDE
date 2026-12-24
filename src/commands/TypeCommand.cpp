#include "stdafx.h"
#include "Command.h"
#include "OpenedProject.h"
#include "../elements/ElementSpec.h"
#include "../utils/HelpManager.h"
#include <QtCore/QMap>

namespace {

/** The type that elements in a project have */
QString typeOf(const ElementSpec& spec) { return spec.nodeType.isEmpty() ? spec.type : spec.nodeType; }

QJsonArray pinsOf(const QList<PinDocInfo>& pins)
{
    QJsonArray list;
    for (const PinDocInfo& pin : pins) list.append(QJsonObject{{"name", pin.name}, {"type", pin.type}, {"help", pin.description}});
    return list;
}

QJsonObject settingEntry(const SettingSpec& setting)
{
    QString label = setting.label.trimmed();
    if (label.endsWith(':')) label.chop(1);
    QJsonObject entry{{"key", setting.key}, {"help", setting.help}};
    if (!label.isEmpty()) entry["label"] = label;
    if (setting.value.isValid() && !setting.value.toString().isEmpty()) entry["default"] = QJsonValue::fromVariant(setting.value);
    if (!setting.suffix.trimmed().isEmpty()) entry["unit"] = setting.suffix.trimmed();
    if (setting.kind == SettingSpec::Kind::Number) {
        entry["min"] = setting.low;
        entry["max"] = setting.high;
    }
    QJsonArray choices;
    for (qsizetype i = 0; i < setting.choices.size(); ++i) {
        const QString value = setting.choiceValues.value(i).toString();
        choices.append(value.isEmpty() || value == setting.choices[i] ? setting.choices[i] : QString("%1 (%2)").arg(value, setting.choices[i]));
    }
    if (!choices.isEmpty()) entry["choices"] = choices;
    return entry;
}

QJsonObject typeEntry(const ElementSpec& spec)
{
    const ElementDocInfo help = ElementSpecs::toDoc(spec);
    QJsonObject entry{{"type", typeOf(spec)}, {"name", help.displayName}, {"category", help.category}, {"summary", help.summary}, {"inputs", pinsOf(help.inputs)}, {"outputs", pinsOf(help.outputs)}};
    if (!help.standard.isEmpty()) entry["standard"] = help.standard;
    if (!help.detailedDescription.isEmpty()) entry["details"] = help.detailedDescription;
    if (!help.formulaOrTiming.isEmpty()) entry["formula"] = help.formulaOrTiming;
    if (!spec.unsupported.isEmpty()) entry["does_not_compile"] = spec.unsupported;
    QJsonArray settings;
    for (const QString& key : spec.keys()) {
        if (const SettingSpec* setting = spec.setting(key); setting && !setting->help.isEmpty()) settings.append(settingEntry(*setting));
    }
    if (!settings.isEmpty()) entry["settings"] = settings;
    return entry;
}

QJsonObject customEntry(const CustomNodeDefinition& custom)
{
    const auto pins = [](const QList<CustomPinDef>& list) {
        QJsonArray entries;
        for (const CustomPinDef& pin : list) entries.append(QJsonObject{{"name", pin.name}, {"type", ElementSpecs::typeName(pin.dataType)}, {"help", pin.description}});
        return entries;
    };
    QJsonArray settings;
    for (const CustomPropertyDef& setting : custom.properties)
        settings.append(QJsonObject{{"key", setting.key}, {"label", setting.label}, {"help", setting.description}, {"default", QJsonValue::fromVariant(setting.defaultValue)}, {"unit", setting.unit}});
    return {{"type", custom.typeId}, {"name", custom.displayName}, {"category", custom.category}, {"summary", custom.description},
            {"inputs", pins(custom.inputs)}, {"outputs", pins(custom.outputs)}, {"settings", settings}, {"custom", true}};
}

} // namespace

CommandResult describeTypes(const QJsonObject& given)
{
    QList<CustomNodeDefinition> customs;
    if (given.contains("project")) customs = OpenedProject(given["project"].toString()).snapshot().board.customNodes();

    if (const QString type = given["type"].toString().trimmed(); !type.isEmpty()) {
        for (const CustomNodeDefinition& custom : customs) {
            if (custom.typeId.compare(type, Qt::CaseInsensitive) == 0) return {customEntry(custom)};
        }
        const ElementSpec* spec = ElementSpecs::find(type);
        if (!spec) throw CommandError(QString("There is no type \"%1\". Without a type, this lists them all. A custom element needs its project.").arg(type));
        return {typeEntry(*spec)};
    }

    const QString search = given["search"].toString().trimmed();
    QMap<QString, QJsonArray> categories;
    const auto add = [&](const QString& type, const QString& name, const QString& category, const QString& summary, const QString& more) {
        if (!search.isEmpty() && !QStringList{type, name, category, summary, more}.join('\n').contains(search, Qt::CaseInsensitive)) return;
        if (search.isEmpty()) categories[category].append(type);
        else categories[category].append(QJsonObject{{"type", type}, {"name", name}, {"summary", summary}});
    };
    for (const ElementSpec& spec : ElementSpecs::all()) add(typeOf(spec), spec.name, spec.category, spec.summary, spec.nodeType + "\n" + spec.type + "\n" + spec.standard + "\n" + spec.tags.join('\n'));
    for (const CustomNodeDefinition& custom : customs) add(custom.typeId, custom.displayName, custom.category, custom.description, {});
    if (categories.isEmpty()) throw CommandError(QString("No type has \"%1\" in its name or summary.").arg(search));

    QJsonObject result;
    for (auto it = categories.begin(); it != categories.end(); ++it) result[it.key()] = it.value();
    return {{{"categories", result}}};
}
