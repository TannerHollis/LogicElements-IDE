#pragma once

#include <QtCore/QJsonValue>

/**
 * What differs between two JSON values, as JSON that is small when they are nearly the same. It leads from either one
 * to the other:
 *
 *   const QJsonValue change = JsonDifference::between(before, after);
 *   JsonDifference::apply(value, change, JsonDifference::Direction::Back);   // after becomes before
 *
 * A change is null if there is none, or an array that starts with its kind:
 *   ["+", value]                        there is a value now
 *   ["-", value]                        there was one
 *   ["=", before, after]                it is another one
 *   ["{", {"key": change, ...}]         an object, with the keys that differ
 *   ["[", 12, change, change, 3]        a list, from its start: 12 items stay, two change, 3 stay
 */
namespace JsonDifference {

enum class Direction { Back, Forward };

QJsonValue between(const QJsonValue& before, const QJsonValue& after);
/** False if the value isn't the one that the change was made for. It is unchanged then */
bool apply(QJsonValue& value, const QJsonValue& change, Direction direction);

} // namespace JsonDifference
