#include "stdafx.h"
#include "ApplicationOptionsDialog.h"
#include "../utils/GpuUtils.h"
#include <QtCore/QCoreApplication>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QMessageBox>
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
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    setStyleSheet(QString(
        "QDialog { background-color: %1; color: %2; }"
        "QTabWidget::pane { border: 1px solid %3; background-color: %4; top: -1px; }"
        "QTabBar::tab { background-color: %5; color: %6; padding: 7px 18px; margin-right: 2px; border: 1px solid %3; border-bottom: none; border-top-left-radius: 3px; border-top-right-radius: 3px; }"
        "QTabBar::tab:selected { background-color: %4; color: %2; border-top: 2px solid %7; }"
        "QTabBar::tab:hover:!selected { background-color: %5; color: %2; }"
        "QGroupBox { font-weight: bold; border: 1px solid %3; border-radius: 4px; margin-top: 10px; padding-top: 14px; color: %2; }"
        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 8px; padding: 0 4px; }"
        "QLabel { color: %2; font-size: 12px; }"
        "QCheckBox { color: %2; spacing: 6px; font-size: 12px; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border-radius: 3px; border: 1px solid %3; background-color: %1; }"
        "QCheckBox::indicator:checked { background-color: %7; border: 1px solid %7; image: url(:/LogicElementsUI/resources/icons/check.svg); }"
        "QSpinBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 3px 6px; min-width: 90px; }"
        "QSpinBox:focus { border: 1px solid %7; }"
        "QPushButton { background-color: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 5px 14px; font-size: 12px; }"
        "QPushButton:hover { border-color: %7; }"
        "QPushButton:pressed { background-color: %7; color: #FFFFFF; }"
        "QDialogButtonBox QPushButton { min-width: 80px; }"
    ).arg(t.windowBg.name(), t.textPrimary.name(), t.borderColor.name(),
          t.surfaceBg.name(), t.surfaceVariantBg.name(), t.textSecondary.name(), t.primaryAccent.name()));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->addTab(createAutosaveTab(), "Autosave");
    m_tabWidget->addTab(createGeneralTab(), "General & Storage");
    m_tabWidget->addTab(createCanvasTab(), "Canvas & Grid");
    m_tabWidget->addTab(createThemeTab(), "Theme & Appearance");
    mainLayout->addWidget(m_tabWidget);

    // Button box
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &ApplicationOptionsDialog::accept);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &ApplicationOptionsDialog::reject);
    connect(m_buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &ApplicationOptionsDialog::onApplyClicked);
    mainLayout->addWidget(m_buttonBox);
}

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
    auto* storageGroup = new QGroupBox("Autosave Location & Storage", tab);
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

QWidget* ApplicationOptionsDialog::createGeneralTab()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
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
    m_userDataPathLabel->setStyleSheet(QString("color: %1; font-family: 'Consolas', monospace; font-size: 11px; background-color: %2; padding: 4px 6px; border: 1px solid %3; border-radius: 3px;")
                                       .arg(t.textPrimary.name(), t.windowBg.name(), t.borderColor.name()));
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
    subTree->setStyleSheet(QString("color: %1; font-family: 'Consolas', monospace; font-size: 11px; margin-top: 4px;").arg(t.textSecondary.name()));
    folderLayout->addWidget(subTree);

    m_openUserDataBtn = new QPushButton("Open User Data Folder in Explorer", folderGroup);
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

    layout->addWidget(startupGroup);

    // Group 3: Undo & Redo History
    auto* undoGroup = new QGroupBox("Undo & Redo Action History", tab);
    auto* undoForm = new QFormLayout(undoGroup);
    undoForm->setContentsMargins(12, 16, 12, 12);
    undoForm->setSpacing(8);

    m_undoLimitSpin = new QSpinBox(undoGroup);
    m_undoLimitSpin->setRange(10, 1000);
    m_undoLimitSpin->setSingleStep(25);
    m_undoLimitSpin->setSuffix(" actions");
    m_undoLimitSpin->setValue(AppSettings::undoLimit());
    undoForm->addRow("Action History Capacity:", m_undoLimitSpin);

    auto* undoDesc = new QLabel("Maximum number of undoable user actions retained in memory (supports up to 1000 actions, default 100).", undoGroup);
    undoDesc->setStyleSheet(QString("color: %1; font-size: 11px;").arg(t.textSecondary.name()));
    undoDesc->setWordWrap(true);
    undoForm->addRow("", undoDesc);

    layout->addWidget(undoGroup);
    layout->addStretch();
    return tab;
}

QWidget* ApplicationOptionsDialog::createCanvasTab()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    auto* gridGroup = new QGroupBox("Grid & Alignment Defaults", tab);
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
    auto* hwGroup = new QGroupBox("Hardware Acceleration & Performance", tab);
    auto* hwForm = new QFormLayout(hwGroup);
    hwForm->setContentsMargins(12, 16, 12, 12);
    hwForm->setSpacing(10);

    m_hwAccelCheck = new QCheckBox("Enable Hardware Acceleration (OpenGL Viewport)", hwGroup);
    hwForm->addRow("", m_hwAccelCheck);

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
    hwNote->setStyleSheet(QString("color: %1; font-size: 11px;").arg(t.textSecondary.name()));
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
    wmNote->setStyleSheet(QString("color: %1; font-size: 11px;").arg(t.textSecondary.name()));
    wmNote->setWordWrap(true);
    elemForm->addRow("", wmNote);

    layout->addWidget(elemGroup);
    layout->addStretch();
    return tab;
}

QWidget* ApplicationOptionsDialog::createThemeTab()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    // Group 1: Presets
    auto* presetGroup = new QGroupBox("Design Style Presets", tab);
    auto* presetLayout = new QVBoxLayout(presetGroup);
    presetLayout->setContentsMargins(12, 14, 12, 12);
    presetLayout->setSpacing(8);

    auto* comboRow = new QHBoxLayout();
    comboRow->addWidget(new QLabel("Theme Style:", presetGroup));
    m_themePresetCombo = new QComboBox(presetGroup);
    m_themePresetCombo->setMinimumWidth(260);

    const auto& presets = ThemeManager::instance()->presets();
    for (const auto& p : presets) {
        m_themePresetCombo->addItem(p.displayName, p.id);
    }
    m_themePresetCombo->addItem("Custom (User Defined)", "custom");
    comboRow->addWidget(m_themePresetCombo, 1);
    presetLayout->addLayout(comboRow);

    m_themeDescriptionLabel = new QLabel(presetGroup);
    m_themeDescriptionLabel->setWordWrap(true);
    m_themeDescriptionLabel->setStyleSheet(QString("color: %1; font-style: italic; padding: 2px 4px;").arg(t.textSecondary.name()));
    presetLayout->addWidget(m_themeDescriptionLabel);

    // Palette Preview Strip
    auto* swatchCard = new QFrame(presetGroup);
    swatchCard->setStyleSheet(QString("background-color: %1; border: 1px solid %2; border-radius: 4px; padding: 6px;").arg(t.windowBg.name(), t.borderColor.name()));
    auto* swatchLayout = new QHBoxLayout(swatchCard);
    swatchLayout->setContentsMargins(6, 6, 6, 6);
    swatchLayout->setSpacing(8);

    auto createSwatch = [&](const QString& labelText) -> QLabel* {
        auto* container = new QWidget(swatchCard);
        auto* l = new QVBoxLayout(container);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        auto* colorBlock = new QLabel(container);
        colorBlock->setFixedHeight(22);
        colorBlock->setMinimumWidth(50);
        colorBlock->setAlignment(Qt::AlignCenter);
        auto* textLabel = new QLabel(labelText, container);
        textLabel->setAlignment(Qt::AlignCenter);
        textLabel->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(t.textSecondary.name()));
        l->addWidget(colorBlock);
        l->addWidget(textLabel);
        swatchLayout->addWidget(container);
        return colorBlock;
    };

    m_swatchWindow = createSwatch("Window");
    m_swatchSurface = createSwatch("Panels");
    m_swatchAccent = createSwatch("Accent");
    m_swatchCanvas = createSwatch("Canvas");
    m_swatchGrid = createSwatch("Grid");
    m_swatchText = createSwatch("Text");

    presetLayout->addWidget(swatchCard);
    layout->addWidget(presetGroup);

    // Group 2: Customization
    m_customColorsGroup = new QGroupBox("Customize Palette & Port/Connector Colors", tab);
    auto* gridLayout = new QGridLayout(m_customColorsGroup);
    gridLayout->setContentsMargins(12, 14, 12, 12);
    gridLayout->setSpacing(8);

    auto addColorRow = [&](int row, int col, const QString& labelText, QPushButton*& btnRef, QColor* colorPtr) {
        auto* lbl = new QLabel(labelText, m_customColorsGroup);
        btnRef = new QPushButton(m_customColorsGroup);
        btnRef->setCursor(Qt::PointingHandCursor);
        btnRef->setFixedWidth(110);
        connect(btnRef, &QPushButton::clicked, this, [this, btnRef, colorPtr]() {
            QColor c = QColorDialog::getColor(*colorPtr, this, "Select Theme Color");
            if (c.isValid()) {
                *colorPtr = c;
                m_workingTheme.id = "custom";
                m_workingTheme.displayName = "Custom Theme";
                for (int i = 0; i < m_themePresetCombo->count(); ++i) {
                    if (m_themePresetCombo->itemData(i).toString() == "custom") {
                        m_themePresetCombo->blockSignals(true);
                        m_themePresetCombo->setCurrentIndex(i);
                        m_themePresetCombo->blockSignals(false);
                        break;
                    }
                }
                updateThemePreview();
            }
        });
        gridLayout->addWidget(lbl, row, col * 2);
        gridLayout->addWidget(btnRef, row, col * 2 + 1);
    };

    addColorRow(0, 0, "Window Background:", m_windowBgBtn, &m_workingTheme.windowBg);
    addColorRow(0, 1, "Surface / Panels:", m_surfaceBgBtn, &m_workingTheme.surfaceBg);
    addColorRow(1, 0, "Primary Accent:", m_primaryAccentBtn, &m_workingTheme.primaryAccent);
    addColorRow(1, 1, "Canvas Background:", m_canvasBgBtn, &m_workingTheme.canvasBg);
    addColorRow(2, 0, "Grid Lines & Dots:", m_gridColorBtn, &m_workingTheme.gridMajor);
    addColorRow(2, 1, "Border & Divider:", m_borderColorBtn, &m_workingTheme.borderColor);
    addColorRow(3, 0, "Primary Text:", m_textPrimaryBtn, &m_workingTheme.textPrimary);
    addColorRow(3, 1, "Boolean Port / Wire:", m_pinBoolBtn, &m_workingTheme.pinBool);
    addColorRow(4, 0, "Integer Port / Wire:", m_pinIntBtn, &m_workingTheme.pinInt);
    addColorRow(4, 1, "Float Port / Wire:", m_pinFloatBtn, &m_workingTheme.pinFloat);
    addColorRow(5, 0, "Complex Port / Wire:", m_pinComplexBtn, &m_workingTheme.pinComplex);
    addColorRow(5, 1, "Active Live Wire:", m_wireActiveBtn, &m_workingTheme.wireActive);

    layout->addWidget(m_customColorsGroup);

    // Group 3: Action Buttons
    auto* actionRow = new QHBoxLayout();
    m_resetThemeBtn = new QPushButton("Reset to Visual Studio Dark", tab);
    connect(m_resetThemeBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onResetThemeClicked);
    actionRow->addWidget(m_resetThemeBtn);

    actionRow->addStretch();

    m_previewThemeBtn = new QPushButton("Preview Theme Live", tab);
    m_previewThemeBtn->setStyleSheet("QPushButton { font-weight: bold; }");
    connect(m_previewThemeBtn, &QPushButton::clicked, this, &ApplicationOptionsDialog::onPreviewThemeClicked);
    actionRow->addWidget(m_previewThemeBtn);

    layout->addLayout(actionRow);
    layout->addStretch();

    connect(m_themePresetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ApplicationOptionsDialog::onPresetChanged);

    return tab;
}

void ApplicationOptionsDialog::updateColorButton(QPushButton* btn, const QColor& color)
{
    if (!btn) return;
    QString hex = color.name().toUpper();
    QString txt = (color.lightness() < 130) ? "#FFFFFF" : "#1A1A1A";
    btn->setText(hex);
    btn->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid #555555; border-radius: 3px; font-family: Consolas, monospace; font-size: 11px; font-weight: bold; padding: 4px; }"
        "QPushButton:hover { border: 1px solid #FFFFFF; }"
    ).arg(hex, txt));
}

void ApplicationOptionsDialog::updateThemePreview()
{
    if (m_themeDescriptionLabel) {
        m_themeDescriptionLabel->setText(m_workingTheme.description.isEmpty() ? 
            "Customized color palette defined by user." : m_workingTheme.description);
    }

    auto setSwatch = [](QLabel* swatch, const QColor& color) {
        if (!swatch) return;
        swatch->setStyleSheet(QString(
            "background-color: %1; border: 1px solid #555555; border-radius: 3px;"
        ).arg(color.name()));
    };

    setSwatch(m_swatchWindow, m_workingTheme.windowBg);
    setSwatch(m_swatchSurface, m_workingTheme.surfaceBg);
    setSwatch(m_swatchAccent, m_workingTheme.primaryAccent);
    setSwatch(m_swatchCanvas, m_workingTheme.canvasBg);
    setSwatch(m_swatchGrid, m_workingTheme.gridMajor);
    setSwatch(m_swatchText, m_workingTheme.textPrimary);

    updateColorButton(m_windowBgBtn, m_workingTheme.windowBg);
    updateColorButton(m_surfaceBgBtn, m_workingTheme.surfaceBg);
    updateColorButton(m_primaryAccentBtn, m_workingTheme.primaryAccent);
    updateColorButton(m_canvasBgBtn, m_workingTheme.canvasBg);
    updateColorButton(m_gridColorBtn, m_workingTheme.gridMajor);
    updateColorButton(m_borderColorBtn, m_workingTheme.borderColor);
    updateColorButton(m_textPrimaryBtn, m_workingTheme.textPrimary);
    updateColorButton(m_pinBoolBtn, m_workingTheme.pinBool);
    updateColorButton(m_pinIntBtn, m_workingTheme.pinInt);
    updateColorButton(m_pinFloatBtn, m_workingTheme.pinFloat);
    updateColorButton(m_pinComplexBtn, m_workingTheme.pinComplex);
    updateColorButton(m_wireActiveBtn, m_workingTheme.wireActive);
}

void ApplicationOptionsDialog::onPresetChanged(int index)
{
    QString presetId = m_themePresetCombo->itemData(index).toString();
    if (presetId == "custom") {
        m_workingTheme = ThemeManager::instance()->loadCustomTheme();
    } else {
        m_workingTheme = ThemeManager::instance()->preset(presetId);
    }
    updateThemePreview();
}

void ApplicationOptionsDialog::onResetThemeClicked()
{
    for (int i = 0; i < m_themePresetCombo->count(); ++i) {
        if (m_themePresetCombo->itemData(i).toString() == "vs_dark") {
            m_themePresetCombo->setCurrentIndex(i);
            break;
        }
    }
}

void ApplicationOptionsDialog::onPickColorClicked()
{
    // Individual button click handlers bound via lambdas
}

void ApplicationOptionsDialog::onPreviewThemeClicked()
{
    if (m_workingTheme.id == "custom") {
        ThemeManager::instance()->applyCustomTheme(m_workingTheme);
    } else {
        ThemeManager::instance()->applyTheme(m_workingTheme.id);
    }
}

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
    AppSettings::setUndoLimit(m_undoLimitSpin->value());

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
