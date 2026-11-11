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
{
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

    if (m_addButton) {
        m_addButton->setText(iconOnly ? QString() : " Add Var");
        m_addButton->setToolTip(iconOnly ? "Add variable" : "Add a new variable row");
    }
    if (m_addParamButton) {
        m_addParamButton->setText(iconOnly ? QString() : " Add Param");
        m_addParamButton->setToolTip(iconOnly ? "Add parameter" : "Add a module parameter (configurable per module instance)");
    }
    if (m_deleteButton) {
        m_deleteButton->setText(iconOnly ? QString() : " Delete");
        m_deleteButton->setToolTip(iconOnly ? "Delete variable" : "Delete selected variable row");
    }
    if (m_importButton) {
        m_importButton->setText(iconOnly ? QString() : " Import...");
        m_importButton->setToolTip(iconOnly ? "Import variables" : "Import variables from file");
    }
    if (m_exportButton) {
        m_exportButton->setText(iconOnly ? QString() : " Export...");
        m_exportButton->setToolTip(iconOnly ? "Export variables" : "Export variables to file");
    }
}

void VariablePanel::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setContentsMargins(4, 4, 4, 4);
    m_mainLayout->setSpacing(4);

    // --- Toolbar (2-Row Layout to prevent horizontal cramping in dock) --------
    m_toolbarLayout = new QVBoxLayout();
    m_toolbarLayout->setContentsMargins(0, 0, 0, 0);
    m_toolbarLayout->setSpacing(4);

    // Row 1: Scope filter & Search bar
    QHBoxLayout* row1 = new QHBoxLayout();
    row1->setContentsMargins(0, 0, 0, 0);
    row1->setSpacing(4);

    m_scopeCombo = new QComboBox(this);
    m_scopeCombo->addItem("Auto Scope", 0);
    m_scopeCombo->addItem("Project Scope", 1);
    m_scopeCombo->addItem("Circuit Scope", 2);
    m_scopeCombo->addItem("Module Scope", 3);
    m_scopeCombo->addItem("All Scopes", 4);
    m_scopeCombo->setToolTip("Filter variables by scope (Auto matches current circuit or module tab)");
    m_scopeCombo->setMinimumWidth(110);
    connect(m_scopeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VariablePanel::onScopeFilterChanged);
    row1->addWidget(m_scopeCombo);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Search variables or formulas...");
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(QIcon(":/LogicElementsUI/resources/icons/search.svg"), QLineEdit::LeadingPosition);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &VariablePanel::onSearchTextChanged);
    row1->addWidget(m_searchEdit, 1);
    m_toolbarLayout->addLayout(row1);

    // Row 2: Action buttons with modern icons
    QHBoxLayout* row2 = new QHBoxLayout();
    row2->setContentsMargins(0, 0, 0, 0);
    row2->setSpacing(3);

    m_addButton = new QPushButton(QIcon(":/LogicElementsUI/resources/icons/var_add.svg"), " Add Var", this);
    m_addButton->setIconSize(QSize(13, 13));
    m_addButton->setToolTip("Add a new variable row");
    connect(m_addButton, &QPushButton::clicked, this, &VariablePanel::onAddVariable);
    row2->addWidget(m_addButton);

    m_addParamButton = new QPushButton(QIcon(":/LogicElementsUI/resources/icons/param_add.svg"), " Add Param", this);
    m_addParamButton->setIconSize(QSize(13, 13));
    m_addParamButton->setToolTip("Add a module parameter (configurable per module instance)");
    m_addParamButton->setVisible(false);
    connect(m_addParamButton, &QPushButton::clicked, this, &VariablePanel::onAddParameter);
    row2->addWidget(m_addParamButton);

    m_deleteButton = new QPushButton(QIcon(":/LogicElementsUI/resources/icons/delete.svg"), " Delete", this);
    m_deleteButton->setIconSize(QSize(13, 13));
    m_deleteButton->setToolTip("Delete selected variable row");
    connect(m_deleteButton, &QPushButton::clicked, this, &VariablePanel::onDeleteVariable);
    row2->addWidget(m_deleteButton);

    m_importButton = new QPushButton(QIcon(":/LogicElementsUI/resources/icons/import.svg"), " Import...", this);
    m_importButton->setIconSize(QSize(13, 13));
    connect(m_importButton, &QPushButton::clicked, this, &VariablePanel::onImportVariables);
    row2->addWidget(m_importButton);

    m_exportButton = new QPushButton(QIcon(":/LogicElementsUI/resources/icons/export_action.svg"), " Export...", this);
    m_exportButton->setIconSize(QSize(13, 13));
    connect(m_exportButton, &QPushButton::clicked, this, &VariablePanel::onExportVariables);
    row2->addWidget(m_exportButton);
    m_toolbarLayout->addLayout(row2);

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
            if (!m_isPopulating) refreshVariables();
        });
        connect(vm, &VariableManager::variableUnregistered, this, [this](const QString&) {
            if (!m_isPopulating) refreshVariables();
        });
    }

    updateButtonDisplayMode(width());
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
