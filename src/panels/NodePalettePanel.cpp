#include "stdafx.h"
#include "NodePalettePanel.h"
#include "../nodes/NodeFactory.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../utils/HelpManager.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QMenu>
#include <QtWidgets/QFileDialog>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDebug>

NodeTreeWidget::NodeTreeWidget(QWidget* parent)
    : QTreeWidget(parent)
{
}

void NodeTreeWidget::startDrag(Qt::DropActions supportedActions)
{
    QTreeWidgetItem* item = currentItem();
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType != "node") return;
    
    QString nodeType = item->data(0, Qt::UserRole + 1).toString();
    
    // Create MIME data
    QMimeData* mimeData = new QMimeData();
    mimeData->setData("application/x-nodetype", nodeType.toUtf8());
    
    // Create drag
    QDrag* drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->setPixmap(QPixmap(32, 32)); // Simple drag pixmap
    drag->setHotSpot(QPoint(16, 16));
    
    // Start drag
    Qt::DropAction dropAction = drag->exec(supportedActions);
    Q_UNUSED(dropAction)
}

NodePalettePanel::NodePalettePanel(QWidget* parent)
    : QWidget(parent)
    , m_scene(nullptr)
    , m_factory(nullptr)
    , m_projectModel(nullptr)
{
    setupUI();
    if (ModuleManager::instance()) {
        connect(ModuleManager::instance(), &ModuleManager::moduleRegistered, this, &NodePalettePanel::populateNodeTree);
        connect(ModuleManager::instance(), &ModuleManager::moduleUnregistered, this, &NodePalettePanel::populateNodeTree);
        connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, this, &NodePalettePanel::populateNodeTree);
    }
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this]() {
        populateNodeTree();
    });
    populateNodeTree();
}

NodePalettePanel::~NodePalettePanel()
{
}

void NodePalettePanel::setScene(NodeGraphicsScene* scene)
{
    m_scene = scene;
    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

void NodePalettePanel::setProjectModel(ProjectModel* model)
{
    if (m_projectModel) {
        disconnect(m_projectModel, &ProjectModel::projectChanged, this, &NodePalettePanel::refreshProjectModules);
        disconnect(m_projectModel, &ProjectModel::moduleAdded, this, &NodePalettePanel::refreshProjectModules);
        disconnect(m_projectModel, &ProjectModel::moduleRemoved, this, &NodePalettePanel::refreshProjectModules);
        disconnect(m_projectModel, &ProjectModel::moduleChanged, this, &NodePalettePanel::refreshProjectModules);
    }
    m_projectModel = model;
    if (m_projectModel) {
        connect(m_projectModel, &ProjectModel::projectChanged, this, &NodePalettePanel::refreshProjectModules);
        connect(m_projectModel, &ProjectModel::moduleAdded, this, &NodePalettePanel::refreshProjectModules);
        connect(m_projectModel, &ProjectModel::moduleRemoved, this, &NodePalettePanel::refreshProjectModules);
        connect(m_projectModel, &ProjectModel::moduleChanged, this, &NodePalettePanel::refreshProjectModules);
    }
    populateNodeTree();
}

void NodePalettePanel::setBoardProfile(const BoardProfile& profile)
{
    m_boardProfile = profile;
    updateFilterButtons();
    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

void NodePalettePanel::setupUI()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(5, 5, 5, 5);
    m_layout->setSpacing(5);
    
    // Search box
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Search nodes...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &NodePalettePanel::onSearchTextChanged);
    m_layout->addWidget(m_searchEdit);
    
    // Guard feature filter buttons: DSP, Protection, Analog, Complex
    QHBoxLayout* filterLayout = new QHBoxLayout();
    filterLayout->setSpacing(3);
    filterLayout->setContentsMargins(0, 0, 0, 0);

    auto applyFilterBtnTheme = [this]() {
        const auto& theme = ThemeManager::instance()->currentTheme();
        QString btnStyle = QString(
            "QPushButton {"
            "    background-color: %1;"
            "    color: %2;"
            "    border: 1px solid %3;"
            "    border-radius: 3px;"
            "    padding: 3px 2px;"
            "    font-size: 10px;"
            "    font-weight: bold;"
            "}"
            "QPushButton:hover {"
            "    background-color: %3;"
            "    color: %4;"
            "}"
            "QPushButton:checked {"
            "    background-color: %5;"
            "    color: #ffffff;"
            "    border: 1px solid %5;"
            "}"
        ).arg(theme.surfaceVariantBg.name(),
              theme.textSecondary.name(),
              theme.borderColor.name(),
              theme.textPrimary.name(),
              theme.primaryAccent.name());
        for (QPushButton* b : {m_btnFilterDsp, m_btnFilterProtection, m_btnFilterAnalog, m_btnFilterComplex}) {
            if (b) b->setStyleSheet(btnStyle);
        }
    };

    auto createFilterBtn = [this](const QString& text, const QString& tooltip) -> QPushButton* {
        QPushButton* btn = new QPushButton(text, this);
        btn->setCheckable(true);
        btn->setChecked(true); // Enabled by default
        btn->setToolTip(tooltip);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(btn, &QPushButton::toggled, this, &NodePalettePanel::onFilterToggled);
        return btn;
    };

    m_btnFilterDsp = createFilterBtn("DSP", "Filter DSP & Filtering elements (LE_ENABLE_DSP)");
    m_btnFilterProtection = createFilterBtn("PROT", "Filter Protection & Control Relays (LE_ENABLE_PROTECTION)");
    m_btnFilterAnalog = createFilterBtn("ANLG", "Filter Analog I/O & math elements (LE_ENABLE_ANALOG)");
    m_btnFilterComplex = createFilterBtn("CMPLX", "Filter Complex Math & Phasors (LE_ENABLE_COMPLEX)");
    applyFilterBtnTheme();
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, applyFilterBtnTheme);

    filterLayout->addWidget(m_btnFilterDsp);
    filterLayout->addWidget(m_btnFilterProtection);
    filterLayout->addWidget(m_btnFilterAnalog);
    filterLayout->addWidget(m_btnFilterComplex);
    m_layout->addLayout(filterLayout);

    // Node tree
    m_nodeTree = new NodeTreeWidget(this);
    m_nodeTree->setHeaderHidden(true);
    m_nodeTree->setRootIsDecorated(true);
    m_nodeTree->setAlternatingRowColors(false);
    m_nodeTree->setDragEnabled(true);
    m_nodeTree->setDragDropMode(QAbstractItemView::DragOnly);
    m_nodeTree->setDefaultDropAction(Qt::CopyAction);
    
    connect(m_nodeTree, &QTreeWidget::itemDoubleClicked, this, &NodePalettePanel::onItemDoubleClicked);
    connect(m_nodeTree, &QTreeWidget::itemClicked, this, &NodePalettePanel::onItemClicked);
    
    // Right-click context menu for nodes and modules
    m_nodeTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_nodeTree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* item = m_nodeTree->itemAt(pos);
        if (!item) {
            QMenu menu(this);
            QAction* refreshAct = menu.addAction("Refresh 'My Modules'");
            connect(refreshAct, &QAction::triggered, this, []() {
                ModuleManager::instance()->reloadAllModules();
            });
            QAction* openFolderAct = menu.addAction("Open 'My Modules' Folder in Explorer");
            connect(openFolderAct, &QAction::triggered, this, []() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(AppSettings::modulesDirectory()));
            });
            menu.exec(m_nodeTree->viewport()->mapToGlobal(pos));
            return;
        }

        if (item->data(0, Qt::UserRole).toString() != "node") {
            // Category header context menu
            if (item->text(0) == "My Modules") {
                QMenu menu(this);
                QAction* refreshAct = menu.addAction("Refresh 'My Modules'");
                connect(refreshAct, &QAction::triggered, this, []() {
                    ModuleManager::instance()->reloadAllModules();
                });
                menu.addSeparator();
                QAction* openFolderAct = menu.addAction("Open 'My Modules' Folder in Explorer");
                connect(openFolderAct, &QAction::triggered, this, []() {
                    QDesktopServices::openUrl(QUrl::fromLocalFile(AppSettings::modulesDirectory()));
                });
                menu.exec(m_nodeTree->viewport()->mapToGlobal(pos));
            }
            return;
        }

        QString nodeType = item->data(0, Qt::UserRole + 1).toString();
        QString nodeTitle = item->text(0);

        // 1. Right-click on Project Module
        if (nodeType.startsWith("Module:", Qt::CaseInsensitive)) {
            QString modId = nodeType.mid(7);
            ModuleDefinition* modDef = m_projectModel ? m_projectModel->getModule(modId) : nullptr;
            if (!modDef) return;

            QMenu menu(this);
            QAction* addAct = menu.addAction(QString("Add '%1' to Canvas").arg(nodeTitle));
            connect(addAct, &QAction::triggered, this, [this, item]() {
                onItemDoubleClicked(item, 0);
            });
            menu.addSeparator();

            QAction* editAct = menu.addAction("Edit Module...");
            connect(editAct, &QAction::triggered, this, [this, modDef]() {
                emit editModuleRequested(modDef);
            });

            QAction* saveCompAct = menu.addAction("Save Module to 'My Modules'");
            connect(saveCompAct, &QAction::triggered, this, [this, modDef]() {
                emit saveModuleToComputerRequested(modDef);
            });

            menu.addSeparator();

            QAction* delAct = menu.addAction("Delete Module");
            connect(delAct, &QAction::triggered, this, [this, modDef]() {
                emit deleteModuleRequested(modDef);
            });

            menu.exec(m_nodeTree->viewport()->mapToGlobal(pos));
            return;
        }

        // 2. Right-click on computer's "My Modules"
        if (nodeType.startsWith("MyModule:", Qt::CaseInsensitive)) {
            QString modId = nodeType.mid(9);
            ModuleDefinition* modDef = ModuleManager::instance()->getModule(modId);
            if (!modDef) return;

            QMenu menu(this);
            QAction* addAct = menu.addAction(QString("Add '%1' to Canvas").arg(nodeTitle));
            connect(addAct, &QAction::triggered, this, [this, item]() {
                onItemDoubleClicked(item, 0);
            });
            menu.addSeparator();

            QAction* refreshAct = menu.addAction("Refresh 'My Modules'");
            connect(refreshAct, &QAction::triggered, this, []() {
                ModuleManager::instance()->reloadAllModules();
            });

            QAction* exportAct = menu.addAction("Export Module File...");
            connect(exportAct, &QAction::triggered, this, [this, modDef]() {
                QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath(modDef->moduleName() + ".module.json");
                QString fileName = QFileDialog::getSaveFileName(this, "Export Module", initialPath, "Module Files (*.module.json);;All Files (*.*)");
                if (!fileName.isEmpty()) {
                    AppSettings::setLastSaveLocation(fileName);
                    ModuleManager::instance()->exportModule(modDef->moduleId(), fileName);
                }
            });

            QAction* openFolderAct = menu.addAction("Show in 'My Modules' Folder");
            connect(openFolderAct, &QAction::triggered, this, []() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(AppSettings::modulesDirectory()));
            });

            menu.addSeparator();

            QAction* delAct = menu.addAction("Delete from 'My Modules'");
            connect(delAct, &QAction::triggered, this, [this, modDef]() {
                emit deleteMyModuleRequested(modDef);
            });

            menu.exec(m_nodeTree->viewport()->mapToGlobal(pos));
            return;
        }

        // 3. Built-in node context menu
        QMenu menu(this);
        QAction* addAct = menu.addAction(QString("Add %1 to Canvas").arg(nodeTitle));
        connect(addAct, &QAction::triggered, this, [this, item]() {
            onItemDoubleClicked(item, 0);
        });
        menu.addSeparator();
        QAction* helpAct = menu.addAction(QString("Help on %1... (F1)").arg(nodeTitle));
        helpAct->setIcon(QIcon::fromTheme("help-browser"));
        connect(helpAct, &QAction::triggered, this, [nodeType]() {
            HelpManager::openElementDoc(nodeType);
        });
        menu.exec(m_nodeTree->viewport()->mapToGlobal(pos));
    });

    m_layout->addWidget(m_nodeTree);
    
    // Get factory instance
    m_factory = NodeFactory::instance();
}

void NodePalettePanel::refreshProjectModules()
{
    if (!m_nodeTree) return;
    const auto& theme = ThemeManager::instance()->currentTheme();

    QTreeWidgetItem* categoryItem = m_categoryItems.value("Project Modules", nullptr);

    if (!m_projectModel || m_projectModel->modules().isEmpty()) {
        if (categoryItem) {
            int idx = m_nodeTree->indexOfTopLevelItem(categoryItem);
            if (idx >= 0) {
                m_nodeTree->takeTopLevelItem(idx);
            }
            delete categoryItem;
            m_categoryItems.remove("Project Modules");
        }
        return;
    }

    if (!categoryItem) {
        categoryItem = new QTreeWidgetItem();
        categoryItem->setText(0, "Project Modules");
        categoryItem->setData(0, Qt::UserRole, "category");
        categoryItem->setFont(0, QFont("Segoe UI", 9, QFont::Bold));
        categoryItem->setForeground(0, theme.textPrimary);
        categoryItem->setExpanded(true);
        m_nodeTree->insertTopLevelItem(0, categoryItem);
        m_categoryItems["Project Modules"] = categoryItem;
    } else {
        while (categoryItem->childCount() > 0) {
            delete categoryItem->takeChild(0);
        }
    }

    for (ModuleDefinition* mod : m_projectModel->modules()) {
        if (!mod) continue;
        QTreeWidgetItem* nodeItem = new QTreeWidgetItem(categoryItem);
        nodeItem->setText(0, mod->moduleName());
        nodeItem->setData(0, Qt::UserRole, "node");
        nodeItem->setData(0, Qt::UserRole + 1, "Module:" + mod->moduleId());
        nodeItem->setIcon(0, QIcon(":/LogicElementsUI/resources/icons/node.svg"));
        nodeItem->setFont(0, QFont("Segoe UI", 9));
        nodeItem->setForeground(0, theme.textPrimary);
        nodeItem->setToolTip(0, QString("Project Module: %1 (%2 input ports, %3 output ports)\nDouble-click or drag onto canvas.\nRight-click to edit, delete, or save to 'My Modules'.")
            .arg(mod->moduleName())
            .arg(mod->inputPins().size())
            .arg(mod->outputPins().size()));
    }

    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

void NodePalettePanel::populateNodeTree()
{
    m_nodeTree->clear();
    m_categoryItems.clear();
    
    if (!m_factory) {
        qWarning() << "NodeFactory is null in populateNodeTree";
        return;
    }

    const auto& theme = ThemeManager::instance()->currentTheme();
    
    // 1. If project has modules, add "Project Modules" at the top
    refreshProjectModules();

    // 2. Add "My Modules" saved on the computer in /modules
    addCategory("My Modules");
    QTreeWidgetItem* myCatItem = m_categoryItems.value("My Modules");
    if (myCatItem) {
        QList<ModuleDefinition*> myModules = ModuleManager::instance()->getAllModules();
        for (ModuleDefinition* mod : myModules) {
            if (!mod) continue;
            QTreeWidgetItem* nodeItem = new QTreeWidgetItem(myCatItem);
            nodeItem->setText(0, mod->moduleName());
            nodeItem->setData(0, Qt::UserRole, "node");
            nodeItem->setData(0, Qt::UserRole + 1, "MyModule:" + mod->moduleId());
            nodeItem->setIcon(0, QIcon(":/LogicElementsUI/resources/icons/node.svg"));
            nodeItem->setFont(0, QFont("Segoe UI", 9));
            nodeItem->setForeground(0, theme.textPrimary);
            nodeItem->setToolTip(0, QString("My Module (Saved on Computer): %1 (%2 input ports, %3 output ports)\nDouble-click or drag onto canvas to insert into project.\nRight-click for options.")
                .arg(mod->moduleName())
                .arg(mod->inputPins().size())
                .arg(mod->outputPins().size()));
        }
    }

    // Define canonical ordering of categories with Board I/O and Registers & Memory leading
    QStringList canonicalCategories = {
        "Board I/O",
        "Module Ports",
        "Registers & Memory",
        "Tags & Off-Page Links",
        "Combinational Logic",
        "Latches & Triggers",
        "Timers & Counters",
        "Math & Comparators",
        "Protection & Control",
        "Complex Math & Phasors",
        "Serial Bus Master",
        "DSP & Filtering",
        "Data Processing"
    };

    // Get all categories registered in factory
    QStringList factoryCategories = m_factory->getCategories();
    for (const QString& cat : canonicalCategories) {
        if (factoryCategories.contains(cat)) {
            addCategory(cat);
        }
    }
    // Add any remaining categories (such as custom peripheral groups)
    factoryCategories.sort();
    for (const QString& cat : factoryCategories) {
        if (cat == "Project Modules" || cat == "My Modules") continue;
        if (!canonicalCategories.contains(cat)) {
            addCategory(cat);
        }
    }
    
    // Add node types to categories
    QStringList nodeTypes = m_factory->getAvailableNodeTypes();
    for (const QString& typeId : nodeTypes) {
        if (typeId == "Module" || typeId == "REGION" || typeId == "CODE_BLOCK") continue; // Handled specially (CODE_BLOCK is alias for HDL_BLOCK)
        NodeInfo info = m_factory->getNodeInfo(typeId);
        addNodeType(typeId, info.category);
    }
    
    // Expand all categories by default
    m_nodeTree->expandAll();
    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

void NodePalettePanel::addCategory(const QString& category)
{
    if (m_categoryItems.contains(category)) return;

    const auto& theme = ThemeManager::instance()->currentTheme();
    QTreeWidgetItem* categoryItem = new QTreeWidgetItem(m_nodeTree);
    categoryItem->setText(0, category);
    categoryItem->setData(0, Qt::UserRole, "category");
    categoryItem->setData(0, Qt::UserRole + 1, category);
    
    // Set category styling using uniform theme colors
    categoryItem->setFont(0, QFont("Segoe UI", 9, QFont::Bold));
    categoryItem->setForeground(0, theme.textPrimary);
    
    m_categoryItems[category] = categoryItem;
}

void NodePalettePanel::addNodeType(const QString& typeId, const QString& category)
{
    QTreeWidgetItem* categoryItem = m_categoryItems.value(category);
    if (!categoryItem) {
        addCategory(category);
        categoryItem = m_categoryItems.value(category);
    }
    if (!categoryItem) return;
    
    NodeInfo info = m_factory->getNodeInfo(typeId);
    const auto& theme = ThemeManager::instance()->currentTheme();
    
    QTreeWidgetItem* nodeItem = new QTreeWidgetItem(categoryItem);
    nodeItem->setText(0, info.name);
    nodeItem->setData(0, Qt::UserRole, "node");
    nodeItem->setData(0, Qt::UserRole + 1, typeId);
    
    // Set node icon and styling
    nodeItem->setIcon(0, QIcon(":/LogicElementsUI/resources/icons/node.svg"));
    nodeItem->setFont(0, QFont("Segoe UI", 9));
    nodeItem->setForeground(0, theme.textSecondary);
    
    // Add rich tooltip with description, pin specs, parameters, and documentation shortcut
    nodeItem->setToolTip(0, HelpManager::generateRichTooltip(typeId));
}

void NodePalettePanel::updateFilterButtons()
{
    if (m_boardProfile.name().isEmpty()) return;

    BoardFeatures feat = m_boardProfile.features();
    if (m_btnFilterDsp) {
        m_btnFilterDsp->blockSignals(true);
        m_btnFilterDsp->setChecked(feat.dsp);
        m_btnFilterDsp->blockSignals(false);
    }
    if (m_btnFilterProtection) {
        m_btnFilterProtection->blockSignals(true);
        m_btnFilterProtection->setChecked(feat.protection);
        m_btnFilterProtection->blockSignals(false);
    }
    if (m_btnFilterAnalog) {
        m_btnFilterAnalog->blockSignals(true);
        m_btnFilterAnalog->setChecked(feat.analog && m_boardProfile.limits().analogInputs > 0);
        m_btnFilterAnalog->blockSignals(false);
    }
    if (m_btnFilterComplex) {
        m_btnFilterComplex->blockSignals(true);
        m_btnFilterComplex->setChecked(feat.complex);
        m_btnFilterComplex->blockSignals(false);
    }
}

void NodePalettePanel::onFilterToggled()
{
    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

bool NodePalettePanel::isNodeAllowedByGuardFilters(const QString& typeId, const QString& category) const
{
    // PortInput and PortOutput boundary elements are only usable when editing a module
    bool isModuleContext = (m_scene && m_scene->isInModuleEditMode());
    bool isPort = NodeFactory::isPortNodeType(typeId) || (category.compare("Module Ports", Qt::CaseInsensitive) == 0);
    if (isPort && !isModuleContext) {
        return false;
    }

    // Custom nodes defined by board profiles are explicitly configured for this board and must always be visible
    if (m_factory && m_factory->isCustomNodeType(typeId)) {
        return true;
    }

    QString uType = typeId.toUpper();
    QString uCat = category.toUpper();

    // 1. DSP Filter check (LE_ENABLE_DSP)
    bool isDsp = (uCat.contains("DSP") || uType.contains("FILTER") || uType == "LPF" || uType == "BIQUAD" ||
                  uType == "MOVING_AVG" || uType == "RATE_LIMITER" || uType == "DEADBAND" ||
                  uType == "WASHOUT" || uType == "PEAK_DETECTOR" || uType == "RMS" ||
                  uType == "MEDIAN" || uType == "MEDIAN_FILTER" || uType == "DERIVATIVE" ||
                  uType == "ZERO_CROSSING" || uType == "PID");
    if (isDsp && m_btnFilterDsp && !m_btnFilterDsp->isChecked()) {
        return false;
    }

    // 2. Protection Filter check (LE_ENABLE_PROTECTION)
    bool isProtection = (uCat.contains("PROTECTION") || uType == "OVERCURRENT" ||
                         uType == "OVERCURRENT_51" || uType == "PHASOR_1P" || uType == "PHASOR_3P" ||
                         uType == "FREQ_EST" || uType == "SYM_COMP" || uType == "DIFF_87" ||
                         uType == "DIST_21" || uType == "PHASE_COMP");
    if (isProtection && m_btnFilterProtection && !m_btnFilterProtection->isChecked()) {
        return false;
    }

    // 3. Analog Filter check (LE_ENABLE_ANALOG)
    bool isAnalog = (uType == "ANALOGINPUT" || uType == "AIN" || uType == "ANALOGOUTPUT" ||
                     uType == "AOUT" || uType == "FLOATTAG" || uType == "FLOATREGISTER");
    if (isAnalog && m_btnFilterAnalog && !m_btnFilterAnalog->isChecked()) {
        return false;
    }

    // 4. Complex Math & Phasors check (LE_ENABLE_COMPLEX)
    bool isComplex = (uCat.contains("COMPLEX") || uType.startsWith("CADD") || uType.startsWith("CSUB") ||
                      uType.startsWith("CMUL") || uType.startsWith("CDIV") || uType.contains("POLAR") ||
                      uType.contains("RECT") || uType == "PHASOR_SHIFT" || uType == "COMPLEXREGISTER" ||
                      uType == "COMPLEXTAG");
    if (isComplex && m_btnFilterComplex && !m_btnFilterComplex->isChecked()) {
        return false;
    }

    return true;
}

void NodePalettePanel::filterNodes(const QString& filter)
{
    QString lowerFilter = filter.trimmed().toLower();
    
    for (int i = 0; i < m_nodeTree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* categoryItem = m_nodeTree->topLevelItem(i);
        QString categoryName = categoryItem->text(0);
        bool anyChildVisible = false;
        
        // Check child nodes
        for (int j = 0; j < categoryItem->childCount(); ++j) {
            QTreeWidgetItem* nodeItem = categoryItem->child(j);
            QString nodeName = nodeItem->text(0).toLower();
            QString nodeType = nodeItem->data(0, Qt::UserRole + 1).toString();
            
            // First check board guard filters
            bool guardAllowed = isNodeAllowedByGuardFilters(nodeType, categoryName);
            
            // Then check text search
            bool textMatches = lowerFilter.isEmpty() ||
                               nodeName.contains(lowerFilter) ||
                               nodeType.toLower().contains(lowerFilter) ||
                               categoryName.toLower().contains(lowerFilter);
            
            bool nodeVisible = guardAllowed && textMatches;
            nodeItem->setHidden(!nodeVisible);
            
            if (nodeVisible) {
                anyChildVisible = true;
            }
        }
        
        categoryItem->setHidden(!anyChildVisible);
    }
}

void NodePalettePanel::onSearchTextChanged(const QString& text)
{
    filterNodes(text);
}

void NodePalettePanel::onItemDoubleClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "node") {
        QString nodeType = item->data(0, Qt::UserRole + 1).toString();
        
        bool isModuleContext = (m_scene && m_scene->isInModuleEditMode());
        if (!isModuleContext && NodeFactory::isPortNodeType(nodeType)) {
            return;
        }

        // Emit signal to create node at center of scene
        QPointF position(0, 0);
        if (m_scene) {
            QRectF sceneRect = m_scene->sceneRect();
            position = sceneRect.center();
        }
        
        emit nodeRequested(nodeType, position);
    }
}

void NodePalettePanel::onItemClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "node") {
        QString nodeType = item->data(0, Qt::UserRole + 1).toString();
        NodeInfo info = m_factory->getNodeInfo(nodeType);
        
        // Update status bar or show info
        qDebug() << "Selected node:" << info.name << "-" << info.description;
    }
}
