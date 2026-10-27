#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>
#include <cmath>

static QString cleanAddressDisplay(const QString& defaultPrefix, const QString& addr, const QString& alias)
{
    QString cleanAddr = addr.trimmed();
    while (cleanAddr.startsWith('%')) {
        cleanAddr = cleanAddr.mid(1).trimmed();
    }
    if (cleanAddr.startsWith("I", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Input %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("Q", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Output %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("M", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Bool Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("R", Qt::CaseInsensitive) && cleanAddr.length() > 1 && cleanAddr[1].isDigit()) {
        cleanAddr = QString("Float Reg %1").arg(cleanAddr.mid(1));
    } else if (cleanAddr.startsWith("DIN", Qt::CaseInsensitive)) {
        cleanAddr = QString("Input %1").arg(cleanAddr.mid(3).trimmed());
    } else if (cleanAddr.startsWith("DOUT", Qt::CaseInsensitive)) {
        cleanAddr = QString("Output %1").arg(cleanAddr.mid(4).trimmed());
    } else if (cleanAddr.startsWith("AIN", Qt::CaseInsensitive)) {
        cleanAddr = QString("Analog In %1").arg(cleanAddr.mid(3).trimmed());
    } else if (!cleanAddr.contains(' ') && (cleanAddr.toInt() != 0 || cleanAddr == "0")) {
        cleanAddr = QString("%1 %2").arg(defaultPrefix, cleanAddr);
    }
    cleanAddr.remove('%');
    if (!alias.trimmed().isEmpty()) {
        return QString("%1 [%2]").arg(cleanAddr, alias.trimmed());
    }
    return cleanAddr;
}

DigitalInputNode::DigitalInputNode(QGraphicsItem* parent)
    : NodeBase("DigitalInput", parent)
{
    addOutputPin("Out", DataType::Boolean);
    setTitle("Input 0");
    setProperty("address", "%I0");
    setProperty("alias", "");
    setBackgroundColor(QColor(46, 125, 50)); // Forest Green
}

void DigitalInputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    if (!alias().trimmed().isEmpty()) {
        setTitle(alias().trimmed());
    } else {
        setTitle(cleanAddressDisplay("Input", addr, ""));
    }
}

QString DigitalInputNode::address() const
{
    return getProperty("address").toString();
}

void DigitalInputNode::setAlias(const QString& alias)
{
    setProperty("alias", alias);
    if (!alias.trimmed().isEmpty()) {
        setTitle(alias.trimmed());
    } else {
        setTitle(cleanAddressDisplay("Input", address(), ""));
    }
}

QString DigitalInputNode::alias() const
{
    return getProperty("alias").toString();
}

bool DigitalInputNode::isInverted() const
{
    return getProperty("inverted").toBool();
}

void DigitalInputNode::setInverted(bool inv)
{
    setProperty("inverted", inv);
}

DigitalOutputNode::DigitalOutputNode(QGraphicsItem* parent)
    : NodeBase("DigitalOutput", parent)
{
    addInputPin("In", DataType::Boolean);
    setTitle("Output 0");
    setProperty("address", "%Q0");
    setProperty("alias", "");
    setProperty("safe_state", 0);
    setBackgroundColor(QColor(21, 101, 192)); // Cobalt Blue
}

void DigitalOutputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    if (!alias().trimmed().isEmpty()) {
        setTitle(alias().trimmed());
    } else {
        setTitle(cleanAddressDisplay("Output", addr, ""));
    }
}

QString DigitalOutputNode::address() const
{
    return getProperty("address").toString();
}

void DigitalOutputNode::setAlias(const QString& alias)
{
    setProperty("alias", alias);
    if (!alias.trimmed().isEmpty()) {
        setTitle(alias.trimmed());
    } else {
        setTitle(cleanAddressDisplay("Output", address(), ""));
    }
}

QString DigitalOutputNode::alias() const
{
    return getProperty("alias").toString();
}

int DigitalOutputNode::safeState() const
{
    return getProperty("safe_state").toInt();
}

void DigitalOutputNode::setSafeState(int state)
{
    setProperty("safe_state", state);
}

AnalogInputNode::AnalogInputNode(QGraphicsItem* parent)
    : NodeBase("AnalogInput", parent)
{
    addOutputPin("Val", DataType::Integer);
    setProperty("channel", 0);
    setProperty("address", "AIN0");
    setProperty("mode", "raw");
    setProperty("raw_min", 0.0);
    setProperty("raw_max", 4095.0);
    setProperty("scale_min", 0.0);
    setProperty("scale_max", 100.0);
    setProperty("units", "%");
    setProperty("clamp", true);
    setProperty("alias", "");
    setBackgroundColor(QColor(0, 137, 123)); // Teal
    updateAppearance();
}

int AnalogInputNode::channel() const
{
    return getProperty("channel").toInt();
}

void AnalogInputNode::setChannel(int ch)
{
    setProperty("channel", ch);
    setProperty("address", QString("AIN%1").arg(ch));
    updateAppearance();
}

QString AnalogInputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("AIN%1").arg(channel());
    }
    return a;
}

void AnalogInputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    QString clean = addr.trimmed();
    while (clean.startsWith('%')) clean = clean.mid(1).trimmed();
    if (clean.startsWith("AIN", Qt::CaseInsensitive)) {
        bool ok = false;
        int ch = clean.mid(3).toInt(&ok);
        if (ok) {
            setProperty("channel", ch);
        }
    }
    updateAppearance();
}

QString AnalogInputNode::mode() const
{
    return getProperty("mode").toString();
}

void AnalogInputNode::setMode(const QString& m)
{
    setProperty("mode", m);
    updateAppearance();
}

double AnalogInputNode::rawMin() const
{
    return getProperty("raw_min").toDouble();
}

void AnalogInputNode::setRawMin(double val)
{
    setProperty("raw_min", val);
    updateAppearance();
}

double AnalogInputNode::rawMax() const
{
    return getProperty("raw_max").toDouble();
}

void AnalogInputNode::setRawMax(double val)
{
    setProperty("raw_max", val);
    updateAppearance();
}

double AnalogInputNode::scaleMin() const
{
    return getProperty("scale_min").toDouble();
}

void AnalogInputNode::setScaleMin(double val)
{
    setProperty("scale_min", val);
    updateAppearance();
}

double AnalogInputNode::scaleMax() const
{
    return getProperty("scale_max").toDouble();
}

void AnalogInputNode::setScaleMax(double val)
{
    setProperty("scale_max", val);
    updateAppearance();
}

QString AnalogInputNode::units() const
{
    return getProperty("units").toString();
}

void AnalogInputNode::setUnits(const QString& u)
{
    setProperty("units", u);
    updateAppearance();
}

bool AnalogInputNode::clamp() const
{
    return getProperty("clamp").toBool();
}

void AnalogInputNode::setClamp(bool c)
{
    setProperty("clamp", c);
    updateAppearance();
}

QString AnalogInputNode::alias() const
{
    return getProperty("alias").toString();
}

void AnalogInputNode::setAlias(const QString& al)
{
    setProperty("alias", al);
    updateAppearance();
}

void AnalogInputNode::updateAppearance()
{
    int ch = channel();
    QString m = mode();
    QString al = alias();

    if (!outputPins().isEmpty()) {
        outputPins().first()->setDataType(m == "float" ? DataType::Float : DataType::Integer);
    }

    if (!al.trimmed().isEmpty()) {
        setTitle(al.trimmed());
    } else {
        setTitle(QString("Analog In %1").arg(ch));
    }

    QString toolTipText = QString("Analog In %1").arg(ch);
    if (m == "float") {
        toolTipText += QString(" [Scaled %1..%2 %3]").arg(scaleMin(), 0, 'f', 1).arg(scaleMax(), 0, 'f', 1).arg(units());
    } else {
        toolTipText += " [Raw ADC counts]";
    }
    if (!al.trimmed().isEmpty()) {
        toolTipText += QString(" (%1)").arg(al.trimmed());
    }
    setToolTip(toolTipText);
}

void AnalogInputNode::syncConfiguration()
{
    updateAppearance();
}

AnalogOutputNode::AnalogOutputNode(QGraphicsItem* parent)
    : NodeBase("AnalogOutput", parent)
{
    addInputPin("Val", DataType::Float);
    setProperty("channel", 0);
    setProperty("address", "AOUT0");
    setProperty("alias", "");
    setProperty("safe_value", 0.0);
    setBackgroundColor(QColor(0, 105, 92)); // Dark Teal / Cyan
    updateAppearance();
}

int AnalogOutputNode::channel() const
{
    return getProperty("channel").toInt();
}

void AnalogOutputNode::setChannel(int ch)
{
    setProperty("channel", ch);
    setProperty("address", QString("AOUT%1").arg(ch));
    updateAppearance();
}

QString AnalogOutputNode::address() const
{
    QString a = getProperty("address").toString().trimmed();
    if (a.isEmpty()) {
        return QString("AOUT%1").arg(channel());
    }
    return a;
}

void AnalogOutputNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
    QString clean = addr.trimmed();
    while (clean.startsWith('%')) clean = clean.mid(1).trimmed();
    if (clean.startsWith("AOUT", Qt::CaseInsensitive)) {
        bool ok = false;
        int ch = clean.mid(4).toInt(&ok);
        if (ok) {
            setProperty("channel", ch);
        }
    }
    updateAppearance();
}

QString AnalogOutputNode::alias() const
{
    return getProperty("alias").toString();
}

void AnalogOutputNode::setAlias(const QString& al)
{
    setProperty("alias", al);
    updateAppearance();
}

double AnalogOutputNode::safeValue() const
{
    return getProperty("safe_value").toDouble();
}

void AnalogOutputNode::setSafeValue(double val)
{
    setProperty("safe_value", val);
}

void AnalogOutputNode::updateAppearance()
{
    int ch = channel();
    QString al = alias();

    if (!al.trimmed().isEmpty()) {
        setTitle(al.trimmed());
    } else {
        setTitle(QString("Analog Out %1").arg(ch));
    }

    QString toolTipText = QString("Analog Out %1 (DAC / Scaled Float)").arg(ch);
    if (!al.trimmed().isEmpty()) {
        toolTipText += QString(" (%1)").arg(al.trimmed());
    }
    setToolTip(toolTipText);
}

void AnalogOutputNode::syncConfiguration()
{
    updateAppearance();
}

static std::atomic<int> s_nextBoolRegId{1};
static std::atomic<int> s_nextIntRegId{1};
static std::atomic<int> s_nextFloatRegId{1};
static std::atomic<int> s_nextComplexRegId{1};

BoolRegisterNode::BoolRegisterNode(QGraphicsItem* parent)
    : NodeBase("BoolRegister", parent)
{
    addInputPin("In", DataType::Boolean);
    addOutputPin("Out", DataType::Boolean);
    int regIdx = s_nextBoolRegId.fetch_add(1);
    QString defaultAlias = QString("B_REG%1").arg(regIdx);
    setProperty("address", "%M0");
    setProperty("alias", defaultAlias);
    setProperty("register_mode", "Normal");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(230, 81, 0)); // Amber
}

void BoolRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString BoolRegisterNode::address() const
{
    return getProperty("address").toString();
}

void BoolRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("B_REG%1").arg(nodeId()) : trimmed);
}

QString BoolRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

QString BoolRegisterNode::registerMode() const
{
    return getProperty("register_mode").toString();
}

void BoolRegisterNode::setRegisterMode(const QString& mode)
{
    setProperty("register_mode", mode);
}

IntRegisterNode::IntRegisterNode(QGraphicsItem* parent)
    : NodeBase("IntRegister", parent)
{
    addInputPin("In", DataType::Integer);
    addOutputPin("Out", DataType::Integer);
    int regIdx = s_nextIntRegId.fetch_add(1);
    QString defaultAlias = QString("I_REG%1").arg(regIdx);
    setProperty("address", QString::number(regIdx - 1));
    setProperty("alias", defaultAlias);
    setProperty("initial_value", 0);
    setProperty("units", "");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(106, 27, 154)); // Purple
}

void IntRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString IntRegisterNode::address() const
{
    return getProperty("address").toString();
}

void IntRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("I_REG%1").arg(nodeId()) : trimmed);
}

QString IntRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

int IntRegisterNode::initialValue() const
{
    return getProperty("initial_value").toInt();
}

void IntRegisterNode::setInitialValue(int val)
{
    setProperty("initial_value", val);
}

QString IntRegisterNode::units() const
{
    return getProperty("units").toString();
}

void IntRegisterNode::setUnits(const QString& u)
{
    setProperty("units", u);
}

FloatRegisterNode::FloatRegisterNode(QGraphicsItem* parent)
    : NodeBase("FloatRegister", parent)
{
    addInputPin("In", DataType::Float);
    addOutputPin("Out", DataType::Float);
    int regIdx = s_nextFloatRegId.fetch_add(1);
    QString defaultAlias = QString("F_REG%1").arg(regIdx);
    setProperty("address", "%R0");
    setProperty("alias", defaultAlias);
    setProperty("initial_value", 0.0);
    setProperty("units", "");
    setTitle(defaultAlias);
    setBackgroundColor(QColor(0, 131, 143)); // Cyan
}

void FloatRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString FloatRegisterNode::address() const
{
    return getProperty("address").toString();
}

void FloatRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("F_REG%1").arg(nodeId()) : trimmed);
}

QString FloatRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

double FloatRegisterNode::initialValue() const
{
    return getProperty("initial_value").toDouble();
}

void FloatRegisterNode::setInitialValue(double val)
{
    setProperty("initial_value", val);
}

QString FloatRegisterNode::units() const
{
    return getProperty("units").toString();
}

void FloatRegisterNode::setUnits(const QString& u)
{
    setProperty("units", u);
}

ComplexRegisterNode::ComplexRegisterNode(QGraphicsItem* parent)
    : NodeBase("ComplexRegister", parent)
{
    addInputPin("In", DataType::Complex);
    addOutputPin("Out", DataType::Complex);
    int regIdx = s_nextComplexRegId.fetch_add(1);
    QString defaultAlias = QString("C_REG%1").arg(regIdx);
    setProperty("address", "%C0");
    setProperty("alias", defaultAlias);
    setTitle(defaultAlias);
    setBackgroundColor(QColor(230, 81, 0)); // Amber / Orange
}

void ComplexRegisterNode::setAddress(const QString& addr)
{
    setProperty("address", addr);
}

QString ComplexRegisterNode::address() const
{
    return getProperty("address").toString();
}

void ComplexRegisterNode::setAlias(const QString& alias)
{
    QString trimmed = alias.trimmed();
    setProperty("alias", trimmed);
    setTitle(trimmed.isEmpty() ? QString("C_REG%1").arg(nodeId()) : trimmed);
}

QString ComplexRegisterNode::alias() const
{
    return getProperty("alias").toString();
}

ConstantNode::ConstantNode(QGraphicsItem* parent)
    : NodeBase("Constant", parent)
{
    addOutputPin("Out", DataType::Boolean);
    setProperty("value", true);
    setProperty("dataType", static_cast<int>(DataType::Boolean));
    setBackgroundColor(QColor(84, 110, 122)); // Slate Grey

    connect(this, &NodeBase::propertyChanged, this, [this](const QString& name, const QVariant&) {
        if (name == "value" || name == "dataType") {
            updateTitle();
        }
    });

    if (VariableManager* vm = VariableManager::instance()) {
        connect(vm, &VariableManager::variableChanged, this, [this](VariableDefinition* varDef) {
            if (hasPropertyVariable("value")) {
                QString bound = getPropertyVariable("value");
                if (varDef && bound.compare(varDef->name(), Qt::CaseInsensitive) == 0) {
                    updateTitle();
                }
            }
        });
    }

    updateTitle();
}

void ConstantNode::updateTitle()
{
    // 1. If bound to a variable, title is the variable name (without '@')
    if (hasPropertyVariable("value")) {
        QString varName = getPropertyVariable("value").trimmed();
        while (varName.startsWith('@') || varName.startsWith('$')) {
            varName = varName.mid(1).trimmed();
        }
        if (!varName.isEmpty()) {
            setTitle(varName);
            return;
        }
    }

    QVariant rawVal = getRawProperty("value");
    if (rawVal.isValid() && rawVal.typeId() == QMetaType::QString) {
        QString s = rawVal.toString().trimmed();
        if ((s.startsWith('@') || s.startsWith('$')) && s.length() > 1) {
            QString varName = s.mid(1).trimmed();
            if (!varName.isEmpty()) {
                setTitle(varName);
                return;
            }
        }
    }

    // 2. Otherwise title is the literal assigned value
    DataType dt = dataType();
    if (dt == DataType::Boolean) {
        bool b = false;
        if (rawVal.typeId() == QMetaType::Bool) {
            b = rawVal.toBool();
        } else if (rawVal.typeId() == QMetaType::Int || rawVal.typeId() == QMetaType::Double || rawVal.typeId() == QMetaType::Float) {
            b = (rawVal.toDouble() != 0.0);
        } else {
            QString s = rawVal.toString().trimmed().toLower();
            b = (s == "true" || s == "1" || s == "1.0" || s == "high");
        }
        setTitle(b ? "TRUE" : "FALSE");
    } else if (dt == DataType::Integer) {
        bool ok = false;
        int i = rawVal.toInt(&ok);
        if (!ok) {
            QString s = rawVal.toString().trimmed();
            i = s.toInt(&ok);
        }
        if (!ok) i = rawVal.toBool() ? 1 : 0;
        setTitle(QString::number(i));
    } else {
        // Float
        bool ok = false;
        double d = rawVal.toDouble(&ok);
        if (!ok) {
            QString s = rawVal.toString().trimmed();
            d = s.toDouble(&ok);
        }
        if (!ok) d = rawVal.toBool() ? 1.0 : 0.0;
        if (std::floor(d) == d) {
            setTitle(QString::number(d, 'f', 1));
        } else {
            setTitle(QString::number(d, 'g', 6));
        }
    }
}

void ConstantNode::setValue(const QVariant& val)
{
    // Check if val is a variable reference (e.g. "@MAX_SPEED")
    if (val.typeId() == QMetaType::QString) {
        QString s = val.toString().trimmed();
        if ((s.startsWith('@') || s.startsWith('$')) && s.length() > 1) {
            QString varName = s.mid(1).trimmed();
            setPropertyVariable("value", varName);
            updateTitle();
            return;
        }
    }

    // Setting a literal value clears any previous variable binding
    if (hasPropertyVariable("value")) {
        clearPropertyVariable("value");
    }

    DataType dt = dataType();
    if (dt == DataType::Float) {
        bool ok = false;
        double d = val.toDouble(&ok);
        if (!ok) {
            QString s = val.toString().trimmed();
            if (!s.isEmpty()) {
                d = s.toDouble(&ok);
            }
        }
        if (!ok) d = val.toBool() ? 1.0 : 0.0;
        setProperty("value", d);
    } else if (dt == DataType::Integer) {
        bool ok = false;
        int i = val.toInt(&ok);
        if (!ok) {
            QString s = val.toString().trimmed();
            if (!s.isEmpty()) {
                i = s.toInt(&ok);
            }
        }
        if (!ok) i = val.toBool() ? 1 : 0;
        setProperty("value", i);
    } else {
        bool b = false;
        if (val.typeId() == QMetaType::Bool) {
            b = val.toBool();
        } else if (val.typeId() == QMetaType::Int || val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Float) {
            b = (val.toDouble() != 0.0);
        } else {
            QString s = val.toString().trimmed().toLower();
            b = (s == "true" || s == "1" || s == "1.0" || s == "high");
        }
        setProperty("value", b);
    }
    updateTitle();
}

QVariant ConstantNode::value() const
{
    return getProperty("value");
}

DataType ConstantNode::dataType() const
{
    if (m_properties.contains("dataType")) {
        return static_cast<DataType>(getProperty("dataType").toInt());
    }
    QVariant v = value();
    if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) return DataType::Float;
    if (v.typeId() == QMetaType::Int) return DataType::Integer;
    return DataType::Boolean;
}

void ConstantNode::setDataType(DataType type)
{
    setProperty("dataType", static_cast<int>(type));
    if (!outputPins().isEmpty()) {
        outputPins().first()->setDataType(type);
    }

    if (hasPropertyVariable("value")) {
        updateTitle();
        return;
    }

    // Normalize value to match the newly selected data type
    QVariant curVal = value();
    if (type == DataType::Float) {
        bool ok = false;
        double d = curVal.toDouble(&ok);
        if (!ok) d = curVal.toBool() ? 1.0 : 0.0;
        setValue(d);
    } else if (type == DataType::Integer) {
        bool ok = false;
        int i = curVal.toInt(&ok);
        if (!ok) i = curVal.toBool() ? 1 : 0;
        setValue(i);
    } else {
        bool b = curVal.toBool();
        setValue(b);
    }
    updateTitle();
}

void ConstantNode::setProperty(const QString& name, const QVariant& value)
{
    NodeBase::setProperty(name, value);
    if (name == "value" || name == "dataType") {
        updateTitle();
    }
}

void ConstantNode::setPropertyVariable(const QString& propertyName, const QString& variableName)
{
    NodeBase::setPropertyVariable(propertyName, variableName);
    if (propertyName == "value") {
        updateTitle();
    }
}

void ConstantNode::clearPropertyVariable(const QString& propertyName)
{
    NodeBase::clearPropertyVariable(propertyName);
    if (propertyName == "value") {
        updateTitle();
    }
}

void ConstantNode::syncConfiguration()
{
    if (m_properties.contains("dataType")) {
        DataType dt = DataType::Boolean;
        QVariant dtVal = m_properties["dataType"];
        if (dtVal.typeId() == QMetaType::QString) {
            QString s = dtVal.toString().trimmed().toLower();
            if (s == "float") dt = DataType::Float;
            else if (s == "integer" || s == "int") dt = DataType::Integer;
            else if (s == "boolean" || s == "bool") dt = DataType::Boolean;
            else dt = static_cast<DataType>(dtVal.toInt());
        } else {
            dt = static_cast<DataType>(dtVal.toInt());
        }
        setDataType(dt);
    }
    if (m_properties.contains("value")) {
        setValue(m_properties["value"]);
    }
    updateTitle();
}

void ConstantNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    if (dataType() == DataType::Boolean) {
        setValue(!value().toBool());
        event->accept();
        return;
    }

    bool ok = false;
    QString curVal = hasPropertyVariable("value") ? ("@" + getPropertyVariable("value")) : title();
    QString prompt = (dataType() == DataType::Float)
        ? "Enter float value (e.g. 3.14) or variable (@NAME):"
        : "Enter integer value (e.g. 42) or variable (@NAME):";

    QString newVal = QInputDialog::getText(nullptr, "Edit Constant Value",
                                           prompt, QLineEdit::Normal,
                                           curVal, &ok);
    if (ok && !newVal.trimmed().isEmpty()) {
        setValue(newVal.trimmed());
    }
    event->accept();
}

void ConstantNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    setSelected(true);
    QMenu contextMenu;

    if (dataType() == DataType::Boolean) {
        bool curVal = value().toBool();
        QAction* toggleAct = contextMenu.addAction(curVal ? "Toggle Value -> FALSE" : "Toggle Value -> TRUE");
        connect(toggleAct, &QAction::triggered, this, [this, curVal]() {
            setValue(!curVal);
        });
    } else {
        QAction* editValAct = contextMenu.addAction("Edit Value...");
        connect(editValAct, &QAction::triggered, this, [this]() {
            bool ok = false;
            QString curVal = hasPropertyVariable("value") ? ("@" + getPropertyVariable("value")) : title();
            QString newVal = QInputDialog::getText(nullptr, "Edit Constant Value",
                                                   "Enter value or @VARIABLE:", QLineEdit::Normal,
                                                   curVal, &ok);
            if (ok && !newVal.trimmed().isEmpty()) {
                setValue(newVal.trimmed());
            }
        });
    }

    QMenu* dtMenu = contextMenu.addMenu("Data Type");
    DataType curDt = dataType();
    QAction* boolAct = dtMenu->addAction("Boolean");
    boolAct->setCheckable(true);
    if (curDt == DataType::Boolean) boolAct->setChecked(true);
    connect(boolAct, &QAction::triggered, this, [this]() {
        setDataType(DataType::Boolean);
    });

    QAction* intAct = dtMenu->addAction("Integer");
    intAct->setCheckable(true);
    if (curDt == DataType::Integer) intAct->setChecked(true);
    connect(intAct, &QAction::triggered, this, [this]() {
        setDataType(DataType::Integer);
    });

    QAction* floatAct = dtMenu->addAction("Float");
    floatAct->setCheckable(true);
    if (curDt == DataType::Float) floatAct->setChecked(true);
    connect(floatAct, &QAction::triggered, this, [this]() {
        setDataType(DataType::Float);
    });

    contextMenu.addSeparator();

    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    contextMenu.addSeparator();
    QAction* deleteAction = contextMenu.addAction("Delete");
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");

    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(cutAction, &QAction::triggered, this, &NodeBase::cutRequested);
    connect(deleteAction, &QAction::triggered, this, &NodeBase::deleteRequested);
    connect(propertiesAction, &QAction::triggered, this, &NodeBase::propertiesRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}

// System and user-defined TagNode implementations (TagNode, BoolTagNode, IntTagNode, FloatTagNode, ComplexTagNode)
// are decomposed into LogicNodes_Tags.cpp.


