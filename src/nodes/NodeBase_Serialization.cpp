#include "stdafx.h"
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
    } else if (type == "EVENT_REC_TRIG") {
        el["type"] = type;
        el["target_level"] = getProperty("target_level").toInt();
        el["trigger_edge"] = getProperty("trigger_edge").toString().toLower();
    } else if (type == "LATCH" || type == "LE_LATCH") {
        el["type"] = "LATCH";
        el["dominant"] = getProperty("dominant").toString();
    } else if (type == "TON" || type == "LE_TON") {
        el["type"] = "TON";
        // 0 is a preset too, for a timer that acts at once
        QVariant p = getProperty("preset_ms");
        if (!p.isValid()) p = getProperty("presetMs");
        if (!p.isValid()) p = getProperty("presetTime");
        el["preset"] = p.isValid() ? p.toInt() : 1000;
    } else if (type == "TOF" || type == "LE_TOF") {
        el["type"] = "TOF";
        QVariant p = getProperty("preset_ms");
        if (!p.isValid()) p = getProperty("presetMs");
        if (!p.isValid()) p = getProperty("presetTime");
        el["preset"] = p.isValid() ? p.toInt() : 1000;
    } else if (type == "TP" || type == "LE_TP") {
        el["type"] = "TP";
        QVariant p = getProperty("preset_ms");
        if (!p.isValid()) p = getProperty("presetMs");
        if (!p.isValid()) p = getProperty("presetTime");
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
        el["type"] = "TAG"; // also for BoolTag and the other typed ones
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
        el["b0"] = vb0.isValid() ? vb0.toDouble() : 0.25;
        el["b1"] = vb1.isValid() ? vb1.toDouble() : 0.5;
        el["b2"] = vb2.isValid() ? vb2.toDouble() : 0.25;
        el["a1"] = va1.isValid() ? va1.toDouble() : 0.0;
        el["a2"] = va2.isValid() ? va2.toDouble() : 0.0;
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
            } else if (vp.canConvert<QVariantList>()) {
                ptsArr = QJsonArray::fromVariantList(vp.toList());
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
        el["max_limit"] = lim;
    } else if (type == "MIN_MAX_HOLD" || type == "LE_MIN_MAX_HOLD") {
        el["type"] = "MIN_MAX_HOLD";
        QVariant vm = getProperty("mode");
        el["mode"] = vm.isValid() ? vm.toInt() : 0;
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
    } else if (type == "DIRECTIONAL_67" || type == "RECLOSE_79" || type == "BREAKER_FAILURE_50BF") {
        el["type"] = type;
        static const QSet<QString> words{"method", "without_voltage", "close_mode", "open_time_from", "opened_without_start", "power_up", "check", "reset_mode"};
        for (const QString& key : type == "RECLOSE_79" ? RecloseNode::settings() : type == "DIRECTIONAL_67" ? DirectionalNode::settings()
                                                                                                              : BreakerFailureNode::settings()) {
            const QVariant value = getProperty(key);
            if (!value.isValid() || value.toString().isEmpty()) continue; // the compiler knows what to use instead
            el[key] = words.contains(key) ? QJsonValue(value.toString()) : QJsonValue(value.toDouble());
        }
    } else if (type == "DISTANCE_21") {
        el["type"] = type;
        const QStringList words = DistanceNode::words();
        for (const QString& key : DistanceNode::settings()) {
            const QVariant value = getProperty(key);
            if (!value.isValid() || value.toString().isEmpty()) continue; // the compiler knows what to use instead
            el[key] = words.contains(key) ? QJsonValue(value.toString()) : QJsonValue(value.toDouble());
        }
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
    } else if (type == "CLAMP" || type == "LE_CLAMP") {
        el["type"] = "CLAMP";
        el["min"] = getProperty("min_val", 0.0).toDouble();
        el["max"] = getProperty("max_val", 100.0).toDouble();
    } else if (type == "SCALE" || type == "LE_SCALE") {
        el["type"] = "SCALE";
        if (getProperty("in_min").isValid()) el["in_min"] = getProperty("in_min").toDouble();
        if (getProperty("in_max").isValid()) el["in_max"] = getProperty("in_max").toDouble();
        if (getProperty("out_min").isValid()) el["out_min"] = getProperty("out_min").toDouble();
        if (getProperty("out_max").isValid()) el["out_max"] = getProperty("out_max").toDouble();
        el["clamp"] = getProperty("clamp", true).toBool();
    } else if (type == "SIN" || type == "COS" || type == "TAN" ||
               type == "ASIN" || type == "ACOS" || type == "ATAN" || type == "ATAN2" ||
               type == "SQRT" || type == "POW" || type == "EXP" ||
               type == "LOG" || type == "LOG10" || type == "FMA" || type == "FMS") {
        el["type"] = type;
    } else if (type.startsWith("CMP_")) {
        el["type"] = type;
        const double hysteresis = getProperty("hysteresis", 0.0).toDouble();
        if (hysteresis > 0.0) el["hysteresis"] = hysteresis;
    } else {
        el["type"] = type;
    }

    // The board restores it when it loads the program, if its firmware saved it
    static const QSet<QString> canKeep{"BOOLREGISTER", "INTREGISTER", "FLOATREGISTER", "COMPLEXREGISTER", "LATCH"};
    if (getProperty("retentive").toBool() && canKeep.contains(el["type"].toString())) el["retentive"] = true;
}

