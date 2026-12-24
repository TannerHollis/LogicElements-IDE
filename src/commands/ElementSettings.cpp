#include "stdafx.h"
#include "ElementSettings.h"
#include "Command.h"
#include "EditedProject.h"
#include "../elements/ElementSpec.h"
#include "../elements/ProjectSettings.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeFactory.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QJsonObject>
#include <algorithm>
#include <memory>

namespace {

/** All that an element of this kind has: from its description, its module, or the board that defines it */
QList<SettingSpec> settingsOf(const NodeBase& element)
{
    QList<SettingSpec> all;
    if (const auto* module = qobject_cast<const ModuleNode*>(&element); module && module->definition()) {
        for (const VariableDefinition* parameter : module->definition()->parameters()) all << parameterSetting(*parameter);
    }
    if (const ElementSpec* spec = ElementSpecs::find(element.nodeType())) {
        for (const QString& key : spec->keys()) all << *spec->setting(key);
    } else {
        for (const CustomPropertyDef& property : NodeFactory::instance()->getCustomNodeDefinition(element.nodeType()).properties) all << customSetting(property);
    }
    return all;
}

QString given(const QJsonValue& value) { return value.isString() ? '"' + value.toString() + '"' : value.toVariant().toString(); }

QVariant readNumber(const SettingSpec& setting, const QJsonValue& value)
{
    bool isNumber = value.isDouble();
    const double number = isNumber ? value.toDouble() : value.toString().toDouble(&isNumber);
    if (setting.optional && value.isString() && value.toString().isEmpty()) return QString();
    if (!isNumber || !std::isfinite(number)) throw CommandError(QString("%1 has to be a number%2, not %3.").arg(setting.key, setting.bindable ? ", or @ and the name of a variable" : "", given(value)));
    if (number < setting.low || number > setting.high) throw CommandError(QString("%1 has to be from %2 to %3%4, not %5.").arg(setting.key).arg(setting.low, 0, 'g', 10).arg(setting.high, 0, 'g', 10).arg(setting.suffix).arg(number, 0, 'g', 10));
    if (setting.decimals > 0) return number;
    if (number != std::floor(number)) throw CommandError(QString("%1 has to be a whole number, not %2.").arg(setting.key).arg(number, 0, 'g', 10));
    return int(number);
}

/** By its value, by what the inspector calls it, or as the lists have it: "2 (Float)" */
QVariant readChoice(const SettingSpec& setting, const QJsonValue& value)
{
    const QString wanted = value.isBool() ? QString::number(int(value.toBool())) : value.toVariant().toString().trimmed();
    QStringList known;
    for (int i = 0; i < setting.choices.size(); ++i) {
        const QVariant choice = setting.choiceValues.value(i, setting.choices[i]);
        const QString name = choice.toString() == setting.choices[i] ? setting.choices[i] : QString("%1 (%2)").arg(choice.toString(), setting.choices[i]);
        for (const QString& each : {choice.toString(), setting.choices[i], name}) {
            if (each.compare(wanted, Qt::CaseInsensitive) == 0) return choice;
        }
        known << name;
    }
    throw CommandError(QString("%1 has to be one of these, not %2: %3.").arg(setting.key, given(value), known.join(", ")));
}

QVariant readCheck(const SettingSpec& setting, const QJsonValue& value)
{
    const QString word = value.toVariant().toString().trimmed().toLower();
    if (word == "true" || word == "1") return true;
    if (word == "false" || word == "0") return false;
    throw CommandError(QString("%1 has to be true or false, not %2.").arg(setting.key, given(value)));
}

QVariant readText(const SettingSpec& setting, const QJsonValue& value, const NodeBase& element)
{
    const bool isList = element.getRawProperty(setting.key).typeId() == QMetaType::QVariantList;
    if (isList != value.isArray() || value.isObject()) throw CommandError(QString("%1 has to be %2.").arg(setting.key, isList ? "a list" : "a text or a number"));
    return value.toVariant();
}

QVariant read(const SettingSpec& setting, const QJsonValue& value, const NodeBase& element)
{
    switch (setting.kind) {
    case SettingSpec::Kind::Number: return setting.fix ? setting.fix(readNumber(setting, value)) : readNumber(setting, value);
    case SettingSpec::Kind::Word: return readChoice(setting, value);
    case SettingSpec::Kind::Check: return readCheck(setting, value);
    case SettingSpec::Kind::Text: return readText(setting, value, element);
    }
    return {};
}

/** A pin of the board, by its address or its name */
QString readAddress(const NodeBase& element, const QString& wanted, const BoardProfile& board)
{
    PinKind kind = PinKind::DigitalInput, given = kind;
    int index = 0;
    if (!BoardProfile::parsePinAddress(element.getProperty("address").toString(), &kind, &index)) return wanted; // a register
    if (BoardProfile::parsePinAddress(wanted, &given, &index)) {
        if (given == kind && index < board.pinCount(kind)) return BoardProfile::pinAddress(kind, index);
    } else {
        for (int i = 0; i < board.pinCount(kind); ++i) {
            if (board.getPinAlias(BoardProfile::pinAddress(kind, i)).compare(wanted.trimmed(), Qt::CaseInsensitive) == 0) return BoardProfile::pinAddress(kind, i);
        }
    }
    throw CommandError(QString("%1 has no %2 \"%3\". It has %4 to %5. The command pins lists them.")
                           .arg(board.name(), element.nodeType(), wanted, BoardProfile::pinAddress(kind, 0), BoardProfile::pinAddress(kind, qMax(0, board.pinCount(kind) - 1))));
}

void bind(NodeBase& element, const SettingSpec& setting, const QString& name, const EditPlace& place)
{
    if (!setting.bindable) throw CommandError(QString("%1 can't take its value from a variable.").arg(setting.key));
    const QList<VariableDefinition*> visible = place.graph->variables()->getVisibleVariables(place.graph->name(), place.module ? place.module->moduleId() : QString());
    const auto found = std::find_if(visible.begin(), visible.end(), [&](const VariableDefinition* each) { return each->name().compare(name, Qt::CaseInsensitive) == 0; });
    if (found == visible.end()) throw CommandError(QString("%1 has no variable \"%2\". Make it first, with set_variable.").arg(place.name(), name));
    if (auto* module = qobject_cast<ModuleNode*>(&element)) module->clearParameterOverride(setting.key);
    element.setPropertyVariable(setting.key, (*found)->name());
}

/** What a new element has */
void reset(NodeBase& element, const SettingSpec& setting)
{
    if (element.hasPropertyVariable(setting.key)) element.clearPropertyVariable(setting.key);
    auto* module = qobject_cast<ModuleNode*>(&element);
    if (module && module->definition() && module->definition()->hasParameter(setting.key)) {
        module->clearParameterOverride(setting.key);
        return;
    }
    const std::unique_ptr<NodeBase> fresh(NodeFactory::instance()->createNode(element.nodeType()));
    const QVariant value = fresh ? fresh->getProperty(setting.key) : QVariant();
    if (!value.isValid() && !setting.value.isValid() && !setting.optional) throw CommandError(QString("%1 has no value of its own to go back to. Give one.").arg(setting.key));
    setting.apply(element, value.isValid() ? value : setting.value.isValid() ? setting.value : QVariant(QString()));
}

} // namespace

void ElementSettings::set(NodeBase& element, const QString& key, const QJsonValue& value, const EditPlace& place, const BoardProfile& board)
{
    const QList<SettingSpec> known = settingsOf(element);
    const auto found = std::find_if(known.begin(), known.end(), [&](const SettingSpec& each) { return each.key == key; });
    if (found == known.end()) {
        QStringList keys;
        for (const SettingSpec& each : known) keys << each.key;
        throw CommandError(QString("%1 has no setting \"%2\". It has %3.").arg(element.nodeType(), key, keys.isEmpty() ? "none" : keys.join(", ")));
    }
    const SettingSpec& setting = *found;
    const bool isAddress = element.isBoardPin() && key == "address";
    if (element.isBoardPin() && key == "alias") throw CommandError("An input or output has the name of its pin. Use name_pin to change that.");

    if (value.isNull()) return reset(element, setting);
    const QString text = value.toString().trimmed();
    if (text.size() > 1 && text.startsWith('@')) return bind(element, setting, text.section(" = ", 0, 0).mid(1).trimmed(), place); // the lists show "@NAME = 5"

    const QVariant wanted = isAddress ? QVariant(readAddress(element, text, board)) : read(setting, value, element);
    if (element.hasPropertyVariable(key)) element.clearPropertyVariable(key);
    setting.apply(element, wanted);
    if (isAddress) { // with the pin comes its name
        const auto alias = std::find_if(known.begin(), known.end(), [](const SettingSpec& each) { return each.key == "alias"; });
        alias->apply(element, board.getPinAlias(wanted.toString()));
    }
}

void ElementSettings::setAll(NodeBase& element, const QJsonObject& settings, const EditPlace& place, const BoardProfile& board)
{
    // A data type or a mode first: what the others can be depends on it
    const QList<SettingSpec> known = settingsOf(element);
    const auto isFirst = [&](const QString& key) { return std::any_of(known.begin(), known.end(), [&](const SettingSpec& each) { return each.key == key && each.changesRows; }); };
    QStringList keys = settings.keys();
    std::stable_partition(keys.begin(), keys.end(), isFirst);
    for (const QString& key : keys) set(element, key, settings[key], place, board);
    element.syncConfiguration();
}

void ElementSettings::rename(NodeBase& element, const QString& name)
{
    if (name.trimmed().isEmpty()) throw CommandError("The new name is empty.");
    if (element.isBoardPin()) throw CommandError("An input or output has the name of its pin. Use name_pin to change that.");
    const QList<SettingSpec> known = settingsOf(element);
    for (const char* key : {"tag_name", "port_name", "subtitle", "alias"}) {
        const auto setting = std::find_if(known.begin(), known.end(), [&](const SettingSpec& each) { return each.key == key; });
        if (setting == known.end()) continue;
        setting->apply(element, name.trimmed());
        return;
    }
    element.setTitle(name.trimmed());
}
