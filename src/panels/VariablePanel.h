#pragma once

#include "../Common.h"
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

class VariableDefinition;

// ---------------------------------------------------------------------------
// VariableTableWidget — Excel-like spreadsheet table for variables
// ---------------------------------------------------------------------------
class VariableTableWidget : public QTableWidget
{
    Q_OBJECT
public:
    explicit VariableTableWidget(QWidget* parent = nullptr);

    // Excel-style clipboard TSV support
    void copyToClipboard();
    void pasteFromClipboard();

signals:
    void cellNavigationRequested(int row, int col);
    void deleteSelectedRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

// ---------------------------------------------------------------------------
// Lightweight stub for backward compatibility
// ---------------------------------------------------------------------------
class VariableCard : public QObject
{
    Q_OBJECT
public:
    explicit VariableCard(VariableDefinition* v, QObject* parent = nullptr)
        : QObject(parent), m_var(v) {}
    VariableDefinition* variable() const { return m_var; }
private:
    VariableDefinition* m_var;
};

// ---------------------------------------------------------------------------
// VariablePanel — Excel-like spreadsheet editor for compiler variables
// ---------------------------------------------------------------------------
class VariablePanel : public QWidget
{
    Q_OBJECT

public:
    explicit VariablePanel(QWidget* parent = nullptr);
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
    void populateTable();
    void updateRowResults();
    void updateButtonDisplayMode(int width);
    VariableDefinition* getVariableForRow(int row) const;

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
};
