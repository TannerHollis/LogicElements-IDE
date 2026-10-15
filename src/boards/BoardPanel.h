#pragma once

#include "../Common.h"
#include "BoardProfile.h"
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

enum class MeterColorMode {
    ThemeAccent,
    DefaultBlue = ThemeAccent,
    ThreeZoneRAM // Green: 0-85%, Yellow: 85-99%, Red: >100%
};

class BudgetProgressBar : public QProgressBar
{
public:
    explicit BudgetProgressBar(QWidget* parent = nullptr)
        : QProgressBar(parent), m_overBudget(false), m_colorMode(MeterColorMode::ThemeAccent)
    {
        setTextVisible(false);
        setFixedHeight(16);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setColorMode(MeterColorMode mode) {
        if (m_colorMode != mode) {
            m_colorMode = mode;
            update();
        }
    }

    MeterColorMode colorMode() const { return m_colorMode; }

    void setCustomText(const QString& text) {
        if (m_customText != text) {
            m_customText = text;
            update();
        }
    }

    QString customText() const { return m_customText; }

    void setOverBudget(bool over) {
        if (m_overBudget != over) {
            m_overBudget = over;
            update();
        }
    }

    bool isOverBudget() const { return m_overBudget; }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const auto& theme = ThemeManager::instance()->currentTheme();

        QRectF r(0.5, 0.5, width() - 1.0, height() - 1.0);
        QColor bgColor = theme.surfaceBg;
        QColor borderColor = m_overBudget ? QColor(0xd3, 0x2f, 0x2f) : theme.borderColor;
        QColor fillStart = m_overBudget ? QColor(0xd3, 0x2f, 0x2f) : theme.primaryAccent;
        QColor fillEnd = m_overBudget ? QColor(0xb7, 0x1c, 0x1c) : (theme.isDark ? theme.primaryAccent.darker(130) : theme.primaryAccent.lighter(115));

        int maxVal = maximum();
        int curVal = value();
        double pct = (maxVal > 0) ? (((double)curVal / (double)maxVal) * 100.0) : 0.0;

        if (m_colorMode == MeterColorMode::ThreeZoneRAM) {
            if (m_overBudget || pct >= 100.0) {
                borderColor = QColor(0xd3, 0x2f, 0x2f);
                fillStart   = QColor(0xd3, 0x2f, 0x2f);
                fillEnd     = QColor(0xb7, 0x1c, 0x1c);
            } else if (pct >= 85.0) {
                borderColor = QColor(0xff, 0xb3, 0x00);
                fillStart   = QColor(0xff, 0xb3, 0x00);
                fillEnd     = QColor(0xf5, 0x7f, 0x17);
            } else {
                borderColor = QColor(0x38, 0x8e, 0x3c);
                fillStart   = QColor(0x43, 0xa0, 0x47);
                fillEnd     = QColor(0x2e, 0x7d, 0x32);
            }
        }

        // Groove background & border
        p.setPen(borderColor);
        p.setBrush(bgColor);
        p.drawRoundedRect(r, 2.0, 2.0);

        // Fill chunk
        if (maxVal > 0 && curVal > 0) {
            double ratio = qBound(0.0, (double)curVal / (double)maxVal, 1.0);
            qreal fillW = r.width() * ratio;
            if (fillW > 0.0) {
                QRectF fillRect(r.x(), r.y(), fillW, r.height());
                QLinearGradient grad(fillRect.topLeft(), fillRect.bottomLeft());
                grad.setColorAt(0.0, fillStart);
                grad.setColorAt(1.0, fillEnd);
                p.setPen(Qt::NoPen);
                p.setBrush(grad);
                p.drawRoundedRect(fillRect, 2.0, 2.0);
            }
        }

        // Draw usage and budget text centered inside the bar
        QString txt = m_customText;
        if (txt.isEmpty()) {
            txt = QString("%1 / %2").arg(curVal).arg(maxVal);
        }

        QFont font = p.font();
        font.setFamily("Consolas");
        font.setStyleHint(QFont::Monospace);
        font.setPixelSize(10);
        font.setBold(true);
        p.setFont(font);

        QRect textRect = rect();
        // Drop shadow for contrast over both filled and empty portions of the bar
        p.setPen(QColor(0, 0, 0, 190));
        p.drawText(textRect.translated(1, 1), Qt::AlignCenter, txt);

        // Foreground text
        p.setPen(m_overBudget ? QColor(0xff, 0xcc, 0xcc) : (theme.isDark ? QColor(0xff, 0xff, 0xff) : theme.textPrimary));
        p.drawText(textRect, Qt::AlignCenter, txt);
    }

private:
    QString m_customText;
    bool m_overBudget;
    MeterColorMode m_colorMode;
};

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
    void hideDiscoveredBanner();
    void refreshBoardSelector();

    void applyTheme(const ThemeColors& theme);

    void updateUsage(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                     int timersUsed, int countersUsed, int bytecodeBytes,
                     bool usesProtection, bool usesSerialBus, int ainUsed = 0,
                     int intRegsUsed = 0, int complexRegsUsed = 0, int ramWorkspaceBytes = 0,
                     bool usesDsp = false, int dspFiltersUsed = 0, bool usesComplex = false,
                     int nvramBytesUsed = 0);

    void updateTimingReport(quint32 scanPeriodUs, quint32 worstCaseUs, quint32 marginUs,
                            quint32 abstractCycles, quint16 marginPct, quint16 safetyMarginPct, bool feasible);

    void updateSecurityStatus(bool isSigned, bool isChunkedContainer = true);
    void updateMultiRateCadence(bool enabled, int baseHz = 0, int medDiv = 48, int slowDiv = 480);
    void updateNvramWearTelemetry(int eraseCycles = 0, int healthPct = 100);

    QLabel* securityBadge() const { return m_securityBadge; }
    QLabel* containerBadge() const { return m_containerBadge; }
    QLabel* multiRateDomainsLabel() const { return m_multiRateDomainsLabel; }
    QLabel* nvramHealthLabel() const { return m_nvramHealthLabel; }

    QSize sizeHint() const override { return QSize(320, 600); }
    QSize minimumSizeHint() const override { return QSize(180, 100); }

signals:
    void profileChanged(const BoardProfile& profile);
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
    void updateFeatureBadges();

    BoardProfile m_profile;
    BoardProfile m_liveProfile;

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
    QLabel* m_nvramHealthLabel;
    BudgetProgressBar* m_dinBar;
    BudgetProgressBar* m_doutBar;
    BudgetProgressBar* m_ainBar;
    QLabel* m_dynamicRegsLabel;
    BudgetProgressBar* m_boolRegsBar;
    BudgetProgressBar* m_intRegsBar;
    BudgetProgressBar* m_floatsBar;
    BudgetProgressBar* m_complexRegsBar;

    // Deterministic Timing Group
    QGroupBox* m_timingGroup;
    QList<QLabel*> m_timingTitleLabels;
    QLabel* m_timingModelLabel;
    QLabel* m_timingPeriodLabel;
    QLabel* m_timingWorstLabel;
    QLabel* m_timingMarginLabel;
    QLabel* m_multiRateDomainsLabel;
    QLabel* m_timingFeasibleBadge;
    QPushButton* m_queryTimingBtn;
};
