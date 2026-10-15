#include "stdafx.h"
#include "ProjectTreePanel.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QInputDialog>
#include <QtCore/QDebug>

ProjectTreePanel::ProjectTreePanel(QWidget* parent)
    : QWidget(parent)
    , m_projectModel(nullptr)
{
    setupUI();
    setupContextMenu();
}

ProjectTreePanel::~ProjectTreePanel()
{
}

void ProjectTreePanel::setProjectModel(ProjectModel* model)
{
    if (m_projectModel == model) return;
    
    // Disconnect from previous model
    if (m_projectModel) {
        disconnect(m_projectModel, nullptr, this, nullptr);
    }
    
    m_projectModel = model;
    
    if (m_projectModel) {
        // Connect to new model signals
        connect(m_projectModel, &ProjectModel::graphAdded, this, [this](NodeGraph* graph) {
            addGraph(graph->name());
        });
        connect(m_projectModel, &ProjectModel::graphRemoved, this, [this](NodeGraph* graph) {
            removeGraph(graph->name());
        });
        connect(m_projectModel, &ProjectModel::graphRenamed, this, &ProjectTreePanel::renameGraph);
        connect(m_projectModel, &ProjectModel::moduleAdded, this, &ProjectTreePanel::refreshTree);
        connect(m_projectModel, &ProjectModel::moduleRemoved, this, &ProjectTreePanel::refreshTree);
        connect(m_projectModel, &ProjectModel::moduleChanged, this, &ProjectTreePanel::refreshTree);
        
        refreshTree();
    } else {
        m_treeWidget->clear();
    }
}

void ProjectTreePanel::refreshTree()
{
    populateTree();
}

void ProjectTreePanel::addGraph(const QString& name)
{
    QTreeWidgetItem* graphItem = new QTreeWidgetItem(m_treeWidget);
    graphItem->setText(0, name);
    graphItem->setData(0, Qt::UserRole, "graph");
    graphItem->setData(0, Qt::UserRole + 1, name);
    graphItem->setIcon(0, QIcon(":/icons/graph.png")); // TODO: Add actual icon
    
    m_treeWidget->addTopLevelItem(graphItem);
}

void ProjectTreePanel::removeGraph(const QString& name)
{
    QTreeWidgetItem* item = findGraphItem(name);
    if (item) {
        delete item;
    }
}

void ProjectTreePanel::renameGraph(const QString& oldName, const QString& newName)
{
    QTreeWidgetItem* item = findGraphItem(oldName);
    if (item) {
        item->setText(0, newName);
        item->setData(0, Qt::UserRole + 1, newName);
    }
}

void ProjectTreePanel::setupUI()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(5, 5, 5, 5);
    m_layout->setSpacing(5);
    
    // Toolbar buttons
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(5);
    
    m_addButton = new QPushButton("+", this);
    m_addButton->setMaximumWidth(30);
    m_addButton->setToolTip("Add Graph");
    connect(m_addButton, &QPushButton::clicked, this, &ProjectTreePanel::onAddGraphClicked);
    buttonLayout->addWidget(m_addButton);
    
    m_removeButton = new QPushButton("-", this);
    m_removeButton->setMaximumWidth(30);
    m_removeButton->setToolTip("Remove Graph");
    m_removeButton->setEnabled(false);
    connect(m_removeButton, &QPushButton::clicked, this, &ProjectTreePanel::onRemoveGraphClicked);
    buttonLayout->addWidget(m_removeButton);
    
    buttonLayout->addStretch();
    m_layout->addLayout(buttonLayout);
    
    // Tree widget
    m_treeWidget = new QTreeWidget(this);
    m_treeWidget->setHeaderHidden(true);
    m_treeWidget->setRootIsDecorated(false);
    m_treeWidget->setAlternatingRowColors(true);
    
    // Configure tree appearance
    m_treeWidget->setStyleSheet(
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
    
    connect(m_treeWidget, &QTreeWidget::itemDoubleClicked, this, &ProjectTreePanel::onItemDoubleClicked);
    connect(m_treeWidget, &QTreeWidget::itemClicked, this, &ProjectTreePanel::onItemClicked);
    connect(m_treeWidget, &QTreeWidget::customContextMenuRequested, this, &ProjectTreePanel::onContextMenuRequested);
    
    m_treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    
    m_layout->addWidget(m_treeWidget);
    
    // Set widget style
    setStyleSheet(
        "ProjectTreePanel {"
        "    background-color: #2b2b2b;"
        "    color: #ffffff;"
        "}"
        "QPushButton {"
        "    background-color: #404040;"
        "    color: #ffffff;"
        "    border: 1px solid #555555;"
        "    border-radius: 3px;"
        "    padding: 3px;"
        "}"
        "QPushButton:hover {"
        "    background-color: #505050;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #353535;"
        "}"
        "QPushButton:disabled {"
        "    background-color: #333333;"
        "    color: #666666;"
        "}"
    );
}

void ProjectTreePanel::setupContextMenu()
{
    m_contextMenu = new QMenu(this);
    
    m_addAction = m_contextMenu->addAction("Add Graph");
    m_addAction->setIcon(QIcon(":/icons/add.png")); // TODO: Add actual icon
    connect(m_addAction, &QAction::triggered, this, &ProjectTreePanel::onAddGraphClicked);
    
    m_contextMenu->addSeparator();
    
    m_removeAction = m_contextMenu->addAction("Remove Graph");
    m_removeAction->setIcon(QIcon(":/icons/remove.png")); // TODO: Add actual icon
    connect(m_removeAction, &QAction::triggered, this, &ProjectTreePanel::onRemoveGraphClicked);
    
    m_renameAction = m_contextMenu->addAction("Rename Graph");
    m_renameAction->setIcon(QIcon(":/icons/rename.png")); // TODO: Add actual icon
    connect(m_renameAction, &QAction::triggered, this, &ProjectTreePanel::onRenameGraphClicked);
}

void ProjectTreePanel::populateTree()
{
    m_treeWidget->clear();
    
    if (!m_projectModel) return;
    
    // Add project root
    QTreeWidgetItem* projectItem = new QTreeWidgetItem(m_treeWidget);
    projectItem->setText(0, m_projectModel->projectName());
    projectItem->setData(0, Qt::UserRole, "project");
    projectItem->setIcon(0, QIcon(":/icons/project.png")); // TODO: Add actual icon
    
    // Add graphs
    QStringList graphNames = m_projectModel->graphNames();
    for (const QString& graphName : graphNames) {
        addGraph(graphName);
    }

    // Add modules if any
    for (ModuleDefinition* mod : m_projectModel->modules()) {
        if (!mod) continue;
        QTreeWidgetItem* modItem = new QTreeWidgetItem(m_treeWidget);
        modItem->setText(0, QString("[M] %1").arg(mod->moduleName()));
        modItem->setData(0, Qt::UserRole, "module");
        modItem->setData(0, Qt::UserRole + 1, mod->moduleId());
        modItem->setForeground(0, QColor("#CE93D8"));
        modItem->setToolTip(0, QString("Project Module: %1 (%2 in, %3 out ports)").arg(mod->moduleName()).arg(mod->inputPins().size()).arg(mod->outputPins().size()));
        m_treeWidget->addTopLevelItem(modItem);
    }
    
    // Expand project item
    projectItem->setExpanded(true);
}

QTreeWidgetItem* ProjectTreePanel::findGraphItem(const QString& graphName)
{
    for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = m_treeWidget->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toString() == "graph" &&
            item->data(0, Qt::UserRole + 1).toString() == graphName) {
            return item;
        }
    }
    return nullptr;
}

void ProjectTreePanel::onItemDoubleClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "graph") {
        QString graphName = item->data(0, Qt::UserRole + 1).toString();
        emit graphDoubleClicked(graphName);
    } else if (itemType == "module") {
        QString modId = item->data(0, Qt::UserRole + 1).toString();
        emit moduleDoubleClicked(modId);
    }
}

void ProjectTreePanel::onItemClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "graph") {
        QString graphName = item->data(0, Qt::UserRole + 1).toString();
        m_selectedGraph = graphName;
        m_removeButton->setEnabled(true);
        emit graphSelected(graphName);
    } else {
        m_selectedGraph.clear();
        m_removeButton->setEnabled(false);
    }
}

void ProjectTreePanel::onContextMenuRequested(const QPoint& pos)
{
    QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
    
    // Enable/disable context menu actions based on selection
    bool hasSelection = item && item->data(0, Qt::UserRole).toString() == "graph";
    m_removeAction->setEnabled(hasSelection);
    m_renameAction->setEnabled(hasSelection);
    
    m_contextMenu->exec(m_treeWidget->mapToGlobal(pos));
}

void ProjectTreePanel::onAddGraphClicked()
{
    emit addGraphRequested();
}

void ProjectTreePanel::onRemoveGraphClicked()
{
    if (!m_selectedGraph.isEmpty()) {
        emit removeGraphRequested(m_selectedGraph);
    }
}

void ProjectTreePanel::onRenameGraphClicked()
{
    if (!m_selectedGraph.isEmpty()) {
        emit renameGraphRequested(m_selectedGraph);
    }
}
