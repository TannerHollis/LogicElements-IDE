#include "stdafx.h"
#include "NodePalettePanel.h"
#include "../nodes/NodeFactory.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHeaderView>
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
    
    m_layout->addLayout(makeFilterRow());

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
    
    m_nodeTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_nodeTree, &QTreeWidget::customContextMenuRequested, this, &NodePalettePanel::showTreeMenu);
    m_layout->addWidget(m_nodeTree);

    m_factory = NodeFactory::instance();
}

QHBoxLayout* NodePalettePanel::makeFilterRow()
{
    auto* row = new QHBoxLayout();
    row->setSpacing(3);
    row->setContentsMargins(0, 0, 0, 0);

    const auto addFilter = [this, row](const QString& text, const QString& tooltip) {
        QPushButton* btn = new QPushButton(text, this);
        btn->setCheckable(true);
        btn->setChecked(true); // Enabled by default
        btn->setToolTip(tooltip);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(btn, &QPushButton::toggled, this, &NodePalettePanel::onFilterToggled);
        row->addWidget(btn);
        return btn;
    };
    m_btnFilterDsp = addFilter("DSP", "Filter DSP & Filtering elements (LE_ENABLE_DSP)");
    m_btnFilterProtection = addFilter("PROT", "Filter Protection & Control Relays (LE_ENABLE_PROTECTION)");
    m_btnFilterAnalog = addFilter("ANLG", "Filter Analog I/O & math elements (LE_ENABLE_ANALOG)");
    m_btnFilterComplex = addFilter("CMPLX", "Filter Complex Math & Phasors (LE_ENABLE_COMPLEX)");
    styleFilterButtons();
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &NodePalettePanel::styleFilterButtons);
    return row;
}

void NodePalettePanel::styleFilterButtons()
{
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
        "    color: %6;"
        "    border: 1px solid %7;"
        "}"
    ).arg(theme.surfaceVariantBg.name(),
          theme.textSecondary.name(),
          theme.borderColor.name(),
          theme.textPrimary.name(),
          theme.selectionBg.name(),
          theme.onSelection().name(),
          theme.primaryAccent.name());
    for (QPushButton* b : {m_btnFilterDsp, m_btnFilterProtection, m_btnFilterAnalog, m_btnFilterComplex}) {
        if (b) b->setStyleSheet(btnStyle);
    }
}

// Note: refreshProjectModules(), addCategory(), addNodeType(), updateFilterButtons(),
// onFilterToggled(), isNodeAllowedByGuardFilters(), filterNodes(), onSearchTextChanged(),
// onItemDoubleClicked(), and onItemClicked() are implemented in NodePalettePanel_Tree.cpp.
// The menu of the tree is in NodePalettePanel_Menu.cpp.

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
            nodeItem->setIcon(0, themedIcon("node"));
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

