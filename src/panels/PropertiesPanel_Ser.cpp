#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/ElementSpec.h"
#include "../nodes/NodeBase.h"
#include <QtCore/QSet>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>

// The marks for the recorders: the list of events (SER), and the event recorder, which keeps waveforms

void PropertiesPanel::addRecorderRows(NodeBase* node)
{
    static const QSet<QString> events{"BOOLREGISTER", "DIGITALINPUT", "INPUT", "DIGITALOUTPUT", "OUTPUT"}; // on or off
    static const QSet<QString> waveforms{"BOOLREGISTER", "INTREGISTER", "FLOATREGISTER", "COMPLEXREGISTER"};
    const QString type = node->nodeType().toUpper();
    if (events.contains(type)) addSerRows(node);
    if (waveforms.contains(type)) addEventRecorderRow(node);
}

void PropertiesPanel::addSerRows(NodeBase* node)
{
    QCheckBox* monitored = new QCheckBox("Monitor in SER Buffer");
    monitored->setChecked(node->isSerEnabled());
    addTableRow("SER Monitored", monitored);

    SettingSpec edge;
    edge.key = "serTrigger";
    edge.label = "SER Edge";
    edge.kind = SettingSpec::Kind::Word;
    edge.choices = QStringList{"Rising Edge", "Falling Edge", "Both Edges"};
    edge.choiceValues = QVariantList{"rising", "falling", "both"};
    edge.through(&NodeBase::serTrigger, &NodeBase::setSerTrigger);
    QWidget* edges = makeChoiceEditor(node, edge);
    edges->setEnabled(node->isSerEnabled());
    addTableRow(edge.label, edges);

    connect(monitored, &QCheckBox::toggled, this, [this, node, edges](bool on) {
        if (m_updating) return;
        node->setSerEnabled(on);
        edges->setEnabled(on);
        notifyNodeChanged("serEnabled", on);
    });
}

void PropertiesPanel::addEventRecorderRow(NodeBase* node)
{
    QWidget* levels = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(levels);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(8);
    const QStringList names{"L1 (Fast)", "L2 (Med)", "L3 (Slow)"};
    for (int level = 1; level <= names.size(); ++level) {
        QCheckBox* check = new QCheckBox(names[level - 1]);
        check->setChecked(node->isEventRecEnabledForLevel(level));
        connect(check, &QCheckBox::toggled, this, [this, node, level](bool on) {
            if (m_updating) return;
            node->setEventRecLevelEnabled(level, on);
            notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
        });
        layout->addWidget(check);
    }
    addTableRow("Event Recorder Levels", levels);
}
