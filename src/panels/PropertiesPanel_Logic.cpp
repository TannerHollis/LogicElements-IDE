#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../elements/LogicNodes.h"
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>

using namespace LogicElements;

void PropertiesPanel::populateLogicGateProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct GateOption { QString type; QString label; };
    QList<GateOption> options = {
        {"AND", "AND Gate"},
        {"OR", "OR Gate"},
        {"XOR", "XOR Gate"},
        {"NAND", "NAND Gate"},
        {"NOR", "NOR Gate"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
    if (curType == "NOT") options.prepend({"NOT", "NOT Gate"});
    for (int i = 0; i < options.size(); ++i) {
        opCombo->addItem(options[i].label, options[i].type);
        if (curType == options[i].type) curIdx = i;
    }
    opCombo->setCurrentIndex(curIdx);
    connect(opCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, opCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString target = opCombo->itemData(idx).toString();
            node->switchOperation(target);
            notifyNodeChanged("nodeType", target);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Operation", opCombo);

    QCheckBox* invOut = new QCheckBox("Invert Result");
    invOut->setChecked(node->getProperty("invertOut").toBool());
    connect(invOut, &QCheckBox::toggled, this, [this, node](bool c) {
        if (!m_updating) { node->setProperty("invertOut", c); notifyNodeChanged("invertOut", c); }
    });
    addBoundTableRow("Invert Output", "invertOut", invOut, [node](const QVariant& v) {
        node->setProperty("invertOut", v.toBool());
    });

    if (node->isBooleanGate()) {
        QSpinBox* inCount = new QSpinBox();
        inCount->setRange(2, 16);
        inCount->setValue(node->gateInputCount());
        connect(inCount, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int val) {
            if (!m_updating) {
                node->setGateInputCount(val);
                notifyNodeChanged("input_count", val);
            }
        });
        addBoundTableRow("Input Count (2..16)", "input_count", inCount, [node](const QVariant& v) {
            node->setGateInputCount(v.toInt());
        });
    }
}

void PropertiesPanel::addTriggerTypeRow(NodeBase* node)
{
    addTableRow("Trigger / Latch", node->nodeType());
}
