#pragma once

#include <QtCore/QJsonValue>
#include <QtCore/QString>

class BoardProfile;
class NodeBase;
struct EditPlace;

/**
 * Settings of elements as a command gives them: checked like the rows of the inspector check what is typed there, but
 * with a CommandError that says what would be right.
 */
namespace ElementSettings {

/** value: a number, a text, one of the choices, "@NAME" for a variable, or null for what a new element has */
void set(NodeBase& element, const QString& key, const QJsonValue& value, const EditPlace& place, const BoardProfile& board);
/** Several at once, in the order that they need */
void setAll(NodeBase& element, const QJsonObject& settings, const EditPlace& place, const BoardProfile& board);
/** What the lists call it. For a tag or a port, this is what connects it */
void rename(NodeBase& element, const QString& name);

} // namespace ElementSettings
