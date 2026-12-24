#include "stdafx.h"
#include "LowFpsPromptDialog.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>

LowFpsPromptDialog::LowFpsPromptDialog(double detectedFps, QWidget* parent)
    : QDialog(parent)
    , m_suppressCheck(nullptr)
    , m_openSettingsBtn(nullptr)
    , m_notNowBtn(nullptr)
    , m_shouldOpenSettings(false)
{
    setWindowTitle("Performance Advisory - Canvas Frame Rate");
    setMinimumWidth(480);
    setupUI(detectedFps);
}

void LowFpsPromptDialog::setupUI(double detectedFps)
{

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(18, 18, 18, 18);
    mainLayout->setSpacing(14);

    // Warning Header Banner
    auto* headerWidget = new QFrame(this);
    headerWidget->setObjectName("banner");
    auto* headerLayout = new QVBoxLayout(headerWidget);
    headerLayout->setContentsMargins(8, 8, 8, 8);
    headerLayout->setSpacing(4);

    auto* titleLabel = new QLabel(QString("<b>Low Canvas Frame Rate: %1 FPS</b> (Target: 30+ FPS)").arg(detectedFps, 0, 'f', 1), headerWidget);
    headerLayout->addWidget(titleLabel);

    auto* subLabel = new QLabel("Canvas rendering has dropped below 30 FPS with hardware acceleration disabled.", headerWidget);
    headerLayout->addWidget(subLabel);
    mainLayout->addWidget(headerWidget);

    // Prompt message
    auto* descLabel = new QLabel(
        "Hardware acceleration is currently disabled. Would you like to open Settings to enable hardware "
        "acceleration and choose which GPU to use for high-speed rendering?",
        this
    );
    descLabel->setWordWrap(true);
    mainLayout->addWidget(descLabel);

    // Suppress checkbox
    m_suppressCheck = new QCheckBox("Don't show this to me again", this);
    mainLayout->addWidget(m_suppressCheck);

    // Buttons
    auto* btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(10);
    btnLayout->addStretch();

    m_notNowBtn = new QPushButton("Not Now", this);
    connect(m_notNowBtn, &QPushButton::clicked, this, &LowFpsPromptDialog::onNotNowClicked);
    btnLayout->addWidget(m_notNowBtn);

    m_openSettingsBtn = new QPushButton("Open Settings...", this);
    m_openSettingsBtn->setObjectName("openSettingsBtn");
    m_openSettingsBtn->setDefault(true);
    connect(m_openSettingsBtn, &QPushButton::clicked, this, &LowFpsPromptDialog::onOpenSettingsClicked);
    btnLayout->addWidget(m_openSettingsBtn);

    mainLayout->addLayout(btnLayout);
}

void LowFpsPromptDialog::onOpenSettingsClicked()
{
    m_shouldOpenSettings = true;
    if (m_suppressCheck && m_suppressCheck->isChecked()) {
        AppSettings::setSuppressLowFpsPrompt(true);
    }
    accept();
}

void LowFpsPromptDialog::onNotNowClicked()
{
    m_shouldOpenSettings = false;
    if (m_suppressCheck && m_suppressCheck->isChecked()) {
        AppSettings::setSuppressLowFpsPrompt(true);
    }
    reject();
}
