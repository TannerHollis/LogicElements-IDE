#include "stdafx.h"
#include "ApplicationOptionsDialog.h"
#include "../utils/GpuUtils.h"
#include "../settings/AppSettings.h"
#include <QtCore/QCoreApplication>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QFileDialog>

ApplicationOptionsDialog::ApplicationOptionsDialog(QWidget* parent)
    : QDialog(parent)
    , m_tabWidget(nullptr)
    , m_buttonBox(nullptr)
    , m_autosaveEnabledCheck(nullptr)
    , m_autosaveIntervalSpin(nullptr)
    , m_autosaveMaxCountSpin(nullptr)
    , m_autosavesPathLabel(nullptr)
    , m_autosavesStatsLabel(nullptr)
    , m_openAutosavesFolderBtn(nullptr)
    , m_purgeAutosavesBtn(nullptr)
    , m_clearAllAutosavesBtn(nullptr)
    , m_userDataPathLabel(nullptr)
    , m_userDataPathEdit(nullptr)
    , m_browseUserDataBtn(nullptr)
    , m_resetUserDataBtn(nullptr)
    , m_configsPathLabel(nullptr)
    , m_modulesPathLabel(nullptr)
    , m_openUserDataBtn(nullptr)
    , m_autoLoadLastProjectCheck(nullptr)
    , m_undoLimitSpin(nullptr)
    , m_defaultSnapToGridCheck(nullptr)
    , m_gridStepSizeSpin(nullptr)
    , m_showGridCheck(nullptr)
    , m_hwAccelCheck(nullptr)
    , m_gpuSelectCombo(nullptr)
    , m_msaaCombo(nullptr)
    , m_lowFpsPromptCheck(nullptr)
    , m_themePresetCombo(nullptr)
    , m_themeDescriptionLabel(nullptr)
    , m_swatchPreviewWidget(nullptr)
    , m_swatchWindow(nullptr)
    , m_swatchSurface(nullptr)
    , m_swatchAccent(nullptr)
    , m_swatchCanvas(nullptr)
    , m_swatchGrid(nullptr)
    , m_swatchText(nullptr)
    , m_customColorsGroup(nullptr)
    , m_windowBgBtn(nullptr)
    , m_surfaceBgBtn(nullptr)
    , m_primaryAccentBtn(nullptr)
    , m_canvasBgBtn(nullptr)
    , m_gridColorBtn(nullptr)
    , m_borderColorBtn(nullptr)
    , m_textPrimaryBtn(nullptr)
    , m_pinBoolBtn(nullptr)
    , m_pinIntBtn(nullptr)
    , m_pinFloatBtn(nullptr)
    , m_pinComplexBtn(nullptr)
    , m_wireActiveBtn(nullptr)
    , m_resetThemeBtn(nullptr)
    , m_previewThemeBtn(nullptr)
{
    setWindowTitle("Application Options");
    setMinimumSize(660, 560);
    resize(700, 620);

    setupUI();
    loadSettings();
}

void ApplicationOptionsDialog::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->addTab(createAutosaveTab(), "Autosave");
    m_tabWidget->addTab(createGeneralTab(), "General && Storage");
    m_tabWidget->addTab(createCanvasTab(), "Canvas && Grid");
    m_tabWidget->addTab(createThemeTab(), "Theme && Appearance");
    m_tabWidget->addTab(createCompilerTab(), "Compiler");
    mainLayout->addWidget(m_tabWidget);

    // Button box
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &ApplicationOptionsDialog::accept);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &ApplicationOptionsDialog::reject);
    connect(m_buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &ApplicationOptionsDialog::onApplyClicked);
    setPrimary(m_buttonBox->button(QDialogButtonBox::Ok));
    mainLayout->addWidget(m_buttonBox);
}


// Note: Autosave tab construction, directory browsing, and retention management
// are implemented in ApplicationOptionsDialog_Storage.cpp.


QWidget* ApplicationOptionsDialog::createGeneralTab()
{
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    // Group 1: User Data Folder
    auto* folderGroup = new QGroupBox("Consolidated Local User Data Folder", tab);
    auto* folderLayout = new QVBoxLayout(folderGroup);
    folderLayout->setContentsMargins(12, 16, 12, 12);
    folderLayout->setSpacing(8);

    auto* descLabel = new QLabel("All application data, configs, modules, and settings are condensed in your local profile directory:", folderGroup);
    descLabel->setWordWrap(true);
    folderLayout->addWidget(descLabel);

    m_userDataPathLabel = new QLabel(folderGroup);
    m_userDataPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    setRole(m_userDataPathLabel, "boxed small mono");
    m_userDataPathLabel->setText(AppSettings::userDataDirectory());
    folderLayout->addWidget(m_userDataPathLabel);

    auto* pathRow = new QHBoxLayout();
    pathRow->setSpacing(6);
    m_userDataPathEdit = new QLineEdit(folderGroup);
    m_userDataPathEdit->setText(AppSettings::userDataDirectory());
    pathRow->addWidget(m_userDataPathEdit, 1);

    m_browseUserDataBtn = new QPushButton("Browse...", folderGroup);
    connect(m_browseUserDataBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onBrowseUserDataFolder);
    pathRow->addWidget(m_browseUserDataBtn);

    m_resetUserDataBtn = new QPushButton("Default", folderGroup);
    m_resetUserDataBtn->setToolTip("Reset to standard local folder location");
    connect(m_resetUserDataBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onResetUserDataFolder);
    pathRow->addWidget(m_resetUserDataBtn);
    folderLayout->addLayout(pathRow);

    auto* subTree = new QLabel(
        "  - /configs     Board profiles & hardware configurations (.leconfig, .json)\n"
        "  - /modules     User-saved reusable modules ('My Modules', .module.json)\n"
        "  - /autosaves   Periodic project autosave backups (.leproj)\n"
        "  - /settings.ini Application configuration & preferences file",
        folderGroup
    );
    setRole(subTree, "muted small mono");
    folderLayout->addWidget(subTree);

    m_openUserDataBtn = new QPushButton("Open User Data Folder", folderGroup);
    connect(m_openUserDataBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onOpenUserDataFolder);
    folderLayout->addWidget(m_openUserDataBtn, 0, Qt::AlignLeft);

    layout->addWidget(folderGroup);

    // Group 2: Startup Behavior
    auto* startupGroup = new QGroupBox("Application Startup", tab);
    auto* startupLayout = new QVBoxLayout(startupGroup);
    startupLayout->setContentsMargins(12, 16, 12, 12);
    startupLayout->setSpacing(8);

    m_autoLoadLastProjectCheck = new QCheckBox("Automatically reload last active project on startup", startupGroup);
    startupLayout->addWidget(m_autoLoadLastProjectCheck);
#ifdef Q_OS_LINUX
    m_systemTitleBarCheck = new QCheckBox("Use the title bars of the system (from the next start)", startupGroup);
    m_systemTitleBarCheck->setChecked(AppSettings::systemTitleBar());
    startupLayout->addWidget(m_systemTitleBarCheck);
#endif

    layout->addWidget(startupGroup);

    // Group 3: History
    auto* undoGroup = new QGroupBox("History (Undo && Redo)", tab);
    auto* undoForm = new QFormLayout(undoGroup);
    undoForm->setContentsMargins(12, 16, 12, 12);
    undoForm->setSpacing(8);

    m_undoLimitSpin = new QSpinBox(undoGroup);
    m_undoLimitSpin->setRange(10, 1000);
    m_undoLimitSpin->setSingleStep(25);
    m_undoLimitSpin->setSuffix(" actions");
    m_undoLimitSpin->setValue(AppSettings::undoLimit());
    undoForm->addRow("Action History Capacity:", m_undoLimitSpin);

    m_userNameEdit = new QLineEdit(AppSettings::userName(), undoGroup);
    m_userNameEdit->setPlaceholderText("Not given");
    undoForm->addRow("Your Name:", m_userNameEdit);

    auto* undoDesc = new QLabel("The project file keeps this many of the last actions (up to 1000), and every save. Your name is written next to what you do.", undoGroup);
    setRole(undoDesc, "muted small");
    undoDesc->setWordWrap(true);
    undoForm->addRow("", undoDesc);

    layout->addWidget(undoGroup);
    layout->addStretch();
    return tab;
}

QWidget* ApplicationOptionsDialog::createCanvasTab()
{
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    auto* gridGroup = new QGroupBox("Grid && Alignment Defaults", tab);
    auto* form = new QFormLayout(gridGroup);
    form->setContentsMargins(12, 16, 12, 12);
    form->setSpacing(10);

    m_defaultSnapToGridCheck = new QCheckBox("Snap to Grid enabled by default for new circuit sheets", gridGroup);
    form->addRow("", m_defaultSnapToGridCheck);

    m_gridStepSizeSpin = new QSpinBox(gridGroup);
    m_gridStepSizeSpin->setRange(5, 50);
    m_gridStepSizeSpin->setSingleStep(5);
    m_gridStepSizeSpin->setSuffix(" px");
    form->addRow("Grid Snap Increment:", m_gridStepSizeSpin);

    m_showGridCheck = new QCheckBox("Display background grid", gridGroup);
    form->addRow("", m_showGridCheck);

    m_gridStyleCombo = new QComboBox(gridGroup);
    m_gridStyleCombo->addItem("Grid Lines", static_cast<int>(AppSettings::GridStyle::Lines));
    m_gridStyleCombo->addItem("Grid Points", static_cast<int>(AppSettings::GridStyle::Points));
    m_gridStyleCombo->addItem("Grid Lines & Points", static_cast<int>(AppSettings::GridStyle::LinesAndPoints));
    form->addRow("Grid Display Style:", m_gridStyleCombo);

    connect(m_showGridCheck, &QCheckBox::toggled, m_gridStyleCombo, &QComboBox::setEnabled);

    layout->addWidget(gridGroup);

    // Group 2: Hardware Acceleration & GPU
    auto* hwGroup = new QGroupBox("Hardware Acceleration && Performance", tab);
    auto* hwForm = new QFormLayout(hwGroup);
    hwForm->setContentsMargins(12, 16, 12, 12);
    hwForm->setSpacing(10);

    m_hwAccelCheck = new QCheckBox("Enable Hardware Acceleration (OpenGL Viewport)", hwGroup);
    hwForm->addRow("", m_hwAccelCheck);
    if (!GpuUtils::hasOpenGl()) hwForm->addRow("", new QLabel("The graphics driver of this computer can't do it, so the sheets are drawn without it.", hwGroup));

    m_gpuSelectCombo = new QComboBox(hwGroup);
    QList<GpuInfo> gpus = GpuUtils::enumerateGpus();
    for (const GpuInfo& gpu : gpus) {
        m_gpuSelectCombo->addItem(gpu.formattedDescription(true), QVariant::fromValue(gpu.name));
    }
    hwForm->addRow("Graphics Processor (GPU):", m_gpuSelectCombo);

    m_msaaCombo = new QComboBox(hwGroup);
    m_msaaCombo->addItem("Off (No MSAA)", 0);
    m_msaaCombo->addItem("2x MSAA", 2);
    m_msaaCombo->addItem("4x MSAA (Recommended)", 4);
    m_msaaCombo->addItem("8x MSAA (High Quality)", 8);
    hwForm->addRow("Antialiasing (MSAA):", m_msaaCombo);

    m_lowFpsPromptCheck = new QCheckBox("Prompt to enable hardware acceleration when frame rate drops below 30 FPS", hwGroup);
    hwForm->addRow("", m_lowFpsPromptCheck);

    auto* hwNote = new QLabel("Hardware acceleration offloads canvas rendering to your GPU for high-speed panning, zooming, and smooth grid lines.", hwGroup);
    setRole(hwNote, "muted small");
    hwNote->setWordWrap(true);
    hwForm->addRow("", hwNote);

    connect(m_hwAccelCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_gpuSelectCombo->setEnabled(checked);
        m_msaaCombo->setEnabled(checked);
    });

    layout->addWidget(hwGroup);

    // Group 3: Element Appearance
    auto* elemGroup = new QGroupBox("Element Appearance", tab);
    auto* elemForm = new QFormLayout(elemGroup);
    elemForm->setContentsMargins(12, 16, 12, 12);
    elemForm->setSpacing(10);

    m_showElementWatermarksCheck = new QCheckBox("Display subtle schematic symbol watermark in element background", elemGroup);
    elemForm->addRow("", m_showElementWatermarksCheck);

    auto* wmNote = new QLabel("Renders a faint, minimalist logic symbol representation inside each element's body.", elemGroup);
    setRole(wmNote, "muted small");
    wmNote->setWordWrap(true);
    elemForm->addRow("", wmNote);

    layout->addWidget(elemGroup);
    layout->addStretch();
    return tab;
}

// Note: Theme & appearance options, color swatches, palette customizers, and live preview
// are implemented in ApplicationOptionsDialog_Theme.cpp.

void ApplicationOptionsDialog::loadSettings()
{
    // Autosave
    m_autosaveEnabledCheck->setChecked(AppSettings::autosaveEnabled());
    m_autosaveIntervalSpin->setValue(AppSettings::autosaveIntervalMinutes());
    m_autosaveMaxCountSpin->setValue(AppSettings::autosaveMaxCount());
    m_autosaveIntervalSpin->setEnabled(m_autosaveEnabledCheck->isChecked());
    m_autosaveMaxCountSpin->setEnabled(m_autosaveEnabledCheck->isChecked());
    m_autosavesPathLabel->setText(AppSettings::autosavesDirectory());
    refreshStorageStats();

    // General
    m_userDataPathLabel->setText(AppSettings::userDataDirectory());
    m_userDataPathEdit->setText(AppSettings::userDataDirectory());
    m_autoLoadLastProjectCheck->setChecked(AppSettings::autoLoadLastProject());
    m_undoLimitSpin->setValue(AppSettings::undoLimit());
    m_userNameEdit->setText(AppSettings::userName());
    m_compilerEdit->setText(QDir::toNativeSeparators(AppSettings::compilerPath()));
    showCompiler();

    // Canvas
    m_defaultSnapToGridCheck->setChecked(AppSettings::defaultSnapToGrid());
    m_gridStepSizeSpin->setValue(AppSettings::gridStepSize());
    m_showGridCheck->setChecked(AppSettings::showGrid());
    int styleIdx = m_gridStyleCombo->findData(static_cast<int>(AppSettings::gridStyle()));
    if (styleIdx >= 0) {
        m_gridStyleCombo->setCurrentIndex(styleIdx);
    }
    m_gridStyleCombo->setEnabled(AppSettings::showGrid());

    // Hardware Acceleration
    bool hwEnabled = AppSettings::hardwareAccelerationEnabled();
    m_hwAccelCheck->setChecked(hwEnabled);
    m_gpuSelectCombo->setEnabled(hwEnabled);
    m_msaaCombo->setEnabled(hwEnabled);

    QString selectedGpu = AppSettings::selectedGpuName();
    int gpuIdx = m_gpuSelectCombo->findData(selectedGpu);
    if (gpuIdx >= 0) {
        m_gpuSelectCombo->setCurrentIndex(gpuIdx);
    }

    int msaa = AppSettings::msaaSamples();
    int msaaIdx = m_msaaCombo->findData(msaa);
    if (msaaIdx >= 0) {
        m_msaaCombo->setCurrentIndex(msaaIdx);
    }

    m_lowFpsPromptCheck->setChecked(AppSettings::lowFpsPromptEnabled());
    m_showElementWatermarksCheck->setChecked(AppSettings::showElementWatermarks());

    // Theme & Appearance
    m_initialThemeId = AppSettings::currentThemeId();
    m_initialCustomTheme = ThemeManager::instance()->loadCustomTheme();
    if (m_initialThemeId == "custom") {
        m_workingTheme = m_initialCustomTheme;
    } else {
        m_workingTheme = ThemeManager::instance()->preset(m_initialThemeId);
    }
    for (int i = 0; i < m_themePresetCombo->count(); ++i) {
        if (m_themePresetCombo->itemData(i).toString() == m_workingTheme.id) {
            m_themePresetCombo->setCurrentIndex(i);
            break;
        }
    }
    updateThemePreview();
}

void ApplicationOptionsDialog::applySettings()
{
    // Autosave
    AppSettings::setAutosaveEnabled(m_autosaveEnabledCheck->isChecked());
    AppSettings::setAutosaveIntervalMinutes(m_autosaveIntervalSpin->value());
    AppSettings::setAutosaveMaxCount(m_autosaveMaxCountSpin->value());
    AppSettings::pruneAutosaves(m_autosaveMaxCountSpin->value());

    // General & Directory
    QString newDir = m_userDataPathEdit->text().trimmed();
    if (!newDir.isEmpty() && newDir != AppSettings::userDataDirectory()) {
        AppSettings::setUserDataDirectory(newDir);
        m_userDataPathLabel->setText(AppSettings::userDataDirectory());
    }
    AppSettings::setAutoLoadLastProject(m_autoLoadLastProjectCheck->isChecked());
    if (m_systemTitleBarCheck) AppSettings::setSystemTitleBar(m_systemTitleBarCheck->isChecked());
    AppSettings::setUndoLimit(m_undoLimitSpin->value());
    // Unchanged, it stays the one of the last new project, if it was that
    if (m_userNameEdit->text() != AppSettings::userName()) AppSettings::setUserName(m_userNameEdit->text());
    AppSettings::setCompilerPath(QDir::fromNativeSeparators(m_compilerEdit->text().trimmed()));

    // Canvas
    AppSettings::setDefaultSnapToGrid(m_defaultSnapToGridCheck->isChecked());
    AppSettings::setGridStepSize(m_gridStepSizeSpin->value());
    AppSettings::setShowGrid(m_showGridCheck->isChecked());
    AppSettings::setGridStyle(static_cast<AppSettings::GridStyle>(m_gridStyleCombo->currentData().toInt()));

    // Hardware Acceleration
    AppSettings::setHardwareAccelerationEnabled(m_hwAccelCheck->isChecked());
    AppSettings::setSelectedGpuName(m_gpuSelectCombo->currentData().toString());
    AppSettings::setMsaaSamples(m_msaaCombo->currentData().toInt());
    AppSettings::setLowFpsPromptEnabled(m_lowFpsPromptCheck->isChecked());
    AppSettings::setShowElementWatermarks(m_showElementWatermarksCheck->isChecked());

    // Update Windows DirectX GPU preference
    QList<GpuInfo> gpus = GpuUtils::enumerateGpus();
    QString curGpuName = m_gpuSelectCombo->currentData().toString();
    for (const GpuInfo& g : gpus) {
        if (g.name == curGpuName) {
            GpuUtils::setWindowsGpuPreference(QCoreApplication::applicationFilePath(), g.preferenceValue);
            break;
        }
    }

    // Theme & Appearance
    if (m_workingTheme.id == "custom") {
        ThemeManager::instance()->applyCustomTheme(m_workingTheme);
    } else {
        ThemeManager::instance()->applyTheme(m_workingTheme.id);
    }
    m_initialThemeId = m_workingTheme.id;
    m_initialCustomTheme = ThemeManager::instance()->loadCustomTheme();

    refreshStorageStats();
    emit optionsApplied();
}

void ApplicationOptionsDialog::accept()
{
    applySettings();
    QDialog::accept();
}

void ApplicationOptionsDialog::reject()
{
    if (ThemeManager::instance()->currentThemeId() != m_initialThemeId) {
        if (m_initialThemeId == "custom") {
            ThemeManager::instance()->applyCustomTheme(m_initialCustomTheme);
        } else {
            ThemeManager::instance()->applyTheme(m_initialThemeId);
        }
    }
    QDialog::reject();
}

void ApplicationOptionsDialog::onApplyClicked()
{
    applySettings();
}

