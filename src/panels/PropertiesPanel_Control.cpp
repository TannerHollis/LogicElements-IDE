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
    ptSpin->setRange(0, 3600000);
    ptSpin->setSuffix(" ms");
    ptSpin->setValue(node->getProperty("preset_ms", node->getProperty("presetTime", 1000)).toInt());
    connect(ptSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("preset_ms", v);
            node->setProperty("presetTime", v);
            notifyNodeChanged("preset_ms", v);
            notifyNodeChanged("presetTime", v);
        }
    });
    addBoundTableRow("Preset Time (PT)", "preset_ms", ptSpin);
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

void PropertiesPanel::addComparisonRow(NodeBase* node)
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
    QLineEdit* varEdit = new QLineEdit(node->getProperty("variableName").toString());
    connect(varEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("variableName", t); notifyNodeChanged("variableName", t); } });
    addTableRow("Variable Name", varEdit);

    QComboBox* typeCombo = new QComboBox(); typeCombo->addItems(QStringList() << "Boolean" << "Integer" << "Float" << "Double");
    typeCombo->setCurrentText(node->getProperty("dataType").toString());
    connect(typeCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("dataType", t); notifyNodeChanged("dataType", t); } });
    addTableRow("Data Type", typeCombo);

    QLineEdit* valEdit = new QLineEdit(node->getProperty("initialValue").toString());
    connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("initialValue", t); notifyNodeChanged("initialValue", t); } });
    addBoundTableRow("Initial Value", "initialValue", valEdit, [node](const QVariant& v) {
        node->setProperty("initialValue", v);
    });

    QCheckBox* retCheck = new QCheckBox("Retentive");
    retCheck->setChecked(node->getProperty("retentive").toBool());
    connect(retCheck, &QCheckBox::toggled, this, [this, node](bool c) { if (!m_updating) { node->setProperty("retentive", c); notifyNodeChanged("retentive", c); } });
    addBoundTableRow("Retentive", "retentive", retCheck, [node](const QVariant& v) {
        node->setProperty("retentive", v.toBool());
    });
}
