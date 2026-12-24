#include "stdafx.h"
#include "StateChain.h"
#include "JsonDifference.h"

void StateChain::append(const QJsonObject& state)
{
    if (!isEmpty()) {
        while (m_changes.size() > m_index) m_changes.removeLast();
        m_changes.append(JsonDifference::between(m_state, state));
    }
    m_state = state;
    ++m_index;
}

void StateChain::replace(const QJsonObject& state)
{
    StateChain before = *this, after = *this;
    if (m_index > 0 && before.goTo(m_index - 1)) m_changes[m_index - 1] = JsonDifference::between(before.state(), state);
    if (m_index < m_changes.size() && after.goTo(m_index + 1)) m_changes[m_index] = JsonDifference::between(state, after.state());
    m_state = state;
}

bool StateChain::goTo(int index)
{
    if (index < 0 || index >= count()) return false;
    QJsonValue state = m_state;
    for (int i = m_index; i > index; --i) {
        if (!JsonDifference::apply(state, m_changes[i - 1], JsonDifference::Direction::Back)) return false;
    }
    for (int i = m_index; i < index; ++i) {
        if (!JsonDifference::apply(state, m_changes[i], JsonDifference::Direction::Forward)) return false;
    }
    m_state = state.toObject();
    m_index = index;
    return true;
}

void StateChain::dropFirst(int number)
{
    for (int i = qMin(number, m_index); i > 0; --i) {
        m_changes.removeFirst();
        --m_index;
    }
}
