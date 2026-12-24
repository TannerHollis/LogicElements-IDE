#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

/**
 * States that follow each other, of which only one is there as a whole. The others are kept as what changed from one to
 * the next, so going to one means going through those between.
 */
class StateChain
{
public:
    StateChain() = default;
    /** changes: those between the states, from the first one. state is the one at index */
    StateChain(const QJsonObject& state, int index = 0, const QJsonArray& changes = {}) : m_state(state), m_index(index), m_changes(changes) {}

    bool isEmpty() const { return m_index < 0; }
    int count() const { return isEmpty() ? 0 : int(m_changes.size()) + 1; }
    int index() const { return m_index; }
    const QJsonObject& state() const { return m_state; }
    const QJsonArray& changes() const { return m_changes; }

    /** Goes to a new state after the present one. Those that came after it are gone */
    void append(const QJsonObject& state);
    /** Another state in the place of the present one. Those before and after it stay */
    void replace(const QJsonObject& state);
    /** False if there is no such state, or if the changes don't fit. The present one stays then */
    bool goTo(int index);
    /** Only those before the present one */
    void dropFirst(int number);

private:
    QJsonObject m_state;
    int m_index = -1;
    QJsonArray m_changes;
};
