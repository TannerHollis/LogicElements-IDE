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

void PropertiesPanel::addPinRow(NodeBase* node, PinKind kind, const QString& title, const std::function<void(int, const QString&)>& choose)
{
    QComboBox* combo = new QComboBox();
    for (int i = 0; i < m_boardProfile.pinCount(kind); ++i) {
        const PinInfo pin = m_boardProfile.getPinInfo(BoardProfile::pinAddress(kind, i));
        combo->addItem(m_boardProfile.pinName(kind, i), i);
        // The name says what it is for. This says where it is.
        QString where = BoardProfile::pinLabel(kind, i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_") && !pin.pin.startsWith("SIM_")) where += QString(" (%1)").arg(pin.pin);
        if (!pin.desc.isEmpty()) where += "\n" + pin.desc;
        combo->setItemData(combo->count() - 1, where, Qt::ToolTipRole);
    }

    PinKind usedKind;
    int used = -1;
    if (!BoardProfile::parsePinAddress(node->getProperty("address").toString(), &usedKind, &used) || usedKind != kind) used = -1;
    if (combo->findData(used) < 0) {
        const QString label = used < 0 ? node->getProperty("address").toString() : BoardProfile::pinLabel(kind, used);
        combo->insertItem(0, tr("%1 (not on this board)").arg(label), used);
    }
    combo->setCurrentIndex(combo->findData(used));
    combo->setToolTip(combo->currentData(Qt::ToolTipRole).toString());

    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, kind, combo, choose](int row) {
        if (m_updating || row < 0) return;
        const int index = combo->itemData(row).toInt();
        if (index < 0) return;
        choose(index, m_boardProfile.getPinAlias(BoardProfile::pinAddress(kind, index)));
        scheduleUpdateProperties();
    });
    addTableRow(title, combo);
}

void PropertiesPanel::populateDigitalInputProperties(DigitalInputNode* node)
{
    addPinRow(node, PinKind::DigitalInput, "Input", [this, node](int index, const QString& name) {
        const QString addr = BoardProfile::pinAddress(PinKind::DigitalInput, index);
        node->setAlias(name);
        node->setAddress(addr);
        node->update();
        notifyNodeChanged("address", addr);
    });
}

void PropertiesPanel::populateDigitalOutputProperties(DigitalOutputNode* node)
{
    addPinRow(node, PinKind::DigitalOutput, "Output", [this, node](int index, const QString& name) {
        const QString addr = BoardProfile::pinAddress(PinKind::DigitalOutput, index);
        node->setAlias(name);
        node->setAddress(addr);
        node->update();
        notifyNodeChanged("address", addr);
    });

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
    pulseBtn->setToolTip("Turns this output of the board on for 1 second.\nA running program that contains this output overrides it in the next scan.");
    connect(pulseBtn, &QPushButton::clicked, this, [this, node]() {
        emit pulseRequested(node->address().trimmed(), 1.0f); // the board doesn't know names of more than 7 characters
    });
    addTableRow("Hardware Pulse", pulseBtn);
}

void PropertiesPanel::populateAnalogInputProperties(AnalogInputNode* node)
{
    addPinRow(node, PinKind::AnalogInput, "Input", [this, node](int index, const QString& name) {
        node->setAlias(name);
        node->setChannel(index);
        node->update();
        notifyNodeChanged("channel", index);
    });

    QComboBox* modeCombo = new QComboBox();
    modeCombo->addItem("Unscaled (volts from the board)", "raw");
    modeCombo->addItem("Scaled (engineering units)", "float");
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
        rawMinSpin->setToolTip(tr("In the unit that the board supplies: volts for most boards, such as 0 to 3.3"));
        connect(rawMinSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setRawMin(v); notifyNodeChanged("rawMin", v); }
        });
        addBoundTableRow("Raw Min", "rawMin", rawMinSpin, [node](const QVariant& v) {
            node->setRawMin(v.toDouble());
        });

        QDoubleSpinBox* rawMaxSpin = new QDoubleSpinBox();
        rawMaxSpin->setRange(0.0, 65535.0);
        rawMaxSpin->setValue(node->rawMax());
        rawMaxSpin->setToolTip(tr("In the unit that the board supplies: volts for most boards, such as 0 to 3.3"));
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
    addPinRow(node, PinKind::AnalogOutput, "Output", [this, node](int index, const QString& name) {
        node->setAlias(name);
        node->setChannel(index);
        node->update();
        notifyNodeChanged("channel", index);
    });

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
