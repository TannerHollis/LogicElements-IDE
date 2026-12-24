#include "stdafx.h"
#include "JsonDifference.h"
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QSet>
#include <QtCore/QString>

namespace {

const QString Added = "+", Removed = "-", Replaced = "=", InObject = "{", InList = "[";

QJsonValue betweenObjects(const QJsonObject& before, const QJsonObject& after)
{
    QJsonObject changes;
    for (auto it = before.begin(); it != before.end(); ++it) {
        const auto found = after.constFind(it.key());
        const QJsonValue change = found == after.constEnd() ? QJsonArray{Removed, it.value()} : JsonDifference::between(it.value(), *found);
        if (!change.isNull()) changes[it.key()] = change;
    }
    for (auto it = after.begin(); it != after.end(); ++it) {
        if (!before.contains(it.key())) changes[it.key()] = QJsonArray{Added, it.value()};
    }
    return changes.isEmpty() ? QJsonValue() : QJsonArray{InObject, changes};
}

/** What makes an item of a list the same one after a change: its id. Empty if it has none */
QString identityOf(const QJsonValue& item)
{
    for (const char* key : {"id", "variableId", "moduleId", "graphId"}) {
        const QString id = item[QLatin1String(key)].toString();
        if (!id.isEmpty()) return id;
    }
    return {};
}

/** For each item of after, where it is in before, or -1. The places only go up */
QList<qsizetype> partners(const QJsonArray& before, const QJsonArray& after)
{
    QList<qsizetype> found(after.size(), -1);
    qsizetype start = 0, end = 0; // that are equal
    const qsizetype shorter = qMin(before.size(), after.size());
    while (start < shorter && before[start] == after[start]) {
        found[start] = start;
        ++start;
    }
    while (end < shorter - start && before[before.size() - 1 - end] == after[after.size() - 1 - end]) {
        found[after.size() - 1 - end] = before.size() - 1 - end;
        ++end;
    }

    QHash<QString, qsizetype> places;
    const bool sameSize = before.size() == after.size();
    for (qsizetype i = start; i < before.size() - end; ++i) {
        const QString id = identityOf(before[i]);
        if (!id.isEmpty()) places[id] = i;
    }
    qsizetype next = start;
    for (qsizetype i = start; i < after.size() - end; ++i) {
        const QString id = identityOf(after[i]);
        const qsizetype place = !id.isEmpty() ? places.value(id, -1) : sameSize && identityOf(before[i]).isEmpty() ? i : -1;
        if (place < next) continue;
        found[i] = place;
        next = place + 1;
    }
    return found;
}

QJsonValue betweenLists(const QJsonArray& before, const QJsonArray& after)
{
    QJsonArray changes{InList};
    qsizetype same = 0, taken = 0; // of before
    const auto add = [&](const QJsonValue& change) {
        if (same > 0) changes.append(same);
        same = 0;
        changes.append(change);
    };
    const QList<qsizetype> partner = partners(before, after);
    for (qsizetype i = 0; i < after.size(); ++i) {
        if (partner[i] < 0) {
            add(QJsonArray{Added, after[i]});
            continue;
        }
        while (taken < partner[i]) add(QJsonArray{Removed, before[taken++]});
        const QJsonValue change = JsonDifference::between(before[taken++], after[i]);
        if (change.isNull()) ++same;
        else add(change);
    }
    while (taken < before.size()) add(QJsonArray{Removed, before[taken++]});
    if (changes.size() == 1) return {};
    if (same > 0) changes.append(same);
    return changes;
}

bool applyToObject(QJsonValue& value, const QJsonObject& changes, JsonDifference::Direction direction)
{
    if (!value.isObject()) return false;
    QJsonObject object = value.toObject();
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        QJsonValue item = object.value(it.key()); // undefined if it isn't there
        if (!JsonDifference::apply(item, it.value(), direction)) return false;
        if (item.isUndefined()) object.remove(it.key());
        else object[it.key()] = item;
    }
    value = object;
    return true;
}

bool applyToList(QJsonValue& value, const QJsonArray& changes, JsonDifference::Direction direction)
{
    if (!value.isArray()) return false;
    const QJsonArray from = value.toArray();
    const QString newOne = direction == JsonDifference::Direction::Forward ? Added : Removed;
    QJsonArray to;
    qsizetype taken = 0;
    for (qsizetype i = 1; i < changes.size(); ++i) {
        const QJsonValue change = changes[i];
        if (change.isDouble()) {
            const qsizetype same = change.toInteger();
            if (same < 0 || same > from.size() - taken) return false;
            for (qsizetype k = 0; k < same; ++k) to.append(from[taken++]);
            continue;
        }
        QJsonValue item(QJsonValue::Undefined);
        if (change[0].toString() != newOne) {
            if (taken >= from.size()) return false;
            item = from[taken++];
        }
        if (!JsonDifference::apply(item, change, direction)) return false;
        if (!item.isUndefined()) to.append(item);
    }
    if (taken != from.size()) return false;
    value = to;
    return true;
}

} // namespace

QJsonValue JsonDifference::between(const QJsonValue& before, const QJsonValue& after)
{
    if (before.isObject() && after.isObject()) return betweenObjects(before.toObject(), after.toObject());
    if (before.isArray() && after.isArray()) return betweenLists(before.toArray(), after.toArray());
    return before == after ? QJsonValue() : QJsonArray{Replaced, before, after};
}

bool JsonDifference::apply(QJsonValue& value, const QJsonValue& change, Direction direction)
{
    if (change.isNull()) return true;
    const QJsonArray parts = change.toArray();
    const QString kind = parts[0].toString();
    if (kind == InObject) return applyToObject(value, parts[1].toObject(), direction);
    if (kind == InList) return applyToList(value, parts, direction);

    const QJsonValue none(QJsonValue::Undefined);
    QJsonValue before, after;
    if (kind == Added && parts.size() == 2) before = none, after = parts[1];
    else if (kind == Removed && parts.size() == 2) before = parts[1], after = none;
    else if (kind == Replaced && parts.size() == 3) before = parts[1], after = parts[2];
    else return false;
    if (value != (direction == Direction::Forward ? before : after)) return false;
    value = direction == Direction::Forward ? after : before;
    return true;
}
