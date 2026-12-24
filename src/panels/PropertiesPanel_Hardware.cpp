#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../boards/BoardProfile.h"
#include "../elements/ElementSpec.h"
#include "../nodes/NodeBase.h"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>

// The rows that depend on the board

void PropertiesPanel::addPinRow(NodeBase* node, const SettingSpec& setting)
{
    // The first pin, which the description gives, says of which kind they are
    PinKind kind = PinKind::DigitalInput;
    int index = 0;
    BoardProfile::parsePinAddress(setting.value.toString(), &kind, &index);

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

    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, setting, kind, combo](int row) {
        const int chosen = combo->itemData(row).toInt();
        if (m_updating || row < 0 || chosen < 0) return;
        const QString address = BoardProfile::pinAddress(kind, chosen);
        // The element is named like its pin
        if (const SettingSpec* alias = ElementSpecs::find(node->nodeType())->setting("alias")) applySetting(node, *alias, m_boardProfile.getPinAlias(address));
        applySetting(node, setting, address);
        scheduleUpdateProperties();
    });
    addTableRow(setting.label, combo);
}

void PropertiesPanel::addPulseRow(NodeBase* node)
{
    QPushButton* button = new QPushButton("Pulse (1s)");
    button->setToolTip("Turns this output of the board on for 1 second, even against the running program. Asks first.");
    connect(button, &QPushButton::clicked, this, [this, node]() {
        emit pulseRequested(node->getProperty("address").toString().trimmed(), 1.0f); // the board doesn't know names of more than 7 characters
    });
    addTableRow("Hardware Pulse", button);
}

void PropertiesPanel::addBusDeviceRows(NodeBase* node, const QString& label, const QString& name, int count)
{
    addTableRow("Status", "Not supported yet. These settings have no effect.");
    SettingSpec device;
    device.key = "bus";
    device.label = label;
    device.kind = SettingSpec::Kind::Word;
    device.bindable = false;
    for (int i = 0; i < (count > 0 ? count : 4); ++i) {
        device.choices << QString("%1_%2").arg(name).arg(i);
        device.choiceValues << i;
    }
    addSettingRow(node, device);
}

void PropertiesPanel::addI2cDeviceRows(NodeBase* node)
{
    addBusDeviceRows(node, "I2C Device", "i2c", m_boardProfile.features().i2cDevices);
}

void PropertiesPanel::addSpiDeviceRows(NodeBase* node)
{
    addBusDeviceRows(node, "SPI Device", "spi", m_boardProfile.features().spiDevices);
}
