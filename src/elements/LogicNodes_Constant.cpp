#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include <QtCore/QJsonObject>
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <cmath>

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

// =============================================================================
// For the compiler
// =============================================================================

void ConstantNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    Q_UNUSED(circuit);
    el["type"] = "CONSTANT";
    // Its data type: by name, or by number as older projects keep it, or else that of its pin
    DataType type = DataType::Boolean;
    const QVariant typeProperty = getProperty("dataType");
    if (typeProperty.isValid()) {
        if (typeProperty.typeId() == QMetaType::QString) {
            const QString name = typeProperty.toString().trimmed().toLower();
            type = name == "float" ? DataType::Float : name == "integer" || name == "int" ? DataType::Integer : DataType::Boolean;
        } else {
            type = static_cast<DataType>(typeProperty.toInt());
        }
    } else if (!outputPins().isEmpty()) {
        type = outputPins().first()->dataType();
    }

    // A number goes as a number; other text goes as it is, which may name a variable
    const QVariant v = getProperty("value");
    auto numberOr = [&v](auto number, auto fromText, auto fromBool) -> QJsonValue {
        bool ok = false;
        const auto value = number(v, &ok);
        if (ok) return value;
        const QString text = v.toString().trimmed();
        if (text.isEmpty()) return fromBool(v.toBool());
        const auto parsed = fromText(text, &ok);
        return ok ? QJsonValue(parsed) : QJsonValue(text);
    };
    if (type == DataType::Float) {
        el["dataType"] = "Float";
        el["value"] = numberOr([](const QVariant& x, bool* ok) { return x.toDouble(ok); },
                               [](const QString& t, bool* ok) { return t.toDouble(ok); }, [](bool b) { return b ? 1.0 : 0.0; });
    } else if (type == DataType::Integer) {
        el["dataType"] = "Integer";
        el["value"] = numberOr([](const QVariant& x, bool* ok) { return x.toInt(ok); },
                               [](const QString& t, bool* ok) { return t.toInt(ok); }, [](bool b) { return b ? 1 : 0; });
    } else {
        el["dataType"] = "Boolean";
        bool on = false;
        if (v.typeId() == QMetaType::Bool) {
            on = v.toBool();
        } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) {
            on = v.toDouble() != 0.0;
        } else {
            const QString text = v.toString().trimmed().toLower();
            on = text == "true" || text == "1" || text == "1.0" || text == "high";
        }
        el["value"] = on;
    }
}
