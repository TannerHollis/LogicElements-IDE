#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../boards/BoardProfile.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
#include <cmath>

using namespace LogicElements;

void PropertiesPanel::populateDigitalInputProperties(DigitalInputNode* node)
{
    // Synchronize node alias with board profile if needed
    PinInfo curPin = m_boardProfile.getPinInfo(node->address());
    if (node->alias().isEmpty() && !curPin.alias.isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* inCombo = new QComboBox();
    int activeIndex = -1;
    int maxDin = m_boardProfile.limits().digitalInputs;

    for (int i = 0; i < maxDin; ++i) {
        QString addr = QString("%I%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Input %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Input %1").arg(i);

        inCombo->addItem(label, addr);
        if (p.address.compare(node->address(), Qt::CaseInsensitive) == 0 ||
            addr.compare(node->address(), Qt::CaseInsensitive) == 0) {
            activeIndex = i;
        }
    }

    if (activeIndex >= 0) inCombo->setCurrentIndex(activeIndex);

    connect(inCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, inCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString addr = inCombo->itemData(idx).toString();
            PinInfo p = m_boardProfile.getPinInfo(addr);
            node->setAlias(p.alias);
            node->setAddress(addr);
            node->update();
            notifyNodeChanged("address", addr);
            scheduleUpdateProperties();
        }
    });

    addTableRow("Input", inCombo);
}

void PropertiesPanel::populateDigitalOutputProperties(DigitalOutputNode* node)
{
    // Synchronize node alias with board profile if needed
    PinInfo curPin = m_boardProfile.getPinInfo(node->address());
    if (node->alias().isEmpty() && !curPin.alias.isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* outCombo = new QComboBox();
    int activeIndex = -1;
    int maxDout = m_boardProfile.limits().digitalOutputs;

    for (int i = 0; i < maxDout; ++i) {
        QString addr = QString("%Q%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Output %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Output %1").arg(i);

        outCombo->addItem(label, addr);
        if (p.address.compare(node->address(), Qt::CaseInsensitive) == 0 ||
            addr.compare(node->address(), Qt::CaseInsensitive) == 0) {
            activeIndex = i;
        }
    }

    if (activeIndex >= 0) outCombo->setCurrentIndex(activeIndex);

    connect(outCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, outCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString addr = outCombo->itemData(idx).toString();
            PinInfo p = m_boardProfile.getPinInfo(addr);
            node->setAlias(p.alias);
            node->setAddress(addr);
            node->update();
            notifyNodeChanged("address", addr);
            scheduleUpdateProperties();
        }
    });

    addTableRow("Output", outCombo);

    QComboBox* safeCombo = new QComboBox();
    safeCombo->addItem("0 (De-energized / Low)", 0);
    safeCombo->addItem("1 (Energized / High)", 1);
    safeCombo->setCurrentIndex(node->safeState() == 1 ? 1 : 0);
    connect(safeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, safeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int state = safeCombo->itemData(idx).toInt();
            node->setSafeState(state);
            notifyNodeChanged("safe_state", state);
        }
    });
    addBoundTableRow("Safe State", "safe_state", safeCombo, [node](const QVariant& v) {
        node->setSafeState(v.toInt());
    });

    QPushButton* pulseBtn = new QPushButton("Pulse (1s)");
    pulseBtn->setToolTip("Send a 1-second pulse to this output pin on hardware");
    connect(pulseBtn, &QPushButton::clicked, this, [this, node]() {
        QString target = !node->alias().trimmed().isEmpty() ? node->alias().trimmed() : node->address().trimmed();
        emit pulseRequested(target, 1.0f);
    });
    addTableRow("Hardware Pulse", pulseBtn);
}

void PropertiesPanel::populateAnalogInputProperties(AnalogInputNode* node)
{
    // Synchronize node alias with board profile if needed
    QString curAddr = QString("AIN%1").arg(node->channel());
    PinInfo curPin = m_boardProfile.getPinInfo(curAddr);
    if (node->alias() != curPin.alias) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* chCombo = new QComboBox();
    int maxAin = m_boardProfile.limits().analogInputs;
    int activeIdx = -1;

    for (int i = 0; i < maxAin; ++i) {
        QString addr = QString("AIN%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Analog %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Analog %1").arg(i);
        chCombo->addItem(label, i);
        if (i == node->channel()) activeIdx = i;
    }

    if (activeIdx >= 0) chCombo->setCurrentIndex(activeIdx);

    connect(chCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, chCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int ch = chCombo->itemData(idx).toInt();
            PinInfo p = m_boardProfile.getPinInfo(QString("AIN%1").arg(ch));
            node->setAlias(p.alias);
            node->setChannel(ch);
            node->update();
            notifyNodeChanged("channel", ch);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Input", chCombo);

    QComboBox* modeCombo = new QComboBox();
    modeCombo->addItem("Raw Integer (ADC counts)", "raw");
    modeCombo->addItem("Scaled Floating-Point (Eng. Units)", "float");
    modeCombo->setCurrentIndex(node->mode().toLower() == "float" ? 1 : 0);
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, modeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString m = modeCombo->itemData(idx).toString();
            node->setMode(m);
            notifyNodeChanged("mode", m);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Output Mode", modeCombo);

    if (node->mode().toLower() == "float") {
        QDoubleSpinBox* rawMinSpin = new QDoubleSpinBox();
        rawMinSpin->setRange(0.0, 65535.0);
        rawMinSpin->setValue(node->rawMin());
        connect(rawMinSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setRawMin(v); notifyNodeChanged("rawMin", v); }
        });
        addBoundTableRow("Raw Min", "rawMin", rawMinSpin, [node](const QVariant& v) {
            node->setRawMin(v.toDouble());
        });

        QDoubleSpinBox* rawMaxSpin = new QDoubleSpinBox();
        rawMaxSpin->setRange(0.0, 65535.0);
        rawMaxSpin->setValue(node->rawMax());
        connect(rawMaxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setRawMax(v); notifyNodeChanged("rawMax", v); }
        });
        addBoundTableRow("Raw Max", "rawMax", rawMaxSpin, [node](const QVariant& v) {
            node->setRawMax(v.toDouble());
        });

        QDoubleSpinBox* sMinSpin = new QDoubleSpinBox();
        sMinSpin->setRange(-1000000.0, 1000000.0);
        sMinSpin->setValue(node->scaleMin());
        connect(sMinSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setScaleMin(v); notifyNodeChanged("scaleMin", v); }
        });
        addBoundTableRow("Scale Min", "scaleMin", sMinSpin, [node](const QVariant& v) {
            node->setScaleMin(v.toDouble());
        });

        QDoubleSpinBox* sMaxSpin = new QDoubleSpinBox();
        sMaxSpin->setRange(-1000000.0, 1000000.0);
        sMaxSpin->setValue(node->scaleMax());
        connect(sMaxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setScaleMax(v); notifyNodeChanged("scaleMax", v); }
        });
        addBoundTableRow("Scale Max", "scaleMax", sMaxSpin, [node](const QVariant& v) {
            node->setScaleMax(v.toDouble());
        });

        QLineEdit* unitEdit = new QLineEdit(node->units());
        connect(unitEdit, &QLineEdit::textChanged, this, [this, node](const QString& u) {
            if (!m_updating) { node->setUnits(u); notifyNodeChanged("units", u); }
        });
        addTableRow("Engineering Unit", unitEdit);

        QCheckBox* clampCheck = new QCheckBox("Clamp to Bounds");
        clampCheck->setChecked(node->clamp());
        connect(clampCheck, &QCheckBox::toggled, this, [this, node](bool c) {
            if (!m_updating) { node->setClamp(c); notifyNodeChanged("clamp", c); }
        });
        addBoundTableRow("Clamp", "clamp", clampCheck, [node](const QVariant& v) {
            node->setClamp(v.toBool());
        });
    }
}

void PropertiesPanel::populateAnalogOutputProperties(AnalogOutputNode* node)
{
    // Synchronize node alias with board profile if needed
    QString curAddr = QString("AOUT%1").arg(node->channel());
    PinInfo curPin = m_boardProfile.getPinInfo(curAddr);
    if (!curPin.alias.isEmpty() && node->alias().isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* chCombo = new QComboBox();
    int maxAout = m_boardProfile.limits().analogOutputs;
    if (maxAout <= 0) maxAout = 16;
    int activeIdx = -1;

    for (int i = 0; i < maxAout; ++i) {
        QString addr = QString("AOUT%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Analog Out %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Analog Out %1").arg(i);
        chCombo->addItem(label, i);
        if (i == node->channel()) activeIdx = i;
    }

    if (activeIdx >= 0) chCombo->setCurrentIndex(activeIdx);

    connect(chCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, chCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int ch = chCombo->itemData(idx).toInt();
            PinInfo p = m_boardProfile.getPinInfo(QString("AOUT%1").arg(ch));
            node->setAlias(p.alias);
            node->setChannel(ch);
            node->update();
            notifyNodeChanged("channel", ch);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Output", chCombo);

    QDoubleSpinBox* safeSpin = new QDoubleSpinBox();
    safeSpin->setRange(-1000000.0, 1000000.0);
    safeSpin->setValue(node->safeValue());
    connect(safeSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) {
            node->setSafeValue(v);
            notifyNodeChanged("safe_value", v);
        }
    });
    addBoundTableRow("Safe Value", "safe_value", safeSpin, [node](const QVariant& v) {
        node->setSafeValue(v.toDouble());
    });
}


// Note: Register elements (Bool, Int, Float, Complex) and Constant element property forms
// are implemented in PropertiesPanel_Registers.cpp.

// Note: Inter-sheet tag bus and module boundary port property forms
// are implemented in PropertiesPanel_Tags.cpp.
