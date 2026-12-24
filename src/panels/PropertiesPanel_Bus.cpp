#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../boards/BoardProfile.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QComboBox>

using namespace LogicElements;

void PropertiesPanel::populateI2CProperties(NodeBase* node)
{
    addTableRow("Status", "Not supported yet. These settings have no effect.");
    int numI2c = m_boardProfile.features().i2cDevices;
    if (numI2c <= 0) numI2c = 4;
    QStringList i2cItems;
    for (int i = 0; i < numI2c; ++i) {
        i2cItems << QString("i2c_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(i2cItems);
    int currentBus = node->getProperty("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < i2cItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("I2C Device", busCombo);

    QString devAddr = node->getProperty("dev_addr", "0x48").toString();
    QLineEdit* devEdit = new QLineEdit(devAddr);
    connect(devEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("dev_addr", t); notifyNodeChanged("dev_addr", t); } });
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

    int curPoll = node->getProperty("poll_rate_ms", 100).toInt();
    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(1, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(curPoll);
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("poll_rate_ms", v); notifyNodeChanged("poll_rate_ms", v); } });
    addBoundTableRow("Poll Rate", "poll_rate_ms", pollSpin, [node](const QVariant& v) {
        node->setProperty("poll_rate_ms", v.toInt());
    });
}

void PropertiesPanel::populateSpiProperties(NodeBase* node)
{
    addTableRow("Status", "Not supported yet. These settings have no effect.");
    int numSpi = m_boardProfile.features().spiDevices;
    if (numSpi <= 0) numSpi = 4;
    QStringList spiItems;
    for (int i = 0; i < numSpi; ++i) {
        spiItems << QString("spi_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(spiItems);
    int currentBus = node->getProperty("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < spiItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("SPI Device", busCombo);

    int curCs = node->getProperty("cs_pin", 10).toInt();
    QSpinBox* csSpin = new QSpinBox(); csSpin->setRange(0, 64); csSpin->setValue(curCs);
    connect(csSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("cs_pin", v); notifyNodeChanged("cs_pin", v); } });
    addBoundTableRow("CS GPIO Pin", "cs_pin", csSpin, [node](const QVariant& v) {
        node->setProperty("cs_pin", v.toInt());
    });

    QComboBox* spdCombo = new QComboBox(); spdCombo->addItems(QStringList() << "1 MHz" << "4 MHz" << "8 MHz" << "16 MHz" << "25 MHz");
    spdCombo->setCurrentText(node->getProperty("speed", "4 MHz").toString());
    connect(spdCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& s) { if (!m_updating) { node->setProperty("speed", s); notifyNodeChanged("speed", s); } });
    addTableRow("Clock Speed", spdCombo);

    QComboBox* modeCombo = new QComboBox(); modeCombo->addItems(QStringList() << "Mode 0 (CPOL=0, CPHA=0)" << "Mode 1 (CPOL=0, CPHA=1)" << "Mode 2 (CPOL=1, CPHA=0)" << "Mode 3 (CPOL=1, CPHA=1)");
    modeCombo->setCurrentIndex(node->getProperty("mode", 0).toInt());
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("mode", i); notifyNodeChanged("mode", i); } });
    addTableRow("SPI Mode", modeCombo);

    int curPoll = node->getProperty("poll_rate_ms", 0).toInt();
    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(0, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(curPoll);
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setProperty("poll_rate_ms", v); notifyNodeChanged("poll_rate_ms", v); } });
    addBoundTableRow("Poll Rate", "poll_rate_ms", pollSpin, [node](const QVariant& v) {
        node->setProperty("poll_rate_ms", v.toInt());
    });
}
