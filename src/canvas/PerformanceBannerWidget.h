#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

class PerformanceBannerWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PerformanceBannerWidget(QWidget* parent = nullptr);
    ~PerformanceBannerWidget() override = default;

    void showBanner(double currentFps);
    void hideBanner();
    void updateStyling();

    // Accessors for testing and introspection
    QPushButton* openSettingsButton() const { return m_openSettingsBtn; }
    QPushButton* dontShowAgainButton() const { return m_dontShowAgainBtn; }
    QPushButton* dismissButton() const { return m_dismissBtn; }
    QLabel* messageLabel() const { return m_messageLabel; }
    double lastFps() const { return m_lastFps; }

signals:
    void openSettingsRequested();
    void bannerDismissed();

public slots:
    void onOpenSettingsClicked();
    void onDontShowAgainClicked();
    void onDismissClicked();

private:
    void setupUI();

    QLabel* m_iconLabel;
    QLabel* m_messageLabel;
    QPushButton* m_openSettingsBtn;
    QPushButton* m_dontShowAgainBtn;
    QPushButton* m_dismissBtn;
    double m_lastFps;
};
