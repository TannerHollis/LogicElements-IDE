#include "stdafx.h"
#include "ModuleNode.h"
#include "ModuleDefinition.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../models/ProjectModel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtGui/QPainter>
#include <QtCore/QDebug>
#include <algorithm>

ModuleNode::ModuleNode(QGraphicsItem* parent)
    : NodeBase("Module", parent)
    , m_definition(nullptr)
{
    updateNodeAppearance();
    connect(this, &NodeBase::propertyChanged, this, [this](const QString& name, const QVariant&) {
        if (name.compare("alias", Qt::CaseInsensitive) == 0) {
            updateTitle();
        } else if (name.compare("width", Qt::CaseInsensitive) == 0 ||
                   name.compare("height", Qt::CaseInsensitive) == 0) {
            updateNodeSize();
        }
    });
}

ModuleNode::ModuleNode(ModuleDefinition* definition, QGraphicsItem* parent)
    : NodeBase("Module", parent)
    , m_definition(nullptr)
{
    updateNodeAppearance();
    connect(this, &NodeBase::propertyChanged, this, [this](const QString& name, const QVariant&) {
        if (name.compare("alias", Qt::CaseInsensitive) == 0) {
            updateTitle();
        } else if (name.compare("width", Qt::CaseInsensitive) == 0 ||
                   name.compare("height", Qt::CaseInsensitive) == 0) {
            updateNodeSize();
        }
    });
    setDefinition(definition);
}

ModuleNode::~ModuleNode()
{
}

QString ModuleNode::alias() const
{
    return getProperty("alias").toString().trimmed();
}

void ModuleNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    updateTitle();
}

void ModuleNode::updateTitle()
{
    QString defName = m_definition ? m_definition->moduleName() : "Module";
    QString al = alias();
    if (!al.isEmpty()) {
        setTitle(QString("[%1] %2").arg(al, defName));
    } else {
        setTitle(defName);
    }
}

void ModuleNode::setDefinition(ModuleDefinition* definition)
{
    if (m_definition == definition) {
        return;
    }
    
    if (m_definition) {
        disconnect(m_definition, &ModuleDefinition::moduleChanged, this, &ModuleNode::onModuleChanged);
        disconnect(m_definition, &ModuleDefinition::pinsChanged, this, &ModuleNode::onPinsChanged);
    }
    
    m_definition = definition;
    
    if (m_definition) {
        m_referencedModuleId = m_definition->moduleId();
        loadFromDefinition();
        connect(m_definition, &ModuleDefinition::moduleChanged, this, &ModuleNode::onModuleChanged);
        connect(m_definition, &ModuleDefinition::pinsChanged, this, &ModuleNode::onPinsChanged);
    }
}

void ModuleNode::setInstanceOverrides(const QVariantMap& overrides)
{
    m_instanceOverrides = overrides;
}

QVariant ModuleNode::getParameterValue(const QString& paramName) const
{
    if (hasPropertyVariable(paramName)) {
        QString varName = getPropertyVariable(paramName);
        if (const VariableManager* known = variables()) {
            VariableDefinition* vd = known->getVariableByName(varName);
            if (vd) {
                return vd->currentValue().isValid() ? vd->currentValue() : vd->defaultValue();
            }
            return known->resolveVariableValue(varName);
        }
    }
    if (m_instanceOverrides.contains(paramName)) {
        return m_instanceOverrides.value(paramName);
    }
    if (m_definition) {
        VariableDefinition* p = m_definition->getParameter(paramName);
        if (p) return p->defaultValue();
    }
    return QVariant();
}

void ModuleNode::setParameterOverride(const QString& paramName, const QVariant& value)
{
    if (paramName.isEmpty()) return;
    if (!value.isValid() || (value.typeId() == QMetaType::QString && value.toString().trimmed().isEmpty())) {
        clearParameterOverride(paramName);
        return;
    }
    m_instanceOverrides[paramName] = value;
    emit propertyChanged(paramName, value);
    update();
}

void ModuleNode::clearParameterOverride(const QString& paramName)
{
    clearPropertyVariable(paramName);
    m_instanceOverrides.remove(paramName);
    m_properties.remove(paramName); // the inspector writes it here too
    emit propertyChanged(paramName, getParameterValue(paramName));
    update();
}

bool ModuleNode::hasParameterOverride(const QString& paramName) const
{
    return hasPropertyVariable(paramName) || m_instanceOverrides.contains(paramName);
}

QMap<QString, VariableEvalResult> ModuleNode::evaluateInstanceVariables() const
{
    if (!m_definition || !m_definition->variables()) {
        return QMap<QString, VariableEvalResult>();
    }

    QVariantMap effectiveParams;
    for (VariableDefinition* p : m_definition->parameters()) {
        if (p) effectiveParams[p->name()] = p->defaultValue();
    }
    for (auto it = m_instanceOverrides.begin(); it != m_instanceOverrides.end(); ++it) {
        effectiveParams[it.key()] = it.value();
    }
    const VariableManager* known = variables();
    const auto bindings = known ? propertyVariableBindings() : QMap<QString, QString>();
    for (auto it = bindings.begin(); it != bindings.end(); ++it) {
        VariableDefinition* vd = known->getVariableByName(it.value());
        if (vd) {
            QVariant val = vd->currentValue().isValid() ? vd->currentValue() : vd->defaultValue();
            if (val.isValid()) {
                effectiveParams[it.key()] = val;
            }
        } else {
            QVariant resolved = known->resolveVariableValue(it.value());
            if (resolved.isValid()) {
                effectiveParams[it.key()] = resolved;
            }
        }
    }

    return m_definition->variables()->evaluateModuleInstanceVariables(
        m_definition->moduleId(), effectiveParams);
}

QVariant ModuleNode::getInstanceVariableValue(const QString& varName) const
{
    QVariant paramVal = getParameterValue(varName);
    if (paramVal.isValid()) {
        return paramVal;
    }

    auto evalResults = evaluateInstanceVariables();
    if (evalResults.contains(varName)) {
        const auto& res = evalResults.value(varName);
        if (res.isValid) {
            return res.numericValue;
        }
    }
    return QVariant();
}

QVariant ModuleNode::getProperty(const QString& name, const QVariant& defaultValue) const
{
    if (hasPropertyVariable(name)) {
        return NodeBase::getProperty(name, defaultValue);
    }
    if (m_instanceOverrides.contains(name)) {
        return m_instanceOverrides.value(name);
    }
    if (m_definition && m_definition->hasParameter(name)) {
        return getParameterValue(name);
    }
    return NodeBase::getProperty(name, defaultValue);
}

void ModuleNode::editModule()
{
    if (m_definition) {
        emit moduleEditRequested(m_definition);
    }
}

void ModuleNode::editInstance()
{
    emit instanceEditRequested(this);
}

void ModuleNode::openModuleEditorDialog()
{
    emit moduleEditorDialogRequested(this);
}

void ModuleNode::makeUnique()
{
    if (!m_definition) {
        return;
    }
    
    m_makeUniqueHandled = false;
    ModuleDefinition* prevDef = m_definition;
    emit makeUniqueRequested(this);

    // Fallback if not handled externally by signal (e.g., in unit tests)
    if (!m_makeUniqueHandled && m_definition && m_definition == prevDef) {
        auto* proj = qobject_cast<ProjectModel*>(m_definition->parent());
        if (proj) {
            ModuleDefinition* newDef = m_definition->clone(m_definition->moduleName() + " (Copy)");
            proj->addModule(newDef);
            setDefinition(newDef);
        }
    }
}

void ModuleNode::setupNode()
{
    NodeBase::setupNode();
    updateNodeAppearance();
    updateNodeSize();
}

bool ModuleNode::validateConnections() const
{
    if (!NodeBase::validateConnections()) {
        return false;
    }
    return m_definition != nullptr;
}

void ModuleNode::loadFromDefinition()
{
    if (!m_definition) {
        return;
    }
    
    updateTitle();
    syncPinsFromDefinition();
    update();
}

namespace {

bool matches(const QList<NodePin*>& pins, const QList<ModuleDefinition::ModulePin>& wanted)
{
    return std::equal(pins.begin(), pins.end(), wanted.begin(), wanted.end(), [](const NodePin* pin, const ModuleDefinition::ModulePin& want) {
        return pin->name().compare(want.name, Qt::CaseInsensitive) == 0 && pin->dataType() == want.dataType;
    });
}

/** Removes the wires of a pin from the sheet that it's on */
void removeWires(const NodePin& pin, QGraphicsScene* scene)
{
    const auto wires = pin.connections();
    for (NodeConnection* wire : wires) {
        if (!wire) continue;
        if (auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene)) {
            sheet->removeConnection(wire);
            continue;
        }
        if (wire->startPin()) wire->startPin()->removeConnection(wire);
        if (wire->endPin()) wire->endPin()->removeConnection(wire);
        if (scene) scene->removeItem(wire);
        delete wire;
    }
}

} // namespace

void ModuleNode::syncPinsFromDefinition()
{
    if (!m_definition) return;

    if (title() != alias()) updateTitle(); // one that was opened from a file has only its alias, and other pins don't change that
    if (matches(m_inputPins, m_definition->inputPins()) && matches(m_outputPins, m_definition->outputPins())) return;

    syncPins(PinType::Input);
    syncPins(PinType::Output);
    updateNodeSize();
    layoutPins();
}

void ModuleNode::syncPins(PinType side)
{
    const bool isInput = side == PinType::Input;
    const auto wanted = isInput ? m_definition->inputPins() : m_definition->outputPins();
    QList<NodePin*>& current = isInput ? m_inputPins : m_outputPins;
    QList<NodePin*> before = current;
    QList<NodePin*> pins;
    for (const auto& want : wanted) {
        const auto same = std::find_if(before.begin(), before.end(), [&want](const NodePin* pin) { return pin && pin->name().compare(want.name, Qt::CaseInsensitive) == 0; });
        if (same == before.end()) {
            NodePin* pin = new NodePin(want.name, side, want.dataType, this);
            connect(pin, &NodePin::pinClicked, this, &ModuleNode::onPinClicked);
            connect(pin, &NodePin::dataTypeChanged, this, &ModuleNode::onPinDataTypeChanged);
            pins.append(pin);
            continue;
        }
        NodePin* pin = *same;
        before.erase(same);
        if (pin->dataType() != want.dataType) { // its wires carry the old type
            removeWires(*pin, scene());
            pin->setDataType(want.dataType);
        }
        pins.append(pin);
    }
    for (NodePin* pin : before) { // what is left isn't wanted
        if (!pin) continue;
        removeWires(*pin, scene());
        if (scene()) scene()->removeItem(pin);
        delete pin;
    }
    current = pins;
}

void ModuleNode::updateNodeAppearance()
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    setBackgroundColor(theme.surfaceBg);
    setBorderColor(theme.borderColor);
}

void ModuleNode::onModuleChanged()
{
    loadFromDefinition();
}

void ModuleNode::onPinsChanged()
{
    syncPinsFromDefinition();
}

int ModuleNode::getLinkedInstanceCount() const
{
    if (!m_definition) return 1;
    if (auto* proj = qobject_cast<ProjectModel*>(m_definition->parent())) {
        return proj->countModuleInstances(m_definition->moduleId());
    }
    if (scene()) {
        int count = 0;
        for (QGraphicsItem* item : scene()->items()) {
            if (auto* mod = dynamic_cast<ModuleNode*>(item)) {
                if (mod->definition() && mod->definition()->moduleId() == m_definition->moduleId()) {
                    count++;
                }
            }
        }
        if (count > 0) return count;
    }
    return 1;
}

QSizeF ModuleNode::minimumSize() const
{
    qreal width = MIN_WIDTH;
    qreal height = MIN_HEIGHT;

    QFontMetrics metrics(QFont("Segoe UI", 9, QFont::Bold));
    int badgeSpace = 45;
    int linkedCount = getLinkedInstanceCount();
    if (linkedCount > 1) {
        QFont font("Segoe UI", 7, QFont::Bold);
        QFontMetrics fm(font);
        badgeSpace = fm.horizontalAdvance(QString("LINKED: %1").arg(linkedCount)) + 24;
    }
    qreal titleWidth = metrics.horizontalAdvance(m_title) + badgeSpace + 24;
    width = qMax(width, titleWidth);

    QFontMetrics pinFontMetrics(QFont("Arial", 8));
    qreal maxInWidth = 0;
    for (NodePin* pin : m_inputPins) {
        if (pin && !pin->name().isEmpty()) {
            maxInWidth = qMax(maxInWidth, static_cast<qreal>(pinFontMetrics.horizontalAdvance(pin->name())));
        }
    }
    qreal maxOutWidth = 0;
    for (NodePin* pin : m_outputPins) {
        if (pin && !pin->name().isEmpty()) {
            maxOutWidth = qMax(maxOutWidth, static_cast<qreal>(pinFontMetrics.horizontalAdvance(pin->name())));
        }
    }
    qreal labelsWidth = 14.0 + maxInWidth + 24.0 + maxOutWidth + 14.0;
    width = qMax(width, labelsWidth);

    int maxPins = qMax(m_inputPins.size(), m_outputPins.size());
    qreal pinHeight = maxPins * m_pinSpacing;
    height = qMax(height, m_titleHeight + pinHeight + 25);

    return QSizeF(width, height);
}

qreal ModuleNode::customWidth() const
{
    return getRawProperty("width").toReal();
}

qreal ModuleNode::customHeight() const
{
    return getRawProperty("height").toReal();
}

