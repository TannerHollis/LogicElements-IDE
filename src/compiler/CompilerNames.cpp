#include "stdafx.h"
#include "CompilerNames.h"
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMap>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>

namespace {

QString compilerAddress(const QString& text)
{
    static const QRegularExpression address("^%(I|Q|M|R|DIN|DOUT|AI|AQ)(\\d+)$");
    static const QMap<QString, QString> regions{{"I", "IN"}, {"DIN", "IN"}, {"Q", "OUT"}, {"DOUT", "OUT"}, {"M", "B"}, {"R", "F"},
                                                {"AI", "AIN"}, {"AQ", "AOUT"}};
    const auto match = address.match(text);
    return match.hasMatch() ? "%" + regions.value(match.captured(1)) + match.captured(2) : text;
}

QString compilerType(const QString& type)
{
    static const QMap<QString, QString> types{
        {"CODE_BLOCK", "HDL_BLOCK"}, {"MEDIAN_FILTER", "MEDIAN"}, {"LE_CUSTOM", "CUSTOM"}, {"SUBTRACT", "SUB"},
        {"MULTIPLY", "MUL"}, {"DIVIDE", "DIV"}, {"LN", "LOG"}, {"POWER", "POW"}, {"OVERCURRENT", "OVERCURRENT_51"},
        {"LUT", "LUT_1D"}, {"DIFF", "DIFF_87"}, {"FREQ_TRACKER", "FREQ_EST"}, {"ANSI_81", "FREQ_EST"}};
    return types.value(type, type);
}

QJsonValue converted(const QJsonValue& value)
{
    // Text that people wrote stays as it is
    static const QSet<QString> texts{"code", "desc", "description", "label", "name", "alias"};
    if (value.isString()) return compilerAddress(value.toString());
    if (value.isArray()) {
        QJsonArray result;
        for (const auto& item : value.toArray()) result.append(converted(item));
        return result;
    }
    if (!value.isObject()) return value;
    const QJsonObject object = value.toObject();
    QJsonObject result;
    for (auto it = object.begin(); it != object.end(); ++it) {
        const bool text = it.value().isString() && texts.contains(it.key());
        result[compilerAddress(it.key())] = text ? it.value()
                                          : it.key() == "type" && it.value().isString() ? QJsonValue(compilerType(it.value().toString()))
                                          : converted(it.value());
    }
    return result;
}

} // namespace

QByteArray withCompilerNames(const QByteArray& json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) return json; // the compiler reports what is wrong with it
    return QJsonDocument(converted(document.object()).toObject()).toJson(QJsonDocument::Compact);
}

QString studioPinAddress(const QString& address)
{
    static const QRegularExpression pin("^%(IN|OUT)(\\d+)$");
    const auto match = pin.match(address);
    return match.hasMatch() ? (match.captured(1) == "IN" ? "%I" : "%Q") + match.captured(2) : address;
}
