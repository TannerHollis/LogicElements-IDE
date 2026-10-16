#include "stdafx.h"
#include "TargetBoardPage.h"
#include "../../Common.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>

TargetBoardPage::TargetBoardPage(const BoardProfile& currentProfile, QWidget* parent)
    : QWidget(parent)
    , m_boardCombo(nullptr)
    , m_loadBtn(nullptr)
    , m_saveBtn(nullptr)
    , m_queryLiveBtn(nullptr)
    , m_archLabel(nullptr)
    , m_timingCostLabel(nullptr)
    , m_slotLabel(nullptr)
    , m_dinLabel(nullptr)
    , m_ainLabel(nullptr)
    , m_registersLabel(nullptr)
    , m_timersLabel(nullptr)
    , m_featuresLabel(nullptr)
{
    setupUI();
    initProfiles(currentProfile);
    updateSpecsPreview(currentProfile);
}

void TargetBoardPage::setupUI()
{
    QVBoxLayout* boardSubLayout = new QVBoxLayout(this);
    boardSubLayout->setSpacing(10);
    boardSubLayout->setContentsMargins(6, 6, 6, 6);

    QGroupBox* boardGroup = new QGroupBox("Target Microcontroller Board", this);
    QVBoxLayout* boardLayout = new QVBoxLayout(boardGroup);
    boardLayout->setSpacing(10);

    QHBoxLayout* comboRow = new QHBoxLayout();
    QLabel* targetLbl = new QLabel("Active Board Profile:", boardGroup);
    targetLbl->setFixedWidth(130);
    comboRow->addWidget(targetLbl);

    m_boardCombo = new QComboBox(boardGroup);
    comboRow->addWidget(m_boardCombo, 1);
    boardLayout->addLayout(comboRow);

    QHBoxLayout* actionsRow = new QHBoxLayout();
    m_loadBtn = new QPushButton("Load Profile (.leconfig)...", boardGroup);
    m_saveBtn = new QPushButton("Export Profile...", boardGroup);
    m_queryLiveBtn = new QPushButton("Query Live MCU", boardGroup);
    actionsRow->addWidget(m_loadBtn);
    actionsRow->addWidget(m_saveBtn);
    actionsRow->addWidget(m_queryLiveBtn);
    boardLayout->addLayout(actionsRow);

    QGroupBox* specBox = new QGroupBox("Hardware Limits & Capabilities (Set by Board Designer)", boardGroup);
    QFormLayout* specLayout = new QFormLayout(specBox);
    specLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    specLayout->setSpacing(6);

    m_archLabel = new QLabel(specBox);
    m_archLabel->setStyleSheet("color: #4fc3f7; font-weight: bold;");
    specLayout->addRow("Platform:", m_archLabel);

    m_timingCostLabel = new QLabel(specBox);
    m_timingCostLabel->setStyleSheet("color: #ce9178;");
    specLayout->addRow("Execution Speed:", m_timingCostLabel);

    m_slotLabel = new QLabel(specBox);
    specLayout->addRow("Flash Program Space:", m_slotLabel);

    m_dinLabel = new QLabel(specBox);
    specLayout->addRow("Digital I/O Limit:", m_dinLabel);

    m_ainLabel = new QLabel(specBox);
    specLayout->addRow("Analog Channels Limit:", m_ainLabel);

    m_registersLabel = new QLabel(specBox);
    specLayout->addRow("Internal Registers:", m_registersLabel);

    m_timersLabel = new QLabel(specBox);
    specLayout->addRow("Timers & Counters:", m_timersLabel);

    m_featuresLabel = new QLabel(specBox);
    m_featuresLabel->setStyleSheet("color: #81c784;");
    specLayout->addRow("Enabled Features:", m_featuresLabel);

    boardLayout->addWidget(specBox);
    boardSubLayout->addWidget(boardGroup);
    boardSubLayout->addStretch();

    connect(m_boardCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &TargetBoardPage::boardChanged);
    connect(m_loadBtn, &QPushButton::clicked, this, &TargetBoardPage::loadProfileClicked);
    connect(m_saveBtn, &QPushButton::clicked, this, &TargetBoardPage::saveProfileClicked);
    connect(m_queryLiveBtn, &QPushButton::clicked, this, &TargetBoardPage::queryLiveClicked);
}

void TargetBoardPage::initProfiles(const BoardProfile& currentProfile)
{
    m_boardCombo->blockSignals(true);
    m_boardCombo->clear();

    auto userConfigs = BoardProfile::loadUserConfigs();
    if (!userConfigs.isEmpty()) {
        for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
            m_boardCombo->addItem(QString("%1 (User Config)").arg(it.key()), QString("user:%1").arg(it.key()));
        }
    }

    auto builtins = BoardProfile::builtinProfiles();
    for (auto it = builtins.begin(); it != builtins.end(); ++it) {
        m_boardCombo->addItem(it.key(), QString("builtin:%1").arg(it.key()));
    }

    m_boardCombo->addItem("Custom (Project Embedded)", "custom");

    QString curName = currentProfile.name().trimmed();
    bool selected = false;
    for (int i = 0; i < m_boardCombo->count(); ++i) {
        QString data = m_boardCombo->itemData(i).toString();
        if (data == QString("user:%1").arg(curName) || data == QString("builtin:%1").arg(curName)) {
            m_boardCombo->setCurrentIndex(i);
            selected = true;
            break;
        }
    }
    if (!selected && !curName.isEmpty()) {
        for (int i = 0; i < m_boardCombo->count(); ++i) {
            if (m_boardCombo->itemText(i).contains(curName, Qt::CaseInsensitive)) {
                m_boardCombo->setCurrentIndex(i);
                selected = true;
                break;
            }
        }
    }
    if (!selected) {
        int customIdx = m_boardCombo->findData("custom");
        if (customIdx >= 0) m_boardCombo->setCurrentIndex(customIdx);
    }
    m_boardCombo->blockSignals(false);
}

void TargetBoardPage::updateSpecsPreview(const BoardProfile& profile)
{
    BoardLimits lim = profile.limits();
    BoardFeatures feat = profile.features();

    m_archLabel->setText(profile.name());
    if (m_timingCostLabel) {
        if (lim.nsPerAbstractCycle > 0) {
            m_timingCostLabel->setText(QString("%1 ns / step (e.g. 1000 steps: %2 µs)")
                                       .arg(lim.nsPerAbstractCycle)
                                       .arg(lim.nsPerAbstractCycle * 1000 / 1000.0, 0, 'f', 1));
        } else {
            m_timingCostLabel->setText("Unspecified (No timing budget check)");
        }
    }
    m_slotLabel->setText(QString("%1 Program | %2 Slot NVRAM (%3 Instructions max)")
                         .arg(LogicElements::formatBytes(lim.slotSizeBytes))
                         .arg(LogicElements::formatBytes(lim.slotNvramBytes > 0 ? lim.slotNvramBytes : 4096))
                         .arg(lim.slotSizeBytes / 8));
    m_dinLabel->setText(QString("%1 Digital Inputs, %2 Digital Outputs")
                        .arg(lim.digitalInputs)
                        .arg(lim.digitalOutputs));
    m_ainLabel->setText(QString("%1 Analog Channels (12-bit ADC / Scaled Float)")
                        .arg(lim.analogInputs));
    m_registersLabel->setText(QString("Dynamic Registers (bounded by RAM Workspace %1) • Wire Limits: 8192 %M, 16384 %R, 4096 %I, 4096 %C")
                              .arg(LogicElements::formatBytes(lim.workspaceBytes)));
    m_timersLabel->setText(QString("Allocated dynamically in RAM Workspace (%1) • TON, TOF, TP, CTU, CTD, CTUD")
                           .arg(LogicElements::formatBytes(lim.workspaceBytes)));

    QStringList features;
    if (feat.protection) features.append("Protection Relays (87/21/51)");
    if (feat.serialBus) features.append(QString("High-Speed Serial (I2C x%1, SPI x%2)").arg(feat.i2cDevices).arg(feat.spiDevices));
    if (feat.dsp) features.append(QString("DSP Filters (%1)").arg(lim.dspFilters));
    if (feat.complex) features.append("Complex Math");
    if (feat.analog) features.append("Analog Subsystem");
    if (feat.fpu || lim.floats > 0) features.append("Hardware FPU");
    m_featuresLabel->setText(features.join(" • "));
}
