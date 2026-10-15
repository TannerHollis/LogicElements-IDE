#include "stdafx.h"
#include "BoardPanel.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QMenu>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtCore/QRegularExpression>

BoardPanel::BoardPanel(QWidget* parent)
    : QWidget(parent)
    , m_profile(BoardProfile::createDefaultSTM32())
    , m_liveProfile()
    , m_discoveryBanner(nullptr)
    , m_discoveryLabel(nullptr)
    , m_applyDiscoveredBtn(nullptr)
    , m_saveDiscoveredBtn(nullptr)
    , m_dismissDiscoveredBtn(nullptr)
    , m_targetGroup(nullptr)
    , m_boardNameLabel(nullptr)
    , m_boardArchLabel(nullptr)
    , m_slotStatusLabel(nullptr)
    , m_switchSlotBtn(nullptr)
    , m_protectionBadge(nullptr)
    , m_serialBusBadge(nullptr)
    , m_dspBadge(nullptr)
    , m_complexBadge(nullptr)
    , m_fpuBadge(nullptr)
    , m_analogBadge(nullptr)
    , m_validationStatusLabel(nullptr)
    , m_meterGroup(nullptr)
    , m_slotBar(nullptr)
    , m_workspaceBar(nullptr)
    , m_nvramBar(nullptr)
    , m_dinBar(nullptr)
    , m_doutBar(nullptr)
    , m_ainBar(nullptr)
    , m_dynamicRegsLabel(nullptr)
    , m_boolRegsBar(nullptr)
    , m_intRegsBar(nullptr)
    , m_floatsBar(nullptr)
    , m_complexRegsBar(nullptr)
    , m_timingGroup(nullptr)
    , m_timingModelLabel(nullptr)
    , m_timingPeriodLabel(nullptr)
    , m_timingWorstLabel(nullptr)
    , m_timingMarginLabel(nullptr)
    , m_multiRateDomainsLabel(nullptr)
    , m_timingFeasibleBadge(nullptr)
    , m_queryTimingBtn(nullptr)
    , m_securityBadge(nullptr)
    , m_containerBadge(nullptr)
    , m_nvramHealthLabel(nullptr)
{
    setupUI();
    setProfile(m_profile);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &BoardPanel::applyTheme);
}

void BoardPanel::setupUI()
{
    const auto& theme = ThemeManager::instance()->currentTheme();

    QVBoxLayout* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setStyleSheet("QScrollArea { background: transparent; border: none; }");

    QWidget* container = new QWidget(scrollArea);
    container->setStyleSheet("background: transparent;");
    QVBoxLayout* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(6, 6, 6, 6);
    mainLayout->setSpacing(8);

    // =========================================================================
    // 0. Live Hardware Discovery Banner (Shown when target board is detected)
    // =========================================================================
    m_discoveryBanner = new QFrame(container);
    m_discoveryBanner->setObjectName("discoveryBanner");
    QVBoxLayout* bannerLayout = new QVBoxLayout(m_discoveryBanner);
    bannerLayout->setContentsMargins(8, 6, 8, 6);
    bannerLayout->setSpacing(4);

    QHBoxLayout* bannerTopRow = new QHBoxLayout();
    m_discoveryLabel = new QLabel(m_discoveryBanner);
    m_discoveryLabel->setWordWrap(true);
    m_discoveryLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bannerTopRow->addWidget(m_discoveryLabel, 1);

    m_dismissDiscoveredBtn = new QPushButton("X", m_discoveryBanner);
    m_dismissDiscoveredBtn->setFixedSize(18, 18);
    m_dismissDiscoveredBtn->setCursor(Qt::PointingHandCursor);
    connect(m_dismissDiscoveredBtn, &QPushButton::clicked, this, &BoardPanel::hideDiscoveredBanner);
    bannerTopRow->addWidget(m_dismissDiscoveredBtn);
    bannerLayout->addLayout(bannerTopRow);

    QHBoxLayout* bannerBtnRow = new QHBoxLayout();
    m_applyDiscoveredBtn = new QPushButton("Use in Project", m_discoveryBanner);
    m_applyDiscoveredBtn->setCursor(Qt::PointingHandCursor);
    connect(m_applyDiscoveredBtn, &QPushButton::clicked, this, &BoardPanel::onApplyDiscoveredClicked);

    m_saveDiscoveredBtn = new QPushButton("Save to Configs...", m_discoveryBanner);
    m_saveDiscoveredBtn->setCursor(Qt::PointingHandCursor);
    connect(m_saveDiscoveredBtn, &QPushButton::clicked, this, &BoardPanel::onSaveDiscoveredClicked);

    bannerBtnRow->addWidget(m_applyDiscoveredBtn);
    bannerBtnRow->addWidget(m_saveDiscoveredBtn);
    bannerBtnRow->addStretch();
    bannerLayout->addLayout(bannerBtnRow);

    m_discoveryBanner->setVisible(false);
    mainLayout->addWidget(m_discoveryBanner);

    // =========================================================================
    // 1. Target Hardware Status Header
    // =========================================================================
    m_targetGroup = new QGroupBox("Target Hardware Status", container);
    QVBoxLayout* cardLayout = new QVBoxLayout(m_targetGroup);
    cardLayout->setContentsMargins(8, 8, 8, 8);
    cardLayout->setSpacing(6);

    // Header info: Board Name and Status Chip
    QHBoxLayout* nameRow = new QHBoxLayout();
    m_boardNameLabel = new QLabel(m_targetGroup);
    m_boardNameLabel->setStyleSheet("font-size: 13px; font-weight: bold;");
    nameRow->addWidget(m_boardNameLabel, 1);

    QLabel* targetChip = new QLabel("CONFIGURED TARGET", m_targetGroup);
    targetChip->setStyleSheet(QString("background-color: %1; color: %2; font-size: 9px; font-weight: bold; padding: 2px 6px; border-radius: 3px;")
                              .arg(theme.surfaceVariantBg.name(), theme.primaryAccent.name()));
    nameRow->addWidget(targetChip);
    cardLayout->addLayout(nameRow);

    m_boardArchLabel = new QLabel(m_targetGroup);
    cardLayout->addWidget(m_boardArchLabel);

    // Active Slot Status & Switcher
    QHBoxLayout* slotRow = new QHBoxLayout();
    slotRow->setSpacing(6);
    m_slotStatusLabel = new QLabel(m_targetGroup);
    m_slotStatusLabel->setText("Active Slot: Slot 0");
    slotRow->addWidget(m_slotStatusLabel, 1);

    m_switchSlotBtn = new QPushButton("Switch Slot...", m_targetGroup);
    m_switchSlotBtn->setToolTip("Switch the active executing configuration slot on the target microcontroller");
    m_switchSlotBtn->setCursor(Qt::PointingHandCursor);
    connect(m_switchSlotBtn, &QPushButton::clicked, this, &BoardPanel::onSwitchSlotClicked);
    slotRow->addWidget(m_switchSlotBtn);
    cardLayout->addLayout(slotRow);

    // Feature Badges Grid
    QGridLayout* badgeLayout = new QGridLayout();
    badgeLayout->setSpacing(4);
    m_protectionBadge = new QLabel(m_targetGroup);
    m_serialBusBadge = new QLabel(m_targetGroup);
    m_dspBadge = new QLabel(m_targetGroup);
    m_complexBadge = new QLabel(m_targetGroup);
    m_fpuBadge = new QLabel(m_targetGroup);
    m_analogBadge = new QLabel(m_targetGroup);
    m_containerBadge = new QLabel(m_targetGroup);
    m_securityBadge = new QLabel(m_targetGroup);

    badgeLayout->addWidget(m_protectionBadge, 0, 0);
    badgeLayout->addWidget(m_serialBusBadge, 0, 1);
    badgeLayout->addWidget(m_dspBadge, 0, 2);
    badgeLayout->addWidget(m_complexBadge, 1, 0);
    badgeLayout->addWidget(m_fpuBadge, 1, 1);
    badgeLayout->addWidget(m_analogBadge, 1, 2);
    badgeLayout->addWidget(m_containerBadge, 2, 0);
    badgeLayout->addWidget(m_securityBadge, 2, 1, 1, 2);
    cardLayout->addLayout(badgeLayout);

    mainLayout->addWidget(m_targetGroup);

    // =========================================================================
    // 2. Hardware Resource Capacities & Budget
    // =========================================================================
    m_meterGroup = new QGroupBox("Hardware Budget & Capacities", container);
    QVBoxLayout* meterLayout = new QVBoxLayout(m_meterGroup);
    meterLayout->setContentsMargins(8, 8, 8, 8);
    meterLayout->setSpacing(5);

    m_meterTitleLabels.clear();
    auto createMeterRow = [this, container, meterLayout](const QString& name, BudgetProgressBar*& bar) {
        QHBoxLayout* row = new QHBoxLayout();
        QLabel* title = new QLabel(name, container);
        title->setFixedWidth(100);
        m_meterTitleLabels.append(title);
        bar = new BudgetProgressBar(container);
        bar->setRange(0, 100);
        bar->setValue(0);
        row->addWidget(title);
        row->addWidget(bar, 1);
        meterLayout->addLayout(row);
    };

    createMeterRow("Flash Program:", m_slotBar);
    createMeterRow("RAM Workspace:", m_workspaceBar);
    if (m_workspaceBar) {
        m_workspaceBar->setColorMode(MeterColorMode::ThreeZoneRAM);
    }
    createMeterRow("Slot NVRAM:", m_nvramBar);
    m_nvramHealthLabel = new QLabel("NVRAM Health: 100% (Wear Leveling Active | 0 Erases)", container);
    m_nvramHealthLabel->setStyleSheet("font-size: 10px; color: #888888; padding-left: 2px;");
    m_nvramHealthLabel->setToolTip("Flash wear-leveling endurance telemetry for persistent NVRAM partition.");
    meterLayout->addWidget(m_nvramHealthLabel);
    createMeterRow("Digital Inputs:", m_dinBar);
    createMeterRow("Digital Outputs:", m_doutBar);
    createMeterRow("Analog Inputs:", m_ainBar);

    m_dynamicRegsLabel = new QLabel("Dynamic Registers: 0 %M | 0 %R | 0 %I | 0 %C (in RAM)", container);
    m_dynamicRegsLabel->setToolTip("Internal registers (%M booleans, %R floats, %I integers, %C complex) are allocated dynamically inside unified RAM workspace.");
    meterLayout->addWidget(m_dynamicRegsLabel);

    // Retain legacy meters for valid pointers
    m_boolRegsBar = new BudgetProgressBar(container); m_boolRegsBar->setVisible(false);
    m_intRegsBar = new BudgetProgressBar(container); m_intRegsBar->setVisible(false);
    m_floatsBar = new BudgetProgressBar(container); m_floatsBar->setVisible(false);
    m_complexRegsBar = new BudgetProgressBar(container); m_complexRegsBar->setVisible(false);

    m_validationStatusLabel = new QLabel("Design within hardware limits", m_meterGroup);
    m_validationStatusLabel->setWordWrap(true);
    m_validationStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    meterLayout->addWidget(m_validationStatusLabel);

    mainLayout->addWidget(m_meterGroup);

    // =========================================================================
    // 3. Execution & Cycle Timing Card
    // =========================================================================
    m_timingGroup = new QGroupBox("Execution & Cycle Timing", container);
    QVBoxLayout* timingLayout = new QVBoxLayout(m_timingGroup);
    timingLayout->setContentsMargins(8, 8, 8, 8);
    timingLayout->setSpacing(5);

    m_timingTitleLabels.clear();
    auto addTimingRow = [this](QVBoxLayout* layout, const QString& titleText, QLabel*& valLabel, const QString& tooltip) {
        QHBoxLayout* row = new QHBoxLayout();
        QLabel* title = new QLabel(titleText, m_timingGroup);
        title->setFixedWidth(90);
        title->setToolTip(tooltip);
        m_timingTitleLabels.append(title);
        valLabel = new QLabel(m_timingGroup);
        row->addWidget(title);
        row->addWidget(valLabel, 1);
        layout->addLayout(row);
    };

    addTimingRow(timingLayout, "Core Speed:", m_timingModelLabel, "Target microcontroller execution speed per logic instruction/step");
    addTimingRow(timingLayout, "Loop Rate:", m_timingPeriodLabel, "Configured scan rate frequency and loop execution interval");
    addTimingRow(timingLayout, "Scan Duration:", m_timingWorstLabel, "Time required to execute all logic elements in one cycle");
    addTimingRow(timingLayout, "Free Headroom:", m_timingMarginLabel, "Spare idle time remaining in each loop cycle before the next scan begins");
    addTimingRow(timingLayout, "Cadence:", m_multiRateDomainsLabel, "Multi-rate execution cadence breakdown across Fast, Medium, and Slow domains");
    m_multiRateDomainsLabel->setText("Single Rate (Base)");

    m_timingModelLabel->setToolTip("Processor benchmark for the active board profile");
    m_timingPeriodLabel->setText("Continuous (unconfigured)");
    m_timingWorstLabel->setText("--");
    m_timingMarginLabel->setText("--");

    QHBoxLayout* statusRow = new QHBoxLayout();
    m_timingFeasibleBadge = new QLabel("UNCONFIGURED", m_timingGroup);
    m_timingFeasibleBadge->setToolTip("Timing compliance status against configured loop rate");
    statusRow->addWidget(m_timingFeasibleBadge);
    statusRow->addStretch();

    m_queryTimingBtn = new QPushButton("Read Live Timing", m_timingGroup);
    m_queryTimingBtn->setToolTip("Measure actual scan duration and timing headroom from connected microcontroller");
    m_queryTimingBtn->setCursor(Qt::PointingHandCursor);
    connect(m_queryTimingBtn, &QPushButton::clicked, this, &BoardPanel::queryTimingRequested);
    statusRow->addWidget(m_queryTimingBtn);
    timingLayout->addLayout(statusRow);

    mainLayout->addWidget(m_timingGroup);
    mainLayout->addStretch(1);

    scrollArea->setWidget(container);
    outerLayout->addWidget(scrollArea);

    applyTheme(theme);
}

void BoardPanel::applyTheme(const ThemeColors& theme)
{
    QString groupStyle = QString(
        "QGroupBox {"
        "    color: %1;"
        "    font-weight: bold;"
        "    font-size: 11px;"
        "    border: 1px solid %2;"
        "    border-radius: 4px;"
        "    margin-top: 8px;"
        "    padding-top: 8px;"
        "}"
        "QGroupBox::title {"
        "    subcontrol-origin: margin;"
        "    subcontrol-position: top left;"
        "    left: 8px;"
        "    padding: 0 4px;"
        "}"
    ).arg(theme.textPrimary.name(), theme.borderColor.name());

    if (m_targetGroup) m_targetGroup->setStyleSheet(groupStyle);
    if (m_meterGroup) m_meterGroup->setStyleSheet(groupStyle);
    if (m_timingGroup) m_timingGroup->setStyleSheet(groupStyle);

    if (m_discoveryBanner) {
        m_discoveryBanner->setStyleSheet(QString(
            "#discoveryBanner {"
            "    background-color: %1;"
            "    border: 1px solid %2;"
            "    border-radius: 4px;"
            "    padding: 4px;"
            "}"
        ).arg(theme.surfaceVariantBg.name(), theme.primaryAccent.name()));
    }
    if (m_discoveryLabel) {
        m_discoveryLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px;").arg(theme.textPrimary.name()));
    }
    if (m_dismissDiscoveredBtn) {
        m_dismissDiscoveredBtn->setStyleSheet(QString("background: transparent; color: %1; font-size: 14px; font-weight: bold; border: none;").arg(theme.textSecondary.name()));
    }

    QString btnStyle = QString(
        "QPushButton {"
        "    background-color: %1;"
        "    color: %2;"
        "    border: 1px solid %3;"
        "    border-radius: 3px;"
        "    padding: 3px 8px;"
        "    font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "    background-color: %4;"
        "    border-color: %5;"
        "}"
        "QPushButton:pressed {"
        "    background-color: %6;"
        "}"
    ).arg(theme.surfaceVariantBg.name(),
          theme.textPrimary.name(),
          theme.borderColor.name(),
          theme.isDark ? theme.surfaceVariantBg.lighter(120).name() : theme.surfaceVariantBg.darker(110).name(),
          theme.primaryAccent.name(),
          theme.primaryAccent.name());

    if (m_applyDiscoveredBtn) m_applyDiscoveredBtn->setStyleSheet(btnStyle);
    if (m_saveDiscoveredBtn) m_saveDiscoveredBtn->setStyleSheet(btnStyle);
    if (m_switchSlotBtn) m_switchSlotBtn->setStyleSheet(btnStyle);
    if (m_queryTimingBtn) m_queryTimingBtn->setStyleSheet(btnStyle);

    if (m_boardNameLabel) {
        m_boardNameLabel->setStyleSheet(QString("color: %1; font-size: 13px; font-weight: bold; margin-top: 2px;").arg(theme.primaryAccent.name()));
    }
    if (m_boardArchLabel) {
        m_boardArchLabel->setStyleSheet(QString("color: %1; font-size: 11px;").arg(theme.textSecondary.name()));
    }
    if (m_slotStatusLabel) {
        m_slotStatusLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-weight: bold;").arg(theme.textPrimary.name()));
    }

    updateFeatureBadges();

    for (QLabel* label : m_meterTitleLabels) {
        if (label) {
            label->setStyleSheet(QString("color: %1; font-size: 11px;").arg(theme.textSecondary.name()));
        }
    }

    if (m_dynamicRegsLabel) {
        m_dynamicRegsLabel->setStyleSheet(QString("color: %1; font-family: Consolas, monospace; font-size: 10px; padding: 2px 4px; background-color: %2; border: 1px solid %3; border-radius: 3px;")
                                          .arg(theme.textSecondary.name(), theme.surfaceBg.name(), theme.borderColor.name()));
    }

    if (m_validationStatusLabel) {
        m_validationStatusLabel->setStyleSheet(QString("color: %1; font-weight: bold; margin-top: 4px; font-size: 11px;").arg(theme.textSecondary.name()));
    }

    for (QLabel* label : m_timingTitleLabels) {
        if (label) {
            label->setStyleSheet(QString("color: %1; font-size: 11px;").arg(theme.textSecondary.name()));
        }
    }

    if (m_timingModelLabel) {
        m_timingModelLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-weight: bold;").arg(theme.textPrimary.name()));
    }
    if (m_timingPeriodLabel) {
        m_timingPeriodLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
    }
    if (m_timingWorstLabel) {
        m_timingWorstLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
    }
    if (m_timingMarginLabel) {
        m_timingMarginLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
    }
    if (m_multiRateDomainsLabel) {
        m_multiRateDomainsLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
    }

    if (m_timingFeasibleBadge) {
        m_timingFeasibleBadge->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;")
                                             .arg(theme.surfaceVariantBg.name(), theme.textSecondary.name(), theme.borderColor.name()));
    }

    // Force all progress bars to repaint with updated theme colors
    BudgetProgressBar* bars[] = {
        m_slotBar, m_workspaceBar, m_nvramBar, m_dinBar, m_doutBar, m_ainBar,
        m_boolRegsBar, m_intRegsBar, m_floatsBar, m_complexRegsBar
    };
    for (auto* bar : bars) {
        if (bar) {
            bar->update();
        }
    }
}

void BoardPanel::refreshBoardSelector()
{
    setProfile(m_profile);
}

void BoardPanel::showDiscoveredBoard(const BoardProfile& liveProfile)
{
    m_liveProfile = liveProfile;
    if (m_discoveryLabel && m_discoveryBanner) {
        m_discoveryLabel->setText(
            QString("Detected Hardware: %1 (v%2) | %3 DIN, %4 DOUT, %5 AIN, %6 Floats")
            .arg(liveProfile.name()).arg(liveProfile.firmwareVersion())
            .arg(liveProfile.limits().digitalInputs).arg(liveProfile.limits().digitalOutputs)
            .arg(liveProfile.limits().analogInputs).arg(liveProfile.limits().floats));
        m_discoveryBanner->setVisible(true);
    }
    refreshBoardSelector();
}

void BoardPanel::hideDiscoveredBanner()
{
    if (m_discoveryBanner) {
        m_discoveryBanner->setVisible(false);
    }
}

void BoardPanel::onApplyDiscoveredClicked()
{
    if (m_liveProfile.name().isEmpty()) return;
    setProfile(m_liveProfile);
    hideDiscoveredBanner();
    emit profileChanged(m_profile);
}

void BoardPanel::onSaveDiscoveredClicked()
{
    if (m_liveProfile.name().isEmpty()) return;
    QString defaultName = m_liveProfile.name().trimmed();

    bool ok = false;
    QString name = QInputDialog::getText(
        this, "Save Detected Board",
        QString("Enter name for this detected board profile:\nFolder: %1")
        .arg(BoardProfile::userConfigsDirectory()),
        QLineEdit::Normal, defaultName, &ok);

    if (!ok || name.trimmed().isEmpty()) return;

    BoardProfile toSave = m_liveProfile;
    toSave.setName(name.trimmed());

    QString fileName = name.trimmed();
    fileName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    fileName += ".leconfig";

    if (BoardProfile::saveUserConfig(toSave, fileName)) {
        setProfile(toSave);
        hideDiscoveredBanner();
        refreshBoardSelector();
        emit userConfigSaved(name.trimmed(), QDir(BoardProfile::userConfigsDirectory()).filePath(fileName));
        emit profileChanged(m_profile);
        QMessageBox::information(
            this, "Saved Board Config",
            QString("Successfully saved and applied '%1'.").arg(name.trimmed()));
    } else {
        QMessageBox::warning(this, "Save Failed", "Failed to write board configuration file.");
    }
}

void BoardPanel::onSwitchSlotClicked()
{
    int numSlots = m_profile.limits().configSlots;
    if (numSlots <= 0) numSlots = 2;
    int active = m_profile.activeSlot();

    QMenu menu(this);
    for (int i = 0; i < numSlots; ++i) {
        QString title = QString("Activate Slot %1%2").arg(i).arg(i == active ? " (Currently Active)" : "");
        QAction* act = menu.addAction(title);
        act->setEnabled(i != active);
        connect(act, &QAction::triggered, this, [this, i]() {
            emit switchSlotRequested(i);
        });
    }
    if (m_switchSlotBtn) {
        menu.exec(m_switchSlotBtn->mapToGlobal(QPoint(0, m_switchSlotBtn->height())));
    }
}

void BoardPanel::setProfile(const BoardProfile& profile)
{
    m_profile = profile;

    if (m_boardNameLabel) {
        m_boardNameLabel->setText(m_profile.name());
    }
    if (m_boardArchLabel) {
        m_boardArchLabel->setText(QString("Architecture: %1 | FW: %2 | Slot: %3")
                                  .arg(m_profile.targetArch(), m_profile.firmwareVersion())
                                  .arg(LogicElements::formatBytes(m_profile.limits().slotSizeBytes)));
    }
    if (m_slotStatusLabel) {
        int numSlots = m_profile.limits().configSlots;
        if (numSlots <= 0) numSlots = 2;
        int active = m_profile.activeSlot();
        m_slotStatusLabel->setText(QString("Active Slot: Slot %1 | Total: %2 Slots").arg(active).arg(numSlots));
    }

    if (m_timingModelLabel) {
        if (m_profile.limits().nsPerAbstractCycle > 0) {
            m_timingModelLabel->setText(QString("%1 ns / step").arg(m_profile.limits().nsPerAbstractCycle));
            m_timingModelLabel->setToolTip(QString("Execution speed: %1 ns per logic step on %2")
                                           .arg(m_profile.limits().nsPerAbstractCycle).arg(m_profile.name()));
        } else {
            m_timingModelLabel->setText("Unspecified");
            m_timingModelLabel->setToolTip("No execution speed specified for this board profile");
        }
    }

    updateFeatureBadges();

    BoardLimits lim = m_profile.limits();
    auto initMeter = [](BudgetProgressBar* bar, int maxVal) {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(0);
        bar->setOverBudget(false);
        bar->setCustomText(QString("0 / %1").arg(maxVal));
    };

    auto initByteMeter = [](BudgetProgressBar* bar, int maxVal, const QString& prefix = "") {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(0);
        bar->setOverBudget(false);
        QString maxStr = LogicElements::formatBytes(maxVal);
        bar->setCustomText(prefix.isEmpty() ? QString("0 B / %1").arg(maxStr) : QString("0 B / %1 (%2)").arg(maxStr, prefix));
    };

    initByteMeter(m_slotBar, lim.slotSizeBytes, QString("Slot %1").arg(m_profile.activeSlot()));
    initByteMeter(m_workspaceBar, lim.workspaceBytes);
    initByteMeter(m_nvramBar, lim.slotNvramBytes);
    initMeter(m_dinBar, lim.digitalInputs);
    initMeter(m_doutBar, lim.digitalOutputs);
    initMeter(m_ainBar, lim.analogInputs);
    initMeter(m_boolRegsBar, lim.boolRegs);
    initMeter(m_intRegsBar, lim.intRegs);
    initMeter(m_floatsBar, lim.floats);
    initMeter(m_complexRegsBar, lim.complexRegs);
}

void BoardPanel::updateFeatureBadges()
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    BoardFeatures feat = m_profile.features();

    auto setBadge = [&theme](QLabel* badge, const QString& title, bool enabled) {
        if (!badge) return;
        badge->setText(title);
        badge->setAlignment(Qt::AlignCenter);
        if (enabled) {
            badge->setStyleSheet(QString(
                "background-color: %1;"
                "color: %2;"
                "border: 1px solid %3;"
                "border-radius: 3px;"
                "padding: 2px 4px;"
                "font-size: 10px;"
                "font-weight: bold;"
            ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
        } else {
            badge->setStyleSheet(QString(
                "background-color: %1;"
                "color: %2;"
                "border: 1px solid %3;"
                "border-radius: 3px;"
                "padding: 2px 4px;"
                "font-size: 10px;"
            ).arg(theme.surfaceBg.name(), theme.textSecondary.name(), theme.borderColor.name()));
        }
    };

    setBadge(m_protectionBadge, "PROT 87/21", feat.protection);
    setBadge(m_serialBusBadge, "SERIAL BUS", feat.serialBus);
    setBadge(m_dspBadge, "DSP FILTER", feat.dsp);
    setBadge(m_complexBadge, "COMPLEX", feat.complex);
    setBadge(m_fpuBadge, "FLOAT FPU", feat.fpu || m_profile.limits().floats > 0);
    setBadge(m_analogBadge, "ANALOG ADC", feat.analog);
    updateSecurityStatus(false, true);
}

void BoardPanel::updateUsage(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                             int timersUsed, int countersUsed, int bytecodeBytes,
                             bool usesProtection, bool usesSerialBus, int ainUsed,
                             int intRegsUsed, int complexRegsUsed, int ramWorkspaceBytes,
                             bool usesDsp, int dspFiltersUsed, bool usesComplex,
                             int nvramBytesUsed)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    BoardLimits lim = m_profile.limits();

    auto updateMeter = [](BudgetProgressBar* bar, const QString& title, int used, int maxVal) {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(qMin(used, bar->maximum()));
        bar->setOverBudget(used > maxVal);
        QString text = QString("%1 / %2").arg(used).arg(maxVal);
        bar->setCustomText(text);
        double pct = maxVal > 0 ? ((double)used / (double)maxVal) * 100.0 : 0.0;
        bar->setToolTip(QString("%1: %2 (%3%)").arg(title, text, QString::number(pct, 'f', 1)));
    };

    auto updateByteMeter = [](BudgetProgressBar* bar, const QString& title, int used, int maxVal, const QString& suffix = "") {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(qMin(used, bar->maximum()));
        bar->setOverBudget(used > maxVal);
        QString usedStr = LogicElements::formatBytes(used);
        QString maxStr = LogicElements::formatBytes(maxVal);
        QString text = suffix.isEmpty() ? QString("%1 / %2").arg(usedStr, maxStr) : QString("%1 / %2 (%3)").arg(usedStr, maxStr, suffix);
        bar->setCustomText(text);
        double pct = maxVal > 0 ? ((double)used / (double)maxVal) * 100.0 : 0.0;
        bar->setToolTip(QString("%1: %2 (%3%)").arg(title, text, QString::number(pct, 'f', 1)));
    };

    int slotSize = lim.slotSizeBytes > 0 ? lim.slotSizeBytes : 1048576;
    if (m_slotBar) {
        updateByteMeter(m_slotBar, "Flash Program", bytecodeBytes, slotSize, QString("Slot %1").arg(m_profile.activeSlot()));
    }
    updateByteMeter(m_workspaceBar, "RAM Workspace", ramWorkspaceBytes, lim.workspaceBytes);
    if (m_workspaceBar) {
        double ramPct = lim.workspaceBytes > 0 ? (((double)ramWorkspaceBytes / (double)lim.workspaceBytes) * 100.0) : 0.0;
        QString ramStatus = (ramWorkspaceBytes > lim.workspaceBytes) ? "OVER BUDGET" : (ramPct >= 85.0 ? "High Usage" : "Optimal");
        m_workspaceBar->setToolTip(QString("Unified RAM Workspace: %1 / %2 (%3%) [%4]\n- 0%-85%: Green (Optimal)\n- 85%-99%: Yellow (Warning)\n- >100%: Red (Blocked)")
                                   .arg(LogicElements::formatBytes(ramWorkspaceBytes))
                                   .arg(LogicElements::formatBytes(lim.workspaceBytes))
                                   .arg(QString::number(ramPct, 'f', 1)).arg(ramStatus));
    }
    int nvramLimit = lim.slotNvramBytes > 0 ? lim.slotNvramBytes : 4096;
    updateByteMeter(m_nvramBar, "Slot NVRAM", nvramBytesUsed, nvramLimit);
    if (m_nvramBar) {
        double nvPct = nvramLimit > 0 ? (((double)nvramBytesUsed / (double)nvramLimit) * 100.0) : 0.0;
        m_nvramBar->setToolTip(QString("Slot NVRAM Partition: %1 / %2 (%3%)\nUsed by retentive registers, SER circular event log, and Event Recorder oscillography.")
                               .arg(LogicElements::formatBytes(nvramBytesUsed))
                               .arg(LogicElements::formatBytes(nvramLimit))
                               .arg(QString::number(nvPct, 'f', 1)));
    }
    updateMeter(m_dinBar, "Digital Inputs", dinUsed, lim.digitalInputs);
    updateMeter(m_doutBar, "Digital Outputs", doutUsed, lim.digitalOutputs);
    updateMeter(m_ainBar, "Analog Inputs", ainUsed, lim.analogInputs);

    if (m_dynamicRegsLabel) {
        m_dynamicRegsLabel->setText(QString("Registers: %1 %M | %2 %R | %3 %I | %4 %C (Allocated in RAM)")
                                    .arg(boolRegsUsed).arg(floatsUsed).arg(intRegsUsed).arg(complexRegsUsed));
    }

    // Keep hidden legacy bars in sync if needed
    updateMeter(m_boolRegsBar, "Bool Registers", boolRegsUsed, lim.boolRegs);
    updateMeter(m_intRegsBar, "Int Registers", intRegsUsed, lim.intRegs);
    updateMeter(m_floatsBar, "Float Registers", floatsUsed, lim.floats);
    updateMeter(m_complexRegsBar, "Complex Registers", complexRegsUsed, lim.complexRegs);

    QStringList errors;
    bool valid = m_profile.validateCircuit(dinUsed, doutUsed, boolRegsUsed, floatsUsed,
                                           timersUsed, countersUsed, bytecodeBytes,
                                           usesProtection, usesSerialBus, errors, ainUsed,
                                           usesDsp, dspFiltersUsed,
                                           complexRegsUsed, intRegsUsed, ramWorkspaceBytes,
                                           usesComplex);
    if (nvramBytesUsed > nvramLimit) {
        errors.append(QString("NVRAM usage (%1 bytes) exceeds slot partition limit (%2 bytes) on %3")
                      .arg(nvramBytesUsed).arg(nvramLimit).arg(m_profile.name()));
        valid = false;
    }

    if (m_validationStatusLabel) {
        if (valid) {
            m_validationStatusLabel->setText(QString("Circuit within %1 hardware budget").arg(m_profile.name()));
            m_validationStatusLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px;").arg(theme.textSecondary.name()));
        } else {
            m_validationStatusLabel->setText(QString("Hardware Limit Exceeded:\n- %1").arg(errors.join("\n- ")));
            m_validationStatusLabel->setStyleSheet("color: #f44336; font-weight: bold; font-size: 11px;");
        }
    }
}

static QString formatTimingDuration(quint32 us)
{
    if (us >= 1000) {
        double ms = static_cast<double>(us) / 1000.0;
        if (ms >= 10.0) {
            return QString("%1 ms").arg(ms, 0, 'f', 1);
        } else {
            return QString("%1 ms").arg(ms, 0, 'f', 2);
        }
    }
    return QString("%1 µs").arg(us);
}

void BoardPanel::updateTimingReport(quint32 scanPeriodUs, quint32 worstCaseUs, quint32 marginUs,
                                    quint32 abstractCycles, quint16 marginPct, quint16 safetyMarginPct, bool feasible)
{
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (m_timingPeriodLabel) {
        if (scanPeriodUs > 0) {
            double hz = 1000000.0 / static_cast<double>(scanPeriodUs);
            QString hzStr = (hz >= 10000.0)
                ? QString("%1 kHz").arg(hz / 1000.0, 0, 'f', 1)
                : QString("%1 Hz").arg(qRound(hz));
            m_timingPeriodLabel->setText(QString("%1 (%2)").arg(hzStr, formatTimingDuration(scanPeriodUs)));
            m_timingPeriodLabel->setToolTip(QString("Target loop rate: %1\nScan cycle window: %2 (%3 µs)")
                                            .arg(hzStr, formatTimingDuration(scanPeriodUs)).arg(scanPeriodUs));
        } else {
            m_timingPeriodLabel->setText("Continuous (Free-running)");
            m_timingPeriodLabel->setToolTip("Continuous execution without fixed interval timing");
        }
    }
    if (m_timingWorstLabel) {
        m_timingWorstLabel->setText(QString("%1 (%2 steps)").arg(formatTimingDuration(worstCaseUs)).arg(abstractCycles));
        m_timingWorstLabel->setToolTip(QString("Scan duration: %1 (%2 µs)\nLogic instruction steps: %3")
                                       .arg(formatTimingDuration(worstCaseUs)).arg(worstCaseUs).arg(abstractCycles));
    }
    if (m_timingMarginLabel) {
        if (scanPeriodUs == 0) {
            m_timingMarginLabel->setText("Continuous");
            m_timingMarginLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
            m_timingMarginLabel->setToolTip("Microcontroller executes continuously at maximum speed");
        } else if (feasible) {
            m_timingMarginLabel->setText(QString("%1% free (%2 spare)").arg(marginPct).arg(formatTimingDuration(marginUs)));
            m_timingMarginLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
            m_timingMarginLabel->setToolTip(QString("Headroom: %1% free (%2 idle time remaining)\nConfigured safety factor: %3%")
                                            .arg(marginPct).arg(formatTimingDuration(marginUs)).arg(safetyMarginPct));
        } else {
            quint32 overrunUs = (worstCaseUs > scanPeriodUs) ? (worstCaseUs - scanPeriodUs) : (scanPeriodUs > marginUs ? (scanPeriodUs - marginUs) : 0);
            if (overrunUs > 0) {
                m_timingMarginLabel->setText(QString("Overrun by %1").arg(formatTimingDuration(overrunUs)));
            } else {
                m_timingMarginLabel->setText("Overrun");
            }
            m_timingMarginLabel->setStyleSheet("color: #f44336; font-size: 11px; font-family: Consolas, monospace; font-weight: bold;");
            m_timingMarginLabel->setToolTip(QString("Scan duration exceeds target period by %1\nConfigured safety factor: %2%")
                                            .arg(formatTimingDuration(overrunUs)).arg(safetyMarginPct));
        }
    }
    if (m_timingFeasibleBadge) {
        if (scanPeriodUs == 0) {
            m_timingFeasibleBadge->setText("CONTINUOUS");
            m_timingFeasibleBadge->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;")
                                                 .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
            m_timingFeasibleBadge->setToolTip("Loop runs continuously at maximum processor speed");
        } else if (feasible) {
            m_timingFeasibleBadge->setText("TIMING OK");
            m_timingFeasibleBadge->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;")
                                                 .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
            m_timingFeasibleBadge->setToolTip("Execution completes safely within the configured scan period");
        } else {
            m_timingFeasibleBadge->setText("TIMING OVERRUN");
            m_timingFeasibleBadge->setStyleSheet("background-color: #b71c1c; color: #ffcdd2; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;");
            m_timingFeasibleBadge->setToolTip("Execution time exceeds the configured scan period");
        }
    }
}

void BoardPanel::updateSecurityStatus(bool isSigned, bool isChunkedContainer)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    if (m_containerBadge) {
        m_containerBadge->setText(isChunkedContainer ? "LEB2 CHUNKED" : "LEB1 FLAT");
        m_containerBadge->setAlignment(Qt::AlignCenter);
        m_containerBadge->setStyleSheet(QString(
            "background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 2px 4px; font-size: 10px; font-weight: bold;"
        ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
        m_containerBadge->setToolTip(isChunkedContainer
            ? "v13 Extensible Chunked Container format with FourCC headers"
            : "Legacy v12 flat binary format");
    }
    if (m_securityBadge) {
        m_securityBadge->setText(isSigned ? "SIGNED [ED25519]" : "UNSIGNED");
        m_securityBadge->setAlignment(Qt::AlignCenter);
        if (isSigned) {
            m_securityBadge->setStyleSheet(
                "background-color: #1b5e20; color: #a5d6a7; border: 1px solid #4caf50; border-radius: 3px; padding: 2px 4px; font-size: 10px; font-weight: bold;"
            );
            m_securityBadge->setToolTip("Cryptographically verified container signed with Ed25519 digital signature.");
        } else {
            m_securityBadge->setStyleSheet(QString(
                "background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 2px 4px; font-size: 10px;"
            ).arg(theme.surfaceBg.name(), theme.textSecondary.name(), theme.borderColor.name()));
            m_securityBadge->setToolTip("Container has no cryptographic digital signature attached.");
        }
    }
}

void BoardPanel::updateMultiRateCadence(bool enabled, int baseHz, int medDiv, int slowDiv)
{
    if (!m_multiRateDomainsLabel) return;
    if (!enabled) {
        m_multiRateDomainsLabel->setText("Single Rate (Base)");
        m_multiRateDomainsLabel->setToolTip("All logic blocks execute in a single base cadence domain.");
        return;
    }
    if (medDiv <= 0) medDiv = 1;
    if (slowDiv <= 0) slowDiv = 1;

    if (baseHz > 0) {
        double medHz = static_cast<double>(baseHz) / medDiv;
        double slowHz = static_cast<double>(baseHz) / slowDiv;
        m_multiRateDomainsLabel->setText(QString("Fast: %1 Hz | Med: %2 Hz | Slow: %3 Hz")
            .arg(baseHz).arg(medHz, 0, 'f', 1).arg(slowHz, 0, 'f', 1));
        m_multiRateDomainsLabel->setToolTip(QString("Multi-Rate Cadence:\n- Fast: %1 Hz (1x)\n- Med: %2 Hz (/%3)\n- Slow: %4 Hz (/%5)")
            .arg(baseHz).arg(medHz, 0, 'f', 1).arg(medDiv).arg(slowHz, 0, 'f', 1).arg(slowDiv));
    } else {
        m_multiRateDomainsLabel->setText(QString("Fast: 1x | Med: 1/%1 | Slow: 1/%2").arg(medDiv).arg(slowDiv));
        m_multiRateDomainsLabel->setToolTip(QString("Multi-Rate Cadence (free-running base rate):\n- Fast: 1x\n- Med: 1/%1\n- Slow: 1/%2").arg(medDiv).arg(slowDiv));
    }
}

void BoardPanel::updateNvramWearTelemetry(int eraseCycles, int healthPct)
{
    if (!m_nvramHealthLabel) return;
    healthPct = qBound(0, healthPct, 100);
    QString healthColor = (healthPct > 80) ? "#4caf50" : ((healthPct > 40) ? "#ffb300" : "#f44336");
    m_nvramHealthLabel->setText(QString("NVRAM Health: <span style='color:%1; font-weight:bold;'>%2%</span> (%3 Erases | Wear-Leveling Active)")
        .arg(healthColor).arg(healthPct).arg(eraseCycles));
    m_nvramHealthLabel->setToolTip(QString("Flash wear-leveling endurance: %1% remaining life estimated across %2 erase cycles.")
        .arg(healthPct).arg(eraseCycles));
}

