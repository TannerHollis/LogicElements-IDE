#include "stdafx.h"
#include "VariablePanel.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableEvaluator.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QApplication>
#include <QtGui/QClipboard>
#include <QtCore/QUuid>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>

// ============================================================================
//  VariablePanel
// ============================================================================

VariablePanel::VariablePanel(QWidget* parent)
    : QWidget(parent)
    , m_mainLayout(nullptr)
    , m_toolbarLayout(nullptr)
    , m_searchEdit(nullptr)
    , m_addButton(nullptr)
    , m_deleteButton(nullptr)
    , m_importButton(nullptr)
    , m_exportButton(nullptr)
    , m_tableWidget(nullptr)
    , m_isPopulating(false)
    , m_refreshTimer(new QTimer(this))
{
    m_refreshTimer->setSingleShot(true);
    connect(m_refreshTimer, &QTimer::timeout, this, &VariablePanel::refreshVariables);
    setupUI();
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this]() {
        refreshVariables();
    });
    refreshVariables();
}

void VariablePanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateButtonDisplayMode(event->size().width());
}

void VariablePanel::updateButtonDisplayMode(int width)
{
    // Threshold where button text becomes crowded:
    // When 5 buttons are visible (in module context), threshold is 360px;
    // When 4 buttons are visible (in circuit context), threshold is 320px.
    int threshold = (m_addParamButton && m_addParamButton->isVisible()) ? 360 : 320;
    bool iconOnly = (width < threshold);

    const auto label = [iconOnly](QPushButton* button, const QString& text, const QString& shortTip, const QString& tip) {
        button->setText(iconOnly ? QString() : " " + text);
        button->setToolTip(iconOnly ? shortTip : tip);
    };
    label(m_addButton, "Add Var", "Add variable", "Add a new variable row");
    label(m_addParamButton, "Add Param", "Add parameter", "Add a module parameter (configurable per module instance)");
    label(m_deleteButton, "Delete", "Delete variable", "Delete selected variable row");
    label(m_importButton, "Import...", "Import variables", "Import variables from file");
    label(m_exportButton, "Export...", "Export variables", "Export variables to file");
}

void VariablePanel::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setContentsMargins(4, 4, 4, 4);
    m_mainLayout->setSpacing(4);

    // Two rows, because the dock is narrow
    m_toolbarLayout = new QVBoxLayout();
    m_toolbarLayout->setContentsMargins(0, 0, 0, 0);
    m_toolbarLayout->setSpacing(4);
    m_toolbarLayout->addLayout(makeFilterRow());
    m_toolbarLayout->addLayout(makeButtonRow());
    m_mainLayout->addLayout(m_toolbarLayout);

    // --- Spreadsheet Grid ----------------------------------------------------
    m_tableWidget = new VariableTableWidget(this);
    m_mainLayout->addWidget(m_tableWidget, 1);

    connect(m_tableWidget, &QTableWidget::cellChanged, this, &VariablePanel::onCellChanged);
    connect(m_tableWidget, &QTableWidget::currentCellChanged, this, &VariablePanel::onCurrentCellChanged);
    connect(m_tableWidget, &QTableWidget::cellDoubleClicked, this, &VariablePanel::onTableDoubleClicked);
    connect(m_tableWidget, &VariableTableWidget::cellNavigationRequested, this, [this](int row, int col) {
        onAddVariable();
        if (row < m_tableWidget->rowCount()) {
            m_tableWidget->setCurrentCell(row, col);
            m_tableWidget->edit(m_tableWidget->currentIndex());
        }
    });
    connect(m_tableWidget, &VariableTableWidget::deleteSelectedRequested, this, &VariablePanel::onDeleteVariable);

    // Connect VariableManager updates
    VariableManager* vm = VariableManager::instance();
    if (vm) {
        connect(vm, &VariableManager::variableRegistered, this, [this](VariableDefinition*) {
            if (!m_isPopulating) m_refreshTimer->start(0);
        });
        connect(vm, &VariableManager::variableUnregistered, this, [this](const QString&) {
            if (!m_isPopulating) m_refreshTimer->start(0);
        });
    }

    updateButtonDisplayMode(width());
}

QHBoxLayout* VariablePanel::makeFilterRow()
{
    QHBoxLayout* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);

    m_scopeCombo = new QComboBox(this);
    m_scopeCombo->addItem("Auto Scope", 0);
    m_scopeCombo->addItem("Project Scope", 1);
    m_scopeCombo->addItem("Circuit Scope", 2);
    m_scopeCombo->addItem("Module Scope", 3);
    m_scopeCombo->addItem("All Scopes", 4);
    m_scopeCombo->setToolTip("Filter variables by scope (Auto matches current circuit or module tab)");
    m_scopeCombo->setMinimumWidth(110);
    connect(m_scopeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VariablePanel::onScopeFilterChanged);
    row->addWidget(m_scopeCombo);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Search variables or formulas...");
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(themedIcon("search"), QLineEdit::LeadingPosition);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &VariablePanel::onSearchTextChanged);
    row->addWidget(m_searchEdit, 1);
    return row;
}

QHBoxLayout* VariablePanel::makeButtonRow()
{
    QHBoxLayout* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(3);

    // updateButtonDisplayMode() gives them their text and tooltip
    const auto addButton = [this, row](const QString& icon, void (VariablePanel::*clicked)()) {
        auto* button = new QPushButton(themedIcon(icon), QString(), this);
        button->setIconSize(QSize(13, 13));
        connect(button, &QPushButton::clicked, this, clicked);
        row->addWidget(button);
        return button;
    };
    m_addButton = addButton("var_add", &VariablePanel::onAddVariable);
    m_addParamButton = addButton("param_add", &VariablePanel::onAddParameter);
    m_addParamButton->setVisible(false);
    m_deleteButton = addButton("delete", &VariablePanel::onDeleteVariable);
    m_importButton = addButton("import", &VariablePanel::onImportVariables);
    m_exportButton = addButton("export_action", &VariablePanel::onExportVariables);
    return row;
}

void VariablePanel::setActiveContext(const QString& circuitName, const QString& moduleId, const QString& moduleName)
{
    m_activeCircuit = circuitName;
    m_activeModuleId = moduleId;
    m_activeModuleName = moduleName;

    if (m_addParamButton) {
        m_addParamButton->setVisible(!m_activeModuleId.isEmpty());
        updateButtonDisplayMode(width());
    }

    if (VariableManager::instance()) {
        VariableManager::instance()->setActiveContext(circuitName, moduleId);
    }

    if (m_scopeCombo) {
        // Update labels in combo box to reflect current context
        QString autoLabel;
        if (!m_activeModuleName.isEmpty()) {
            autoLabel = QString("Auto (%1)").arg(m_activeModuleName);
        } else if (!m_activeCircuit.isEmpty()) {
            autoLabel = QString("Auto (%1)").arg(m_activeCircuit);
        } else {
            autoLabel = "Auto Scope";
        }
        m_scopeCombo->setItemText(0, autoLabel);

        QString circuitLabel = !m_activeCircuit.isEmpty() ? QString("Circuit (%1)").arg(m_activeCircuit) : "Circuit Scope";
        m_scopeCombo->setItemText(2, circuitLabel);

        QString modLabel = !m_activeModuleName.isEmpty() ? QString("Module (%1)").arg(m_activeModuleName) : "Module Scope";
        m_scopeCombo->setItemText(3, modLabel);
    }

    refreshVariables();
}

void VariablePanel::onScopeFilterChanged(int /*index*/)
{
    refreshVariables();
}

bool VariablePanel::isVariableEditable(const VariableDefinition* vd) const
{
    return vd != nullptr;
}

// ---------------------------------------------------------------------------
// Note: populateTable(), refreshVariables(), updateRowResults(), and getVariableForRow()
// are implemented in VariablePanel_Table.cpp.
// Note: Cell editing, variable addition/deletion, search filtering, and table actions are in VariablePanel_Actions.cpp.
// Note: Variable import & export (JSON, TSV, CSV) are implemented in VariablePanel_ImportExport.cpp.
