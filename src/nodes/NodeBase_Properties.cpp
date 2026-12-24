#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include "../variables/VariableManager.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QVariant>

// ============================================================================
// Settings, and the variables that give their values (@VAR). ElementData reads them
// ============================================================================

VariableManager* NodeBase::variables() const
{
    return m_variables;
}

void NodeBase::setVariables(VariableManager* variables)
{
    m_variables = variables;
}

void NodeBase::setGraph(NodeGraph* graph)
{
    m_graph = graph;
    if (graph) setVariables(graph->variables());
}

void NodeBase::setProperty(const QString& name, const QVariant& value)
{
    storeProperty(name, value);
    emit propertyChanged(name, value);
}

void NodeBase::makeTitle(const QString& title)
{
    // With other numbers it is still one that was made: a variable can have changed since then
    static const QRegularExpression numbers("-?[0-9.]+(e[-+]?[0-9]+)?");
    const auto isLike = [this](QString other) { return QString(m_title).remove(numbers) == other.remove(numbers); };
    const ElementSpec* spec = ElementSpecs::find(m_nodeType);
    const bool isNamed = !m_title.isEmpty() && m_title != m_nodeType && !isLike(m_madeTitle) && !(spec && m_title == spec->title);
    m_madeTitle = title;
    if (!isNamed) setTitle(title);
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
    releaseProperty(propertyName);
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
    matchPins();
}

QList<NodePin*> NodeBase::matchPins()
{
    const auto described = [](const QList<NodePin*>& pins) {
        QVector<PinSpec> list;
        for (const NodePin* pin : pins) list.append({pin->name(), pin->dataType()});
        return list;
    };
    const auto same = [](const QVector<PinSpec>& a, const QVector<PinSpec>& b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const PinSpec& x, const PinSpec& y) { return x.name == y.name && x.type == y.type; });
    };
    const QVector<PinSpec> inputsNow = described(m_inputPins), outputsNow = described(m_outputPins);
    QVector<PinSpec> inputs = inputsNow, outputs = outputsNow;
    ElementSpecs::matchPins(*this, inputs, outputs);
    if (same(inputs, inputsNow) && same(outputs, outputsNow)) return {}; // leave the pins and their wires alone

    QList<NodePin*> retyped;
    auto match = [this, &retyped](QList<NodePin*>& pins, const QVector<PinSpec>& wanted, bool input) {
        QList<NodePin*> old = pins;
        pins.clear();
        for (const PinSpec& p : wanted) {
            const auto kept = std::find_if(old.begin(), old.end(), [&p](const NodePin* pin) { return pin->name() == p.name; });
            if (kept != old.end()) {
                if ((*kept)->dataType() != p.type) {
                    (*kept)->setDataType(p.type);
                    retyped.append(*kept);
                }
                pins.append(*kept);
                old.erase(kept);
            } else if (input) {
                addInputPin(p.name, p.type);
            } else {
                addOutputPin(p.name, p.type);
            }
        }
        for (NodePin* pin : old) {
            if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene())) {
                const auto wires = pin->connections();
                for (NodeConnection* wire : wires) sheet->removeConnection(wire);
            }
            if (scene()) scene()->removeItem(pin);
            delete pin;
        }
    };
    match(m_inputPins, inputs, true);
    match(m_outputPins, outputs, false);
    updateNodeSize();
    layoutPins();
    update();
    return retyped;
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
    if (!isBooleanGate()) return;
    count = qBound(2, count, 32);
    storeProperty("input_count", count);
    matchPins();
    update();
    if (scene()) scene()->update();
    emit propertyChanged("input_count", count);
}
