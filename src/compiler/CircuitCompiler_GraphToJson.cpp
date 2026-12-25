#include "stdafx.h"
#include "../elements/FilterDesign.h"
#include "CircuitCompiler.h"
#include "RecordedLevel.h"
#include "SerProgram.h"
#include "ElementExpansion.h"
#include "ElementWriting.h"
#include "../boards/BoardProfile.h"
#include "../circuit/Circuit.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../models/RecordingConfig.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>
#include <cmath>

namespace {

/** An element with an inverted output becomes the opposite gate, if there is one */
void invertOutput(QJsonObject& el)
{
    static const QMap<QString, QString> opposite = {{"AND", "NAND"}, {"NAND", "AND"}, {"OR", "NOR"}, {"NOR", "OR"}};
    const QString type = el["type"].toString();
    if (opposite.contains(type)) el["type"] = opposite[type];
    else el["invert_out"] = true;
}

/** Works out the coefficients of a filter whose frequency comes from a variable, because that is only known now */
void designFilter(const CircuitElement& element, QJsonObject& el, int scanRateHz)
{
    const auto bound = [&element](const char* key) { return element.propertyVariableBindings().contains(key) || element.properties().value(key).toString().startsWith('@'); };
    if (element.nodeType() == "FIR_FILTER" && element.getProperty("filter_type").toString() != "Custom" && (bound("taps") || bound("cutoff_hz") || bound("cutoff2_hz"))) {
        el["coefficients"] = FilterDesign::text(FilterDesign::fir(element.getProperty("filter_type").toString(), element.getProperty("window_type").toString(),
                                                                 FilterDesign::firTaps(element), element.getProperty("cutoff_hz", 100.0).toDouble(),
                                                                 element.getProperty("cutoff2_hz", 200.0).toDouble(), scanRateHz));
    } else if (element.nodeType().toUpper() == "LPF" && bound("cutoff_hz")) {
        el["alpha"] = qBound(0.001, 1.0 - std::exp(-2.0 * 3.141592653589793 * element.getProperty("cutoff_hz").toDouble() / qMax(1, scanRateHz)), 1.0);
    }
}

QJsonArray elementsOf(const Circuit& circuit, CircuitWriting& writing, int scanRateHz)
{
    QJsonArray elements;
    for (const CircuitElement& element : circuit.elements) {
        const QString type = element.nodeType().toUpper();
        if (type == "REGION") continue; // Visual organization region only

        QJsonObject el;
        el["name"] = element.compilerName();
        writeElement(element, el, writing);
        if ((element.isBooleanGate() || type == "NOT") && element.getProperty("invertOut").toBool()) invertOutput(el);
        designFilter(element, el, scanRateHz);
        elements.append(el);
    }
    return elements;
}

QJsonArray netsOf(const Circuit& circuit)
{
    QJsonArray nets;
    for (const CircuitWire& wire : circuit.wires) {
        const CircuitElement& source = circuit.elementAt(wire.from);
        // The pin of an analog input is called Val on the sheet
        const QString output = source.nodeType().compare("AnalogInput", Qt::CaseInsensitive) == 0 ? QString("out") : wire.from.pin.toLower();
        nets.append(QJsonObject{{"output", QJsonObject{{"name", source.compilerName()}, {"port", output}}},
                                {"inputs", QJsonArray{QJsonObject{{"name", circuit.elementAt(wire.to).compilerName()}, {"port", wire.to.pin.toLower()}}}}});
    }
    return nets;
}

struct Variables
{
    QJsonObject values;
    QSet<QString> ofModules; ///< The ones that only modules have

    void add(const QString& name, const QVariant& value, DataType type)
    {
        const QJsonValue written = compilerValue(value, type);
        if (!written.isUndefined()) values[name] = written;
    }
};

/** The variables of the project. If a sheet and a module have one with the same name, it's the one of the sheet. */
Variables projectVariables(const VariableManager* project)
{
    Variables variables;
    if (!project) return variables;
    const QList<VariableDefinition*> all = project->getAllVariables();
    const auto inModule = [](const VariableDefinition* vd) { return vd->scope() == VariableScope::Module || vd->scope() == VariableScope::ModuleParameter; };
    QSet<QString> ofSheets;
    for (const VariableDefinition* vd : all) {
        if (vd && !inModule(vd)) ofSheets.insert(vd->name());
    }
    for (const VariableDefinition* vd : all) {
        if (!vd || vd->name().isEmpty()) continue;
        if (inModule(vd)) {
            if (ofSheets.contains(vd->name())) continue;
            variables.ofModules.insert(vd->name());
        }
        variables.add(vd->name(), vd->defaultValue().isValid() ? vd->defaultValue() : vd->currentValue(), vd->dataType());
    }
    return variables;
}

/**
 * Formulas go out as values, because the compiler doesn't know conditions like "A > 5 ? 1 : 2".
 * One that the IDE can't work out goes as it is, so that the compiler reports it.
 */
QJsonObject withoutFormulas(Variables variables)
{
    QJsonObject& written = variables.values;
    QMap<QString, QString> formulas;
    for (auto it = written.constBegin(); it != written.constEnd(); ++it) formulas[it.key()] = it.value().toVariant().toString();
    const auto values = VariableEvaluator::evaluateAll(formulas);
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (written[it.key()].isString() && it->isValid) written[it.key()] = it->numericValue;
        // Each copy of a module has its own values, and its elements carry them. The compiler would prefer the ones from here.
        if (variables.ofModules.contains(it.key()) && it->isValid) written.remove(it.key());
    }
    return written;
}

QJsonObject variablesFor(const QMap<QString, QVariant>& given, const VariableManager* project)
{
    Variables variables;
    for (auto it = given.begin(); it != given.end(); ++it) variables.add(it.key(), it.value(), DataType::String);
    return withoutFormulas(variables.values.isEmpty() ? projectVariables(project) : variables);
}

/** What a name for this element stands for: a pin, a register, or nothing */
QString placeOf(const CircuitElement& element, const CircuitWriting& writing)
{
    const QString type = element.nodeType().toUpper();
    if (type == "BOOLREGISTER" || type == "INTREGISTER" || type == "FLOATREGISTER" || type == "COMPLEXREGISTER") return element.compilerName();

    QString address = writing.addresses.value(&element).trimmed();
    if (address.isEmpty()) address = element.getProperty("address").toString().trimmed();
    if (address.isEmpty() && (type == "ANALOGINPUT" || type == "ANALOG_INPUT")) address = QString("%AIN%1").arg(element.getProperty("channel").toInt());
    if (address.isEmpty() && (type == "ANALOGOUTPUT" || type == "ANALOG_OUTPUT")) address = QString("%AOUT%1").arg(element.getProperty("channel").toInt());
    return address.isEmpty() ? QString() : BoardProfile::normalizeAddressKey(address);
}

/** Only pins and registers have a fixed place that a name can stand for. The names of elements win over those of pins. */
QJsonObject aliasesFor(const Circuit& circuit, const CircuitWriting& writing, const QMap<QString, QString>& pinAliases)
{
    const auto fits = [](const QString& alias) { return !alias.isEmpty() && alias.length() <= 7; };
    QJsonObject aliases;
    for (auto it = pinAliases.begin(); it != pinAliases.end(); ++it) {
        const QString alias = it.value().trimmed();
        if (fits(alias)) aliases[alias] = BoardProfile::normalizeAddressKey(it.key().trimmed());
    }
    for (const CircuitElement& element : circuit.elements) {
        const QString alias = element.getProperty("alias").toString().trimmed();
        if (!fits(alias)) continue;
        const QString place = placeOf(element, writing);
        if (!place.isEmpty()) aliases[alias] = place;
    }
    for (auto it = circuit.moreNames.begin(); it != circuit.moreNames.end(); ++it) aliases[it.key()] = it.value();
    return aliases;
}

/** The compiler keeps the order, so channel i on the board is signal i here. */
QJsonObject serOf(const SerProgram& ser)
{
    QJsonArray channels;
    for (const SerProgram::Signal& signal : ser.watched) {
        channels.append(QJsonObject{{"address", signal.element}, {"trigger", signal.edge}});
    }
    return QJsonObject{{"enabled", true}, {"capacity", ser.capacity}, {"channels", channels}};
}

/** Signals go by element name, because the compiler numbers the registers itself. */
QJsonObject eventRecorderOf(const QList<RecordedLevel>& levels)
{
    QJsonArray written;
    for (const RecordedLevel& level : levels) {
        QJsonArray registers;
        for (const RecordedLevel::Channel& channel : level.channels) registers.append(channel.element);
        written.append(QJsonObject{{"level", level.levelId}, {"rate_div", level.rateDiv}, {"length", level.length}, {"pre_trigger", level.preTrigger},
                                   {"trigger", level.trigger}, {"trigger_edge", level.triggerEdge}, {"registers", registers}});
    }
    return QJsonObject{{"enabled", true}, {"levels", written}};
}

} // namespace

QString CircuitCompiler::graphToJson(const Circuit& circuit,
                                     const BoardProfile& board,
                                     const QString& projectName,
                                     const QMap<QString, QString>& aliases,
                                     const QMap<QString, QVariant>& variables,
                                     int scanRateHz,
                                     int safetyMarginPct,
                                     const EventRecorderConfig& eventRecCfg,
                                     const SerConfig& serCfg)
{
    CircuitWriting writing(board);
    QJsonArray elements = elementsOf(circuit, writing, scanRateHz); // first, because it fills in the addresses
    QJsonArray nets = netsOf(circuit);
    expandElements(elements, nets);

    QJsonObject root;
    root["name"] = projectName;
    if (scanRateHz > 0) root["scan_rate_hz"] = scanRateHz;
    if (safetyMarginPct > 0) root["safety_margin_pct"] = safetyMarginPct;

    const QJsonObject variablesObj = variablesFor(variables, circuit.variables);
    if (!variablesObj.isEmpty()) root["variables"] = variablesObj;
    const QJsonObject aliasesObj = aliasesFor(circuit, writing, aliases);
    if (!aliasesObj.isEmpty()) root["aliases"] = aliasesObj;

    const SerProgram ser = serProgram(circuit, serCfg, aliases);
    if (!ser.watched.isEmpty()) root["ser"] = serOf(ser);
    const QList<RecordedLevel> levels = recordedLevels(circuit, eventRecCfg, aliases);
    if (!levels.isEmpty()) root["event_recorder"] = eventRecorderOf(levels);

    root["elements"] = elements;
    root["nets"] = nets;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}
