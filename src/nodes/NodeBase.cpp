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
