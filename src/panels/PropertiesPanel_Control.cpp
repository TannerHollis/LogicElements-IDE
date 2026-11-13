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

// Note: Logic Gate (AND, OR, XOR, NAND, NOR) and Latch/Trigger (SR, RS, EventRecTrigger)
// property editors (populateLogicGateProperties, populateLatchTriggerProperties)
// have been decomposed into PropertiesPanel_Logic.cpp.

// Note: I2C and SPI peripheral bus master property editors (populateI2CProperties, populateSpiProperties)
// have been decomposed into PropertiesPanel_Bus.cpp.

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
