#include "stdafx.h"
#include "ApplicationOptionsDialog.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QFrame>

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
    setRole(m_themeDescriptionLabel, "muted italic");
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
    m_customColorsGroup = new QGroupBox("Customize Palette && Port/Connector Colors", tab);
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
    btn->setText(hex);
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    btn->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; font-family: Consolas, monospace; font-size: 11px; font-weight: bold; padding: 4px; }"
        "QPushButton:hover { border: 1px solid %4; }"
    ).arg(hex, ThemeColors::inkOn(color).name(), theme.borderColor.name(), theme.textPrimary.name()));
}

void ApplicationOptionsDialog::updateThemePreview()
{
    if (m_themeDescriptionLabel) {
        m_themeDescriptionLabel->setText(m_workingTheme.description.isEmpty() ? 
            "Customized color palette defined by user." : m_workingTheme.description);
    }

    auto setSwatch = [](QLabel* swatch, const QColor& color) {
        if (!swatch) return;
        swatch->setStyleSheet(QString("background-color: %1; border: 1px solid %2; border-radius: 3px;")
                                  .arg(color.name(), ThemeManager::instance()->currentTheme().borderColor.name()));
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
