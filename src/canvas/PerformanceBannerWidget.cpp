#include "stdafx.h"
#include "PerformanceBannerWidget.h"
#include "../settings/AppSettings.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QSpacerItem>

PerformanceBannerWidget::PerformanceBannerWidget(QWidget* parent)
    : QWidget(parent)
    , m_iconLabel(nullptr)
    , m_messageLabel(nullptr)
    , m_openSettingsBtn(nullptr)
    , m_dontShowAgainBtn(nullptr)
    , m_dismissBtn(nullptr)
    , m_lastFps(0.0)
{
    setupUI();
    setVisible(false);
}

void PerformanceBannerWidget::setupUI()
{
    setAttribute(Qt::WA_StyledBackground); // or a plain widget leaves out the background of the style sheet
    setFixedHeight(38);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 4, 10, 4);
    layout->setSpacing(10);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setText("[NOTICE]");
    m_iconLabel->setObjectName("kind");
    setRole(m_iconLabel, "small strong");
    layout->addWidget(m_iconLabel);

    m_messageLabel = new QLabel(this);
    layout->addWidget(m_messageLabel);

    layout->addSpacerItem(new QSpacerItem(10, 10, QSizePolicy::Expanding, QSizePolicy::Minimum));

    m_openSettingsBtn = new QPushButton(tr("Open Settings..."), this);
    m_openSettingsBtn->setObjectName("openSettingsBtn");
    setRole(m_openSettingsBtn, "small");
    m_openSettingsBtn->setCursor(Qt::PointingHandCursor);
    connect(m_openSettingsBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onOpenSettingsClicked);
    layout->addWidget(m_openSettingsBtn);

    m_dontShowAgainBtn = new QPushButton(tr("Don't show again"), this);
    m_dontShowAgainBtn->setObjectName("dontShowAgainBtn");
    setRole(m_dontShowAgainBtn, "small");
    m_dontShowAgainBtn->setCursor(Qt::PointingHandCursor);
    connect(m_dontShowAgainBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onDontShowAgainClicked);
    layout->addWidget(m_dontShowAgainBtn);

    m_dismissBtn = new QPushButton("x", this);
    m_dismissBtn->setObjectName("dismissBtn");
    setRole(m_dismissBtn, "close");
    m_dismissBtn->setCursor(Qt::PointingHandCursor);
    m_dismissBtn->setToolTip(tr("Dismiss"));
    m_dismissBtn->setFixedSize(24, 24);
    connect(m_dismissBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onDismissClicked);
    layout->addWidget(m_dismissBtn);
}

void PerformanceBannerWidget::showBanner(double currentFps)
{
    // Strictly only when hardware acceleration is disabled and not suppressed
    if (AppSettings::hardwareAccelerationEnabled() || AppSettings::suppressLowFpsPrompt() || !AppSettings::lowFpsPromptEnabled()) {
        hideBanner();
        return;
    }

    m_lastFps = currentFps;
    m_messageLabel->setText(tr("Canvas performance is below 30 FPS (%1 FPS). Hardware acceleration is disabled.")
                                .arg(currentFps, 0, 'f', 1));
    setVisible(true);
}

void PerformanceBannerWidget::hideBanner()
{
    setVisible(false);
}

void PerformanceBannerWidget::onOpenSettingsClicked()
{
    hideBanner();
    emit openSettingsRequested();
}

void PerformanceBannerWidget::onDontShowAgainClicked()
{
    AppSettings::setSuppressLowFpsPrompt(true);
    hideBanner();
    emit bannerDismissed();
}

void PerformanceBannerWidget::onDismissClicked()
{
    hideBanner();
    emit bannerDismissed();
}
