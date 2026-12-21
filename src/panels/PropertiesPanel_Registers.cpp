#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/LogicNodes.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QCheckBox>
#include <cmath>

using namespace LogicElements;

// =============================================================================
// Memory Register and Constant Element Properties
// =============================================================================

void PropertiesPanel::addRetentiveRow(NodeBase* node)
{
    auto* keep = new QCheckBox("Keep through a restart");
    keep->setChecked(node->getProperty("retentive").toBool());
    keep->setToolTip("The board restores the value when it loads the program. Its firmware has to save the values, "
                     "for example with le_nvram_save_regs.");
    connect(keep, &QCheckBox::toggled, this, [this, node](bool on) {
        if (m_updating) return;
        node->setProperty("retentive", on);
        notifyNodeChanged("retentive", on);
    });
    addTableRow("Retentive", keep);
}

void PropertiesPanel::populateBoolRegisterProperties(BoolRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. MOTOR_RUN");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
    addRetentiveRow(node);
}

void PropertiesPanel::populateIntRegisterProperties(IntRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. COUNT");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
    addRetentiveRow(node);
}

void PropertiesPanel::populateFloatRegisterProperties(FloatRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. TEMP_SETPT");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
    addRetentiveRow(node);
}

void PropertiesPanel::populateComplexRegisterProperties(ComplexRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. V_PHASOR");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
    addRetentiveRow(node);
}

void PropertiesPanel::populateConstantProperties(ConstantNode* node)
{
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    if (node->dataType() == DataType::Integer) typeCombo->setCurrentIndex(1);
    else if (node->dataType() == DataType::Float) typeCombo->setCurrentIndex(2);
    else typeCombo->setCurrentIndex(0);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, typeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(idx).toInt());
            node->setDataType(dt);
            notifyNodeChanged("dataType", static_cast<int>(dt));
            notifyNodeChanged("value", node->value());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);

    if (node->dataType() == DataType::Boolean) {
        QComboBox* valCombo = new QComboBox();
        valCombo->addItem("0 (False / Low)", 0);
        valCombo->addItem("1 (True / High)", 1);
        valCombo->setCurrentIndex(node->value().toInt() != 0 ? 1 : 0);
        connect(valCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, valCombo](int i) {
            if (!m_updating) {
                int val = valCombo->itemData(i).toInt();
                node->setValue(val != 0);
                notifyNodeChanged("value", val != 0);
            }
        });
        addBoundTableRow("Constant Value", "value", valCombo);
    } else if (node->dataType() == DataType::Float) {
        QString initValStr;
        QVariant raw = node->getRawProperty("value");
        if (raw.typeId() == QMetaType::Double || raw.typeId() == QMetaType::Float) {
            double d = raw.toDouble();
            initValStr = (std::floor(d) == d) ? QString::number(d, 'f', 1) : QString::number(d, 'g', 6);
        } else {
            initValStr = raw.toString();
        }
        QLineEdit* valEdit = new QLineEdit(initValStr);
        valEdit->setPlaceholderText("e.g. 3.1415, @MY_VAR");
        connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                node->setValue(text);
                notifyNodeChanged("value", text);
            }
        });
        connect(valEdit, &QLineEdit::editingFinished, this, [this, node]() {
            if (!m_updating && node && node->hasPropertyVariable("value")) {
                scheduleUpdateProperties();
            }
        });
        addBoundTableRow("Constant Value", "value", valEdit);
    } else {
        QLineEdit* valEdit = new QLineEdit(node->getRawProperty("value").toString());
        valEdit->setPlaceholderText("e.g. 42, @MY_VAR");
        connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                node->setValue(text);
                notifyNodeChanged("value", text);
            }
        });
        connect(valEdit, &QLineEdit::editingFinished, this, [this, node]() {
            if (!m_updating && node && node->hasPropertyVariable("value")) {
                scheduleUpdateProperties();
            }
        });
        addBoundTableRow("Constant Value", "value", valEdit);
    }
}
