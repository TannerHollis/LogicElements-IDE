#include "stdafx.h"
#include "ModulePanel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QMenu>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QDebug>

ModulePanel::ModulePanel(QWidget* parent)
    : QWidget(parent)
    , m_layout(nullptr)
    , m_toolbarLayout(nullptr)
    , m_searchEdit(nullptr)
    , m_importButton(nullptr)
    , m_exportButton(nullptr)
    , m_moduleTree(nullptr)
{
    setupUI();
    refreshModules();
}

ModulePanel::~ModulePanel()
{
}

void ModulePanel::setupUI()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(5, 5, 5, 5);
    m_layout->setSpacing(5);
    
    // Toolbar
    m_toolbarLayout = new QHBoxLayout();
    
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Search modules...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ModulePanel::onSearchTextChanged);
    m_toolbarLayout->addWidget(m_searchEdit);
    
    m_toolbarLayout->addStretch();
    
    m_importButton = new QPushButton("Import", this);
    m_importButton->setMaximumWidth(60);
    connect(m_importButton, &QPushButton::clicked, this, &ModulePanel::onImportModule);
    m_toolbarLayout->addWidget(m_importButton);
    
    m_exportButton = new QPushButton("Export", this);
    m_exportButton->setMaximumWidth(60);
    connect(m_exportButton, &QPushButton::clicked, this, &ModulePanel::onExportModule);
    m_toolbarLayout->addWidget(m_exportButton);
    
    m_layout->addLayout(m_toolbarLayout);
    
    // Module tree
    m_moduleTree = new QTreeWidget(this);
    m_moduleTree->setHeaderHidden(true);
    m_moduleTree->setRootIsDecorated(false);
    m_moduleTree->setAlternatingRowColors(true);
    m_moduleTree->setDragEnabled(true);
    m_moduleTree->setDragDropMode(QAbstractItemView::DragOnly);
    m_moduleTree->setDefaultDropAction(Qt::CopyAction);
    
    // Configure tree appearance
    m_moduleTree->setStyleSheet(
        "QTreeWidget {"
        "    background-color: #2b2b2b;"
        "    color: #ffffff;"
        "    border: 1px solid #555555;"
        "    selection-background-color: #404040;"
        "}"
        "QTreeWidget::item {"
        "    padding: 4px;"
        "    border-bottom: 1px solid #333333;"
        "}"
        "QTreeWidget::item:hover {"
        "    background-color: #404040;"
        "}"
        "QTreeWidget::item:selected {"
        "    background-color: #0066cc;"
        "}"
    );
    
    connect(m_moduleTree, &QTreeWidget::itemDoubleClicked, this, &ModulePanel::onModuleDoubleClicked);
    connect(m_moduleTree, &QTreeWidget::customContextMenuRequested, this, &ModulePanel::onModuleContextMenu);
    m_moduleTree->setContextMenuPolicy(Qt::CustomContextMenu);
    
    m_layout->addWidget(m_moduleTree);
    
    // Connect to ModuleManager signals
    ModuleManager* manager = ModuleManager::instance();
    connect(manager, &ModuleManager::moduleRegistered, this, [this]() {
        refreshModules();
    });
    connect(manager, &ModuleManager::moduleUnregistered, this, [this]() {
        refreshModules();
    });
    connect(manager, &ModuleManager::modulesReloaded, this, [this]() {
        refreshModules();
    });
}

void ModulePanel::refreshModules()
{
    populateModuleTree();
}

void ModulePanel::populateModuleTree()
{
    m_moduleTree->clear();
    m_itemToModuleMap.clear();
    
    ModuleManager* manager = ModuleManager::instance();
    QList<ModuleDefinition*> modules = manager->getAllModules();
    
    for (ModuleDefinition* module : modules) {
        QTreeWidgetItem* item = createModuleItem(module);
        m_itemToModuleMap[item] = module;
    }
    
    // Sort items by name
    m_moduleTree->sortItems(0, Qt::AscendingOrder);
    
    qDebug() << "Populated module tree with" << modules.size() << "modules";
}

void ModulePanel::updateModuleTree()
{
    // Refresh the tree while preserving selection
    QTreeWidgetItem* selectedItem = m_moduleTree->currentItem();
    QString selectedModuleId;
    
    if (selectedItem) {
        ModuleDefinition* module = m_itemToModuleMap.value(selectedItem);
        if (module) {
            selectedModuleId = module->moduleId();
        }
    }
    
    populateModuleTree();
    
    // Restore selection
    if (!selectedModuleId.isEmpty()) {
        for (auto it = m_itemToModuleMap.begin(); it != m_itemToModuleMap.end(); ++it) {
            if (it.value()->moduleId() == selectedModuleId) {
                m_moduleTree->setCurrentItem(it.key());
                break;
            }
        }
    }
}

ModuleDefinition* ModulePanel::getModuleFromItem(QTreeWidgetItem* item) const
{
    return m_itemToModuleMap.value(item, nullptr);
}

QTreeWidgetItem* ModulePanel::createModuleItem(ModuleDefinition* module)
{
    if (!module) {
        return nullptr;
    }
    
    QTreeWidgetItem* item = new QTreeWidgetItem(m_moduleTree);
    item->setText(0, module->moduleName());
    item->setToolTip(0, module->description());
    
    // Set icon (TODO: Add module icon)
    // item->setIcon(0, QIcon(":/icons/module.png"));
    
    return item;
}

void ModulePanel::filterModules(const QString& filter)
{
    for (int i = 0; i < m_moduleTree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = m_moduleTree->topLevelItem(i);
        ModuleDefinition* module = m_itemToModuleMap.value(item);
        
        if (module) {
            bool matches = filter.isEmpty() || 
                          module->moduleName().contains(filter, Qt::CaseInsensitive) ||
                          module->description().contains(filter, Qt::CaseInsensitive);
            
            item->setHidden(!matches);
        }
    }
}

void ModulePanel::onImportModule()
{
    QString initialDir = AppSettings::lastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this,
        "Import Module", initialDir, "Module Files (*.module.json);;All Files (*.*)");
    
    if (!fileName.isEmpty()) {
        AppSettings::setLastOpenLocation(fileName);
        ModuleManager* manager = ModuleManager::instance();
        if (manager->importModule(fileName)) {
            QMessageBox::information(this, "Import Module", "Module imported successfully.");
            refreshModules();
        } else {
            QMessageBox::warning(this, "Import Module", "Failed to import module.");
        }
    }
}

void ModulePanel::onExportModule()
{
    QTreeWidgetItem* selectedItem = m_moduleTree->currentItem();
    if (!selectedItem) {
        QMessageBox::information(this, "Export Module", "Please select a module to export.");
        return;
    }
    
    ModuleDefinition* module = getModuleFromItem(selectedItem);
    if (!module) {
        return;
    }
    
    QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath(module->moduleName() + ".module.json");
    QString fileName = QFileDialog::getSaveFileName(this,
        "Export Module", initialPath,
        "Module Files (*.module.json);;All Files (*.*)");
    
    if (!fileName.isEmpty()) {
        AppSettings::setLastSaveLocation(fileName);
        ModuleManager* manager = ModuleManager::instance();
        if (manager->exportModule(module->moduleId(), fileName)) {
            QMessageBox::information(this, "Export Module", "Module exported successfully.");
        } else {
            QMessageBox::warning(this, "Export Module", "Failed to export module.");
        }
    }
}

void ModulePanel::onDeleteModule()
{
    QTreeWidgetItem* selectedItem = m_moduleTree->currentItem();
    if (!selectedItem) {
        return;
    }
    
    ModuleDefinition* module = getModuleFromItem(selectedItem);
    if (!module) {
        return;
    }
    
    QString modName = module->moduleName();
    QString modId = module->moduleId();

    int ret = QMessageBox::question(this, "Delete Module",
        QString("Are you sure you want to delete the module '%1'?").arg(modName),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    
    if (ret == QMessageBox::Yes) {
        ModuleManager* manager = ModuleManager::instance();
        manager->unregisterModule(modId);
        refreshModules();
    }
}

void ModulePanel::onEditModule()
{
    QTreeWidgetItem* selectedItem = m_moduleTree->currentItem();
    if (!selectedItem) {
        return;
    }
    
    ModuleDefinition* module = getModuleFromItem(selectedItem);
    if (module) {
        emit moduleEditRequested(module);
    }
}

void ModulePanel::onModuleDoubleClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    ModuleDefinition* module = getModuleFromItem(item);
    if (module) {
        // Create module instance at center of viewport
        emit moduleInstanceRequested(module, QPointF(0, 0));
    }
}

void ModulePanel::onModuleContextMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = m_moduleTree->itemAt(pos);
    QMenu contextMenu(this);
    
    if (item) {
        ModuleDefinition* module = getModuleFromItem(item);
        if (module) {
            QAction* editAction = contextMenu.addAction("Edit Module");
            QAction* exportAction = contextMenu.addAction("Export Module");
            QAction* deleteAction = contextMenu.addAction("Delete Module");
            
            connect(editAction, &QAction::triggered, this, &ModulePanel::onEditModule);
            connect(exportAction, &QAction::triggered, this, &ModulePanel::onExportModule);
            connect(deleteAction, &QAction::triggered, this, &ModulePanel::onDeleteModule);
            contextMenu.addSeparator();
        }
    }
    
    QAction* refreshAction = contextMenu.addAction("Refresh Modules");
    connect(refreshAction, &QAction::triggered, this, []() {
        ModuleManager::instance()->reloadAllModules();
    });

    QAction* openFolderAction = contextMenu.addAction("Open Modules Folder in Explorer");
    connect(openFolderAction, &QAction::triggered, this, []() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(AppSettings::modulesDirectory()));
    });
    
    contextMenu.exec(m_moduleTree->mapToGlobal(pos));
}

void ModulePanel::onSearchTextChanged(const QString& text)
{
    filterModules(text);
}






