#include "stdafx.h"
#include "ProjectSettingsDialog.h"
#include "CustomNodeEditorDialog.h"
#include "../compiler/CircuitCompiler.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QUuid>
#include <QtGui/QShowEvent>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QApplication>
#include <QtWidgets/QScrollArea>

ProjectSettingsDialog::ProjectSettingsDialog(ProjectModel* model, const BoardProfile& currentProfile, QWidget* parent)
    : QDialog(parent)
    , m_projectModel(model)
    , m_profile(currentProfile)
    , m_splitter(nullptr)
    , m_filterEdit(nullptr)
    , m_categoryTree(nullptr)
    , m_pageTitleLabel(nullptr)
    , m_stackedWidget(nullptr)
    , m_tabWidget(nullptr)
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
    , m_boardCombo(nullptr)
    , m_loadBtn(nullptr)
    , m_saveBtn(nullptr)
    , m_queryLiveBtn(nullptr)
    , m_archLabel(nullptr)
    , m_timingCostLabel(nullptr)
    , m_dinLabel(nullptr)
    , m_doutLabel(nullptr)
    , m_ainLabel(nullptr)
    , m_registersLabel(nullptr)
    , m_timersLabel(nullptr)
    , m_slotLabel(nullptr)
    , m_featuresLabel(nullptr)
    , m_inputsTable(nullptr)
    , m_outputsTable(nullptr)
    , m_analogsTable(nullptr)
    , m_analogOutputsTable(nullptr)
    , m_registersTable(nullptr)
    , m_variablesTable(nullptr)
    , m_tagsTable(nullptr)
    , m_customNodesTable(nullptr)
    , m_eventRecTab(nullptr)
    , m_eventRecEnableCheck(nullptr)
    , m_eventRecTriggerStatusLabel(nullptr)
    , m_eventRecTriggerTable(nullptr)
    , m_nvramBudgetLabel(nullptr)
    , m_serEnableCheck(nullptr)
    , m_serCapacitySpin(nullptr)
    , m_serRegistersTable(nullptr)
{
    for (int i = 0; i < 3; ++i) {
        m_levelEnableCheck[i] = nullptr;
        m_levelRateDivSpin[i] = nullptr;
        m_levelLengthSpin[i] = nullptr;
        m_levelPreTriggerSpin[i] = nullptr;
        m_levelRegistersTable[i] = nullptr;
    }

    setWindowTitle("Project Settings & Target Microcontroller");
    resize(960, 680);
    setMinimumSize(820, 560);
    setupUI();
    updateSpecsPreview();
    populateInputsTable();
    populateOutputsTable();
    populateAnalogsTable();
    populateAnalogOutputsTable();
    populateRegistersTable();
    populateVariablesTable();
    populateTagsTable();
    populateCustomNodesTable();
    populateEventRecorderSettings();
}

void ProjectSettingsDialog::setupUI()
{
    QVBoxLayout* rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(8);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    // Main horizontal splitter (matching STM32CubeIDE / Eclipse Properties layout)
    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setStyleSheet(
        "QSplitter::handle:horizontal { background-color: #3e3e42; width: 5px; }"
        "QSplitter::handle:horizontal:hover { background-color: #007acc; }"
    );

    // -------------------------------------------------------------------------
    // Left Pane: Search Filter + Category Tree
    // -------------------------------------------------------------------------
    QWidget* leftContainer = new QWidget(m_splitter);
    leftContainer->setMinimumWidth(200);
    QVBoxLayout* leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 4, 0);
    leftLayout->setSpacing(6);

    m_filterEdit = new QLineEdit(leftContainer);
    m_filterEdit->setPlaceholderText("type filter text");
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setStyleSheet(
        "QLineEdit { background-color: #252526; color: #ffffff; border: 1px solid #3e3e42; "
        "border-radius: 2px; padding: 4px 6px; font-size: 11px; } "
        "QLineEdit:focus { border: 1px solid #007acc; }"
    );
    leftLayout->addWidget(m_filterEdit);

    m_categoryTree = new QTreeWidget(leftContainer);
    m_categoryTree->setMinimumWidth(180);
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setIndentation(16);
    m_categoryTree->setAnimated(true);
    m_categoryTree->setStyleSheet(
        "QTreeWidget { background-color: #1e1e1e; color: #cccccc; border: 1px solid #3e3e42; border-radius: 2px; outline: none; font-size: 11px; }"
        "QTreeWidget::item { padding: 5px 6px; min-height: 22px; }"
        "QTreeWidget::item:hover { background-color: #2a2d2e; color: #ffffff; }"
        "QTreeWidget::item:selected { background-color: #094771; color: #ffffff; border: 1px solid #007acc; }"
    );
    leftLayout->addWidget(m_categoryTree, 1);
    m_splitter->addWidget(leftContainer);

    // -------------------------------------------------------------------------
    // Right Pane: Header Title + Divider + Stacked Content Pages
    // -------------------------------------------------------------------------
    QWidget* rightContainer = new QWidget(m_splitter);
    QVBoxLayout* rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(8, 0, 0, 0);
    rightLayout->setSpacing(8);

    m_pageTitleLabel = new QLabel("Project Metadata", rightContainer);
    m_pageTitleLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #ffffff; padding: 0px 0px 2px 2px;");
    rightLayout->addWidget(m_pageTitleLabel);

    QFrame* divider = new QFrame(rightContainer);
    divider->setFrameShape(QFrame::HLine);
    divider->setFrameShadow(QFrame::Plain);
    divider->setStyleSheet("color: #3e3e42; background-color: #3e3e42; max-height: 1px; min-height: 1px;");
    rightLayout->addWidget(divider);

    m_stackedWidget = new QStackedWidget(rightContainer);
    rightLayout->addWidget(m_stackedWidget, 1);
    m_splitter->addWidget(rightContainer);

    // =========================================================================
    // Page 0: Project Metadata & Compiler Options
    // =========================================================================
    QScrollArea* metaScroll = new QScrollArea(m_stackedWidget);
    metaScroll->setWidgetResizable(true);
    metaScroll->setFrameShape(QFrame::NoFrame);

    QWidget* metaPage = new QWidget(metaScroll);
    QVBoxLayout* metaLayout = new QVBoxLayout(metaPage);
    metaLayout->setSpacing(12);
    metaLayout->setContentsMargins(6, 6, 6, 6);

    const ProjectInfo& pinfo = m_projectModel ? m_projectModel->projectInfo() : ProjectInfo();

    // Group 1: General Project Metadata & Timing
    QGroupBox* projectGroup = new QGroupBox("Project Metadata & Scan Timing", metaPage);
    QFormLayout* projLayout = new QFormLayout(projectGroup);
    projLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    projLayout->setSpacing(8);

    m_nameEdit = new QLineEdit(projectGroup);
    m_nameEdit->setText(m_projectModel ? m_projectModel->projectName() : "Untitled Project");
    projLayout->addRow("Project Name:", m_nameEdit);

    m_versionEdit = new QLineEdit(projectGroup);
    m_versionEdit->setText(m_projectModel ? m_projectModel->projectVersion() : "1.0.0");
    projLayout->addRow("Version:", m_versionEdit);

    m_descEdit = new QLineEdit(projectGroup);
    m_descEdit->setText(pinfo.description);
    m_descEdit->setPlaceholderText("Optional project description...");
    projLayout->addRow("Description:", m_descEdit);

    m_optCombo = new QComboBox(projectGroup);
    m_optCombo->addItem("None (-O0) — 1:1 Debug Mapping", 0);
    m_optCombo->addItem("Basic (-O1) — Safe Direct Destination & DCE", 1);
    m_optCombo->addItem("Full (-O2) — Recommended Production", 2);
    m_optCombo->addItem("Size (-Os) — Maximum Flash Conservation", 3);
    int currentOpt = m_projectModel ? m_projectModel->optLevel() : 2;
    int optIdx = m_optCombo->findData(currentOpt);
    if (optIdx >= 0) m_optCombo->setCurrentIndex(optIdx);
    else m_optCombo->setCurrentIndex(2); // default -O2
    projLayout->addRow("Optimization Level:", m_optCombo);

    m_scanRateSpin = new QSpinBox(projectGroup);
    m_scanRateSpin->setRange(0, 100000);
    m_scanRateSpin->setSuffix(" Hz");
    m_scanRateSpin->setSpecialValueText("0 (Free-Running)");
    m_scanRateSpin->setValue(m_projectModel ? m_projectModel->scanRateHz() : 0);
    m_scanRateSpin->setToolTip("Fixed cyclic execution rate. When set, target VM enforces deterministic period (0 = free-running).");
    projLayout->addRow("Fixed Scan Rate:", m_scanRateSpin);

    m_safetyMarginSpin = new QSpinBox(projectGroup);
    m_safetyMarginSpin->setRange(100, 500);
    m_safetyMarginSpin->setSuffix(" %");
    m_safetyMarginSpin->setSingleStep(10);
    m_safetyMarginSpin->setValue(m_projectModel ? m_projectModel->safetyMarginPct() : 150);
    m_safetyMarginSpin->setToolTip("Compiler timing safety multiplier against target board execution cost (default 150% = 1.5x).");
    projLayout->addRow("Safety Margin:", m_safetyMarginSpin);
    metaLayout->addWidget(projectGroup);

    // Group 2: Binary Container & Optimizations
    QGroupBox* containerGroup = new QGroupBox("Binary Container Format & Code Generation", metaPage);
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
    m_multiRatePreviewLabel->setStyleSheet("padding: 4px 6px; background-color: #252526; border: 1px solid #3e3e42; border-radius: 3px; font-size: 11px;");
    mrVBox->addWidget(m_multiRatePreviewLabel);
    metaLayout->addWidget(multiRateGroup);

    // Group 4: Security & Cryptographic Container Signing
    QGroupBox* secGroup = new QGroupBox("Security & Cryptographic Container Signing", metaPage);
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
    m_keygenBtn->setStyleSheet("background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; border-radius: 2px; padding: 4px 12px; font-size: 11px;");
    connect(m_keygenBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onKeygenClicked);
    keygenRow->addWidget(m_keygenBtn);
    keygenRow->addStretch();
    secVBox->addLayout(keygenRow);
    metaLayout->addWidget(secGroup);

    // Connect rate changes to preview updater
    connect(m_scanRateSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateMultiRatePreview);
    connect(m_multiRateCheck, &QCheckBox::toggled, this, &ProjectSettingsDialog::updateMultiRatePreview);
    connect(m_rateMedDivSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateMultiRatePreview);
    connect(m_rateSlowDivSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateMultiRatePreview);
    updateMultiRatePreview();

    metaLayout->addStretch();
    metaScroll->setWidget(metaPage);
    m_stackedWidget->addWidget(metaScroll); // Index 0

    // =========================================================================
    // Page 1: Target Microcontroller Board & Hardware Limits
    // =========================================================================
    QWidget* boardPage = new QWidget(m_stackedWidget);
    QVBoxLayout* boardSubLayout = new QVBoxLayout(boardPage);
    boardSubLayout->setSpacing(10);
    boardSubLayout->setContentsMargins(6, 6, 6, 6);

    QGroupBox* boardGroup = new QGroupBox("Target Microcontroller Board", boardPage);
    QVBoxLayout* boardLayout = new QVBoxLayout(boardGroup);
    boardLayout->setSpacing(10);

    QHBoxLayout* comboRow = new QHBoxLayout();
    QLabel* targetLbl = new QLabel("Active Board Profile:", boardGroup);
    targetLbl->setFixedWidth(130);
    comboRow->addWidget(targetLbl);

    m_boardCombo = new QComboBox(boardGroup);
    m_boardCombo->blockSignals(true);

    auto userConfigs = BoardProfile::loadUserConfigs();
    if (!userConfigs.isEmpty()) {
        for (auto it = userConfigs.begin(); it != userConfigs.end(); ++it) {
            m_boardCombo->addItem(QString("%1 (User Config)").arg(it.key()), QString("user:%1").arg(it.key()));
        }
    }

    auto builtins = BoardProfile::builtinProfiles();
    for (auto it = builtins.begin(); it != builtins.end(); ++it) {
        m_boardCombo->addItem(it.key(), QString("builtin:%1").arg(it.key()));
    }

    m_boardCombo->addItem("Custom (Project Embedded)", "custom");

    QString curName = m_profile.name().trimmed();
    bool selected = false;
    for (int i = 0; i < m_boardCombo->count(); ++i) {
        QString data = m_boardCombo->itemData(i).toString();
        if (data == QString("user:%1").arg(curName) || data == QString("builtin:%1").arg(curName)) {
            m_boardCombo->setCurrentIndex(i);
            selected = true;
            break;
        }
    }
    if (!selected && !curName.isEmpty()) {
        for (int i = 0; i < m_boardCombo->count(); ++i) {
            if (m_boardCombo->itemText(i).contains(curName, Qt::CaseInsensitive)) {
                m_boardCombo->setCurrentIndex(i);
                selected = true;
                break;
            }
        }
    }
    if (!selected) {
        int customIdx = m_boardCombo->findData("custom");
        if (customIdx >= 0) m_boardCombo->setCurrentIndex(customIdx);
    }
    m_boardCombo->blockSignals(false);

    comboRow->addWidget(m_boardCombo, 1);
    boardLayout->addLayout(comboRow);

    QHBoxLayout* actionsRow = new QHBoxLayout();
    m_loadBtn = new QPushButton("Load Profile (.leconfig)...", boardGroup);
    m_saveBtn = new QPushButton("Export Profile...", boardGroup);
    m_queryLiveBtn = new QPushButton("Query Live MCU", boardGroup);
    actionsRow->addWidget(m_loadBtn);
    actionsRow->addWidget(m_saveBtn);
    actionsRow->addWidget(m_queryLiveBtn);
    boardLayout->addLayout(actionsRow);

    QGroupBox* specBox = new QGroupBox("Hardware Limits & Capabilities (Set by Board Designer)", boardGroup);
    QFormLayout* specLayout = new QFormLayout(specBox);
    specLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    specLayout->setSpacing(6);

    m_archLabel = new QLabel(specBox);
    m_archLabel->setStyleSheet("color: #4fc3f7; font-weight: bold;");
    specLayout->addRow("Platform:", m_archLabel);

    m_timingCostLabel = new QLabel(specBox);
    m_timingCostLabel->setStyleSheet("color: #ce9178;");
    specLayout->addRow("Execution Speed:", m_timingCostLabel);

    m_slotLabel = new QLabel(specBox);
    specLayout->addRow("Flash Program Space:", m_slotLabel);

    m_dinLabel = new QLabel(specBox);
    specLayout->addRow("Digital I/O Limit:", m_dinLabel);

    m_ainLabel = new QLabel(specBox);
    specLayout->addRow("Analog Channels Limit:", m_ainLabel);

    m_registersLabel = new QLabel(specBox);
    specLayout->addRow("Internal Registers:", m_registersLabel);

    m_timersLabel = new QLabel(specBox);
    specLayout->addRow("Timers & Counters:", m_timersLabel);

    m_featuresLabel = new QLabel(specBox);
    m_featuresLabel->setStyleSheet("color: #81c784;");
    specLayout->addRow("Enabled Features:", m_featuresLabel);

    boardLayout->addWidget(specBox);
    boardSubLayout->addWidget(boardGroup);
    boardSubLayout->addStretch();
    m_stackedWidget->addWidget(boardPage); // Index 1

    // =========================================================================
    // Page 2: Digital Inputs
    // =========================================================================
    QWidget* inputsPage = new QWidget(m_stackedWidget);
    QVBoxLayout* inLayout = new QVBoxLayout(inputsPage);
    inLayout->setSpacing(8);
    inLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* inNote = new QLabel("Assign aliases and software debounce filtering (ms) for inputs:", inputsPage);
    inNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    inNote->setWordWrap(true);
    inLayout->addWidget(inNote);

    m_inputsTable = new QTableWidget(inputsPage);
    m_inputsTable->setColumnCount(3);
    m_inputsTable->setHorizontalHeaderLabels(QStringList() << "Input" << "Alias" << "Debounce");
    m_inputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_inputsTable->verticalHeader()->setVisible(false);
    m_inputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                 "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    inLayout->addWidget(m_inputsTable, 1);
    m_stackedWidget->addWidget(inputsPage); // Index 2

    // =========================================================================
    // Page 3: Digital Outputs
    // =========================================================================
    QWidget* outputsPage = new QWidget(m_stackedWidget);
    QVBoxLayout* outLayout = new QVBoxLayout(outputsPage);
    outLayout->setSpacing(8);
    outLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* outNote = new QLabel("Assign aliases for outputs:", outputsPage);
    outNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    outNote->setWordWrap(true);
    outLayout->addWidget(outNote);

    m_outputsTable = new QTableWidget(outputsPage);
    m_outputsTable->setColumnCount(2);
    m_outputsTable->setHorizontalHeaderLabels(QStringList() << "Output" << "Alias");
    m_outputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_outputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_outputsTable->verticalHeader()->setVisible(false);
    m_outputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                  "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    outLayout->addWidget(m_outputsTable, 1);
    m_stackedWidget->addWidget(outputsPage); // Index 3

    // =========================================================================
    // Page 4: Analog I/O (Sub-tabbed: Analog Inputs & Analog Outputs)
    // =========================================================================
    QWidget* analogPage = new QWidget(m_stackedWidget);
    QVBoxLayout* analogNavLayout = new QVBoxLayout(analogPage);
    analogNavLayout->setContentsMargins(0, 0, 0, 0);
    analogNavLayout->setSpacing(6);

    QTabWidget* analogSubTabs = new QTabWidget(analogPage);
    analogSubTabs->setStyleSheet(
        "QTabWidget::pane { border: 1px solid #3e3e42; background-color: #1e1e1e; }"
        "QTabBar::tab { background: #252526; color: #cccccc; border: 1px solid #3e3e42; border-bottom: none; padding: 6px 16px; font-weight: 500; min-height: 20px; }"
        "QTabBar::tab:selected { background: #1e1e1e; color: #ffffff; border-top: 2px solid #007acc; font-weight: bold; }"
        "QTabBar::tab:hover:!selected { background: #2d2d30; color: #ffffff; }"
    );
    m_tabWidget = analogSubTabs;

    // Sub-tab 4A: Analog Inputs
    QWidget* analogsTab = new QWidget(analogSubTabs);
    QVBoxLayout* ainLayout = new QVBoxLayout(analogsTab);
    ainLayout->setSpacing(8);
    ainLayout->setContentsMargins(8, 8, 8, 8);

    QLabel* ainNote = new QLabel("Assign aliases for physical analog inputs (%AIN):", analogsTab);
    ainNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    ainLayout->addWidget(ainNote);

    m_analogsTable = new QTableWidget(analogsTab);
    m_analogsTable->setColumnCount(2);
    m_analogsTable->setHorizontalHeaderLabels(QStringList() << "Analog Input" << "Alias");
    m_analogsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_analogsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_analogsTable->verticalHeader()->setVisible(false);
    m_analogsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                  "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    ainLayout->addWidget(m_analogsTable, 1);
    analogSubTabs->addTab(analogsTab, "Analog Inputs");

    // Sub-tab 4B: Analog Outputs
    QWidget* aoutTab = new QWidget(analogSubTabs);
    QVBoxLayout* aoutLayout = new QVBoxLayout(aoutTab);
    aoutLayout->setSpacing(8);
    aoutLayout->setContentsMargins(8, 8, 8, 8);

    QLabel* aoutNote = new QLabel("Assign aliases for physical analog outputs (%AOUT / DAC channels):", aoutTab);
    aoutNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    aoutLayout->addWidget(aoutNote);

    m_analogOutputsTable = new QTableWidget(aoutTab);
    m_analogOutputsTable->setColumnCount(2);
    m_analogOutputsTable->setHorizontalHeaderLabels(QStringList() << "Analog Output" << "Alias");
    m_analogOutputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_analogOutputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_analogOutputsTable->verticalHeader()->setVisible(false);
    m_analogOutputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                        "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    aoutLayout->addWidget(m_analogOutputsTable, 1);
    analogSubTabs->addTab(aoutTab, "Analog Outputs");

    analogNavLayout->addWidget(analogSubTabs, 1);
    m_stackedWidget->addWidget(analogPage); // Index 4

    // =========================================================================
    // Page 5: Internal Registers
    // =========================================================================
    QWidget* regsPage = new QWidget(m_stackedWidget);
    QVBoxLayout* regsLayout = new QVBoxLayout(regsPage);
    regsLayout->setSpacing(8);
    regsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* regsNote = new QLabel("View all internal registers placed across project sheets and assign custom names:", regsPage);
    regsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    regsLayout->addWidget(regsNote);

    m_registersTable = new QTableWidget(regsPage);
    m_registersTable->setColumnCount(5);
    m_registersTable->setHorizontalHeaderLabels(QStringList() << "Type" << "Register ID" << "Assigned Name" << "Mode / Initial Value" << "Sheet");
    m_registersTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_registersTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_registersTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_registersTable->verticalHeader()->setVisible(false);
    m_registersTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                   "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    regsLayout->addWidget(m_registersTable, 1);
    m_stackedWidget->addWidget(regsPage); // Index 5

    // =========================================================================
    // Page 6: Project Variables
    // =========================================================================
    QWidget* varsPage = new QWidget(m_stackedWidget);
    QVBoxLayout* varsLayout = new QVBoxLayout(varsPage);
    varsLayout->setSpacing(8);
    varsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* varsNote = new QLabel("Global project variables used for logic evaluation and canvas placement:", varsPage);
    varsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    varsLayout->addWidget(varsNote);

    m_variablesTable = new QTableWidget(varsPage);
    m_variablesTable->setColumnCount(4);
    m_variablesTable->setHorizontalHeaderLabels(QStringList() << "Variable Name" << "Data Type" << "Default Value" << "Description");
    m_variablesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_variablesTable->verticalHeader()->setVisible(false);
    m_variablesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_variablesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_variablesTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                    "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    varsLayout->addWidget(m_variablesTable, 1);

    QHBoxLayout* varBtnRow = new QHBoxLayout();
    QPushButton* addVarBtn = new QPushButton("+ Add Variable", varsPage);
    QPushButton* removeVarBtn = new QPushButton("- Remove Variable", varsPage);
    connect(addVarBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onAddVariableClicked);
    connect(removeVarBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onRemoveVariableClicked);
    varBtnRow->addWidget(addVarBtn);
    varBtnRow->addWidget(removeVarBtn);
    varBtnRow->addStretch();
    varsLayout->addLayout(varBtnRow);
    m_stackedWidget->addWidget(varsPage); // Index 6

    // =========================================================================
    // Page 7: Cross-Sheet Tags
    // =========================================================================
    QWidget* tagsPage = new QWidget(m_stackedWidget);
    QVBoxLayout* tagsLayout = new QVBoxLayout(tagsPage);
    tagsLayout->setSpacing(8);
    tagsLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* tagsNote = new QLabel("Cross-sheet communication tags used across project sheets:", tagsPage);
    tagsNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    tagsLayout->addWidget(tagsNote);

    m_tagsTable = new QTableWidget(tagsPage);
    m_tagsTable->setColumnCount(5);
    m_tagsTable->setHorizontalHeaderLabels(QStringList() << "Tag Name" << "Data Type" << "Role" << "Sheets Used" << "Status");
    m_tagsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tagsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_tagsTable->verticalHeader()->setVisible(false);
    m_tagsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    tagsLayout->addWidget(m_tagsTable, 1);
    m_stackedWidget->addWidget(tagsPage); // Index 7

    // =========================================================================
    // Page 8: Custom Board Nodes
    // =========================================================================
    QWidget* customNodesPage = new QWidget(m_stackedWidget);
    QVBoxLayout* customLayout = new QVBoxLayout(customNodesPage);
    customLayout->setSpacing(8);
    customLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* customNote = new QLabel("Hardware-specific custom nodes provided by this board profile:", customNodesPage);
    customNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    customLayout->addWidget(customNote);

    m_customNodesTable = new QTableWidget(customNodesPage);
    m_customNodesTable->setColumnCount(6);
    m_customNodesTable->setHorizontalHeaderLabels(QStringList() << "Type ID" << "Display Name" << "Category" << "Inputs" << "Outputs" << "Fn ID");
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_customNodesTable->verticalHeader()->setVisible(false);
    m_customNodesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_customNodesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_customNodesTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                      "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    customLayout->addWidget(m_customNodesTable, 1);

    QHBoxLayout* customBtnRow = new QHBoxLayout();
    QPushButton* addNodeBtn = new QPushButton("+ Add Custom Node...", customNodesPage);
    QPushButton* editNodeBtn = new QPushButton("Edit Node...", customNodesPage);
    QPushButton* removeNodeBtn = new QPushButton("- Remove Node", customNodesPage);
    QPushButton* importNodeBtn = new QPushButton("Import JSON...", customNodesPage);
    QPushButton* exportNodeBtn = new QPushButton("Export JSON...", customNodesPage);
    connect(addNodeBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onAddCustomNodeClicked);
    connect(editNodeBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onEditCustomNodeClicked);
    connect(removeNodeBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onRemoveCustomNodeClicked);
    connect(importNodeBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onImportCustomNodesClicked);
    connect(exportNodeBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onExportCustomNodesClicked);
    customBtnRow->addWidget(addNodeBtn);
    customBtnRow->addWidget(editNodeBtn);
    customBtnRow->addWidget(removeNodeBtn);
    customBtnRow->addWidget(importNodeBtn);
    customBtnRow->addWidget(exportNodeBtn);
    customBtnRow->addStretch();
    customLayout->addLayout(customBtnRow);
    m_stackedWidget->addWidget(customNodesPage); // Index 8

    // =========================================================================
    // Page 9: Event Recorder & SER (Oscillography / Waveforms, SER, NVRAM)
    // =========================================================================
    setupEventRecorderTab(); // Adds m_eventRecTab as Index 9 to m_stackedWidget

    // Populate category tree hierarchy
    QTreeWidgetItem* projCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Project");
    projCat->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* metaItem = new QTreeWidgetItem(projCat, QStringList() << "Project Metadata");
    metaItem->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* targetItem = new QTreeWidgetItem(projCat, QStringList() << "Target Hardware");
    targetItem->setData(0, Qt::UserRole, 1);

    QTreeWidgetItem* ioCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Board I/O");
    ioCat->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* dinItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Inputs");
    dinItem->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* doutItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Outputs");
    doutItem->setData(0, Qt::UserRole, 3);

    QTreeWidgetItem* aioItem = new QTreeWidgetItem(ioCat, QStringList() << "Analog I/O");
    aioItem->setData(0, Qt::UserRole, 4);

    QTreeWidgetItem* memCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Memory & Registers");
    memCat->setData(0, Qt::UserRole, 5);

    QTreeWidgetItem* regItem = new QTreeWidgetItem(memCat, QStringList() << "Dynamic Registers");
    regItem->setData(0, Qt::UserRole, 5);

    QTreeWidgetItem* varItem = new QTreeWidgetItem(memCat, QStringList() << "Global Variables");
    varItem->setData(0, Qt::UserRole, 6);

    QTreeWidgetItem* tagItem = new QTreeWidgetItem(memCat, QStringList() << "Aliases & Tags");
    tagItem->setData(0, Qt::UserRole, 7);

    QTreeWidgetItem* customCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Custom Nodes");
    customCat->setData(0, Qt::UserRole, 8);

    QTreeWidgetItem* recCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Event Recorder & SER");
    recCat->setData(0, Qt::UserRole, 9);

    // Tree navigation & filter connections
    connect(m_categoryTree, &QTreeWidget::currentItemChanged, this, &ProjectSettingsDialog::onCategoryTreeItemChanged);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &ProjectSettingsDialog::onFilterTextChanged);

    m_categoryTree->expandAll();
    m_categoryTree->setCurrentItem(metaItem);

    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setCollapsible(0, false);
    m_splitter->setCollapsible(1, false);
    m_splitter->setSizes(QList<int>() << 230 << 710);
    rootLayout->addWidget(m_splitter, 1);

    // Bottom action bar
    QHBoxLayout* bottomLayout = new QHBoxLayout();
    bottomLayout->setContentsMargins(0, 4, 0, 0);
    bottomLayout->setSpacing(8);

    QLabel* tipLabel = new QLabel("Configure project metadata, MCU hardware limits, pin aliases, and storage budgets.", this);
    tipLabel->setStyleSheet("color: #888888; font-size: 11px; font-style: italic;");
    bottomLayout->addWidget(tipLabel);
    bottomLayout->addStretch();

    QPushButton* restoreDefaultsBtn = new QPushButton("Restore Defaults", this);
    QPushButton* applyBtn = new QPushButton("Apply", this);
    QPushButton* okBtn = new QPushButton("Apply and Close", this);
    okBtn->setDefault(true);
    QPushButton* cancelBtn = new QPushButton("Cancel", this);

    QString btnStyle = 
        "QPushButton { background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; border-radius: 2px; padding: 5px 14px; font-size: 11px; min-width: 80px; }"
        "QPushButton:hover { background-color: #3e3e42; border-color: #007acc; }"
        "QPushButton:pressed { background-color: #007acc; }";
    QString okBtnStyle = 
        "QPushButton { background-color: #0e639c; color: #ffffff; border: 1px solid #007acc; border-radius: 2px; padding: 5px 14px; font-size: 11px; min-width: 90px; font-weight: bold; }"
        "QPushButton:hover { background-color: #1177bb; }"
        "QPushButton:pressed { background-color: #005a9e; }";

    restoreDefaultsBtn->setStyleSheet(btnStyle);
    applyBtn->setStyleSheet(btnStyle);
    okBtn->setStyleSheet(okBtnStyle);
    cancelBtn->setStyleSheet(btnStyle);

    connect(restoreDefaultsBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onRestoreDefaultsClicked);
    connect(applyBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onApplyClicked);
    connect(okBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    bottomLayout->addWidget(restoreDefaultsBtn);
    bottomLayout->addWidget(applyBtn);
    bottomLayout->addWidget(okBtn);
    bottomLayout->addWidget(cancelBtn);
    rootLayout->addLayout(bottomLayout);

    // Signals
    connect(m_boardCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ProjectSettingsDialog::onBoardComboChanged);
    connect(m_loadBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onLoadProfileClicked);
    connect(m_saveBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onSaveProfileClicked);
    connect(m_queryLiveBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onQueryLiveClicked);
}

void ProjectSettingsDialog::populateInputsTable()
{
    m_inputsTable->setRowCount(0);
    int numInputs = m_profile.limits().digitalInputs;
    m_inputsTable->setRowCount(numInputs);

    for (int i = 0; i < numInputs; ++i) {
        QString addr = QString("%I%1").arg(i);
        PinInfo pin = m_profile.getPinInfo(addr);

        // Col 0: Input (Standard Board Name / Hardware Pin)
        QString boardName = QString("Input %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_IN") && !pin.pin.startsWith("SIM_IN")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_inputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_inputsTable->setItem(i, 1, aliasItem);

        // Col 2: Debounce (ms) (editable spin box)
        QSpinBox* debounceSpin = new QSpinBox();
        debounceSpin->setRange(0, 1000);
        debounceSpin->setSuffix(" ms");
        debounceSpin->setValue(pin.debounceMs > 0 ? pin.debounceMs : 20);
        m_inputsTable->setCellWidget(i, 2, debounceSpin);
    }
}

void ProjectSettingsDialog::populateOutputsTable()
{
    m_outputsTable->setRowCount(0);
    int numOutputs = m_profile.limits().digitalOutputs;
    m_outputsTable->setRowCount(numOutputs);

    for (int i = 0; i < numOutputs; ++i) {
        QString addr = QString("%Q%1").arg(i);
        PinInfo pin = m_profile.getPinInfo(addr);

        // Col 0: Output (Standard Board Name / Hardware Pin)
        QString boardName = QString("Output %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_OUT") && !pin.pin.startsWith("SIM_OUT")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_outputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_outputsTable->setItem(i, 1, aliasItem);
    }
}

void ProjectSettingsDialog::populateAnalogsTable()
{
    m_analogsTable->setRowCount(0);
    int numAin = m_profile.limits().analogInputs;
    m_analogsTable->setRowCount(numAin);

    for (int i = 0; i < numAin; ++i) {
        QString addr = QString("AIN%1").arg(i);
        PinInfo pin = m_profile.getPinInfo(addr);

        // Col 0: Analog Input (Standard Board Name / Hardware Pin)
        QString boardName = QString("Analog %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_AIN") && !pin.pin.startsWith("SIM_AIN")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_analogsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_analogsTable->setItem(i, 1, aliasItem);
    }
}

void ProjectSettingsDialog::populateAnalogOutputsTable()
{
    if (!m_analogOutputsTable) return;
    m_analogOutputsTable->setRowCount(0);
    int numAout = m_profile.limits().analogOutputs;
    if (numAout <= 0) numAout = 16;
    m_analogOutputsTable->setRowCount(numAout);

    for (int i = 0; i < numAout; ++i) {
        QString addr = QString("AOUT%1").arg(i);
        PinInfo pin = m_profile.getPinInfo(addr);

        // Col 0: Analog Output (Standard Board Name / Hardware Pin)
        QString boardName = QString("Analog Out %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_AOUT") && !pin.pin.startsWith("SIM_AOUT")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_analogOutputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_analogOutputsTable->setItem(i, 1, aliasItem);
    }
}

void ProjectSettingsDialog::savePinSettings()
{
    // Ensure active in-place table cell editors commit their text
    if (QWidget* fw = QApplication::focusWidget()) {
        fw->clearFocus();
    }
    if (m_inputsTable) {
        m_inputsTable->setCurrentCell(-1, -1);
    }
    if (m_outputsTable) {
        m_outputsTable->setCurrentCell(-1, -1);
    }
    if (m_analogsTable) {
        m_analogsTable->setCurrentCell(-1, -1);
    }
    if (m_analogOutputsTable) {
        m_analogOutputsTable->setCurrentCell(-1, -1);
    }

    // Save Inputs
    if (m_inputsTable) {
        for (int i = 0; i < m_inputsTable->rowCount(); ++i) {
            QString addr = QString("%I%1").arg(i);
            QTableWidgetItem* aliasItem = m_inputsTable->item(i, 1);
            QString alias = aliasItem ? aliasItem->text().trimmed() : "";
            m_profile.setPinAlias(addr, alias);

            QSpinBox* spin = qobject_cast<QSpinBox*>(m_inputsTable->cellWidget(i, 2));
            int debounce = spin ? spin->value() : 20;
            m_profile.setPinDebounce(addr, debounce);
        }
    }

    // Save Outputs
    if (m_outputsTable) {
        for (int i = 0; i < m_outputsTable->rowCount(); ++i) {
            QString addr = QString("%Q%1").arg(i);
            QTableWidgetItem* aliasItem = m_outputsTable->item(i, 1);
            QString alias = aliasItem ? aliasItem->text().trimmed() : "";
            m_profile.setPinAlias(addr, alias);
        }
    }

    // Save Analogs
    if (m_analogsTable) {
        for (int i = 0; i < m_analogsTable->rowCount(); ++i) {
            QString addr = QString("AIN%1").arg(i);
            QTableWidgetItem* aliasItem = m_analogsTable->item(i, 1);
            QString alias = aliasItem ? aliasItem->text().trimmed() : "";
            m_profile.setPinAlias(addr, alias);
        }
    }

    // Save Analog Outputs
    if (m_analogOutputsTable) {
        for (int i = 0; i < m_analogOutputsTable->rowCount(); ++i) {
            QString addr = QString("AOUT%1").arg(i);
            QTableWidgetItem* aliasItem = m_analogOutputsTable->item(i, 1);
            QString alias = aliasItem ? aliasItem->text().trimmed() : "";
            m_profile.setPinAlias(addr, alias);
        }
    }
}

void ProjectSettingsDialog::populateRegistersTable()
{
    if (!m_registersTable) return;
    m_registersTable->setRowCount(0);

    struct RegRow {
        QString type;
        QString regId;
        QString name;
        QString detail;
        QString sheet;
        NodeBase* node;
    };
    QList<RegRow> rows;

    if (m_projectModel) {
        for (NodeGraph* graph : m_projectModel->graphs()) {
            if (!graph) continue;
            QString sheetName = graph->name();
            for (NodeBase* node : graph->nodes()) {
                if (!node) continue;
                if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
                    QString id = breg->address();
                    if (id.startsWith("%M", Qt::CaseInsensitive)) {
                        id = QString("Bool Reg %1").arg(id.mid(2));
                    }
                    rows.append({ "Boolean", id, breg->alias(), breg->registerMode(), sheetName, node });
                } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
                    QString id = QString("Int Reg %1").arg(ireg->address());
                    rows.append({ "Integer", id, ireg->alias(), QString("Val: %1").arg(ireg->initialValue()), sheetName, node });
                } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
                    QString id = freg->address();
                    if (id.startsWith("%R", Qt::CaseInsensitive)) {
                        id = QString("Float Reg %1").arg(id.mid(2));
                    } else {
                        id = QString("Float Reg %1").arg(id);
                    }
                    rows.append({ "Float", id, freg->alias(), QString("Val: %1").arg(freg->initialValue()), sheetName, node });
                }
            }
        }
    }

    m_registersTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];

        QTableWidgetItem* typeItem = new QTableWidgetItem(r.type);
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setTextAlignment(Qt::AlignCenter);
        m_registersTable->setItem(i, 0, typeItem);

        QTableWidgetItem* idItem = new QTableWidgetItem(r.regId);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        idItem->setTextAlignment(Qt::AlignCenter);
        m_registersTable->setItem(i, 1, idItem);

        QTableWidgetItem* nameItem = new QTableWidgetItem(r.name);
        nameItem->setData(Qt::UserRole, QVariant::fromValue(static_cast<void*>(r.node)));
        m_registersTable->setItem(i, 2, nameItem);

        QTableWidgetItem* detailItem = new QTableWidgetItem(r.detail);
        detailItem->setFlags(detailItem->flags() & ~Qt::ItemIsEditable);
        m_registersTable->setItem(i, 3, detailItem);

        QTableWidgetItem* sheetItem = new QTableWidgetItem(r.sheet);
        sheetItem->setFlags(sheetItem->flags() & ~Qt::ItemIsEditable);
        m_registersTable->setItem(i, 4, sheetItem);
    }
}

void ProjectSettingsDialog::populateTagsTable()
{
    if (!m_tagsTable) return;
    m_tagsTable->setRowCount(0);

    struct TagStats {
        DataType dataType = DataType::Boolean;
        int senders = 0;
        int receivers = 0;
        QSet<QString> sheets;
    };
    QMap<QString, TagStats> tagMap;

    if (m_projectModel) {
        for (NodeGraph* graph : m_projectModel->graphs()) {
            if (!graph) continue;
            QString sheetName = graph->name();
            for (NodeBase* node : graph->nodes()) {
                if (auto* tag = qobject_cast<TagNode*>(node)) {
                    QString name = tag->tagName().trimmed();
                    if (name.isEmpty()) name = tag->title();
                    TagStats& s = tagMap[name];
                    s.dataType = tag->tagDataType();
                    s.sheets.insert(sheetName);
                    if (tag->isSender()) s.senders++;
                    else s.receivers++;
                }
            }
        }
    }

    m_tagsTable->setRowCount(tagMap.size());
    int row = 0;
    for (auto it = tagMap.begin(); it != tagMap.end(); ++it, ++row) {
        const QString& name = it.key();
        const TagStats& s = it.value();

        QTableWidgetItem* nameItem = new QTableWidgetItem(name);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 0, nameItem);

        QString dtStr = "Boolean";
        if (s.dataType == DataType::Integer) dtStr = "Integer";
        else if (s.dataType == DataType::Float) dtStr = "Float";
        QTableWidgetItem* dtItem = new QTableWidgetItem(dtStr);
        dtItem->setFlags(dtItem->flags() & ~Qt::ItemIsEditable);
        dtItem->setTextAlignment(Qt::AlignCenter);
        m_tagsTable->setItem(row, 1, dtItem);

        QString roleStr = QString("%1 Sender%2, %3 Receiver%4")
                              .arg(s.senders).arg(s.senders == 1 ? "" : "s")
                              .arg(s.receivers).arg(s.receivers == 1 ? "" : "s");
        QTableWidgetItem* roleItem = new QTableWidgetItem(roleStr);
        roleItem->setFlags(roleItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 2, roleItem);

        QString sheetsStr = QStringList(s.sheets.values()).join(", ");
        QTableWidgetItem* sheetsItem = new QTableWidgetItem(sheetsStr);
        sheetsItem->setFlags(sheetsItem->flags() & ~Qt::ItemIsEditable);
        m_tagsTable->setItem(row, 3, sheetsItem);

        QString statusStr = (s.senders > 0 && s.receivers > 0) ? "Linked" : (s.senders == 0 ? "No Sender" : "No Receiver");
        QTableWidgetItem* statusItem = new QTableWidgetItem(statusStr);
        statusItem->setFlags(statusItem->flags() & ~Qt::ItemIsEditable);
        statusItem->setTextAlignment(Qt::AlignCenter);
        if (statusStr == "Linked") {
            statusItem->setForeground(QBrush(QColor("#81c784")));
        } else {
            statusItem->setForeground(QBrush(QColor("#ffb74d")));
        }
        m_tagsTable->setItem(row, 4, statusItem);
    }
}

void ProjectSettingsDialog::saveRegisterSettings()
{
    if (!m_registersTable) return;
    for (int i = 0; i < m_registersTable->rowCount(); ++i) {
        QTableWidgetItem* nameItem = m_registersTable->item(i, 2);
        if (!nameItem) continue;
        NodeBase* node = static_cast<NodeBase*>(nameItem->data(Qt::UserRole).value<void*>());
        if (!node) continue;
        QString newName = nameItem->text().trimmed();
        if (auto* breg = qobject_cast<BoolRegisterNode*>(node)) {
            breg->setAlias(newName);
            breg->update();
        } else if (auto* ireg = qobject_cast<IntRegisterNode*>(node)) {
            ireg->setAlias(newName);
            ireg->update();
        } else if (auto* freg = qobject_cast<FloatRegisterNode*>(node)) {
            freg->setAlias(newName);
            freg->update();
        }
    }
}

void ProjectSettingsDialog::saveVariableSettings()
{
    if (!m_variablesTable) return;
    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    for (int i = 0; i < m_variablesTable->rowCount(); ++i) {
        QTableWidgetItem* nameItem = m_variablesTable->item(i, 0);
        if (!nameItem) continue;
        QString varId = nameItem->data(Qt::UserRole).toString();
        VariableDefinition* v = vm->getVariable(varId);
        if (!v) continue;

        QString newName = nameItem->text().trimmed();
        if (!newName.isEmpty() && newName != v->name()) {
            if (vm->isVariableNameAvailable(newName, VariableScope::Project, "", varId)) {
                v->setName(newName);
            }
        }

        QComboBox* typeCombo = qobject_cast<QComboBox*>(m_variablesTable->cellWidget(i, 1));
        if (typeCombo) {
            v->setDataType(static_cast<DataType>(typeCombo->currentData().toInt()));
        }

        QTableWidgetItem* defItem = m_variablesTable->item(i, 2);
        if (defItem) {
            v->setDefaultValue(defItem->text().trimmed());
        }

        QTableWidgetItem* descItem = m_variablesTable->item(i, 3);
        if (descItem) {
            v->setDescription(descItem->text().trimmed());
        }
    }

    vm->saveVariables();
}

void ProjectSettingsDialog::populateVariablesTable()
{
    if (!m_variablesTable) return;
    m_variablesTable->setRowCount(0);

    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    QList<VariableDefinition*> vars = vm->getVariablesForScope(VariableScope::Project);
    m_variablesTable->setRowCount(vars.size());

    for (int i = 0; i < vars.size(); ++i) {
        VariableDefinition* v = vars[i];
        if (!v) continue;

        // Col 0: Variable Name (editable)
        QTableWidgetItem* nameItem = new QTableWidgetItem(v->name());
        nameItem->setData(Qt::UserRole, v->variableId());
        nameItem->setFont(QFont("Consolas", 10));
        m_variablesTable->setItem(i, 0, nameItem);

        // Col 1: Data Type (ComboBox)
        QComboBox* typeCombo = new QComboBox(m_variablesTable);
        typeCombo->addItem("Bool", static_cast<int>(DataType::Boolean));
        typeCombo->addItem("Int", static_cast<int>(DataType::Integer));
        typeCombo->addItem("Float", static_cast<int>(DataType::Float));
        typeCombo->addItem("String", static_cast<int>(DataType::String));
        typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
        int typeIdx = typeCombo->findData(static_cast<int>(v->dataType()));
        if (typeIdx >= 0) typeCombo->setCurrentIndex(typeIdx);
        typeCombo->setStyleSheet("QComboBox { background-color: #1e1e1e; color: #ffffff; border: 1px solid #3e3e42; padding: 1px 3px; font-size: 11px; }");
        m_variablesTable->setCellWidget(i, 1, typeCombo);

        // Col 2: Default Value (editable)
        QTableWidgetItem* defItem = new QTableWidgetItem(v->defaultValue().toString());
        defItem->setFont(QFont("Consolas", 10));
        m_variablesTable->setItem(i, 2, defItem);

        // Col 3: Description (editable)
        QTableWidgetItem* descItem = new QTableWidgetItem(v->description());
        m_variablesTable->setItem(i, 3, descItem);
    }
}

void ProjectSettingsDialog::onAddVariableClicked()
{
    VariableManager* vm = VariableManager::instance();
    if (!vm) return;

    int counter = 1;
    QString baseName = "new_var_%1";
    QString varName = baseName.arg(counter);
    while (!vm->isVariableNameAvailable(varName, VariableScope::Project)) {
        counter++;
        varName = baseName.arg(counter);
    }

    QString varId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    VariableDefinition* newVar = new VariableDefinition(varId, varName, vm);
    newVar->setScope(VariableScope::Project);
    newVar->setDataType(DataType::Boolean);
    newVar->setDefaultValue(false);
    newVar->setDescription("Global project variable");

    vm->registerVariable(newVar);
    populateVariablesTable();

    for (int i = 0; i < m_variablesTable->rowCount(); ++i) {
        QTableWidgetItem* item = m_variablesTable->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == varId) {
            m_variablesTable->selectRow(i);
            m_variablesTable->editItem(item);
            break;
        }
    }
}

void ProjectSettingsDialog::onRemoveVariableClicked()
{
    if (!m_variablesTable) return;
    int currentRow = m_variablesTable->currentRow();
    if (currentRow < 0 || currentRow >= m_variablesTable->rowCount()) return;

    QTableWidgetItem* item = m_variablesTable->item(currentRow, 0);
    if (!item) return;

    QString varId = item->data(Qt::UserRole).toString();
    QString varName = item->text();

    if (isVisible()) {
        int ret = QMessageBox::question(
            this, "Remove Variable",
            QString("Are you sure you want to remove variable '%1'?").arg(varName),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ret != QMessageBox::Yes) {
            return;
        }
    }

    VariableManager::instance()->unregisterVariable(varId);
    VariableManager::instance()->saveVariables();
    populateVariablesTable();
}

void ProjectSettingsDialog::accept()
{
    savePinSettings();
    saveRegisterSettings();
    saveVariableSettings();
    saveEventRecorderSettings();
    if (m_projectModel) {
        if (!projectName().isEmpty()) m_projectModel->setProjectName(projectName());
        if (!projectVersion().isEmpty()) m_projectModel->setProjectVersion(projectVersion());
        ProjectInfo info = m_projectModel->projectInfo();
        info.description = projectDescription();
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
        m_projectModel->setProjectInfo(info);
    }
    QDialog::accept();
}

void ProjectSettingsDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (m_splitter) {
        QList<int> sizes = m_splitter->sizes();
        if (sizes.size() >= 2 && sizes[0] < 200) {
            int total = sizes[0] + sizes[1];
            if (total <= 0) total = width();
            int leftW = 230;
            int rightW = qMax(400, total - leftW);
            m_splitter->setSizes(QList<int>() << leftW << rightW);
        }
    }
}

void ProjectSettingsDialog::updateSpecsPreview()
{
    BoardLimits lim = m_profile.limits();
    BoardFeatures feat = m_profile.features();

    m_archLabel->setText(m_profile.name());
    if (m_timingCostLabel) {
        if (lim.nsPerAbstractCycle > 0) {
            m_timingCostLabel->setText(QString("%1 ns / step (e.g. 1000 steps: %2 µs)")
                                       .arg(lim.nsPerAbstractCycle)
                                       .arg(lim.nsPerAbstractCycle * 1000 / 1000.0, 0, 'f', 1));
        } else {
            m_timingCostLabel->setText("Unspecified (No timing budget check)");
        }
    }
    m_slotLabel->setText(QString("%1 Program | %2 Slot NVRAM (%3 Instructions max)")
                         .arg(LogicElements::formatBytes(lim.slotSizeBytes))
                         .arg(LogicElements::formatBytes(lim.slotNvramBytes > 0 ? lim.slotNvramBytes : 4096))
                         .arg(lim.slotSizeBytes / 8));
    m_dinLabel->setText(QString("%1 Digital Inputs, %2 Digital Outputs")
                        .arg(lim.digitalInputs)
                        .arg(lim.digitalOutputs));
    m_ainLabel->setText(QString("%1 Analog Channels (12-bit ADC / Scaled Float)")
                        .arg(lim.analogInputs));
    m_registersLabel->setText(QString("Dynamic Registers (bounded by RAM Workspace %1) • Wire Limits: 8192 %M, 16384 %R, 4096 %I, 4096 %C")
                              .arg(LogicElements::formatBytes(lim.workspaceBytes)));
    m_timersLabel->setText(QString("Allocated dynamically in RAM Workspace (%1) • TON, TOF, TP, CTU, CTD, CTUD")
                           .arg(LogicElements::formatBytes(lim.workspaceBytes)));

    QStringList features;
    if (feat.protection) features.append("Protection Relays (87/21/51)");
    if (feat.serialBus) features.append(QString("High-Speed Serial (I2C x%1, SPI x%2)").arg(feat.i2cDevices).arg(feat.spiDevices));
    if (feat.dsp) features.append(QString("DSP Filters (%1)").arg(lim.dspFilters));
    if (feat.complex) features.append("Complex Math");
    if (feat.analog) features.append("Analog Subsystem");
    if (feat.fpu || lim.floats > 0) features.append("Hardware FPU");
    m_featuresLabel->setText(features.join(" • "));
}

void ProjectSettingsDialog::onBoardComboChanged(int index)
{
    if (index < 0 || !m_boardCombo) return;
    QString id = m_boardCombo->itemData(index).toString();

    if (id.startsWith("user:")) {
        QString key = id.mid(5);
        auto configs = BoardProfile::loadUserConfigs();
        if (configs.contains(key)) {
            m_profile = configs[key];
        }
    } else if (id.startsWith("builtin:")) {
        QString key = id.mid(8);
        auto builtins = BoardProfile::builtinProfiles();
        if (builtins.contains(key)) {
            m_profile = builtins[key];
        }
    } else if (id == "stm32") {
        m_profile = BoardProfile::createDefaultSTM32();
    } else if (id == "rp2040") {
        m_profile = BoardProfile::createDefaultRP2040();
    } else if (id == "avr") {
        m_profile = BoardProfile::createDefaultAVR();
    } else if (id == "sim") {
        m_profile = BoardProfile::createDefaultSimulator();
    }

    if (m_projectModel) {
        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            if (!it.value().isEmpty()) {
                m_profile.setPinAlias(it.key(), it.value());
            }
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            m_profile.setPinDebounce(it.key(), it.value());
        }
    }

    updateSpecsPreview();
    populateInputsTable();
    populateOutputsTable();
    populateAnalogsTable();
    populateAnalogOutputsTable();
    populateRegistersTable();
    populateTagsTable();
    populateCustomNodesTable();
}

void ProjectSettingsDialog::onLoadProfileClicked()
{
    QString initialDir = BoardProfile::userConfigsDirectory();
    QString file = QFileDialog::getOpenFileName(this, "Open Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        BoardProfile p;
        if (p.loadFromFile(file)) {
            m_profile = p;
            if (m_projectModel) {
                for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
                    if (!it.value().isEmpty()) {
                        m_profile.setPinAlias(it.key(), it.value());
                    }
                }
            }
            m_boardCombo->setCurrentIndex(4); // Custom
            updateSpecsPreview();
            populateInputsTable();
            populateOutputsTable();
            populateAnalogsTable();
            populateAnalogOutputsTable();
            populateRegistersTable();
            populateTagsTable();
            populateCustomNodesTable();
        } else {
            QMessageBox::warning(this, "Load Error", "Failed to parse board profile .leconfig file.");
        }
    }
}

void ProjectSettingsDialog::populateCustomNodesTable()
{
    if (!m_customNodesTable) return;
    m_customNodesTable->setRowCount(0);

    const auto& nodes = m_profile.customNodes();
    m_customNodesTable->setRowCount(nodes.size());

    for (int i = 0; i < nodes.size(); ++i) {
        const auto& def = nodes[i];
        QTableWidgetItem* idItem = new QTableWidgetItem(def.typeId);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 0, idItem);

        QTableWidgetItem* nameItem = new QTableWidgetItem(def.displayName);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 1, nameItem);

        QTableWidgetItem* catItem = new QTableWidgetItem(def.category);
        catItem->setFlags(catItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 2, catItem);

        QStringList inList;
        for (const auto& pin : def.inputs) inList.append(pin.name);
        QTableWidgetItem* inItem = new QTableWidgetItem(inList.join(", "));
        inItem->setFlags(inItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 3, inItem);

        QStringList outList;
        for (const auto& pin : def.outputs) outList.append(pin.name);
        QTableWidgetItem* outItem = new QTableWidgetItem(outList.join(", "));
        outItem->setFlags(outItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 4, outItem);

        QTableWidgetItem* fnItem = new QTableWidgetItem(QString::number(def.functionId));
        fnItem->setFlags(fnItem->flags() & ~Qt::ItemIsEditable);
        fnItem->setTextAlignment(Qt::AlignCenter);
        m_customNodesTable->setItem(i, 5, fnItem);
    }
}

void ProjectSettingsDialog::onAddCustomNodeClicked()
{
    CustomNodeEditorDialog dlg(CustomNodeDefinition(), this);
    if (dlg.exec() == QDialog::Accepted) {
        m_profile.addCustomNode(dlg.definition());
        populateCustomNodesTable();
    }
}

void ProjectSettingsDialog::onEditCustomNodeClicked()
{
    int row = m_customNodesTable->currentRow();
    if (row < 0 || row >= m_profile.customNodes().size()) {
        QMessageBox::information(this, "Edit Custom Node", "Please select a custom node to edit.");
        return;
    }
    CustomNodeDefinition def = m_profile.customNodes()[row];
    CustomNodeEditorDialog dlg(def, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_profile.addCustomNode(dlg.definition());
        populateCustomNodesTable();
    }
}

void ProjectSettingsDialog::onRemoveCustomNodeClicked()
{
    int row = m_customNodesTable->currentRow();
    if (row < 0 || row >= m_profile.customNodes().size()) {
        return;
    }
    QString typeId = m_profile.customNodes()[row].typeId;
    m_profile.removeCustomNode(typeId);
    populateCustomNodesTable();
}

void ProjectSettingsDialog::onImportCustomNodesClicked()
{
    QString file = QFileDialog::getOpenFileName(this, "Import Custom Nodes JSON", "", "Node JSON (*.json)");
    if (!file.isEmpty()) {
        bool ok = false;
        QList<CustomNodeDefinition> list = CustomNodeDefinition::loadPackageFromFile(file, &ok);
        if (ok && !list.isEmpty()) {
            for (const auto& def : list) {
                m_profile.addCustomNode(def);
            }
            populateCustomNodesTable();
            QMessageBox::information(this, "Import Successful", QString("Imported %1 custom node definition(s).").arg(list.size()));
        } else {
            QMessageBox::warning(this, "Import Failed", "Failed to parse valid custom node definitions from JSON file.");
        }
    }
}

void ProjectSettingsDialog::onExportCustomNodesClicked()
{
    if (m_profile.customNodes().isEmpty()) {
        QMessageBox::information(this, "Export Custom Nodes", "Current profile has no custom nodes to export.");
        return;
    }
    QString file = QFileDialog::getSaveFileName(this, "Export Custom Nodes JSON", QString("%1_custom_nodes.json").arg(m_profile.name()), "Node JSON (*.json)");
    if (!file.isEmpty()) {
        if (CustomNodeDefinition::savePackageToFile(file, m_profile.customNodes())) {
            QMessageBox::information(this, "Export Successful", QString("Exported %1 custom node definition(s) to:\n%2").arg(m_profile.customNodes().size()).arg(file));
        }
    }
}

void ProjectSettingsDialog::onSaveProfileClicked()
{
    savePinSettings();
    QString initialPath = QDir(BoardProfile::userConfigsDirectory()).filePath(m_profile.name() + ".leconfig");
    QString file = QFileDialog::getSaveFileName(this, "Export Board Configuration", initialPath, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        if (!m_profile.saveToFile(file)) {
            QMessageBox::warning(this, "Export Error", "Failed to write board configuration file.");
        }
    }
}

void ProjectSettingsDialog::onQueryLiveClicked()
{
    emit queryLiveBoardRequested();
    QMessageBox::information(this, "Live Query", "Querying connected microcontroller for hardware capabilities payload...");
}

QString ProjectSettingsDialog::projectName() const
{
    return m_nameEdit ? m_nameEdit->text().trimmed() : "";
}

QString ProjectSettingsDialog::projectVersion() const
{
    return m_versionEdit ? m_versionEdit->text().trimmed() : "";
}

QString ProjectSettingsDialog::projectDescription() const
{
    return m_descEdit ? m_descEdit->text().trimmed() : "";
}

int ProjectSettingsDialog::selectedOptLevel() const
{
    return m_optCombo ? m_optCombo->currentData().toInt() : 2;
}

int ProjectSettingsDialog::scanRateHz() const
{
    return m_scanRateSpin ? m_scanRateSpin->value() : 0;
}

int ProjectSettingsDialog::safetyMarginPct() const
{
    return m_safetyMarginSpin ? m_safetyMarginSpin->value() : 150;
}

void ProjectSettingsDialog::onCategoryTreeItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous)
{
    Q_UNUSED(previous);
    if (!current || !m_stackedWidget) return;

    int pageIndex = current->data(0, Qt::UserRole).toInt();
    if (pageIndex >= 0 && pageIndex < m_stackedWidget->count()) {
        m_stackedWidget->setCurrentIndex(pageIndex);

        QString title;
        if (current->parent()) {
            title = QString("%1 — %2").arg(current->parent()->text(0), current->text(0));
        } else {
            title = current->text(0);
        }
        if (m_pageTitleLabel) {
            m_pageTitleLabel->setText(title);
        }
    }
}

void ProjectSettingsDialog::onFilterTextChanged(const QString& text)
{
    QString filter = text.trimmed();
    std::function<bool(QTreeWidgetItem*)> filterItem = [&](QTreeWidgetItem* item) -> bool {
        bool matches = item->text(0).contains(filter, Qt::CaseInsensitive);
        bool childMatches = false;
        for (int i = 0; i < item->childCount(); ++i) {
            if (filterItem(item->child(i))) {
                childMatches = true;
            }
        }
        bool visible = filter.isEmpty() || matches || childMatches;
        item->setHidden(!visible);
        if (visible && !filter.isEmpty()) {
            item->setExpanded(true);
        }
        return visible;
    };

    if (m_categoryTree) {
        for (int i = 0; i < m_categoryTree->topLevelItemCount(); ++i) {
            filterItem(m_categoryTree->topLevelItem(i));
        }
    }
}

void ProjectSettingsDialog::onApplyClicked()
{
    savePinSettings();
    saveRegisterSettings();
    saveVariableSettings();
    saveEventRecorderSettings();
    if (m_projectModel) {
        if (!projectName().isEmpty()) m_projectModel->setProjectName(projectName());
        if (!projectVersion().isEmpty()) m_projectModel->setProjectVersion(projectVersion());
        ProjectInfo info = m_projectModel->projectInfo();
        info.description = projectDescription();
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
        m_projectModel->setProjectInfo(info);
    }
}

void ProjectSettingsDialog::onRestoreDefaultsClicked()
{
    int ret = QMessageBox::question(
        this, "Restore Defaults",
        "Are you sure you want to restore the default configuration for the active board profile?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret == QMessageBox::Yes && m_boardCombo) {
        onBoardComboChanged(m_boardCombo->currentIndex());
    }
}

void ProjectSettingsDialog::setupEventRecorderTab()
{
    m_eventRecTab = new QWidget(m_stackedWidget);
    QVBoxLayout* tabLayout = new QVBoxLayout(m_eventRecTab);
    tabLayout->setSpacing(6);
    tabLayout->setContentsMargins(0, 0, 0, 0);

    QTabWidget* recSubTabs = new QTabWidget(m_eventRecTab);
    recSubTabs->setStyleSheet(
        "QTabWidget::pane { border: 1px solid #3e3e42; background-color: #1e1e1e; }"
        "QTabBar::tab { background: #252526; color: #cccccc; border: 1px solid #3e3e42; border-bottom: none; padding: 6px 16px; font-weight: 500; min-height: 20px; }"
        "QTabBar::tab:selected { background: #1e1e1e; color: #ffffff; border-top: 2px solid #007acc; font-weight: bold; }"
        "QTabBar::tab:hover:!selected { background: #2d2d30; color: #ffffff; }"
    );

    // 1. Oscillography Sub-Tab (Disturbance Waveforms)
    QWidget* oscSubTab = new QWidget(recSubTabs);
    QVBoxLayout* oscLayout = new QVBoxLayout(oscSubTab);
    oscLayout->setSpacing(8);
    oscLayout->setContentsMargins(8, 8, 8, 8);

    // Trigger Overview Group
    QGroupBox* triggerGroup = new QGroupBox("Disturbance Waveform Recording & Triggers", oscSubTab);
    QVBoxLayout* trigVBox = new QVBoxLayout(triggerGroup);
    trigVBox->setSpacing(6);

    m_eventRecEnableCheck = new QCheckBox("Enable Event Recorder (Disturbance Waveform Recording)", triggerGroup);
    m_eventRecEnableCheck->setStyleSheet("font-weight: bold; color: #64b5f6;");
    trigVBox->addWidget(m_eventRecEnableCheck);

    m_eventRecTriggerStatusLabel = new QLabel("Trigger blocks configured in circuit ('EVENT_REC_TRIG'):", triggerGroup);
    m_eventRecTriggerStatusLabel->setStyleSheet("color: #b0bec5; font-size: 11px;");
    trigVBox->addWidget(m_eventRecTriggerStatusLabel);

    m_eventRecTriggerTable = new QTableWidget(triggerGroup);
    m_eventRecTriggerTable->setColumnCount(5);
    m_eventRecTriggerTable->setHorizontalHeaderLabels(QStringList() << "Block Title" << "Target Level" << "Trigger Edge" << "Input Signal Source" << "Sheet");
    m_eventRecTriggerTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_eventRecTriggerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_eventRecTriggerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_eventRecTriggerTable->setAlternatingRowColors(true);
    m_eventRecTriggerTable->setMaximumHeight(100);
    trigVBox->addWidget(m_eventRecTriggerTable);
    oscLayout->addWidget(triggerGroup);

    // Recording Levels (Up to 3 levels)
    QTabWidget* levelsTab = new QTabWidget(oscSubTab);
    for (int l = 0; l < 3; ++l) {
        QWidget* lvlWidget = new QWidget(levelsTab);
        QVBoxLayout* lvlVBox = new QVBoxLayout(lvlWidget);
        lvlVBox->setSpacing(6);
        lvlVBox->setContentsMargins(6, 6, 6, 6);

        QHBoxLayout* cfgRow = new QHBoxLayout();
        m_levelEnableCheck[l] = new QCheckBox(QString("Enable Level %1 Recording").arg(l + 1), lvlWidget);
        m_levelEnableCheck[l]->setStyleSheet("font-weight: bold; color: #81c784;");
        cfgRow->addWidget(m_levelEnableCheck[l]);

        cfgRow->addWidget(new QLabel("Decimation:", lvlWidget));
        m_levelRateDivSpin[l] = new QSpinBox(lvlWidget);
        m_levelRateDivSpin[l]->setRange(1, 1024);
        m_levelRateDivSpin[l]->setValue(l == 0 ? 1 : (l == 1 ? 4 : 8));
        m_levelRateDivSpin[l]->setSuffix(" scans");
        cfgRow->addWidget(m_levelRateDivSpin[l]);

        cfgRow->addWidget(new QLabel("Capacity:", lvlWidget));
        m_levelLengthSpin[l] = new QSpinBox(lvlWidget);
        m_levelLengthSpin[l]->setRange(8, 2048);
        m_levelLengthSpin[l]->setValue(32);
        m_levelLengthSpin[l]->setSuffix(" samples");
        cfgRow->addWidget(m_levelLengthSpin[l]);

        cfgRow->addWidget(new QLabel("Pre-Trigger:", lvlWidget));
        m_levelPreTriggerSpin[l] = new QSpinBox(lvlWidget);
        m_levelPreTriggerSpin[l]->setRange(0, 1024);
        m_levelPreTriggerSpin[l]->setValue(8);
        m_levelPreTriggerSpin[l]->setSuffix(" samples");
        cfgRow->addWidget(m_levelPreTriggerSpin[l]);
        cfgRow->addStretch();
        lvlVBox->addLayout(cfgRow);

        QLabel* tableTitle = new QLabel(QString("Monitored Registers Assigned to Level %1 (Registers Only):").arg(l + 1), lvlWidget);
        tableTitle->setStyleSheet("color: #90caf9; font-weight: bold; font-size: 11px;");
        lvlVBox->addWidget(tableTitle);

        m_levelRegistersTable[l] = new QTableWidget(lvlWidget);
        m_levelRegistersTable[l]->setColumnCount(4);
        m_levelRegistersTable[l]->setHorizontalHeaderLabels(QStringList() << "Register Type" << "Address" << "Alias / Name" << "Sheet");
        m_levelRegistersTable[l]->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_levelRegistersTable[l]->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_levelRegistersTable[l]->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_levelRegistersTable[l]->setAlternatingRowColors(true);
        lvlVBox->addWidget(m_levelRegistersTable[l], 1);

        QLabel* hintLabel = new QLabel("Tip: Click registers in canvas Event Recorder Overlay mode to toggle assignment to this level.", lvlWidget);
        hintLabel->setStyleSheet("color: #757575; font-size: 10px; font-style: italic;");
        lvlVBox->addWidget(hintLabel);

        connect(m_levelRateDivSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateNvramBudgetPreview);
        connect(m_levelLengthSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateNvramBudgetPreview);
        connect(m_levelPreTriggerSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateNvramBudgetPreview);
        connect(m_levelEnableCheck[l], &QCheckBox::toggled, this, &ProjectSettingsDialog::updateNvramBudgetPreview);

        levelsTab->addTab(lvlWidget, QString("Level %1").arg(l + 1));
    }
    oscLayout->addWidget(levelsTab, 1);
    recSubTabs->addTab(oscSubTab, "Oscillography (Waveforms)");

    // 2. Sequence of Events Recorder (SER) Sub-Tab
    QWidget* serSubTab = new QWidget(recSubTabs);
    QVBoxLayout* serLayout = new QVBoxLayout(serSubTab);
    serLayout->setSpacing(8);
    serLayout->setContentsMargins(8, 8, 8, 8);

    QGroupBox* serGroup = new QGroupBox("Sequence of Events Recorder (SER)", serSubTab);
    QVBoxLayout* serVBox = new QVBoxLayout(serGroup);
    serVBox->setSpacing(8);

    QHBoxLayout* serRow = new QHBoxLayout();
    m_serEnableCheck = new QCheckBox("Enable SER Event Buffer", serGroup);
    m_serEnableCheck->setChecked(true);
    m_serEnableCheck->setStyleSheet("font-weight: bold; color: #ffb74d;");
    serRow->addWidget(m_serEnableCheck);

    serRow->addWidget(new QLabel("Event Buffer Capacity:", serGroup));
    m_serCapacitySpin = new QSpinBox(serGroup);
    m_serCapacitySpin->setRange(16, 512);
    m_serCapacitySpin->setValue(64);
    m_serCapacitySpin->setSuffix(" events");
    serRow->addWidget(m_serCapacitySpin);
    serRow->addStretch();
    serVBox->addLayout(serRow);

    QLabel* serTableTitle = new QLabel("Monitored Boolean Registers Assigned to SER:", serGroup);
    serTableTitle->setStyleSheet("color: #ffb74d; font-weight: bold; font-size: 11px;");
    serVBox->addWidget(serTableTitle);

    m_serRegistersTable = new QTableWidget(serGroup);
    m_serRegistersTable->setColumnCount(4);
    m_serRegistersTable->setHorizontalHeaderLabels(QStringList() << "Address" << "Alias / Name" << "Transition Edge" << "Sheet");
    m_serRegistersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_serRegistersTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_serRegistersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_serRegistersTable->setAlternatingRowColors(true);
    serVBox->addWidget(m_serRegistersTable, 1);

    QLabel* serHintLabel = new QLabel("Tip: Click boolean registers in canvas SER Overlay mode to cycle: Rising -> Falling -> Both -> Off.", serGroup);
    serHintLabel->setStyleSheet("color: #757575; font-size: 10px; font-style: italic;");
    serVBox->addWidget(serHintLabel);

    connect(m_serEnableCheck, &QCheckBox::toggled, this, &ProjectSettingsDialog::updateNvramBudgetPreview);
    connect(m_serCapacitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &ProjectSettingsDialog::updateNvramBudgetPreview);
    serLayout->addWidget(serGroup, 1);
    recSubTabs->addTab(serSubTab, "Sequence of Events (SER)");

    // 3. NVRAM Storage Budget Sub-Tab
    QWidget* budgetSubTab = new QWidget(recSubTabs);
    QVBoxLayout* budgetLayout = new QVBoxLayout(budgetSubTab);
    budgetLayout->setSpacing(8);
    budgetLayout->setContentsMargins(8, 8, 8, 8);

    QGroupBox* budgetGroup = new QGroupBox("Hardware NVRAM Allocation & Budget Preview", budgetSubTab);
    QVBoxLayout* bLayout = new QVBoxLayout(budgetGroup);
    m_nvramBudgetLabel = new QLabel(budgetGroup);
    m_nvramBudgetLabel->setWordWrap(true);
    m_nvramBudgetLabel->setStyleSheet("padding: 8px; font-family: monospace; font-size: 11px;");
    bLayout->addWidget(m_nvramBudgetLabel);
    budgetLayout->addWidget(budgetGroup);
    budgetLayout->addStretch();
    recSubTabs->addTab(budgetSubTab, "NVRAM Budget");

    tabLayout->addWidget(recSubTabs);
    connect(m_eventRecEnableCheck, &QCheckBox::toggled, this, &ProjectSettingsDialog::updateNvramBudgetPreview);

    m_stackedWidget->addWidget(m_eventRecTab); // Index 9
}

void ProjectSettingsDialog::populateEventRecorderSettings()
{
    if (!m_projectModel) return;

    // 1. Populate Event Recorder Trigger elements
    if (m_eventRecTriggerTable) {
        m_eventRecTriggerTable->setRowCount(0);
        struct TrigRow {
            QString title;
            QString targetLevel;
            QString edge;
            QString sourceSignal;
            QString sheet;
        };
        QList<TrigRow> trigRows;

        for (NodeGraph* g : m_projectModel->graphs()) {
            if (!g) continue;
            QString sheet = g->name();
            for (NodeBase* n : g->nodes()) {
                if (!n) continue;
                if (n->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
                    QString title = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
                    QString lvl = n->getProperty("target_level").toString();
                    if (lvl.isEmpty() || lvl.toLower() == "all") lvl = "All Levels";
                    else lvl = QString("Level %1").arg(lvl);
                    QString edge = n->getProperty("trigger_edge", "rising").toString().toUpper();

                    // Find connected input to TRIG pin
                    QString srcSig = "Unconnected";
                    for (NodeConnection* conn : g->connections()) {
                        if (!conn || !conn->startPin() || !conn->endPin()) continue;
                        NodePin* inPin = (conn->startPin()->pinType() == PinType::Input) ? conn->startPin() : conn->endPin();
                        NodePin* outPin = (conn->startPin()->pinType() == PinType::Output) ? conn->startPin() : conn->endPin();
                        if (inPin && inPin->parentItem() == n && inPin->name().compare("TRIG", Qt::CaseInsensitive) == 0) {
                            NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
                            if (srcNode) {
                                QString addr = srcNode->getProperty("address").toString().trimmed();
                                QString al = srcNode->getProperty("alias").toString().trimmed();
                                if (!al.isEmpty() && !addr.isEmpty()) srcSig = QString("%1 (%2)").arg(al, addr);
                                else if (!addr.isEmpty()) srcSig = addr;
                                else srcSig = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
                            }
                            break;
                        }
                    }
                    trigRows.append({ title, lvl, edge, srcSig, sheet });
                }
            }
        }

        m_eventRecTriggerTable->setRowCount(trigRows.size());
        for (int i = 0; i < trigRows.size(); ++i) {
            const auto& tr = trigRows[i];
            auto* tItem = new QTableWidgetItem(tr.title);
            tItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 0, tItem);

            auto* lItem = new QTableWidgetItem(tr.targetLevel);
            lItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 1, lItem);

            auto* eItem = new QTableWidgetItem(tr.edge);
            eItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 2, eItem);

            auto* sItem = new QTableWidgetItem(tr.sourceSignal);
            sItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 3, sItem);

            auto* shItem = new QTableWidgetItem(tr.sheet);
            shItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 4, shItem);
        }

        if (trigRows.isEmpty()) {
            m_eventRecTriggerStatusLabel->setText("No 'EVENT_REC_TRIG' element blocks in circuit. Place one from Latches & Triggers palette.");
            m_eventRecTriggerStatusLabel->setStyleSheet("color: #ffb74d; font-size: 11px;");
        } else {
            m_eventRecTriggerStatusLabel->setText(QString("%1 Trigger Block(s) active in circuit:").arg(trigRows.size()));
            m_eventRecTriggerStatusLabel->setStyleSheet("color: #81c784; font-size: 11px; font-weight: bold;");
        }
    }

    const auto& er = m_projectModel->eventRecorderConfig();
    m_eventRecEnableCheck->setChecked(er.enabled);

    // 2. Populate Event Recorder Levels & Monitored Registers
    for (int l = 0; l < 3; ++l) {
        if (l < er.levels.size()) {
            const auto& lvl = er.levels[l];
            m_levelEnableCheck[l]->setChecked(lvl.enabled);
            m_levelRateDivSpin[l]->setValue(lvl.rateDiv > 0 ? lvl.rateDiv : 1);
            m_levelLengthSpin[l]->setValue(lvl.length > 0 ? lvl.length : 32);
            m_levelPreTriggerSpin[l]->setValue(lvl.preTrigger);
        } else {
            m_levelEnableCheck[l]->setChecked(l == 0 && er.enabled);
            m_levelRateDivSpin[l]->setValue(l == 0 ? 1 : (l == 1 ? 4 : 8));
            m_levelLengthSpin[l]->setValue(32);
            m_levelPreTriggerSpin[l]->setValue(8);
        }

        if (m_levelRegistersTable[l]) {
            m_levelRegistersTable[l]->setRowCount(0);
            struct RegEntry {
                QString type;
                QString address;
                QString alias;
                QString sheet;
            };
            QList<RegEntry> entries;
            QSet<QString> addedAddrs;

            // Collect all registers marked for Event Recorder on canvas
            for (NodeGraph* g : m_projectModel->graphs()) {
                if (!g) continue;
                QString sheet = g->name();
                for (NodeBase* n : g->nodes()) {
                    if (!n) continue;
                    if (n->isEventRecEnabledForLevel(l + 1)) {
                        QString addr = n->getProperty("address").toString().trimmed();
                        if (addr.isEmpty()) addr = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
                        QString al = n->getProperty("alias").toString().trimmed();
                        if (al.isEmpty()) al = n->title();

                        QString tStr = "Boolean";
                        if (qobject_cast<IntRegisterNode*>(n)) tStr = "Integer";
                        else if (qobject_cast<FloatRegisterNode*>(n)) tStr = "Float";
                        else if (qobject_cast<ComplexRegisterNode*>(n)) tStr = "Complex";

                        entries.append({ tStr, addr, al, sheet });
                        addedAddrs.insert(addr.toUpper());
                        if (!al.isEmpty()) addedAddrs.insert(al.toUpper());
                    }
                }
            }

            // Also include any registers present in saved project config that weren't on canvas
            if (l < er.levels.size()) {
                for (const QString& r : er.levels[l].registers) {
                    QString rTrim = r.trimmed();
                    if (!rTrim.isEmpty() && !addedAddrs.contains(rTrim.toUpper())) {
                        QString tStr = "Integer";
                        QString ru = rTrim.toUpper();
                        if (ru.startsWith("%M") || ru.startsWith("%B") || ru.startsWith("B")) tStr = "Boolean";
                        else if (ru.startsWith("%R") || ru.startsWith("R")) tStr = "Float";
                        else if (ru.startsWith("%C") || ru.startsWith("C")) tStr = "Complex";
                        entries.append({ tStr, rTrim, rTrim, "Project Settings" });
                        addedAddrs.insert(rTrim.toUpper());
                    }
                }
            }

            m_levelRegistersTable[l]->setRowCount(entries.size());
            for (int r = 0; r < entries.size(); ++r) {
                const auto& ent = entries[r];
                auto* it0 = new QTableWidgetItem(ent.type);
                it0->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 0, it0);

                auto* it1 = new QTableWidgetItem(ent.address);
                it1->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 1, it1);

                auto* it2 = new QTableWidgetItem(ent.alias);
                m_levelRegistersTable[l]->setItem(r, 2, it2);

                auto* it3 = new QTableWidgetItem(ent.sheet);
                it3->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 3, it3);
            }
        }
    }

    // 3. Populate SER Overview
    const auto& ser = m_projectModel->serConfig();
    m_serEnableCheck->setChecked(ser.enabled || !ser.channels.isEmpty());
    m_serCapacitySpin->setValue(ser.capacity > 0 ? ser.capacity : 64);

    if (m_serRegistersTable) {
        m_serRegistersTable->setRowCount(0);
        struct SerEntry {
            QString address;
            QString alias;
            QString trigger;
            QString sheet;
        };
        QList<SerEntry> serEntries;
        QSet<QString> addedSer;

        for (NodeGraph* g : m_projectModel->graphs()) {
            if (!g) continue;
            QString sheet = g->name();
            for (NodeBase* n : g->nodes()) {
                if (!n) continue;
                if (auto* breg = qobject_cast<BoolRegisterNode*>(n)) {
                    if (breg->isSerEnabled()) {
                        QString addr = breg->address();
                        QString al = breg->alias().isEmpty() ? breg->title() : breg->alias();
                        QString edge = breg->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                } else if (auto* dout = qobject_cast<DigitalOutputNode*>(n)) {
                    if (dout->isSerEnabled()) {
                        QString addr = dout->address();
                        if (addr.isEmpty()) addr = m_projectModel->boardProfile().resolvePinAlias(dout->title());
                        if (addr.isEmpty()) addr = dout->title();
                        QString al = dout->alias().isEmpty() ? dout->title() : dout->alias();
                        QString edge = dout->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                } else if (auto* din = qobject_cast<DigitalInputNode*>(n)) {
                    if (din->isSerEnabled()) {
                        QString addr = din->address();
                        if (addr.isEmpty()) addr = m_projectModel->boardProfile().resolvePinAlias(din->title());
                        if (addr.isEmpty()) addr = din->title();
                        QString al = din->alias().isEmpty() ? din->title() : din->alias();
                        QString edge = din->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                }
            }
        }

        for (const auto& ch : ser.channels) {
            if (!ch.address.isEmpty() && !addedSer.contains(ch.address.toUpper())) {
                serEntries.append({ ch.address, ch.address, ch.trigger, "Project Settings" });
                addedSer.insert(ch.address.toUpper());
            }
        }

        m_serRegistersTable->setRowCount(serEntries.size());
        for (int r = 0; r < serEntries.size(); ++r) {
            const auto& se = serEntries[r];
            auto* it0 = new QTableWidgetItem(se.address);
            it0->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 0, it0);

            auto* it1 = new QTableWidgetItem(se.alias);
            m_serRegistersTable->setItem(r, 1, it1);

            auto* it2 = new QTableWidgetItem(se.trigger);
            it2->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 2, it2);

            auto* it3 = new QTableWidgetItem(se.sheet);
            it3->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 3, it3);
        }
    }

    updateNvramBudgetPreview();
}

void ProjectSettingsDialog::saveEventRecorderSettings()
{
    if (!m_projectModel) return;

    EventRecorderConfig er = m_projectModel->eventRecorderConfig();
    er.enabled = m_eventRecEnableCheck->isChecked();

    // Look for any trigger blocks in circuit to update trigger/triggerEdge
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (n && n->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
                QString edge = n->getProperty("trigger_edge", "rising").toString().toLower();
                if (!edge.isEmpty()) er.triggerEdge = edge;
                break;
            }
        }
    }

    er.levels.clear();
    for (int l = 0; l < 3; ++l) {
        EventRecLevelConfig lvl;
        lvl.levelId = l + 1;
        lvl.enabled = m_levelEnableCheck[l]->isChecked();
        lvl.rateDiv = m_levelRateDivSpin[l]->value();
        lvl.length = m_levelLengthSpin[l]->value();
        lvl.preTrigger = m_levelPreTriggerSpin[l]->value();

        if (m_levelRegistersTable[l]) {
            for (int r = 0; r < m_levelRegistersTable[l]->rowCount(); ++r) {
                QTableWidgetItem* addrItem = m_levelRegistersTable[l]->item(r, 1);
                if (addrItem && !addrItem->text().trimmed().isEmpty()) {
                    lvl.registers.append(addrItem->text().trimmed());
                }
            }
        }
        er.levels.append(lvl);
    }
    m_projectModel->setEventRecorderConfig(er);

    SerConfig ser = m_projectModel->serConfig();
    ser.enabled = m_serEnableCheck->isChecked();
    ser.capacity = m_serCapacitySpin->value();
    ser.channels.clear();
    if (m_serRegistersTable) {
        for (int r = 0; r < m_serRegistersTable->rowCount(); ++r) {
            QTableWidgetItem* addrItem = m_serRegistersTable->item(r, 0);
            QTableWidgetItem* trigItem = m_serRegistersTable->item(r, 2);
            if (addrItem && !addrItem->text().trimmed().isEmpty()) {
                SerChannelConfig ch;
                ch.address = addrItem->text().trimmed();
                ch.trigger = trigItem ? trigItem->text().trimmed() : "rising";
                ser.channels.append(ch);
            }
        }
    }
    m_projectModel->setSerConfig(ser);
}

void ProjectSettingsDialog::updateNvramBudgetPreview()
{
    if (!m_projectModel || !m_nvramBudgetLabel) return;

    quint32 retentiveBytes = 0;
    int retCount = 0;
    for (NodeGraph* g : m_projectModel->graphs()) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (!n) continue;
            if (n->property("retentive").toBool()) {
                retCount++;
                QString t = n->nodeType().toUpper();
                if (t.contains("BOOL")) retentiveBytes += 1;
                else if (t.contains("COMPLEX")) retentiveBytes += 8;
                else retentiveBytes += 4;
            }
        }
    }
    if (retCount > 0) retentiveBytes += 32;

    quint32 serBytes = 0;
    if (m_serEnableCheck->isChecked()) {
        serBytes = 20 + static_cast<quint32>(m_serCapacitySpin->value() * 16);
    }

    quint32 eventRecBytes = 0;
    if (m_eventRecEnableCheck->isChecked()) {
        eventRecBytes = 100;
        for (int l = 0; l < 3; ++l) {
            if (!m_levelEnableCheck[l]->isChecked()) continue;
            quint32 rowSize = 8;
            if (m_levelRegistersTable[l]) {
                for (int r = 0; r < m_levelRegistersTable[l]->rowCount(); ++r) {
                    QTableWidgetItem* typeItem = m_levelRegistersTable[l]->item(r, 0);
                    QString t = typeItem ? typeItem->text().toUpper() : "";
                    if (t.contains("BOOL")) {
                        rowSize += 1;
                    } else if (t.contains("COMPLEX")) {
                        rowSize += 8;
                    } else {
                        rowSize += 4;
                    }
                }
            }
            eventRecBytes += static_cast<quint32>(m_levelLengthSpin[l]->value() * rowSize);
        }
    }

    quint32 totalRequired = retentiveBytes + serBytes + eventRecBytes;
    quint32 boardCapacity = m_profile.limits().slotNvramBytes > 0 ? static_cast<quint32>(m_profile.limits().slotNvramBytes) : 4096;

    bool feasible = totalRequired <= boardCapacity;
    QString color = feasible ? "#4caf50" : "#f44336";
    QString statusText = feasible ? "FEASIBLE (within hardware NVRAM allocation)" : "EXCEEDS TARGET BOARD NVRAM LIMIT!";

    QString summary = QString(
        "<b>NVRAM Footprint:</b> %1 bytes total (Retentive: %2 B | SER: %3 B | Event Recorder: %4 B)<br>"
        "<b>Board Allocation:</b> %5 bytes per slot | Status: <span style='color:%6; font-weight:bold;'>%7</span>"
    ).arg(totalRequired).arg(retentiveBytes).arg(serBytes).arg(eventRecBytes).arg(boardCapacity).arg(color).arg(statusText);

    m_nvramBudgetLabel->setText(summary);
}

void ProjectSettingsDialog::onKeygenClicked()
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

void ProjectSettingsDialog::updateMultiRatePreview()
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

