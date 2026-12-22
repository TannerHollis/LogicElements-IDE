#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "CustomNodeDefinition.h"
#include "../boards/BoardProfile.h"
#include "../Common.h"
#include "../elements/LogicNodes.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QMap>
#include <QtCore/QSet>
#include <QtCore/QString>

void NodeBase::serializeToJson(QJsonObject& el, const BoardProfile& board,
                               QMap<NodeBase*, QString>& nodeAddresses,
                               int& autoDinIdx, int& autoDoutIdx) const
{
    // The compiler rejects names that it doesn't know, so only those that it has may go out.
    // Exceptions are the elements and properties that expandElements() rewrites.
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

    const ElementSpec* spec = ElementSpecs::find(type);
    if (spec && !spec->make) { // an element with a class of its own is saved below
        ElementSpecs::writeSettings(*spec, *this, el);
    } else if (type == "DIGITALINPUT" || type == "INPUT") {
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
            explicitAddr = QString("%DIN%1").arg(autoDinIdx++);
        }
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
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
            explicitAddr = QString("%DOUT%1").arg(autoDoutIdx++);
        }
        el["safe_state"] = getProperty("safe_state", 0).toInt() != 0 ? 1 : 0;
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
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
            if (isNum) explicitAddr = QString("%N%1").arg(idx);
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
            if (isNum) explicitAddr = QString("%F%1").arg(idx);
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
        if (getProperty("initialValue").isValid()) {
            el["value"] = getProperty("initialValue").toDouble();
        }
    } else if (type == "COMPLEXREGISTER") {
        el["type"] = "COMPLEXREGISTER";
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (!explicitAddr.isEmpty()) {
            nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
        }
    } else if (type == "ANALOGINPUT" || type == "ANALOG_INPUT") {
        el["type"] = "ANALOGINPUT";
        int ch = getProperty("channel").toInt();
        el["channel"] = ch;
        QString addr = getProperty("address").toString().trimmed();
        if (addr.isEmpty()) {
            addr = QString("%AIN%1").arg(ch);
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
        int ch = getProperty("channel").toInt(); // only for the address, since that can also be the name of a pin
        QString explicitAddr = getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) {
            explicitAddr = board.resolvePinAlias(name);
        }
        if (explicitAddr.isEmpty()) {
            QString al = getProperty("alias").toString().trimmed();
            if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
        }
        if (explicitAddr.isEmpty()) {
            explicitAddr = QString("%AOUT%1").arg(ch);
        }
        el["safe_value"] = getProperty("safe_value", 0.0).toDouble();
        el["address"] = explicitAddr;
        nodeAddresses[const_cast<NodeBase*>(this)] = explicitAddr;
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
    } else if (type.contains("TAG")) {
        el["type"] = "TAG"; // also for BoolTag and the other typed ones
        el["direction"] = getProperty("direction").toString().toLower();
        QString tagNm = getProperty("tag_name").toString().trimmed();
        el["tag_name"] = tagNm.isEmpty() ? name : tagNm;
        el["data_type"] = getProperty("data_type").toInt();
    } else {
        el["type"] = type;
    }

    // The board restores it when it loads the program, if its firmware saved it
    static const QSet<QString> canKeep{"BOOLREGISTER", "INTREGISTER", "FLOATREGISTER", "COMPLEXREGISTER", "LATCH"};
    if (getProperty("retentive").toBool() && canKeep.contains(el["type"].toString())) el["retentive"] = true;
}

