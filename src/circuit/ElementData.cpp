#include "stdafx.h"
#include "ElementData.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QSet>

QVariant ElementData::valueOfVariable(const QString& name) const
{
    const VariableManager* known = variables();
    const VariableDefinition* variable = known ? known->getVariableByName(name) : nullptr;
    if (!variable) return {};
    const QVariant value = variable->currentValue();
    const bool empty = !value.isValid() || (value.typeId() == QMetaType::QString && value.toString().isEmpty());
    return empty ? variable->defaultValue() : value;
}

QVariant ElementData::getProperty(const QString& name, const QVariant& defaultValue) const
{
    // 1. The variable bound to it
    if (m_propertyVariables.contains(name)) {
        QString variable = m_propertyVariables.value(name).trimmed();
        if (variable.startsWith('@') || variable.startsWith('$')) variable = variable.mid(1);
        const QVariant value = valueOfVariable(variable);
        if (value.isValid()) return value;
    }

    // 2. A variable in its text, such as "@SETPOINT"
    const QVariant raw = m_properties.value(name);
    if (raw.typeId() == QMetaType::QString) {
        const QString text = raw.toString().trimmed();
        if ((text.startsWith('@') || text.startsWith('$')) && text.length() > 1) {
            const QVariant value = valueOfVariable(text.mid(1));
            if (value.isValid()) return value;
        }
    }
    return raw.isValid() ? raw : defaultValue;
}

void ElementData::storeProperty(const QString& name, const QVariant& value)
{
    const QString text = value.typeId() == QMetaType::QString ? value.toString().trimmed() : QString();
    if ((text.startsWith('@') || text.startsWith('$')) && text.length() > 1) {
        m_propertyVariables[name] = text.mid(1);
    } else {
        m_propertyVariables.remove(name);
    }
    m_properties[name] = value;
}

void ElementData::releaseProperty(const QString& name)
{
    m_propertyVariables.remove(name);
    const QVariant current = m_properties.value(name);
    const QString text = current.typeId() == QMetaType::QString ? current.toString().trimmed() : QString();
    if (!text.startsWith('@') && !text.startsWith('$')) return;
    const QVariant value = valueOfVariable(text.mid(1));
    if (value.isValid()) {
        m_properties[name] = value;
    } else {
        m_properties.remove(name);
    }
}

bool ElementData::hasPropertyVariable(const QString& propertyName) const
{
    if (m_propertyVariables.contains(propertyName)) return true;
    QVariant v = m_properties.value(propertyName);
    if (v.typeId() == QMetaType::QString) {
        QString s = v.toString().trimmed();
        return (s.startsWith('@') || s.startsWith('$')) && s.length() > 1;
    }
    return false;
}

QString ElementData::getPropertyVariable(const QString& propertyName) const
{
    if (m_propertyVariables.contains(propertyName)) {
        return m_propertyVariables.value(propertyName);
    }
    QVariant v = m_properties.value(propertyName);
    if (v.typeId() == QMetaType::QString) {
        QString s = v.toString().trimmed();
        if ((s.startsWith('@') || s.startsWith('$')) && s.length() > 1) {
            return s.mid(1);
        }
    }
    return QString();
}

bool ElementData::isSerEnabled() const
{
    return getProperty("ser", false).toBool() || getProperty("serEnabled", false).toBool();
}

QString ElementData::serTrigger() const
{
    QString t = getProperty("serTrigger").toString().trimmed();
    if (t.isEmpty()) t = getProperty("ser_trigger", "rising").toString().trimmed();
    return t.isEmpty() ? "rising" : t.toLower();
}

bool ElementData::isEventRecEnabled() const
{
    return eventRecLevelsMask() != 0 || getProperty("eventRecEnabled", false).toBool() || getProperty("event_rec_enabled", false).toBool();
}

uint8_t ElementData::eventRecLevelsMask() const
{
    if (m_properties.contains("event_rec_levels_mask")) {
        return static_cast<uint8_t>(m_properties["event_rec_levels_mask"].toUInt());
    }
    if (getProperty("eventRecEnabled", false).toBool() || getProperty("event_rec_enabled", false).toBool()) {
        int lvl = getProperty("eventRecLevel", 1).toInt();
        if (lvl >= 1 && lvl <= 3) return static_cast<uint8_t>(1 << (lvl - 1));
        return 1;
    }
    return 0;
}

bool ElementData::isEventRecEnabledForLevel(int level) const
{
    if (level < 1 || level > 3) return false;
    return (eventRecLevelsMask() & (1 << (level - 1))) != 0;
}

QList<int> ElementData::eventRecLevels() const
{
    QList<int> res;
    uint8_t mask = eventRecLevelsMask();
    for (int l = 1; l <= 3; ++l) {
        if (mask & (1 << (l - 1))) res.append(l);
    }
    return res;
}

int ElementData::eventRecLevel() const
{
    QList<int> lvls = eventRecLevels();
    if (!lvls.isEmpty()) return lvls.first();
    return getProperty("eventRecLevel", 1).toInt();
}

bool ElementData::isEventRecTrigger() const
{
    return getProperty("eventRecTrigger", false).toBool() || getProperty("event_rec_trigger", false).toBool();
}

bool ElementData::isBooleanGate() const
{
    QString t = m_nodeType.toUpper();
    return t == "AND" || t == "OR" || t == "XOR" || t == "NAND" || t == "NOR";
}

bool ElementData::isArithmeticOp() const
{
    QString t = m_nodeType.toUpper();
    return t == "ADD" || t == "SUBTRACT" || t == "SUB" ||
           t == "MULTIPLY" || t == "MUL" ||
           t == "DIVIDE" || t == "DIV" ||
           t == "MIN" || t == "MAX";
}

bool ElementData::isComparator() const
{
    QString t = m_nodeType.toUpper();
    return t.startsWith("CMP_") || t == "CMP" || t == "COMPARE";
}

QString ElementData::label() const
{
    for (const char* key : {"alias", "tag_name", "port_name"}) {
        const QString name = getRawProperty(key).toString().trimmed();
        if (!name.isEmpty()) return name;
    }
    if (isNote()) return getRawProperty("subtitle").toString().trimmed();
    const QString address = getRawProperty("address").toString().trimmed();
    if (!address.isEmpty()) return address;
    return title().trimmed().isEmpty() ? nodeType() : title().trimmed();
}

bool ElementData::isBoardPin() const
{
    static const QSet<QString> types{"DigitalInput", "DigitalOutput", "AnalogInput", "AnalogOutput"};
    return types.contains(m_nodeType);
}
