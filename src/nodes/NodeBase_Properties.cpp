#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include <QtCore/QVariant>

// ============================================================================
// Variable Property Bindings (@VAR)
// ============================================================================

void NodeBase::setProperty(const QString& name, const QVariant& value)
{
    if (value.typeId() == QMetaType::QString) {
        QString str = value.toString().trimmed();
        if ((str.startsWith('@') || str.startsWith('$')) && str.length() > 1) {
            m_propertyVariables[name] = str.mid(1);
        } else {
            m_propertyVariables.remove(name);
        }
    } else {
        m_propertyVariables.remove(name);
    }

    m_properties[name] = value;
    emit propertyChanged(name, value);
}

QVariant NodeBase::getProperty(const QString& name, const QVariant& defaultValue) const
{
    // 1. Check explicit binding
    if (m_propertyVariables.contains(name)) {
        QString varName = m_propertyVariables.value(name).trimmed();
        if (varName.startsWith('@') || varName.startsWith('$')) {
            varName = varName.mid(1);
        }
        if (VariableManager* vm = VariableManager::instance()) {
            if (VariableDefinition* def = vm->getVariableByName(varName)) {
                QVariant val = def->currentValue();
                if (!val.isValid() || (val.typeId() == QMetaType::QString && val.toString().isEmpty())) {
                    val = def->defaultValue();
                }
                if (val.isValid()) return val;
            }
        }
    }

    // 2. Check if literal property is a variable reference (e.g. "@SETPOINT")
    QVariant rawVal = m_properties.value(name);
    if (rawVal.isValid() && rawVal.typeId() == QMetaType::QString) {
        QString str = rawVal.toString().trimmed();
        if ((str.startsWith('@') || str.startsWith('$')) && str.length() > 1) {
            QString varName = str.mid(1);
            if (VariableManager* vm = VariableManager::instance()) {
                if (VariableDefinition* def = vm->getVariableByName(varName)) {
                    QVariant val = def->currentValue();
                    if (!val.isValid() || (val.typeId() == QMetaType::QString && val.toString().isEmpty())) {
                        val = def->defaultValue();
                    }
                    if (val.isValid()) return val;
                }
            }
        }
    }

    return rawVal.isValid() ? rawVal : defaultValue;
}

void NodeBase::setPropertyVariable(const QString& propertyName, const QString& variableName)
{
    QString vName = variableName.trimmed();
    if (vName.startsWith('@') || vName.startsWith('$')) {
        vName = vName.mid(1);
    }
    if (vName.isEmpty()) {
        m_propertyVariables.remove(propertyName);
    } else {
        m_propertyVariables[propertyName] = vName;
        m_properties[propertyName] = "@" + vName;
    }
    emit propertyChanged(propertyName, getProperty(propertyName));
}

void NodeBase::clearPropertyVariable(const QString& propertyName)
{
    m_propertyVariables.remove(propertyName);
    QVariant cur = m_properties.value(propertyName);
    if (cur.typeId() == QMetaType::QString) {
        QString s = cur.toString().trimmed();
        if (s.startsWith('@') || s.startsWith('$')) {
            QString vName = s.mid(1);
            QVariant resolved;
            if (VariableManager* vm = VariableManager::instance()) {
                if (VariableDefinition* def = vm->getVariableByName(vName)) {
                    resolved = def->currentValue();
                    if (!resolved.isValid() || (resolved.typeId() == QMetaType::QString && resolved.toString().isEmpty())) {
                        resolved = def->defaultValue();
                    }
                }
            }
            if (resolved.isValid()) {
                m_properties[propertyName] = resolved;
            } else {
                m_properties.remove(propertyName);
            }
        }
    }
    emit propertyChanged(propertyName, getProperty(propertyName));
}

bool NodeBase::hasPropertyVariable(const QString& propertyName) const
{
    if (m_propertyVariables.contains(propertyName)) return true;
    QVariant v = m_properties.value(propertyName);
    if (v.typeId() == QMetaType::QString) {
        QString s = v.toString().trimmed();
        return (s.startsWith('@') || s.startsWith('$')) && s.length() > 1;
    }
    return false;
}

QString NodeBase::getPropertyVariable(const QString& propertyName) const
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

void NodeBase::setPropertyVariableBindings(const QMap<QString, QString>& bindings)
{
    m_propertyVariables = bindings;
}

// ============================================================================
// Sequence of Events (SER) & Event Recorder Properties
// ============================================================================

bool NodeBase::isSerEnabled() const
{
    return getProperty("ser", false).toBool() || getProperty("serEnabled", false).toBool();
}

void NodeBase::setSerEnabled(bool enabled)
{
    setProperty("ser", enabled);
    setProperty("serEnabled", enabled);
    update();
}

QString NodeBase::serTrigger() const
{
    QString t = getProperty("serTrigger").toString().trimmed();
    if (t.isEmpty()) t = getProperty("ser_trigger", "rising").toString().trimmed();
    return t.isEmpty() ? "rising" : t.toLower();
}

void NodeBase::setSerTrigger(const QString& trigger)
{
    QString t = trigger.toLower().trimmed();
    setProperty("serTrigger", t);
    setProperty("ser_trigger", t);
    update();
}

bool NodeBase::isEventRecEnabled() const
{
    return eventRecLevelsMask() != 0 || getProperty("eventRecEnabled", false).toBool() || getProperty("event_rec_enabled", false).toBool();
}

void NodeBase::setEventRecEnabled(bool enabled)
{
    if (!enabled) {
        setEventRecLevelsMask(0);
    } else {
        if (eventRecLevelsMask() == 0) {
            setEventRecLevelsMask(1); // default level 1
        }
    }
}

uint8_t NodeBase::eventRecLevelsMask() const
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

void NodeBase::setEventRecLevelsMask(uint8_t mask)
{
    setProperty("event_rec_levels_mask", mask);
    setProperty("eventRecEnabled", mask != 0);
    setProperty("event_rec_enabled", mask != 0);
    for (int l = 1; l <= 3; ++l) {
        if (mask & (1 << (l - 1))) {
            setProperty("eventRecLevel", l);
            break;
        }
    }
    update();
}

bool NodeBase::isEventRecEnabledForLevel(int level) const
{
    if (level < 1 || level > 3) return false;
    return (eventRecLevelsMask() & (1 << (level - 1))) != 0;
}

void NodeBase::setEventRecLevelEnabled(int level, bool enabled)
{
    if (level < 1 || level > 3) return;
    uint8_t mask = eventRecLevelsMask();
    if (enabled) {
        mask |= static_cast<uint8_t>(1 << (level - 1));
    } else {
        mask &= static_cast<uint8_t>(~(1 << (level - 1)));
    }
    setEventRecLevelsMask(mask);
}

QList<int> NodeBase::eventRecLevels() const
{
    QList<int> res;
    uint8_t mask = eventRecLevelsMask();
    for (int l = 1; l <= 3; ++l) {
        if (mask & (1 << (l - 1))) res.append(l);
    }
    return res;
}

int NodeBase::eventRecLevel() const
{
    QList<int> lvls = eventRecLevels();
    if (!lvls.isEmpty()) return lvls.first();
    return getProperty("eventRecLevel", 1).toInt();
}

void NodeBase::setEventRecLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    setEventRecLevelsMask(static_cast<uint8_t>(1 << (level - 1)));
}

bool NodeBase::isEventRecTrigger() const
{
    return getProperty("eventRecTrigger", false).toBool() || getProperty("event_rec_trigger", false).toBool();
}

void NodeBase::setEventRecTrigger(bool trigger)
{
    setProperty("eventRecTrigger", trigger);
    setProperty("event_rec_trigger", trigger);
    update();
}

// ============================================================================
// Gate & Arithmetic Operations Quick-Switching and Arity
// ============================================================================

bool NodeBase::isBooleanGate() const
{
    QString t = m_nodeType.toUpper();
    return t == "AND" || t == "OR" || t == "XOR" || t == "NAND" || t == "NOR";
}

bool NodeBase::isArithmeticOp() const
{
    QString t = m_nodeType.toUpper();
    return t == "ADD" || t == "SUBTRACT" || t == "SUB" ||
           t == "MULTIPLY" || t == "MUL" ||
           t == "DIVIDE" || t == "DIV" ||
           t == "MIN" || t == "MAX";
}

bool NodeBase::isComparator() const
{
    QString t = m_nodeType.toUpper();
    return t.startsWith("CMP_") || t == "CMP" || t == "COMPARE";
}

void NodeBase::switchOperation(const QString& targetType)
{
    QString t = targetType.toUpper();
    if (m_nodeType.toUpper() == t) return;

    m_nodeType = targetType;
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (t == "AND") { setTitle("AND"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "OR") { setTitle("OR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "XOR") { setTitle("XOR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "NAND") { setTitle("NAND"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "NOR") { setTitle("NOR"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "ADD") { setTitle("ADD (+)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "SUBTRACT" || t == "SUB") { m_nodeType = "SUBTRACT"; setTitle("SUB (-)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MULTIPLY" || t == "MUL") { m_nodeType = "MULTIPLY"; setTitle("MUL (*)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "DIVIDE" || t == "DIV") { m_nodeType = "DIVIDE"; setTitle("DIV (/)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MIN") { setTitle("MIN"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "MAX") { setTitle("MAX"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_GT") { setTitle("CMP (>)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_LT") { setTitle("CMP (<)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_GE") { setTitle("CMP (>=)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_LE") { setTitle("CMP (<=)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_EQ") { setTitle("CMP (==)"); setBackgroundColor(theme.surfaceBg); }
    else if (t == "CMP_NE") { setTitle("CMP (!=)"); setBackgroundColor(theme.surfaceBg); }
    else { setTitle(targetType); }

    setToolTip(HelpManager::generateRichTooltip(m_nodeType));
    update();
    if (scene()) scene()->update();
    emit propertyChanged("nodeType", m_nodeType);
}

DataType NodeBase::arithmeticDataType() const
{
    if (!m_inputPins.isEmpty()) {
        return m_inputPins.first()->dataType();
    }
    if (!m_outputPins.isEmpty()) {
        return m_outputPins.first()->dataType();
    }
    return DataType::Float;
}

void NodeBase::setArithmeticDataType(DataType dt)
{
    for (NodePin* pin : m_inputPins) {
        if (pin) pin->setDataType(dt);
    }
    for (NodePin* pin : m_outputPins) {
        if (pin) pin->setDataType(dt);
    }
    setProperty("dataType", static_cast<int>(dt));
    update();
    if (scene()) scene()->update();
    emit propertyChanged("dataType", static_cast<int>(dt));
}

void NodeBase::syncConfiguration()
{
    if (isArithmeticOp()) {
        if (m_properties.contains("dataType")) {
            setArithmeticDataType(static_cast<DataType>(m_properties["dataType"].toInt()));
        }
    } else if (isBooleanGate()) {
        if (m_properties.contains("input_count")) {
            int count = m_properties["input_count"].toInt();
            if (count >= 2 && count <= 32 && count != m_inputPins.size()) {
                setGateInputCount(count);
            }
        }
    }
}

int NodeBase::gateInputCount() const
{
    if (m_properties.contains("input_count")) {
        return m_properties["input_count"].toInt();
    }
    return m_inputPins.size();
}

void NodeBase::setGateInputCount(int count)
{
    count = qBound(2, count, 32);
    if (!isBooleanGate()) {
        return;
    }
    int current = m_inputPins.size();
    if (count > current) {
        for (int k = current; k < count; ++k) {
            QString name = (k < 26) ? QString(QChar('A' + k)) : QString("In%1").arg(k);
            addInputPin(name, DataType::Boolean);
        }
    } else if (count < current) {
        while (m_inputPins.size() > count) {
            NodePin* pin = m_inputPins.takeLast();
            if (pin) {
                if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
                    const auto conns = pin->connections();
                    for (NodeConnection* conn : conns) {
                        if (conn) ngs->removeConnection(conn);
                    }
                }
                if (scene()) scene()->removeItem(pin);
                delete pin;
            }
        }
        updateNodeSize();
        layoutPins();
    }
    setProperty("input_count", count);
    update();
    if (scene()) scene()->update();
    emit propertyChanged("input_count", count);
}
