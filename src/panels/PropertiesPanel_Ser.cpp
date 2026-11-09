#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../elements/LogicNodes.h"
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>

using namespace LogicElements;

void PropertiesPanel::populateSerAndEventRecorderProperties(NodeBase* node)
{
    if (!node) return;

    bool isBoolReg = (qobject_cast<BoolRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "BOOLREGISTER");
    bool isDigitalIO = (node->nodeType().toUpper() == "DIGITALOUTPUT") || (node->nodeType().toUpper() == "OUTPUT") ||
                       (node->nodeType().toUpper() == "DIGITALINPUT") || (node->nodeType().toUpper() == "INPUT");
    bool isRegister = isBoolReg ||
                      (qobject_cast<IntRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "INTREGISTER") ||
                      (qobject_cast<FloatRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "FLOATREGISTER") ||
                      (qobject_cast<ComplexRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "COMPLEXREGISTER");

    // SER Monitoring: applicable to boolean registers and digital I/O
    if (isBoolReg || isDigitalIO) {
        QCheckBox* serCheck = new QCheckBox("Monitor in SER Buffer");
        serCheck->setChecked(node->isSerEnabled());

        QComboBox* serTriggerCombo = new QComboBox();
        serTriggerCombo->addItem("Rising Edge", "rising");
        serTriggerCombo->addItem("Falling Edge", "falling");
        serTriggerCombo->addItem("Both Edges", "both");
        QString curTrig = node->serTrigger().toLower();
        if (curTrig == "falling") serTriggerCombo->setCurrentIndex(1);
        else if (curTrig == "both") serTriggerCombo->setCurrentIndex(2);
        else serTriggerCombo->setCurrentIndex(0);
        serTriggerCombo->setEnabled(node->isSerEnabled());

        connect(serCheck, &QCheckBox::toggled, this, [this, node, serTriggerCombo](bool checked) {
            if (!m_updating && node) {
                node->setSerEnabled(checked);
                serTriggerCombo->setEnabled(checked);
                notifyNodeChanged("ser", checked);
                notifyNodeChanged("serEnabled", checked);
            }
        });

        connect(serTriggerCombo, &QComboBox::currentIndexChanged, this, [this, node, serTriggerCombo](int idx) {
            if (!m_updating && node && idx >= 0) {
                QString trig = serTriggerCombo->itemData(idx).toString();
                node->setSerTrigger(trig);
                notifyNodeChanged("serTrigger", trig);
                notifyNodeChanged("ser_trigger", trig);
            }
        });

        addTableRow("SER Monitored", serCheck);
        addTableRow("SER Edge", serTriggerCombo);
    }

    // Event Recorder (Oscillography): registers only allowed for monitored channels
    if (isRegister) {
        QWidget* recLevelsWidget = new QWidget();
        QHBoxLayout* recLevelsLayout = new QHBoxLayout(recLevelsWidget);
        recLevelsLayout->setContentsMargins(2, 2, 2, 2);
        recLevelsLayout->setSpacing(8);

        QCheckBox* l1Check = new QCheckBox("L1 (Fast)");
        l1Check->setChecked(node->isEventRecEnabledForLevel(1));
        connect(l1Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(1, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l1Check);

        QCheckBox* l2Check = new QCheckBox("L2 (Med)");
        l2Check->setChecked(node->isEventRecEnabledForLevel(2));
        connect(l2Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(2, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l2Check);

        QCheckBox* l3Check = new QCheckBox("L3 (Slow)");
        l3Check->setChecked(node->isEventRecEnabledForLevel(3));
        connect(l3Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(3, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l3Check);

        addTableRow("Event Recorder Levels", recLevelsWidget);
    }
}
