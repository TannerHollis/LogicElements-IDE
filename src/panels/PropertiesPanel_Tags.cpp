#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

using namespace LogicElements;

void PropertiesPanel::populateTagProperties(TagNode* node)
{
    // Tag Name
    QLineEdit* tagEdit = new QLineEdit(node->tagName());
    connect(tagEdit, &QLineEdit::textChanged, this, [this, node](const QString& txt) {
        if (!m_updating) {
            node->setTagName(txt);
            notifyNodeChanged("tagName", txt);
        }
    });
    addTableRow("Tag Name", tagEdit);

    // Direction (Send / Receive)
    QComboBox* dirCombo = new QComboBox();
    dirCombo->addItem("Send (Publisher)", "send");
    dirCombo->addItem("Receive (Subscriber)", "receive");
    int dirIdx = (node->direction().toLower() == "receive") ? 1 : 0;
    dirCombo->setCurrentIndex(dirIdx);
    connect(dirCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, dirCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString dir = dirCombo->itemData(idx).toString();
            node->setDirection(dir);
            notifyNodeChanged("direction", dir);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Direction", dirCombo);

    // Data Type
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
    if (node->tagDataType() == DataType::Integer) typeCombo->setCurrentIndex(1);
    else if (node->tagDataType() == DataType::Float) typeCombo->setCurrentIndex(2);
    else if (node->tagDataType() == DataType::Complex) typeCombo->setCurrentIndex(3);
    else typeCombo->setCurrentIndex(0);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, typeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(idx).toInt());
            node->setTagDataType(dt);
            notifyNodeChanged("dataType", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);

    // Linked Navigation section
    if (node->isSender()) {
        auto recs = node->findMatchingReceivers();
        if (recs.isEmpty()) {
            const auto& theme = ThemeManager::instance()->currentTheme();
            QLabel* lbl = new QLabel("No receivers linked");
            lbl->setStyleSheet(QString("color: %1; font-style: italic;").arg(theme.textSecondary.name()));
            addTableRow("Linked Receivers", lbl);
        } else {
            QWidget* container = new QWidget();
            QVBoxLayout* l = new QVBoxLayout(container);
            l->setContentsMargins(0, 0, 0, 0);
            l->setSpacing(2);
            for (const auto& r : recs) {
                QPushButton* btn = new QPushButton(QString("Go to: %1 (%2, %3)")
                    .arg(r.sheetName)
                    .arg(qRound(r.node->pos().x()))
                    .arg(qRound(r.node->pos().y())));
                btn->setCursor(Qt::PointingHandCursor);
                btn->setStyleSheet("text-align: left; padding: 3px 6px; font-size: 11px;");
                connect(btn, &QPushButton::clicked, this, [node, r]() {
                    emit node->tagNavigationRequested(r.node);
                });
                l->addWidget(btn);
            }
            addTableRow(QString("Linked Receivers (%1)").arg(recs.size()), container);
        }
    } else { // Receiver
        auto senders = node->findMatchingSenders();
        if (senders.isEmpty()) {
            const auto& theme = ThemeManager::instance()->currentTheme();
            QLabel* lbl = new QLabel("No publisher found");
            lbl->setStyleSheet(QString("color: %1; font-style: italic;").arg(theme.textSecondary.name()));
            addTableRow("Publisher", lbl);
        } else {
            TagNode::TagTargetInfo s = senders.first();
            QPushButton* btn = new QPushButton(QString("Go to: %1 (%2, %3)")
                .arg(s.sheetName)
                .arg(qRound(s.node->pos().x()))
                .arg(qRound(s.node->pos().y())));
            btn->setCursor(Qt::PointingHandCursor);
            btn->setStyleSheet("text-align: left; padding: 3px 6px; font-size: 11px;");
            connect(btn, &QPushButton::clicked, this, [node, s]() {
                emit node->tagNavigationRequested(s.node);
            });
            addTableRow("Publisher", btn);
        }
    }
}

void PropertiesPanel::populatePortInputProperties(PortInputNode* inPort)
{
    if (!inPort) return;

    // Port Name
    QLineEdit* nameEdit = new QLineEdit(inPort->portName(), this);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, inPort](const QString& text) {
        if (!m_updating && inPort) {
            inPort->setPortName(text);
            notifyNodeChanged("port_name", text);
        }
    });
    addTableRow("Port Name", nameEdit);

    // Data Type
    QComboBox* typeCombo = new QComboBox(this);
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));

    DataType curType = inPort->portDataType();
    int idx = typeCombo->findData(static_cast<int>(curType));
    if (idx >= 0) typeCombo->setCurrentIndex(idx);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, inPort, typeCombo](int index) {
        if (!m_updating && inPort && index >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(index).toInt());
            inPort->setPortDataType(dt);
            notifyNodeChanged("data_type", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);
}

void PropertiesPanel::populatePortOutputProperties(PortOutputNode* outPort)
{
    if (!outPort) return;

    // Port Name
    QLineEdit* nameEdit = new QLineEdit(outPort->portName(), this);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, outPort](const QString& text) {
        if (!m_updating && outPort) {
            outPort->setPortName(text);
            notifyNodeChanged("port_name", text);
        }
    });
    addTableRow("Port Name", nameEdit);

    // Data Type
    QComboBox* typeCombo = new QComboBox(this);
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));

    DataType curType = outPort->portDataType();
    int idx = typeCombo->findData(static_cast<int>(curType));
    if (idx >= 0) typeCombo->setCurrentIndex(idx);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, outPort, typeCombo](int index) {
        if (!m_updating && outPort && index >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(index).toInt());
            outPort->setPortDataType(dt);
            notifyNodeChanged("data_type", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);
}
