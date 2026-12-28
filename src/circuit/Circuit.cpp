#include "stdafx.h"
#include "Circuit.h"
#include "../variables/VariableManager.h"

CircuitElement::CircuitElement(const ElementData& data) : ElementData(data), path{data.nodeId()}, m_variables(data.variables()) {}

const VariableManager* CircuitElement::variables() const
{
    return m_variables;
}

bool CircuitElement::isRegister() const
{
    static const QStringList types{"BoolRegister", "IntRegister", "FloatRegister", "ComplexRegister"};
    return types.contains(m_nodeType, Qt::CaseInsensitive);
}

QString CircuitElement::nameForOthers() const
{
    const QString alias = getProperty("alias").toString().trimmed();
    if (!alias.isEmpty() || !isRegister()) return alias;
    return m_title.trimmed().isEmpty() ? m_nodeId.trimmed() : m_title.trimmed();
}
