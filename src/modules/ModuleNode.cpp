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
    if (m_instanceOverrides.contains(paramName)) {
        m_instanceOverrides.remove(paramName);
    }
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

void ModuleNode::syncPinsFromDefinition()
{
    if (!m_definition) return;

    updateTitle();

    const auto defInPins = m_definition->inputPins();
    const auto defOutPins = m_definition->outputPins();

    // 1. Fast path check: if existing pins already match desired pins in count, order, name, and type,
    // do not touch pins or existing connections!
    bool inputsMatch = (m_inputPins.size() == defInPins.size());
    if (inputsMatch) {
        for (int i = 0; i < defInPins.size(); ++i) {
            if (m_inputPins[i]->name().compare(defInPins[i].name, Qt::CaseInsensitive) != 0 ||
                m_inputPins[i]->dataType() != defInPins[i].dataType) {
                inputsMatch = false;
                break;
            }
        }
    }

    bool outputsMatch = (m_outputPins.size() == defOutPins.size());
    if (outputsMatch) {
        for (int i = 0; i < defOutPins.size(); ++i) {
            if (m_outputPins[i]->name().compare(defOutPins[i].name, Qt::CaseInsensitive) != 0 ||
                m_outputPins[i]->dataType() != defOutPins[i].dataType) {
                outputsMatch = false;
                break;
            }
        }
    }

    if (inputsMatch && outputsMatch) {
        return;
    }

    auto removeConnectionSafely = [this](NodeConnection* conn) {
        if (!conn) return;
        if (auto* ngs = dynamic_cast<NodeGraphicsScene*>(scene())) {
            ngs->removeConnection(conn);
        } else {
            if (conn->startPin()) conn->startPin()->removeConnection(conn);
            if (conn->endPin()) conn->endPin()->removeConnection(conn);
            if (scene()) scene()->removeItem(conn);
            delete conn;
        }
    };

    auto removePinSafely = [&removeConnectionSafely, this](NodePin* pin) {
        if (!pin) return;
        const auto conns = pin->connections();
        for (NodeConnection* conn : conns) {
            removeConnectionSafely(conn);
        }
        if (scene()) scene()->removeItem(pin);
        delete pin;
    };

    // 2. Reconcile pins safely: only break connections on pins whose data type changes!
    auto reconcilePins = [this, &removeConnectionSafely, &removePinSafely](
        QList<NodePin*>& currentPins,
        const QList<ModuleDefinition::ModulePin>& desiredPins,
        PinType pType)
    {
        QList<NodePin*> newPinList;
        QSet<NodePin*> keptPins;

        for (const auto& desired : desiredPins) {
            NodePin* match = nullptr;
            for (NodePin* existing : currentPins) {
                if (existing && !keptPins.contains(existing) &&
                    existing->name().compare(desired.name, Qt::CaseInsensitive) == 0) {
                    match = existing;
                    break;
                }
            }

            if (match) {
                // If data type changed, break ONLY the connections attached to this pin
                if (match->dataType() != desired.dataType) {
                    const auto conns = match->connections();
                    for (NodeConnection* conn : conns) {
                        removeConnectionSafely(conn);
                    }
                    match->setDataType(desired.dataType);
                }
                keptPins.insert(match);
                newPinList.append(match);
            } else {
                NodePin* newPin = new NodePin(desired.name, pType, desired.dataType, this);
                connect(newPin, &NodePin::pinClicked, this, &ModuleNode::onPinClicked);
                connect(newPin, &NodePin::dataTypeChanged, this, &ModuleNode::onPinDataTypeChanged);
                newPinList.append(newPin);
            }
        }

        // Remove obsolete pins that are no longer in desiredPins
        for (NodePin* existing : currentPins) {
            if (existing && !keptPins.contains(existing)) {
                removePinSafely(existing);
            }
        }

        currentPins = newPinList;
    };

    reconcilePins(m_inputPins, defInPins, PinType::Input);
    reconcilePins(m_outputPins, defOutPins, PinType::Output);

    updateNodeSize();
    layoutPins();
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

