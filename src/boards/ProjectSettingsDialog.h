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
class PinPage;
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
    /// The names and times that the project gives to pins, including pins that only its former board has
    QMap<QString, QString> nameOverrides() const;
    QMap<QString, int> debounceOverrides() const;
    QTableWidget* pinTable(PinKind kind) const;
    QString projectName() const;
    QString projectVersion() const;
    QString projectDescription() const;
    int selectedOptLevel() const;
    int scanRateHz() const;
    int safetyMarginPct() const;

    QTableWidget* registersTable() const;
    QTableWidget* tagsTable() const;
    QTableWidget* variablesTable() const;
    QTreeWidget* categoryTree() const { return m_categoryTree; }
    QStackedWidget* stackedWidget() const { return m_stackedWidget; }
    QLineEdit* filterEdit() const { return m_filterEdit; }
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
    void savePinPages();
    /// Change to another board. The names that the project gives to pins stay.
    void useBoard(const BoardProfile& board);

    ProjectModel* m_projectModel;
    BoardProfile m_profile;
    QMap<QString, QString> m_otherNames; // for pins that this board doesn't have
    QMap<QString, int> m_otherDebounces;

    QSplitter* m_splitter;
    QLineEdit* m_filterEdit;
    QTreeWidget* m_categoryTree;
    QLabel* m_pageTitleLabel;
    QStackedWidget* m_stackedWidget;

    GeneralSettingsPage* m_generalPage;
    TargetBoardPage* m_targetBoardPage;
    QList<PinPage*> m_pinPages; // in the order of PinKind
    RegistersPage* m_registersPage;
    VariablesPage* m_variablesPage;
    TagsPage* m_tagsPage;
    CustomNodesPage* m_customNodesPage;
    EventRecorderPage* m_eventRecorderPage;
};
