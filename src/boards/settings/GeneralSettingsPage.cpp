#include "stdafx.h"
#include "GeneralSettingsPage.h"
#include "../../models/ProjectModel.h"
#include "../../compiler/CircuitCompiler.h"
#include "../../models/ProjectInfo.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QMessageBox>

GeneralSettingsPage::GeneralSettingsPage(ProjectModel* model, QWidget* parent)
    : QScrollArea(parent)
    , m_nameEdit(nullptr)
    , m_versionEdit(nullptr)
    , m_descEdit(nullptr)
    , m_optCombo(nullptr)
    , m_scanRateSpin(nullptr)
    , m_safetyMarginSpin(nullptr)
    , m_chunkedContainerCheck(nullptr)
    , m_simplifyBooleanCheck(nullptr)
    , m_fuseInstructionsCheck(nullptr)
    , m_multiRateCheck(nullptr)
    , m_rateMedDivSpin(nullptr)
    , m_rateSlowDivSpin(nullptr)
    , m_multiRatePreviewLabel(nullptr)
    , m_signBinaryCheck(nullptr)
    , m_publicKeyEdit(nullptr)
    , m_secretKeyEdit(nullptr)
    , m_keygenBtn(nullptr)
{
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setupUI(model);
}

void GeneralSettingsPage::setupUI(ProjectModel* model)
{
    QWidget* metaPage = new QWidget(this);
    QVBoxLayout* metaLayout = new QVBoxLayout(metaPage);
    metaLayout->setSpacing(12);
    metaLayout->setContentsMargins(6, 6, 6, 6);

    const ProjectInfo& pinfo = model ? model->projectInfo() : ProjectInfo();

    // Group 1: General Project Metadata & Timing
    QGroupBox* projectGroup = new QGroupBox("Project Metadata && Scan Timing", metaPage);
    QFormLayout* projLayout = new QFormLayout(projectGroup);
    projLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    projLayout->setSpacing(8);

    m_nameEdit = new QLineEdit(projectGroup);
    m_nameEdit->setText(model ? model->projectName() : "Untitled Project");
    projLayout->addRow("Project Name:", m_nameEdit);

    m_versionEdit = new QLineEdit(projectGroup);
    m_versionEdit->setText(model ? model->projectVersion() : "1.0.0");
    projLayout->addRow("Version:", m_versionEdit);

    m_descEdit = new QLineEdit(projectGroup);
    m_descEdit->setText(pinfo.description);
    m_descEdit->setPlaceholderText("Optional project description...");
    projLayout->addRow("Description:", m_descEdit);

    m_authorEdit = new QLineEdit(pinfo.author, projectGroup);
    projLayout->addRow("Author:", m_authorEdit);
    m_siteEdit = new QLineEdit(pinfo.site, projectGroup);
    m_siteEdit->setPlaceholderText("Customer or site");
    projLayout->addRow("For:", m_siteEdit);

    m_optCombo = new QComboBox(projectGroup);
    m_optCombo->addItem("None (-O0) — 1:1 Debug Mapping", 0);
    m_optCombo->addItem("Basic (-O1) — Safe Direct Destination & DCE", 1);
    m_optCombo->addItem("Full (-O2) — Recommended Production", 2);
    m_optCombo->addItem("Size (-Os) — Maximum Flash Conservation", 3);
    int currentOpt = model ? model->optLevel() : 2;
    int optIdx = m_optCombo->findData(currentOpt);
    if (optIdx >= 0) m_optCombo->setCurrentIndex(optIdx);
    else m_optCombo->setCurrentIndex(2); // default -O2
    projLayout->addRow("Optimization Level:", m_optCombo);

    m_scanRateSpin = new QSpinBox(projectGroup);
    m_scanRateSpin->setRange(0, 100000);
    m_scanRateSpin->setSuffix(" Hz");
    m_scanRateSpin->setSpecialValueText("0 (Free-Running)");
    m_scanRateSpin->setValue(model ? model->scanRateHz() : 0);
    m_scanRateSpin->setToolTip("Fixed cyclic execution rate. When set, target VM enforces deterministic period (0 = free-running).");
    projLayout->addRow("Fixed Scan Rate:", m_scanRateSpin);

    m_safetyMarginSpin = new QSpinBox(projectGroup);
    m_safetyMarginSpin->setRange(100, 500);
    m_safetyMarginSpin->setSuffix(" %");
    m_safetyMarginSpin->setSingleStep(10);
    m_safetyMarginSpin->setValue(model ? model->safetyMarginPct() : 150);
    m_safetyMarginSpin->setToolTip("Compiler timing safety multiplier against target board execution cost (default 150% = 1.5x).");
    projLayout->addRow("Safety Margin:", m_safetyMarginSpin);
    metaLayout->addWidget(projectGroup);

    // Group 2: Binary Container & Optimizations
    QGroupBox* containerGroup = new QGroupBox("Binary Container Format && Code Generation", metaPage);
    QVBoxLayout* containerLayout = new QVBoxLayout(containerGroup);
    containerLayout->setSpacing(6);

    m_chunkedContainerCheck = new QCheckBox("Emit v13 Extensible Chunked Container (.lebin LEB2)", containerGroup);
    m_chunkedContainerCheck->setChecked(pinfo.emitChunkedContainer);
    m_chunkedContainerCheck->setToolTip("Generates chunk-based binary container with FourCC tags (HEAD, INST, BLCK, STAT, ALIS, TIME, RATE, SIGN). Required for multi-rate and signed binaries.");
    containerLayout->addWidget(m_chunkedContainerCheck);

    m_simplifyBooleanCheck = new QCheckBox("Enable Boolean Algebraic Simplification", containerGroup);
    m_simplifyBooleanCheck->setChecked(pinfo.simplifyBoolean);
    m_simplifyBooleanCheck->setToolTip("Applies algebraic reduction rules (identity, annihilation, idempotence, De Morgan's laws) to prune redundant logic gates.");
    containerLayout->addWidget(m_simplifyBooleanCheck);

    m_fuseInstructionsCheck = new QCheckBox("Fuse Compound Instructions (FMA/FMS Hardware Acceleration)", containerGroup);
    m_fuseInstructionsCheck->setChecked(pinfo.fuseInstructions);
    m_fuseInstructionsCheck->setToolTip("Combines multiplication followed by addition/subtraction into single-cycle fused MAC instructions on supported hardware targets.");
    containerLayout->addWidget(m_fuseInstructionsCheck);
    metaLayout->addWidget(containerGroup);

    // Group 3: Multi-Rate Cadence Execution Domains
    QGroupBox* multiRateGroup = new QGroupBox("Multi-Rate Execution Domains", metaPage);
    QVBoxLayout* mrVBox = new QVBoxLayout(multiRateGroup);
    mrVBox->setSpacing(8);

    m_multiRateCheck = new QCheckBox("Enable Multi-Rate Cadence Partitioning (Fast / Medium / Slow)", multiRateGroup);
    m_multiRateCheck->setChecked(pinfo.enableMultiRate);
    m_multiRateCheck->setToolTip("Assigns logic blocks to Fast, Medium, and Slow execution domains with hardware prescalers.");
    mrVBox->addWidget(m_multiRateCheck);

    QFormLayout* mrForm = new QFormLayout();
    mrForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    mrForm->setSpacing(6);

    m_rateMedDivSpin = new QSpinBox(multiRateGroup);
    m_rateMedDivSpin->setRange(2, 1000);
    m_rateMedDivSpin->setValue(pinfo.rateMedDiv > 0 ? pinfo.rateMedDiv : 48);
    m_rateMedDivSpin->setToolTip("Prescaler divisor for the Medium cadence domain (e.g. 48 = base / 48).");
    mrForm->addRow("Medium Domain Divisor:", m_rateMedDivSpin);

    m_rateSlowDivSpin = new QSpinBox(multiRateGroup);
    m_rateSlowDivSpin->setRange(2, 10000);
    m_rateSlowDivSpin->setValue(pinfo.rateSlowDiv > 0 ? pinfo.rateSlowDiv : 480);
    m_rateSlowDivSpin->setToolTip("Prescaler divisor for the Slow cadence domain (e.g. 480 = base / 480).");
    mrForm->addRow("Slow Domain Divisor:", m_rateSlowDivSpin);
    mrVBox->addLayout(mrForm);

    m_multiRatePreviewLabel = new QLabel(multiRateGroup);
    m_multiRatePreviewLabel->setProperty("role", "muted");
    mrVBox->addWidget(m_multiRatePreviewLabel);
    metaLayout->addWidget(multiRateGroup);

    // Group 4: Security & Cryptographic Container Signing
    QGroupBox* secGroup = new QGroupBox("Security && Cryptographic Container Signing", metaPage);
    QVBoxLayout* secVBox = new QVBoxLayout(secGroup);
    secVBox->setSpacing(8);

    m_signBinaryCheck = new QCheckBox("Sign Binary Container with Ed25519 Digital Signature", secGroup);
    m_signBinaryCheck->setChecked(pinfo.signBinary);
    m_signBinaryCheck->setToolTip("Cryptographically signs the container chunk table. Target VM loader verifies signature prior to binary admission.");
    secVBox->addWidget(m_signBinaryCheck);

    QFormLayout* secForm = new QFormLayout();
    secForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    secForm->setSpacing(6);

    m_publicKeyEdit = new QLineEdit(secGroup);
    m_publicKeyEdit->setText(pinfo.ed25519PublicKeyHex);
    m_publicKeyEdit->setPlaceholderText("32-byte Ed25519 public key in hexadecimal (64 chars)...");
    secForm->addRow("Public Key (Hex):", m_publicKeyEdit);

    m_secretKeyEdit = new QLineEdit(secGroup);
    m_secretKeyEdit->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    m_secretKeyEdit->setText(pinfo.ed25519SecretKeyHex);
    m_secretKeyEdit->setPlaceholderText("64-byte Ed25519 private/seed key in hexadecimal (128 chars)...");
    secForm->addRow("Secret Key (Hex):", m_secretKeyEdit);
    secVBox->addLayout(secForm);

    QHBoxLayout* keygenRow = new QHBoxLayout();
    m_keygenBtn = new QPushButton("Generate New Ed25519 Keypair", secGroup);
    connect(m_keygenBtn, &QPushButton::clicked, this, &GeneralSettingsPage::onKeygenClicked);
    keygenRow->addWidget(m_keygenBtn);
    keygenRow->addStretch();
    secVBox->addLayout(keygenRow);
    metaLayout->addWidget(secGroup);

    // Connect rate changes to preview updater
    connect(m_scanRateSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &GeneralSettingsPage::updateMultiRatePreview);
    connect(m_multiRateCheck, &QCheckBox::toggled, this, &GeneralSettingsPage::updateMultiRatePreview);
    connect(m_rateMedDivSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &GeneralSettingsPage::updateMultiRatePreview);
    connect(m_rateSlowDivSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &GeneralSettingsPage::updateMultiRatePreview);
    updateMultiRatePreview();

    metaLayout->addStretch();
    setWidget(metaPage);
}

QString GeneralSettingsPage::projectName() const
{
    return m_nameEdit ? m_nameEdit->text().trimmed() : QString();
}

QString GeneralSettingsPage::projectVersion() const
{
    return m_versionEdit ? m_versionEdit->text().trimmed() : QString();
}

QString GeneralSettingsPage::projectDescription() const
{
    return m_descEdit ? m_descEdit->text().trimmed() : QString();
}

int GeneralSettingsPage::selectedOptLevel() const
{
    return m_optCombo ? m_optCombo->currentData().toInt() : 2;
}

int GeneralSettingsPage::scanRateHz() const
{
    return m_scanRateSpin ? m_scanRateSpin->value() : 0;
}

int GeneralSettingsPage::safetyMarginPct() const
{
    return m_safetyMarginSpin ? m_safetyMarginSpin->value() : 150;
}

bool GeneralSettingsPage::emitChunkedContainer() const
{
    return m_chunkedContainerCheck && m_chunkedContainerCheck->isChecked();
}

bool GeneralSettingsPage::simplifyBoolean() const
{
    return m_simplifyBooleanCheck && m_simplifyBooleanCheck->isChecked();
}

bool GeneralSettingsPage::fuseInstructions() const
{
    return m_fuseInstructionsCheck && m_fuseInstructionsCheck->isChecked();
}

bool GeneralSettingsPage::enableMultiRate() const
{
    return m_multiRateCheck && m_multiRateCheck->isChecked();
}

int GeneralSettingsPage::rateMedDiv() const
{
    return m_rateMedDivSpin ? m_rateMedDivSpin->value() : 48;
}

int GeneralSettingsPage::rateSlowDiv() const
{
    return m_rateSlowDivSpin ? m_rateSlowDivSpin->value() : 480;
}

bool GeneralSettingsPage::signBinary() const
{
    return m_signBinaryCheck && m_signBinaryCheck->isChecked();
}

QString GeneralSettingsPage::publicKeyHex() const
{
    return m_publicKeyEdit ? m_publicKeyEdit->text().trimmed() : QString();
}

QString GeneralSettingsPage::secretKeyHex() const
{
    return m_secretKeyEdit ? m_secretKeyEdit->text().trimmed() : QString();
}

void GeneralSettingsPage::saveToProject(ProjectModel* model)
{
    if (!model) return;
    if (!projectName().isEmpty()) model->setProjectName(projectName());
    if (!projectVersion().isEmpty()) model->setProjectVersion(projectVersion());

    ProjectInfo info = model->projectInfo();
    info.description = projectDescription();
    if (m_authorEdit) info.author = m_authorEdit->text().trimmed();
    if (m_siteEdit) info.site = m_siteEdit->text().trimmed();
    info.optLevel = selectedOptLevel();
    info.scanRateHz = scanRateHz();
    info.safetyMarginPct = safetyMarginPct();
    if (m_chunkedContainerCheck) info.emitChunkedContainer = m_chunkedContainerCheck->isChecked();
    if (m_simplifyBooleanCheck) info.simplifyBoolean = m_simplifyBooleanCheck->isChecked();
    if (m_fuseInstructionsCheck) info.fuseInstructions = m_fuseInstructionsCheck->isChecked();
    if (m_multiRateCheck) info.enableMultiRate = m_multiRateCheck->isChecked();
    if (m_rateMedDivSpin) info.rateMedDiv = m_rateMedDivSpin->value();
    if (m_rateSlowDivSpin) info.rateSlowDiv = m_rateSlowDivSpin->value();
    if (m_signBinaryCheck) info.signBinary = m_signBinaryCheck->isChecked();
    if (m_publicKeyEdit) info.ed25519PublicKeyHex = m_publicKeyEdit->text().trimmed();
    if (m_secretKeyEdit) info.ed25519SecretKeyHex = m_secretKeyEdit->text().trimmed();
    model->setProjectInfo(info);
}

void GeneralSettingsPage::onKeygenClicked()
{
    QString pubHex, privHex;
    if (CircuitCompiler::generateEd25519Keypair(pubHex, privHex)) {
        if (m_publicKeyEdit) m_publicKeyEdit->setText(pubHex);
        if (m_secretKeyEdit) m_secretKeyEdit->setText(privHex);
        if (m_signBinaryCheck) m_signBinaryCheck->setChecked(true);
        QMessageBox::information(this, "Keypair Generated",
            "A new Ed25519 256-bit cryptographic keypair has been generated successfully.\n\n"
            "Public Key:\n" + pubHex + "\n\n"
            "Secret Key:\n" + privHex + "\n\n"
            "The container will now be signed with this key on compilation.");
    } else {
        QMessageBox::warning(this, "Key Generation Failed", "Failed to generate Ed25519 keypair.");
    }
}

void GeneralSettingsPage::updateMultiRatePreview()
{
    if (!m_multiRatePreviewLabel) return;
    int baseRate = m_scanRateSpin ? m_scanRateSpin->value() : 0;
    int medDiv = m_rateMedDivSpin ? m_rateMedDivSpin->value() : 48;
    int slowDiv = m_rateSlowDivSpin ? m_rateSlowDivSpin->value() : 480;
    if (medDiv <= 0) medDiv = 1;
    if (slowDiv <= 0) slowDiv = 1;

    bool enabled = m_multiRateCheck && m_multiRateCheck->isChecked();
    if (m_rateMedDivSpin) m_rateMedDivSpin->setEnabled(enabled);
    if (m_rateSlowDivSpin) m_rateSlowDivSpin->setEnabled(enabled);

    if (!enabled) {
        m_multiRatePreviewLabel->setText("<span style='color:#888888;'>Single-rate execution: all logic runs at the base scan rate.</span>");
        return;
    }

    if (baseRate > 0) {
        double medHz = static_cast<double>(baseRate) / medDiv;
        double slowHz = static_cast<double>(baseRate) / slowDiv;
        m_multiRatePreviewLabel->setText(QString(
            "<b>Fast:</b> %1 Hz (1x) &nbsp;|&nbsp; "
            "<b>Med:</b> %2 Hz (/%3) &nbsp;|&nbsp; "
            "<b>Slow:</b> %4 Hz (/%5)"
        ).arg(baseRate).arg(medHz, 0, 'f', 1).arg(medDiv).arg(slowHz, 0, 'f', 1).arg(slowDiv));
    } else {
        m_multiRatePreviewLabel->setText(QString(
            "<b>Fast:</b> 1x &nbsp;|&nbsp; <b>Med:</b> 1/%1 &nbsp;|&nbsp; <b>Slow:</b> 1/%2 (Free-running base rate)"
        ).arg(medDiv).arg(slowDiv));
    }
}
