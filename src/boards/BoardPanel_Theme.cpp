#include "stdafx.h"
#include "BoardPanel.h"
#include "../styles/ThemeManager.h"
#include "BudgetProgressBar.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QMenu>
#include <QtCore/QDir>
#include <QtCore/QRegularExpression>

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
