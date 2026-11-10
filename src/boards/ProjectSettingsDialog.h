#pragma once

#include "../Common.h"
#include "BoardProfile.h"
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QSplitter>

class ProjectModel;
class GeneralSettingsPage;
class TargetBoardPage;
class DigitalInputsPage;
class DigitalOutputsPage;
class AnalogIoPage;
class RegistersPage;
class VariablesPage;
class TagsPage;
class CustomNodesPage;
class EventRecorderPage;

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

    QTableWidget* registersTable() const;
    QTableWidget* tagsTable() const;
    QTableWidget* variablesTable() const;
    QTableWidget* analogOutputsTable() const;
    QTableWidget* analogInputsTable() const;
    QTreeWidget* categoryTree() const { return m_categoryTree; }
    QStackedWidget* stackedWidget() const { return m_stackedWidget; }
    QLineEdit* filterEdit() const { return m_filterEdit; }
    QTabWidget* mainTabWidget() const;
    QTableWidget* eventRecorderRegistersTable(int level) const;
    QTableWidget* eventRecorderTriggerTable() const;
    QTableWidget* serRegistersTable() const;

    void accept() override;

protected:
    void showEvent(QShowEvent* event) override;

public slots:
    void onAddVariableClicked();
    void onRemoveVariableClicked();
    void onApplyClicked();
    void onRestoreDefaultsClicked();
    void onBoardComboChanged(int index);

signals:
    void queryLiveBoardRequested();

private slots:
    void onCategoryTreeItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void onFilterTextChanged(const QString& text);
    void onLoadProfileClicked();
    void onSaveProfileClicked();
    void onQueryLiveClicked();
    void onAddCustomNodeClicked();
    void onEditCustomNodeClicked();
    void onRemoveCustomNodeClicked();
    void onImportCustomNodesClicked();
    void onExportCustomNodesClicked();

private:
    void setupUI();
    void populateAllPages();
    void saveAllPages();

    ProjectModel* m_projectModel;
    BoardProfile m_profile;

    QSplitter* m_splitter;
    QLineEdit* m_filterEdit;
    QTreeWidget* m_categoryTree;
    QLabel* m_pageTitleLabel;
    QStackedWidget* m_stackedWidget;

    GeneralSettingsPage* m_generalPage;
    TargetBoardPage* m_targetBoardPage;
    DigitalInputsPage* m_digitalInputsPage;
    DigitalOutputsPage* m_digitalOutputsPage;
    AnalogIoPage* m_analogIoPage;
    RegistersPage* m_registersPage;
    VariablesPage* m_variablesPage;
    TagsPage* m_tagsPage;
    CustomNodesPage* m_customNodesPage;
    EventRecorderPage* m_eventRecorderPage;
};
