#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include <QtCore/QVariant>

// ============================================================================
// Settings, and the variables that give their values (@VAR). ElementData reads them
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
            const QVariant resolved = valueOfVariable(s.mid(1));
            if (resolved.isValid()) {
                m_properties[propertyName] = resolved;
            } else {
                m_properties.remove(propertyName);
            }
        }
    }
    emit propertyChanged(propertyName, getProperty(propertyName));
}

void NodeBase::setPropertyVariableBindings(const QMap<QString, QString>& bindings)
{
    m_propertyVariables = bindings;
}

// ============================================================================
// Sequence of Events (SER) & Event Recorder Properties
// ============================================================================

void NodeBase::setSerEnabled(bool enabled)
{
    setProperty("ser", enabled);
    setProperty("serEnabled", enabled);
    update();
}

void NodeBase::setSerTrigger(const QString& trigger)
{
    QString t = trigger.toLower().trimmed();
    setProperty("serTrigger", t);
    setProperty("ser_trigger", t);
    update();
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

void NodeBase::setEventRecLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    setEventRecLevelsMask(static_cast<uint8_t>(1 << (level - 1)));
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
