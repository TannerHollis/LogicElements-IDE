#include "stdafx.h"
#include "CircuitCompiler.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../elements/CustomNode.h"
#include "../nodes/NodeFactory.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../elements/PortNodes.h"
#include "../serialization/JsonSerializer.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QSet>
#include <QtCore/QRandomGenerator>
#include <iostream>
#include "le_compiler.h"

bool CircuitCompiler::generateEd25519Keypair(QString& outPublicKeyHex, QString& outSecretKeyHex, const QByteArray& seed32)
{
    QByteArray seed = seed32;
    if (seed.size() != 32) {
        seed.resize(32);
        for (int i = 0; i < 32; i += 4) {
            quint32 r = QRandomGenerator::global()->generate();
            memcpy(seed.data() + i, &r, 4);
        }
    }
    uint8_t pk[32];
    uint8_t sk[64];
    int rc = le_compiler_keygen(pk, sk, reinterpret_cast<const uint8_t*>(seed.constData()));
    if (rc != 0) return false;

    outPublicKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(pk), 32).toHex());
    outSecretKeyHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk), 64).toHex());
    return true;
}

quint32 CircuitCompiler::computeCrc32(const quint8* data, size_t length)
{
    if (!data || length == 0) return 0;
    quint32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

QString CircuitCompiler::graphToJson(const QList<NodeBase*>& nodes,
                                     const QList<NodeConnection*>& connections,
                                     const BoardProfile& board,
                                     const QString& projectName,
                                     const QMap<QString, QString>& aliases,
                                     const QMap<QString, QVariant>& variables,
                                     int scanRateHz,
                                     int safetyMarginPct,
                                     const EventRecorderConfig& eventRecCfg,
                                     const SerConfig& serCfg)
{
    QJsonArray elementsArray;
    int autoDinIdx = 0;
    int autoDoutIdx = 0;
    QMap<NodeBase*, QString> nodeAddresses;

    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString type = node->nodeType().toUpper();
        if (type == "REGION") continue; // Visual organization region only
        QString name = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        QJsonObject el;
        el["name"] = name;

        // Check for Board Designer Custom Node
        const CustomNodeDefinition* customDef = nullptr;
        CustomNodeDefinition localDef;
        if (auto* cnode = qobject_cast<CustomNode*>(node)) {
            localDef = cnode->definition();
            customDef = &localDef;
        } else if (board.hasCustomNode(node->nodeType())) {
            customDef = board.findCustomNode(node->nodeType());
        } else if (NodeFactory::instance()->isCustomNodeType(node->nodeType())) {
            localDef = NodeFactory::instance()->getCustomNodeDefinition(node->nodeType());
            customDef = &localDef;
        }

        if (customDef) {
            el["type"] = "LE_CUSTOM";
            el["custom_type"] = customDef->typeId;
            el["function_id"] = static_cast<int>(customDef->functionId);
            elementsArray.append(el);
            continue;
        }

        if (type == "DIGITALINPUT" || type == "INPUT") {
            el["type"] = "DIGITALINPUT";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (explicitAddr.isEmpty()) {
                explicitAddr = board.resolvePinAlias(name);
            }
            if (explicitAddr.isEmpty()) {
                QString al = node->getProperty("alias").toString().trimmed();
                if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
            }
            if (explicitAddr.isEmpty()) {
                explicitAddr = QString("%I%1").arg(autoDinIdx++);
            }
            el["address"] = explicitAddr;
            nodeAddresses[node] = explicitAddr;
            if (node->getProperty("inverted").isValid()) {
                el["inverted"] = node->getProperty("inverted").toBool();
            }
        } else if (type == "DIGITALOUTPUT" || type == "OUTPUT") {
            el["type"] = "DIGITALOUTPUT";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (explicitAddr.isEmpty()) {
                explicitAddr = board.resolvePinAlias(name);
            }
            if (explicitAddr.isEmpty()) {
                QString al = node->getProperty("alias").toString().trimmed();
                if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
            }
            if (explicitAddr.isEmpty()) {
                explicitAddr = QString("%Q%1").arg(autoDoutIdx++);
            }
            el["address"] = explicitAddr;
            nodeAddresses[node] = explicitAddr;
            if (node->getProperty("safeState").isValid()) {
                el["safe_state"] = node->getProperty("safeState").toInt();
            }
        } else if (type == "BOOLREGISTER") {
            el["type"] = "BOOLREGISTER";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (!explicitAddr.isEmpty()) {
                nodeAddresses[node] = explicitAddr;
            }
        } else if (type == "INTREGISTER") {
            el["type"] = "INTREGISTER";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (!explicitAddr.isEmpty()) {
                bool isNum = false;
                int idx = explicitAddr.toInt(&isNum);
                if (isNum) explicitAddr = QString("%%N%1").arg(idx);
                nodeAddresses[node] = explicitAddr;
            }
            if (node->getProperty("initialValue").isValid()) {
                el["value"] = node->getProperty("initialValue").toInt();
            }
        } else if (type == "FLOATREGISTER") {
            el["type"] = "FLOATREGISTER";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (!explicitAddr.isEmpty()) {
                bool isNum = false;
                int idx = explicitAddr.toInt(&isNum);
                if (isNum) explicitAddr = QString("%%R%1").arg(idx);
                nodeAddresses[node] = explicitAddr;
            }
            if (node->getProperty("initialValue").isValid()) {
                el["value"] = node->getProperty("initialValue").toDouble();
            }
            if (node->getProperty("units").isValid()) {
                el["units"] = node->getProperty("units").toString();
            }
        } else if (type == "COMPLEXREGISTER") {
            el["type"] = "COMPLEXREGISTER";
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (!explicitAddr.isEmpty()) {
                el["address"] = explicitAddr;
                nodeAddresses[node] = explicitAddr;
            }
        } else if (type == "ANALOGINPUT" || type == "ANALOG_INPUT") {
            el["type"] = "ANALOGINPUT";
            int ch = node->getProperty("channel").toInt();
            el["channel"] = ch;
            QString addr = node->getProperty("address").toString().trimmed();
            if (addr.isEmpty()) {
                addr = QString("AIN%1").arg(ch);
            }
            nodeAddresses[node] = addr;
            QString mode = node->getProperty("mode").toString().toLower();
            el["mode"] = mode.isEmpty() ? "raw" : mode;
            if (mode == "float" || mode == "scaled") {
                el["raw_min"] = node->getProperty("raw_min").toDouble();
                double rawMax = node->getProperty("raw_max").toDouble();
                if (rawMax == 0.0 && el["raw_min"].toDouble() == 0.0) rawMax = 4095.0;
                el["raw_max"] = rawMax;
                el["scale_min"] = node->getProperty("scale_min").toDouble();
                el["scale_max"] = node->getProperty("scale_max").toDouble();
                QString units = node->getProperty("units").toString().trimmed();
                el["units"] = units.isEmpty() ? "%" : units;
                el["clamp"] = node->getProperty("clamp").isValid() ? node->getProperty("clamp").toBool() : true;
            }
        } else if (type == "ANALOGOUTPUT" || type == "ANALOG_OUTPUT" || type == "AOUT") {
            el["type"] = "ANALOGOUTPUT";
            int ch = node->getProperty("channel").toInt();
            el["channel"] = ch;
            QString explicitAddr = node->getProperty("address").toString().trimmed();
            if (explicitAddr.isEmpty()) {
                explicitAddr = board.resolvePinAlias(name);
            }
            if (explicitAddr.isEmpty()) {
                QString al = node->getProperty("alias").toString().trimmed();
                if (!al.isEmpty()) explicitAddr = board.resolvePinAlias(al);
            }
            if (explicitAddr.isEmpty()) {
                explicitAddr = QString("AOUT%1").arg(ch);
            }
            el["address"] = explicitAddr;
            nodeAddresses[node] = explicitAddr;
            if (node->getProperty("safe_value").isValid()) {
                el["safe_value"] = node->getProperty("safe_value").toDouble();
            }
        } else if (type == "CONSTANT") {
            el["type"] = "CONSTANT";
            DataType dt = DataType::Boolean;
            if (auto* cst = qobject_cast<ConstantNode*>(node)) {
                dt = cst->dataType();
            } else if (node->getProperty("dataType").isValid()) {
                QVariant dtProp = node->getProperty("dataType");
                if (dtProp.typeId() == QMetaType::QString) {
                    QString s = dtProp.toString().trimmed().toLower();
                    if (s == "float") dt = DataType::Float;
                    else if (s == "integer" || s == "int") dt = DataType::Integer;
                    else dt = DataType::Boolean;
                } else {
                    dt = static_cast<DataType>(dtProp.toInt());
                }
            } else if (!node->outputPins().isEmpty()) {
                dt = node->outputPins().first()->dataType();
            }

            QVariant val = node->getProperty("value");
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
            el["dominant"] = node->getProperty("dominant").toString();
        } else if (type == "TON" || type == "LE_TON") {
            el["type"] = "TON";
            QVariant p = node->getProperty("preset_ms");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetMs");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetTime");
            el["preset"] = p.isValid() ? p.toInt() : 1000;
        } else if (type == "TOF" || type == "LE_TOF") {
            el["type"] = "TOF";
            QVariant p = node->getProperty("preset_ms");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetMs");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetTime");
            el["preset"] = p.isValid() ? p.toInt() : 1000;
        } else if (type == "TP" || type == "LE_TP") {
            el["type"] = "TP";
            QVariant p = node->getProperty("preset_ms");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetMs");
            if (!p.isValid() || p.toInt() == 0) p = node->getProperty("presetTime");
            el["preset"] = p.isValid() ? p.toInt() : 1000;
        } else if (type == "CTU" || type == "LE_CTU") {
            el["type"] = "CTU";
            QVariant p = node->getProperty("preset");
            if (!p.isValid()) p = node->getProperty("presetValue");
            el["preset"] = p.isValid() ? p.toInt() : 10;
        } else if (type == "CTD" || type == "LE_CTD") {
            el["type"] = "CTD";
            QVariant p = node->getProperty("preset");
            if (!p.isValid()) p = node->getProperty("presetValue");
            el["preset"] = p.isValid() ? p.toInt() : 10;
        } else if (type == "CTUD" || type == "LE_CTUD") {
            el["type"] = "CTUD";
            QVariant p = node->getProperty("preset");
            if (!p.isValid()) p = node->getProperty("presetValue");
            el["preset"] = p.isValid() ? p.toInt() : 10;
        } else if (type.contains("TAG")) {
            el["type"] = type;
            el["direction"] = node->getProperty("direction").toString().toLower();
            QString tagNm = node->getProperty("tag_name").toString().trimmed();
            el["tag_name"] = tagNm.isEmpty() ? name : tagNm;
            el["data_type"] = node->getProperty("data_type").toInt();
        } else if (type == "LPF" || type == "LE_LPF") {
            el["type"] = "LPF";
            QVariant v = node->getProperty("alpha");
            el["alpha"] = v.isValid() ? v.toDouble() : 0.2;
        } else if (type == "BIQUAD" || type == "LE_BIQUAD") {
            el["type"] = "BIQUAD";
            QVariant vb0 = node->getProperty("b0");
            QVariant vb1 = node->getProperty("b1");
            QVariant vb2 = node->getProperty("b2");
            QVariant va1 = node->getProperty("a1");
            QVariant va2 = node->getProperty("a2");
            QVariant vft = node->getProperty("filter_type");
            el["b0"] = vb0.isValid() ? vb0.toDouble() : 0.25;
            el["b1"] = vb1.isValid() ? vb1.toDouble() : 0.5;
            el["b2"] = vb2.isValid() ? vb2.toDouble() : 0.25;
            el["a1"] = va1.isValid() ? va1.toDouble() : 0.0;
            el["a2"] = va2.isValid() ? va2.toDouble() : 0.0;
            el["filter_type"] = vft.isValid() ? vft.toString() : QString("Lowpass");
        } else if (type == "FIR_FILTER" || type == "LE_FIR_FILTER") {
            el["type"] = "FIR_FILTER";
            QVariant vtaps = node->getProperty("taps");
            QVariant vcoeffs = node->getProperty("coefficients");
            QVariant vft = node->getProperty("filter_type");
            QVariant vcut = node->getProperty("cutoff_hz");
            QVariant vcut2 = node->getProperty("cutoff2_hz");
            QVariant vwin = node->getProperty("window_type");
            el["taps"] = vtaps.isValid() ? vtaps.toInt() : 16;
            el["coefficients"] = vcoeffs.isValid() ? vcoeffs.toString() : QString();
            el["filter_type"] = vft.isValid() ? vft.toString() : QString("Lowpass");
            el["cutoff_hz"] = vcut.isValid() ? vcut.toDouble() : 100.0;
            el["cutoff2_hz"] = vcut2.isValid() ? vcut2.toDouble() : 200.0;
            el["window_type"] = vwin.isValid() ? vwin.toString() : QString("Hamming");
        } else if (type == "MOVING_AVG" || type == "LE_MOVING_AVG") {
            el["type"] = "MOVING_AVG";
            QVariant v = node->getProperty("window_size");
            el["window_size"] = v.isValid() ? v.toInt() : 8;
        } else if (type == "RATE_LIMITER" || type == "LE_RATE_LIMITER") {
            el["type"] = "RATE_LIMITER";
            QVariant vr = node->getProperty("rising_rate");
            QVariant vf = node->getProperty("falling_rate");
            el["rising_rate"] = vr.isValid() ? vr.toDouble() : 10.0;
            el["falling_rate"] = vf.isValid() ? vf.toDouble() : 10.0;
        } else if (type == "DEADBAND" || type == "LE_DEADBAND") {
            el["type"] = "DEADBAND";
            QVariant vt = node->getProperty("threshold");
            QVariant vc = node->getProperty("center");
            el["threshold"] = vt.isValid() ? vt.toDouble() : 1.0;
            el["center"] = vc.isValid() ? vc.toDouble() : 0.0;
        } else if (type == "WASHOUT" || type == "LE_WASHOUT") {
            el["type"] = "WASHOUT";
            QVariant v = node->getProperty("alpha");
            el["alpha"] = v.isValid() ? v.toDouble() : 0.95;
        } else if (type == "PEAK_DETECTOR" || type == "LE_PEAK_DETECTOR") {
            el["type"] = "PEAK_DETECTOR";
            QVariant v = node->getProperty("decay_rate");
            el["decay_rate"] = v.isValid() ? v.toDouble() : 0.995;
        } else if (type == "RMS" || type == "LE_RMS") {
            el["type"] = "RMS";
            QVariant v = node->getProperty("window_size");
            el["window_size"] = v.isValid() ? v.toInt() : 16;
        } else if (type == "MEDIAN_FILTER" || type == "MEDIAN" || type == "LE_MEDIAN") {
            el["type"] = "MEDIAN_FILTER";
            QVariant v = node->getProperty("window_size");
            el["window_size"] = v.isValid() ? v.toInt() : 5;
        } else if (type == "DERIVATIVE" || type == "LE_DERIVATIVE") {
            el["type"] = "DERIVATIVE";
            QVariant va = node->getProperty("alpha");
            QVariant vg = node->getProperty("gain");
            el["alpha"] = va.isValid() ? va.toDouble() : 0.8;
            el["gain"] = vg.isValid() ? vg.toDouble() : 1.0;
        } else if (type == "ZERO_CROSSING" || type == "LE_ZERO_CROSSING") {
            el["type"] = "ZERO_CROSSING";
            QVariant vh = node->getProperty("hysteresis");
            el["hysteresis"] = vh.isValid() ? vh.toDouble() : 0.05;
        } else if (type == "LUT_1D" || type == "LE_LUT_1D" || type == "LUT") {
            el["type"] = "LUT_1D";
            QVariant vp = node->getProperty("points");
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
            QVariant vtb = node->getProperty("time_base_sec");
            if (!vtb.isValid()) vtb = node->getProperty("time_base");
            QVariant vsc = node->getProperty("scale_factor");
            if (!vsc.isValid()) vsc = node->getProperty("scale");
            QVariant vlim = node->getProperty("max_limit");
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
            QVariant vm = node->getProperty("mode");
            el["mode"] = vm.isValid() ? vm.toInt() : 0;
        } else if (type == "PHASOR_1P" || type == "LE_PHASOR_1P") {
            el["type"] = "PHASOR_1P";
            QVariant v = node->getProperty("samples_per_cycle");
            el["samples_per_cycle"] = v.isValid() ? v.toInt() : 16;
            if (node->getProperty("self_sync").isValid()) {
                el["self_sync"] = node->getProperty("self_sync").toBool();
            }
        } else if (type == "PHASOR_3P" || type == "LE_PHASOR_3P") {
            el["type"] = "PHASOR_3P";
            QVariant v = node->getProperty("samples_per_cycle");
            el["samples_per_cycle"] = v.isValid() ? v.toInt() : 16;
            if (node->getProperty("self_sync").isValid()) {
                el["self_sync"] = node->getProperty("self_sync").toBool();
            }
        } else if (type == "FREQ_EST" || type == "LE_FREQ_EST" || type == "FREQ_TRACKER" || type == "ANSI_81") {
            el["type"] = "FREQ_EST";
            if (node->getProperty("nominal_freq_hz").isValid()) el["nominal_freq_hz"] = node->getProperty("nominal_freq_hz").toDouble();
            if (node->getProperty("hysteresis").isValid()) el["hysteresis"] = node->getProperty("hysteresis").toDouble();
            if (node->getProperty("min_freq_hz").isValid()) el["min_freq_hz"] = node->getProperty("min_freq_hz").toDouble();
            if (node->getProperty("max_freq_hz").isValid()) el["max_freq_hz"] = node->getProperty("max_freq_hz").toDouble();
            if (node->getProperty("filter_alpha").isValid()) el["filter_alpha"] = node->getProperty("filter_alpha").toDouble();
        } else if (type == "DIFF_87" || type == "DIFF" || type == "LE_DIFF_87") {
            el["type"] = "DIFF_87";
            QVariant n = node->getProperty("input_count");
            el["input_count"] = n.isValid() ? n.toInt() : 2;
            QVariant vo = node->getProperty("o87p");
            if (!vo.isValid()) vo = node->getProperty("pickup");
            el["o87p"] = vo.isValid() ? vo.toDouble() : 0.30;
            QVariant vs1 = node->getProperty("slp1");
            if (!vs1.isValid()) vs1 = node->getProperty("slope1");
            el["slp1"] = vs1.isValid() ? vs1.toDouble() : 0.25;
            QVariant vir = node->getProperty("irs1");
            el["irs1"] = vir.isValid() ? vir.toDouble() : 1.50;
            QVariant vs2 = node->getProperty("slp2");
            if (!vs2.isValid()) vs2 = node->getProperty("slope2");
            el["slp2"] = vs2.isValid() ? vs2.toDouble() : 0.60;
        } else if (type == "DIST_21" || type == "LE_DIST_21") {
            el["type"] = "DIST_21";
            QVariant vr = node->getProperty("reach");
            el["reach"] = vr.isValid() ? vr.toDouble() : 10.0;
            QVariant va = node->getProperty("line_angle");
            if (!va.isValid()) va = node->getProperty("angle");
            el["line_angle"] = va.isValid() ? va.toDouble() : 75.0;
            QVariant vo = node->getProperty("offset");
            el["offset"] = vo.isValid() ? vo.toDouble() : 0.0;
            QVariant voa = node->getProperty("offset_angle");
            el["offset_angle"] = voa.isValid() ? voa.toDouble() : 75.0;
            QVariant vp = node->getProperty("prefault_v_threshold");
            el["prefault_v_threshold"] = vp.isValid() ? vp.toDouble() : 0.5;
            QVariant vd = node->getProperty("prefault_duration_ms");
            if (!vd.isValid()) vd = node->getProperty("delay_ms");
            el["prefault_duration_ms"] = vd.isValid() ? vd.toInt() : 80;
        } else if (type == "PHASE_COMP" || type == "TRANSFORM_33" || type == "TCOMP") {
            el["type"] = "PHASE_COMP";
            QVariant vc = node->getProperty("compensation");
            el["compensation"] = vc.isValid() ? vc.toInt() : 6;
        } else if (type == "PID" || type == "LE_PID") {
            el["type"] = "PID";
            QVariant vkp = node->getProperty("kp");
            QVariant vki = node->getProperty("ki");
            QVariant vkd = node->getProperty("kd");
            QVariant vmin = node->getProperty("out_min");
            if (!vmin.isValid()) vmin = node->getProperty("min_output");
            QVariant vmax = node->getProperty("out_max");
            if (!vmax.isValid()) vmax = node->getProperty("max_output");
            el["kp"] = vkp.isValid() ? vkp.toDouble() : 1.0;
            el["ki"] = vki.isValid() ? vki.toDouble() : 0.0;
            el["kd"] = vkd.isValid() ? vkd.toDouble() : 0.0;
            el["out_min"] = vmin.isValid() ? vmin.toDouble() : -1e6;
            el["out_max"] = vmax.isValid() ? vmax.toDouble() : 1e6;
        } else if (type == "OVERCURRENT" || type == "OVERCURRENT_51" || type == "LE_OVERCURRENT" || type == "LE_OVERCURRENT_51") {
            el["type"] = "OVERCURRENT_51";
            QVariant vp = node->getProperty("pickup");
            QVariant vtd = node->getProperty("time_dial");
            QVariant vct = node->getProperty("curve_type");
            el["pickup"] = vp.isValid() ? vp.toDouble() : 1.0;
            el["time_dial"] = vtd.isValid() ? vtd.toDouble() : 1.0;
            el["curve_type"] = vct.isValid() ? vct.toInt() : 0;
            if (node->getProperty("param_a").isValid()) el["curve_a"] = node->getProperty("param_a").toDouble();
            if (node->getProperty("param_b").isValid()) el["curve_b"] = node->getProperty("param_b").toDouble();
            if (node->getProperty("param_p").isValid()) el["curve_p"] = node->getProperty("param_p").toDouble();
            if (node->getProperty("reset_time_s").isValid()) el["reset_time_s"] = node->getProperty("reset_time_s").toDouble();
        } else if (type == "CLAMP" || type == "LE_CLAMP") {
            el["type"] = "CLAMP";
            if (node->getProperty("min_val").isValid()) el["min"] = node->getProperty("min_val").toDouble();
            if (node->getProperty("max_val").isValid()) el["max"] = node->getProperty("max_val").toDouble();
        } else if (type == "SCALE" || type == "LE_SCALE") {
            el["type"] = "SCALE";
            if (node->getProperty("in_min").isValid()) el["in_min"] = node->getProperty("in_min").toDouble();
            if (node->getProperty("in_max").isValid()) el["in_max"] = node->getProperty("in_max").toDouble();
            if (node->getProperty("out_min").isValid()) el["out_min"] = node->getProperty("out_min").toDouble();
            if (node->getProperty("out_max").isValid()) el["out_max"] = node->getProperty("out_max").toDouble();
        } else if (type == "CODE_BLOCK") {
            el["type"] = "CODE_BLOCK";
            el["code"] = node->getProperty("code").toString();

            QJsonArray inArr;
            QVariant inVar = node->getProperty("inputs");
            if (inVar.canConvert<QVariantList>()) {
                for (const auto& item : inVar.toList()) {
                    QVariantMap m = item.toMap();
                    QJsonObject io;
                    io["name"] = m.value("name").toString().toLower();
                    QString tStr = m.value("type").toString().toLower();
                    io["type"] = tStr.isEmpty() ? "float" : tStr;
                    inArr.append(io);
                }
            }
            el["inputs"] = inArr;

            QJsonArray outArr;
            QVariant outVar = node->getProperty("outputs");
            if (outVar.canConvert<QVariantList>()) {
                for (const auto& item : outVar.toList()) {
                    QVariantMap m = item.toMap();
                    QJsonObject oo;
                    oo["name"] = m.value("name").toString().toLower();
                    QString tStr = m.value("type").toString().toLower();
                    oo["type"] = tStr.isEmpty() ? "float" : tStr;
                    outArr.append(oo);
                }
            }
            el["outputs"] = outArr;

            // Attach scoped variables visible to this code block element
            QJsonObject cbVars;
            QVariant propVars = node->getProperty("_scoped_variables");
            if (propVars.isValid() && propVars.canConvert<QVariantMap>()) {
                QVariantMap vm = propVars.toMap();
                for (auto it = vm.begin(); it != vm.end(); ++it) {
                    QVariant v = it.value();
                    if (v.typeId() == QMetaType::Bool) {
                        cbVars[it.key()] = v.toBool();
                    } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                        cbVars[it.key()] = v.toInt();
                    } else {
                        bool ok = false;
                        double d = v.toDouble(&ok);
                        if (ok) {
                            cbVars[it.key()] = d;
                        } else {
                            cbVars[it.key()] = v.toString();
                        }
                    }
                }
            } else if (VariableManager::instance()) {
                QString nodeCircuit;
                QString nodeModule;
                if (node->graph()) {
                    nodeCircuit = node->graph()->name();
                }
                if (ModuleManager::instance()) {
                    for (ModuleDefinition* modDef : ModuleManager::instance()->getAllModules()) {
                        if (modDef && modDef->graph() == node->graph()) {
                            nodeModule = modDef->moduleId();
                            break;
                        }
                    }
                }
                for (VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(nodeCircuit, nodeModule)) {
                    if (!vd || vd->name().isEmpty()) continue;
                    QVariant v = VariableManager::instance()->resolveVariableValue(vd->name(), nodeCircuit, nodeModule);
                    if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                        cbVars[vd->name()] = v.toBool();
                    } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                        cbVars[vd->name()] = v.toInt();
                    } else {
                        bool ok = false;
                        double d = v.toDouble(&ok);
                        if (ok) {
                            cbVars[vd->name()] = d;
                        } else {
                            cbVars[vd->name()] = v.toString();
                        }
                    }
                }
            }
            if (!cbVars.isEmpty()) {
                el["variables"] = cbVars;
            }
        } else if (type == "SIN" || type == "COS" || type == "TAN" ||
                   type == "ASIN" || type == "ACOS" || type == "ATAN" || type == "ATAN2" ||
                   type == "SQRT" || type == "POW" || type == "EXP" ||
                   type == "LOG" || type == "LOG10" || type == "FMA" || type == "FMS") {
            el["type"] = type;
        } else {
            el["type"] = type;
        }

        if (node->isBooleanGate() && node->getProperty("invertOut").toBool()) {
            if (type == "AND") el["type"] = "NAND";
            else if (type == "NAND") el["type"] = "AND";
            else if (type == "OR") el["type"] = "NOR";
            else if (type == "NOR") el["type"] = "OR";
        }

        QString nodeAlias = node->getProperty("alias").toString().trimmed();
        if (!nodeAlias.isEmpty() && nodeAlias.length() <= 7) {
            el["alias"] = nodeAlias;
        }

        if (node->isSerEnabled()) {
            el["ser"] = true;
            el["ser_trigger"] = node->serTrigger();
        }

        elementsArray.append(el);
    }

    QJsonArray netsArray;
    for (NodeConnection* conn : connections) {
        if (!conn || !conn->startPin() || !conn->endPin()) continue;
        NodePin* pStart = conn->startPin();
        NodePin* pEnd = conn->endPin();

        NodePin* outPin = (pStart->pinType() == PinType::Output) ? pStart : pEnd;
        NodePin* inPin = (pStart->pinType() == PinType::Input) ? pStart : pEnd;

        NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
        NodeBase* dstNode = dynamic_cast<NodeBase*>(inPin->parentItem());

        if (srcNode && dstNode) {
            QString srcName = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
            QString dstName = !dstNode->nodeId().isEmpty() ? dstNode->nodeId() : dstNode->title();
            QString portName = inPin->name().toLower();

            QJsonObject netObj;
            QJsonObject outObj;
            outObj["name"] = srcName;
            outObj["port"] = outPin->name().toLower();
            netObj["output"] = outObj;

            QJsonArray inArray;
            QJsonObject inObj;
            inObj["name"] = dstName;
            inObj["port"] = portName;
            inArray.append(inObj);
            netObj["inputs"] = inArray;

            netsArray.append(netObj);
        }
    }

    // Variables
    QJsonObject variablesObj;
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        if (it.value().typeId() == QMetaType::Bool) {
            variablesObj[it.key()] = it.value().toBool() ? 1 : 0;
        } else if (it.value().typeId() == QMetaType::Double || it.value().typeId() == QMetaType::Float) {
            variablesObj[it.key()] = it.value().toDouble();
        } else if (it.value().typeId() == QMetaType::Int || it.value().typeId() == QMetaType::LongLong) {
            variablesObj[it.key()] = it.value().toInt();
        } else {
            QString s = it.value().toString().trimmed();
            if (s.compare("true", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 1;
            } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                variablesObj[it.key()] = 0;
            } else {
                bool ok = false;
                double d = s.toDouble(&ok);
                if (ok && !s.contains('.')) {
                    variablesObj[it.key()] = static_cast<int>(d);
                } else if (ok) {
                    variablesObj[it.key()] = d;
                } else if (!s.isEmpty()) {
                    variablesObj[it.key()] = s;
                }
            }
        }
    }
    if (variablesObj.isEmpty() && VariableManager::instance()) {
        for (VariableDefinition* vd : VariableManager::instance()->getAllVariables()) {
            if (vd && !vd->name().isEmpty()) {
                QVariant v = vd->defaultValue().isValid() ? vd->defaultValue() : vd->currentValue();
                if (vd->dataType() == DataType::Boolean || v.typeId() == QMetaType::Bool) {
                    variablesObj[vd->name()] = v.toBool() ? 1 : 0;
                } else if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float) {
                    variablesObj[vd->name()] = v.toDouble();
                } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
                    variablesObj[vd->name()] = v.toInt();
                } else {
                    QString s = v.toString().trimmed();
                    if (s.compare("true", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 1;
                    } else if (s.compare("false", Qt::CaseInsensitive) == 0) {
                        variablesObj[vd->name()] = 0;
                    } else {
                        bool ok = false;
                        double d = s.toDouble(&ok);
                        if (ok && !s.contains('.')) {
                            variablesObj[vd->name()] = static_cast<int>(d);
                        } else if (ok) {
                            variablesObj[vd->name()] = d;
                        } else if (!s.isEmpty()) {
                            variablesObj[vd->name()] = s;
                        }
                    }
                }
            }
        }
    }

    // Aliases
    QJsonObject aliasesObj;
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        QString addr = BoardProfile::normalizeAddressKey(it.key().trimmed());
        QString al = it.value().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            aliasesObj[al] = addr;
        }
    }
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString al = node->getProperty("alias").toString().trimmed();
        if (!al.isEmpty() && al.length() <= 7) {
            QString name = !node->nodeId().isEmpty() ? node->nodeId() : node->title();
            QString typeUpper = node->nodeType().toUpper();
            bool isRegisterNode = (typeUpper == "BOOLREGISTER" || typeUpper == "INTREGISTER" ||
                                   typeUpper == "FLOATREGISTER" || typeUpper == "COMPLEXREGISTER");
            if (isRegisterNode) {
                aliasesObj[al] = name;
            } else {
                QString explicitAddr = nodeAddresses.value(node).trimmed();
                if (explicitAddr.isEmpty()) {
                    explicitAddr = node->getProperty("address").toString().trimmed();
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    explicitAddr = QString("AIN%1").arg(node->getProperty("channel").toInt());
                }
                if (explicitAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT")) {
                    explicitAddr = QString("AOUT%1").arg(node->getProperty("channel").toInt());
                }
                if (!explicitAddr.isEmpty()) {
                    aliasesObj[al] = BoardProfile::normalizeAddressKey(explicitAddr);
                } else {
                    aliasesObj[al] = name;
                }
            }
        }
    }

    QJsonObject root;
    root["name"] = projectName;
    if (scanRateHz > 0) {
        root["scan_rate_hz"] = scanRateHz;
    }
    if (safetyMarginPct > 0) {
        root["safety_margin_pct"] = safetyMarginPct;
    }
    if (!variablesObj.isEmpty()) {
        root["variables"] = variablesObj;
    }
    if (!aliasesObj.isEmpty()) {
        root["aliases"] = aliasesObj;
    }

    // SER Channels (Sequence of Events Recorder)
    QJsonObject serObj;
    int serCap = serCfg.capacity > 0 ? serCfg.capacity : 64;
    QJsonArray serChansArr;
    QSet<QString> addedSerAddrs;
    for (const auto& ch : serCfg.channels) {
        if (!ch.address.isEmpty()) {
            QJsonObject co;
            co["address"] = ch.address;
            co["trigger"] = ch.trigger;
            serChansArr.append(co);
            addedSerAddrs.insert(ch.address);
        }
    }
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString explicitAddr = nodeAddresses.value(node).trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = node->getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        QString nodeTypeUpper = node->nodeType().toUpper();
        bool isDigitalOut = (nodeTypeUpper == "DIGITALOUTPUT" || nodeTypeUpper == "OUTPUT");
        bool isDigitalIn = (nodeTypeUpper == "DIGITALINPUT" || nodeTypeUpper == "INPUT");

        if (node->isSerEnabled() || (serCfg.enabled && (isDigitalOut || isDigitalIn))) {
            if (!explicitAddr.isEmpty() && !addedSerAddrs.contains(explicitAddr)) {
                QJsonObject co;
                co["address"] = explicitAddr;
                QString trig = node->isSerEnabled() ? node->serTrigger() : "both";
                co["trigger"] = trig;
                serChansArr.append(co);
                addedSerAddrs.insert(explicitAddr);
            }
        }
    }
    if (!serChansArr.isEmpty() || serCfg.enabled) {
        serObj["enabled"] = serCfg.enabled || !serChansArr.isEmpty();
        serObj["capacity"] = serCap;
        serObj["channels"] = serChansArr;
        root["ser"] = serObj;
    }

    // Event Recorder (Oscillography / Waveform capture)
    QJsonObject erObj;
    bool hasEventRec = eventRecCfg.enabled;
    QString trigAddr = eventRecCfg.trigger;
    QString trigEdge = eventRecCfg.triggerEdge;

    // Check if any canvas nodes are marked for Event Recorder or trigger block
    QString autoTrigAddr;
    QMap<int, QStringList> nodeLevels;
    for (NodeBase* node : nodes) {
        if (!node) continue;
        QString explicitAddr = nodeAddresses.value(node).trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = node->getProperty("address").toString().trimmed();
        if (explicitAddr.isEmpty()) explicitAddr = !node->nodeId().isEmpty() ? node->nodeId() : node->title();

        if (node->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
            hasEventRec = true;
            QString edge = node->getProperty("trigger_edge", "rising").toString().toLower();
            if (!edge.isEmpty()) trigEdge = edge;

            // Find what connects to TRIG pin of this trigger node
            for (NodeConnection* conn : connections) {
                if (!conn || !conn->startPin() || !conn->endPin()) continue;
                NodePin* inPin = (conn->startPin()->pinType() == PinType::Input) ? conn->startPin() : conn->endPin();
                NodePin* outPin = (conn->startPin()->pinType() == PinType::Output) ? conn->startPin() : conn->endPin();
                if (inPin && inPin->parentItem() == node) {
                    NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
                    if (srcNode) {
                        QString srcAddr = nodeAddresses.value(srcNode).trimmed();
                        if (srcAddr.isEmpty()) srcAddr = srcNode->getProperty("address").toString().trimmed();
                        if (srcAddr.isEmpty()) srcAddr = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
                        if (!srcAddr.isEmpty()) {
                            autoTrigAddr = srcAddr;
                            break;
                        }
                    }
                }
            }
            if (autoTrigAddr.isEmpty()) {
                autoTrigAddr = explicitAddr;
            }
        } else if (node->isEventRecTrigger() && autoTrigAddr.isEmpty()) {
            autoTrigAddr = explicitAddr;
            hasEventRec = true;
        }

        if (node->isEventRecEnabled()) {
            for (int l : node->eventRecLevels()) {
                nodeLevels[l].append(explicitAddr);
            }
            hasEventRec = true;
        }
    }
    if (!autoTrigAddr.isEmpty()) {
        trigAddr = autoTrigAddr;
    }

    if (hasEventRec) {
        erObj["enabled"] = true;
        if (!trigAddr.isEmpty()) {
            erObj["trigger"] = trigAddr;
            erObj["trigger_source"] = trigAddr;
        }
        erObj["trigger_edge"] = !trigEdge.isEmpty() ? trigEdge : "rising";

        QJsonArray lvlsArr;
        if (!eventRecCfg.levels.isEmpty()) {
            for (const auto& lvl : eventRecCfg.levels) {
                if (!lvl.enabled) continue;
                QJsonObject lo;
                lo["rate_div"] = lvl.rateDiv;
                lo["length"] = lvl.length;
                lo["pre_trigger"] = lvl.preTrigger;
                QJsonArray regArr;
                QSet<QString> regSet;
                for (const QString& r : lvl.registers) {
                    if (!regSet.contains(r)) {
                        regArr.append(r);
                        regSet.insert(r);
                    }
                }
                for (const QString& r : nodeLevels.value(lvl.levelId)) {
                    if (!regSet.contains(r)) {
                        regArr.append(r);
                        regSet.insert(r);
                    }
                }
                lo["registers"] = regArr;
                lvlsArr.append(lo);
            }
        } else if (!nodeLevels.isEmpty()) {
            for (auto it = nodeLevels.begin(); it != nodeLevels.end(); ++it) {
                QJsonObject lo;
                lo["rate_div"] = (it.key() == 1) ? 1 : (it.key() == 2 ? 4 : 8);
                lo["length"] = 32;
                lo["pre_trigger"] = 8;
                QJsonArray regArr;
                for (const QString& r : it.value()) regArr.append(r);
                lo["registers"] = regArr;
                lvlsArr.append(lo);
            }
        }
        if (!lvlsArr.isEmpty()) {
            erObj["levels"] = lvlsArr;
            root["event_recorder"] = erObj;
        }
    }

    root["elements"] = elementsArray;
    root["nets"] = netsArray;
    QJsonDocument doc(root);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}

CompileResult CircuitCompiler::compile(const ProjectModel* project, const BoardProfile& board, int optLevel)
{
    if (!project) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Project model is null.";
        return res;
    }

    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;
    for (NodeGraph* g : project->graphs()) {
        if (g) {
            allNodes.append(g->nodes());
            allConnections.append(g->connections());
        }
    }

    Options opts;
    opts.optLevel = optLevel;
    opts.emitChunkedContainer = project->emitChunkedContainer();
    opts.simplifyBoolean = project->simplifyBoolean();
    opts.fuseInstructions = project->fuseInstructions();
    opts.enableMultiRate = project->enableMultiRate();
    opts.rateMedDiv = project->rateMedDiv();
    opts.rateSlowDiv = project->rateSlowDiv();
    opts.signBinary = project->signBinary();
    opts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();

    return compile(allNodes, allConnections, board, optLevel, project->pinAliases(), {}, project->scanRateHz(), project->safetyMarginPct(), project->eventRecorderConfig(), project->serConfig(), project, &opts);
}

CompileResult CircuitCompiler::compile(const NodeGraph* graph, const BoardProfile& board, int optLevel, int scanRateHz, int safetyMarginPct)
{
    if (!graph) {
        CompileResult res;
        res.success = false;
        res.errorMessage = "Node graph is null.";
        return res;
    }
    return compile(graph->nodes(), graph->connections(), board, optLevel, {}, {}, scanRateHz, safetyMarginPct);
}

bool CircuitCompiler::validateScopeAliases(const QList<NodeBase*>& scopeNodes,
                                           const QString& scopeName,
                                           const QMap<QString, QString>& pinAliases,
                                           QString& errorMessage)
{
    QMap<QString, QString> pinAliasToAddr;
    for (auto it = pinAliases.begin(); it != pinAliases.end(); ++it) {
        QString addr = it.key().trimmed();
        QString al = it.value().trimmed();
        if (al.isEmpty()) continue;
        QString upperAl = al.toUpper();
        QString normAddr = BoardProfile::normalizeAddressKey(addr).toUpper();
        if (pinAliasToAddr.contains(upperAl) && pinAliasToAddr.value(upperAl) != normAddr) {
            errorMessage = QString("Duplicate Alias Error: Alias '%1' is assigned to both '%2' and '%3' in scope '%4'.")
                               .arg(al, pinAliasToAddr.value(upperAl), normAddr, scopeName);
            return false;
        }
        pinAliasToAddr.insert(upperAl, normAddr);
    }

    QMap<QString, QString> seenNodeAliases;
    for (NodeBase* node : scopeNodes) {
        if (!node) continue;
        QString typeUpper = node->nodeType().toUpper();
        if (typeUpper == "REGION" || typeUpper == "MODULE" ||
            typeUpper == "PORTINPUT" || typeUpper == "PORTOUTPUT" ||
            qobject_cast<ModuleNode*>(node) != nullptr ||
            qobject_cast<PortInputNode*>(node) != nullptr ||
            qobject_cast<PortOutputNode*>(node) != nullptr) {
            continue;
        }

        bool isRegister = (typeUpper == "BOOLREGISTER" || typeUpper == "INTREGISTER" ||
                           typeUpper == "FLOATREGISTER" || typeUpper == "COMPLEXREGISTER");
        bool isIoNode = (typeUpper == "DIGITALINPUT" || typeUpper == "INPUT" ||
                         typeUpper == "DIGITALOUTPUT" || typeUpper == "OUTPUT" ||
                         typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT" ||
                         typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT");

        QString al = node->getProperty("alias").toString().trimmed();
        if (isRegister && al.isEmpty()) {
            al = node->title().trimmed();
            if (al.isEmpty()) al = node->nodeId().trimmed();
        }
        if (al.isEmpty()) continue;

        QString upperAl = al.toUpper();
        QString nodeDesc = QString("%1 '%2'").arg(node->nodeType(), !node->title().isEmpty() ? node->title() : node->nodeId());

        if (seenNodeAliases.contains(upperAl)) {
            errorMessage = QString("Duplicate Alias Error: Alias '%1' is used by both %2 and %3 in scope '%4'. Elements in the same scope cannot share an alias.")
                               .arg(al, seenNodeAliases.value(upperAl), nodeDesc, scopeName);
            return false;
        }

        if (pinAliasToAddr.contains(upperAl)) {
            QString mappedPinAddr = pinAliasToAddr.value(upperAl);
            bool isHwIoAddr = mappedPinAddr.startsWith("%I") || mappedPinAddr.startsWith("%Q") ||
                              mappedPinAddr.startsWith("AIN") || mappedPinAddr.startsWith("AOUT");
            if (isHwIoAddr) {
                QString nodeHwAddr = node->getProperty("address").toString().trimmed().toUpper();
                if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGINPUT" || typeUpper == "ANALOG_INPUT")) {
                    nodeHwAddr = QString("AIN%1").arg(node->getProperty("channel").toInt());
                } else if (nodeHwAddr.isEmpty() && (typeUpper == "ANALOGOUTPUT" || typeUpper == "ANALOG_OUTPUT" || typeUpper == "AOUT")) {
                    nodeHwAddr = QString("AOUT%1").arg(node->getProperty("channel").toInt());
                }
                QString normNodeHwAddr = BoardProfile::normalizeAddressKey(nodeHwAddr).toUpper();
                if (!isIoNode || (!normNodeHwAddr.isEmpty() && normNodeHwAddr != mappedPinAddr)) {
                    errorMessage = QString("Duplicate Alias Error: Alias '%1' on %2 conflicts with pin alias for '%3' in scope '%4'.")
                                       .arg(al, nodeDesc, mappedPinAddr, scopeName);
                    return false;
                }
            }
        }

        seenNodeAliases.insert(upperAl, nodeDesc);
    }

    return true;
}

bool CircuitCompiler::elaborateModules(const QList<NodeBase*>& nodes,
                                       const QList<NodeConnection*>& connections,
                                       const ProjectModel* project,
                                       QList<NodeBase*>& outNodes,
                                       QList<NodeConnection*>& outConnections,
                                       QList<QGraphicsItem*>& allocatedObjects,
                                       QString& errorMessage,
                                       const QMap<QString, QString>& extraPinAliases)
{
    QMap<QString, QString> topPinAliases = project ? project->pinAliases() : QMap<QString, QString>{};
    for (auto it = extraPinAliases.begin(); it != extraPinAliases.end(); ++it) {
        if (!topPinAliases.contains(it.key())) {
            topPinAliases.insert(it.key(), it.value());
        }
    }

    if (!validateScopeAliases(nodes, "Project", topPinAliases, errorMessage)) {
        return false;
    }

    QSet<QString> usedAliases;
    QSet<QString> usedNodeIds;
    QSet<QString> usedPrefixes;

    for (auto it = topPinAliases.begin(); it != topPinAliases.end(); ++it) {
        QString al = it.value().trimmed();
        if (!al.isEmpty()) usedAliases.insert(al.toUpper());
    }
    for (NodeBase* n : nodes) {
        if (!n) continue;
        QString nType = n->nodeType().toUpper();
        if (nType == "MODULE" || qobject_cast<ModuleNode*>(n) != nullptr) continue;
        QString nid = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
        if (!nid.isEmpty()) usedNodeIds.insert(nid.toUpper());
        bool isReg = (nType == "BOOLREGISTER" || nType == "INTREGISTER" ||
                      nType == "FLOATREGISTER" || nType == "COMPLEXREGISTER");
        QString al = n->getProperty("alias").toString().trimmed();
        if (isReg && al.isEmpty()) {
            al = n->title().trimmed();
            if (al.isEmpty()) al = nid.trimmed();
        }
        if (!al.isEmpty()) usedAliases.insert(al.toUpper());
    }

    QList<NodeGraph*> tempGraphs;
    std::function<bool(const QList<NodeBase*>&, const QList<NodeConnection*>&, QSet<QString>&, int, QList<NodeBase*>&, QList<NodeConnection*>&)> expandRecursive;

    expandRecursive = [&](const QList<NodeBase*>& inNodes,
                          const QList<NodeConnection*>& inConnections,
                          QSet<QString>& activeModuleIds,
                          int depth,
                          QList<NodeBase*>& flatNodes,
                          QList<NodeConnection*>& flatConnections) -> bool {
        if (depth > 32) {
            errorMessage = "Maximum module nesting depth exceeded (potential circular reference).";
            return false;
        }

        bool hasModule = false;
        for (NodeBase* n : inNodes) {
            if (n && (qobject_cast<ModuleNode*>(n) || n->nodeType().compare("Module", Qt::CaseInsensitive) == 0)) {
                hasModule = true;
                break;
            }
        }

        if (!hasModule) {
            flatNodes = inNodes;
            flatConnections = inConnections;
            return true;
        }

        QList<NodeBase*> stepNodes = inNodes;
        QList<NodeConnection*> stepConnections = inConnections;

        for (int i = 0; i < stepNodes.size(); ++i) {
            NodeBase* cand = stepNodes[i];
            ModuleNode* modNode = qobject_cast<ModuleNode*>(cand);
            if (!modNode && cand && cand->nodeType().compare("Module", Qt::CaseInsensitive) == 0) {
                modNode = dynamic_cast<ModuleNode*>(cand);
            }
            if (!modNode) continue;

            ModuleDefinition* def = modNode->definition();
            if (!def && project && !modNode->referencedModuleId().isEmpty()) {
                def = project->getModule(modNode->referencedModuleId());
            }
            if (!def) {
                errorMessage = QString("Module instance '%1' is missing its module definition.").arg(modNode->title());
                return false;
            }

            if (activeModuleIds.contains(def->moduleId())) {
                errorMessage = QString("Circular module dependency detected involving module '%1'.").arg(def->moduleName());
                return false;
            }

            activeModuleIds.insert(def->moduleId());

            NodeGraph* modGraph = def->graph();
            NodeGraph* tempGraph = nullptr;
            if (!modGraph) {
                tempGraph = new NodeGraph(def->moduleName());
                tempGraphs.append(tempGraph);
                JsonSerializer serializer;
                serializer.deserializeGraph(tempGraph, def->internalGraph());
                modGraph = tempGraph;
            }

            if (!validateScopeAliases(modGraph->nodes(), QString("Module '%1'").arg(def->moduleName()), {}, errorMessage)) {
                activeModuleIds.remove(def->moduleId());
                return false;
            }

            QString modAlias = modNode->getProperty("alias").toString().trimmed();
            QString basePrefix;
            if (!modAlias.isEmpty()) {
                basePrefix = modAlias;
            } else if (!modNode->nodeId().isEmpty()) {
                basePrefix = modNode->nodeId();
            } else {
                basePrefix = modNode->title().trimmed().replace(' ', '_');
            }
            if (basePrefix.isEmpty()) basePrefix = "M";
            QString prefix = basePrefix;
            int prefixIdx = 2;
            while (usedPrefixes.contains(prefix.toUpper())) {
                prefix = QString("%1_%2").arg(basePrefix).arg(prefixIdx++);
            }
            usedPrefixes.insert(prefix.toUpper());

            QMap<NodeBase*, NodeBase*> internalToCloned;
            QList<NodeBase*> clonedNonPortNodes;

            for (NodeBase* intNode : modGraph->nodes()) {
                if (!intNode) continue;
                bool isPort = (qobject_cast<PortInputNode*>(intNode) != nullptr) ||
                              (qobject_cast<PortOutputNode*>(intNode) != nullptr) ||
                              (intNode->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0) ||
                              (intNode->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0);
                if (isPort) continue;

                JsonSerializer ser;
                QJsonObject nodeObj = ser.serializeNode(intNode);
                QString origId = intNode->nodeId().isEmpty() ? intNode->title() : intNode->nodeId();
                QString namespacedId = prefix + "__" + origId;
                int idIdx = 2;
                while (usedNodeIds.contains(namespacedId.toUpper())) {
                    namespacedId = QString("%1__%2_%3").arg(prefix, origId).arg(idIdx++);
                }
                usedNodeIds.insert(namespacedId.toUpper());
                nodeObj["id"] = namespacedId;
                nodeObj["title"] = namespacedId;

                QString intTypeUpper = intNode->nodeType().toUpper();
                bool isRegNode = (intTypeUpper == "BOOLREGISTER" || intTypeUpper == "INTREGISTER" ||
                                  intTypeUpper == "FLOATREGISTER" || intTypeUpper == "COMPLEXREGISTER");
                bool isInnerModule = (qobject_cast<ModuleNode*>(intNode) != nullptr) ||
                                     (intTypeUpper == "MODULE");

                if (isInnerModule && !modAlias.isEmpty()) {
                    QString innerAlias = intNode->getProperty("alias").toString().trimmed();
                    QString nestedModAlias = !innerAlias.isEmpty()
                        ? QString("%1_%2").arg(modAlias, innerAlias)
                        : modAlias;
                    QJsonObject propsObj = nodeObj["properties"].toObject();
                    propsObj["alias"] = nestedModAlias;
                    nodeObj["properties"] = propsObj;
                }

                QString origAlias = intNode->getProperty("alias").toString().trimmed();
                if (isRegNode && origAlias.isEmpty()) {
                    origAlias = intNode->title().trimmed();
                    if (origAlias.isEmpty()) origAlias = origId.trimmed();
                }

                QString synthAlias;
                if (!origAlias.isEmpty() && !isInnerModule) {
                    if (!modAlias.isEmpty()) {
                        QString candidate = QString("%1_%2").arg(modAlias, origAlias);
                        bool keepShort = (origAlias.length() <= 7);
                        if (keepShort && candidate.length() > 7) {
                            int maxMod = qMax(1, 6 - static_cast<int>(origAlias.length()));
                            if (origAlias.length() < 6) {
                                QString shortCand = QString("%1_%2").arg(modAlias.left(maxMod), origAlias);
                                if (!usedAliases.contains(shortCand.toUpper()) && !usedNodeIds.contains(shortCand.toUpper())) {
                                    candidate = shortCand;
                                } else {
                                    candidate = candidate.left(7);
                                }
                            } else {
                                candidate = candidate.left(7);
                            }
                        }

                        if (!usedAliases.contains(candidate.toUpper()) && !usedNodeIds.contains(candidate.toUpper())) {
                            synthAlias = candidate;
                        } else {
                            bool keepShortCand = keepShort || (candidate.length() <= 7);
                            for (int sfx = 1; ; ++sfx) {
                                QString suffixStr = QString("_%1").arg(sfx);
                                QString sfxCand;
                                if (keepShortCand) {
                                    int maxBase = qMax(1, 7 - static_cast<int>(suffixStr.length()));
                                    sfxCand = candidate.left(maxBase) + suffixStr;
                                } else {
                                    sfxCand = candidate + suffixStr;
                                }
                                if (!usedAliases.contains(sfxCand.toUpper()) && !usedNodeIds.contains(sfxCand.toUpper())) {
                                    synthAlias = sfxCand;
                                    break;
                                }
                            }
                        }
                    } else {
                        if (!usedAliases.contains(origAlias.toUpper())) {
                            synthAlias = origAlias;
                        } else {
                            bool keepShort = (origAlias.length() <= 7);
                            for (int sfx = 1; ; ++sfx) {
                                QString suffixStr = QString("_%1").arg(sfx);
                                QString candidate;
                                if (keepShort) {
                                    int maxBase = qMax(1, 7 - static_cast<int>(suffixStr.length()));
                                    candidate = origAlias.left(maxBase) + suffixStr;
                                } else {
                                    candidate = origAlias + suffixStr;
                                }
                                if (!usedAliases.contains(candidate.toUpper()) && !usedNodeIds.contains(candidate.toUpper())) {
                                    synthAlias = candidate;
                                    break;
                                }
                            }
                        }
                    }
                    usedAliases.insert(synthAlias.toUpper());
                    QJsonObject propsObj = nodeObj["properties"].toObject();
                    propsObj["alias"] = synthAlias;
                    nodeObj["properties"] = propsObj;
                    nodeObj["title"] = synthAlias;
                }

                NodeBase* clonedNode = ser.deserializeNode(nodeObj);
                if (!clonedNode) {
                    errorMessage = QString("Failed to instantiate internal node '%1' in module '%2'.").arg(origId, def->moduleName());
                    activeModuleIds.remove(def->moduleId());
                    return false;
                }
                if (!synthAlias.isEmpty()) {
                    clonedNode->setProperty("alias", synthAlias);
                    clonedNode->setTitle(synthAlias);
                }
                if (isInnerModule && !modAlias.isEmpty()) {
                    QString innerAlias = intNode->getProperty("alias").toString().trimmed();
                    QString nestedModAlias = !innerAlias.isEmpty()
                        ? QString("%1_%2").arg(modAlias, innerAlias)
                        : modAlias;
                    clonedNode->setProperty("alias", nestedModAlias);
                    if (auto* modCloned = qobject_cast<ModuleNode*>(clonedNode)) {
                        modCloned->setAlias(nestedModAlias);
                    }
                }
                clonedNode->setPropertyVariableBindings(intNode->propertyVariableBindings());
                allocatedObjects.append(clonedNode);
                internalToCloned[intNode] = clonedNode;
                clonedNonPortNodes.append(clonedNode);
            }

            // Apply module parameters and instance overrides to cloned nodes
            QVariantMap effectiveParams;
            for (VariableDefinition* p : def->parameters()) {
                if (p) effectiveParams[p->name()] = p->defaultValue();
            }
            const QVariantMap& overrides = modNode->instanceOverrides();
            for (auto it = overrides.begin(); it != overrides.end(); ++it) {
                effectiveParams[it.key()] = it.value();
            }
            // Check if modNode has variables assigned to module parameters
            const auto nodeBindings = modNode->propertyVariableBindings();
            for (auto it = nodeBindings.begin(); it != nodeBindings.end(); ++it) {
                QString paramName = it.key();
                QString varName = it.value();
                QVariant resolved;
                if (VariableManager::instance()) {
                    VariableDefinition* vd = VariableManager::instance()->getVariableByName(varName);
                    if (vd) {
                        resolved = vd->currentValue().isValid() ? vd->currentValue() : vd->defaultValue();
                    } else {
                        resolved = VariableManager::instance()->resolveVariableValue(varName);
                    }
                }
                if (resolved.isValid()) {
                    effectiveParams[paramName] = resolved;
                }
            }

            // Combine effective parameters and instance-evaluated variables
            QMap<QString, QVariant> instanceResolvedVars;
            for (auto it = effectiveParams.begin(); it != effectiveParams.end(); ++it) {
                instanceResolvedVars[it.key()] = it.value();
            }

            if (VariableManager::instance()) {
                auto evalResults = VariableManager::instance()->evaluateModuleInstanceVariables(
                    def->moduleId(), effectiveParams);
                for (auto it = evalResults.begin(); it != evalResults.end(); ++it) {
                    if (it.value().isValid) {
                        instanceResolvedVars[it.key()] = it.value().numericValue;
                    }
                }
            }

            if (!instanceResolvedVars.isEmpty()) {
                for (auto it = internalToCloned.begin(); it != internalToCloned.end(); ++it) {
                    NodeBase* intNode = it.key();
                    NodeBase* clonedNode = it.value();
                    if (!intNode || !clonedNode) continue;

                    // Check bound property variables from template internal node
                    const auto bindings = intNode->propertyVariableBindings();
                    for (auto bIt = bindings.begin(); bIt != bindings.end(); ++bIt) {
                        const QString& propName = bIt.key();
                        const QString& varName = bIt.value();
                        if (instanceResolvedVars.contains(varName)) {
                            clonedNode->clearPropertyVariable(propName);
                            clonedNode->setProperty(propName, instanceResolvedVars.value(varName));
                            clonedNode->syncConfiguration();
                        }
                    }
                    // Also check direct properties that match parameter or variable names
                    for (auto pIt = instanceResolvedVars.begin(); pIt != instanceResolvedVars.end(); ++pIt) {
                        if (clonedNode->properties().contains(pIt.key())) {
                            clonedNode->setProperty(pIt.key(), pIt.value());
                            clonedNode->syncConfiguration();
                        }
                    }

                    if (clonedNode->nodeType() == "CODE_BLOCK") {
                        QVariantMap cbVars;
                        if (VariableManager::instance()) {
                            for (VariableDefinition* vd : VariableManager::instance()->getVariablesForScope(VariableScope::Project)) {
                                if (vd && !vd->name().isEmpty()) {
                                    cbVars[vd->name()] = VariableManager::instance()->resolveVariableValue(vd->name());
                                }
                            }
                        }
                        for (auto pIt = instanceResolvedVars.begin(); pIt != instanceResolvedVars.end(); ++pIt) {
                            cbVars[pIt.key()] = pIt.value();
                        }
                        clonedNode->setProperty("_scoped_variables", cbVars);
                    }
                }
            }

            QList<NodeConnection*> clonedInternalConns;

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (!startNode || !endNode) continue;

                if (internalToCloned.contains(startNode) && internalToCloned.contains(endNode)) {
                    NodeBase* cStart = internalToCloned[startNode];
                    NodeBase* cEnd = internalToCloned[endNode];
                    NodePin* pStart = cStart->getPinByName(intConn->startPin()->name(), PinType::Output);
                    NodePin* pEnd = cEnd->getPinByName(intConn->endPin()->name(), PinType::Input);
                    if (pStart && pEnd) {
                        NodeConnection* cConn = new NodeConnection(pStart, pEnd);
                        allocatedObjects.append(cConn);
                        clonedInternalConns.append(cConn);
                    }
                }
            }

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                if (!startNode) continue;
                bool isPortIn = (qobject_cast<PortInputNode*>(startNode) != nullptr) ||
                                (startNode->nodeType().compare("PortInput", Qt::CaseInsensitive) == 0);
                if (!isPortIn) continue;

                QString portName = startNode->getProperty("port_name").toString().trimmed();
                if (portName.isEmpty()) portName = startNode->title().trimmed();

                NodePin* modInputPin = modNode->getPinByName(portName, PinType::Input);
                if (!modInputPin) {
                    for (NodePin* ip : modNode->inputPins()) {
                        if (ip && ip->name().compare(portName, Qt::CaseInsensitive) == 0) {
                            modInputPin = ip;
                            break;
                        }
                    }
                }

                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (modInputPin && endNode && internalToCloned.contains(endNode)) {
                    NodeBase* cEnd = internalToCloned[endNode];
                    NodePin* cEndPin = cEnd->getPinByName(intConn->endPin()->name(), PinType::Input);
                    if (cEndPin) {
                        for (NodeConnection* extConn : stepConnections) {
                            if (extConn && extConn->endPin() == modInputPin && extConn->startPin()) {
                                NodeConnection* bridged = new NodeConnection(extConn->startPin(), cEndPin);
                                allocatedObjects.append(bridged);
                                clonedInternalConns.append(bridged);
                            }
                        }
                    }
                }
            }

            for (NodeConnection* intConn : modGraph->connections()) {
                if (!intConn || !intConn->startPin() || !intConn->endPin()) continue;
                NodeBase* endNode = dynamic_cast<NodeBase*>(intConn->endPin()->parentItem());
                if (!endNode) continue;
                bool isPortOut = (qobject_cast<PortOutputNode*>(endNode) != nullptr) ||
                                 (endNode->nodeType().compare("PortOutput", Qt::CaseInsensitive) == 0);
                if (!isPortOut) continue;

                QString portName = endNode->getProperty("port_name").toString().trimmed();
                if (portName.isEmpty()) portName = endNode->title().trimmed();

                NodePin* modOutputPin = modNode->getPinByName(portName, PinType::Output);
                if (!modOutputPin) {
                    for (NodePin* op : modNode->outputPins()) {
                        if (op && op->name().compare(portName, Qt::CaseInsensitive) == 0) {
                            modOutputPin = op;
                            break;
                        }
                    }
                }

                NodeBase* startNode = dynamic_cast<NodeBase*>(intConn->startPin()->parentItem());
                if (modOutputPin && startNode && internalToCloned.contains(startNode)) {
                    NodeBase* cStart = internalToCloned[startNode];
                    NodePin* cStartPin = cStart->getPinByName(intConn->startPin()->name(), PinType::Output);
                    if (cStartPin) {
                        for (NodeConnection* extConn : stepConnections) {
                            if (extConn && extConn->startPin() == modOutputPin && extConn->endPin()) {
                                NodeConnection* bridged = new NodeConnection(cStartPin, extConn->endPin());
                                allocatedObjects.append(bridged);
                                clonedInternalConns.append(bridged);
                            }
                        }
                    }
                }
            }

            stepNodes.removeAll(modNode);
            QList<NodeConnection*> remainingConns;
            for (NodeConnection* conn : stepConnections) {
                if (!conn || !conn->startPin() || !conn->endPin()) continue;
                NodeBase* s = dynamic_cast<NodeBase*>(conn->startPin()->parentItem());
                NodeBase* e = dynamic_cast<NodeBase*>(conn->endPin()->parentItem());
                if (s == modNode || e == modNode) continue;
                remainingConns.append(conn);
            }
            stepConnections = remainingConns;

            stepNodes.append(clonedNonPortNodes);
            stepConnections.append(clonedInternalConns);

            activeModuleIds.remove(def->moduleId());
            break;
        }

        return expandRecursive(stepNodes, stepConnections, activeModuleIds, depth + 1, flatNodes, flatConnections);
    };

    QSet<QString> activeModuleIds;
    bool success = expandRecursive(nodes, connections, activeModuleIds, 0, outNodes, outConnections);
    qDeleteAll(tempGraphs);
    return success;
}

CompileResult CircuitCompiler::compile(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections, const BoardProfile& board, int optLevel, const QMap<QString, QString>& aliases, const QMap<QString, QVariant>& variables, int scanRateHz, int safetyMarginPct, const EventRecorderConfig& eventRecCfg, const SerConfig& serCfg, const ProjectModel* project, const Options* customOptions)
{
    QString scopeAliasErr;
    if (!validateScopeAliases(nodes, "Project", aliases, scopeAliasErr)) {
        CompileResult res;
        res.success = false;
        res.errorMessage = scopeAliasErr;
        return res;
    }

    QList<NodeBase*> effectiveNodes = nodes;
    QList<NodeConnection*> effectiveConnections = connections;
    QList<QGraphicsItem*> allocatedObjects;

    bool hasModules = false;
    for (NodeBase* n : nodes) {
        if (n && (qobject_cast<ModuleNode*>(n) || n->nodeType().compare("Module", Qt::CaseInsensitive) == 0)) {
            hasModules = true;
            break;
        }
    }

    auto cleanupAllocated = [&allocatedObjects]() {
        QList<NodeConnection*> connsToDelete;
        QList<QGraphicsItem*> otherToDelete;
        for (auto* item : allocatedObjects) {
            if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
                connsToDelete.append(conn);
            } else if (item) {
                otherToDelete.append(item);
            }
        }
        for (auto* c : connsToDelete) delete c;
        for (auto* n : otherToDelete) delete n;
        allocatedObjects.clear();
    };

    if (hasModules) {
        QString elabError;
        if (!elaborateModules(nodes, connections, project, effectiveNodes, effectiveConnections, allocatedObjects, elabError, aliases)) {
            CompileResult res;
            res.success = false;
            res.errorMessage = elabError.startsWith("Duplicate Alias Error") ? elabError : QString("Module elaboration failed: %1").arg(elabError);
            cleanupAllocated();
            return res;
        }
    }

    QString circuitJson = graphToJson(effectiveNodes, effectiveConnections, board, "LogicElements_Project", aliases, variables, scanRateHz, safetyMarginPct, eventRecCfg, serCfg);

    QJsonObject boardJsonObj = board.toJson();
    QJsonArray customNodesArr = boardJsonObj.value("custom_nodes").toArray();
    QSet<QString> existingCustomTypes;
    for (const auto& cnVal : customNodesArr) {
        existingCustomTypes.insert(cnVal.toObject().value("type_id").toString());
    }
    for (NodeBase* node : effectiveNodes) {
        if (!node) continue;
        const CustomNodeDefinition* customDef = nullptr;
        CustomNodeDefinition localDef;
        if (auto* cnode = qobject_cast<CustomNode*>(node)) {
            localDef = cnode->definition();
            customDef = &localDef;
        } else if (board.hasCustomNode(node->nodeType())) {
            customDef = board.findCustomNode(node->nodeType());
        } else if (NodeFactory::instance()->isCustomNodeType(node->nodeType())) {
            localDef = NodeFactory::instance()->getCustomNodeDefinition(node->nodeType());
            customDef = &localDef;
        }
        if (customDef && !existingCustomTypes.contains(customDef->typeId)) {
            customNodesArr.append(customDef->toJson());
            existingCustomTypes.insert(customDef->typeId);
        }
    }
    if (!customNodesArr.isEmpty()) {
        boardJsonObj["custom_nodes"] = customNodesArr;
    }
    QString boardJson = QString::fromUtf8(QJsonDocument(boardJsonObj).toJson(QJsonDocument::Compact));

    Options localOpts;
    const Options* optsToUse = customOptions;
    if (!optsToUse && project) {
        localOpts.optLevel = optLevel;
        localOpts.emitChunkedContainer = project->emitChunkedContainer();
        localOpts.simplifyBoolean = project->simplifyBoolean();
        localOpts.fuseInstructions = project->fuseInstructions();
        localOpts.enableMultiRate = project->enableMultiRate();
        localOpts.rateMedDiv = project->rateMedDiv();
        localOpts.rateSlowDiv = project->rateSlowDiv();
        localOpts.signBinary = project->signBinary();
        localOpts.ed25519SecretKeyHex = project->ed25519SecretKeyHex();
        optsToUse = &localOpts;
    }

    CompileResult result = compileJson(circuitJson, boardJson, optLevel, optsToUse);
    cleanupAllocated();
    return result;
}

CompileResult CircuitCompiler::compileJson(const QString& circuitJson, const QString& boardProfileJson, int optLevel, const Options* customOptions)
{
    CompileResult result;
    le_compile_result_t res;
    QByteArray cBytes = circuitJson.toUtf8();
    QByteArray bBytes = boardProfileJson.toUtf8();

    le_compiler_options_t options = le_compiler_options_init(static_cast<le_opt_level_t>(optLevel));
    if (customOptions) {
        options.emit_chunked_container = customOptions->emitChunkedContainer ? 1 : 0;
        options.simplify_boolean = customOptions->simplifyBoolean ? 1 : 0;
        options.fuse_instructions = customOptions->fuseInstructions ? 1 : 0;
        options.enable_multi_rate = customOptions->enableMultiRate ? 1 : 0;
        options.rate_med_div = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        options.rate_slow_div = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

    int rc = le_compile_json_ex(
        cBytes.constData(),
        bBytes.isEmpty() ? nullptr : bBytes.constData(),
        &options,
        &res
    );

    result.success = (rc == 0 && res.success == 1);
    if (res.error_message) {
        result.errorMessage = QString::fromUtf8(res.error_message);
    }
    if (res.warnings) {
        result.warnings = QString::fromUtf8(res.warnings).split('\n', Qt::SkipEmptyParts);
    }
    if (res.binary_data && res.binary_size > 0) {
        result.binaryData = QByteArray(reinterpret_cast<const char*>(res.binary_data), static_cast<int>(res.binary_size));
    }
    if (res.c_header_code) {
        result.cHeaderCode = QString::fromUtf8(res.c_header_code);
    }
    if (res.disassembly_text) {
        result.disassemblyText = QString::fromUtf8(res.disassembly_text);
    }
    if (res.json_circuit) {
        result.jsonCircuit = QString::fromUtf8(res.json_circuit);
    }

    if (result.binaryData.size() >= 4) {
        uint32_t magic = 0;
        memcpy(&magic, result.binaryData.constData(), 4);
        result.isChunkedContainer = (magic == 0x4C454232); // ASCII "LEB2"
    }

    if (customOptions && customOptions->signBinary && !customOptions->ed25519SecretKeyHex.trimmed().isEmpty() && result.binaryData.size() > 0) {
        QByteArray sk = QByteArray::fromHex(customOptions->ed25519SecretKeyHex.trimmed().toLatin1());
        if (sk.size() == 64) {
            QByteArray signedBuf;
            signedBuf.resize(result.binaryData.size() + 512);
            size_t outSize = 0;
            int sRc = le_compiler_sign_container(
                reinterpret_cast<const uint8_t*>(result.binaryData.constData()),
                static_cast<size_t>(result.binaryData.size()),
                reinterpret_cast<const uint8_t*>(sk.constData()),
                reinterpret_cast<uint8_t*>(signedBuf.data()),
                static_cast<size_t>(signedBuf.size()),
                &outSize
            );
            if (sRc == 0 && outSize > 0) {
                signedBuf.resize(static_cast<int>(outSize));
                result.binaryData = signedBuf;
                result.isSigned = true;
                if (sk.size() >= 32) {
                    result.signatureHex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(sk.constData() + 32), 32).toHex());
                }
                result.disassemblyText = disassemble(result.binaryData, res.user_bool_count, res.user_float_count, res.user_int_count, boardProfileJson);
            }
        }
    }

    if (customOptions && customOptions->enableMultiRate) {
        result.multiRateEnabled = true;
        result.rateMedDiv = customOptions->rateMedDiv > 0 ? customOptions->rateMedDiv : 48;
        result.rateSlowDiv = customOptions->rateSlowDiv > 0 ? customOptions->rateSlowDiv : 480;
    }

    result.instructionCount = res.instruction_count;
    result.dinCount = res.din_count;
    result.doutCount = res.dout_count;
    result.ainCount = res.ain_count;
    result.aoutCount = res.aout_count;
    result.boolRegCount = res.bool_reg_count;
    result.floatCount = res.float_count;
    result.complexCount = res.complex_count;
    result.intCount = res.int_count;
    result.timerCount = res.timer_count;
    result.counterCount = res.counter_count;
    result.aliasCount = res.alias_count;
    result.crc32 = res.crc32;
    result.userBoolCount = res.user_bool_count;
    result.tempBoolCount = res.temp_bool_count;
    result.userFloatCount = res.user_float_count;
    result.tempFloatCount = res.temp_float_count;
    result.userComplexCount = res.user_complex_count;
    result.tempComplexCount = res.temp_complex_count;
    result.userIntCount = res.user_int_count;
    result.tempIntCount = res.temp_int_count;
    result.eliminatedInstructions = res.eliminated_instructions;
    result.eliminatedRegisters = res.eliminated_registers;

    result.abstractCycles = res.abstract_cycles;
    result.estimatedExecUs = res.estimated_exec_us;
    QJsonDocument cDoc = QJsonDocument::fromJson(cBytes);
    if (!cDoc.isNull() && cDoc.isObject()) {
        result.scanRateHz = cDoc.object().value("scan_rate_hz").toInt(0);
        result.safetyMarginPct = cDoc.object().value("safety_margin_pct").toInt(150);
    }

    result.registerArenaBytes = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(result.dinCount),
        static_cast<quint16>(result.doutCount),
        static_cast<quint16>(result.boolRegCount),
        static_cast<quint16>(result.floatCount),
        static_cast<quint16>(result.intCount),
        static_cast<quint16>(result.complexCount),
        static_cast<quint16>(result.ainCount),
        static_cast<quint16>(result.aoutCount)
    );
    if (result.binaryData.size() >= static_cast<int>(sizeof(LogicElements::BinaryHeader))) {
        const auto* hdr = reinterpret_cast<const LogicElements::BinaryHeader*>(result.binaryData.constData());
        result.stateImageBytes = hdr->state_img_len;
    }
    result.totalRamWorkspaceBytes = result.registerArenaBytes + result.stateImageBytes;

    le_compile_result_free(&res);
    return result;
}

QString CircuitCompiler::disassemble(const QByteArray& lebinData, int userBoolCount, int userFloatCount, int userIntCount, const QString& boardProfileJson)
{
    char* disText = nullptr;
    char* errText = nullptr;
    QByteArray boardBytes = boardProfileJson.toUtf8();
    int rc = le_disassemble_bin(
        reinterpret_cast<const uint8_t*>(lebinData.constData()),
        static_cast<size_t>(lebinData.size()),
        userBoolCount,
        userFloatCount,
        userIntCount,
        boardBytes.isEmpty() ? nullptr : boardBytes.constData(),
        &disText,
        &errText
    );

    if (rc != 0 || !disText) {
        QString err = errText ? QString::fromUtf8(errText) : QString("Disassembly failed");
        if (errText) le_compiler_free_buffer(errText);
        return err;
    }

    QString result = QString::fromUtf8(disText);
    le_compiler_free_buffer(disText);
    return result;
}
