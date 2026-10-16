#include "stdafx.h"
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

void PropertiesPanel::populateSerAndEventRecorderProperties(NodeBase* node)
{
    if (!node) return;

    bool isBoolReg = (qobject_cast<BoolRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "BOOLREGISTER");
    bool isDigitalIO = (node->nodeType().toUpper() == "DIGITALOUTPUT") || (node->nodeType().toUpper() == "OUTPUT") ||
                       (node->nodeType().toUpper() == "DIGITALINPUT") || (node->nodeType().toUpper() == "INPUT");
    bool isRegister = isBoolReg ||
                      (qobject_cast<IntRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "INTREGISTER") ||
                      (qobject_cast<FloatRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "FLOATREGISTER") ||
                      (qobject_cast<ComplexRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "COMPLEXREGISTER");

    // SER Monitoring: applicable to boolean registers and digital I/O
    if (isBoolReg || isDigitalIO) {
        QCheckBox* serCheck = new QCheckBox("Monitor in SER Buffer");
        serCheck->setChecked(node->isSerEnabled());

        QComboBox* serTriggerCombo = new QComboBox();
        serTriggerCombo->addItem("Rising Edge", "rising");
        serTriggerCombo->addItem("Falling Edge", "falling");
        serTriggerCombo->addItem("Both Edges", "both");
        QString curTrig = node->serTrigger().toLower();
        if (curTrig == "falling") serTriggerCombo->setCurrentIndex(1);
        else if (curTrig == "both") serTriggerCombo->setCurrentIndex(2);
        else serTriggerCombo->setCurrentIndex(0);
        serTriggerCombo->setEnabled(node->isSerEnabled());

        connect(serCheck, &QCheckBox::toggled, this, [this, node, serTriggerCombo](bool checked) {
            if (!m_updating && node) {
                node->setSerEnabled(checked);
                serTriggerCombo->setEnabled(checked);
                notifyNodeChanged("ser", checked);
                notifyNodeChanged("serEnabled", checked);
            }
        });

        connect(serTriggerCombo, &QComboBox::currentIndexChanged, this, [this, node, serTriggerCombo](int idx) {
            if (!m_updating && node && idx >= 0) {
                QString trig = serTriggerCombo->itemData(idx).toString();
                node->setSerTrigger(trig);
                notifyNodeChanged("serTrigger", trig);
                notifyNodeChanged("ser_trigger", trig);
            }
        });

        addTableRow("SER Monitored", serCheck);
        addTableRow("SER Edge", serTriggerCombo);
    }

    // Event Recorder (Oscillography): registers only allowed for monitored channels
    if (isRegister) {
        QWidget* recLevelsWidget = new QWidget();
        QHBoxLayout* recLevelsLayout = new QHBoxLayout(recLevelsWidget);
        recLevelsLayout->setContentsMargins(2, 2, 2, 2);
        recLevelsLayout->setSpacing(8);

        QCheckBox* l1Check = new QCheckBox("L1 (Fast)");
        l1Check->setChecked(node->isEventRecEnabledForLevel(1));
        connect(l1Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(1, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l1Check);

        QCheckBox* l2Check = new QCheckBox("L2 (Med)");
        l2Check->setChecked(node->isEventRecEnabledForLevel(2));
        connect(l2Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(2, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l2Check);

        QCheckBox* l3Check = new QCheckBox("L3 (Slow)");
        l3Check->setChecked(node->isEventRecEnabledForLevel(3));
        connect(l3Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(3, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l3Check);

        addTableRow("Event Recorder Levels", recLevelsWidget);
    }
}

void PropertiesPanel::populatePidProperties(NodeBase* node)
{
    if (!node) return;
    double kp = node->getProperty("kp", 1.0).toDouble();
    double ki = node->getProperty("ki", 0.1).toDouble();
    double kd = node->getProperty("kd", 0.05).toDouble();
    int sampleTimeMs = node->getProperty("sample_time_ms", 100).toInt();
    double minOutput = node->getProperty("min_output", 0.0).toDouble();
    double maxOutput = node->getProperty("max_output", 100.0).toDouble();

    DspPlotWidget* plot = new DspPlotWidget();
    plot->setPidStepResponse(kp, ki, kd, sampleTimeMs / 1000.0, minOutput, maxOutput);

    auto updatePlot = [node, plot]() {
        double kp = node->getProperty("kp", 1.0).toDouble();
        double ki = node->getProperty("ki", 0.1).toDouble();
        double kd = node->getProperty("kd", 0.05).toDouble();
        int sampleTimeMs = node->getProperty("sample_time_ms", 100).toInt();
        double minOutput = node->getProperty("min_output", 0.0).toDouble();
        double maxOutput = node->getProperty("max_output", 100.0).toDouble();
        plot->setPidStepResponse(kp, ki, kd, sampleTimeMs / 1000.0, minOutput, maxOutput);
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

    QSpinBox* tsSpin = new QSpinBox(); tsSpin->setRange(1, 10000); tsSpin->setSuffix(" ms"); tsSpin->setValue(sampleTimeMs);
    connect(tsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, updatePlot](int v) {
        if (!m_updating) { node->setProperty("sample_time_ms", v); notifyNodeChanged("sample_time_ms", v); updatePlot(); }
    });
    addBoundTableRow("Sample Time", "sample_time_ms", tsSpin);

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
    double resetTimeS = node->getProperty("reset_time_s", 0.0).toDouble();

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

    QDoubleSpinBox* tdSpin = new QDoubleSpinBox(); tdSpin->setRange(0.01, 100); tdSpin->setValue(timeDial);
    connect(tdSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setProperty("time_dial", v); notifyNodeChanged("time_dial", v); updatePlot(); }
    });
    addBoundTableRow("Time Dial", "time_dial", tdSpin, [node, updatePlot](const QVariant& v) {
        node->setProperty("time_dial", v.toDouble()); updatePlot();
    });

    QComboBox* cCombo = new QComboBox();
    cCombo->addItems(QStringList()
        << "IEC Standard Inverse"
        << "IEC Very Inverse"
        << "IEC Extremely Inverse"
        << "IEEE Moderately Inverse"
        << "IEEE Very Inverse"
        << "IEEE Extremely Inverse"
        << "IEEE Short-Time Inverse"
        << "IEEE Long-Time Inverse"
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

    QDoubleSpinBox* rstSpin = new QDoubleSpinBox(); rstSpin->setRange(0.0, 600.0); rstSpin->setSuffix(" s"); rstSpin->setValue(resetTimeS);
    connect(rstSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setProperty("reset_time_s", v); notifyNodeChanged("reset_time_s", v); }
    });
    addBoundTableRow("Reset Time", "reset_time_s", rstSpin, [node](const QVariant& v) {
        node->setProperty("reset_time_s", v.toDouble());
    });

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
        plot->setDiff87Data(o87pVal, slp1Val, slp2Val, irs1Val);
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

void PropertiesPanel::populatePhasorProperties(NodeBase* node)
{
    if (auto* ph1 = qobject_cast<Phasor1PNode*>(node)) {
        QSpinBox* spc = new QSpinBox();
        spc->setRange(4, 256);
        spc->setValue(ph1->samplesPerCycle());
        connect(spc, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, ph1](int v) {
            if (!m_updating) {
                ph1->setSamplesPerCycle(v);
                notifyNodeChanged("samples_per_cycle", v);
            }
        });
        addBoundTableRow("Samples Per Cycle", "samples_per_cycle", spc, [ph1](const QVariant& v) {
            ph1->setSamplesPerCycle(v.toInt());
        });

        QCheckBox* ssCheck = new QCheckBox("Self-Referenced");
        ssCheck->setChecked(ph1->selfSync());
        connect(ssCheck, &QCheckBox::toggled, this, [this, ph1](bool b) {
            if (!m_updating) {
                ph1->setSelfSync(b);
                notifyNodeChanged("self_sync", b);
            }
        });
        addBoundTableRow("Self Sync", "self_sync", ssCheck, [ph1](const QVariant& v) {
            ph1->setSelfSync(v.toBool());
        });
    } else if (auto* ph3 = qobject_cast<Phasor3PNode*>(node)) {
        QSpinBox* spc = new QSpinBox();
        spc->setRange(4, 256);
        spc->setValue(ph3->samplesPerCycle());
        connect(spc, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, ph3](int v) {
            if (!m_updating) {
                ph3->setSamplesPerCycle(v);
                notifyNodeChanged("samples_per_cycle", v);
            }
        });
        addBoundTableRow("Samples Per Cycle", "samples_per_cycle", spc, [ph3](const QVariant& v) {
            ph3->setSamplesPerCycle(v.toInt());
        });

        QCheckBox* ssCheck = new QCheckBox("Self-Referenced");
        ssCheck->setChecked(ph3->selfSync());
        connect(ssCheck, &QCheckBox::toggled, this, [this, ph3](bool b) {
            if (!m_updating) {
                ph3->setSelfSync(b);
                notifyNodeChanged("self_sync", b);
            }
        });
        addBoundTableRow("Self Sync", "self_sync", ssCheck, [ph3](const QVariant& v) {
            ph3->setSelfSync(v.toBool());
        });
    }
}

void PropertiesPanel::populateFreqEstProperties(NodeBase* node)
{
    if (!node) return;
    double nomVal = node->getProperty("nominal_freq_hz", 60.0).toDouble();
    double hystVal = node->getProperty("hysteresis", 0.05).toDouble();
    double minVal = node->getProperty("min_freq_hz", 45.0).toDouble();
    double maxVal = node->getProperty("max_freq_hz", 75.0).toDouble();
    double alphaVal = node->getProperty("filter_alpha", 0.1).toDouble();

    QDoubleSpinBox* nom = new QDoubleSpinBox(); nom->setRange(10, 1000); nom->setSuffix(" Hz"); nom->setValue(nomVal);
    connect(nom, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("nominal_freq_hz", v); notifyNodeChanged("nominal_freq_hz", v); } });
    addBoundTableRow("Nominal Freq", "nominal_freq_hz", nom);

    QDoubleSpinBox* hyst = new QDoubleSpinBox(); hyst->setRange(0.001, 10.0); hyst->setDecimals(3); hyst->setValue(hystVal);
    connect(hyst, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("hysteresis", v); notifyNodeChanged("hysteresis", v); } });
    addBoundTableRow("Hysteresis", "hysteresis", hyst);

    QDoubleSpinBox* mn = new QDoubleSpinBox(); mn->setRange(10.0, 200.0); mn->setSuffix(" Hz"); mn->setValue(minVal);
    connect(mn, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("min_freq_hz", v); notifyNodeChanged("min_freq_hz", v); } });
    addBoundTableRow("Min Freq", "min_freq_hz", mn);

    QDoubleSpinBox* mx = new QDoubleSpinBox(); mx->setRange(10.0, 500.0); mx->setSuffix(" Hz"); mx->setValue(maxVal);
    connect(mx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("max_freq_hz", v); notifyNodeChanged("max_freq_hz", v); } });
    addBoundTableRow("Max Freq", "max_freq_hz", mx);

    QDoubleSpinBox* alpha = new QDoubleSpinBox(); alpha->setRange(0.01, 1.0); alpha->setDecimals(3); alpha->setValue(alphaVal);
    connect(alpha, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("filter_alpha", v); notifyNodeChanged("filter_alpha", v); } });
    addBoundTableRow("Filter Alpha", "filter_alpha", alpha);
}

void PropertiesPanel::populatePhaseCompProperties(NodeBase* node)
{
    if (!node) return;
    int compVal = node->getProperty("compensation", 1).toInt();
    QSpinBox* compSpin = new QSpinBox();
    compSpin->setRange(1, 12);
    compSpin->setValue(compVal);
    connect(compSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("compensation", v);
            notifyNodeChanged("compensation", v);
        }
    });
    addBoundTableRow("Compensation (1..12)", "compensation", compSpin, [node](const QVariant& v) {
        node->setProperty("compensation", v.toInt());
    });
}

void PropertiesPanel::populateDspProperties(NodeBase* node)
{
    if (!node) return;

    if (auto* lpf = qobject_cast<LpfNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setLpfStepResponse(lpf->alpha(), m_scanRateHz);

        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(lpf->alpha());

        QDoubleSpinBox* fcSpin = new QDoubleSpinBox();
        fcSpin->setRange(0.1, m_scanRateHz / 2.0);
        fcSpin->setDecimals(2);
        fcSpin->setSuffix(" Hz");
        double initialFc = (-std::log(1.0 - qBound(0.0001, lpf->alpha(), 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
        fcSpin->setValue(initialFc);

        auto updateFromAlpha = [this, lpf, fcSpin, plot](double a) {
            double fc = (-std::log(1.0 - qBound(0.0001, a, 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
            fcSpin->blockSignals(true);
            fcSpin->setValue(fc);
            fcSpin->blockSignals(false);
            plot->setLpfStepResponse(a, m_scanRateHz);
        };

        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, updateFromAlpha](double v) {
            if (!m_updating) { lpf->setAlpha(v); notifyNodeChanged("alpha", v); updateFromAlpha(v); }
        });
        addBoundTableRow("Alpha (Smoothing)", "alpha", alphaSpin);

        connect(fcSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, alphaSpin, plot](double fc) {
            if (!m_updating) {
                double a = 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / m_scanRateHz);
                a = qBound(0.001, a, 1.0);
                alphaSpin->blockSignals(true);
                alphaSpin->setValue(a);
                alphaSpin->blockSignals(false);
                lpf->setAlpha(a);
                notifyNodeChanged("alpha", a);
                plot->setLpfStepResponse(a, m_scanRateHz);
            }
        });
        addBoundTableRow("Cutoff Frequency", "cutoff_hz", fcSpin, [this, lpf, alphaSpin, plot](const QVariant& v) {
            double fc = v.toDouble();
            double a = 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / m_scanRateHz);
            a = qBound(0.001, a, 1.0);
            alphaSpin->blockSignals(true);
            alphaSpin->setValue(a);
            alphaSpin->blockSignals(false);
            lpf->setAlpha(a);
            notifyNodeChanged("alpha", a);
            plot->setLpfStepResponse(a, m_scanRateHz);
        });
        addPlotTableRow(plot, 135);

    } else if (auto* biq = qobject_cast<BiquadNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setBiquadData(biq->b0(), biq->b1(), biq->b2(), biq->a1(), biq->a2(), m_scanRateHz);

        QComboBox* typeCombo = new QComboBox();
        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Notch", "Custom"});
        typeCombo->setCurrentText(biq->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, biq](const QString& text) {
            if (!m_updating) { biq->setFilterType(text); notifyNodeChanged("filter_type", text); }
        });
        addTableRow("Filter Characteristic", typeCombo);

        auto updatePlot = [this, biq, plot]() {
            plot->setBiquadData(biq->b0(), biq->b1(), biq->b2(), biq->a1(), biq->a2(), m_scanRateHz);
        };

        auto addCoeff = [&](const QString& label, const QString& prop, double val, auto setter) {
            QDoubleSpinBox* spin = new QDoubleSpinBox();
            spin->setRange(-100.0, 100.0);
            spin->setDecimals(5);
            spin->setSingleStep(0.05);
            spin->setValue(val);
            connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, biq, prop, setter, updatePlot](double v) {
                if (!m_updating) { (biq->*setter)(v); notifyNodeChanged(prop, v); updatePlot(); }
            });
            addBoundTableRow(label, prop, spin);
        };
        addCoeff("b0 (Numerator 0)", "b0", biq->b0(), &BiquadNode::setB0);
        addCoeff("b1 (Numerator 1)", "b1", biq->b1(), &BiquadNode::setB1);
        addCoeff("b2 (Numerator 2)", "b2", biq->b2(), &BiquadNode::setB2);
        addCoeff("a1 (Denominator 1)", "a1", biq->a1(), &BiquadNode::setA1);
        addCoeff("a2 (Denominator 2)", "a2", biq->a2(), &BiquadNode::setA2);

        const auto& theme = ThemeManager::instance()->currentTheme();
        QPushButton* designerBtn = new QPushButton("Open Filter Designer...");
        designerBtn->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px; border: none;").arg(theme.primaryAccent.name()));
        connect(designerBtn, &QPushButton::clicked, this, [this, biq]() {
            DspFilterDesignerDialog dlg(biq, m_scanRateHz, this);
            connect(&dlg, &DspFilterDesignerDialog::filterApplied, this, [this]() {
                updateProperties();
            });
            dlg.exec();
        });
        addTableRow("", designerBtn);
        addPlotTableRow(plot, 140);

    } else if (auto* fir = qobject_cast<FirFilterNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setFirData(fir->parsedCoefficients(), m_scanRateHz, fir->cutoffHz());

        auto updatePlot = [this, fir, plot]() {
            plot->setFirData(fir->parsedCoefficients(), m_scanRateHz, fir->cutoffHz());
        };

        QComboBox* typeCombo = new QComboBox();
        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"});
        typeCombo->setCurrentText(fir->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, fir, updatePlot](const QString& text) {
            if (!m_updating) { fir->setFilterType(text); notifyNodeChanged("filter_type", text); updatePlot(); }
        });
        addTableRow("Filter Type", typeCombo);

        QComboBox* winCombo = new QComboBox();
        winCombo->addItems({"Hamming", "Hann", "Blackman", "Rectangular"});
        winCombo->setCurrentText(fir->windowType());
        connect(winCombo, &QComboBox::currentTextChanged, this, [this, fir, updatePlot](const QString& text) {
            if (!m_updating) { fir->setWindowType(text); notifyNodeChanged("window_type", text); updatePlot(); }
        });
        addTableRow("Window Function", winCombo);

        QSpinBox* tapsSpin = new QSpinBox();
        tapsSpin->setRange(2, 128);
        tapsSpin->setValue(fir->taps());
        connect(tapsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, fir, updatePlot](int v) {
            if (!m_updating) { fir->setTaps(v); notifyNodeChanged("taps", v); updatePlot(); }
        });
        addBoundTableRow("Taps Count", "taps", tapsSpin);

        QDoubleSpinBox* cut1Spin = new QDoubleSpinBox();
        cut1Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut1Spin->setSuffix(" Hz");
        cut1Spin->setValue(fir->cutoffHz());
        connect(cut1Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, updatePlot](double v) {
            if (!m_updating) { fir->setCutoffHz(v); notifyNodeChanged("cutoff_hz", v); updatePlot(); }
        });
        addBoundTableRow("Cutoff Freq (fc)", "cutoff_hz", cut1Spin);

        QDoubleSpinBox* cut2Spin = new QDoubleSpinBox();
        cut2Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut2Spin->setSuffix(" Hz");
        cut2Spin->setValue(fir->cutoff2Hz());
        connect(cut2Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, updatePlot](double v) {
            if (!m_updating) { fir->setCutoff2Hz(v); notifyNodeChanged("cutoff2_hz", v); updatePlot(); }
        });
        addBoundTableRow("Secondary Freq (fc2)", "cutoff2_hz", cut2Spin);

        QLineEdit* coeffEdit = new QLineEdit(fir->coefficients());
        coeffEdit->setPlaceholderText("h[0], h[1], ...");
        connect(coeffEdit, &QLineEdit::textChanged, this, [this, fir, updatePlot](const QString& t) {
            if (!m_updating) { fir->setCoefficients(t); notifyNodeChanged("coefficients", t); updatePlot(); }
        });
        addTableRow("Coefficients", coeffEdit);

        QWidget* btnWidget = new QWidget();
        QHBoxLayout* bLayout = new QHBoxLayout(btnWidget);
        bLayout->setContentsMargins(0, 0, 0, 0);
        bLayout->setSpacing(4);

        const auto& theme = ThemeManager::instance()->currentTheme();
        QPushButton* synthBtn = new QPushButton("Synthesize");
        synthBtn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold; padding: 3px 8px; border-radius: 3px; font-size: 10px;")
            .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
        connect(synthBtn, &QPushButton::clicked, this, [this, fir, coeffEdit, updatePlot]() {
            fir->designFilter(m_scanRateHz);
            coeffEdit->setText(fir->coefficients());
            notifyNodeChanged("coefficients", fir->coefficients());
            updatePlot();
        });

        QPushButton* designerBtn = new QPushButton("Open Filter Designer...");
        designerBtn->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold; padding: 3px 8px; border-radius: 3px; font-size: 10px; border: none;")
            .arg(theme.primaryAccent.name()));
        connect(designerBtn, &QPushButton::clicked, this, [this, fir]() {
            DspFilterDesignerDialog dlg(fir, m_scanRateHz, this);
            connect(&dlg, &DspFilterDesignerDialog::filterApplied, this, [this]() {
                updateProperties();
            });
            dlg.exec();
        });

        bLayout->addWidget(synthBtn);
        bLayout->addWidget(designerBtn);
        addTableRow("", btnWidget);

        addPlotTableRow(plot, 140);

    } else if (auto* mavg = qobject_cast<MovingAvgNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        auto updatePlot = [this, mavg, plot]() {
            int sz = mavg->windowSize();
            if (sz < 1) sz = 1;
            QVector<double> c(sz, 1.0 / sz);
            plot->setFirData(c, m_scanRateHz);
        };
        updatePlot();

        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(1, 64);
        wszSpin->setValue(mavg->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, mavg, updatePlot](int v) {
            if (!m_updating) { mavg->setWindowSize(v); notifyNodeChanged("window_size", v); updatePlot(); }
        });
        addBoundTableRow("Window Length (Taps)", "window_size", wszSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* rate = qobject_cast<RateLimiterNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setRateLimiterData(rate->risingRate(), rate->fallingRate());

        auto updatePlot = [rate, plot]() {
            plot->setRateLimiterData(rate->risingRate(), rate->fallingRate());
        };

        QDoubleSpinBox* riseSpin = new QDoubleSpinBox();
        riseSpin->setRange(0.001, 100000.0);
        riseSpin->setDecimals(3);
        riseSpin->setValue(rate->risingRate());
        connect(riseSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, rate, updatePlot](double v) {
            if (!m_updating) { rate->setRisingRate(v); notifyNodeChanged("rising_rate", v); updatePlot(); }
        });
        addBoundTableRow("Max Rise Rate (/scan)", "rising_rate", riseSpin);

        QDoubleSpinBox* fallSpin = new QDoubleSpinBox();
        fallSpin->setRange(0.001, 100000.0);
        fallSpin->setDecimals(3);
        fallSpin->setValue(rate->fallingRate());
        connect(fallSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, rate, updatePlot](double v) {
            if (!m_updating) { rate->setFallingRate(v); notifyNodeChanged("falling_rate", v); updatePlot(); }
        });
        addBoundTableRow("Max Fall Rate (/scan)", "falling_rate", fallSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* dead = qobject_cast<DeadbandNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setDeadbandData(dead->threshold(), dead->center());

        auto updatePlot = [dead, plot]() {
            plot->setDeadbandData(dead->threshold(), dead->center());
        };

        QDoubleSpinBox* thSpin = new QDoubleSpinBox();
        thSpin->setRange(0.0, 100000.0);
        thSpin->setDecimals(4);
        thSpin->setValue(dead->threshold());
        connect(thSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, dead, updatePlot](double v) {
            if (!m_updating) { dead->setThreshold(v); notifyNodeChanged("threshold", v); updatePlot(); }
        });
        addBoundTableRow("Threshold (+/-)", "threshold", thSpin);

        QDoubleSpinBox* centerSpin = new QDoubleSpinBox();
        centerSpin->setRange(-100000.0, 100000.0);
        centerSpin->setDecimals(4);
        centerSpin->setValue(dead->center());
        connect(centerSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, dead, updatePlot](double v) {
            if (!m_updating) { dead->setCenter(v); notifyNodeChanged("center", v); updatePlot(); }
        });
        addBoundTableRow("Center Baseline", "center", centerSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* wash = qobject_cast<WashoutNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setWashoutStepResponse(wash->alpha(), m_scanRateHz);

        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(wash->alpha());
        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, wash, plot](double v) {
            if (!m_updating) {
                wash->setAlpha(v);
                notifyNodeChanged("alpha", v);
                plot->setWashoutStepResponse(v, m_scanRateHz);
            }
        });
        addBoundTableRow("Washout Alpha", "alpha", alphaSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* peak = qobject_cast<PeakDetectorNode*>(node)) {
        QDoubleSpinBox* decaySpin = new QDoubleSpinBox();
        decaySpin->setRange(0.0001, 1.0);
        decaySpin->setSingleStep(0.01);
        decaySpin->setDecimals(4);
        decaySpin->setValue(peak->decayRate());
        connect(decaySpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, peak](double v) {
            if (!m_updating) { peak->setDecayRate(v); notifyNodeChanged("decay_rate", v); }
        });
        addBoundTableRow("Decay Factor (/scan)", "decay_rate", decaySpin);
    } else if (auto* rms = qobject_cast<RmsNode*>(node)) {
        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(1, 128);
        wszSpin->setValue(rms->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, rms](int v) {
            if (!m_updating) { rms->setWindowSize(v); notifyNodeChanged("window_size", v); }
        });
        addBoundTableRow("RMS Window Samples", "window_size", wszSpin);
    } else if (auto* med = qobject_cast<MedianFilterNode*>(node)) {
        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(3, 15);
        wszSpin->setSingleStep(2);
        wszSpin->setValue(med->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, med](int v) {
            if (v % 2 == 0) v += 1;
            if (!m_updating) { med->setWindowSize(v); notifyNodeChanged("window_size", v); }
        });
        addBoundTableRow("Window Length (Odd)", "window_size", wszSpin);
    } else if (auto* deriv = qobject_cast<DerivativeNode*>(node)) {
        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(deriv->alpha());
        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, deriv](double v) {
            if (!m_updating) { deriv->setAlpha(v); notifyNodeChanged("alpha", v); }
        });
        addBoundTableRow("Filter Alpha", "alpha", alphaSpin);

        QDoubleSpinBox* gainSpin = new QDoubleSpinBox();
        gainSpin->setRange(0.0001, 100000.0);
        gainSpin->setDecimals(4);
        gainSpin->setValue(deriv->gain());
        connect(gainSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, deriv](double v) {
            if (!m_updating) { deriv->setGain(v); notifyNodeChanged("gain", v); }
        });
        addBoundTableRow("Derivative Gain (1/dt)", "gain", gainSpin);
    } else if (auto* zc = qobject_cast<ZeroCrossingNode*>(node)) {
        QDoubleSpinBox* hystSpin = new QDoubleSpinBox();
        hystSpin->setRange(0.0001, 10000.0);
        hystSpin->setDecimals(4);
        hystSpin->setValue(zc->hysteresis());
        connect(hystSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, zc](double v) {
            if (!m_updating) { zc->setHysteresis(v); notifyNodeChanged("hysteresis", v); }
        });
        addBoundTableRow("Hysteresis (+/-)", "hysteresis", hystSpin);
    } else if (auto* lut = qobject_cast<Lut1DNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();

        auto parseLutPoints = [](const QString& str) -> QVector<QPointF> {
            QVector<QPointF> pts;
            const QStringList pairs = str.split(',', Qt::SkipEmptyParts);
            for (const QString& pair : pairs) {
                const QStringList xy = pair.split(':', Qt::SkipEmptyParts);
                if (xy.size() == 2) {
                    bool okX = false, okY = false;
                    double x = xy[0].trimmed().toDouble(&okX);
                    double y = xy[1].trimmed().toDouble(&okY);
                    if (okX && okY) pts.append(QPointF(x, y));
                }
            }
            std::sort(pts.begin(), pts.end(), [](const QPointF& a, const QPointF& b) {
                return a.x() < b.x();
            });
            return pts;
        };
        plot->setTransferCurveData(parseLutPoints(lut->points()));

        QLineEdit* ptsEdit = new QLineEdit(lut->points());
        ptsEdit->setPlaceholderText("e.g. 0:0, 50:100, 100:250");
        connect(ptsEdit, &QLineEdit::textChanged, this, [this, lut, plot, parseLutPoints](const QString& t) {
            if (!m_updating) {
                lut->setPoints(t);
                notifyNodeChanged("points", t);
                plot->setTransferCurveData(parseLutPoints(t));
            }
        });
        addTableRow("Points (X:Y, ...)", ptsEdit);
        addPlotTableRow(plot, 130);
    } else if (auto* tot = qobject_cast<TotalizerNode*>(node)) {
        QComboBox* tbCombo = new QComboBox();
        tbCombo->addItem("Seconds (1s)", 1.0);
        tbCombo->addItem("Minutes (60s)", 60.0);
        tbCombo->addItem("Hours (3600s)", 3600.0);
        double tb = tot->timeBase();
        if (std::abs(tb - 3600.0) < 1.0) tbCombo->setCurrentIndex(2);
        else if (std::abs(tb - 1.0) < 0.1) tbCombo->setCurrentIndex(0);
        else tbCombo->setCurrentIndex(1);
        connect(tbCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, tot, tbCombo](int idx) {
            if (!m_updating && idx >= 0) {
                double val = tbCombo->itemData(idx).toDouble();
                tot->setTimeBase(val);
                notifyNodeChanged("time_base", val);
                notifyNodeChanged("time_base_sec", val);
            }
        });
        addTableRow("Time Base", tbCombo);

        QDoubleSpinBox* scaleSpin = new QDoubleSpinBox();
        scaleSpin->setRange(-100000.0, 100000.0);
        scaleSpin->setDecimals(4);
        scaleSpin->setValue(tot->scale());
        connect(scaleSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, tot](double v) {
            if (!m_updating) { tot->setScale(v); notifyNodeChanged("scale", v); notifyNodeChanged("scale_factor", v); }
        });
        addBoundTableRow("Scale Multiplier", "scale", scaleSpin);

        QDoubleSpinBox* limSpin = new QDoubleSpinBox();
        limSpin->setRange(0.0, 1000000000.0);
        limSpin->setDecimals(2);
        limSpin->setValue(tot->maxLimit());
        connect(limSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, tot](double v) {
            if (!m_updating) { tot->setMaxLimit(v); notifyNodeChanged("max_limit", v); }
        });
        addBoundTableRow("Max Limit (0=Off)", "max_limit", limSpin);
    } else if (auto* mm = qobject_cast<MinMaxHoldNode*>(node)) {
        QComboBox* modeCombo = new QComboBox();
        modeCombo->addItem("Peak Maximum (0)", 0);
        modeCombo->addItem("Peak Minimum (1)", 1);
        modeCombo->addItem("Span / Range (2)", 2);
        modeCombo->setCurrentIndex(mm->mode() >= 0 && mm->mode() <= 2 ? mm->mode() : 0);
        connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, mm, modeCombo](int idx) {
            if (!m_updating && idx >= 0) {
                int m = modeCombo->itemData(idx).toInt();
                mm->setMode(m);
                notifyNodeChanged("mode", m);
            }
        });
        addTableRow("Tracking Mode", modeCombo);
    }
}
