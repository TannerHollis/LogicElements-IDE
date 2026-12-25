#include "stdafx.h"
#include "SimulationSteps.h"
#include "Command.h"
#include <cmath>

namespace {

struct Field
{
    QString name, type, help;
};

const QList<Field>& stepFields()
{
    static const QList<Field> all{
        {"at_ms", "number", "When it happens, from the start. Without it and when: at the start"},
        {"when", "string", "Instead of at_ms: a signal that is on or off. The step happens each time it turns on"},
        {"is", "boolean", "With when: false for each time it turns off"},
        {"after_ms", "number", "With when: how much later, such as the time that a breaker takes to open"},
        {"set", "object", "The new values, by signal: true or false, a number, or a wave. They stay until another step changes them"},
    };
    return all;
}

const QList<Field>& waveFields()
{
    static const QList<Field> all{
        {"peak", "number", "Its amplitude"},
        {"rms", "number", "Instead of peak"},
        {"hz", "number", "Its frequency. 60 without it"},
        {"degrees", "number", "Its angle. The wave is offset + peak * cos(360 * hz * t + degrees), with t from the start"},
        {"offset", "number", "What it swings around, such as the middle of the range of the converter"},
    };
    return all;
}

/** Each field is known, and has its type */
void check(const QJsonObject& given, const QList<Field>& fields, const QString& what)
{
    for (auto it = given.begin(); it != given.end(); ++it) {
        const auto field = std::find_if(fields.begin(), fields.end(), [&](const Field& each) { return each.name == it.key(); });
        if (field == fields.end()) {
            QStringList names;
            for (const Field& each : fields) names << each.name;
            throw CommandError(QString("%1 doesn't take \"%2\". It takes %3.").arg(what, it.key(), names.join(", ")));
        }
        const QString type = it->isBool() ? "boolean" : it->isDouble() ? "number" : it->isString() ? "string" : it->isObject() ? "object" : QString();
        if (type != field->type) throw CommandError(QString("\"%1\" has to be of the type %2.").arg(it.key(), field->type));
    }
}

InputValue readValue(const QString& signal, const QJsonValue& given)
{
    InputValue value;
    value.isBoolean = given.isBool();
    if (given.isBool() || given.isDouble()) {
        value.level = given.isBool() ? double(given.toBool()) : given.toDouble();
        return value;
    }
    const QJsonObject wave = given.toObject();
    if (!given.isObject() || wave.contains("peak") == wave.contains("rms")) throw CommandError(QString("%1 needs true or false, a number, or a wave with either peak or rms.").arg(signal));
    check(wave, waveFields(), "A wave");
    value.isWave = true;
    value.level = wave["offset"].toDouble();
    value.peak = wave.contains("rms") ? wave["rms"].toDouble() * std::sqrt(2.0) : wave["peak"].toDouble();
    value.hz = wave["hz"].toDouble(60);
    value.degrees = wave["degrees"].toDouble();
    return value;
}

SimulationStep readStep(const QJsonObject& given)
{
    check(given, stepFields(), "A step");
    SimulationStep step;
    step.when = given["when"].toString().trimmed();
    if (given.contains("when") && step.when.isEmpty()) throw CommandError("\"when\" is empty.");
    if (!step.when.isEmpty() && given.contains("at_ms")) throw CommandError("It has either at_ms or when, not both.");
    if (step.when.isEmpty() && (given.contains("is") || given.contains("after_ms"))) throw CommandError("\"is\" and \"after_ms\" need \"when\".");
    step.atMs = given["at_ms"].toDouble();
    step.is = given["is"].toBool(true);
    step.afterMs = given["after_ms"].toDouble();
    if (step.atMs < 0 || step.afterMs < 0) throw CommandError("A time can't be negative.");
    const QJsonObject set = given["set"].toObject();
    if (set.isEmpty()) throw CommandError("\"set\" is missing.");
    for (auto it = set.begin(); it != set.end(); ++it) step.set.append({it.key(), readValue(it.key(), *it)});
    return step;
}

QJsonObject propertiesOf(const QList<Field>& fields)
{
    QJsonObject properties;
    for (const Field& each : fields) properties[each.name] = QJsonObject{{"type", each.type}, {"description", each.help}};
    return properties;
}

} // namespace

double InputValue::at(double seconds) const
{
    constexpr double Turn = 6.283185307179586;
    return isWave ? level + peak * std::cos(Turn * std::fmod(hz * seconds, 1.0) + Turn * degrees / 360) : level;
}

QList<SimulationStep> SimulationSteps::read(const QJsonArray& steps)
{
    QList<SimulationStep> all;
    for (const QJsonValue& each : steps) {
        try {
            all.append(readStep(each.toObject()));
        } catch (const CommandError& error) {
            throw CommandError(QString("Step %1: %2").arg(all.size() + 1).arg(error.text()));
        }
    }
    return all;
}

QJsonObject SimulationSteps::schema()
{
    QJsonObject properties = propertiesOf(stepFields()), set = properties["set"].toObject();
    const QJsonObject wave{{"type", "object"}, {"properties", propertiesOf(waveFields())}, {"additionalProperties", false}};
    set["additionalProperties"] = QJsonObject{{"anyOf", QJsonArray{QJsonObject{{"type", "boolean"}}, QJsonObject{{"type", "number"}}, wave}}};
    properties["set"] = set;
    return {{"type", "object"}, {"properties", properties}, {"required", QJsonArray{"set"}}, {"additionalProperties", false}};
}

QString SimulationSteps::help()
{
    QString text = "The steps are a list in JSON, in a file or as it is:\n\n"
                   "  [{\"set\": {\"%DIN0\": true, \"%AIN0\": {\"rms\": 0.2, \"offset\": 1.65}}},\n"
                   "   {\"at_ms\": 100, \"set\": {\"%AIN0\": {\"rms\": 0.9, \"offset\": 1.65}}},\n"
                   "   {\"when\": \"%DOUT0\", \"after_ms\": 50, \"set\": {\"%DIN0\": false}}]\n\n";
    for (const Field& each : stepFields()) text += QString("  %1 %2.\n").arg(each.name, -9).arg(each.help);
    text += "\nA wave has:\n\n";
    for (const Field& each : waveFields()) text += QString("  %1 %2.\n").arg(each.name, -9).arg(each.help);
    return text;
}
