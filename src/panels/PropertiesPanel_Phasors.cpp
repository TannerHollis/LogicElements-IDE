#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../elements/LogicNodes.h"
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QCheckBox>

using namespace LogicElements;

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
