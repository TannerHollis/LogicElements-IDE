#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>

class LowFpsPromptDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LowFpsPromptDialog(double detectedFps, QWidget* parent = nullptr);
    ~LowFpsPromptDialog() override = default;

    QCheckBox* suppressCheckBox() const { return m_suppressCheck; }
    QPushButton* openSettingsButton() const { return m_openSettingsBtn; }
    QPushButton* notNowButton() const { return m_notNowBtn; }

    bool shouldOpenSettings() const { return m_shouldOpenSettings; }

public slots:
    void onOpenSettingsClicked();
    void onNotNowClicked();

private:
    void setupUI(double detectedFps);

    QCheckBox* m_suppressCheck;
    QPushButton* m_openSettingsBtn;
    QPushButton* m_notNowBtn;
    bool m_shouldOpenSettings;
};
