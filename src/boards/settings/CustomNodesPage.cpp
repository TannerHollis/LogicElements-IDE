#include "stdafx.h"
#include "CustomNodesPage.h"
#include "../CustomNodeEditorDialog.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>

CustomNodesPage::CustomNodesPage(QWidget* parent)
    : QWidget(parent)
    , m_customNodesTable(nullptr)
{
    setupUI();
}

void CustomNodesPage::setupUI()
{
    QVBoxLayout* customLayout = new QVBoxLayout(this);
    customLayout->setSpacing(8);
    customLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* customNote = new QLabel("Hardware-specific custom nodes provided by this board profile:", this);
    customNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    customLayout->addWidget(customNote);

    m_customNodesTable = new QTableWidget(this);
    m_customNodesTable->setColumnCount(6);
    m_customNodesTable->setHorizontalHeaderLabels(QStringList() << "Type ID" << "Display Name" << "Category" << "Inputs" << "Outputs" << "Fn ID");
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_customNodesTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_customNodesTable->verticalHeader()->setVisible(false);
    m_customNodesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_customNodesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_customNodesTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                      "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    customLayout->addWidget(m_customNodesTable, 1);

    QHBoxLayout* customBtnRow = new QHBoxLayout();
    QPushButton* addNodeBtn = new QPushButton("+ Add Custom Node...", this);
    QPushButton* editNodeBtn = new QPushButton("Edit Node...", this);
    QPushButton* removeNodeBtn = new QPushButton("- Remove Node", this);
    QPushButton* importNodeBtn = new QPushButton("Import JSON...", this);
    QPushButton* exportNodeBtn = new QPushButton("Export JSON...", this);
    connect(addNodeBtn, &QPushButton::clicked, this, &CustomNodesPage::addNodeClicked);
    connect(editNodeBtn, &QPushButton::clicked, this, &CustomNodesPage::editNodeClicked);
    connect(removeNodeBtn, &QPushButton::clicked, this, &CustomNodesPage::removeNodeClicked);
    connect(importNodeBtn, &QPushButton::clicked, this, &CustomNodesPage::importNodesClicked);
    connect(exportNodeBtn, &QPushButton::clicked, this, &CustomNodesPage::exportNodesClicked);
    customBtnRow->addWidget(addNodeBtn);
    customBtnRow->addWidget(editNodeBtn);
    customBtnRow->addWidget(removeNodeBtn);
    customBtnRow->addWidget(importNodeBtn);
    customBtnRow->addWidget(exportNodeBtn);
    customBtnRow->addStretch();
    customLayout->addLayout(customBtnRow);
}

void CustomNodesPage::populateCustomNodesTable(const BoardProfile& profile)
{
    if (!m_customNodesTable) return;
    m_customNodesTable->setRowCount(0);

    const auto& nodes = profile.customNodes();
    m_customNodesTable->setRowCount(nodes.size());

    for (int i = 0; i < nodes.size(); ++i) {
        const auto& def = nodes[i];
        QTableWidgetItem* idItem = new QTableWidgetItem(def.typeId);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 0, idItem);

        QTableWidgetItem* nameItem = new QTableWidgetItem(def.displayName);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 1, nameItem);

        QTableWidgetItem* catItem = new QTableWidgetItem(def.category);
        catItem->setFlags(catItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 2, catItem);

        QStringList inList;
        for (const auto& pin : def.inputs) inList.append(pin.name);
        QTableWidgetItem* inItem = new QTableWidgetItem(inList.join(", "));
        inItem->setFlags(inItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 3, inItem);

        QStringList outList;
        for (const auto& pin : def.outputs) outList.append(pin.name);
        QTableWidgetItem* outItem = new QTableWidgetItem(outList.join(", "));
        outItem->setFlags(outItem->flags() & ~Qt::ItemIsEditable);
        m_customNodesTable->setItem(i, 4, outItem);

        QTableWidgetItem* fnItem = new QTableWidgetItem(QString::number(def.functionId));
        fnItem->setFlags(fnItem->flags() & ~Qt::ItemIsEditable);
        fnItem->setTextAlignment(Qt::AlignCenter);
        m_customNodesTable->setItem(i, 5, fnItem);
    }
}

void CustomNodesPage::addCustomNode(BoardProfile& profile)
{
    CustomNodeEditorDialog dlg(CustomNodeDefinition(), this);
    if (dlg.exec() == QDialog::Accepted) {
        profile.addCustomNode(dlg.definition());
        populateCustomNodesTable(profile);
    }
}

void CustomNodesPage::editCustomNode(BoardProfile& profile)
{
    if (!m_customNodesTable) return;
    int row = m_customNodesTable->currentRow();
    if (row < 0 || row >= profile.customNodes().size()) {
        QMessageBox::information(this, "Edit Custom Node", "Please select a custom node to edit.");
        return;
    }
    CustomNodeDefinition def = profile.customNodes()[row];
    CustomNodeEditorDialog dlg(def, this);
    if (dlg.exec() == QDialog::Accepted) {
        profile.addCustomNode(dlg.definition());
        populateCustomNodesTable(profile);
    }
}

void CustomNodesPage::removeCustomNode(BoardProfile& profile)
{
    if (!m_customNodesTable) return;
    int row = m_customNodesTable->currentRow();
    if (row < 0 || row >= profile.customNodes().size()) {
        return;
    }
    QString typeId = profile.customNodes()[row].typeId;
    profile.removeCustomNode(typeId);
    populateCustomNodesTable(profile);
}

void CustomNodesPage::importCustomNodes(BoardProfile& profile)
{
    QString file = QFileDialog::getOpenFileName(this, "Import Custom Nodes JSON", "", "Node JSON (*.json)");
    if (!file.isEmpty()) {
        bool ok = false;
        QList<CustomNodeDefinition> list = CustomNodeDefinition::loadPackageFromFile(file, &ok);
        if (ok && !list.isEmpty()) {
            for (const auto& def : list) {
                profile.addCustomNode(def);
            }
            populateCustomNodesTable(profile);
            QMessageBox::information(this, "Import Successful", QString("Imported %1 custom node definition(s).").arg(list.size()));
        } else {
            QMessageBox::warning(this, "Import Failed", "Failed to parse valid custom node definitions from JSON file.");
        }
    }
}

void CustomNodesPage::exportCustomNodes(const BoardProfile& profile)
{
    if (profile.customNodes().isEmpty()) {
        QMessageBox::information(this, "Export Custom Nodes", "Current profile has no custom nodes to export.");
        return;
    }
    QString file = QFileDialog::getSaveFileName(this, "Export Custom Nodes JSON", QString("%1_custom_nodes.json").arg(profile.name()), "Node JSON (*.json)");
    if (!file.isEmpty()) {
        if (CustomNodeDefinition::savePackageToFile(file, profile.customNodes())) {
            QMessageBox::information(this, "Export Successful", QString("Exported %1 custom node definition(s) to:\n%2").arg(profile.customNodes().size()).arg(file));
        }
    }
}
