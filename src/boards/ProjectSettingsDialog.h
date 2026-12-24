#pragma once

#include "BoardChange.h"
#include <functional>

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtGui/QShowEvent>
#include <QtCore/QString>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QWidget>
#include "BoardProfile.h"
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QSplitter>

class ProjectModel;
class QHBoxLayout;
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
    /** The board on the Target Hardware page isn't the one that the project had. */
    bool boardChanged() const;
    /** What changing to the selected board means for this project */
    const BoardChange& boardChange() const { return m_change; }
    /** Works out what a board change means for the circuit. Without it, only the boards are compared. */
    void setReviewer(std::function<BoardChange(const BoardProfile&)> reviewer);
    /** Offers a board from the cable or a file, selected, for the user to review and apply */
    void proposeBoard(const BoardProfile& board, const QString& kind);
    /** The board that is connected, or none */
    void setLiveBoard(const BoardProfile& board);
    void setBoardConnected(bool connected);
    void showTargetHardware();
    TargetBoardPage* targetBoardPage() const { return m_targetBoardPage; }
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
    /// The pages, in their order
    enum class Page { General, TargetBoard, DigitalInputs, DigitalOutputs, AnalogInputs, AnalogOutputs, Registers, Variables, Tags, CustomNodes, EventRecorder };

    void setupUI();
    QWidget* makeCategoryPane();
    QWidget* makePagePane();
    void addPages();
    void fillCategoryTree();
    QHBoxLayout* makeButtonRow();
    void connectPages();
    void populateAllPages();
    void saveAllPages();
    void savePinPages();
    /// Change to another board. The names that the project gives to pins stay.
    void useBoard(const BoardProfile& board);
    void updateReview();
    bool confirmBoardChange();

    ProjectModel* m_projectModel;
    BoardProfile m_profile;
    BoardProfile m_projectBoard; // what the project had when the dialog opened
    BoardProfile m_liveBoard;
    BoardProfile m_fileBoard;
    BoardChange m_change;
    bool m_switched = false; // the user picked a board on the Target Hardware page
    std::function<BoardChange(const BoardProfile&)> m_reviewer;
    QTreeWidgetItem* m_targetItem = nullptr;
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
