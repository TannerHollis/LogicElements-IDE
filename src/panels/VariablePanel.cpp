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
//  VariableTableWidget
// ============================================================================

VariableTableWidget::VariableTableWidget(QWidget* parent)
    : QTableWidget(parent)
{
    setColumnCount(5);
    setHorizontalHeaderLabels(QStringList() << "Name" << "Type" << "Expression / Value" << "Result" << "Description");

    verticalHeader()->setVisible(false);
    verticalHeader()->setDefaultSectionSize(26);

    horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(1, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(3, QHeaderView::Interactive);
    horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);

    setColumnWidth(0, 68);  // Name
    setColumnWidth(1, 62);  // Type
    // Col 2 (Expression / Value) stretches dynamically
    setColumnWidth(3, 62);  // Result is compact (gives room to other columns)
    // Col 4 (Description) stretches dynamically

    setShowGrid(true);
    setGridStyle(Qt::SolidLine);
    setAlternatingRowColors(false);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setSelectionBehavior(QAbstractItemView::SelectItems);
    setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
}

void VariableTableWidget::copyToClipboard()
{
    QItemSelectionModel* selModel = selectionModel();
    if (!selModel || !selModel->hasSelection()) return;

    QModelIndexList selected = selModel->selectedIndexes();
    if (selected.isEmpty()) return;

    int minRow = selected.first().row();
    int maxRow = selected.first().row();
    int minCol = selected.first().column();
    int maxCol = selected.first().column();

    for (const QModelIndex& idx : selected) {
        if (idx.row() < minRow) minRow = idx.row();
        if (idx.row() > maxRow) maxRow = idx.row();
        if (idx.column() < minCol) minCol = idx.column();
        if (idx.column() > maxCol) maxCol = idx.column();
    }

    QString tsv;
    for (int r = minRow; r <= maxRow; ++r) {
        QStringList rowCells;
        for (int c = minCol; c <= maxCol; ++c) {
            if (c == 1) {
                QComboBox* cb = qobject_cast<QComboBox*>(cellWidget(r, 1));
                rowCells.append(cb ? cb->currentText() : QString());
            } else {
                QTableWidgetItem* it = item(r, c);
                rowCells.append(it ? it->text() : QString());
            }
        }
        tsv.append(rowCells.join("\t") + "\n");
    }

    QApplication::clipboard()->setText(tsv);
}

void VariableTableWidget::pasteFromClipboard()
{
    QString text = QApplication::clipboard()->text();
    if (text.isEmpty()) return;

    int startRow = currentRow();
    int startCol = currentColumn();
    if (startRow < 0) startRow = 0;
    if (startCol < 0) startCol = 0;

    QStringList lines = text.split(QRegularExpression("[\r\n]+"), Qt::SkipEmptyParts);
    if (lines.isEmpty()) return;

    for (int r = 0; r < lines.size(); ++r) {
        int targetRow = startRow + r;
        if (targetRow >= rowCount()) {
            emit cellNavigationRequested(targetRow, 0); // trigger add row
        }
        QStringList cells = lines[r].split('\t');
        for (int c = 0; c < cells.size(); ++c) {
            int targetCol = startCol + c;
            if (targetCol >= columnCount()) break;
            if (targetCol == 1) {
                // Type column: update combo box if match
                QComboBox* cb = qobject_cast<QComboBox*>(cellWidget(targetRow, 1));
                if (cb) {
                    int idx = cb->findText(cells[c].trimmed(), Qt::MatchFixedString | Qt::MatchCaseSensitive);
                    if (idx >= 0) cb->setCurrentIndex(idx);
                }
                continue;
            }
            if (targetCol == 3) continue; // Result column is auto-calculated

            QTableWidgetItem* it = item(targetRow, targetCol);
            if (it && !(it->flags() & Qt::ItemIsEditable)) continue;

            if (!it) {
                it = new QTableWidgetItem();
                setItem(targetRow, targetCol, it);
            }
            it->setText(cells[c].trimmed());
        }
    }
}

void VariableTableWidget::keyPressEvent(QKeyEvent* event)
{
    // If a cell is actively being edited, let the editor delegate process the key cleanly (Enter commits, Esc cancels, typing works)
    if (state() == QAbstractItemView::EditingState) {
        QTableWidget::keyPressEvent(event);
        return;
    }

    if (event->matches(QKeySequence::Copy)) {
        copyToClipboard();
        event->accept();
        return;
    }

    if (event->matches(QKeySequence::Paste)) {
        pasteFromClipboard();
        event->accept();
        return;
    }

    int curRow = currentRow();
    int curCol = currentColumn();

    // Excel Enter key: move down (or append row at end)
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (event->modifiers() & Qt::ShiftModifier) {
            // Shift+Enter: move up
            if (curRow > 0) {
                setCurrentCell(curRow - 1, curCol);
            }
        } else {
            // Enter: move down
            if (curRow + 1 < rowCount()) {
                setCurrentCell(curRow + 1, curCol);
            } else {
                // If on last row, append a new row automatically (Excel data entry pattern)
                emit cellNavigationRequested(curRow + 1, curCol);
            }
        }
        event->accept();
        return;
    }

    // Excel Tab key: move right, wrapping to next row (skipping read-only Result col 3)
    if (event->key() == Qt::Key_Tab) {
        if (curCol < columnCount() - 1) {
            int nextCol = curCol + 1;
            if (nextCol == 3) nextCol = 4; // Skip read-only Result column
            setCurrentCell(curRow, nextCol);
        } else {
            // Wrap to first column of next row
            if (curRow + 1 < rowCount()) {
                setCurrentCell(curRow + 1, 0);
            } else {
                emit cellNavigationRequested(curRow + 1, 0);
            }
        }
        event->accept();
        return;
    }

    // Excel Shift+Tab: move left (skipping read-only Result col 3)
    if (event->key() == Qt::Key_Backtab) {
        if (curCol > 0) {
            int prevCol = curCol - 1;
            if (prevCol == 3) prevCol = 2; // Skip read-only Result column
            setCurrentCell(curRow, prevCol);
        } else if (curRow > 0) {
            setCurrentCell(curRow - 1, columnCount() - 1);
        }
        event->accept();
        return;
    }

    // Delete key: clear cell contents or delete row
    if (event->key() == Qt::Key_Delete) {
        QModelIndexList selected = selectionModel()->selectedIndexes();
        if (!selected.isEmpty()) {
            bool allColsSelectedInRow = true;
            for (int c = 0; c < columnCount(); ++c) {
                if (!selectionModel()->isSelected(model()->index(curRow, c))) {
                    allColsSelectedInRow = false;
                    break;
                }
            }
            if (allColsSelectedInRow && selected.size() >= columnCount()) {
                emit deleteSelectedRequested();
                event->accept();
                return;
            }

            for (const QModelIndex& idx : selected) {
                if (idx.column() != 1 && idx.column() != 3) { // Skip Type combo and Result column
                    QTableWidgetItem* it = item(idx.row(), idx.column());
                    if (it && (it->flags() & Qt::ItemIsEditable)) {
                        it->setText("");
                    }
                }
            }
            event->accept();
            return;
        }
    }

    // F2: edit current cell
    if (event->key() == Qt::Key_F2) {
        if (curRow >= 0 && curCol >= 0 && curCol != 1 && curCol != 3) {
            edit(currentIndex());
            event->accept();
            return;
        }
    }

    QTableWidget::keyPressEvent(event);
}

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
VariableDefinition* VariablePanel::getVariableForRow(int row) const
{
    if (!m_tableWidget || row < 0 || row >= m_tableWidget->rowCount()) return nullptr;
    QTableWidgetItem* varItem = m_tableWidget->item(row, 0);
    if (!varItem) return nullptr;
    QString varId = varItem->data(Qt::UserRole).toString();
    return VariableManager::instance() ? VariableManager::instance()->getVariable(varId) : nullptr;
}

void VariablePanel::populateTable()
{
    m_isPopulating = true;
    m_tableWidget->setRowCount(0);

    VariableManager* vm = VariableManager::instance();
    if (!vm) {
        m_isPopulating = false;
        return;
    }

    int scopeFilter = m_scopeCombo ? m_scopeCombo->currentIndex() : 0;
    QList<VariableDefinition*> vars;

    switch (scopeFilter) {
    case 0: // Auto Scope (Project + Active Circuit or Module)
        vars = vm->getVisibleVariables(m_activeCircuit, m_activeModuleId);
        break;
    case 1: // Project Scope
        vars = vm->getVariablesForScope(VariableScope::Project);
        break;
    case 2: // Circuit Scope
        vars = vm->getVariablesForScope(VariableScope::Circuit, m_activeCircuit);
        break;
    case 3: { // Module Scope (Module + ModuleParameter)
        vars = vm->getVariablesForScope(VariableScope::Module, m_activeModuleId);
        vars.append(vm->getVariablesForScope(VariableScope::ModuleParameter, m_activeModuleId));
        break;
    }
    case 4: // All Scopes
    default:
        vars = vm->getAllVariables();
        break;
    }

    // Sort hierarchically: Project -> Circuit -> Parameters (ModuleParameter) -> Module variables
    // Within each scope group, sort topologically by dependency (A before B if B depends on A),
    // and preserve stable insertion order for independent variables so additions append to bottom.
    auto scopeRank = [](VariableScope s) -> int {
        switch (s) {
            case VariableScope::Project:         return 0;
            case VariableScope::Circuit:         return 1;
            case VariableScope::ModuleParameter: return 2;
            case VariableScope::Module:          return 3;
            default:                             return 4;
        }
    };

    QVector<QList<VariableDefinition*>> buckets(5);
    for (VariableDefinition* vd : vars) {
        if (!vd) continue;
        int rank = scopeRank(vd->scope());
        buckets[rank].append(vd);
    }

    vars.clear();

    for (int b = 0; b < buckets.size(); ++b) {
        QList<VariableDefinition*>& bucket = buckets[b];
        if (bucket.isEmpty()) continue;

        const int n = bucket.size();
        QMap<QString, int> nameToIndex;
        for (int i = 0; i < n; ++i) {
            nameToIndex[bucket[i]->name().toLower()] = i;
        }

        // Build adjacency graph: dependents[p] contains all nodes in this bucket that depend on p
        QVector<QVector<int>> dependents(n);
        QVector<int> inDegree(n, 0);

        for (int i = 0; i < n; ++i) {
            QSet<QString> rawDeps = VariableEvaluator::extractDependencies(bucket[i]->defaultValue().toString());
            QSet<int> uniquePrereqs;
            for (const QString& d : rawDeps) {
                auto it = nameToIndex.find(d.toLower());
                if (it != nameToIndex.end() && it.value() != i) {
                    uniquePrereqs.insert(it.value());
                }
            }
            inDegree[i] = uniquePrereqs.size();
            for (int p : uniquePrereqs) {
                dependents[p].append(i);
            }
        }

        // Available items: in-degree == 0, kept sorted by original index to preserve insertion order
        std::vector<int> available;
        for (int i = 0; i < n; ++i) {
            if (inDegree[i] == 0) {
                available.push_back(i);
            }
        }

        QList<VariableDefinition*> sortedBucket;
        while (!available.empty()) {
            int u = available.front();
            available.erase(available.begin());
            sortedBucket.append(bucket[u]);

            for (int v : dependents[u]) {
                inDegree[v]--;
                if (inDegree[v] == 0) {
                    auto it = std::lower_bound(available.begin(), available.end(), v);
                    available.insert(it, v);
                }
            }
        }

        // Fallback for circular dependencies: append any remaining nodes in original order
        for (int i = 0; i < n; ++i) {
            if (inDegree[i] > 0) {
                sortedBucket.append(bucket[i]);
            }
        }

        vars.append(sortedBucket);
    }

    m_tableWidget->setRowCount(vars.size());

    // Evaluate all variables topologically
    QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    const auto& theme = ThemeManager::instance()->currentTheme();

    for (int r = 0; r < vars.size(); ++r) {
        VariableDefinition* vd = vars[r];
        if (!vd) continue;

        // Col 0: Variable Name (Editable)
        QTableWidgetItem* nameItem = new QTableWidgetItem(vd->name());
        nameItem->setData(Qt::UserRole, vd->variableId());
        nameItem->setFont(QFont("Consolas", 10, QFont::Bold));

        QString scopeTooltip = "[Project Scope]";
        if (vd->scope() == VariableScope::Circuit) {
            scopeTooltip = QString("[Circuit Scope: %1]").arg(vd->scopeTarget().isEmpty() ? "Current Circuit" : vd->scopeTarget());
        } else if (vd->scope() == VariableScope::Module) {
            scopeTooltip = QString("[Module Scope: %1]").arg(vd->scopeTarget());
        } else if (vd->scope() == VariableScope::ModuleParameter) {
            scopeTooltip = QString("[Module Parameter: %1]").arg(vd->scopeTarget());
        }

        nameItem->setForeground(theme.textPrimary);
        nameItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 0, nameItem);

        // Col 1: Data Type (ComboBox)
        QComboBox* typeCombo = new QComboBox(m_tableWidget);
        typeCombo->addItem("Bool", static_cast<int>(DataType::Boolean));
        typeCombo->addItem("Int", static_cast<int>(DataType::Integer));
        typeCombo->addItem("Float", static_cast<int>(DataType::Float));
        typeCombo->addItem("String", static_cast<int>(DataType::String));
        typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
        int typeIdx = typeCombo->findData(static_cast<int>(vd->dataType()));
        if (typeIdx >= 0) typeCombo->setCurrentIndex(typeIdx);
        connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, vd, typeCombo](int index) {
            if (!m_isPopulating && vd && index >= 0) {
                vd->setDataType(static_cast<DataType>(typeCombo->itemData(index).toInt()));
                VariableManager::instance()->scheduleSaveVariables();
                updateRowResults();
            }
        });
        m_tableWidget->setCellWidget(r, 1, typeCombo);

        // Col 2: Expression / Value (Editable scalar or formula e.g. "5.0", "Z_Line * 1.20")
        QString expr = vd->defaultValue().toString();
        QTableWidgetItem* exprItem = new QTableWidgetItem(expr);
        exprItem->setFont(QFont("Consolas", 10));
        exprItem->setForeground(theme.textPrimary);
        exprItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 2, exprItem);

        // Col 3: Result (Evaluated result e.g. "6", or "#ERR", non-editable auto-calculated)
        VariableEvalResult res = evalResults.value(vd->name());
        QTableWidgetItem* resultItem = new QTableWidgetItem();
        resultItem->setFont(QFont("Consolas", 10, QFont::Bold));
        resultItem->setFlags(resultItem->flags() & ~Qt::ItemIsEditable); // Non-editable Result column

        if (res.isValid) {
            QString display = res.displayResult.isEmpty() ? vd->currentValue().toString() : res.displayResult;
            resultItem->setText(display);
            resultItem->setForeground(theme.textPrimary);
            QString fullNum = QString::number(res.numericValue, 'g', 12);
            resultItem->setToolTip(QString("Evaluated: %1 (Full: %2)\nDouble-click to copy").arg(display, fullNum));
        } else {
            QString display = res.displayResult.isEmpty() ? "#ERR" : res.displayResult;
            if (display.startsWith("#ERR")) {
                display = "#ERR";
            }
            resultItem->setText(display);
            resultItem->setForeground(QColor("#f44336"));
            QString errorMsg = res.errorMessage.isEmpty() ? display : res.errorMessage;
            resultItem->setToolTip(errorMsg);
            emit logMessageRequested(QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg), LogLevel::Warning);
            qWarning() << QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg);
        }
        m_tableWidget->setItem(r, 3, resultItem);

        // Col 4: Description (Editable)
        QTableWidgetItem* descItem = new QTableWidgetItem(vd->description());
        descItem->setForeground(theme.textSecondary);
        descItem->setToolTip(scopeTooltip);
        m_tableWidget->setItem(r, 4, descItem);
    }

    m_isPopulating = false;

    // Apply search filter if active
    if (m_searchEdit && !m_searchEdit->text().isEmpty()) {
        onSearchTextChanged(m_searchEdit->text());
    }

    if (m_deleteButton) {
        m_deleteButton->setEnabled(m_tableWidget->currentRow() >= 0);
    }
}

void VariablePanel::refreshVariables()
{
    populateTable();
}

void VariablePanel::updateRowResults()
{
    VariableManager* vm = VariableManager::instance();
    if (!vm || !m_tableWidget) return;

    QMap<QString, VariableEvalResult> evalResults = vm->evaluateAllVariables();
    const auto& theme = ThemeManager::instance()->currentTheme();

    m_isPopulating = true;
    for (int r = 0; r < m_tableWidget->rowCount(); ++r) {
        VariableDefinition* vd = getVariableForRow(r);
        if (!vd) continue;

        VariableEvalResult res = evalResults.value(vd->name());
        QTableWidgetItem* resItem = m_tableWidget->item(r, 3);
        if (!resItem) {
            resItem = new QTableWidgetItem();
            resItem->setFont(QFont("Consolas", 10, QFont::Bold));
            resItem->setFlags(resItem->flags() & ~Qt::ItemIsEditable);
            m_tableWidget->setItem(r, 3, resItem);
        }

        if (res.isValid) {
            QString display = res.displayResult.isEmpty() ? vd->currentValue().toString() : res.displayResult;
            resItem->setText(display);
            resItem->setForeground(theme.textPrimary);
            QString fullNum = QString::number(res.numericValue, 'g', 12);
            resItem->setToolTip(QString("Evaluated: %1 (Full: %2)\nDouble-click to copy").arg(display, fullNum));
        } else {
            QString display = res.displayResult.isEmpty() ? "#ERR" : res.displayResult;
            if (display.startsWith("#ERR")) {
                display = "#ERR";
            }
            resItem->setText(display);
            resItem->setForeground(QColor("#f44336"));
            QString errorMsg = res.errorMessage.isEmpty() ? display : res.errorMessage;
            resItem->setToolTip(errorMsg);
            emit logMessageRequested(QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg), LogLevel::Warning);
            qWarning() << QString("Variable '%1' evaluation error: %2").arg(vd->name(), errorMsg);
        }
    }
    m_isPopulating = false;
}

// ---------------------------------------------------------------------------
void VariablePanel::onCellChanged(int row, int col)
{
    if (m_isPopulating || !m_tableWidget) return;
    if (col == 1 || col == 3) return; // Col 1 is Type combo, Col 3 is Result

    VariableDefinition* vd = getVariableForRow(row);
    if (!vd) return;

    QTableWidgetItem* item = m_tableWidget->item(row, col);
    QString text = item ? item->text().trimmed() : QString();
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (col == 0) {
        // Variable Name
        if (!text.isEmpty() && text != vd->name()) {
            if (!VariableEvaluator::isValidIdentifier(text)) {
                m_isPopulating = true;
                item->setText(vd->name());
                m_isPopulating = false;
                QMessageBox::warning(this, "Invalid Variable Name",
                    QString("'%1' is not a valid variable identifier. Must start with a letter/underscore and contain only letters, numbers, or underscores.").arg(text));
                return;
            }
            if (!VariableManager::instance()->isVariableNameAvailable(text, vd->scope(), vd->scopeTarget(), vd->variableId())) {
                m_isPopulating = true;
                item->setText(vd->name());
                m_isPopulating = false;
                QMessageBox::warning(this, "Duplicate Variable Name",
                    QString("Variable name '%1' is already in use in this scope.").arg(text));
                return;
            }

            QString oldName = vd->name();
            vd->setName(text);

            if (vd->scope() == VariableScope::ModuleParameter || vd->isParameter()) {
                if (auto* mod = ModuleManager::instance()->getModule(vd->scopeTarget())) {
                    emit mod->parametersChanged();
                }
            }

            item->setForeground(theme.textPrimary);
        }
    } else if (col == 2) {
        // Expression / Value
        vd->setDefaultValue(text);
        if (item) item->setForeground(theme.textPrimary);
    } else if (col == 4) {
        // Description
        vd->setDescription(text);
    }

    // Save and re-evaluate
    VariableManager::instance()->scheduleSaveVariables();
    updateRowResults();

    emit variableEditRequested(vd);
}

void VariablePanel::onCurrentCellChanged(int currentRow, int /*currentColumn*/, int /*prevRow*/, int /*prevCol*/)
{
    if (m_deleteButton) {
        m_deleteButton->setEnabled(currentRow >= 0);
    }
}

// ---------------------------------------------------------------------------
void VariablePanel::onAddVariable()
{
    VariableManager* manager = VariableManager::instance();
    if (!manager) return;

    int filterIdx = m_scopeCombo ? m_scopeCombo->currentIndex() : 0;
    VariableScope newScope = VariableScope::Project;
    QString newTarget;

    if (filterIdx == 1) { // Forced Project
        newScope = VariableScope::Project;
    } else if (filterIdx == 2) { // Forced Circuit
        newScope = VariableScope::Circuit;
        newTarget = !m_activeCircuit.isEmpty() ? m_activeCircuit : "Main";
    } else if (filterIdx == 3) { // Forced Module
        newScope = VariableScope::Module;
        newTarget = !m_activeModuleId.isEmpty() ? m_activeModuleId : "";
    } else { // Auto (0) or All (4)
        if (!m_activeModuleId.isEmpty()) {
            newScope = VariableScope::Module;
            newTarget = m_activeModuleId;
        } else if (!m_activeCircuit.isEmpty()) {
            newScope = VariableScope::Circuit;
            newTarget = m_activeCircuit;
        } else {
            newScope = VariableScope::Project;
        }
    }

    int idx = 1;
    while (!manager->isVariableNameAvailable(QString("VAR_%1").arg(idx), newScope, newTarget))
        ++idx;

    QString varName = QString("VAR_%1").arg(idx);
    QString varId   = QUuid::createUuid().toString();

    VariableDefinition* vd = new VariableDefinition(varId, varName, manager);
    vd->setScope(newScope);
    vd->setScopeTarget(newTarget);
    vd->setDataType(DataType::Float);
    vd->setDefaultValue("0.0");
    vd->setCurrentValue(0.0);
    vd->setDescription(newScope == VariableScope::Project ? "Project variable" :
                       newScope == VariableScope::Circuit ? "Circuit variable" : "Module variable");

    m_isPopulating = true;
    manager->registerVariable(vd);
    manager->scheduleSaveVariables();
    m_isPopulating = false;

    refreshVariables();

    // Select the new row and open the Name item for immediate editing
    for (int i = 0; i < m_tableWidget->rowCount(); ++i) {
        QTableWidgetItem* item = m_tableWidget->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == varId) {
            m_tableWidget->selectRow(i);
            m_tableWidget->editItem(item);
            break;
        }
    }
}

void VariablePanel::onAddParameter()
{
    VariableManager* manager = VariableManager::instance();
    if (!manager || m_activeModuleId.isEmpty()) return;

    QString newTarget = m_activeModuleId;
    VariableScope newScope = VariableScope::ModuleParameter;

    int idx = 1;
    while (!manager->isVariableNameAvailable(QString("PARAM_%1").arg(idx), newScope, newTarget))
        ++idx;

    QString paramName = QString("PARAM_%1").arg(idx);
    QString paramId   = QUuid::createUuid().toString();

    VariableDefinition* vd = new VariableDefinition(paramId, paramName, manager);
    vd->setScope(newScope);
    vd->setScopeTarget(newTarget);
    vd->setIsParameter(true);
    vd->setDataType(DataType::Float);
    vd->setDefaultValue("0.0");
    vd->setCurrentValue(0.0);
    vd->setDescription("Module parameter");

    m_isPopulating = true;
    manager->registerVariable(vd);
    manager->scheduleSaveVariables();
    m_isPopulating = false;

    if (auto* mod = ModuleManager::instance()->getModule(m_activeModuleId)) {
        emit mod->parametersChanged();
    }

    refreshVariables();

    // Select the new row and open the Name item for immediate editing
    for (int i = 0; i < m_tableWidget->rowCount(); ++i) {
        QTableWidgetItem* item = m_tableWidget->item(i, 0);
        if (item && item->data(Qt::UserRole).toString() == paramId) {
            m_tableWidget->selectRow(i);
            m_tableWidget->editItem(item);
            break;
        }
    }
}

void VariablePanel::onDeleteVariable()
{
    if (!m_tableWidget) return;
    int curRow = m_tableWidget->currentRow();
    if (curRow < 0) return;

    VariableDefinition* vd = getVariableForRow(curRow);
    if (!vd) return;

    int ret = QMessageBox::question(this, "Delete Variable",
        QString("Delete variable '%1'?").arg(vd->name()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    m_isPopulating = true;
    VariableManager::instance()->unregisterVariable(vd->variableId());
    VariableManager::instance()->scheduleSaveVariables();
    m_isPopulating = false;
    refreshVariables();
}

void VariablePanel::onTableDoubleClicked(int row, int col)
{
    if (col == 3) {
        // Double-clicking Result copies evaluated value to clipboard
        QTableWidgetItem* it = m_tableWidget->item(row, col);
        if (it) {
            QApplication::clipboard()->setText(it->text());
        }
    }
}

void VariablePanel::onSearchTextChanged(const QString& text)
{
    if (!m_tableWidget) return;
    QString query = text.trimmed().toLower();

    for (int r = 0; r < m_tableWidget->rowCount(); ++r) {
        bool match = query.isEmpty();
        if (!match) {
            for (int c = 0; c < m_tableWidget->columnCount(); ++c) {
                QTableWidgetItem* it = m_tableWidget->item(r, c);
                if (it && it->text().toLower().contains(query)) {
                    match = true;
                    break;
                }
            }
        }
        m_tableWidget->setRowHidden(r, !match);
    }
}

void VariablePanel::onImportVariables()
{
    QString initialDir = AppSettings::lastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this,
        "Import Variables", initialDir, "Variable Files (*.variables.json *.json *.tsv *.csv);;All Files (*.*)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastOpenLocation(fileName);

    VariableManager* manager = VariableManager::instance();
    if (fileName.endsWith(".tsv", Qt::CaseInsensitive) || fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            char sep = fileName.endsWith(".csv", Qt::CaseInsensitive) ? ',' : '\t';
            while (!in.atEnd()) {
                QString line = in.readLine().trimmed();
                if (line.isEmpty()) continue;
                QStringList parts = line.split(sep);
                if (!parts.isEmpty() && !parts[0].isEmpty()) {
                    QString name = parts[0].trimmed();
                    QString expr = parts.size() > 1 ? parts[1].trimmed() : "0.0";
                    QString desc = parts.size() > 2 ? parts[2].trimmed() : "";
                    VariableDefinition* existing = manager->getVariableByName(name);
                    if (existing) {
                        existing->setDefaultValue(expr);
                        existing->setDescription(desc);
                    } else {
                        QString id = QUuid::createUuid().toString();
                        VariableDefinition* nv = new VariableDefinition(id, name, manager);
                        nv->setDefaultValue(expr);
                        nv->setDescription(desc);
                        manager->registerVariable(nv);
                    }
                }
            }
            manager->saveVariables();
            refreshVariables();
            QMessageBox::information(this, "Import Variables", "Variables imported successfully.");
        }
    } else {
        if (manager && manager->importVariables(fileName)) {
            QMessageBox::information(this, "Import Variables", "Variables imported successfully.");
            refreshVariables();
        } else {
            QMessageBox::warning(this, "Import Variables", "Failed to import variables.");
        }
    }
}

void VariablePanel::onExportVariables()
{
    QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath("variables.variables.json");
    QString fileName = QFileDialog::getSaveFileName(this,
        "Export Variables", initialPath,
        "JSON Files (*.variables.json *.json);;TSV Spreadsheet (*.tsv);;CSV (*.csv);;All Files (*.*)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastSaveLocation(fileName);

    VariableManager* manager = VariableManager::instance();
    if (fileName.endsWith(".tsv", Qt::CaseInsensitive) || fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            char sep = fileName.endsWith(".csv", Qt::CaseInsensitive) ? '\t' : ',';
            out << "Variable" << sep << "Expression" << sep << "Description\n";
            for (VariableDefinition* vd : manager->getAllVariables()) {
                if (vd) {
                    out << vd->name() << sep << vd->defaultValue().toString() << sep << vd->description() << "\n";
                }
            }
            file.close();
            QMessageBox::information(this, "Export Variables", "Variables exported successfully.");
        }
    } else {
        if (manager && manager->exportVariables(fileName)) {
            QMessageBox::information(this, "Export Variables", "Variables exported successfully.");
        } else {
            QMessageBox::warning(this, "Export Variables", "Failed to export variables.");
        }
    }
}
