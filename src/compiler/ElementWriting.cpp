#include "stdafx.h"
#include "ElementWriting.h"
#include "../boards/BoardProfile.h"
#include "../elements/ElementSpec.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QJsonArray>

namespace {

void writeCustom(const CustomNodeDefinition& custom, QJsonObject& el)
{
    el["type"] = "LE_CUSTOM";
    el["custom_type"] = custom.typeId;
    el["function_id"] = static_cast<int>(custom.functionId);
}

/** The board pin of an I/O element: its address, or else the pin the board names like the element, or like its alias.
 *  Empty: none of them */
QString boardPin(const CircuitElement& e, const BoardProfile& board)
{
    QString address = e.getProperty("address").toString().trimmed();
    if (address.isEmpty()) address = board.resolvePinAlias(e.compilerName());
    const QString alias = e.getProperty("alias").toString().trimmed();
    if (address.isEmpty() && !alias.isEmpty()) address = board.resolvePinAlias(alias);
    return address;
}

/** Writes a register: its address, as %<letter><n> where only the number is given, and whether the board keeps it */
void writeRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing, const char* type, char letter)
{
    el["type"] = type;
    QString address = e.getProperty("address").toString().trimmed();
    if (!address.isEmpty()) {
        bool number = false;
        const int index = address.toInt(&number);
        if (number) address = QString("%%1%2").arg(letter).arg(index);
        writing.addresses[&e] = address;
    }
    // The board restores it when it loads the program, if its firmware saved it
    if (e.getProperty("retentive").toBool()) el["retentive"] = true;
}

} // namespace

QJsonValue compilerValue(const QVariant& value, DataType type)
{
    if (type == DataType::Boolean || value.typeId() == QMetaType::Bool) return value.toBool() ? 1 : 0;
    if (value.typeId() == QMetaType::Double || value.typeId() == QMetaType::Float) return value.toDouble();
    if (value.typeId() == QMetaType::Int || value.typeId() == QMetaType::LongLong) return value.toInt();

    const QString text = value.toString().trimmed();
    if (text.isEmpty()) return QJsonValue::Undefined;
    if (text.compare("true", Qt::CaseInsensitive) == 0) return 1;
    if (text.compare("false", Qt::CaseInsensitive) == 0) return 0;
    bool isNumber = false;
    const double number = text.toDouble(&isNumber);
    if (!isNumber) return text;
    if (text.contains('.')) return number;
    return static_cast<int>(number);
}

DataType constantType(const ElementData& e, DataType ofPin)
{
    const QVariant type = e.getProperty("dataType");
    if (!type.isValid()) return ofPin;
    if (type.typeId() != QMetaType::QString) return static_cast<DataType>(type.toInt());
    const QString name = type.toString().trimmed().toLower();
    return name == "float" ? DataType::Float : name == "integer" || name == "int" ? DataType::Integer : DataType::Boolean;
}

void writeElement(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    const ElementSpec* spec = ElementSpecs::find(e.nodeType());
    if (e.custom) {
        writeCustom(*e.custom, el);
    } else if (spec && spec->write) {
        spec->write(e, el, writing);
    } else if (const CustomNodeDefinition* custom = writing.board.findCustomNode(e.nodeType())) {
        writeCustom(*custom, el);
    } else if (spec && !spec->make) {
        // The compiler rejects names that it doesn't know, so only those that it has may go out.
        // Exceptions are the elements and properties that expandElements() rewrites.
        ElementSpecs::writeSettings(*spec, e, el);
    } else {
        el["type"] = e.nodeType().toUpper();
    }
}

void writeDigitalInput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    QString address = boardPin(e, writing.board);
    if (address.isEmpty()) address = QString("%DIN%1").arg(writing.nextDin++);
    el["type"] = "DIGITALINPUT";
    el["address"] = address;
    writing.addresses[&e] = address;
}

void writeDigitalOutput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    QString address = boardPin(e, writing.board);
    if (address.isEmpty()) address = QString("%DOUT%1").arg(writing.nextDout++);
    el["type"] = "DIGITALOUTPUT";
    el["address"] = address;
    el["safe_state"] = e.getProperty("safe_state", 0).toInt() != 0 ? 1 : 0;
    writing.addresses[&e] = address;
}

void writeAnalogInput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    const int channel = e.getProperty("channel").toInt();
    QString address = e.getProperty("address").toString().trimmed();
    if (address.isEmpty()) address = QString("%AIN%1").arg(channel);
    el["type"] = "ANALOGINPUT";
    el["channel"] = channel;
    writing.addresses[&e] = address;

    const QString mode = e.getProperty("mode").toString().toLower();
    el["mode"] = mode.isEmpty() ? "raw" : mode;
    if (mode != "float" && mode != "scaled") return;
    const double rawMin = e.getProperty("raw_min").toDouble();
    const double rawMax = e.getProperty("raw_max").toDouble();
    el["raw_min"] = rawMin;
    el["raw_max"] = rawMax == 0.0 && rawMin == 0.0 ? 4095.0 : rawMax; // an empty range: the counts of a 12-bit ADC
    el["scale_min"] = e.getProperty("scale_min").toDouble();
    el["scale_max"] = e.getProperty("scale_max").toDouble();
    const QString units = e.getProperty("units").toString().trimmed();
    el["units"] = units.isEmpty() ? "%" : units;
    el["clamp"] = e.getProperty("clamp", true).toBool();
}

void writeAnalogOutput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    QString address = boardPin(e, writing.board);
    if (address.isEmpty()) address = QString("%AOUT%1").arg(e.getProperty("channel").toInt());
    el["type"] = "ANALOGOUTPUT";
    el["address"] = address;
    el["safe_value"] = e.getProperty("safe_value", 0.0).toDouble();
    writing.addresses[&e] = address;
}

void writeBoolRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    writeRegister(e, el, writing, "BOOLREGISTER", 'B');
}

void writeIntRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    writeRegister(e, el, writing, "INTREGISTER", 'N');
    if (e.getProperty("initialValue").isValid()) el["value"] = e.getProperty("initialValue").toInt();
}

void writeFloatRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    writeRegister(e, el, writing, "FLOATREGISTER", 'F');
    if (e.getProperty("initialValue").isValid()) el["value"] = e.getProperty("initialValue").toDouble();
}

void writeComplexRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    writeRegister(e, el, writing, "COMPLEXREGISTER", 'C');
}

void writeConstant(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    Q_UNUSED(writing);
    el["type"] = "CONSTANT";
    const DataType type = constantType(e, e.outputs.isEmpty() ? DataType::Boolean : e.outputs.first().type);

    // A number goes as a number; other text goes as it is, which may name a variable
    const QVariant v = e.getProperty("value");
    auto numberOr = [&v](auto number, auto fromText, auto fromBool) -> QJsonValue {
        bool ok = false;
        const auto value = number(v, &ok);
        if (ok) return value;
        const QString text = v.toString().trimmed();
        if (text.isEmpty()) return fromBool(v.toBool());
        const auto parsed = fromText(text, &ok);
        return ok ? QJsonValue(parsed) : QJsonValue(text);
    };
    if (type == DataType::Float) {
        el["dataType"] = "Float";
        el["value"] = numberOr([](const QVariant& x, bool* ok) { return x.toDouble(ok); },
                               [](const QString& t, bool* ok) { return t.toDouble(ok); }, [](bool b) { return b ? 1.0 : 0.0; });
    } else if (type == DataType::Integer) {
        el["dataType"] = "Integer";
        el["value"] = numberOr([](const QVariant& x, bool* ok) { return x.toInt(ok); },
                               [](const QString& t, bool* ok) { return t.toInt(ok); }, [](bool b) { return b ? 1 : 0; });
    } else {
        el["dataType"] = "Boolean";
        bool on = false;
        if (v.typeId() == QMetaType::Bool) {
            on = v.toBool();
        } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) {
            on = v.toDouble() != 0.0;
        } else {
            const QString text = v.toString().trimmed().toLower();
            on = text == "true" || text == "1" || text == "1.0" || text == "high";
        }
        el["value"] = on;
    }
}

void writeTag(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    Q_UNUSED(writing);
    el["type"] = "TAG"; // for each data type
    el["direction"] = e.getProperty("direction").toString().toLower();
    const QString tag = e.getProperty("tag_name").toString().trimmed();
    el["tag_name"] = !tag.isEmpty() ? tag : e.compilerName();
    el["data_type"] = e.getProperty("data_type").toInt();
}

void writeCodeBlock(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing)
{
    Q_UNUSED(writing);
    el["type"] = e.nodeType().isEmpty() ? "HDL_BLOCK" : e.nodeType();
    el["code"] = e.getProperty("code").toString();

    QJsonArray inArr;
    QVariant inVar = e.getProperty("inputs");
    if (inVar.canConvert<QVariantList>()) {
        for (const auto& item : inVar.toList()) {
            QVariantMap m = item.toMap();
            QJsonObject io;
            io["name"] = m.value("name").toString().toLower();
            QString tStr = m.value("type").toString().toLower();
            io["type"] = tStr.isEmpty() ? "float" : tStr;
            inArr.append(io);
        }
    }
    el["inputs"] = inArr;

    QJsonArray outArr;
    QVariant outVar = e.getProperty("outputs");
    if (outVar.canConvert<QVariantList>()) {
        for (const auto& item : outVar.toList()) {
            QVariantMap m = item.toMap();
            QJsonObject oo;
            oo["name"] = m.value("name").toString().toLower();
            QString tStr = m.value("type").toString().toLower();
            oo["type"] = tStr.isEmpty() ? "float" : tStr;
            outArr.append(oo);
        }
    }
    el["outputs"] = outArr;

    // Attach scoped variables visible to this code block element
    QJsonObject cbVars;
    QVariant propVars = e.getProperty("_scoped_variables");
    if (propVars.isValid() && propVars.canConvert<QVariantMap>()) {
        QVariantMap vm = propVars.toMap();
        for (auto it = vm.begin(); it != vm.end(); ++it) {
            QVariant v = it.value();
            if (v.typeId() == QMetaType::Bool) {
                cbVars[it.key()] = v.toBool();
            } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                cbVars[it.key()] = v.toInt();
            } else {
                bool ok = false;
                double d = v.toDouble(&ok);
                if (ok) {
                    cbVars[it.key()] = d;
                } else {
                    cbVars[it.key()] = v.toString();
                }
            }
        }
    } else if (VariableManager::instance()) {
        for (VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(e.sheet, e.module)) {
            if (!vd || vd->name().isEmpty()) continue;
            QVariant v = VariableManager::instance()->resolveVariableValue(vd->name(), e.sheet, e.module);
            if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                cbVars[vd->name()] = v.toBool();
            } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                cbVars[vd->name()] = v.toInt();
            } else {
                bool ok = false;
                double d = v.toDouble(&ok);
                if (ok) {
                    cbVars[vd->name()] = d;
                } else {
                    cbVars[vd->name()] = v.toString();
                }
            }
        }
    }
    if (!cbVars.isEmpty()) {
        el["variables"] = cbVars;
    }
}
