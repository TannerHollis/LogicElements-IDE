#pragma once

#include "../utils/LogLevel.h"
#include <QtWidgets/QComboBox>
#include <QtCore/QPointF>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtWidgets/QWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtGui/QKeyEvent>
#include <QtGui/QResizeEvent>
#include <QtCore/QPointer>

class VariableDefinition;
struct VariableEvalResult;
class VariableManager;

#include "VariableTableWidget.h"

// ---------------------------------------------------------------------------
// VariablePanel — Excel-like spreadsheet editor for compiler variables
// ---------------------------------------------------------------------------
class VariablePanel : public QWidget
{
    Q_OBJECT

public:
    /** Shows the variables of one project, as long as it is there */
    explicit VariablePanel(VariableManager* variables, QWidget* parent = nullptr);
    ~VariablePanel() override = default;

    void refreshVariables();
    void setActiveContext(const QString& circuitName, const QString& moduleId = QString(), const QString& moduleName = QString());

    // Public API
    QTableWidget* tableWidget()    const { return m_tableWidget; }
    QLineEdit*    searchEdit()     const { return m_searchEdit; }
    QPushButton*  addButton()      const { return m_addButton; }
    QPushButton*  addParamButton() const { return m_addParamButton; }
    QPushButton*  deleteButton()   const { return m_deleteButton; }
    QComboBox*    scopeCombo()     const { return m_scopeCombo; }

    QString activeCircuit()    const { return m_activeCircuit; }
    QString activeModuleId()   const { return m_activeModuleId; }
    QString activeModuleName() const { return m_activeModuleName; }
    bool isVariableEditable(const VariableDefinition* vd) const;

    QSize sizeHint()        const override { return QSize(340, 600); }
    QSize minimumSizeHint() const override { return QSize(180, 100); }

protected:
    void resizeEvent(QResizeEvent* event) override;

public slots:
    void onAddVariable();
    void onAddParameter();
    void onDeleteVariable();
    void onTableDoubleClicked(int row, int col);

signals:
    void variableEditRequested(VariableDefinition* variable);
    void variableInstanceRequested(VariableDefinition* variable, const QPointF& position);
    void logMessageRequested(const QString& message, LogLevel level);

private slots:
    void onCellChanged(int row, int col);
    void onCurrentCellChanged(int currentRow, int currentColumn, int previousRow, int previousColumn);
    void onSearchTextChanged(const QString& text);
    void onScopeFilterChanged(int index);
    void onImportVariables();
    void onExportVariables();

private:
    void setupUI();
    QHBoxLayout* makeFilterRow();
    QHBoxLayout* makeButtonRow();
    void populateTable();
    /// The variables that the scope filter lets through
    QList<VariableDefinition*> variablesInScope() const;
    void fillRow(int row, VariableDefinition* vd, const VariableEvalResult& result);
    QComboBox* makeTypeCombo(VariableDefinition* vd);
    /// Shows the value of a formula, or what is wrong with it, which goes to the log too
    void showResult(QTableWidgetItem* item, const VariableDefinition& vd, const VariableEvalResult& result);
    void updateRowResults();
    void updateButtonDisplayMode(int width);
    VariableDefinition* getVariableForRow(int row) const;

    QPointer<VariableManager> m_variables;
    QVBoxLayout*         m_mainLayout;
    QVBoxLayout*         m_toolbarLayout;

    QComboBox*           m_scopeCombo;
    QLineEdit*           m_searchEdit;
    QPushButton*         m_addButton;
    QPushButton*         m_addParamButton;
    QPushButton*         m_deleteButton;
    QPushButton*         m_importButton;
    QPushButton*         m_exportButton;

    VariableTableWidget* m_tableWidget;

    QString              m_activeCircuit;
    QString              m_activeModuleId;
    QString              m_activeModuleName;

    bool                 m_isPopulating;
    QTimer*              m_refreshTimer; // once for many variables that come together
};
