#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/ConnectionManager.h"
#include "../utils/Logger.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneHoverEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>
#include <QtCore/QUuid>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include "../boards/BoardProfile.h"
#include "../models/NodeGraph.h"
#include "../utils/HelpManager.h"

NodeBase::NodeBase(const QString& nodeType, QGraphicsItem* parent)
    : QObject(nullptr)
    , QGraphicsItem(parent)
    , m_nodeType(nodeType)
    , m_nodeId(QUuid::createUuid().toString())
    , m_title(nodeType)
    , m_hovered(false)
    , m_selected(false)
    , m_dragging(false)
    , m_titleHeight(TITLE_HEIGHT)
    , m_pinSpacing(PIN_SPACING)
    , m_drawingConnection(false)
    , m_connectionStartPin(nullptr)
{
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setAcceptHoverEvents(true);
    
    m_backgroundColor = getDefaultBackgroundColor();
    m_borderColor = getDefaultBorderColor();
    
    setupNode();
    updateNodeSize();
    layoutPins();
    
    // Set rich HTML tooltip with element title, pins, parameters and F1 hint
    setToolTip(HelpManager::generateRichTooltip(m_nodeType));
}

NodeBase::~NodeBase()
{
    // Remove all pins
    qDeleteAll(m_inputPins);
    qDeleteAll(m_outputPins);
    m_inputPins.clear();
    m_outputPins.clear();
}

void NodeBase::setBackgroundColor(const QColor& color)
{
    m_backgroundColor = color;
    update();
}

void NodeBase::setBorderColor(const QColor& color)
{
    m_borderColor = color;
    update();
}

void NodeBase::setTitle(const QString& title)
{
    m_title = title;
    updateNodeSize();
    layoutPins();
    update();
}

void NodeBase::addInputPin(const QString& name, DataType dataType)
{
    NodePin* pin = new NodePin(name, PinType::Input, dataType, this);
    m_inputPins.append(pin);
    
    // Connect pin signals
    connect(pin, &NodePin::pinClicked, this, &NodeBase::onPinClicked);
    connect(pin, &NodePin::dataTypeChanged, this, &NodeBase::onPinDataTypeChanged);
    
    updateNodeSize();
    layoutPins();
}

void NodeBase::addOutputPin(const QString& name, DataType dataType)
{
    NodePin* pin = new NodePin(name, PinType::Output, dataType, this);
    m_outputPins.append(pin);
    
    // Connect pin signals
    connect(pin, &NodePin::pinClicked, this, &NodeBase::onPinClicked);
    connect(pin, &NodePin::dataTypeChanged, this, &NodeBase::onPinDataTypeChanged);
    
    updateNodeSize();
    layoutPins();
}

void NodeBase::clearPins()
{
    for (NodePin* pin : m_inputPins) {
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
    m_inputPins.clear();

    for (NodePin* pin : m_outputPins) {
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
    m_outputPins.clear();
    updateNodeSize();
    layoutPins();
}

NodePin* NodeBase::getInputPin(const QString& name) const
{
    for (NodePin* pin : m_inputPins) {
        if (pin->name().compare(name, Qt::CaseInsensitive) == 0) {
            return pin;
        }
    }
    return nullptr;
}

NodePin* NodeBase::getOutputPin(const QString& name) const
{
    for (NodePin* pin : m_outputPins) {
        if (pin->name().compare(name, Qt::CaseInsensitive) == 0) {
            return pin;
        }
    }
    return nullptr;
}

NodePin* NodeBase::getPinByName(const QString& name, PinType pinType) const
{
    if (pinType == PinType::Input) {
        return getInputPin(name);
    } else {
        return getOutputPin(name);
    }
}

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
            if (VariableManager* vm = VariableManager::instance()) {
                if (VariableDefinition* def = vm->getVariableByName(vName)) {
                    m_properties[propertyName] = def->currentValue();
                }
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

QRectF NodeBase::boundingRect() const
{
    return QRectF(0, 0, m_nodeSize.width(), m_nodeSize.height());
}

static void drawElementWatermark(QPainter* painter, const QRectF& bodyRect, const QString& nodeType, const ThemeColors& theme)
{
    if (bodyRect.width() < 24 || bodyRect.height() * 0.45 < 8) return;
    
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    
    // Very faint watermark: ~7-9% opacity
    QColor wmColor = theme.textPrimary;
    wmColor.setAlpha(theme.isDark ? 22 : 18);
    QPen pen(wmColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    
    qreal cx = bodyRect.center().x();
    qreal cy = bodyRect.center().y();
    qreal maxW = qMin(bodyRect.width() * 0.45, 38.0);
    qreal maxH = qMin(bodyRect.height() * 0.45, 26.0);
    qreal x0 = cx - maxW * 0.5;
    qreal y0 = cy - maxH * 0.5;
    qreal x1 = cx + maxW * 0.5;
    qreal y1 = cy + maxH * 0.5;
    
    QString type = nodeType.trimmed().toUpper();
    
    if (type == "OR" || type == "NOR") {
        qreal right = (type == "NOR") ? x1 - 5 : x1;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.quadTo(x0 + maxW * 0.25, cy, x0, y1);
        path.quadTo(x0 + maxW * 0.65, y1, right, cy);
        path.quadTo(x0 + maxW * 0.65, y0, x0, y0);
        painter->drawPath(path);
        if (type == "NOR") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "AND" || type == "NAND") {
        qreal right = (type == "NAND") ? x1 - 5 : x1;
        qreal straightW = (right - x0) * 0.5;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x0 + straightW, y1);
        path.arcTo(QRectF(x0, y0, right - x0, maxH), -90, 180);
        path.lineTo(x0, y0);
        painter->drawPath(path);
        if (type == "NAND") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "XOR" || type == "XNOR") {
        qreal right = (type == "XNOR") ? x1 - 5 : x1;
        QPainterPath backArc;
        backArc.moveTo(x0, y0);
        backArc.quadTo(x0 + maxW * 0.22, cy, x0, y1);
        painter->drawPath(backArc);
        
        qreal offX = maxW * 0.16;
        QPainterPath body;
        body.moveTo(x0 + offX, y0);
        body.quadTo(x0 + offX + maxW * 0.22, cy, x0 + offX, y1);
        body.quadTo(x0 + offX + maxW * 0.55, y1, right, cy);
        body.quadTo(x0 + offX + maxW * 0.55, y0, x0 + offX, y0);
        painter->drawPath(body);
        if (type == "XNOR") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "NOT" || type == "BUFFER") {
        qreal right = (type == "NOT") ? x1 - 5 : x1;
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(right, cy);
        path.closeSubpath();
        painter->drawPath(path);
        if (type == "NOT") {
            painter->drawEllipse(QPointF(x1 - 2.5, cy), 2.5, 2.5);
        }
    } else if (type == "MUX") {
        QPainterPath path;
        path.moveTo(x0, y0);
        path.lineTo(x0, y1);
        path.lineTo(x1, cy + maxH * 0.25);
        path.lineTo(x1, cy - maxH * 0.25);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type == "DEMUX") {
        QPainterPath path;
        path.moveTo(x0, cy - maxH * 0.25);
        path.lineTo(x0, cy + maxH * 0.25);
        path.lineTo(x1, y1);
        path.lineTo(x1, y0);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type == "TON" || type == "TOF" || type == "TP" || type.contains("TIMER")) {
        qreal r = qMin(maxW, maxH) * 0.45;
        painter->drawEllipse(QPointF(cx, cy), r, r);
        painter->drawLine(QPointF(cx, cy), QPointF(cx, cy - r * 0.65));
        painter->drawLine(QPointF(cx, cy), QPointF(cx + r * 0.5, cy));
    } else if (type == "CTU" || type == "CTD" || type == "CTUD" || type.contains("COUNTER")) {
        QPainterPath path;
        path.moveTo(x0, y1);
        path.lineTo(x0 + maxW * 0.33, y1);
        path.lineTo(x0 + maxW * 0.33, cy);
        path.lineTo(x0 + maxW * 0.66, cy);
        path.lineTo(x0 + maxW * 0.66, y0);
        path.lineTo(x1, y0);
        painter->drawPath(path);
    } else if (type.contains("REGISTER") || type.contains("LATCH") || type.contains("FLIP_FLOP") || type == "DFF") {
        qreal boxW = qMin(bodyRect.width() * 0.34, 26.0);
        qreal boxH = qMin(bodyRect.height() * 0.48, 30.0);
        qreal bx0 = cx - boxW * 0.5;
        qreal by0 = cy - boxH * 0.5 + 3.0;
        QRectF box(bx0, by0, boxW, boxH);
        painter->drawRoundedRect(box, 3.0, 3.0);

        // Dynamic clock input indicator: symmetrical wedge on the flat left edge
        qreal clkY = by0 + boxH * 0.62;
        qreal clkHalfH = qMin(boxH * 0.14, 4.0);
        qreal clkDepth = qMin(boxW * 0.22, 5.0);

        QPainterPath clk;
        clk.moveTo(bx0, clkY - clkHalfH);
        clk.lineTo(bx0 + clkDepth, clkY);
        clk.lineTo(bx0, clkY + clkHalfH);
        painter->drawPath(clk);
    } else if (type == "SIN" || type == "COS" || type == "TAN" || type == "ASIN" || 
               type == "ACOS" || type == "ATAN" || type == "ATAN2" || type.contains("PHASOR") || type == "FREQ_EST") {
        QPainterPath wave;
        wave.moveTo(x0, cy);
        wave.cubicTo(x0 + maxW * 0.25, y0, x0 + maxW * 0.25, y0, cx, cy);
        wave.cubicTo(x0 + maxW * 0.75, y1, x0 + maxW * 0.75, y1, x1, cy);
        painter->drawPath(wave);
    } else if (type == "LPF" || type == "BIQUAD" || type == "FIR_FILTER") {
        QPainterPath filt;
        filt.moveTo(x0, y0 + maxH * 0.2);
        filt.lineTo(cx, y0 + maxH * 0.2);
        filt.quadTo(x0 + maxW * 0.75, y0 + maxH * 0.2, x1, y1);
        painter->drawPath(filt);
    } else if (type.contains("INPUT") || type == "PORTINPUT") {
        QPainterPath arr;
        arr.moveTo(x0, cy);
        arr.lineTo(x1, cy);
        arr.moveTo(x1 - 5, cy - 4);
        arr.lineTo(x1, cy);
        arr.lineTo(x1 - 5, cy + 4);
        painter->drawPath(arr);
    } else if (type.contains("OUTPUT") || type == "PORTOUTPUT") {
        QPainterPath arr;
        arr.moveTo(x0, cy);
        arr.lineTo(x1, cy);
        arr.moveTo(x1 - 5, cy - 4);
        arr.lineTo(x1, cy);
        arr.lineTo(x1 - 5, cy + 4);
        painter->drawPath(arr);
    } else {
        QString sym;
        if (type == "ADD" || type == "CADD") sym = "+";
        else if (type == "SUB" || type == "CSUB") sym = "−";
        else if (type == "MUL" || type == "CMUL") sym = "×";
        else if (type == "DIV" || type == "CDIV") sym = "÷";
        else if (type == "MOD") sym = "%";
        else if (type == "SQRT") sym = "√";
        else if (type == "POW") sym = "xʸ";
        else if (type == "EXP") sym = "eˣ";
        else if (type == "LOG" || type == "LOG10") sym = "log";
        else if (type == "ABS") sym = "|x|";
        else if (type == "NEG") sym = "±";
        else if (type == "CMP_EQ") sym = "==";
        else if (type == "CMP_NE") sym = "!=";
        else if (type == "CMP_GT") sym = ">";
        else if (type == "CMP_LT") sym = "<";
        else if (type == "CMP_GE") sym = "≥";
        else if (type == "CMP_LE") sym = "≤";
        else if (type == "CODEBLOCK" || type == "CODE_BLOCK") sym = "{ ; }";
        else if (type == "MODULE" || type == "CUSTOM") sym = "[ IC ]";
        
        if (!sym.isEmpty()) {
            QFont symFont("Segoe UI", (sym.length() > 2) ? 10 : 15, QFont::Bold);
            painter->setFont(symFont);
            QRectF textRect(x0 - 8, y0 - 4, maxW + 16, maxH + 8);
            painter->drawText(textRect, Qt::AlignCenter, sym);
        }
    }
    
    painter->restore();
}

void NodeBase::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)
    
    QRectF rect = boundingRect();
    const auto& theme = ThemeManager::instance()->currentTheme();
    
    // Draw background using neutral theme surface
    QColor bgColor = theme.surfaceBg;
    if (m_hovered) {
        bgColor = theme.isDark ? bgColor.lighter(112) : bgColor.darker(104);
    }
    if (m_selected) {
        bgColor = theme.isDark ? bgColor.lighter(118) : bgColor.darker(106);
    }
    
    QColor borderCol = m_selected ? theme.primaryAccent : (m_hovered ? theme.borderColor.lighter(130) : theme.borderColor);
    painter->setBrush(QBrush(bgColor));
    painter->setPen(QPen(borderCol, BORDER_WIDTH));
    painter->drawRoundedRect(rect, 8, 8);
    
    // Draw optional faint element watermark
    if (AppSettings::showElementWatermarks()) {
        QRectF bodyRect(0, m_titleHeight, rect.width(), rect.height() - m_titleHeight);
        drawElementWatermark(painter, bodyRect, m_nodeType, theme);
    }
    
    // Draw title bar using theme surfaceVariantBg
    QRectF titleRect(1, 1, rect.width() - 2, m_titleHeight - 1);
    painter->setBrush(QBrush(theme.surfaceVariantBg));
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(titleRect, 7, 7);
    painter->drawLine(QPointF(1, m_titleHeight), QPointF(rect.width() - 1, m_titleHeight));
    
    // Draw title text
    painter->setPen(QPen(theme.textPrimary, 1));
    static const QFont s_titleFont("Segoe UI", 9, QFont::Bold);
    painter->setFont(s_titleFont);
    painter->drawText(titleRect, Qt::AlignCenter, m_title);
    
    // Draw selection highlight
    if (m_selected) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(theme.primaryAccent, 2.5));
        painter->drawRoundedRect(rect.adjusted(1, 1, -1, -1), 8, 8);
    }

    // Check layer / overlay modes from parent scene
    NodeGraphicsScene* nScene = qobject_cast<NodeGraphicsScene*>(scene());
    OverlayMode overlay = nScene ? nScene->overlayMode() : OverlayMode::Normal;

    if (overlay == OverlayMode::SER) {
        if (isSerEnabled()) {
            painter->save();
            painter->setBrush(Qt::NoBrush);
            // Distinct glowing amber highlight border
            QPen serPen(QColor(255, 170, 0), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(serPen);
            painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

            // Draw SER Badge
            QString edge = serTrigger();
            QString edgeText = (edge == "falling") ? "FALL" : (edge == "both" ? "BOTH" : "RISE");
            QString badge = QString("SER:%1").arg(edgeText);
            QFont badgeFont("Arial", 7, QFont::Bold);
            painter->setFont(badgeFont);
            QFontMetrics fm(badgeFont);
            int badgeW = fm.horizontalAdvance(badge) + 8;
            int badgeH = 15;
            QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

            painter->setBrush(QBrush(QColor(255, 170, 0)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(badgeRect, 3, 3);

            painter->setPen(QPen(QColor(0, 0, 0)));
            painter->drawText(badgeRect, Qt::AlignCenter, badge);
            painter->restore();
        } else {
            // De-emphasize non-SER nodes
            painter->save();
            painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(rect, 8, 8);
            painter->restore();
        }
    } else if (overlay == OverlayMode::EventRecorderLevel1 ||
               overlay == OverlayMode::EventRecorderLevel2 ||
               overlay == OverlayMode::EventRecorderLevel3) {
        int activeOverlayLevel = (overlay == OverlayMode::EventRecorderLevel1) ? 1 :
                                 ((overlay == OverlayMode::EventRecorderLevel2) ? 2 : 3);

        if (isEventRecTrigger()) {
            int trigLvl = getProperty("target_level", 0).toInt();
            bool applies = (trigLvl == 0 || trigLvl == activeOverlayLevel);
            if (applies) {
                painter->save();
                painter->setBrush(Qt::NoBrush);
                // Prominent glowing emerald trigger highlight
                QPen trigPen(QColor(0, 230, 118), 3.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                painter->setPen(trigPen);
                painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

                // Draw Trigger Badge
                QString badge = "REC TRIG";
                QFont badgeFont("Arial", 7, QFont::Bold);
                painter->setFont(badgeFont);
                QFontMetrics fm(badgeFont);
                int badgeW = fm.horizontalAdvance(badge) + 8;
                int badgeH = 15;
                QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

                painter->setBrush(QBrush(QColor(0, 230, 118)));
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(badgeRect, 3, 3);

                painter->setPen(QPen(QColor(0, 0, 0)));
                painter->drawText(badgeRect, Qt::AlignCenter, badge);
                painter->restore();
            } else {
                painter->save();
                painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(rect, 8, 8);
                painter->restore();
            }
        } else if (isEventRecEnabledForLevel(activeOverlayLevel)) {
            painter->save();
            painter->setBrush(Qt::NoBrush);
            // Prominent glowing purple/magenta channel highlight
            QPen recPen(QColor(186, 104, 200), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(recPen);
            painter->drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 9, 9);

            // Draw Recording Level Badge showing all levels this register participates in
            QList<int> lvls = eventRecLevels();
            QStringList lvlStrs;
            for (int l : lvls) lvlStrs.append(QString("L%1").arg(l));
            QString badge = QString("REC %1").arg(lvlStrs.isEmpty() ? QString("L%1").arg(activeOverlayLevel) : lvlStrs.join(","));
            QFont badgeFont("Arial", 7, QFont::Bold);
            painter->setFont(badgeFont);
            QFontMetrics fm(badgeFont);
            int badgeW = fm.horizontalAdvance(badge) + 8;
            int badgeH = 15;
            QRectF badgeRect(rect.width() - badgeW - 4, 3, badgeW, badgeH);

            painter->setBrush(QBrush(QColor(186, 104, 200)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(badgeRect, 3, 3);

            painter->setPen(QPen(QColor(255, 255, 255)));
            painter->drawText(badgeRect, Qt::AlignCenter, badge);
            painter->restore();
        } else {
            // De-emphasize non-Event-Recorder nodes for this level
            painter->save();
            painter->setBrush(QBrush(QColor(15, 15, 15, 150)));
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(rect, 8, 8);
            painter->restore();
        }
    }
}

QVariant NodeBase::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == QGraphicsItem::ItemPositionChange && scene()) {
        if (auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene())) {
            if (ngScene->snapToGrid()) {
                return ngScene->snapToGrid(value.toPointF());
            }
        }
        return value;
    }

    if (change == QGraphicsItem::ItemPositionHasChanged) {
        // Store old position for invalidation
        QPointF oldPos = pos();
        
        // Notify connections that node position changed
        for (NodePin* pin : m_inputPins) {
            for (NodeConnection* connection : pin->connections()) {
                connection->updatePath();
            }
        }
        for (NodePin* pin : m_outputPins) {
            for (NodeConnection* connection : pin->connections()) {
                connection->updatePath();
            }
        }
        
        // Invalidate the old and new areas with margin
        if (scene()) {
            QRectF oldRect = boundingRect();
            oldRect.adjust(-5, -5, 5, 5); // Increased margin
            oldRect.moveTopLeft(oldPos);
            scene()->update(oldRect);
            
            QRectF newRect = boundingRect();
            newRect.adjust(-5, -5, 5, 5); // Increased margin
            newRect.moveTopLeft(value.toPointF());
            scene()->update(newRect);
        }
    } else if (change == QGraphicsItem::ItemSelectedHasChanged) {
        m_selected = value.toBool();
        emit selectionChanged(this);
        
        // Repaint local bounding rect for selection changes
        if (scene()) {
            QRectF rect = boundingRect();
            rect.adjust(-5, -5, 5, 5); // Margin for selection border
            rect.moveTopLeft(pos());
            scene()->update(rect);
        }
        update();
    }
    
    return QGraphicsItem::itemChange(change, value);
}

QPointF NodeBase::getInputPinPosition(const QString& pinName) const
{
    NodePin* pin = getInputPin(pinName);
    if (pin) {
        return pin->pos();
    }
    return QPointF();
}

QPointF NodeBase::getOutputPinPosition(const QString& pinName) const
{
    NodePin* pin = getOutputPin(pinName);
    if (pin) {
        return pin->pos();
    }
    return QPointF();
}

bool NodeBase::validateConnections() const
{
    // Check if all required input pins are connected
    for (NodePin* pin : m_inputPins) {
        if (!pin->isConnected()) {
            // TODO: Check if pin is required
            // For now, assume all pins are optional
        }
    }
    
    return true;
}

void NodeBase::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    LOG_DEBUG_F(LogCategory::Events, "=== NodeBase::mousePressEvent ===");
    LOG_DEBUG_F(LogCategory::Events, "Node: %s Button: %d Modifiers: %d", 
                nodeType().toLocal8Bit().constData(), 
                static_cast<int>(event->button()), 
                static_cast<int>(event->modifiers()));
    LOG_DEBUG_F(LogCategory::Events, "Local position: %s Scene position: %s", 
                QString("(%1, %2)").arg(event->pos().x()).arg(event->pos().y()).toLocal8Bit().constData(),
                QString("(%1, %2)").arg(event->scenePos().x()).arg(event->scenePos().y()).toLocal8Bit().constData());
    LOG_DEBUG_F(LogCategory::Events, "Node position: %s Node selected: %s", 
                QString("(%1, %2)").arg(pos().x()).arg(pos().y()).toLocal8Bit().constData(),
                isSelected() ? "true" : "false");
    
    if (event->button() == Qt::LeftButton) {
        // Reset any previous connection state
        m_drawingConnection = false;
        m_connectionStartPin = nullptr;
        
        // Check if clicking on a pin
        NodePin* pin = getPinAtPosition(event->pos());
        if (pin) {
            NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
            if (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal) {
                // In overlay modes (SER, Event Recorder L1-L3), wire connection creation is prohibited
                event->accept();
                return;
            }
            if (nodeScene && nodeScene->isDrawingConnection()) {
                ConnectionManager* cm = nodeScene->connectionManager();
                if (cm->connectionStartPin() == pin) {
                    cm->cancelConnection();
                } else if (cm->connectionStartPin()->canConnectTo(pin)) {
                    cm->finishConnection(pin->getConnectionPoint());
                } else {
                    cm->cancelConnection();
                    cm->startConnection(this, pin);
                }
                event->accept();
                return;
            }
            
            LOG_DEBUG_F(LogCategory::Events, "Pin clicked: %s - Starting connection drawing", 
                        pin->name().toLocal8Bit().constData());
            m_drawingConnection = true;
            m_connectionStartPin = pin;
            if (nodeScene) {
                nodeScene->connectionManager()->startConnection(this, pin);
            } else {
                emit connectionStarted(this, pin);
            }
            event->accept();
            return;
        }
        
        LOG_DEBUG(LogCategory::Events, "Node body clicked - enabling dragging");
        // For node clicks, call parent mousePressEvent to enable dragging
        // The scene's selection logic will handle selection properly
        QGraphicsItem::mousePressEvent(event);
    } else {
        QGraphicsItem::mousePressEvent(event);
    }
}

void NodeBase::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    if (nodeScene && nodeScene->isDrawingConnection()) {
        nodeScene->connectionManager()->updateConnection(event->scenePos());
        event->accept();
        return;
    }
    
    if (m_drawingConnection) {
        event->accept();
    } else {
        QGraphicsItem::mouseMoveEvent(event);
    }
}

void NodeBase::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    if (nodeScene && nodeScene->isDrawingConnection()) {
        ConnectionManager* cm = nodeScene->connectionManager();
        if (cm && cm->connectionStartPin()) {
            NodePin* targetPin = cm->findTargetPin(event->scenePos());
            if (!targetPin && cm->highlightedPin()) {
                targetPin = cm->highlightedPin();
            }
            if (targetPin && targetPin != cm->connectionStartPin() && cm->connectionStartPin()->canConnectTo(targetPin)) {
                cm->finishConnection(targetPin->getConnectionPoint());
            } else {
                qreal dist = QLineF(cm->connectionStartPin()->getConnectionPoint(), event->scenePos()).length();
                if (dist > 14.0) {
                    cm->cancelConnection();
                }
            }
        }
        event->accept();
        return;
    }
    
    QGraphicsItem::mouseReleaseEvent(event);
}

void NodeBase::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = true;
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void NodeBase::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hovered = false;
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}

void NodeBase::setupNode()
{
    // Override in derived classes to add specific pins and properties
}

void NodeBase::updateNodeSize()
{
    qreal width = MIN_WIDTH;
    qreal height = MIN_HEIGHT;
    
    // Calculate width based on title length
    QFontMetrics metrics(QFont("Arial", 10, QFont::Bold));
    qreal titleWidth = metrics.horizontalAdvance(m_title) + 24;
    width = qMax(width, titleWidth);
    
    // Calculate width based on pin labels so input and output text never overlap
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
    // Pin margin: PIN_RADIUS (6.0) + textSpacing (8.0) = 14.0 from left and right edges
    // Center gap between input and output text: 20.0
    qreal labelsWidth = 14.0 + maxInWidth + 20.0 + maxOutWidth + 14.0;
    width = qMax(width, labelsWidth);
    
    // Calculate height based on number of pins
    int maxPins = qMax(m_inputPins.size(), m_outputPins.size());
    qreal pinHeight = maxPins * m_pinSpacing;
    height = qMax(height, m_titleHeight + pinHeight + 20);
    
    QSizeF newSize(width, height);
    if (m_nodeSize != newSize) {
        prepareGeometryChange();
        m_nodeSize = newSize;
        layoutPins();
        update();
    }
}

void NodeBase::layoutPins()
{
    qreal pinY = m_titleHeight + 10;
    
    // Layout input pins on the left
    for (int i = 0; i < m_inputPins.size(); ++i) {
        NodePin* pin = m_inputPins[i];
        QPointF pinPos(0, pinY + i * m_pinSpacing);
        pin->setPos(pinPos);
        for (NodeConnection* conn : pin->connections()) {
            if (conn) conn->updatePath();
        }
    }
    
    // Layout output pins on the right
    for (int i = 0; i < m_outputPins.size(); ++i) {
        NodePin* pin = m_outputPins[i];
        QPointF pinPos(m_nodeSize.width(), pinY + i * m_pinSpacing);
        pin->setPos(pinPos);
        for (NodeConnection* conn : pin->connections()) {
            if (conn) conn->updatePath();
        }
    }
}

void NodeBase::updateVisualState()
{
    update();
}

NodePin* NodeBase::getPinAtPosition(const QPointF& position) const
{
    // Radial distance check centered exactly on each pin's local position (pin->pos())
    constexpr qreal HIT_TOLERANCE = 14.0;
    for (NodePin* pin : m_inputPins) {
        if (QLineF(position, pin->pos()).length() <= HIT_TOLERANCE) {
            return pin;
        }
    }
    for (NodePin* pin : m_outputPins) {
        if (QLineF(position, pin->pos()).length() <= HIT_TOLERANCE) {
            return pin;
        }
    }
    return nullptr;
}

void NodeBase::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Only select this node if no nodes are currently selected
    // This preserves multi-selection when right-clicking on a selected node
    QList<QGraphicsItem*> selectedItems = scene()->selectedItems();
    if (selectedItems.isEmpty()) {
        setSelected(true);
    }
    
    // Create context menu
    QMenu contextMenu;
    
    // Check if multiple nodes are selected
    QList<NodeBase*> selectedNodes;
    for (QGraphicsItem* item : selectedItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        if (node) {
            selectedNodes.append(node);
        }
    }
    
    bool multipleSelected = selectedNodes.size() > 1;
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    bool inOverlay = (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal);
    
    // Multi-selection alignment and organization
    if (multipleSelected && nodeScene) {
        QMenu* alignMenu = contextMenu.addMenu("Align");
        QAction* aLeft = alignMenu->addAction("Align Left");
        QAction* aRight = alignMenu->addAction("Align Right");
        QAction* aTop = alignMenu->addAction("Align Top");
        QAction* aBottom = alignMenu->addAction("Align Bottom");
        alignMenu->addSeparator();
        QAction* aCenterH = alignMenu->addAction("Align Centers Horizontally");
        QAction* aCenterV = alignMenu->addAction("Align Centers Vertically");

        connect(aLeft, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
        });
        connect(aRight, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Right);
        });
        connect(aTop, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
        });
        connect(aBottom, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Bottom);
        });
        connect(aCenterH, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterHorizontal);
        });
        connect(aCenterV, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterVertical);
        });

        if (selectedNodes.size() >= 3) {
            QMenu* distMenu = contextMenu.addMenu("Distribute");
            QAction* dH = distMenu->addAction("Distribute Horizontally");
            QAction* dV = distMenu->addAction("Distribute Vertically");
            connect(dH, &QAction::triggered, this, [nodeScene]() {
                nodeScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
            });
            connect(dV, &QAction::triggered, this, [nodeScene]() {
                nodeScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
            });
        }

        QAction* snapAction = contextMenu.addAction("Snap Selection to Grid");
        connect(snapAction, &QAction::triggered, this, [nodeScene]() {
            nodeScene->snapSelectedNodesToGrid();
        });
        contextMenu.addSeparator();
    }

    // Quick-switch menus for operator blocks (disabled in overlay modes)
    if (!inOverlay && !multipleSelected && isBooleanGate()) {
        QMenu* opMenu = contextMenu.addMenu("Operation");
        QString curType = m_nodeType.toUpper();
        struct GateOption { QString type; QString label; };
        QList<GateOption> options = {
            {"AND", "AND Gate"},
            {"OR", "OR Gate"},
            {"XOR", "XOR Gate"},
            {"NAND", "NAND Gate"},
            {"NOR", "NOR Gate"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type) a->setChecked(true);
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }

        QMenu* inMenu = contextMenu.addMenu("Inputs");
        int curCount = gateInputCount();
        const QList<int> countOptions = {2, 3, 4, 5, 6, 7, 8, 12, 16};
        for (int c : countOptions) {
            QAction* ca = inMenu->addAction(QString("%1 Inputs").arg(c));
            ca->setCheckable(true);
            if (curCount == c) ca->setChecked(true);
            connect(ca, &QAction::triggered, this, [this, c]() {
                setGateInputCount(c);
            });
        }
        contextMenu.addSeparator();
    } else if (!inOverlay && !multipleSelected && isArithmeticOp()) {
        QMenu* opMenu = contextMenu.addMenu("Operation");
        QString curType = m_nodeType.toUpper();
        struct MathOption { QString type; QString label; };
        QList<MathOption> options = {
            {"ADD", "Add (+)"},
            {"SUBTRACT", "Subtract (-)"},
            {"MULTIPLY", "Multiply (*)"},
            {"DIVIDE", "Divide (/)"},
            {"MIN", "Minimum"},
            {"MAX", "Maximum"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type || (curType == "SUB" && opt.type == "SUBTRACT") || (curType == "MUL" && opt.type == "MULTIPLY") || (curType == "DIV" && opt.type == "DIVIDE")) {
                a->setChecked(true);
            }
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }

        QMenu* dtMenu = contextMenu.addMenu("Data Type");
        DataType curDt = arithmeticDataType();
        QAction* floatAct = dtMenu->addAction("Float");
        floatAct->setCheckable(true);
        if (curDt == DataType::Float) floatAct->setChecked(true);
        connect(floatAct, &QAction::triggered, this, [this]() {
            setArithmeticDataType(DataType::Float);
        });

        QAction* intAct = dtMenu->addAction("Integer");
        intAct->setCheckable(true);
        if (curDt == DataType::Integer) intAct->setChecked(true);
        connect(intAct, &QAction::triggered, this, [this]() {
            setArithmeticDataType(DataType::Integer);
        });

        contextMenu.addSeparator();
    } else if (!inOverlay && !multipleSelected && isComparator()) {
        QMenu* opMenu = contextMenu.addMenu("Comparison");
        QString curType = m_nodeType.toUpper();
        struct CmpOption { QString type; QString label; };
        QList<CmpOption> options = {
            {"CMP_GT", "> (Greater Than)"},
            {"CMP_LT", "< (Less Than)"},
            {"CMP_GE", ">= (Greater Equal)"},
            {"CMP_LE", "<= (Less Equal)"},
            {"CMP_EQ", "== (Equal)"},
            {"CMP_NE", "!= (Not Equal)"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type) a->setChecked(true);
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }
        contextMenu.addSeparator();
    }

    // Add menu actions
    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    if (inOverlay) cutAction->setEnabled(false);
    contextMenu.addSeparator();
    
    // Create Module action - available for both single and multiple selections
    QAction* createModuleAction = contextMenu.addAction("Create Module");
    if (inOverlay) createModuleAction->setEnabled(false);
    connect(createModuleAction, &QAction::triggered, this, [this]() {
        // Emit signal to create module from selection
        emit createModuleRequested();
    });

    QAction* createRegionAction = contextMenu.addAction("Create Region...");
    if (inOverlay) createRegionAction->setEnabled(false);
    connect(createRegionAction, &QAction::triggered, this, [this]() {
        emit createRegionRequested();
    });
    contextMenu.addSeparator();

    // SER & Event Recorder quick-toggles
    bool isBoolReg = (m_nodeType.compare("BoolRegister", Qt::CaseInsensitive) == 0);
    bool isPort = (m_nodeType.compare("PortInput", Qt::CaseInsensitive) == 0) ||
                  (m_nodeType.compare("PortOutput", Qt::CaseInsensitive) == 0);
    bool isPortBool = false;
    if (isPort) {
        if (!m_outputPins.isEmpty() && m_outputPins.first()->dataType() == DataType::Boolean) isPortBool = true;
        if (!m_inputPins.isEmpty() && m_inputPins.first()->dataType() == DataType::Boolean) isPortBool = true;
    }
    bool isDigitalIO = (m_nodeType.compare("DigitalOutput", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("Output", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("DigitalInput", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("Input", Qt::CaseInsensitive) == 0) ||
                       isPortBool;
    bool isRegister = isBoolReg ||
                      (m_nodeType.compare("IntRegister", Qt::CaseInsensitive) == 0) ||
                      (m_nodeType.compare("FloatRegister", Qt::CaseInsensitive) == 0) ||
                      (m_nodeType.compare("ComplexRegister", Qt::CaseInsensitive) == 0);

    if (isBoolReg || isDigitalIO) {
        QAction* serAction = contextMenu.addAction("SER: Monitored Channel");
        serAction->setCheckable(true);
        serAction->setChecked(isSerEnabled());
        connect(serAction, &QAction::toggled, this, [this](bool checked) {
            setSerEnabled(checked);
        });
    }

    if (isRegister) {
        QAction* recAction = contextMenu.addAction("Event Recorder: Monitored Channel");
        recAction->setCheckable(true);
        recAction->setChecked(isEventRecEnabled());
        connect(recAction, &QAction::toggled, this, [this](bool checked) {
            setEventRecEnabled(checked);
        });
    }
    contextMenu.addSeparator();
    
    QAction* deleteAction = contextMenu.addAction("Delete");
    if (inOverlay) deleteAction->setEnabled(false);
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");
    
    // Connect actions
    connect(copyAction, &QAction::triggered, this, [this]() {
        emit copyRequested();
    });
    
    connect(cutAction, &QAction::triggered, this, [this]() {
        emit cutRequested();
    });
    
    connect(deleteAction, &QAction::triggered, this, [this]() {
        emit deleteRequested();
    });
    
    connect(propertiesAction, &QAction::triggered, this, [this]() {
        emit propertiesRequested();
    });
    
    // Documentation & Help Action
    contextMenu.addSeparator();
    QAction* helpAction = contextMenu.addAction(QString("Help on %1... (F1)").arg(m_title));
    helpAction->setIcon(QIcon::fromTheme("help-browser"));
    connect(helpAction, &QAction::triggered, this, [this]() {
        HelpManager::openElementDoc(m_nodeType);
    });

    // Show context menu
    contextMenu.exec(event->screenPos());
    
    event->accept();
}

void NodeBase::onPinClicked(NodePin* pin, QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
        if (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal) {
            // In overlay modes (SER, Event Recorder L1-L3), connection drawing is prohibited
            return;
        }
        if (nodeScene && nodeScene->isDrawingConnection()) {
            ConnectionManager* cm = nodeScene->connectionManager();
            if (cm->connectionStartPin() == pin) {
                cm->cancelConnection();
            } else if (cm->connectionStartPin()->canConnectTo(pin)) {
                cm->finishConnection(pin->getConnectionPoint());
            } else {
                cm->cancelConnection();
                cm->startConnection(this, pin);
            }
            return;
        }

        m_drawingConnection = true;
        m_connectionStartPin = pin;
        LOG_DEBUG_F(LogCategory::Events, "Connection started from pin: %s", 
                    pin->name().toLocal8Bit().constData());
        if (nodeScene) {
            nodeScene->connectionManager()->startConnection(this, pin);
        } else {
            emit connectionStarted(this, pin);
        }
    }
}

void NodeBase::onPinDataTypeChanged(DataType newDataType)
{
    // Update connections when pin data type changes
    NodePin* pin = qobject_cast<NodePin*>(sender());
    if (pin) {
        LOG_DEBUG_F(LogCategory::Connections, "Pin data type changed to: %d checking connections...", 
                    static_cast<int>(newDataType));
        
        // Get a copy of connections to avoid modifying the list while iterating
        QList<NodeConnection*> connections = pin->connections();
        LOG_DEBUG_F(LogCategory::Connections, "Found %d connections to check", connections.size());
        
        for (NodeConnection* connection : connections) {
            NodePin* otherPin = nullptr;
            if (connection->startPin() == pin) {
                otherPin = connection->endPin();
            } else if (connection->endPin() == pin) {
                otherPin = connection->startPin();
            }
            
            if (otherPin) {
                LOG_DEBUG(LogCategory::Connections, "Checking connection compatibility...");
                // Check if the connection is still compatible
                if (!pin->canConnectTo(otherPin)) {
                    LOG_WARNING(LogCategory::Connections, "Connection is no longer compatible, breaking it");
                    // Remove the connection from both pins
                    pin->removeConnection(connection);
                    otherPin->removeConnection(connection);
                    
                    // Remove from scene and delete
                    if (scene()) {
                        scene()->removeItem(connection);
                    }
                    delete connection;
                } else {
                    LOG_DEBUG(LogCategory::Connections, "Connection is still compatible, updating path");
                    connection->updatePath();
                }
            }
        }
    }
}

QColor NodeBase::getDefaultBackgroundColor() const
{
    return ThemeManager::instance()->currentTheme().surfaceBg;
}

QColor NodeBase::getDefaultBorderColor() const
{
    return ThemeManager::instance()->currentTheme().borderColor;
}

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

void NodeBase::serializeToJson(QJsonObject& el, const BoardProfile& board,
                               QMap<NodeBase*, QString>& nodeAddresses,
                               int& autoDinIdx, int& autoDoutIdx) const
{
    QString type = m_nodeType.toUpper();
    QString name = !nodeId().isEmpty() ? nodeId() : title();

    if (board.hasCustomNode(m_nodeType)) {
        const auto* customDef = board.findCustomNode(m_nodeType);
        if (customDef) {
            el["type"] = "LE_CUSTOM";
            el["custom_type"] = customDef->typeId;
            el["function_id"] = static_cast<int>(customDef->functionId);
            return;
        }
    }

    if (type == "DIGITALINPUT" || type == "INPUT") {
        el["type"] = "DIGITALINPUT";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) {
            explicitAddr = board.resolvePinAlias(name);
        }
        if (explicitAddr.isEmpty()) {
            QString al = getProperty("alias").toString().trimmed();
            if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
        }
        if (explicitAddr.isEmpty()) {
            explicitAddr = QString("%I%1").arg(autoDinIdx++);
        }
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        if (getProperty("inverted").isValid()) {
            el["inverted"] = getProperty("inverted").toBool();
        }
    } else if (type == "DIGITALOUTPUT" || type == "OUTPUT") {
        el["type"] = "DIGITALOUTPUT";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) {
            explicitAddr = board.resolvePinAlias(name);
        }
        if (explicitAddr.isEmpty()) {
            QString al = getProperty("alias").toString().trimmed();
            if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
        }
        if (explicitAddr.isEmpty()) {
            explicitAddr = QString("%Q%1").arg(autoDoutIdx++);
        }
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        if (getProperty("safeState").isValid()) {
            el["safe_state"] = getProperty("safeState").toInt();
        }
    } else if (type == "BOOLREGISTER") {
        el["type"] = "BOOLREGISTER";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (!explicitAddr.isEmpty()) {
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
    } else if (type == "INTREGISTER") {
        el["type"] = "INTREGISTER";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (!explicitAddr.isEmpty()) {
            bool isNum = false;
            int idx = explicitAddr.toInt(&isNum);
            if (isNum) explicitAddr = QString("%%N%1").arg(idx);
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
        if (getProperty("initialValue").isValid()) {
            el["value"] = getProperty("initialValue").toInt();
        }
    } else if (type == "FLOATREGISTER") {
        el["type"] = "FLOATREGISTER";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (!explicitAddr.isEmpty()) {
            bool isNum = false;
            int idx = explicitAddr.toInt(&isNum);
            if (isNum) explicitAddr = QString("%%R%1").arg(idx);
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
        if (getProperty("initialValue").isValid()) {
            el["value"] = getProperty("initialValue").toDouble();
        }
        if (getProperty("units").isValid()) {
            el["units"] = getProperty("units").toString();
        }
    } else if (type == "COMPLEXREGISTER") {
        el["type"] = "COMPLEXREGISTER";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (!explicitAddr.isEmpty()) {
            el["address"] = explicitAddr;
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
    } else if (type == "ANALOGINPUT" || type == "ANALOG_INPUT") {
        el["type"] = "ANALOGINPUT";
        int ch = getProperty("channel").toInt();
        el["channel"] = ch;
        QString addr = getProperty("address").toString().trimmed();
        if (addr.isEmpty()) {
            addr = QString("AIN%1").arg(ch);
        }
        nodeAddresses[const_cast<NodeBase*>(this)] = addr;
        QString mode = getProperty("mode").toString().toLower();
        el["mode"] = mode.isEmpty() ? "raw" : mode;
        if (mode == "float" || mode == "scaled") {
            el["raw_min"] = getProperty("raw_min").toDouble();
            double rawMax = getProperty("raw_max").toDouble();
            if (rawMax == 0.0 && el["raw_min"].toDouble() == 0.0) rawMax = 4095.0;
            el["raw_max"] = rawMax;
            el["scale_min"] = getProperty("scale_min").toDouble();
            el["scale_max"] = getProperty("scale_max").toDouble();
            QString units = getProperty("units").toString().trimmed();
            el["units"] = units.isEmpty() ? "%" : units;
            el["clamp"] = getProperty("clamp").isValid() ? getProperty("clamp").toBool() : true;
        }
    } else if (type == "ANALOGOUTPUT" || type == "ANALOG_OUTPUT" || type == "AOUT") {
        el["type"] = "ANALOGOUTPUT";
        int ch = getProperty("channel").toInt();
        el["channel"] = ch;
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) {
            explicitAddr = board.resolvePinAlias(name);
        }
        if (explicitAddr.isEmpty()) {
            QString al = getProperty("alias").toString().trimmed();
            if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
        }
        if (explicitAddr.isEmpty()) {
            explicitAddr = QString("AOUT%1").arg(ch);
        }
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        if (getProperty("safe_value").isValid()) {
            el["safe_value"] = getProperty("safe_value").toDouble();
        }
    } else if (type == "CONSTANT") {
        el["type"] = "CONSTANT";
        DataType dt = DataType::Boolean;
        if (getProperty("dataType").isValid()) {
            QVariant dtProp = getProperty("dataType");
            if (dtProp.typeId() == QMetaType::QString) {
                QString s = dtProp.toString().trimmed().toLower();
                if (s == "float") dt = DataType::Float;
                else if (s == "integer" || s == "int") dt = DataType::Integer;
                else dt = DataType::Boolean;
            } else {
                dt = static_cast<DataType>(dtProp.toInt());
            }
        } else if (!m_outputPins.isEmpty()) {
            dt = m_outputPins.first()->dataType();
        }

        QVariant val = getProperty("value");
        if (dt == DataType::Float) {
            el["dataType"] = "Float";
            bool ok = false;
            double d = val.toDouble(&ok);
            if (ok) {
                el["value"] = d;
            } else {
                QString s = val.toString().trimmed();
                if (!s.isEmpty()) {
                    d = s.toDouble(&ok);
                    if (ok) el["value"] = d;
                    else el["value"] = s;
                } else {
                    el["value"] = val.toBool() ? 1.0 : 0.0;
                }
            }
        } else if (dt == DataType::Integer) {
            el["dataType"] = "Integer";
            bool ok = false;
            int i = val.toInt(&ok);
            if (ok) {
                el["value"] = i;
            } else {
                QString s = val.toString().trimmed();
                if (!s.isEmpty()) {
                    i = s.toInt(&ok);
                    if (ok) el["value"] = i;
                    else el["value"] = s;
                } else {
                    el["value"] = val.toBool() ? 1 : 0;
                }
            }
        } else {
            el["dataType"] = "Boolean";
            bool b = false;
            if (val.typeId() == QMetaType::Bool) {
                b = val.toBool();
            } else if (val.typeId() == QMetaType::Int || val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Float) {
                b = (val.toDouble() != 0.0);
            } else {
                QString s = val.toString().trimmed().toLower();
                b = (s == "true" || s == "1" || s == "1.0" || s == "high");
            }
            el["value"] = b;
        }
    } else if (type == "LATCH" || type == "LE_LATCH") {
        el["type"] = "LATCH";
        el["dominant"] = getProperty("dominant").toString();
    } else if (type == "TON" || type == "LE_TON") {
        el["type"] = "TON";
        QVariant p = getProperty("preset_ms");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetMs");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetTime");
        el["preset"] = p.isValid() ? p.toInt() : 1000;
    } else if (type == "TOF" || type == "LE_TOF") {
        el["type"] = "TOF";
        QVariant p = getProperty("preset_ms");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetMs");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetTime");
        el["preset"] = p.isValid() ? p.toInt() : 1000;
    } else if (type == "TP" || type == "LE_TP") {
        el["type"] = "TP";
        QVariant p = getProperty("preset_ms");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetMs");
        if (!p.isValid() || p.toInt() == 0) p = getProperty("presetTime");
        el["preset"] = p.isValid() ? p.toInt() : 1000;
    } else if (type == "CTU" || type == "LE_CTU") {
        el["type"] = "CTU";
        QVariant p = getProperty("preset");
        if (!p.isValid()) p = getProperty("presetValue");
        el["preset"] = p.isValid() ? p.toInt() : 10;
    } else if (type == "CTD" || type == "LE_CTD") {
        el["type"] = "CTD";
        QVariant p = getProperty("preset");
        if (!p.isValid()) p = getProperty("presetValue");
        el["preset"] = p.isValid() ? p.toInt() : 10;
    } else if (type == "CTUD" || type == "LE_CTUD") {
        el["type"] = "CTUD";
        QVariant p = getProperty("preset");
        if (!p.isValid()) p = getProperty("presetValue");
        el["preset"] = p.isValid() ? p.toInt() : 10;
    } else if (type.contains("TAG")) {
        el["type"] = type;
        el["direction"] = getProperty("direction").toString().toLower();
        QString tagNm = getProperty("tag_name").toString().trimmed();
        el["tag_name"] = tagNm.isEmpty() ? name : tagNm;
        el["data_type"] = getProperty("data_type").toInt();
    } else if (type == "LPF" || type == "LE_LPF") {
        el["type"] = "LPF";
        QVariant v = getProperty("alpha");
        el["alpha"] = v.isValid() ? v.toDouble() : 0.2;
    } else if (type == "BIQUAD" || type == "LE_BIQUAD") {
        el["type"] = "BIQUAD";
        QVariant vb0 = getProperty("b0");
        QVariant vb1 = getProperty("b1");
        QVariant vb2 = getProperty("b2");
        QVariant va1 = getProperty("a1");
        QVariant va2 = getProperty("a2");
        QVariant vft = getProperty("filter_type");
        el["b0"] = vb0.isValid() ? vb0.toDouble() : 0.25;
        el["b1"] = vb1.isValid() ? vb1.toDouble() : 0.5;
        el["b2"] = vb2.isValid() ? vb2.toDouble() : 0.25;
        el["a1"] = va1.isValid() ? va1.toDouble() : 0.0;
        el["a2"] = va2.isValid() ? va2.toDouble() : 0.0;
        el["filter_type"] = vft.isValid() ? vft.toString() : QString("Lowpass");
    } else if (type == "FIR_FILTER" || type == "LE_FIR_FILTER") {
        el["type"] = "FIR_FILTER";
        QVariant vtaps = getProperty("taps");
        QVariant vcoeffs = getProperty("coefficients");
        QVariant vft = getProperty("filter_type");
        QVariant vcut = getProperty("cutoff_hz");
        QVariant vcut2 = getProperty("cutoff2_hz");
        QVariant vwin = getProperty("window_type");
        el["taps"] = vtaps.isValid() ? vtaps.toInt() : 16;
        el["coefficients"] = vcoeffs.isValid() ? vcoeffs.toString() : QString();
        el["filter_type"] = vft.isValid() ? vft.toString() : QString("Lowpass");
        el["cutoff_hz"] = vcut.isValid() ? vcut.toDouble() : 100.0;
        el["cutoff2_hz"] = vcut2.isValid() ? vcut2.toDouble() : 200.0;
        el["window_type"] = vwin.isValid() ? vwin.toString() : QString("Hamming");
    } else if (type == "MOVING_AVG" || type == "LE_MOVING_AVG") {
        el["type"] = "MOVING_AVG";
        QVariant v = getProperty("window_size");
        el["window_size"] = v.isValid() ? v.toInt() : 8;
    } else if (type == "RATE_LIMITER" || type == "LE_RATE_LIMITER") {
        el["type"] = "RATE_LIMITER";
        QVariant vr = getProperty("rising_rate");
        QVariant vf = getProperty("falling_rate");
        el["rising_rate"] = vr.isValid() ? vr.toDouble() : 10.0;
        el["falling_rate"] = vf.isValid() ? vf.toDouble() : 10.0;
    } else if (type == "DEADBAND" || type == "LE_DEADBAND") {
        el["type"] = "DEADBAND";
        QVariant vt = getProperty("threshold");
        QVariant vc = getProperty("center");
        el["threshold"] = vt.isValid() ? vt.toDouble() : 1.0;
        el["center"] = vc.isValid() ? vc.toDouble() : 0.0;
    } else if (type == "WASHOUT" || type == "LE_WASHOUT") {
        el["type"] = "WASHOUT";
        QVariant v = getProperty("alpha");
        el["alpha"] = v.isValid() ? v.toDouble() : 0.95;
    } else if (type == "PEAK_DETECTOR" || type == "LE_PEAK_DETECTOR") {
        el["type"] = "PEAK_DETECTOR";
        QVariant v = getProperty("decay_rate");
        el["decay_rate"] = v.isValid() ? v.toDouble() : 0.995;
    } else if (type == "RMS" || type == "LE_RMS") {
        el["type"] = "RMS";
        QVariant v = getProperty("window_size");
        el["window_size"] = v.isValid() ? v.toInt() : 16;
    } else if (type == "MEDIAN_FILTER" || type == "MEDIAN" || type == "LE_MEDIAN") {
        el["type"] = "MEDIAN_FILTER";
        QVariant v = getProperty("window_size");
        el["window_size"] = v.isValid() ? v.toInt() : 5;
    } else if (type == "DERIVATIVE" || type == "LE_DERIVATIVE") {
        el["type"] = "DERIVATIVE";
        QVariant va = getProperty("alpha");
        QVariant vg = getProperty("gain");
        el["alpha"] = va.isValid() ? va.toDouble() : 0.8;
        el["gain"] = vg.isValid() ? vg.toDouble() : 1.0;
    } else if (type == "ZERO_CROSSING" || type == "LE_ZERO_CROSSING") {
        el["type"] = "ZERO_CROSSING";
        QVariant vh = getProperty("hysteresis");
        el["hysteresis"] = vh.isValid() ? vh.toDouble() : 0.05;
    } else if (type == "LUT_1D" || type == "LE_LUT_1D" || type == "LUT") {
        el["type"] = "LUT_1D";
        QVariant vp = getProperty("points");
        if (vp.isValid()) {
            QJsonArray ptsArr;
            if (vp.typeId() == QMetaType::QString) {
                QString ptStr = vp.toString();
                QStringList pairs = ptStr.split(',', Qt::SkipEmptyParts);
                for (const QString& pair : pairs) {
                    QStringList xy = pair.split(':', Qt::SkipEmptyParts);
                    if (xy.size() == 2) {
                        QJsonObject pt;
                        pt["x"] = xy[0].trimmed().toDouble();
                        pt["y"] = xy[1].trimmed().toDouble();
                        ptsArr.append(pt);
                    }
                }
                if (!ptsArr.isEmpty()) el["points"] = ptsArr;
                else el["points_str"] = ptStr;
            } else if (vp.canConvert<QVariantList>()) {
                ptsArr = QJsonArray::fromVariantList(vp.toList());
                el["points"] = ptsArr;
            }
            QJsonArray xArr, yArr;
            for (const auto& item : ptsArr) {
                if (item.isObject()) {
                    xArr.append(item.toObject()["x"].toDouble());
                    yArr.append(item.toObject()["y"].toDouble());
                } else if (item.isArray()) {
                    QJsonArray a = item.toArray();
                    if (a.size() >= 2) {
                        xArr.append(a[0].toDouble());
                        yArr.append(a[1].toDouble());
                    }
                }
            }
            if (!xArr.isEmpty()) {
                el["num_points"] = xArr.size();
                el["x"] = xArr;
                el["y"] = yArr;
            }
        }
    } else if (type == "TOTALIZER" || type == "LE_TOTALIZER") {
        el["type"] = "TOTALIZER";
        QVariant vtb = getProperty("time_base_sec");
        if (!vtb.isValid()) vtb = getProperty("time_base");
        QVariant vsc = getProperty("scale_factor");
        if (!vsc.isValid()) vsc = getProperty("scale");
        QVariant vlim = getProperty("max_limit");
        double tb = vtb.isValid() ? vtb.toDouble() : 60.0;
        double sc = vsc.isValid() ? vsc.toDouble() : 1.0;
        double lim = vlim.isValid() ? vlim.toDouble() : 0.0;
        el["time_base_sec"] = tb;
        el["scale_factor"] = sc;
        el["time_base"] = tb;
        el["scale"] = sc;
        el["max_limit"] = lim;
    } else if (type == "MIN_MAX_HOLD" || type == "LE_MIN_MAX_HOLD") {
        el["type"] = "MIN_MAX_HOLD";
        QVariant vm = getProperty("mode");
        el["mode"] = vm.isValid() ? vm.toInt() : 0;
    } else if (type == "PHASOR_1P" || type == "LE_PHASOR_1P") {
        el["type"] = "PHASOR_1P";
        QVariant v = getProperty("samples_per_cycle");
        el["samples_per_cycle"] = v.isValid() ? v.toInt() : 16;
        if (getProperty("self_sync").isValid()) {
            el["self_sync"] = getProperty("self_sync").toBool();
        }
    } else if (type == "PHASOR_3P" || type == "LE_PHASOR_3P") {
        el["type"] = "PHASOR_3P";
        QVariant v = getProperty("samples_per_cycle");
        el["samples_per_cycle"] = v.isValid() ? v.toInt() : 16;
        if (getProperty("self_sync").isValid()) {
            el["self_sync"] = getProperty("self_sync").toBool();
        }
    } else if (type == "FREQ_EST" || type == "LE_FREQ_EST" || type == "FREQ_TRACKER" || type == "ANSI_81") {
        el["type"] = "FREQ_EST";
        if (getProperty("nominal_freq_hz").isValid()) el["nominal_freq_hz"] = getProperty("nominal_freq_hz").toDouble();
        if (getProperty("hysteresis").isValid()) el["hysteresis"] = getProperty("hysteresis").toDouble();
        if (getProperty("min_freq_hz").isValid()) el["min_freq_hz"] = getProperty("min_freq_hz").toDouble();
        if (getProperty("max_freq_hz").isValid()) el["max_freq_hz"] = getProperty("max_freq_hz").toDouble();
        if (getProperty("filter_alpha").isValid()) el["filter_alpha"] = getProperty("filter_alpha").toDouble();
    } else if (type == "DIFF_87" || type == "DIFF" || type == "LE_DIFF_87") {
        el["type"] = "DIFF_87";
        QVariant n = getProperty("input_count");
        el["input_count"] = n.isValid() ? n.toInt() : 2;
        QVariant vo = getProperty("o87p");
        if (!vo.isValid()) vo = getProperty("pickup");
        el["o87p"] = vo.isValid() ? vo.toDouble() : 0.30;
        QVariant vs1 = getProperty("slp1");
        if (!vs1.isValid()) vs1 = getProperty("slope1");
        el["slp1"] = vs1.isValid() ? vs1.toDouble() : 0.25;
        QVariant vir = getProperty("irs1");
        el["irs1"] = vir.isValid() ? vir.toDouble() : 1.50;
        QVariant vs2 = getProperty("slp2");
        if (!vs2.isValid()) vs2 = getProperty("slope2");
        el["slp2"] = vs2.isValid() ? vs2.toDouble() : 0.60;
    } else if (type == "DIST_21" || type == "LE_DIST_21") {
        el["type"] = "DIST_21";
        QVariant vr = getProperty("reach");
        el["reach"] = vr.isValid() ? vr.toDouble() : 10.0;
        QVariant va = getProperty("line_angle");
        if (!va.isValid()) va = getProperty("angle");
        el["line_angle"] = va.isValid() ? va.toDouble() : 75.0;
        QVariant vo = getProperty("offset");
        el["offset"] = vo.isValid() ? vo.toDouble() : 0.0;
        QVariant voa = getProperty("offset_angle");
        el["offset_angle"] = voa.isValid() ? voa.toDouble() : 75.0;
        QVariant vp = getProperty("prefault_v_threshold");
        el["prefault_v_threshold"] = vp.isValid() ? vp.toDouble() : 0.5;
        QVariant vd = getProperty("prefault_duration_ms");
        if (!vd.isValid()) vd = getProperty("delay_ms");
        el["prefault_duration_ms"] = vd.isValid() ? vd.toInt() : 80;
    } else if (type == "PHASE_COMP" || type == "TRANSFORM_33" || type == "TCOMP") {
        el["type"] = "PHASE_COMP";
        QVariant vc = getProperty("compensation");
        el["compensation"] = vc.isValid() ? vc.toInt() : 6;
    } else if (type == "PID" || type == "LE_PID") {
        el["type"] = "PID";
        QVariant vkp = getProperty("kp");
        QVariant vki = getProperty("ki");
        QVariant vkd = getProperty("kd");
        QVariant vmin = getProperty("out_min");
        if (!vmin.isValid()) vmin = getProperty("min_output");
        QVariant vmax = getProperty("out_max");
        if (!vmax.isValid()) vmax = getProperty("max_output");
        el["kp"] = vkp.isValid() ? vkp.toDouble() : 1.0;
        el["ki"] = vki.isValid() ? vki.toDouble() : 0.0;
        el["kd"] = vkd.isValid() ? vkd.toDouble() : 0.0;
        el["out_min"] = vmin.isValid() ? vmin.toDouble() : -1e6;
        el["out_max"] = vmax.isValid() ? vmax.toDouble() : 1e6;
    } else if (type == "OVERCURRENT" || type == "OVERCURRENT_51" || type == "LE_OVERCURRENT" || type == "LE_OVERCURRENT_51") {
        el["type"] = "OVERCURRENT_51";
        QVariant vp = getProperty("pickup");
        QVariant vtd = getProperty("time_dial");
        QVariant vct = getProperty("curve_type");
        el["pickup"] = vp.isValid() ? vp.toDouble() : 1.0;
        el["time_dial"] = vtd.isValid() ? vtd.toDouble() : 1.0;
        el["curve_type"] = vct.isValid() ? vct.toInt() : 0;
        if (getProperty("param_a").isValid()) el["curve_a"] = getProperty("param_a").toDouble();
        if (getProperty("param_b").isValid()) el["curve_b"] = getProperty("param_b").toDouble();
        if (getProperty("param_p").isValid()) el["curve_p"] = getProperty("param_p").toDouble();
        if (getProperty("reset_time_s").isValid()) el["reset_time_s"] = getProperty("reset_time_s").toDouble();
    } else if (type == "CLAMP" || type == "LE_CLAMP") {
        el["type"] = "CLAMP";
        if (getProperty("min_val").isValid()) el["min"] = getProperty("min_val").toDouble();
        if (getProperty("max_val").isValid()) el["max"] = getProperty("max_val").toDouble();
    } else if (type == "SCALE" || type == "LE_SCALE") {
        el["type"] = "SCALE";
        if (getProperty("in_min").isValid()) el["in_min"] = getProperty("in_min").toDouble();
        if (getProperty("in_max").isValid()) el["in_max"] = getProperty("in_max").toDouble();
        if (getProperty("out_min").isValid()) el["out_min"] = getProperty("out_min").toDouble();
        if (getProperty("out_max").isValid()) el["out_max"] = getProperty("out_max").toDouble();
    } else if (type == "SIN" || type == "COS" || type == "TAN" ||
               type == "ASIN" || type == "ACOS" || type == "ATAN" || type == "ATAN2" ||
               type == "SQRT" || type == "POW" || type == "EXP" ||
               type == "LOG" || type == "LOG10" || type == "FMA" || type == "FMS") {
        el["type"] = type;
    } else {
        el["type"] = type;
    }
}

