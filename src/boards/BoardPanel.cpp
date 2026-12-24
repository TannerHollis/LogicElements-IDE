#include "stdafx.h"
#include "BoardPanel.h"
#include "../styles/ThemeManager.h"
#include "../utils/FormatBytes.h"
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QMenu>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtCore/QRegularExpression>

namespace {

/** Adds a row with a title of a fixed width, and gives the title */
QLabel* addTitledRow(QVBoxLayout* layout, const QString& text, int titleWidth, QWidget* content)
{
    auto* row = new QHBoxLayout();
    auto* title = new QLabel(text);
    title->setFixedWidth(titleWidth);
    row->addWidget(title);
    row->addWidget(content, 1);
    layout->addLayout(row);
    return title;
}

} // namespace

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
{
    setupUI();
    setProfile(m_profile);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &BoardPanel::applyTheme);
}

void BoardPanel::setupUI()
{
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

    mainLayout->addWidget(makeDiscoveryBanner());
    mainLayout->addWidget(makeTargetGroup());
    mainLayout->addWidget(makeMeterGroup());
    mainLayout->addWidget(makeTimingGroup());
    mainLayout->addStretch(1);

    scrollArea->setWidget(container);
    outerLayout->addWidget(scrollArea);

    applyTheme(ThemeManager::instance()->currentTheme());
}

QFrame* BoardPanel::makeDiscoveryBanner()
{
    m_discoveryBanner = new QFrame();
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
    return m_discoveryBanner;
}

QGroupBox* BoardPanel::makeTargetGroup()
{
    m_targetGroup = new QGroupBox("Target Hardware Status");
    QVBoxLayout* cardLayout = new QVBoxLayout(m_targetGroup);
    cardLayout->setContentsMargins(8, 8, 8, 8);
    cardLayout->setSpacing(6);

    // Header info: Board Name and Status Chip
    QHBoxLayout* nameRow = new QHBoxLayout();
    m_boardNameLabel = new QLabel(m_targetGroup);
    m_boardNameLabel->setStyleSheet("font-size: 13px; font-weight: bold;");
    nameRow->addWidget(m_boardNameLabel, 1);

    QLabel* targetChip = new QLabel("CONFIGURED TARGET", m_targetGroup);
    const auto& theme = ThemeManager::instance()->currentTheme();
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
    slotRow->addWidget(m_slotStatusLabel, 1);

    m_switchSlotBtn = new QPushButton("Switch Slot...", m_targetGroup);
    m_switchSlotBtn->setToolTip("Let the connected board run the program in another slot");
    m_switchSlotBtn->setCursor(Qt::PointingHandCursor);
    connect(m_switchSlotBtn, &QPushButton::clicked, this, &BoardPanel::onSwitchSlotClicked);
    slotRow->addWidget(m_switchSlotBtn);
    cardLayout->addLayout(slotRow);

    cardLayout->addLayout(makeBadgeGrid());
    return m_targetGroup;
}

QGridLayout* BoardPanel::makeBadgeGrid()
{
    auto* grid = new QGridLayout();
    grid->setSpacing(4);
    const auto addBadge = [this, grid](int row, int column, int columns = 1) {
        auto* badge = new QLabel(m_targetGroup);
        grid->addWidget(badge, row, column, 1, columns);
        return badge;
    };
    m_protectionBadge = addBadge(0, 0);
    m_serialBusBadge = addBadge(0, 1);
    m_dspBadge = addBadge(0, 2);
    m_complexBadge = addBadge(1, 0);
    m_fpuBadge = addBadge(1, 1);
    m_analogBadge = addBadge(1, 2);
    m_containerBadge = addBadge(2, 0);
    m_securityBadge = addBadge(2, 1, 2);
    return grid;
}

QGroupBox* BoardPanel::makeMeterGroup()
{
    m_meterGroup = new QGroupBox("Hardware Budget && Capacities");
    QVBoxLayout* meterLayout = new QVBoxLayout(m_meterGroup);
    meterLayout->setContentsMargins(8, 8, 8, 8);
    meterLayout->setSpacing(5);

    m_statsLabel = new QLabel(m_meterGroup);
    m_statsLabel->setObjectName("statisticsLabel");
    m_statsLabel->setWordWrap(true);
    m_statsLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    meterLayout->addWidget(m_statsLabel);

    const auto addMeter = [this, meterLayout](const QString& name) {
        auto* bar = new BudgetProgressBar(m_meterGroup);
        bar->setRange(0, 100);
        bar->setValue(0);
        m_meterTitleLabels.append(addTitledRow(meterLayout, name, 100, bar));
        return bar;
    };
    m_slotBar = addMeter("Flash Program:");
    m_workspaceBar = addMeter("RAM Workspace:");
    m_workspaceBar->setColorMode(MeterColorMode::ThreeZoneRAM);
    m_nvramBar = addMeter("Kept Values:");
    m_dinBar = addMeter("Digital Inputs:");
    m_doutBar = addMeter("Digital Outputs:");
    m_ainBar = addMeter("Analog Inputs:");
    m_aoutBar = addMeter("Analog Outputs:");
    m_aoutTitle = m_meterTitleLabels.last();

    m_dynamicRegsLabel = new QLabel("Dynamic Registers: 0 %B | 0 %F | 0 %N | 0 %C (in RAM)", m_meterGroup);
    m_dynamicRegsLabel->setToolTip("Internal registers (%B booleans, %F floats, %N integers, %C complex) are allocated dynamically inside unified RAM workspace.");
    meterLayout->addWidget(m_dynamicRegsLabel);

    m_validationStatusLabel = new QLabel("Design within hardware limits", m_meterGroup);
    m_validationStatusLabel->setWordWrap(true);
    m_validationStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    meterLayout->addWidget(m_validationStatusLabel);
    return m_meterGroup;
}

QGroupBox* BoardPanel::makeTimingGroup()
{
    m_timingGroup = new QGroupBox("Execution && Cycle Timing");
    QVBoxLayout* timingLayout = new QVBoxLayout(m_timingGroup);
    timingLayout->setContentsMargins(8, 8, 8, 8);
    timingLayout->setSpacing(5);

    const auto addValue = [this, timingLayout](const QString& name, const QString& tip, const QString& text) {
        auto* value = new QLabel(text, m_timingGroup);
        QLabel* title = addTitledRow(timingLayout, name, 90, value);
        title->setToolTip(tip);
        m_timingTitleLabels.append(title);
        return value;
    };
    m_timingModelLabel = addValue("Core Speed:", "Target microcontroller execution speed per logic instruction/step", "");
    m_timingModelLabel->setToolTip("Processor benchmark for the active board profile");
    m_timingPeriodLabel = addValue("Loop Rate:", "Configured scan rate frequency and loop execution interval", "Continuous (unconfigured)");
    m_timingWorstLabel = addValue("Scan Duration:", "Time required to execute all logic elements in one cycle", "--");
    m_timingMarginLabel = addValue("Free Headroom:", "Spare idle time remaining in each loop cycle before the next scan begins", "--");
    m_multiRateDomainsLabel = addValue("Cadence:", "Multi-rate execution cadence breakdown across Fast, Medium, and Slow domains", "Single Rate (Base)");

    m_timingSourceLabel = new QLabel(m_timingGroup);
    m_timingSourceLabel->setWordWrap(true);
    m_timingSourceLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    timingLayout->addWidget(m_timingSourceLabel);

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
    return m_timingGroup;
}

// Theme styling, discovery banner UI, and active slot switching
// are decomposed into BoardPanel_Theme.cpp.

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
    updateSlotStatus();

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

    initByteMeter(m_slotBar, lim.slotSizeBytes);
    initByteMeter(m_workspaceBar, lim.workspaceBytes);
    initByteMeter(m_nvramBar, static_cast<int>(keptRoomBytes(lim)));
    initMeter(m_dinBar, lim.digitalInputs);
    initMeter(m_doutBar, lim.digitalOutputs);
    initMeter(m_ainBar, lim.analogInputs);
    initMeter(m_aoutBar, lim.analogOutputs);
    showAnalogOutputs(lim.analogOutputs > 0);
}

void BoardPanel::showAnalogOutputs(bool show)
{
    if (m_aoutBar) m_aoutBar->setVisible(show);
    if (m_aoutTitle) m_aoutTitle->setVisible(show);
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

// Telemetry monitoring, resource budget meters, timing analysis, container verification,
// and the Kept Values meter are decomposed into BoardPanel_Telemetry.cpp.

