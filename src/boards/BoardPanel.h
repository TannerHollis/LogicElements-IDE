#pragma once

#include <QtCore/QList>
#include <QtCore/QSize>
#include <QtCore/QString>
#include "BoardProfile.h"
#include "../models/CompileStats.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtGui/QPainter>
#include <QtGui/QLinearGradient>

#include "BudgetProgressBar.h"

class BoardPanel : public QWidget
{
    Q_OBJECT

public:
    explicit BoardPanel(QWidget* parent = nullptr);
    ~BoardPanel() override = default;

    const BoardProfile& currentProfile() const { return m_profile; }
    void setProfile(const BoardProfile& profile);

    const BoardProfile& liveProfile() const { return m_liveProfile; }
    void showDiscoveredBoard(const BoardProfile& liveProfile);
    /** The connected board said something new, such as its custom elements. */
    void updateLiveBoard(const BoardProfile& liveProfile);
    void clearLiveBoard();
    /** Forget what the last compile and the last measurement said. */
    void clearResults();
    /** The numbers of a compile, with a * when the circuit has changed since */
    void showStatistics(const CompileStats& stats, bool outdated);
    void setStatisticsOutdated(bool outdated);
    bool statisticsOutdated() const { return m_statsOutdated; }
    const CompileStats& statistics() const { return m_stats; }
    /** No compile yet: the meters show what the sheets add up to */
    void showEstimate();
    QLabel* statisticsLabel() const { return m_statsLabel; }
    QLabel* timingSourceLabel() const { return m_timingSourceLabel; }
    QGroupBox* meterGroup() const { return m_meterGroup; }
    QGroupBox* timingGroup() const { return m_timingGroup; }
    void hideDiscoveredBanner();
    void refreshBoardSelector();

    void applyTheme(const ThemeColors& theme);

    void updateUsage(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                     int timersUsed, int countersUsed, int bytecodeBytes,
                     bool usesProtection, bool usesSerialBus, int ainUsed = 0,
                     int intRegsUsed = 0, int complexRegsUsed = 0, int ramWorkspaceBytes = 0,
                     bool usesDsp = false, int dspFiltersUsed = 0, bool usesComplex = false,
                     int aoutUsed = 0);

    /** Shows what the board keeps through a restart: retained values, the list of changes, records. */
    void updateKeptValues(const CompileStats& stats);

    /** Bytes for saves in the board's storage for kept values, as the library works it out. */
    static quint32 keptRoomBytes(const BoardLimits& lim);

    void updateTimingReport(quint32 scanPeriodUs, quint32 worstCaseUs, quint32 marginUs,
                            quint32 abstractCycles, quint16 marginPct, quint16 safetyMarginPct, bool feasible);

    void updateSecurityStatus(bool isSigned, bool isChunkedContainer = true);
    void updateMultiRateCadence(bool enabled, int baseHz = 0, int medDiv = 48, int slowDiv = 480);

    QLabel* securityBadge() const { return m_securityBadge; }
    QLabel* containerBadge() const { return m_containerBadge; }
    QLabel* multiRateDomainsLabel() const { return m_multiRateDomainsLabel; }
    BudgetProgressBar* keptValuesBar() const { return m_nvramBar; }

    QSize sizeHint() const override { return QSize(320, 600); }
    QSize minimumSizeHint() const override { return QSize(180, 100); }

signals:
    /** The user wants the board on the cable for the project. Project Settings shows what that means. */
    void changeBoardRequested(const BoardProfile& board);
    void openProjectSettingsRequested();
    void queryTimingRequested();
    void userConfigSaved(const QString& name, const QString& path);
    void switchSlotRequested(int slot);

public slots:
    void onApplyDiscoveredClicked();
    void onSaveDiscoveredClicked();
    void onSwitchSlotClicked();

private:
    void setupUI();
    // The parts of the panel, from top to bottom
    QFrame* makeDiscoveryBanner();
    QGroupBox* makeTargetGroup();
    QGridLayout* makeBadgeGrid();
    QGroupBox* makeMeterGroup();
    QGroupBox* makeTimingGroup();
    void updateFeatureBadges();
    void setLabelRoles();
    void updateSlotStatus();

    BoardProfile m_profile;
    BoardProfile m_liveProfile;
    bool m_isLive = false;

    // Discovered Hardware Banner
    QFrame* m_discoveryBanner;
    QLabel* m_discoveryLabel;
    QPushButton* m_applyDiscoveredBtn;
    QPushButton* m_saveDiscoveredBtn;
    QPushButton* m_dismissDiscoveredBtn;

    // Target Hardware Status Header
    QGroupBox* m_targetGroup;
    QLabel* m_boardNameLabel;
    QLabel* m_boardArchLabel;
    QLabel* m_slotStatusLabel;
    QPushButton* m_switchSlotBtn;

    // Feature Badges & Capabilities
    QLabel* m_protectionBadge;
    QLabel* m_serialBusBadge;
    QLabel* m_dspBadge;
    QLabel* m_complexBadge;
    QLabel* m_fpuBadge;
    QLabel* m_analogBadge;
    QLabel* m_securityBadge;
    QLabel* m_containerBadge;
    QLabel* m_validationStatusLabel;

    // Resource meters (Hardware limits with usage & budget inside bar)
    QGroupBox* m_meterGroup;
    QList<QLabel*> m_meterTitleLabels;
    BudgetProgressBar* m_slotBar;
    BudgetProgressBar* m_workspaceBar;
    BudgetProgressBar* m_nvramBar;
    BudgetProgressBar* m_dinBar;
    BudgetProgressBar* m_doutBar;
    BudgetProgressBar* m_ainBar;
    BudgetProgressBar* m_aoutBar{nullptr};
    QLabel* m_aoutTitle{nullptr};
    /// Many boards have none
    void showAnalogOutputs(bool show);
    QLabel* m_dynamicRegsLabel;

    // Deterministic Timing Group
    QGroupBox* m_timingGroup;
    QList<QLabel*> m_timingTitleLabels;
    QLabel* m_timingModelLabel;
    QLabel* m_timingPeriodLabel;
    QLabel* m_timingWorstLabel;
    QLabel* m_timingMarginLabel;
    QLabel* m_multiRateDomainsLabel;
    QLabel* m_timingFeasibleBadge;
    QLabel* m_statsLabel = nullptr;
    QLabel* m_timingSourceLabel = nullptr;
    CompileStats m_stats;
    bool m_statsOutdated = false;
    void renderStatisticsState();
    QPushButton* m_queryTimingBtn;
};
