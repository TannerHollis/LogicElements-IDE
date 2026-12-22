#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../boards/BoardProfile.h"
#include "../styles/ThemeManager.h"
#include "DspPlotWidget.h"
#include "DspFilterDesignerDialog.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QHBoxLayout>
#include <cmath>
#include <algorithm>

using namespace LogicElements;


void PropertiesPanel::populatePidProperties(NodeBase* node)
{
    if (!node) return;
    double kp = node->getProperty("kp", 1.0).toDouble();
    double ki = node->getProperty("ki", 0.1).toDouble();
    double kd = node->getProperty("kd", 0.05).toDouble();
    double minOutput = node->getProperty("min_output", 0.0).toDouble();
    double maxOutput = node->getProperty("max_output", 100.0).toDouble();

    const double scanSec = 1.0 / m_scanRateHz; // the PID runs in every scan

    DspPlotWidget* plot = new DspPlotWidget();
    plot->setPidStepResponse(kp, ki, kd, scanSec, minOutput, maxOutput);

    auto updatePlot = [node, plot, scanSec]() {
        double kp = node->getProperty("kp", 1.0).toDouble();
        double ki = node->getProperty("ki", 0.1).toDouble();
        double kd = node->getProperty("kd", 0.05).toDouble();
            double minOutput = node->getProperty("min_output", 0.0).toDouble();
        double maxOutput = node->getProperty("max_output", 100.0).toDouble();
        plot->setPidStepResponse(kp, ki, kd, scanSec, minOutput, maxOutput);
    };

    QDoubleSpinBox* kpSpin = new QDoubleSpinBox(); kpSpin->setRange(-10000, 10000); kpSpin->setValue(kp);
    connect(kpSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("kp", v); notifyNodeChanged("kp", v); updatePlot(); }
    });
    addBoundTableRow("Kp (Proportional)", "kp", kpSpin);

    QDoubleSpinBox* kiSpin = new QDoubleSpinBox(); kiSpin->setRange(-10000, 10000); kiSpin->setValue(ki);
    connect(kiSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("ki", v); notifyNodeChanged("ki", v); updatePlot(); }
    });
    addBoundTableRow("Ki (Integral)", "ki", kiSpin);

    QDoubleSpinBox* kdSpin = new QDoubleSpinBox(); kdSpin->setRange(-10000, 10000); kdSpin->setValue(kd);
    connect(kdSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("kd", v); notifyNodeChanged("kd", v); updatePlot(); }
    });
    addBoundTableRow("Kd (Derivative)", "kd", kdSpin);

    QDoubleSpinBox* minOut = new QDoubleSpinBox(); minOut->setRange(-1000000, 1000000); minOut->setValue(minOutput);
    connect(minOut, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("min_output", v); notifyNodeChanged("min_output", v); updatePlot(); }
    });
    addBoundTableRow("Min Output", "min_output", minOut);

    QDoubleSpinBox* maxOut = new QDoubleSpinBox(); maxOut->setRange(-1000000, 1000000); maxOut->setValue(maxOutput);
    connect(maxOut, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("max_output", v); notifyNodeChanged("max_output", v); updatePlot(); }
    });
    addBoundTableRow("Max Output", "max_output", maxOut);

    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateOvercurrentProperties(NodeBase* node)
{
    if (!node) return;
    double pickup = node->getProperty("pickup", 1.0).toDouble();
    double timeDial = node->getProperty("time_dial", 1.0).toDouble();
    QString curveType = node->getProperty("curve_type", "IEC Very Inverse").toString();
    double paramA = node->getProperty("param_a", 13.5).toDouble();
    double paramB = node->getProperty("param_b", 0.0).toDouble();
    double paramP = node->getProperty("param_p", 1.0).toDouble();

    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        double pickup = node->getProperty("pickup", 1.0).toDouble();
        double timeDial = node->getProperty("time_dial", 1.0).toDouble();
        QString curveType = node->getProperty("curve_type", "IEC Very Inverse").toString();
        double paramA = node->getProperty("param_a", 13.5).toDouble();
        double paramB = node->getProperty("param_b", 0.0).toDouble();
        double paramP = node->getProperty("param_p", 1.0).toDouble();
        plot->setOvercurrentData(pickup, timeDial, curveType, paramA, paramB, paramP);
    };

    QDoubleSpinBox* pSpin = new QDoubleSpinBox(); pSpin->setRange(0.01, 10000); pSpin->setSuffix(" A"); pSpin->setValue(pickup);
    connect(pSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("pickup", v); notifyNodeChanged("pickup", v); updatePlot(); }
    });
    addBoundTableRow("Pickup Current", "pickup", pSpin, [node, updatePlot](const QVariant& v) {
        node->setProperty("pickup", v.toDouble()); updatePlot();
    });

    const bool definite = curveType.compare("Definite Time", Qt::CaseInsensitive) == 0;
    QDoubleSpinBox* tdSpin = new QDoubleSpinBox();
    tdSpin->setRange(definite ? 0.0 : 0.01, definite ? 100000.0 : 100.0);
    if (definite) {
        tdSpin->setDecimals(3);
        tdSpin->setSuffix(" s");
    }
    tdSpin->setValue(timeDial);
    connect(tdSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("time_dial", v); notifyNodeChanged("time_dial", v); updatePlot(); }
    });
    addBoundTableRow(definite ? "Delay" : "Time Dial", "time_dial", tdSpin, [node, updatePlot](const QVariant& v) {
        node->setProperty("time_dial", v.toDouble()); updatePlot();
    });

    QComboBox* cCombo = new QComboBox();
    cCombo->addItems(QStringList()
        << "IEC Standard Inverse"
        << "IEC Very Inverse"
        << "IEC Extremely Inverse"
        << "IEC Long-Time Inverse"
        << "IEC Short-Time Inverse"
        << "US Moderately Inverse"
        << "US Inverse"
        << "US Very Inverse"
        << "US Extremely Inverse"
        << "US Short-Time Inverse"
        << "IEEE Moderately Inverse"
        << "IEEE Very Inverse"
        << "IEEE Extremely Inverse"
        << "IEEE Short-Time Inverse"
        << "IEEE Long-Time Inverse"
        << "Definite Time"
        << "Custom");
    int cIdx = cCombo->findText(curveType);
    if (cIdx >= 0) cCombo->setCurrentIndex(cIdx);
    else cCombo->setCurrentText(curveType);
    connect(cCombo, &QComboBox::currentTextChanged, this, [this, node, updatePlot](const QString& c) {
        if (!m_updating) {
            node->setProperty("curve_type", c);
            notifyNodeChanged("curve_type", c);
            updatePlot();
            scheduleUpdateProperties();
        }
    });
    addTableRow("Curve Type", cCombo);

    if (curveType.compare("Custom", Qt::CaseInsensitive) == 0) {
        QDoubleSpinBox* aSpin = new QDoubleSpinBox(); aSpin->setRange(0.0001, 1000.0); aSpin->setDecimals(4); aSpin->setValue(paramA);
        connect(aSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setProperty("param_a", v); notifyNodeChanged("param_a", v); updatePlot(); }
        });
        addBoundTableRow("Curve Coeff A", "param_a", aSpin, [node, updatePlot](const QVariant& v) {
            node->setProperty("param_a", v.toDouble()); updatePlot();
        });

        QDoubleSpinBox* bSpin = new QDoubleSpinBox(); bSpin->setRange(0.0, 100.0); bSpin->setDecimals(4); bSpin->setValue(paramB);
        connect(bSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setProperty("param_b", v); notifyNodeChanged("param_b", v); updatePlot(); }
        });
        addBoundTableRow("Curve Coeff B", "param_b", bSpin, [node, updatePlot](const QVariant& v) {
            node->setProperty("param_b", v.toDouble()); updatePlot();
        });

        QDoubleSpinBox* pCoeffSpin = new QDoubleSpinBox(); pCoeffSpin->setRange(0.001, 10.0); pCoeffSpin->setDecimals(4); pCoeffSpin->setValue(paramP);
        connect(pCoeffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setProperty("param_p", v); notifyNodeChanged("param_p", v); updatePlot(); }
        });
        addBoundTableRow("Curve Exponent p", "param_p", pCoeffSpin, [node, updatePlot](const QVariant& v) {
            node->setProperty("param_p", v.toDouble()); updatePlot();
        });
    }

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateDiff87Properties(NodeBase* node)
{
    if (!node) return;
    auto* diff = qobject_cast<Diff87Node*>(node);
    int inCountVal = node->getProperty("input_count", 2).toInt();
    double o87pVal = node->getProperty("o87p", node->getProperty("pickup", 0.30)).toDouble();
    double slp1Val = node->getProperty("slp1", node->getProperty("slope1", 0.25)).toDouble();
    double irs1Val = node->getProperty("irs1", 1.50).toDouble();
    double slp2Val = node->getProperty("slp2", node->getProperty("slope2", 0.60)).toDouble();

    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        double o87pVal = node->getProperty("o87p", node->getProperty("pickup", 0.30)).toDouble();
        double slp1Val = node->getProperty("slp1", node->getProperty("slope1", 0.25)).toDouble();
        double irs1Val = node->getProperty("irs1", 1.50).toDouble();
        double slp2Val = node->getProperty("slp2", node->getProperty("slope2", 0.60)).toDouble();
        plot->setDiff87Data(o87pVal, slp1Val, slp2Val, irs1Val, node->getProperty("u87p", 0.0).toDouble(),
                            node->getProperty("slope_from").toString().compare("Zero", Qt::CaseInsensitive) == 0);
    };

    QSpinBox* inCount = new QSpinBox(); inCount->setRange(2, 30); inCount->setValue(inCountVal);
    auto applyInputCount = [node, diff](int v) {
        if (diff) {
            diff->setInputCount(v);
        } else {
            node->setProperty("input_count", v);
        }
    };
    connect(inCount, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, applyInputCount](int v) {
        if (!m_updating) {
            applyInputCount(v);
            notifyNodeChanged("input_count", v);
            scheduleUpdateProperties();
        }
    });
    addBoundTableRow("Input Count (2..30)", "input_count", inCount, [applyInputCount](const QVariant& v) {
        applyInputCount(v.toInt());
    });

    auto* morePins = new QCheckBox("Harmonics, block, currents");
    morePins->setChecked(diff && diff->hasMorePins());
    connect(morePins, &QCheckBox::toggled, this, [this, node](bool on) {
        if (m_updating) return;
        node->setProperty("more_pins", on);
        node->syncConfiguration();
        notifyNodeChanged("more_pins", on);
        scheduleUpdateProperties();
    });
    addTableRow("More Pins", morePins);

    QDoubleSpinBox* pk = new QDoubleSpinBox(); pk->setRange(0.05, 5.0); pk->setSingleStep(0.05); pk->setValue(o87pVal);
    connect(pk, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) {
            node->setProperty("o87p", v);
            node->setProperty("pickup", v);
            notifyNodeChanged("o87p", v);
            updatePlot();
        }
    });
    addBoundTableRow("Pickup (O87P pu)", "o87p", pk, [node, updatePlot](const QVariant& v) {
        node->setProperty("o87p", v.toDouble());
        node->setProperty("pickup", v.toDouble());
        updatePlot();
    });

    QDoubleSpinBox* s1 = new QDoubleSpinBox(); s1->setRange(0.0, 1.0); s1->setSingleStep(0.05); s1->setValue(slp1Val);
    connect(s1, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) {
            node->setProperty("slp1", v);
            node->setProperty("slope1", v);
            notifyNodeChanged("slp1", v);
            updatePlot();
        }
    });
    addBoundTableRow("Slope 1 (SLP1 pu)", "slp1", s1, [node, updatePlot](const QVariant& v) {
        node->setProperty("slp1", v.toDouble());
        node->setProperty("slope1", v.toDouble());
        updatePlot();
    });

    QDoubleSpinBox* irs = new QDoubleSpinBox(); irs->setRange(0.5, 10.0); irs->setSingleStep(0.1); irs->setValue(irs1Val);
    connect(irs, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) {
            node->setProperty("irs1", v);
            notifyNodeChanged("irs1", v);
            updatePlot();
        }
    });
    addBoundTableRow("Knee Point (IRS1 pu)", "irs1", irs, [node, updatePlot](const QVariant& v) {
        node->setProperty("irs1", v.toDouble());
        updatePlot();
    });

    QDoubleSpinBox* s2 = new QDoubleSpinBox(); s2->setRange(0.0, 1.5); s2->setSingleStep(0.05); s2->setValue(slp2Val);
    connect(s2, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) {
            node->setProperty("slp2", v);
            node->setProperty("slope2", v);
            notifyNodeChanged("slp2", v);
            updatePlot();
        }
    });
    addBoundTableRow("Slope 2 (SLP2 pu)", "slp2", s2, [node, updatePlot](const QVariant& v) {
        node->setProperty("slp2", v.toDouble());
        node->setProperty("slope2", v.toDouble());
        updatePlot();
    });

    addChoiceRow(node, "Slope Starts At", "slope_from", {"Pickup", "Zero"});
    addChoiceRow(node, "Restraint Current", "restraint_mode", {"Sum", "Half sum", "Average", "Largest"});
    addNumberRow(node, "Unrestrained (U87P pu)", "u87p", 0, 1000, {}, "Off");
    if (diff && diff->hasMorePins()) {
        addChoiceRow(node, "2nd and 4th Harmonic", "harmonics", {"Block", "Restrain"});
        addNumberRow(node, "2nd Harmonic Ratio", "second_ratio", 0, 10, {}, "Off");
        addNumberRow(node, "4th Harmonic Ratio", "fourth_ratio", 0, 10, {}, "Off");
        addNumberRow(node, "5th Harmonic Ratio", "fifth_ratio", 0, 10, {}, "Off");
    }
    connect(node, &NodeBase::propertyChanged, plot, updatePlot);

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateDist21Properties(NodeBase* node)
{
    if (!node) return;
    double reachVal = node->getProperty("reach", 10.0).toDouble();
    double lineAngleVal = node->getProperty("line_angle", 75.0).toDouble();
    double offsetVal = node->getProperty("offset", 0.0).toDouble();
    double offsetAngleVal = node->getProperty("offset_angle", 75.0).toDouble();
    double vThreshVal = node->getProperty("prefault_v_threshold", 0.85).toDouble();
    int dlyVal = node->getProperty("prefault_duration_ms", 50).toInt();

    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        double reachVal = node->getProperty("reach", 10.0).toDouble();
        double lineAngleVal = node->getProperty("line_angle", 75.0).toDouble();
        double offsetVal = node->getProperty("offset", 0.0).toDouble();
        double offsetAngleVal = node->getProperty("offset_angle", 75.0).toDouble();
        plot->setDist21Data(reachVal, lineAngleVal, offsetVal, offsetAngleVal);
    };

    QDoubleSpinBox* reach = new QDoubleSpinBox(); reach->setRange(0.1, 1000.0); reach->setSuffix(" Ohm"); reach->setValue(reachVal);
    connect(reach, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("reach", v); notifyNodeChanged("reach", v); updatePlot(); }
    });
    addBoundTableRow("Reach (Zone 1)", "reach", reach, [node, updatePlot](const QVariant& v) {
        node->setProperty("reach", v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* ang = new QDoubleSpinBox(); ang->setRange(0, 90); ang->setSuffix(" deg"); ang->setValue(lineAngleVal);
    connect(ang, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("line_angle", v); notifyNodeChanged("line_angle", v); updatePlot(); }
    });
    addBoundTableRow("Line Angle", "line_angle", ang, [node, updatePlot](const QVariant& v) {
        node->setProperty("line_angle", v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* off = new QDoubleSpinBox(); off->setRange(-1000.0, 1000.0); off->setSuffix(" Ohm"); off->setValue(offsetVal);
    connect(off, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("offset", v); notifyNodeChanged("offset", v); updatePlot(); }
    });
    addBoundTableRow("Offset", "offset", off, [node, updatePlot](const QVariant& v) {
        node->setProperty("offset", v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* offAng = new QDoubleSpinBox(); offAng->setRange(0, 90); offAng->setSuffix(" deg"); offAng->setValue(offsetAngleVal);
    connect(offAng, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("offset_angle", v); notifyNodeChanged("offset_angle", v); updatePlot(); }
    });
    addBoundTableRow("Offset Angle", "offset_angle", offAng, [node, updatePlot](const QVariant& v) {
        node->setProperty("offset_angle", v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* vThresh = new QDoubleSpinBox(); vThresh->setRange(0.0, 2.0); vThresh->setSingleStep(0.05); vThresh->setValue(vThreshVal);
    connect(vThresh, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setProperty("prefault_v_threshold", v); notifyNodeChanged("prefault_v_threshold", v); }
    });
    addBoundTableRow("Prefault V Thresh", "prefault_v_threshold", vThresh, [node](const QVariant& v) {
        node->setProperty("prefault_v_threshold", v.toDouble());
    });

    QSpinBox* dly = new QSpinBox(); dly->setRange(0, 10000); dly->setSuffix(" ms"); dly->setValue(dlyVal);
    connect(dly, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) { node->setProperty("prefault_duration_ms", v); notifyNodeChanged("prefault_duration_ms", v); }
    });
    addBoundTableRow("Prefault Duration", "prefault_duration_ms", dly, [node](const QVariant& v) {
        node->setProperty("prefault_duration_ms", v.toInt());
    });

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::addNumberRow(NodeBase* node, const QString& label, const QString& key, double low, double high,
                                   const QString& suffix, const QString& special, bool optional, int decimals)
{
    const QVariant value = node->getProperty(key);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(decimals); // before the range, which it rounds
    spin->setRange(low, high);
    spin->setSuffix(suffix);
    spin->setSpecialValueText(special);
    spin->setValue(value.isValid() && !value.toString().isEmpty() ? value.toDouble() : low);
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key, low, optional](double v) {
        if (m_updating) return;
        const QVariant set = optional && v <= low ? QVariant(QString()) : QVariant(v);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
    });
    addBoundTableRow(label, key, spin);
}

void PropertiesPanel::addChoiceRow(NodeBase* node, const QString& label, const QString& key, const QStringList& choices, bool changesRows)
{
    auto* combo = new QComboBox();
    combo->addItems(choices);
    combo->setCurrentIndex(qMax(0, combo->findText(node->getProperty(key).toString(), Qt::MatchFixedString)));
    connect(combo, &QComboBox::currentTextChanged, this, [this, node, key, changesRows](const QString& text) {
        if (m_updating) return;
        node->setProperty(key, text);
        notifyNodeChanged(key, text);
        if (changesRows) scheduleUpdateProperties();
    });
    addBoundTableRow(label, key, combo);
}

void PropertiesPanel::addCheckRow(NodeBase* node, const QString& label, const QString& key, const QString& text)
{
    auto* check = new QCheckBox(text);
    check->setChecked(node->getProperty(key).toBool());
    connect(check, &QCheckBox::toggled, this, [this, node, key](bool on) {
        if (m_updating) return;
        node->setProperty(key, on);
        notifyNodeChanged(key, on);
    });
    addBoundTableRow(label, key, check);
}

void PropertiesPanel::populateSpecProperties(NodeBase* node, const ElementSpec& spec)
{
    if (!node) return;
    for (const SettingSpec& s : spec.settings) {
        if (s.label.isEmpty() || (s.shown && !s.shown(*node))) continue;
        switch (s.kind) {
        case SettingSpec::Kind::Word: addSpecChoiceRow(node, s); break;
        case SettingSpec::Kind::Check: addSpecCheckRow(node, s); break;
        case SettingSpec::Kind::Text: addSpecTextRow(node, s); break;
        case SettingSpec::Kind::Number:
            if (s.decimals == 0) addWholeRow(node, s);
            else addSpecNumberRow(node, s);
            break;
        }
    }
}

void PropertiesPanel::addSpecNumberRow(NodeBase* node, const SettingSpec& setting)
{
    const QVariant value = ElementSpecs::valueOf(setting, *node);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(setting.decimals); // before the range, which it rounds
    spin->setRange(setting.low, setting.high);
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(setting.step);
    spin->setValue(value.isValid() && !value.toString().isEmpty() ? value.toDouble() : setting.value.isValid() ? setting.value.toDouble() : setting.low);
    const QString key = setting.key;
    const double low = setting.low;
    const bool optional = setting.optional;
    const auto fix = setting.fix;
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key, low, optional, fix](double v) {
        if (m_updating) return;
        QVariant set = optional && v <= low ? QVariant(QString()) : QVariant(v);
        if (fix) set = fix(set);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
    });
    addBoundTableRow(setting.label, key, spin);
}

void PropertiesPanel::addSpecTextRow(NodeBase* node, const SettingSpec& setting)
{
    auto* edit = new QLineEdit(ElementSpecs::valueOrDefault(setting, *node).toString());
    edit->setPlaceholderText(setting.special);
    const QString key = setting.key;
    connect(edit, &QLineEdit::textChanged, this, [this, node, key](const QString& text) {
        if (m_updating) return;
        node->setProperty(key, text);
        notifyNodeChanged(key, text);
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, edit);
    else addTableRow(setting.label, edit);
}

void PropertiesPanel::addSpecPlot(std::function<void(DspPlotWidget*)> draw, int height)
{
    auto* plot = new DspPlotWidget();
    draw(plot);
    // Drawn again after each change of a setting; gone with the plot when the rows are made again
    connect(this, &PropertiesPanel::propertyChanged, plot, [plot, draw]() { draw(plot); });
    addPlotTableRow(plot, height);
}

void PropertiesPanel::addSpecCheckRow(NodeBase* node, const SettingSpec& setting)
{
    auto* check = new QCheckBox(setting.checkText);
    check->setChecked(ElementSpecs::valueOrDefault(setting, *node).toBool());
    const QString key = setting.key;
    connect(check, &QCheckBox::toggled, this, [this, node, key](bool on) {
        if (m_updating) return;
        node->setProperty(key, on);
        notifyNodeChanged(key, on);
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, check, [node, key](const QVariant& v) { node->setProperty(key, v.toBool()); });
    else addTableRow(setting.label, check);
}

void PropertiesPanel::addSpecChoiceRow(NodeBase* node, const SettingSpec& setting)
{
    if (setting.choiceValues.isEmpty() && setting.bindable) {
        addChoiceRow(node, setting.label, setting.key, setting.choices, setting.changesRows);
        return;
    }
    auto* combo = new QComboBox();
    for (int i = 0; i < setting.choices.size(); ++i)
        combo->addItem(setting.choices[i], i < setting.choiceValues.size() ? setting.choiceValues[i] : QVariant(setting.choices[i]));
    const QVariant now = ElementSpecs::valueOf(setting, *node);
    int index = setting.choiceValues.isEmpty() ? combo->findText(now.toString(), Qt::MatchFixedString) : -1;
    for (int i = 0; index < 0 && i < combo->count(); ++i)
        if (combo->itemData(i).toString().compare(now.toString(), Qt::CaseInsensitive) == 0) index = i;
    combo->setCurrentIndex(qMax(0, index));
    const QString key = setting.key;
    const bool changesRows = setting.changesRows;
    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, combo, key, changesRows](int i) {
        if (m_updating || i < 0) return;
        const QVariant value = combo->itemData(i);
        node->setProperty(key, value);
        node->update();
        notifyNodeChanged(key, value);
        if (changesRows) scheduleUpdateProperties();
    });
    if (setting.bindable) addBoundTableRow(setting.label, key, combo);
    else addTableRow(setting.label, combo);
}

void PropertiesPanel::addWholeRow(NodeBase* node, const SettingSpec& setting)
{
    auto* spin = new QSpinBox();
    spin->setRange(int(setting.low), int(setting.high));
    spin->setSuffix(setting.suffix);
    spin->setSpecialValueText(setting.special);
    if (setting.step > 0.0) spin->setSingleStep(int(setting.step));
    spin->setValue(ElementSpecs::valueOrDefault(setting, *node).toInt());
    const QString key = setting.key;
    const bool changesRows = setting.changesRows;
    const auto fix = setting.fix;
    connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, key, changesRows, fix](int v) {
        if (m_updating) return;
        const QVariant set = fix ? fix(v) : QVariant(v);
        node->setProperty(key, set);
        notifyNodeChanged(key, set);
        if (changesRows) scheduleUpdateProperties();
    });
    addBoundTableRow(setting.label, key, spin);
}

void PropertiesPanel::addDistancePlot(NodeBase* node)
{
    auto* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        auto shapeOf = [node](const char* key) {
            const QString s = node->getProperty(key).toString();
            return s.compare("Quadrilateral", Qt::CaseInsensitive) == 0 ? 2 : s.compare("Both", Qt::CaseInsensitive) == 0 ? 3 : s.compare("Off", Qt::CaseInsensitive) == 0 ? 0 : 1;
        };
        DspPlotWidget::DistanceZone z;
        z.lineAngle = node->getProperty("line_angle", 84.0).toDouble();
        z.reverse = node->getProperty("direction").toString().compare("Reverse", Qt::CaseInsensitive) == 0;
        z.tilt = node->getProperty("tilt", -3.0).toDouble();
        z.shape[0] = shapeOf("shape_phase");
        z.shape[1] = shapeOf("shape_ground");
        z.reach[0] = node->getProperty("reach_phase", 6.24).toDouble();
        z.reach[1] = node->getProperty("reach_ground", 6.24).toDouble();
        z.resistance[0] = node->getProperty("resistance_phase", 6.24).toDouble();
        z.resistance[1] = node->getProperty("resistance_ground", 12.48).toDouble();
        plot->setDistanceData(z);
    };
    connect(node, &NodeBase::propertyChanged, plot, updatePlot);
    updatePlot();
    addPlotTableRow(plot, 160);
}

// Note: populatePhasorProperties(), populateFreqEstProperties(), and populatePhaseCompProperties()
// are implemented in PropertiesPanel_Phasors.cpp.
