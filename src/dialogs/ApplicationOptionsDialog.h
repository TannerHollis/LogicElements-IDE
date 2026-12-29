#pragma once

#include <QtGui/QColor>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLineEdit>
#include <QtCore/QString>
#include <QtWidgets/QWidget>
#include <QtWidgets/QDialog>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QComboBox>
#include "../styles/ThemeManager.h"

class ApplicationOptionsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ApplicationOptionsDialog(QWidget* parent = nullptr);
    ~ApplicationOptionsDialog() override = default;

    void loadSettings();
    void applySettings();

    // Direct accessors for verification / tests
    QCheckBox* autosaveEnabledCheck() const { return m_autosaveEnabledCheck; }
    QSpinBox* autosaveIntervalSpin() const { return m_autosaveIntervalSpin; }
    QSpinBox* autosaveMaxCountSpin() const { return m_autosaveMaxCountSpin; }
    QCheckBox* autoLoadLastProjectCheck() const { return m_autoLoadLastProjectCheck; }
    QCheckBox* defaultSnapToGridCheck() const { return m_defaultSnapToGridCheck; }
    QSpinBox* gridStepSizeSpin() const { return m_gridStepSizeSpin; }
    QCheckBox* showGridCheck() const { return m_showGridCheck; }
    QComboBox* gridStyleCombo() const { return m_gridStyleCombo; }
    QPushButton* openAutosavesFolderButton() const { return m_openAutosavesFolderBtn; }
    QPushButton* purgeAutosavesButton() const { return m_purgeAutosavesBtn; }
    QPushButton* clearAllAutosavesButton() const { return m_clearAllAutosavesBtn; }
    QTabWidget* tabWidget() const { return m_tabWidget; }

    // Theme & Appearance accessors
    QComboBox* themePresetCombo() const { return m_themePresetCombo; }
    QLabel* themeDescriptionLabel() const { return m_themeDescriptionLabel; }
    QPushButton* resetThemeButton() const { return m_resetThemeBtn; }
    QPushButton* windowBgButton() const { return m_windowBgBtn; }
    QPushButton* surfaceBgButton() const { return m_surfaceBgBtn; }
    QPushButton* primaryAccentButton() const { return m_primaryAccentBtn; }
    QPushButton* canvasBgButton() const { return m_canvasBgBtn; }
    QPushButton* gridColorButton() const { return m_gridColorBtn; }
    QPushButton* borderColorButton() const { return m_borderColorBtn; }
    QPushButton* textPrimaryButton() const { return m_textPrimaryBtn; }
    QPushButton* pinBoolButton() const { return m_pinBoolBtn; }
    QPushButton* pinIntButton() const { return m_pinIntBtn; }
    QPushButton* pinFloatButton() const { return m_pinFloatBtn; }
    QPushButton* pinComplexButton() const { return m_pinComplexBtn; }
    QPushButton* wireActiveButton() const { return m_wireActiveBtn; }
    const ThemeColors& workingTheme() const { return m_workingTheme; }

    // Directory & Undo accessors
    QLineEdit* userDataPathEdit() const { return m_userDataPathEdit; }
    QPushButton* browseUserDataButton() const { return m_browseUserDataBtn; }
    QPushButton* resetUserDataButton() const { return m_resetUserDataBtn; }
    QSpinBox* undoLimitSpin() const { return m_undoLimitSpin; }
    QLineEdit* userNameEdit() const { return m_userNameEdit; }
    QLineEdit* compilerEdit() const { return m_compilerEdit; }
    QLabel* compilerStatus() const { return m_compilerStatus; }

    // Hardware acceleration accessors
    QCheckBox* hwAccelCheck() const { return m_hwAccelCheck; }
    QComboBox* gpuSelectCombo() const { return m_gpuSelectCombo; }
    QComboBox* msaaCombo() const { return m_msaaCombo; }
    QCheckBox* lowFpsPromptCheck() const { return m_lowFpsPromptCheck; }
    QCheckBox* showElementWatermarksCheck() const { return m_showElementWatermarksCheck; }
    bool showElementWatermarks() const { return m_showElementWatermarksCheck && m_showElementWatermarksCheck->isChecked(); }

signals:
    void optionsApplied();

public slots:
    void accept() override;
    void reject() override;
    void onApplyClicked();
    void onOpenAutosavesFolder();
    void onOpenUserDataFolder();
    void onBrowseUserDataFolder();
    void showCompiler();
    void onResetUserDataFolder();
    void onPurgeAutosaves();
    void onClearAllAutosaves();
    void refreshStorageStats();

    // Theme slots
    void onPresetChanged(int index);
    void onResetThemeClicked();
    void onPickColorClicked();
    void onPreviewThemeClicked();

private:
    void setupUI();
    QWidget* createAutosaveTab();
    QWidget* createGeneralTab();
    QWidget* createCompilerGroup(QWidget* parent);
    QWidget* createCanvasTab();
    QWidget* createThemeTab();
    void updateThemePreview();
    void updateColorButton(QPushButton* btn, const QColor& color);

    QTabWidget* m_tabWidget;
    QDialogButtonBox* m_buttonBox;

    // Autosave controls
    QCheckBox* m_autosaveEnabledCheck;
    QSpinBox* m_autosaveIntervalSpin;
    QSpinBox* m_autosaveMaxCountSpin;
    QLabel* m_autosavesPathLabel;
    QLabel* m_autosavesStatsLabel;
    QPushButton* m_openAutosavesFolderBtn;
    QPushButton* m_purgeAutosavesBtn;
    QPushButton* m_clearAllAutosavesBtn;

    // General controls
    QLabel* m_userDataPathLabel;
    QLineEdit* m_userDataPathEdit;
    QPushButton* m_browseUserDataBtn;
    QPushButton* m_resetUserDataBtn;
    QLabel* m_configsPathLabel;
    QLabel* m_modulesPathLabel;
    QPushButton* m_openUserDataBtn;
    QCheckBox* m_autoLoadLastProjectCheck;
    QCheckBox* m_systemTitleBarCheck{nullptr}; // only on Linux
    QSpinBox* m_undoLimitSpin;
    QLineEdit* m_userNameEdit = nullptr;
    QLineEdit* m_compilerEdit = nullptr;
    QLabel* m_compilerStatus = nullptr;

    // Canvas & Appearance controls
    QCheckBox* m_defaultSnapToGridCheck;
    QSpinBox* m_gridStepSizeSpin;
    QCheckBox* m_showGridCheck;
    QComboBox* m_gridStyleCombo;
    QCheckBox* m_hwAccelCheck;
    QComboBox* m_gpuSelectCombo;
    QComboBox* m_msaaCombo;
    QCheckBox* m_lowFpsPromptCheck;
    QCheckBox* m_showElementWatermarksCheck{nullptr};

    // Theme & Style controls
    QComboBox* m_themePresetCombo;
    QLabel* m_themeDescriptionLabel;
    QWidget* m_swatchPreviewWidget;
    QLabel* m_swatchWindow;
    QLabel* m_swatchSurface;
    QLabel* m_swatchAccent;
    QLabel* m_swatchCanvas;
    QLabel* m_swatchGrid;
    QLabel* m_swatchText;
    QGroupBox* m_customColorsGroup;
    QPushButton* m_windowBgBtn;
    QPushButton* m_surfaceBgBtn;
    QPushButton* m_primaryAccentBtn;
    QPushButton* m_canvasBgBtn;
    QPushButton* m_gridColorBtn;
    QPushButton* m_borderColorBtn;
    QPushButton* m_textPrimaryBtn;
    QPushButton* m_pinBoolBtn;
    QPushButton* m_pinIntBtn;
    QPushButton* m_pinFloatBtn;
    QPushButton* m_pinComplexBtn;
    QPushButton* m_wireActiveBtn;
    QPushButton* m_resetThemeBtn;
    QPushButton* m_previewThemeBtn;

    ThemeColors m_workingTheme;
    QString m_initialThemeId;
    ThemeColors m_initialCustomTheme;
};
