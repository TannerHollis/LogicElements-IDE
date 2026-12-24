#pragma once

#include <QtWidgets/QScrollArea>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

class ProjectModel;
class QGroupBox;
struct ProjectInfo;

class GeneralSettingsPage : public QScrollArea
{
    Q_OBJECT

public:
    explicit GeneralSettingsPage(ProjectModel* model, QWidget* parent = nullptr);
    ~GeneralSettingsPage() override = default;

    QString projectName() const;
    QString projectVersion() const;
    QString projectDescription() const;
    QLineEdit* authorEdit() const { return m_authorEdit; }
    QLineEdit* siteEdit() const { return m_siteEdit; }
    int selectedOptLevel() const;
    int scanRateHz() const;
    int safetyMarginPct() const;

    bool emitChunkedContainer() const;
    bool simplifyBoolean() const;
    bool fuseInstructions() const;
    bool enableMultiRate() const;
    int rateMedDiv() const;
    int rateSlowDiv() const;
    bool signBinary() const;
    QString publicKeyHex() const;
    QString secretKeyHex() const;

    void saveToProject(ProjectModel* model);

public slots:
    void updateMultiRatePreview();
    void onKeygenClicked();

private:
    void setupUI(ProjectModel* model);
    QGroupBox* makeProjectGroup(const ProjectModel* model, const ProjectInfo& pinfo);
    QGroupBox* makeContainerGroup(const ProjectInfo& pinfo);
    QGroupBox* makeMultiRateGroup(const ProjectInfo& pinfo);
    QGroupBox* makeSigningGroup(const ProjectInfo& pinfo);

    QLineEdit* m_nameEdit;
    QLineEdit* m_versionEdit;
    QLineEdit* m_descEdit;
    QLineEdit* m_authorEdit = nullptr;
    QLineEdit* m_siteEdit = nullptr;
    QComboBox* m_optCombo;
    QSpinBox* m_scanRateSpin;
    QSpinBox* m_safetyMarginSpin;
    QCheckBox* m_chunkedContainerCheck;
    QCheckBox* m_simplifyBooleanCheck;
    QCheckBox* m_fuseInstructionsCheck;
    QCheckBox* m_multiRateCheck;
    QSpinBox* m_rateMedDivSpin;
    QSpinBox* m_rateSlowDivSpin;
    QLabel* m_multiRatePreviewLabel;
    QCheckBox* m_signBinaryCheck;
    QLineEdit* m_publicKeyEdit;
    QLineEdit* m_secretKeyEdit;
    QPushButton* m_keygenBtn;
};
