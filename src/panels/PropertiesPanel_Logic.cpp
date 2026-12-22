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

void PropertiesPanel::populateLatchTriggerProperties(NodeBase* node)
{
    QString type = node->nodeType().toUpper();
    if (type == "LATCH" || qobject_cast<LatchNode*>(node)) {
        QComboBox* domCombo = new QComboBox();
        domCombo->addItem("Reset Dominant", "Reset Dominant");
        domCombo->addItem("Set Dominant", "Set Dominant");

        QString curDom = node->getProperty("dominant").toString();
        if (curDom.isEmpty()) {
            if (auto* latch = qobject_cast<LatchNode*>(node)) {
                curDom = latch->dominance();
            } else {
                curDom = "Reset Dominant";
            }
        }

        int idx = domCombo->findText(curDom);
        if (idx >= 0) domCombo->setCurrentIndex(idx);
        else if (curDom.contains("Set", Qt::CaseInsensitive)) domCombo->setCurrentIndex(1);
        else domCombo->setCurrentIndex(0);

        connect(domCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                if (auto* latch = qobject_cast<LatchNode*>(node)) {
                    latch->setDominance(text);
                } else {
                    node->setProperty("dominant", text);
                    node->update();
                }
                notifyNodeChanged("dominant", text);
            }
        });
        addTableRow("Dominance", domCombo);
        addRetentiveRow(node);
    } else if (type == "EVENT_REC_TRIG" || qobject_cast<EventRecTriggerNode*>(node)) {
        auto* trigNode = qobject_cast<EventRecTriggerNode*>(node);
        int curLvl = trigNode ? trigNode->targetLevel() : node->getProperty("target_level", 0).toInt();
        QString curEdge = trigNode ? trigNode->triggerEdge() : node->getProperty("trigger_edge", "rising").toString();

        QComboBox* lvlCombo = new QComboBox();
        lvlCombo->addItem("All Levels (1, 2, 3)", 0);
        lvlCombo->addItem("Level 1 Only", 1);
        lvlCombo->addItem("Level 2 Only", 2);
        lvlCombo->addItem("Level 3 Only", 3);
        int lIdx = lvlCombo->findData(curLvl);
        if (lIdx >= 0) lvlCombo->setCurrentIndex(lIdx);
        else lvlCombo->setCurrentIndex(0);

        connect(lvlCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, lvlCombo, trigNode](int idx) {
            if (!m_updating && idx >= 0) {
                int lvl = lvlCombo->itemData(idx).toInt();
                if (trigNode) trigNode->setTargetLevel(lvl);
                else node->setProperty("target_level", lvl);
                node->update();
                notifyNodeChanged("target_level", lvl);
            }
        });
        addTableRow("Target Level", lvlCombo);

        QComboBox* edgeCombo = new QComboBox();
        edgeCombo->addItem("Rising Edge (0 -> 1)", "rising");
        edgeCombo->addItem("Falling Edge (1 -> 0)", "falling");
        edgeCombo->addItem("Both Edges (Any)", "both");
        int eIdx = edgeCombo->findData(curEdge.toLower());
        if (eIdx >= 0) edgeCombo->setCurrentIndex(eIdx);
        else edgeCombo->setCurrentIndex(0);

        connect(edgeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, edgeCombo, trigNode](int idx) {
            if (!m_updating && idx >= 0) {
                QString edge = edgeCombo->itemData(idx).toString();
                if (trigNode) trigNode->setTriggerEdge(edge);
                else node->setProperty("trigger_edge", edge);
                node->update();
                notifyNodeChanged("trigger_edge", edge);
            }
        });
        addTableRow("Trigger Edge", edgeCombo);
    } else {
        addTableRow("Trigger / Latch", node->nodeType());
    }
}
