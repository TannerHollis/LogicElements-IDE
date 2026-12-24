#include "stdafx.h"
#include "ApplicationOptionsDialog.h"
#include "../settings/AppSettings.h"
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QCheckBox>

// =============================================================================
// Application Options Dialog - Storage, Autosave & User Data Directory Management
// =============================================================================

QWidget* ApplicationOptionsDialog::createAutosaveTab()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    // Group 1: Configuration
    auto* configGroup = new QGroupBox("Automatic Project Backup", tab);
    auto* form = new QFormLayout(configGroup);
    form->setContentsMargins(12, 16, 12, 12);
    form->setSpacing(10);

    m_autosaveEnabledCheck = new QCheckBox("Enable background autosave", configGroup);
    form->addRow("", m_autosaveEnabledCheck);

    m_autosaveIntervalSpin = new QSpinBox(configGroup);
    m_autosaveIntervalSpin->setRange(1, 120);
    m_autosaveIntervalSpin->setSuffix(" min");
    form->addRow("Autosave Frequency:", m_autosaveIntervalSpin);

    m_autosaveMaxCountSpin = new QSpinBox(configGroup);
    m_autosaveMaxCountSpin->setRange(5, 1000);
    m_autosaveMaxCountSpin->setSuffix(" backups");
    form->addRow("Maximum Autosaves to Keep:", m_autosaveMaxCountSpin);

    auto* noteLabel = new QLabel("When the maximum count is exceeded, older autosave files are automatically purged.", configGroup);
    noteLabel->setStyleSheet(QString("color: %1; font-style: italic; font-size: 11px;").arg(t.textSecondary.name()));
    form->addRow("", noteLabel);

    layout->addWidget(configGroup);

    // Connect checkbox toggle to enable/disable spinboxes
    connect(m_autosaveEnabledCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        m_autosaveIntervalSpin->setEnabled(enabled);
        m_autosaveMaxCountSpin->setEnabled(enabled);
    });

    // Group 2: Storage & Maintenance
    auto* storageGroup = new QGroupBox("Autosave Location && Storage", tab);
    auto* storageLayout = new QVBoxLayout(storageGroup);
    storageLayout->setContentsMargins(12, 16, 12, 12);
    storageLayout->setSpacing(10);

    m_autosavesPathLabel = new QLabel(storageGroup);
    m_autosavesPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_autosavesPathLabel->setStyleSheet(QString("color: %1; font-family: 'Consolas', monospace; font-size: 11px; background-color: %2; padding: 4px 6px; border: 1px solid %3; border-radius: 3px;")
                                        .arg(t.textPrimary.name(), t.windowBg.name(), t.borderColor.name()));
    m_autosavesPathLabel->setText(AppSettings::autosavesDirectory());
    storageLayout->addWidget(m_autosavesPathLabel);

    m_autosavesStatsLabel = new QLabel(storageGroup);
    m_autosavesStatsLabel->setStyleSheet(QString("color: %1; font-size: 12px;").arg(t.textSecondary.name()));
    storageLayout->addWidget(m_autosavesStatsLabel);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);

    m_openAutosavesFolderBtn = new QPushButton("Open Autosaves Folder", storageGroup);
    connect(m_openAutosavesFolderBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onOpenAutosavesFolder);
    btnRow->addWidget(m_openAutosavesFolderBtn);

    m_purgeAutosavesBtn = new QPushButton("Purge Old Backups", storageGroup);
    connect(m_purgeAutosavesBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onPurgeAutosaves);
    btnRow->addWidget(m_purgeAutosavesBtn);

    m_clearAllAutosavesBtn = new QPushButton("Clear All Autosaves...", storageGroup);
    connect(m_clearAllAutosavesBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onClearAllAutosaves);
    btnRow->addWidget(m_clearAllAutosavesBtn);

    btnRow->addStretch();
    storageLayout->addLayout(btnRow);

    layout->addWidget(storageGroup);
    layout->addStretch();
    return tab;
}


void ApplicationOptionsDialog::onOpenAutosavesFolder()
{
    QString path = AppSettings::autosavesDirectory();
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void ApplicationOptionsDialog::onOpenUserDataFolder()
{
    QString path = AppSettings::userDataDirectory();
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void ApplicationOptionsDialog::onBrowseUserDataFolder()
{
    QString current = m_userDataPathEdit ? m_userDataPathEdit->text() : AppSettings::userDataDirectory();
    QString dir = QFileDialog::getExistingDirectory(this, "Select Local User Data Directory", current);
    if (!dir.isEmpty()) {
        m_userDataPathEdit->setText(dir);
        if (m_userDataPathLabel) m_userDataPathLabel->setText(dir);
    }
}

void ApplicationOptionsDialog::onResetUserDataFolder()
{
    QString def = AppSettings::defaultUserDataDirectory();
    if (m_userDataPathEdit) m_userDataPathEdit->setText(def);
    if (m_userDataPathLabel) m_userDataPathLabel->setText(def);
}

void ApplicationOptionsDialog::onPurgeAutosaves()
{
    int pruned = AppSettings::pruneAutosaves(m_autosaveMaxCountSpin->value());
    refreshStorageStats();
    if (pruned > 0) {
        QMessageBox::information(this, "Purge Autosaves", QString("Purged %1 older autosave file(s).").arg(pruned));
    } else {
        QMessageBox::information(this, "Purge Autosaves", "No autosave files exceeded the current retention limit.");
    }
}

void ApplicationOptionsDialog::onClearAllAutosaves()
{
    int currentCount = AppSettings::autosavesCount();
    if (currentCount == 0) {
        QMessageBox::information(this, "Clear Autosaves", "The autosaves folder is already empty.");
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::warning(
        this,
        "Clear All Autosaves",
        QString("Are you sure you want to delete all %1 autosave file(s) in:\n%2\n\nThis cannot be undone.")
            .arg(currentCount)
            .arg(AppSettings::autosavesDirectory()),
        QMessageBox::Yes | QMessageBox::Cancel,
        QMessageBox::Cancel
    );

    if (reply == QMessageBox::Yes) {
        AppSettings::clearAllAutosaves();
        refreshStorageStats();
        QMessageBox::information(this, "Clear Autosaves", "All autosave files have been deleted.");
    }
}

void ApplicationOptionsDialog::refreshStorageStats()
{
    int count = AppSettings::autosavesCount();
    qint64 bytes = AppSettings::autosavesTotalBytes();
    double kb = bytes / 1024.0;
    double mb = kb / 1024.0;

    QString sizeStr = (mb >= 1.0) ? QString("%1 MB").arg(mb, 0, 'f', 2) : QString("%1 KB").arg(kb, 0, 'f', 1);
    m_autosavesStatsLabel->setText(QString("Currently stored: %1 autosave file(s) (%2)").arg(count).arg(sizeStr));
}
