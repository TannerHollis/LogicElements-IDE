#include "stdafx.h"
#include "BoardPanel.h"
#include "../styles/ThemeManager.h"
#include "BudgetProgressBar.h"
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QMenu>
#include <QtCore/QDir>
#include <QtCore/QRegularExpression>

/// The style sheet of the application does the rest, also after a change of theme.
void BoardPanel::setLabelRoles()
{
    setRole(m_discoveryLabel, "small strong");
    setRole(m_dismissDiscoveredBtn, "close");
    setRole(m_boardNameLabel, "accent strong");
    setRole(m_boardArchLabel, "muted small");
    setRole(m_slotStatusLabel, "small strong");
    for (QLabel* label : m_meterTitleLabels) setRole(label, "muted small");
    setRole(m_dynamicRegsLabel, "boxed muted tiny mono");
    setRole(m_validationStatusLabel, "muted small strong");
    for (QLabel* label : m_timingTitleLabels) setRole(label, "muted small");
    setRole(m_timingModelLabel, "small strong");
    for (QLabel* label : {m_timingPeriodLabel, m_timingWorstLabel, m_timingMarginLabel, m_multiRateDomainsLabel}) setRole(label, "small mono");
    setRole(m_timingFeasibleBadge, "chip muted");
}

void BoardPanel::applyTheme(const ThemeColors&)
{
    // The bars paint themselves in the colors of the theme
    for (BudgetProgressBar* bar : findChildren<BudgetProgressBar*>()) bar->update();
}

void BoardPanel::refreshBoardSelector()
{
    setProfile(m_profile);
}

void BoardPanel::showDiscoveredBoard(const BoardProfile& liveProfile)
{
    updateLiveBoard(liveProfile);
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

void BoardPanel::updateLiveBoard(const BoardProfile& liveProfile)
{
    m_liveProfile = liveProfile;
    m_isLive = true;
    updateSlotStatus();
}

void BoardPanel::clearLiveBoard()
{
    m_liveProfile = BoardProfile();
    m_isLive = false;
    hideDiscoveredBanner();
    updateSlotStatus();
}

void BoardPanel::updateSlotStatus()
{
    // Which slot runs is something that only the board itself knows
    const int count = m_isLive ? m_liveProfile.limits().configSlots : m_profile.limits().configSlots;
    if (m_slotStatusLabel) {
        m_slotStatusLabel->setText(m_isLive ? tr("Running: slot %1 of %2").arg(m_liveProfile.activeSlot()).arg(count)
                                            : tr("Slots: %1").arg(count));
    }
    if (m_switchSlotBtn) m_switchSlotBtn->setVisible(m_isLive && count > 1);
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
    emit changeBoardRequested(m_liveProfile);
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
        emit userConfigSaved(name.trimmed(), QDir(BoardProfile::userConfigsDirectory()).filePath(fileName));
        QMessageBox::information(
            this, "Saved Board Config",
            QString("Saved '%1' to your configs. To use it in this project, click Use in Project.").arg(name.trimmed()));
    } else {
        QMessageBox::warning(this, "Save Failed", "Failed to write board configuration file.");
    }
}

void BoardPanel::onSwitchSlotClicked()
{
    const int numSlots = m_liveProfile.limits().configSlots;
    const int active = m_liveProfile.activeSlot();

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
