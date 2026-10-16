#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../models/NodeGraph.h"
#include "../elements/LogicNodes.h"
#include "../elements/CustomNode.h"
#include "../elements/CodeBlockNode.h"
#include "../variables/VariableNode.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../boards/BoardProfile.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QLabel>

using namespace LogicElements;

void PropertiesPanel::populateTimerProperties(NodeBase* node)
{
    QSpinBox* ptSpin = new QSpinBox();
    ptSpin->setRange(1, 3600000);
    ptSpin->setSuffix(" ms");
    int curMs = node->getProperty("preset_ms").toInt();
    if (curMs <= 0) curMs = node->getProperty("presetTime").toInt();
    ptSpin->setValue(curMs > 0 ? curMs : 1000);
    connect(ptSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("preset_ms", v);
            node->setProperty("presetTime", v);
            notifyNodeChanged("preset_ms", v);
            notifyNodeChanged("presetTime", v);
        }
    });
    addBoundTableRow("Preset Time (PT)", "preset_ms", ptSpin);

    QComboBox* resCombo = new QComboBox();
    resCombo->addItems(QStringList() << "1 ms (High Precision)" << "10 ms (Standard)" << "100 ms (Long Duration)");
    addTableRow("Resolution", resCombo);
}

void PropertiesPanel::populateCounterProperties(NodeBase* node)
{
    QSpinBox* pvSpin = new QSpinBox();
    pvSpin->setRange(0, 65535);
    int curPv = node->getProperty("preset").toInt();
    if (curPv <= 0) curPv = node->getProperty("presetValue").toInt();
    pvSpin->setValue(curPv);
    connect(pvSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("preset", v);
            node->setProperty("presetValue", v);
            notifyNodeChanged("preset", v);
            notifyNodeChanged("presetValue", v);
        }
    });
    addBoundTableRow("Preset Value (PV)", "preset", pvSpin);
}

void PropertiesPanel::populateScaleProperties(NodeBase* node)
{
    double curInMin = node->getProperty("in_min", 0.0).toDouble();
    QDoubleSpinBox* inMin = new QDoubleSpinBox(); inMin->setRange(-1000000, 1000000); inMin->setValue(curInMin);
    connect(inMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("in_min", v); notifyNodeChanged("in_min", v); } });
    addBoundTableRow("In Min", "in_min", inMin);

    double curInMax = node->getProperty("in_max", 100.0).toDouble();
    QDoubleSpinBox* inMax = new QDoubleSpinBox(); inMax->setRange(-1000000, 1000000); inMax->setValue(curInMax);
    connect(inMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("in_max", v); notifyNodeChanged("in_max", v); } });
    addBoundTableRow("In Max", "in_max", inMax);

    double curOutMin = node->getProperty("out_min", 0.0).toDouble();
    QDoubleSpinBox* outMin = new QDoubleSpinBox(); outMin->setRange(-1000000, 1000000); outMin->setValue(curOutMin);
    connect(outMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("out_min", v); notifyNodeChanged("out_min", v); } });
    addBoundTableRow("Out Min", "out_min", outMin);

    double curOutMax = node->getProperty("out_max", 1000.0).toDouble();
    QDoubleSpinBox* outMax = new QDoubleSpinBox(); outMax->setRange(-1000000, 1000000); outMax->setValue(curOutMax);
    connect(outMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("out_max", v); notifyNodeChanged("out_max", v); } });
    addBoundTableRow("Out Max", "out_max", outMax);

    QCheckBox* clampCheck = new QCheckBox("Clamp to Output Range");
    clampCheck->setChecked(node->getProperty("clamp", true).toBool());
    connect(clampCheck, &QCheckBox::toggled, this, [this, node](bool c) { if (!m_updating) { node->setProperty("clamp", c); notifyNodeChanged("clamp", c); } });
    addBoundTableRow("Clamp", "clamp", clampCheck, [node](const QVariant& v) {
        node->setProperty("clamp", v.toBool());
    });
}

void PropertiesPanel::populateClampProperties(NodeBase* node)
{
    double curMin = node->getProperty("min_val", 0.0).toDouble();
    QDoubleSpinBox* minLimit = new QDoubleSpinBox(); minLimit->setRange(-1000000, 1000000); minLimit->setValue(curMin);
    connect(minLimit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("min_val", v); notifyNodeChanged("min_val", v); } });
    addBoundTableRow("Min Limit", "min_val", minLimit);

    double curMax = node->getProperty("max_val", 100.0).toDouble();
    QDoubleSpinBox* maxLimit = new QDoubleSpinBox(); maxLimit->setRange(-1000000, 1000000); maxLimit->setValue(curMax);
    connect(maxLimit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setProperty("max_val", v); notifyNodeChanged("max_val", v); } });
    addBoundTableRow("Max Limit", "max_val", maxLimit);
}

void PropertiesPanel::populateComparatorProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct CmpOption { QString type; QString label; };
    QList<CmpOption> options = {
        {"CMP_GT", "> (Greater Than)"},
        {"CMP_LT", "< (Less Than)"},
        {"CMP_GE", ">= (Greater Equal)"},
        {"CMP_LE", "<= (Less Equal)"},
        {"CMP_EQ", "== (Equal)"},
        {"CMP_NE", "!= (Not Equal)"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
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
    addTableRow("Comparison", opCombo);

    QDoubleSpinBox* hysSpin = new QDoubleSpinBox();
    hysSpin->setRange(0, 10000);
    hysSpin->setValue(node->property("hysteresis").toDouble());
    connect(hysSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setProperty("hysteresis", v); notifyNodeChanged("hysteresis", v); }
    });
    addBoundTableRow("Hysteresis", "hysteresis", hysSpin, [node](const QVariant& v) {
        node->setProperty("hysteresis", v.toDouble());
    });
}

void PropertiesPanel::populateArithmeticProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct MathOption { QString type; QString label; };
    QList<MathOption> options = {
        {"ADD", "Add (+)"},
        {"SUBTRACT", "Subtract (-)"},
        {"MULTIPLY", "Multiply (*)"},
        {"DIVIDE", "Divide (/)"},
        {"MIN", "Minimum"},
        {"MAX", "Maximum"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
    for (int i = 0; i < options.size(); ++i) {
        opCombo->addItem(options[i].label, options[i].type);
        if (curType == options[i].type || (curType == "SUB" && options[i].type == "SUBTRACT") || (curType == "MUL" && options[i].type == "MULTIPLY") || (curType == "DIV" && options[i].type == "DIVIDE")) {
            curIdx = i;
        }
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

    QComboBox* dtCombo = new QComboBox();
    dtCombo->addItem("Float (32-bit Floating Point)", static_cast<int>(DataType::Float));
    dtCombo->addItem("Integer (Whole Number)", static_cast<int>(DataType::Integer));
    DataType curDt = node->arithmeticDataType();
    dtCombo->setCurrentIndex(curDt == DataType::Integer ? 1 : 0);
    connect(dtCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, dtCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(dtCombo->itemData(idx).toInt());
            node->setArithmeticDataType(dt);
            notifyNodeChanged("dataType", static_cast<int>(dt));
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", dtCombo);
}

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
    invOut->setChecked(node->property("invertOut").toBool());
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

        QString curDom = node->property("dominant").toString();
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

void PropertiesPanel::populateI2CProperties(NodeBase* node)
{
    int numI2c = m_boardProfile.features().i2cDevices;
    if (numI2c <= 0) numI2c = 4;
    QStringList i2cItems;
    for (int i = 0; i < numI2c; ++i) {
        i2cItems << QString("i2c_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(i2cItems);
    int currentBus = node->property("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < i2cItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("I2C Device", busCombo);

    QString devAddr = node->getProperty("devAddr", "0x50").toString();
    QLineEdit* devEdit = new QLineEdit(devAddr);
    connect(devEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("devAddr", t); notifyNodeChanged("devAddr", t); } });
    addTableRow("Device Addr", devEdit);

    int curReg = node->getProperty("reg", 0).toInt();
    QSpinBox* regSpin = new QSpinBox(); regSpin->setRange(0, 255); regSpin->setValue(curReg);
    connect(regSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("reg", v); notifyNodeChanged("reg", v); } });
    addBoundTableRow("Register Offset", "reg", regSpin, [node](const QVariant& v) {
        node->setProperty("reg", v.toInt());
    });

    QComboBox* spdCombo = new QComboBox(); spdCombo->addItems(QStringList() << "100 kHz (Standard)" << "400 kHz (Fast)" << "1 MHz (Fast+)");
    spdCombo->setCurrentText(node->getProperty("speed", "100 kHz (Standard)").toString());
    connect(spdCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& s) { if (!m_updating) { node->setProperty("speed", s); notifyNodeChanged("speed", s); } });
    addTableRow("Bus Speed", spdCombo);

    int curPoll = node->getProperty("pollRateMs", 100).toInt();
    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(1, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(curPoll);
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("pollRateMs", v); notifyNodeChanged("pollRateMs", v); } });
    addBoundTableRow("Poll Rate", "pollRateMs", pollSpin, [node](const QVariant& v) {
        node->setProperty("pollRateMs", v.toInt());
    });
}

void PropertiesPanel::populateSpiProperties(NodeBase* node)
{
    int numSpi = m_boardProfile.features().spiDevices;
    if (numSpi <= 0) numSpi = 4;
    QStringList spiItems;
    for (int i = 0; i < numSpi; ++i) {
        spiItems << QString("spi_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(spiItems);
    int currentBus = node->property("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < spiItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("SPI Device", busCombo);

    int curCs = node->getProperty("csPin", 10).toInt();
    QSpinBox* csSpin = new QSpinBox(); csSpin->setRange(0, 64); csSpin->setValue(curCs);
    connect(csSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("csPin", v); notifyNodeChanged("csPin", v); } });
    addBoundTableRow("CS GPIO Pin", "csPin", csSpin, [node](const QVariant& v) {
        node->setProperty("csPin", v.toInt());
    });

    QComboBox* spdCombo = new QComboBox(); spdCombo->addItems(QStringList() << "1 MHz" << "4 MHz" << "8 MHz" << "16 MHz" << "25 MHz");
    spdCombo->setCurrentText(node->getProperty("speed", "4 MHz").toString());
    connect(spdCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& s) { if (!m_updating) { node->setProperty("speed", s); notifyNodeChanged("speed", s); } });
    addTableRow("Clock Speed", spdCombo);

    QComboBox* modeCombo = new QComboBox(); modeCombo->addItems(QStringList() << "Mode 0 (CPOL=0, CPHA=0)" << "Mode 1 (CPOL=0, CPHA=1)" << "Mode 2 (CPOL=1, CPHA=0)" << "Mode 3 (CPOL=1, CPHA=1)");
    modeCombo->setCurrentIndex(node->getProperty("mode", 0).toInt());
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("mode", i); notifyNodeChanged("mode", i); } });
    addTableRow("SPI Mode", modeCombo);

    int curPoll = node->getProperty("pollRateMs", 100).toInt();
    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(1, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(curPoll);
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("pollRateMs", v); notifyNodeChanged("pollRateMs", v); } });
    addBoundTableRow("Poll Rate", "pollRateMs", pollSpin, [node](const QVariant& v) {
        node->setProperty("pollRateMs", v.toInt());
    });
}

void PropertiesPanel::populateVariableProperties(NodeBase* node)
{
    QLineEdit* varEdit = new QLineEdit(node->property("variableName").toString());
    connect(varEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("variableName", t); notifyNodeChanged("variableName", t); } });
    addTableRow("Variable Name", varEdit);

    QComboBox* typeCombo = new QComboBox(); typeCombo->addItems(QStringList() << "Boolean" << "Integer" << "Float" << "Double");
    typeCombo->setCurrentText(node->property("dataType").toString());
    connect(typeCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("dataType", t); notifyNodeChanged("dataType", t); } });
    addTableRow("Data Type", typeCombo);

    QLineEdit* valEdit = new QLineEdit(node->property("initialValue").toString());
    connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("initialValue", t); notifyNodeChanged("initialValue", t); } });
    addBoundTableRow("Initial Value", "initialValue", valEdit, [node](const QVariant& v) {
        node->setProperty("initialValue", v);
    });

    QCheckBox* retCheck = new QCheckBox("Retentive");
    retCheck->setChecked(node->property("retentive").toBool());
    connect(retCheck, &QCheckBox::toggled, this, [this, node](bool c) { if (!m_updating) { node->setProperty("retentive", c); notifyNodeChanged("retentive", c); } });
    addBoundTableRow("Retentive", "retentive", retCheck, [node](const QVariant& v) {
        node->setProperty("retentive", v.toBool());
    });
}

void PropertiesPanel::populateModuleProperties(ModuleNode* node)
{
    if (!node) return;

    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. L1, FEEDER2, PH_A");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            notifyNodeChanged("alias", text);
        }
    });
    addTableRow("Alias", aliasEdit);

    // Dimensions (Width and Height)
    QSizeF minSize = node->minimumSize();
    qreal curWidth = node->boundingRect().width();
    qreal curHeight = node->boundingRect().height();

    QDoubleSpinBox* wSpin = new QDoubleSpinBox();
    wSpin->setRange(minSize.width(), 5000.0);
    wSpin->setSingleStep(20.0);
    wSpin->setDecimals(0);
    wSpin->setSuffix(" px");
    wSpin->setValue(curWidth);
    connect(wSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(v, node->boundingRect().height());
            notifyNodeChanged("width", v);
        }
    });
    addTableRow("Width", wSpin);

    QDoubleSpinBox* hSpin = new QDoubleSpinBox();
    hSpin->setRange(minSize.height(), 5000.0);
    hSpin->setSingleStep(20.0);
    hSpin->setDecimals(0);
    hSpin->setSuffix(" px");
    hSpin->setValue(curHeight);
    connect(hSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(node->boundingRect().width(), v);
            notifyNodeChanged("height", v);
        }
    });
    addTableRow("Height", hSpin);

    QPushButton* resetBtn = new QPushButton("Reset to Minimum Size");
    connect(resetBtn, &QPushButton::clicked, this, [this, node]() {
        if (!m_updating && node) {
            node->resetToMinimumSize();
            notifyNodeChanged("width", node->boundingRect().width());
            notifyNodeChanged("height", node->boundingRect().height());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Dimensions", resetBtn);

    ModuleDefinition* def = node->definition();
    if (!def) return;

    QList<VariableDefinition*> params = def->parameters();
    if (params.isEmpty()) {
        addTableRow("Parameters", "None");
    } else {
        for (VariableDefinition* param : params) {
            if (!param) continue;
            QString pName = param->name();
            DataType dt = param->dataType();
            QString typeStr = dataTypeToString(dt);

            // Literal value: use instance override if present, else default value
            QVariant litVal = node->instanceOverrides().contains(pName)
                ? node->instanceOverrides().value(pName)
                : param->defaultValue();

            QString tip = QString("Parameter: %1\nType: %2\nDefault: %3").arg(pName, typeStr, param->defaultValue().toString());
            if (!param->description().isEmpty()) {
                tip += QString("\nDescription: %1").arg(param->description());
            }

            auto onLiteralChanged = [this, node, pName](const QVariant& v) {
                if (!m_updating) {
                    node->setParameterOverride(pName, v);
                    node->setProperty(pName.toUtf8().constData(), v);
                    notifyNodeChanged(pName, v);
                }
            };

            if (dt == DataType::Boolean) {
                QCheckBox* chk = new QCheckBox();
                chk->setChecked(litVal.toBool());
                chk->setToolTip(tip);
                connect(chk, &QCheckBox::toggled, this, [this, node, pName](bool checked) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, checked);
                        node->setProperty(pName.toUtf8().constData(), checked);
                        notifyNodeChanged(pName, checked);
                    }
                });
                addBoundTableRow(pName, pName, chk, onLiteralChanged);
            } else if (dt == DataType::Integer) {
                QSpinBox* sb = new QSpinBox();
                sb->setRange(-1000000000, 1000000000);
                sb->setValue(litVal.toInt());
                sb->setToolTip(tip);
                connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, pName](int val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, sb, onLiteralChanged);
            } else if (dt == DataType::Float) {
                QDoubleSpinBox* dsb = new QDoubleSpinBox();
                dsb->setRange(-1e12, 1e12);
                dsb->setDecimals(4);
                dsb->setValue(litVal.toDouble());
                dsb->setToolTip(tip);
                connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, pName](double val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, dsb, onLiteralChanged);
            } else {
                QLineEdit* le = new QLineEdit(litVal.toString());
                le->setToolTip(tip);
                connect(le, &QLineEdit::textChanged, this, [this, node, pName](const QString& text) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, text);
                        node->setProperty(pName.toUtf8().constData(), text);
                        notifyNodeChanged(pName, text);
                    }
                });
                addBoundTableRow(pName, pName, le, onLiteralChanged);
            }
        }
    }
}

void PropertiesPanel::populateCustomNodeProperties(CustomNode* node)
{
    if (!node) return;
    const CustomNodeDefinition& def = node->definition();

    if (!def.category.isEmpty()) {
        addTableRow("Category", def.category);
    }
    if (!def.bspFunction.isEmpty()) {
        addTableRow("BSP Function", QString("%1 (0x%2)").arg(def.bspFunction).arg(def.functionId, 2, 16, QChar('0')));
    }
    if (!def.targetHardware.isEmpty()) {
        addTableRow("Target HW", def.targetHardware);
    }

    for (const auto& prop : def.properties) {
        QString label = prop.label.isEmpty() ? prop.key : prop.label;
        QString key = prop.key;
        QString type = prop.type.toLower();

        if (type == "bool" || type == "boolean") {
            QCheckBox* chk = new QCheckBox();
            chk->setChecked(node->customProperty(key).toBool());
            connect(chk, &QCheckBox::toggled, this, [this, node, key](bool checked) {
                if (!m_updating) {
                    node->setCustomProperty(key, checked);
                    notifyNodeChanged(key, checked);
                }
            });
            addBoundTableRow(label, key, chk, [node, key](const QVariant& v) {
                node->setCustomProperty(key, v.toBool());
            });
        } else if (type == "int" || type == "integer") {
            QSpinBox* sb = new QSpinBox();
            int minV = static_cast<int>(prop.minVal);
            int maxV = static_cast<int>(prop.maxVal);
            sb->setRange(minV, maxV);
            if (!prop.unit.isEmpty()) {
                sb->setSuffix(" " + prop.unit);
            }
            sb->setValue(node->customProperty(key).toInt());
            connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, key](int val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, sb);
        } else if (type == "float" || type == "double") {
            QDoubleSpinBox* dsb = new QDoubleSpinBox();
            double minV = prop.minVal;
            double maxV = prop.maxVal;
            dsb->setRange(minV, maxV);
            dsb->setDecimals(3);
            if (!prop.unit.isEmpty()) {
                dsb->setSuffix(" " + prop.unit);
            }
            dsb->setValue(node->customProperty(key).toDouble());
            connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key](double val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, dsb);
        } else if (type == "enum" && !prop.enumOptions.isEmpty()) {
            QComboBox* cb = new QComboBox();
            for (const QString& opt : prop.enumOptions) {
                cb->addItem(opt);
            }
            cb->setCurrentText(node->customProperty(key).toString());
            connect(cb, &QComboBox::currentTextChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addTableRow(label, cb);
        } else {
            QLineEdit* le = new QLineEdit(node->customProperty(key).toString());
            connect(le, &QLineEdit::textChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addBoundTableRow(label, key, le);
        }
    }
}

void PropertiesPanel::populateCodeBlockProperties(CodeBlockNode* node)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    auto* editBtn = new QPushButton(tr("Open Code Block Editor..."), this);
    editBtn->setStyleSheet(QString(
        "background-color: %1; color: #ffffff; font-weight: bold; padding: 5px 12px; border-radius: 3px; font-size: 11px; border: none;"
    ).arg(theme.primaryAccent.name()));
    connect(editBtn, &QPushButton::clicked, this, [node, this]() {
        node->openCodeBlockEditor();
        updateProperties();
    });
    addTableRow(tr("Code Editor"), editBtn);

    QVariantList ins = node->inputsList();
    QStringList inSummary;
    for (const auto& item : ins) {
        QVariantMap m = item.toMap();
        inSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Inputs"), inSummary.isEmpty() ? tr("(none)") : inSummary.join(", "));

    QVariantList outs = node->outputsList();
    QStringList outSummary;
    for (const auto& item : outs) {
        QVariantMap m = item.toMap();
        outSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Outputs"), outSummary.isEmpty() ? tr("(none)") : outSummary.join(", "));

    QString codeText = node->code().trimmed();
    QStringList lines = codeText.split('\n');
    QStringList previewLines;
    for (const QString& line : lines) {
        QString trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith("//")) {
            previewLines << trimmed;
            if (previewLines.size() >= 3) break;
        }
    }
    if (previewLines.isEmpty() && !lines.isEmpty()) {
        previewLines << lines.first().trimmed();
    }
    addTableRow(tr("Code Snippet"), previewLines.join("; "));

    // In-scope variables summary
    if (VariableManager::instance()) {
        QString circ;
        QString mod;
        if (node->graph()) {
            circ = node->graph()->name();
        }
        if (circ.isEmpty()) circ = VariableManager::instance()->activeCircuit();
        mod = VariableManager::instance()->activeModule();
        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables(circ, mod);
        QStringList varNames;
        for (VariableDefinition* vd : vars) {
            if (vd && !vd->name().isEmpty()) {
                varNames << vd->name();
            }
        }
        QString varSummary = varNames.isEmpty() ? tr("(none)") :
            QString("%1 in scope (%2)").arg(varNames.size()).arg(varNames.join(", "));
        addTableRow(tr("In-Scope Variables"), varSummary);
    }
}
