#include "stdafx.h"
#include "Circuit.h"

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
