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
    updateStyling();
    setVisible(false);
}

void PerformanceBannerWidget::setupUI()
{
    setFixedHeight(38);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 4, 10, 4);
    layout->setSpacing(10);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setText("[NOTICE]");
    m_iconLabel->setStyleSheet("font-size: 11px; font-weight: bold; color: #ffb900; background: transparent; padding: 1px 4px; border: 1px solid #ffb900; border-radius: 2px;");
    layout->addWidget(m_iconLabel);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setStyleSheet("font-size: 12px; font-weight: 500; background: transparent;");
    layout->addWidget(m_messageLabel);

    layout->addSpacerItem(new QSpacerItem(10, 10, QSizePolicy::Expanding, QSizePolicy::Minimum));

    m_openSettingsBtn = new QPushButton(tr("Open Settings..."), this);
    m_openSettingsBtn->setCursor(Qt::PointingHandCursor);
    connect(m_openSettingsBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onOpenSettingsClicked);
    layout->addWidget(m_openSettingsBtn);

    m_dontShowAgainBtn = new QPushButton(tr("Don't show again"), this);
    m_dontShowAgainBtn->setCursor(Qt::PointingHandCursor);
    connect(m_dontShowAgainBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onDontShowAgainClicked);
    layout->addWidget(m_dontShowAgainBtn);

    m_dismissBtn = new QPushButton("x", this);
    m_dismissBtn->setCursor(Qt::PointingHandCursor);
    m_dismissBtn->setToolTip(tr("Dismiss"));
    m_dismissBtn->setFixedSize(24, 24);
    connect(m_dismissBtn, &QPushButton::clicked, this, &PerformanceBannerWidget::onDismissClicked);
    layout->addWidget(m_dismissBtn);
}

void PerformanceBannerWidget::updateStyling()
{
    bool isDark = true;
    if (ThemeManager::instance()) {
        isDark = ThemeManager::instance()->currentTheme().isDark;
    }

    if (isDark) {
        setStyleSheet(
            "PerformanceBannerWidget {"
            "    background-color: #2b2212;"
            "    border-bottom: 1px solid #78531c;"
            "    border-top: 1px solid #78531c;"
            "}"
            "QLabel {"
            "    color: #fde68a;"
            "}"
            "QPushButton#openSettingsBtn {"
            "    background-color: #d97706;"
            "    color: #ffffff;"
            "    border: 1px solid #f59e0b;"
            "    border-radius: 4px;"
            "    padding: 3px 12px;"
            "    font-weight: 600;"
            "    font-size: 11px;"
            "}"
            "QPushButton#openSettingsBtn:hover {"
            "    background-color: #b45309;"
            "}"
            "QPushButton#dontShowAgainBtn {"
            "    background-color: transparent;"
            "    color: #cbd5e1;"
            "    border: 1px solid #475569;"
            "    border-radius: 4px;"
            "    padding: 3px 10px;"
            "    font-size: 11px;"
            "}"
            "QPushButton#dontShowAgainBtn:hover {"
            "    background-color: #334155;"
            "    color: #ffffff;"
            "}"
            "QPushButton#dismissBtn {"
            "    background-color: transparent;"
            "    color: #94a3b8;"
            "    border: none;"
            "    border-radius: 12px;"
            "    font-size: 13px;"
            "    font-weight: bold;"
            "}"
            "QPushButton#dismissBtn:hover {"
            "    background-color: #475569;"
            "    color: #ffffff;"
            "}"
        );
    } else {
        setStyleSheet(
            "PerformanceBannerWidget {"
            "    background-color: #fffbeb;"
            "    border-bottom: 1px solid #fde68a;"
            "    border-top: 1px solid #fde68a;"
            "}"
            "QLabel {"
            "    color: #78350f;"
            "}"
            "QPushButton#openSettingsBtn {"
            "    background-color: #d97706;"
            "    color: #ffffff;"
            "    border: 1px solid #b45309;"
            "    border-radius: 4px;"
            "    padding: 3px 12px;"
            "    font-weight: 600;"
            "    font-size: 11px;"
            "}"
            "QPushButton#openSettingsBtn:hover {"
            "    background-color: #b45309;"
            "}"
            "QPushButton#dontShowAgainBtn {"
            "    background-color: transparent;"
            "    color: #475569;"
            "    border: 1px solid #cbd5e1;"
            "    border-radius: 4px;"
            "    padding: 3px 10px;"
            "    font-size: 11px;"
            "}"
            "QPushButton#dontShowAgainBtn:hover {"
            "    background-color: #f1f5f9;"
            "    color: #0f172a;"
            "}"
            "QPushButton#dismissBtn {"
            "    background-color: transparent;"
            "    color: #64748b;"
            "    border: none;"
            "    border-radius: 12px;"
            "    font-size: 13px;"
            "    font-weight: bold;"
            "}"
            "QPushButton#dismissBtn:hover {"
            "    background-color: #e2e8f0;"
            "    color: #0f172a;"
            "}"
        );
    }

    if (m_openSettingsBtn) m_openSettingsBtn->setObjectName("openSettingsBtn");
    if (m_dontShowAgainBtn) m_dontShowAgainBtn->setObjectName("dontShowAgainBtn");
    if (m_dismissBtn) m_dismissBtn->setObjectName("dismissBtn");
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
    updateStyling();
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
