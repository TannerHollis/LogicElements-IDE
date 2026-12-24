#include "stdafx.h"
#include "CustomNodeDefinition.h"
#include "le_opcode_defs.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QDebug>

// =============================================================================
// CustomPinDef Implementation
// =============================================================================

QJsonObject CustomPinDef::toJson() const
{
    QJsonObject obj;
    obj["name"] = name;
    obj["direction"] = (direction == PinType::Input) ? "input" : "output";
    obj["data_type"] = dataTypeToString(dataType);
    if (defaultValue.isValid()) {
        obj["default_value"] = QJsonValue::fromVariant(defaultValue);
    }
    if (!description.isEmpty()) {
        obj["description"] = description;
    }
    return obj;
}

CustomPinDef CustomPinDef::fromJson(const QJsonObject& obj)
{
    CustomPinDef pin;
    pin.name = obj["name"].toString();
    
    QString dirStr = obj["direction"].toString().toLower();
    pin.direction = (dirStr == "output") ? PinType::Output : PinType::Input;

    QString dtStr = obj["data_type"].toString().toLower();
    if (dtStr == "float") pin.dataType = DataType::Float;
    else if (dtStr == "integer" || dtStr == "int") pin.dataType = DataType::Integer;
    else if (dtStr == "signal") pin.dataType = DataType::Signal;
    else if (dtStr == "complex") pin.dataType = DataType::Complex;
    else pin.dataType = DataType::Boolean;

    if (obj.contains("default_value")) {
        pin.defaultValue = obj["default_value"].toVariant();
    }
    pin.description = obj["description"].toString();
    return pin;
}

// =============================================================================
// CustomPropertyDef Implementation
// =============================================================================

QJsonObject CustomPropertyDef::toJson() const
{
    QJsonObject obj;
    obj["key"] = key;
    obj["label"] = label;
    obj["type"] = type;
    if (defaultValue.isValid()) {
        obj["default_value"] = QJsonValue::fromVariant(defaultValue);
    }
    if (!enumOptions.isEmpty()) {
        QJsonArray opts;
        for (const QString& opt : enumOptions) opts.append(opt);
        obj["enum_options"] = opts;
    }
    if (type == "int" || type == "float") {
        obj["min"] = minVal;
        obj["max"] = maxVal;
        if (!unit.isEmpty()) obj["unit"] = unit;
    }
    if (!description.isEmpty()) {
        obj["description"] = description;
    }
    return obj;
}

CustomPropertyDef CustomPropertyDef::fromJson(const QJsonObject& obj)
{
    CustomPropertyDef prop;
    prop.key = obj["key"].toString();
    prop.label = obj["label"].toString(prop.key);
    prop.type = obj["type"].toString("string").toLower();
    if (obj.contains("default_value")) {
        prop.defaultValue = obj["default_value"].toVariant();
    }
    if (obj.contains("enum_options")) {
        QJsonArray opts = obj["enum_options"].toArray();
        for (const QJsonValue& v : opts) {
            prop.enumOptions.append(v.toString());
        }
    }
    prop.minVal = obj["min"].toDouble(0.0);
    prop.maxVal = obj["max"].toDouble(1000.0);
    prop.unit = obj["unit"].toString();
    prop.description = obj["description"].toString();
    return prop;
}

// =============================================================================
// CustomNodeDefinition Implementation
// =============================================================================

void CustomNodeDefinition::addInput(const QString& name, DataType dt, const QVariant& defaultVal, const QString& desc)
{
    CustomPinDef p;
    p.name = name;
    p.direction = PinType::Input;
    p.dataType = dt;
    p.defaultValue = defaultVal;
    p.description = desc;
    inputs.append(p);
}

void CustomNodeDefinition::addOutput(const QString& name, DataType dt, const QString& desc)
{
    CustomPinDef p;
    p.name = name;
    p.direction = PinType::Output;
    p.dataType = dt;
    p.description = desc;
    outputs.append(p);
}

void CustomNodeDefinition::addProperty(const CustomPropertyDef& prop)
{
    properties.append(prop);
}

bool CustomNodeDefinition::isValid() const
{
    return validationErrors().isEmpty();
}

QStringList CustomNodeDefinition::validationErrors() const
{
    QStringList errors;
    if (typeId.trimmed().isEmpty()) {
        errors.append("Custom node type ID cannot be empty.");
    }
    if (displayName.trimmed().isEmpty()) {
        errors.append("Custom node display name cannot be empty.");
    }
    if (category.trimmed().isEmpty()) {
        errors.append("Custom node category cannot be empty.");
    }
    return errors;
}

QJsonObject CustomNodeDefinition::toJson() const
{
    QJsonObject obj;
    obj["type_id"] = typeId;
    obj["display_name"] = displayName;
    obj["category"] = category;
    obj["description"] = description;
    obj["color"] = color.name();
    obj["custom_opcode"] = static_cast<int>(customOpcode);
    obj["function_id"] = static_cast<int>(functionId);
    obj["c_function"] = cFunction.isEmpty() ? bspFunction : cFunction;
    obj["bsp_function"] = bspFunction.isEmpty() ? cFunction : bspFunction;
    obj["c_header"] = cHeader.isEmpty() ? includeHeader : cHeader;
    obj["include_header"] = includeHeader.isEmpty() ? cHeader : includeHeader;
    obj["target_hardware"] = targetHardware;
    obj["author"] = author;
    obj["version"] = version;

    QJsonArray inArr;
    for (const auto& pin : inputs) inArr.append(pin.toJson());
    obj["inputs"] = inArr;

    QJsonArray outArr;
    for (const auto& pin : outputs) outArr.append(pin.toJson());
    obj["outputs"] = outArr;

    QJsonArray propArr;
    for (const auto& prop : properties) propArr.append(prop.toJson());
    obj["properties"] = propArr;

    return obj;
}

CustomNodeDefinition CustomNodeDefinition::fromJson(const QJsonObject& obj)
{
    CustomNodeDefinition def;
    def.typeId = obj["type_id"].toString(obj["typeId"].toString());
    def.displayName = obj["display_name"].toString(obj["displayName"].toString(def.typeId));
    def.category = obj["category"].toString("Board Peripherals");
    def.description = obj["description"].toString();

    QString colStr = obj["color"].toString();
    if (!colStr.isEmpty()) def.color = QColor(colStr);

    def.customOpcode = static_cast<quint8>(obj["custom_opcode"].toInt(obj["customOpcode"].toInt(LE_OP_EXT_CALL)));
    def.functionId = static_cast<quint8>(obj["function_id"].toInt(obj["functionId"].toInt(0)));
    def.cFunction = obj["c_function"].toString(obj["cFunction"].toString(obj["bsp_function"].toString(obj["bspFunction"].toString())));
    def.bspFunction = def.cFunction;
    def.cHeader = obj["c_header"].toString(obj["cHeader"].toString(obj["include_header"].toString(obj["includeHeader"].toString())));
    def.includeHeader = def.cHeader;
    def.targetHardware = obj["target_hardware"].toString(obj["targetHardware"].toString());
    def.author = obj["author"].toString();
    def.version = obj["version"].toString("1.0.0");

    if (obj.contains("inputs")) {
        QJsonArray inArr = obj["inputs"].toArray();
        for (const QJsonValue& v : inArr) {
            def.inputs.append(CustomPinDef::fromJson(v.toObject()));
        }
    }

    if (obj.contains("outputs")) {
        QJsonArray outArr = obj["outputs"].toArray();
        for (const QJsonValue& v : outArr) {
            def.outputs.append(CustomPinDef::fromJson(v.toObject()));
        }
    }

    if (obj.contains("properties")) {
        QJsonArray propArr = obj["properties"].toArray();
        for (const QJsonValue& v : propArr) {
            def.properties.append(CustomPropertyDef::fromJson(v.toObject()));
        }
    }

    return def;
}

QJsonArray CustomNodeDefinition::listToJson(const QList<CustomNodeDefinition>& list)
{
    QJsonArray arr;
    for (const auto& def : list) {
        arr.append(def.toJson());
    }
    return arr;
}

QList<CustomNodeDefinition> CustomNodeDefinition::listFromJson(const QJsonArray& arr)
{
    QList<CustomNodeDefinition> list;
    for (const QJsonValue& v : arr) {
        if (v.isObject()) {
            list.append(CustomNodeDefinition::fromJson(v.toObject()));
        }
    }
    return list;
}

bool CustomNodeDefinition::saveToFile(const QString& filePath, QString* error) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        qWarning() << "Failed to open file for saving custom node:" << filePath;
        return false;
    }
    QJsonDocument doc(toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

CustomNodeDefinition CustomNodeDefinition::loadFromFile(const QString& filePath, QString* error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        qWarning() << "Failed to open file for reading custom node:" << filePath;
        return CustomNodeDefinition();
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        if (error) *error = "Invalid JSON object";
        return CustomNodeDefinition();
    }
    return fromJson(doc.object());
}

bool CustomNodeDefinition::savePackageToFile(const QString& filePath, const QList<CustomNodeDefinition>& nodes, QString* error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        return false;
    }
    QJsonObject root;
    root["format"] = "LogicElements_CustomNodes";
    root["version"] = 1;
    root["nodes"] = listToJson(nodes);
    QJsonDocument doc(root);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

QList<CustomNodeDefinition> CustomNodeDefinition::loadPackageFromFile(const QString& filePath, QString* error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return {};
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (doc.isNull()) {
        if (error) *error = "Failed to parse JSON document";
        return {};
    }

    if (doc.isArray()) {
        return listFromJson(doc.array());
    } else if (doc.isObject()) {
        QJsonObject root = doc.object();
        if (root.contains("nodes") && root["nodes"].isArray()) {
            return listFromJson(root["nodes"].toArray());
        } else {
            // Single node wrapped in root
            return { fromJson(root) };
        }
    }
    return {};
}

bool CustomNodeDefinition::saveToFile(const QString& filePath, bool* ok) const
{
    QString err;
    bool res = saveToFile(filePath, &err);
    if (ok) *ok = res;
    return res;
}

CustomNodeDefinition CustomNodeDefinition::loadFromFile(const QString& filePath, bool* ok)
{
    QString err;
    CustomNodeDefinition def = loadFromFile(filePath, &err);
    if (ok) *ok = def.isValid() && !def.typeId.isEmpty();
    return def;
}

bool CustomNodeDefinition::savePackageToFile(const QString& filePath, const QList<CustomNodeDefinition>& nodes, bool* ok)
{
    QString err;
    bool res = savePackageToFile(filePath, nodes, &err);
    if (ok) *ok = res;
    return res;
}

QList<CustomNodeDefinition> CustomNodeDefinition::loadPackageFromFile(const QString& filePath, bool* ok)
{
    QString err;
    QList<CustomNodeDefinition> list = loadPackageFromFile(filePath, &err);
    if (ok) *ok = !list.isEmpty();
    return list;
}
