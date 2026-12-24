#include "stdafx.h"
#include "ProjectSettingsDialog.h"
#include "settings/GeneralSettingsPage.h"
#include "settings/TargetBoardPage.h"
#include "settings/IoPinPages.h"
#include "settings/MemoryPages.h"
#include "settings/CustomNodesPage.h"
#include "settings/EventRecorderPage.h"
#include "../models/ProjectModel.h"
#include <QtGui/QShowEvent>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>

ProjectSettingsDialog::ProjectSettingsDialog(ProjectModel* model, const BoardProfile& currentProfile, QWidget* parent)
    : QDialog(parent)
    , m_projectModel(model)
    , m_profile(currentProfile)
    , m_projectBoard(currentProfile)
    , m_splitter(nullptr)
    , m_filterEdit(nullptr)
    , m_categoryTree(nullptr)
    , m_pageTitleLabel(nullptr)
    , m_stackedWidget(nullptr)
    , m_generalPage(nullptr)
    , m_targetBoardPage(nullptr)
    , m_registersPage(nullptr)
    , m_variablesPage(nullptr)
    , m_tagsPage(nullptr)
    , m_customNodesPage(nullptr)
    , m_eventRecorderPage(nullptr)
{
    setWindowTitle("Project Settings & Target Microcontroller");
    resize(960, 680);
    setMinimumSize(820, 560);
    if (model) {
        for (const QString& address : model->pinAliases().keys()) {
            if (!m_profile.hasPin(address)) m_otherNames[address] = model->pinAliases()[address];
        }
        for (const QString& address : model->pinDebounceOverrides().keys()) {
            if (!m_profile.hasPin(address)) m_otherDebounces[address] = model->pinDebounceOverrides()[address];
        }
        m_profile.applyOverrides(model->pinAliases(), model->pinDebounceOverrides());
    }
    setupUI();
    populateAllPages();
}

void ProjectSettingsDialog::setupUI()
{
    QVBoxLayout* rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(8);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    // Main horizontal splitter (matching STM32CubeIDE / Eclipse Properties layout)
    m_splitter = new QSplitter(Qt::Horizontal, this);

    // -------------------------------------------------------------------------
    // Left Pane: Search Filter + Category Tree
    // -------------------------------------------------------------------------
    QWidget* leftContainer = new QWidget(m_splitter);
    leftContainer->setMinimumWidth(200);
    QVBoxLayout* leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 4, 0);
    leftLayout->setSpacing(6);

    m_filterEdit = new QLineEdit(leftContainer);
    m_filterEdit->setPlaceholderText("type filter text");
    m_filterEdit->setClearButtonEnabled(true);
    leftLayout->addWidget(m_filterEdit);

    m_categoryTree = new QTreeWidget(leftContainer);
    m_categoryTree->setMinimumWidth(180);
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setIndentation(16);
    m_categoryTree->setAnimated(true);
    leftLayout->addWidget(m_categoryTree, 1);
    m_splitter->addWidget(leftContainer);

    // -------------------------------------------------------------------------
    // Right Pane: Header Title + Divider + Stacked Content Pages
    // -------------------------------------------------------------------------
    QWidget* rightContainer = new QWidget(m_splitter);
    QVBoxLayout* rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(8, 0, 0, 0);
    rightLayout->setSpacing(8);

    m_pageTitleLabel = new QLabel("Project Metadata", rightContainer);
    m_pageTitleLabel->setProperty("role", "title");
    rightLayout->addWidget(m_pageTitleLabel);

    QFrame* divider = new QFrame(rightContainer);
    divider->setObjectName("rule");
    divider->setFixedHeight(1);
    rightLayout->addWidget(divider);

    m_stackedWidget = new QStackedWidget(rightContainer);
    rightLayout->addWidget(m_stackedWidget, 1);
    m_splitter->addWidget(rightContainer);

    // -------------------------------------------------------------------------
    // Instantiate Modular Settings Pages (Indices 0..10)
    // -------------------------------------------------------------------------
    m_generalPage = new GeneralSettingsPage(m_projectModel, m_stackedWidget);
    m_stackedWidget->addWidget(m_generalPage); // Index 0

    m_targetBoardPage = new TargetBoardPage(m_profile, m_stackedWidget);
    m_stackedWidget->addWidget(m_targetBoardPage); // Index 1

    for (PinKind kind : {PinKind::DigitalInput, PinKind::DigitalOutput, PinKind::AnalogInput, PinKind::AnalogOutput}) {
        m_pinPages.append(new PinPage(kind, m_stackedWidget));
        m_stackedWidget->addWidget(m_pinPages.last()); // Index 2..5
    }

    m_registersPage = new RegistersPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_registersPage); // Index 6

    m_variablesPage = new VariablesPage(m_projectModel ? m_projectModel->variables() : nullptr, m_stackedWidget);
    m_stackedWidget->addWidget(m_variablesPage); // Index 7

    m_tagsPage = new TagsPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_tagsPage); // Index 8

    m_customNodesPage = new CustomNodesPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_customNodesPage); // Index 9

    m_eventRecorderPage = new EventRecorderPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_eventRecorderPage); // Index 10

    // Populate category tree hierarchy
    QTreeWidgetItem* projCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Project");
    projCat->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* metaItem = new QTreeWidgetItem(projCat, QStringList() << "Project Metadata");
    metaItem->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* targetItem = new QTreeWidgetItem(projCat, QStringList() << "Target Hardware");
    m_targetItem = targetItem;
    targetItem->setData(0, Qt::UserRole, 1);

    QTreeWidgetItem* ioCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Board I/O");
    ioCat->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* dinItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Inputs");
    dinItem->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* doutItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Outputs");
    doutItem->setData(0, Qt::UserRole, 3);

    QTreeWidgetItem* ainItem = new QTreeWidgetItem(ioCat, QStringList() << "Analog Inputs");
    ainItem->setData(0, Qt::UserRole, 4);

    QTreeWidgetItem* aoutItem = new QTreeWidgetItem(ioCat, QStringList() << "Analog Outputs");
    aoutItem->setData(0, Qt::UserRole, 5);

    QTreeWidgetItem* memCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Memory & Registers");
    memCat->setData(0, Qt::UserRole, 6);

    QTreeWidgetItem* regItem = new QTreeWidgetItem(memCat, QStringList() << "Dynamic Registers");
    regItem->setData(0, Qt::UserRole, 6);

    QTreeWidgetItem* varItem = new QTreeWidgetItem(memCat, QStringList() << "Global Variables");
    varItem->setData(0, Qt::UserRole, 7);

    QTreeWidgetItem* tagItem = new QTreeWidgetItem(memCat, QStringList() << "Aliases & Tags");
    tagItem->setData(0, Qt::UserRole, 8);

    QTreeWidgetItem* customCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Custom Nodes");
    customCat->setData(0, Qt::UserRole, 9);

    QTreeWidgetItem* recCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Event Recorder & SER");
    recCat->setData(0, Qt::UserRole, 10);

    // Tree navigation & filter connections
    connect(m_categoryTree, &QTreeWidget::currentItemChanged, this, &ProjectSettingsDialog::onCategoryTreeItemChanged);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &ProjectSettingsDialog::onFilterTextChanged);

    m_categoryTree->expandAll();
    m_categoryTree->setCurrentItem(metaItem);

    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setCollapsible(0, false);
    m_splitter->setCollapsible(1, false);
    m_splitter->setSizes(QList<int>() << 230 << 710);
    rootLayout->addWidget(m_splitter, 1);

    // Bottom action bar
    QHBoxLayout* bottomLayout = new QHBoxLayout();
    bottomLayout->setContentsMargins(0, 4, 0, 0);
    bottomLayout->setSpacing(8);

    QLabel* tipLabel = new QLabel("Configure project metadata, MCU hardware limits, pin aliases, and storage budgets.", this);
    tipLabel->setProperty("role", "muted");
    bottomLayout->addWidget(tipLabel);
    bottomLayout->addStretch();

    QPushButton* restoreDefaultsBtn = new QPushButton("Restore Defaults", this);
    QPushButton* applyBtn = new QPushButton("Apply", this);
    QPushButton* okBtn = new QPushButton("Apply and Close", this);
    okBtn->setDefault(true);
    QPushButton* cancelBtn = new QPushButton("Cancel", this);

    okBtn->setProperty("primary", true);

    connect(restoreDefaultsBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onRestoreDefaultsClicked);
    connect(applyBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::onApplyClicked);
    connect(okBtn, &QPushButton::clicked, this, &ProjectSettingsDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    bottomLayout->addWidget(restoreDefaultsBtn);
    bottomLayout->addWidget(applyBtn);
    bottomLayout->addWidget(okBtn);
    bottomLayout->addWidget(cancelBtn);
    rootLayout->addLayout(bottomLayout);

    // Target Board signals
    connect(m_targetBoardPage, &TargetBoardPage::boardChanged, this, &ProjectSettingsDialog::onBoardComboChanged);
    connect(m_targetBoardPage, &TargetBoardPage::loadProfileClicked, this, &ProjectSettingsDialog::onLoadProfileClicked);
    connect(m_targetBoardPage, &TargetBoardPage::saveProfileClicked, this, &ProjectSettingsDialog::onSaveProfileClicked);
    connect(m_targetBoardPage, &TargetBoardPage::queryLiveClicked, this, &ProjectSettingsDialog::onQueryLiveClicked);
    connect(m_targetBoardPage, &TargetBoardPage::keepClicked, this, [this] {
        m_targetBoardPage->selectData("custom");
        useBoard(m_projectBoard);
        m_switched = false;
        updateReview();
    });

    // Custom Nodes signals
    connect(m_customNodesPage, &CustomNodesPage::addNodeClicked, this, &ProjectSettingsDialog::onAddCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::editNodeClicked, this, &ProjectSettingsDialog::onEditCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::removeNodeClicked, this, &ProjectSettingsDialog::onRemoveCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::importNodesClicked, this, &ProjectSettingsDialog::onImportCustomNodesClicked);
    connect(m_customNodesPage, &CustomNodesPage::exportNodesClicked, this, &ProjectSettingsDialog::onExportCustomNodesClicked);

    // Event recorder budget signal
    connect(m_eventRecorderPage, &EventRecorderPage::budgetChanged, this, [this]() {
        if (m_eventRecorderPage) {
            m_eventRecorderPage->updateMemoryBudget(m_projectModel, m_profile);
        }
    });
}

// Note: Board profile lifecycle methods (populateAllPages, saveAllPages, onAddVariableClicked,
// onRemoveVariableClicked, onAddCustomNodeClicked, onEditCustomNodeClicked, onRemoveCustomNodeClicked,
// onImportCustomNodesClicked, onExportCustomNodesClicked, onBoardComboChanged, onLoadProfileClicked,
// onSaveProfileClicked, onQueryLiveClicked, onRestoreDefaultsClicked, and page accessors)
// have been decomposed into ProjectSettingsDialog_Profiles.cpp.

void ProjectSettingsDialog::accept()
{
    saveAllPages();
    if (boardChanged() && !confirmBoardChange()) {
        showTargetHardware();
        return;
    }
    QDialog::accept();
}

bool ProjectSettingsDialog::boardChanged() const
{
    // Saving the pin pages alters the profile too, so only a board that was picked counts
    return m_switched && !BoardChange::sameBoard(m_projectBoard, m_profile);
}

void ProjectSettingsDialog::setReviewer(std::function<BoardChange(const BoardProfile&)> reviewer)
{
    m_reviewer = std::move(reviewer);
    updateReview();
}

void ProjectSettingsDialog::updateReview()
{
    if (!m_targetBoardPage) return;
    if (!boardChanged()) {
        m_change = {};
        m_targetBoardPage->hideReview();
        return;
    }
    m_change = m_reviewer ? m_reviewer(m_profile) : BoardChange::compare(m_projectBoard, m_profile);
    m_targetBoardPage->showReview(m_change.toHtml(m_projectBoard.name(), m_profile.name()), m_projectBoard.name());
}

bool ProjectSettingsDialog::confirmBoardChange()
{
    // Title and text after the parent: a title in the constructor comes before the frame is replaced
    QMessageBox box(this);
    box.setObjectName("changeBoardDialog");
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle("Change the Board");
    box.setText(m_projectBoard.name() == m_profile.name()
                    ? QString("Replace the profile of %1 with another one of the same name?").arg(m_profile.name())
                    : QString("Change the board of this project from %1 to %2?").arg(m_projectBoard.name(), m_profile.name()));
    QStringList details;
    if (!m_change.problems.isEmpty()) {
        details << QString("The circuit doesn't fit on it yet (%1). The log lists what to change.")
                       .arg(m_change.problems.size() == 1 ? QString("1 problem") : QString("%1 problems").arg(m_change.problems.size()));
    }
    details << m_change.resets;
    box.setInformativeText(details.join("\n\n"));
    QPushButton* change = box.addButton("Change Board", QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(change);
    box.exec();
    return box.clickedButton() == change;
}

void ProjectSettingsDialog::proposeBoard(const BoardProfile& board, const QString& kind)
{
    if (kind == "live") {
        setLiveBoard(board);
    } else {
        m_fileBoard = board;
        m_targetBoardPage->setExtraBoard("file", board.name());
    }
    m_targetBoardPage->selectData(kind);
    m_switched = true;
    useBoard(board);
    showTargetHardware();
}

void ProjectSettingsDialog::setLiveBoard(const BoardProfile& board)
{
    if (board.name().isEmpty()) return;
    m_liveBoard = board;
    m_targetBoardPage->setExtraBoard("live", board.name());
}

void ProjectSettingsDialog::setBoardConnected(bool connected)
{
    if (!m_targetBoardPage) return;
    m_targetBoardPage->queryLiveButton()->setEnabled(connected);
    m_targetBoardPage->queryLiveButton()->setToolTip(connected ? "Ask the connected board what it is, and offer it here"
                                                               : "Connect a board first");
}

void ProjectSettingsDialog::showTargetHardware()
{
    if (m_targetItem) m_categoryTree->setCurrentItem(m_targetItem);
}

void ProjectSettingsDialog::onApplyClicked()
{
    saveAllPages();
}

void ProjectSettingsDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (m_splitter) {
        QList<int> sizes = m_splitter->sizes();
        if (sizes.size() >= 2 && sizes[0] < 200) {
            int total = sizes[0] + sizes[1];
            if (total <= 0) total = width();
            int leftW = 230;
            int rightW = qMax(400, total - leftW);
            m_splitter->setSizes(QList<int>() << leftW << rightW);
        }
    }
}

void ProjectSettingsDialog::onCategoryTreeItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous)
{
    Q_UNUSED(previous);
    if (!current || !m_stackedWidget) return;

    int pageIndex = current->data(0, Qt::UserRole).toInt();
    if (pageIndex >= 0 && pageIndex < m_stackedWidget->count()) {
        m_stackedWidget->setCurrentIndex(pageIndex);

        QString title;
        if (current->parent()) {
            title = QString("%1 — %2").arg(current->parent()->text(0), current->text(0));
        } else {
            title = current->text(0);
        }
        if (m_pageTitleLabel) {
            m_pageTitleLabel->setText(title);
        }
    }
}

void ProjectSettingsDialog::onFilterTextChanged(const QString& text)
{
    QString filter = text.trimmed();
    std::function<bool(QTreeWidgetItem*)> filterItem = [&](QTreeWidgetItem* item) -> bool {
        bool matches = item->text(0).contains(filter, Qt::CaseInsensitive);
        bool childMatches = false;
        for (int i = 0; i < item->childCount(); ++i) {
            if (filterItem(item->child(i))) {
                childMatches = true;
            }
        }
        bool visible = filter.isEmpty() || matches || childMatches;
        item->setHidden(!visible);
        if (visible && !filter.isEmpty()) {
            item->setExpanded(true);
        }
        return visible;
    };

    if (m_categoryTree) {
        for (int i = 0; i < m_categoryTree->topLevelItemCount(); ++i) {
            filterItem(m_categoryTree->topLevelItem(i));
        }
    }
}

