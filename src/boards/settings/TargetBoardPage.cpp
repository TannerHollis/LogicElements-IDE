#include "stdafx.h"
#include "TargetBoardPage.h"
#include "../../utils/FormatBytes.h"
#include "le_addr.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtGui/QTextDocument>
#include <QtGui/QResizeEvent>
#include <QtCore/QtMath>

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
    m_queryLiveBtn = new QPushButton("Read from Board", boardGroup);
    m_queryLiveBtn->setToolTip("Ask the connected board what it is, and offer it here");
    actionsRow->addWidget(m_loadBtn);
    actionsRow->addWidget(m_saveBtn);
    actionsRow->addWidget(m_queryLiveBtn);
    boardLayout->addLayout(actionsRow);

    m_reviewBox = new QGroupBox("Changing the Board", boardGroup);
    m_reviewBox->setObjectName("boardChangeReview");
    QVBoxLayout* reviewLayout = new QVBoxLayout(m_reviewBox);
    m_reviewLabel = new QLabel(m_reviewBox);
    m_reviewLabel->setWordWrap(true);
    m_reviewLabel->setTextFormat(Qt::RichText);
    m_reviewLabel->installEventFilter(this);
    reviewLayout->addWidget(m_reviewLabel);
    QHBoxLayout* keepRow = new QHBoxLayout();
    m_keepBtn = new QPushButton(m_reviewBox);
    keepRow->addWidget(m_keepBtn);
    keepRow->addStretch();
    reviewLayout->addLayout(keepRow);
    m_reviewBox->setVisible(false);
    boardLayout->addWidget(m_reviewBox);

    QGroupBox* specBox = new QGroupBox("Hardware Limits && Capabilities (Set by Board Designer)", boardGroup);
    QFormLayout* specLayout = new QFormLayout(specBox);
    specLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    specLayout->setSpacing(6);

    m_archLabel = new QLabel(specBox);
    m_archLabel->setProperty("role", "heading");
    specLayout->addRow("Platform:", m_archLabel);

    m_timingCostLabel = new QLabel(specBox);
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
    m_featuresLabel->setProperty("role", "muted");
    specLayout->addRow("Enabled Features:", m_featuresLabel);

    boardLayout->addWidget(specBox);
    boardSubLayout->addWidget(boardGroup);
    boardSubLayout->addStretch();

    connect(m_boardCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &TargetBoardPage::boardChanged);
    connect(m_loadBtn, &QPushButton::clicked, this, &TargetBoardPage::loadProfileClicked);
    connect(m_saveBtn, &QPushButton::clicked, this, &TargetBoardPage::saveProfileClicked);
    connect(m_queryLiveBtn, &QPushButton::clicked, this, &TargetBoardPage::queryLiveClicked);
    connect(m_keepBtn, &QPushButton::clicked, this, &TargetBoardPage::keepClicked);
}

bool TargetBoardPage::eventFilter(QObject* watched, QEvent* event)
{
    // In a scroll area, a label that wraps is given too little height, and its last line is cut off
    if (watched == m_reviewLabel && event->type() == QEvent::Resize) {
        QTextDocument doc;
        doc.setDefaultFont(m_reviewLabel->font());
        doc.setHtml(m_reviewLabel->text());
        doc.setTextWidth(m_reviewLabel->contentsRect().width());
        const int height = qCeil(doc.size().height()) + m_reviewLabel->contentsMargins().top() + m_reviewLabel->contentsMargins().bottom();
        if (height != m_reviewLabel->minimumHeight()) m_reviewLabel->setMinimumHeight(height);
    }
    return QWidget::eventFilter(watched, event);
}

void TargetBoardPage::setExtraBoard(const QString& kind, const QString& name)
{
    const QString text = kind == "live" ? QString("On the cable: %1").arg(name) : QString("From a file: %1").arg(name);
    m_boardCombo->blockSignals(true);
    const int index = m_boardCombo->findData(kind);
    if (index >= 0) m_boardCombo->setItemText(index, text);
    else m_boardCombo->insertItem(0, text, kind);
    m_boardCombo->blockSignals(false);
}

void TargetBoardPage::selectData(const QString& data)
{
    const int index = m_boardCombo->findData(data);
    if (index < 0) return;
    m_boardCombo->blockSignals(true);
    m_boardCombo->setCurrentIndex(index);
    m_boardCombo->blockSignals(false);
}

void TargetBoardPage::showReview(const QString& html, const QString& projectBoard)
{
    m_reviewLabel->setText(html);
    QResizeEvent resize(m_reviewLabel->size(), m_reviewLabel->size());
    eventFilter(m_reviewLabel, &resize); // the height for this text
    m_keepBtn->setText(QString("Keep %1").arg(projectBoard));
    m_reviewBox->setVisible(true);
}

void TargetBoardPage::hideReview()
{
    m_reviewBox->setVisible(false);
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

    m_boardCombo->addItem(QString("This project's board: %1").arg(currentProfile.name()), "custom");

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
    m_slotLabel->setText(QString("%1 Program | %2 for Kept Values (%3 Instructions max)")
                         .arg(LogicElements::formatBytes(lim.slotSizeBytes))
                         .arg(LogicElements::formatBytes(lim.nvramTotalBytes))
                         .arg(lim.slotSizeBytes / 8));
    m_dinLabel->setText(QString("%1 Digital Inputs, %2 Digital Outputs")
                        .arg(lim.digitalInputs)
                        .arg(lim.digitalOutputs));
    m_ainLabel->setText(QString("%1 Analog Inputs, %2 Analog Outputs")
                        .arg(lim.analogInputs)
                        .arg(lim.analogOutputs));
    m_registersLabel->setText(QString("Dynamic Registers (bounded by RAM Workspace %1) • Wire Limits: %2 %B, %3 %F, %4 %N, %5 %C")
                              .arg(LogicElements::formatBytes(lim.workspaceBytes))
                              .arg(LE_ARCH_MAX_BOOL_REGS).arg(LE_ARCH_MAX_FLOATS).arg(LE_ARCH_MAX_INT_REGS).arg(LE_ARCH_MAX_COMPLEX));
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
