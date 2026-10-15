#pragma once

#include "../Common.h"
#include "BoardProfile.h"
#include <QtWidgets/QDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QSplitter>

class ProjectModel;

class ProjectSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProjectSettingsDialog(ProjectModel* model, const BoardProfile& currentProfile, QWidget* parent = nullptr);
    ~ProjectSettingsDialog() override = default;

    BoardProfile selectedProfile() const { return m_profile; }
    QString projectName() const;
    QString projectVersion() const;
    QString projectDescription() const;
    int selectedOptLevel() const;
    int scanRateHz() const;
    int safetyMarginPct() const;

    QTableWidget* registersTable() const { return m_registersTable; }
    QTableWidget* tagsTable() const { return m_tagsTable; }
    QTableWidget* variablesTable() const { return m_variablesTable; }
    QTableWidget* analogOutputsTable() const { return m_analogOutputsTable; }
    QTableWidget* analogInputsTable() const { return m_analogsTable; }
    QTreeWidget* categoryTree() const { return m_categoryTree; }
    QStackedWidget* stackedWidget() const { return m_stackedWidget; }
    QLineEdit* filterEdit() const { return m_filterEdit; }
    QTabWidget* mainTabWidget() const { return m_tabWidget; }
    QTableWidget* eventRecorderRegistersTable(int level) const { return (level >= 0 && level < 3) ? m_levelRegistersTable[level] : nullptr; }
    QTableWidget* eventRecorderTriggerTable() const { return m_eventRecTriggerTable; }
    QTableWidget* serRegistersTable() const { return m_serRegistersTable; }

    void accept() override;

protected:
    void showEvent(QShowEvent* event) override;

public slots:
    void onAddVariableClicked();
    void onRemoveVariableClicked();
    void onApplyClicked();
    void onRestoreDefaultsClicked();

signals:
    void queryLiveBoardRequested();

private slots:
    void onCategoryTreeItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void onFilterTextChanged(const QString& text);
    void onBoardComboChanged(int index);
    void onLoadProfileClicked();
    void onSaveProfileClicked();
    void onQueryLiveClicked();
    void onAddCustomNodeClicked();
    void onEditCustomNodeClicked();
    void onRemoveCustomNodeClicked();
    void onImportCustomNodesClicked();
    void onExportCustomNodesClicked();
    void onKeygenClicked();
    void updateMultiRatePreview();

private:
    void setupUI();
    void updateSpecsPreview();
    void populateInputsTable();
    void populateOutputsTable();
    void populateAnalogsTable();
    void populateAnalogOutputsTable();
    void populateRegistersTable();
    void populateVariablesTable();
    void populateTagsTable();
    void populateCustomNodesTable();
    void setupEventRecorderTab();
    void populateEventRecorderSettings();
    void savePinSettings();
    void saveRegisterSettings();
    void saveVariableSettings();
    void saveEventRecorderSettings();
    void updateNvramBudgetPreview();

    ProjectModel* m_projectModel;
    BoardProfile m_profile;

    QSplitter* m_splitter;
    QLineEdit* m_filterEdit;
    QTreeWidget* m_categoryTree;
    QLabel* m_pageTitleLabel;
    QStackedWidget* m_stackedWidget;
    QTabWidget* m_tabWidget;

    // Project Metadata controls
    QLineEdit* m_nameEdit;
    QLineEdit* m_versionEdit;
    QLineEdit* m_descEdit;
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

    // Target Board controls
    QComboBox* m_boardCombo;
    QPushButton* m_loadBtn;
    QPushButton* m_saveBtn;
    QPushButton* m_queryLiveBtn;

    // Specs preview labels
    QLabel* m_archLabel;
    QLabel* m_timingCostLabel;
    QLabel* m_dinLabel;
    QLabel* m_doutLabel;
    QLabel* m_ainLabel;
    QLabel* m_registersLabel;
    QLabel* m_timersLabel;
    QLabel* m_slotLabel;
    QLabel* m_featuresLabel;

    // Circuit Designer Pin Tables
    QTableWidget* m_inputsTable;
    QTableWidget* m_outputsTable;
    QTableWidget* m_analogsTable;
    QTableWidget* m_analogOutputsTable;
    QTableWidget* m_registersTable;
    QTableWidget* m_variablesTable;
    QTableWidget* m_tagsTable;
    QTableWidget* m_customNodesTable;

    // Event Recorder & SER controls
    QWidget* m_eventRecTab;
    QCheckBox* m_eventRecEnableCheck;
    QLabel* m_eventRecTriggerStatusLabel;
    QTableWidget* m_eventRecTriggerTable;
    QCheckBox* m_levelEnableCheck[3];
    QSpinBox* m_levelRateDivSpin[3];
    QSpinBox* m_levelLengthSpin[3];
    QSpinBox* m_levelPreTriggerSpin[3];
    QTableWidget* m_levelRegistersTable[3];
    QLabel* m_nvramBudgetLabel;

    QCheckBox* m_serEnableCheck;
    QSpinBox* m_serCapacitySpin;
    QTableWidget* m_serRegistersTable;
};
