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
    QJsonArray elementsArray;
    CircuitWriting writing(board);

    for (const CircuitElement& element : circuit.elements) {
        const QString type = element.nodeType().toUpper();
        if (type == "REGION") continue; // Visual organization region only

        QJsonObject el;
        el["name"] = element.compilerName();

        writeElement(element, el, writing);

        if ((element.isBooleanGate() || type == "NOT") && element.getProperty("invertOut").toBool()) {
            QString curType = el["type"].toString();
            if (curType == "AND") el["type"] = "NAND";
            else if (curType == "NAND") el["type"] = "AND";
            else if (curType == "OR") el["type"] = "NOR";
            else if (curType == "NOR") el["type"] = "OR";
            else el["invert_out"] = true;
        }

        // A frequency that comes from a variable is only known now
        auto bound = [&element](const char* key) { return element.propertyVariableBindings().contains(key) || element.properties().value(key).toString().startsWith('@'); };
        if (element.nodeType() == "FIR_FILTER" && element.getProperty("filter_type").toString() != "Custom" && (bound("taps") || bound("cutoff_hz") || bound("cutoff2_hz"))) {
            el["coefficients"] = FilterDesign::text(FilterDesign::fir(element.getProperty("filter_type").toString(), element.getProperty("window_type").toString(),
                                                                     FilterDesign::firTaps(element), element.getProperty("cutoff_hz", 100.0).toDouble(),
                                                                     element.getProperty("cutoff2_hz", 200.0).toDouble(), scanRateHz));
        } else if (type == "LPF" && bound("cutoff_hz")) {
            el["alpha"] = qBound(0.001, 1.0 - std::exp(-2.0 * 3.141592653589793 * element.getProperty("cutoff_hz").toDouble() / qMax(1, scanRateHz)), 1.0);
        }

        elementsArray.append(el);
    }

    QJsonArray netsArray;
    for (const CircuitWire& wire : circuit.wires) {
        const CircuitElement& source = circuit.elementAt(wire.from);
        // The pin of an analog input is called Val on the sheet
        const QString output = source.nodeType().compare("AnalogInput", Qt::CaseInsensitive) == 0 ? QString("out") : wire.from.pin.toLower();
        netsArray.append(QJsonObject{{"output", QJsonObject{{"name", source.compilerName()}, {"port", output}}},
                                     {"inputs", QJsonArray{QJsonObject{{"name", circuit.elementAt(wire.to).compilerName()}, {"port", wire.to.pin.toLower()}}}}});
    }

    // Variables
    QJsonObject variablesObj;
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        if (it.value().typeId() == QMetaType::Bool) {
            variablesObj[it.key()] = it.value().toBool() ? 1 : 0;
        } else if (it.value().typeId() == QMetaType::Double || it.value().typeId() == QMetaType::Float) {
            variablesObj[it.key()] = it.value().toDouble();
        } else if (it.value().typeId() == QMetaType::Int || it.value().typeId() == QMetaType::LongLong) {
            variablesObj[it.key()] = it.value().toInt();
        } else {
            QString s = it.value().toString().trimmed();
            if (s.compare("true", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 1;
            } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 0;
            } else {
                bool ok = false;
                double d = s.toDouble(&ok);
                if (ok && !s.contains('.')) {
                    variablesObj[it.key()] = static_cast<int>(d);
                } else if (ok) {
                    variablesObj[it.key()] = d;
                } else if (!s.isEmpty()) {
                    variablesObj[it.key()] = s;
                }
            }
        }
    }
    QSet<QString> ofModules;
    if (variablesObj.isEmpty() && VariableManager::instance()) {
        QSet<QString> ofSheets;
        const auto inModule = [](const VariableDefinition* vd) { return vd->scope() == VariableScope::Module || vd->scope() == VariableScope::ModuleParameter; };
        for (VariableDefinition* vd : VariableManager::instance()->getAllVariables()) if (vd && !inModule(vd)) ofSheets.insert(vd->name());
        for (VariableDefinition* vd : VariableManager::instance()->getAllVariables()) {
            if (vd && inModule(vd)) {
                if (ofSheets.contains(vd->name())) continue;
                ofModules.insert(vd->name());
            }
            if (vd && !vd->name().isEmpty()) {
                QVariant v = vd->defaultValue().isValid() ? vd->defaultValue() : vd->currentValue();
                if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                    variablesObj[vd->name()] = v.toBool() ? 1 : 0;
                } else if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) {
                    variablesObj[vd->name()] = v.toDouble();
                } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                    variablesObj[vd->name()] = v.toInt();
                } else {
                    QString s = v.toString().trimmed();
                    if (s.compare("true", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 1;
                    } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 0;
                    } else {
                        bool ok = false;
                        double d = s.toDouble(&ok);
                        if (ok && !s.contains('.')) {
                            variablesObj[vd->name()] = static_cast<int>(d);
                        } else if (ok) {
                            variablesObj[vd->name()] = d;
                        } else if (!s.isEmpty()) {
                            variablesObj[vd->name()] = s;
                        }
                    }
                }
            }
        }
    }

    // Formulas go out as values, because the compiler doesn't know conditions like "A > 5 ? 1 : 2".
    // One that the IDE can't work out goes as it is, so that the compiler reports it.
    QMap<QString, QString> formulas;
    for (auto it = variablesObj.constBegin(); it != variablesObj.constEnd(); ++it) formulas[it.key()] = it.value().toVariant().toString();
    const auto values = VariableEvaluator::evaluateAll(formulas);
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (variablesObj[it.key()].isString() && it->isValid) variablesObj[it.key()] = it->numericValue;
        // Each copy of a module has its own values, and its elements carry them. The compiler would prefer the ones from here.
        if (ofModules.contains(it.key()) && it->isValid) variablesObj.remove(it.key());
    }

    // Aliases. Only pins and registers have a fixed place that a name can stand for.
    QJsonObject aliasesObj;
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        QString addr = BoardProfile::normalizeAddressKey(it.key().trimmed());
        QString al = it.value().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            aliasesObj[al] = addr;
        }
    }
    for (const CircuitElement& element : circuit.elements) {
        QString al = element.getProperty("alias").toString().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            QString typeUpper = element.nodeType().toUpper();
            bool isRegisterNode = (typeUpper == "BOOLREGISTER" || typeUpper == "INTREGISTER" ||
                                   typeUpper == "FLOATREGISTER" || typeUpper == "COMPLEXREGISTER");
            if (isRegisterNode) {
                aliasesObj[al] = element.compilerName();
            } else {
                QString explicitAddr = writing.addresses.value(&element).trimmed();
                if (explicitAddr.isEmpty()) {
                    explicitAddr = element.getProperty("address").toString().trimmed();
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    explicitAddr = QString("%AIN%1").arg(element.getProperty("channel").toInt());
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT")) {
                    explicitAddr = QString("%AOUT%1").arg(element.getProperty("channel").toInt());
                }
                if (!explicitAddr.isEmpty()) {
                    aliasesObj[al] = BoardProfile::normalizeAddressKey(explicitAddr);
                }
            }
        }
    }

    QJsonObject root;
    root["name"] = projectName;
    if (scanRateHz > 0) {
        root["scan_rate_hz"] = scanRateHz;
    }
    if (safetyMarginPct > 0) {
        root["safety_margin_pct"] = safetyMarginPct;
    }
    if (!variablesObj.isEmpty()) {
        root["variables"] = variablesObj;
    }
    if (!aliasesObj.isEmpty()) {
        root["aliases"] = aliasesObj;
    }

    // Sequence of events. The compiler keeps the order, so channel i on the board is signal i here.
    const SerProgram ser = serProgram(circuit, serCfg, aliases);
    if (!ser.watched.isEmpty()) {
        QJsonArray channels;
        for (const SerProgram::Signal& signal : ser.watched) {
            channels.append(QJsonObject{{"address", signal.element}, {"trigger", signal.edge}});
        }
        root["ser"] = QJsonObject{{"enabled", true}, {"capacity", ser.capacity}, {"channels", channels}};
    }

    // Event Recorder. Signals go by element name, because the compiler numbers the registers itself.
    const QList<RecordedLevel> levels = recordedLevels(circuit, eventRecCfg, aliases);
    if (!levels.isEmpty()) {
        QJsonArray levelArray;
        for (const RecordedLevel& level : levels) {
            QJsonArray registers;
            for (const RecordedLevel::Channel& channel : level.channels) registers.append(channel.element);

            QJsonObject item;
            item["level"] = level.levelId;
            item["rate_div"] = level.rateDiv;
            item["length"] = level.length;
            item["pre_trigger"] = level.preTrigger;
            item["trigger"] = level.trigger;
            item["trigger_edge"] = level.triggerEdge;
            item["registers"] = registers;
            levelArray.append(item);
        }
        QJsonObject recorder;
        recorder["enabled"] = true;
        recorder["levels"] = levelArray;
        root["event_recorder"] = recorder;
    }

    expandElements(elementsArray, netsArray);
    root["elements"] = elementsArray;
    root["nets"] = netsArray;
    QJsonDocument doc(root);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}
