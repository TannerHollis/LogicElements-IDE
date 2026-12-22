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

    if (const ElementSpec* spec = ElementSpecs::find(type)) {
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
    } else if (type == "PHASOR_1P" || type == "LE_PHASOR_1P") {
        el["type"] = "PHASOR_1P";
        if (const int harmonic = getProperty("harmonic", 1).toInt(); harmonic != 1) el["harmonic"] = harmonic;
        if (getProperty("self_sync").isValid()) {
            el["self_sync"] = getProperty("self_sync").toBool();
        }
    } else if (type == "PHASOR_3P" || type == "LE_PHASOR_3P") {
        el["type"] = "PHASOR_3P";
        if (const int harmonic = getProperty("harmonic", 1).toInt(); harmonic != 1) el["harmonic"] = harmonic;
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
        // One of these is enough to need newer firmware, so they only go out when they change something
        const auto* diff = dynamic_cast<const Diff87Node*>(this);
        static const QSet<QString> needPins{"harmonics", "second_ratio", "fourth_ratio", "fifth_ratio"};
        for (const auto& [key, standard] : Diff87Node::moreSettings()) {
            const QVariant value = getProperty(key);
            if (!value.isValid() || value.toString().isEmpty() || (needPins.contains(key) && !(diff && diff->hasMorePins()))) continue;
            if (standard.typeId() == QMetaType::QString) {
                if (value.toString().compare(standard.toString(), Qt::CaseInsensitive) != 0) el[key] = value.toString();
            } else if (std::abs(value.toDouble() - standard.toDouble()) > 1e-9) {
                el[key] = value.toDouble();
            }
        }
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
        const QString curve = getProperty("curve_type", "IEC Very Inverse").toString();
        el["pickup"] = vp.isValid() ? vp.toDouble() : 1.0;
        el["time_dial"] = vtd.isValid() ? vtd.toDouble() : 1.0;
        if (curve.compare("Custom", Qt::CaseInsensitive) == 0) { // coefficients win over the name of a curve
            el["curve_a"] = getProperty("param_a", 13.5).toDouble();
            el["curve_b"] = getProperty("param_b", 0.0).toDouble();
            el["curve_p"] = getProperty("param_p", 1.0).toDouble();
        } else {
            el["curve_type"] = curve.compare("IEC Standard Inverse", Qt::CaseInsensitive) == 0 ? "IEC Normal Inverse" : curve;
        }
    } else {
        el["type"] = type;
    }

    // The board restores it when it loads the program, if its firmware saved it
    static const QSet<QString> canKeep{"BOOLREGISTER", "INTREGISTER", "FLOATREGISTER", "COMPLEXREGISTER", "LATCH"};
    if (getProperty("retentive").toBool() && canKeep.contains(el["type"].toString())) el["retentive"] = true;
}

