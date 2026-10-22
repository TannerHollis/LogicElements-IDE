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

