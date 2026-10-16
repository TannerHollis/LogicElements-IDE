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

ProjectSettingsDialog::ProjectSettingsDialog(ProjectModel* model, const BoardProfile& currentProfile, QWidget* parent)
    : QDialog(parent)
    , m_projectModel(model)
    , m_profile(currentProfile)
    , m_splitter(nullptr)
    , m_filterEdit(nullptr)
    , m_categoryTree(nullptr)
    , m_pageTitleLabel(nullptr)
    , m_stackedWidget(nullptr)
    , m_generalPage(nullptr)
    , m_targetBoardPage(nullptr)
    , m_digitalInputsPage(nullptr)
    , m_digitalOutputsPage(nullptr)
    , m_analogIoPage(nullptr)
    , m_registersPage(nullptr)
    , m_variablesPage(nullptr)
    , m_tagsPage(nullptr)
    , m_customNodesPage(nullptr)
    , m_eventRecorderPage(nullptr)
{
    setWindowTitle("Project Settings & Target Microcontroller");
    resize(960, 680);
    setMinimumSize(820, 560);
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
    m_splitter->setStyleSheet(
        "QSplitter::handle:horizontal { background-color: #3e3e42; width: 5px; }"
        "QSplitter::handle:horizontal:hover { background-color: #007acc; }"
    );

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
    m_filterEdit->setStyleSheet(
        "QLineEdit { background-color: #252526; color: #ffffff; border: 1px solid #3e3e42; "
        "border-radius: 2px; padding: 4px 6px; font-size: 11px; } "
        "QLineEdit:focus { border: 1px solid #007acc; }"
    );
    leftLayout->addWidget(m_filterEdit);

    m_categoryTree = new QTreeWidget(leftContainer);
    m_categoryTree->setMinimumWidth(180);
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setIndentation(16);
    m_categoryTree->setAnimated(true);
    m_categoryTree->setStyleSheet(
        "QTreeWidget { background-color: #1e1e1e; color: #cccccc; border: 1px solid #3e3e42; border-radius: 2px; outline: none; font-size: 11px; }"
        "QTreeWidget::item { padding: 5px 6px; min-height: 22px; }"
        "QTreeWidget::item:hover { background-color: #2a2d2e; color: #ffffff; }"
        "QTreeWidget::item:selected { background-color: #094771; color: #ffffff; border: 1px solid #007acc; }"
    );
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
    m_pageTitleLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #ffffff; padding: 0px 0px 2px 2px;");
    rightLayout->addWidget(m_pageTitleLabel);

    QFrame* divider = new QFrame(rightContainer);
    divider->setFrameShape(QFrame::HLine);
    divider->setFrameShadow(QFrame::Plain);
    divider->setStyleSheet("color: #3e3e42; background-color: #3e3e42; max-height: 1px; min-height: 1px;");
    rightLayout->addWidget(divider);

    m_stackedWidget = new QStackedWidget(rightContainer);
    rightLayout->addWidget(m_stackedWidget, 1);
    m_splitter->addWidget(rightContainer);

    // -------------------------------------------------------------------------
    // Instantiate Modular Settings Pages (Indices 0..9)
    // -------------------------------------------------------------------------
    m_generalPage = new GeneralSettingsPage(m_projectModel, m_stackedWidget);
    m_stackedWidget->addWidget(m_generalPage); // Index 0

    m_targetBoardPage = new TargetBoardPage(m_profile, m_stackedWidget);
    m_stackedWidget->addWidget(m_targetBoardPage); // Index 1

    m_digitalInputsPage = new DigitalInputsPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_digitalInputsPage); // Index 2

    m_digitalOutputsPage = new DigitalOutputsPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_digitalOutputsPage); // Index 3

    m_analogIoPage = new AnalogIoPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_analogIoPage); // Index 4

    m_registersPage = new RegistersPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_registersPage); // Index 5

    m_variablesPage = new VariablesPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_variablesPage); // Index 6

    m_tagsPage = new TagsPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_tagsPage); // Index 7

    m_customNodesPage = new CustomNodesPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_customNodesPage); // Index 8

    m_eventRecorderPage = new EventRecorderPage(m_stackedWidget);
    m_stackedWidget->addWidget(m_eventRecorderPage); // Index 9

    // Populate category tree hierarchy
    QTreeWidgetItem* projCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Project");
    projCat->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* metaItem = new QTreeWidgetItem(projCat, QStringList() << "Project Metadata");
    metaItem->setData(0, Qt::UserRole, 0);

    QTreeWidgetItem* targetItem = new QTreeWidgetItem(projCat, QStringList() << "Target Hardware");
    targetItem->setData(0, Qt::UserRole, 1);

    QTreeWidgetItem* ioCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Board I/O");
    ioCat->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* dinItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Inputs");
    dinItem->setData(0, Qt::UserRole, 2);

    QTreeWidgetItem* doutItem = new QTreeWidgetItem(ioCat, QStringList() << "Digital Outputs");
    doutItem->setData(0, Qt::UserRole, 3);

    QTreeWidgetItem* aioItem = new QTreeWidgetItem(ioCat, QStringList() << "Analog I/O");
    aioItem->setData(0, Qt::UserRole, 4);

    QTreeWidgetItem* memCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Memory & Registers");
    memCat->setData(0, Qt::UserRole, 5);

    QTreeWidgetItem* regItem = new QTreeWidgetItem(memCat, QStringList() << "Dynamic Registers");
    regItem->setData(0, Qt::UserRole, 5);

    QTreeWidgetItem* varItem = new QTreeWidgetItem(memCat, QStringList() << "Global Variables");
    varItem->setData(0, Qt::UserRole, 6);

    QTreeWidgetItem* tagItem = new QTreeWidgetItem(memCat, QStringList() << "Aliases & Tags");
    tagItem->setData(0, Qt::UserRole, 7);

    QTreeWidgetItem* customCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Custom Nodes");
    customCat->setData(0, Qt::UserRole, 8);

    QTreeWidgetItem* recCat = new QTreeWidgetItem(m_categoryTree, QStringList() << "Event Recorder & SER");
    recCat->setData(0, Qt::UserRole, 9);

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
    tipLabel->setStyleSheet("color: #888888; font-size: 11px; font-style: italic;");
    bottomLayout->addWidget(tipLabel);
    bottomLayout->addStretch();

    QPushButton* restoreDefaultsBtn = new QPushButton("Restore Defaults", this);
    QPushButton* applyBtn = new QPushButton("Apply", this);
    QPushButton* okBtn = new QPushButton("Apply and Close", this);
    okBtn->setDefault(true);
    QPushButton* cancelBtn = new QPushButton("Cancel", this);

    QString btnStyle = 
        "QPushButton { background-color: #2d2d30; color: #ffffff; border: 1px solid #3e3e42; border-radius: 2px; padding: 5px 14px; font-size: 11px; min-width: 80px; }"
        "QPushButton:hover { background-color: #3e3e42; border-color: #007acc; }"
        "QPushButton:pressed { background-color: #007acc; }";
    QString okBtnStyle = 
        "QPushButton { background-color: #0e639c; color: #ffffff; border: 1px solid #007acc; border-radius: 2px; padding: 5px 14px; font-size: 11px; min-width: 90px; font-weight: bold; }"
        "QPushButton:hover { background-color: #1177bb; }"
        "QPushButton:pressed { background-color: #005a9e; }";

    restoreDefaultsBtn->setStyleSheet(btnStyle);
    applyBtn->setStyleSheet(btnStyle);
    okBtn->setStyleSheet(okBtnStyle);
    cancelBtn->setStyleSheet(btnStyle);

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

    // Custom Nodes signals
    connect(m_customNodesPage, &CustomNodesPage::addNodeClicked, this, &ProjectSettingsDialog::onAddCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::editNodeClicked, this, &ProjectSettingsDialog::onEditCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::removeNodeClicked, this, &ProjectSettingsDialog::onRemoveCustomNodeClicked);
    connect(m_customNodesPage, &CustomNodesPage::importNodesClicked, this, &ProjectSettingsDialog::onImportCustomNodesClicked);
    connect(m_customNodesPage, &CustomNodesPage::exportNodesClicked, this, &ProjectSettingsDialog::onExportCustomNodesClicked);

    // Event recorder budget signal
    connect(m_eventRecorderPage, &EventRecorderPage::budgetChanged, this, [this]() {
        if (m_eventRecorderPage) {
            m_eventRecorderPage->updateNvramBudgetPreview(m_projectModel, m_profile);
        }
    });
}

void ProjectSettingsDialog::populateAllPages()
{
    if (m_targetBoardPage) m_targetBoardPage->updateSpecsPreview(m_profile);
    if (m_digitalInputsPage) m_digitalInputsPage->populateInputsTable(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->populateOutputsTable(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->populateAnalogsTable(m_profile);
        m_analogIoPage->populateAnalogOutputsTable(m_profile);
    }
    if (m_registersPage) m_registersPage->populateRegistersTable(m_projectModel);
    if (m_variablesPage) m_variablesPage->populateVariablesTable();
    if (m_tagsPage) m_tagsPage->populateTagsTable(m_projectModel);
    if (m_customNodesPage) m_customNodesPage->populateCustomNodesTable(m_profile);
    if (m_eventRecorderPage) m_eventRecorderPage->populateEventRecorderSettings(m_projectModel, m_profile);
}

void ProjectSettingsDialog::saveAllPages()
{
    if (m_digitalInputsPage) m_digitalInputsPage->saveInputs(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->saveOutputs(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->saveAnalogs(m_profile);
        m_analogIoPage->saveAnalogOutputs(m_profile);
    }
    if (m_registersPage) m_registersPage->saveRegisterSettings();
    if (m_variablesPage) m_variablesPage->saveVariableSettings();
    if (m_eventRecorderPage) m_eventRecorderPage->saveEventRecorderSettings(m_projectModel);
    if (m_generalPage) m_generalPage->saveToProject(m_projectModel);
}

void ProjectSettingsDialog::onAddVariableClicked()
{
    if (m_variablesPage) m_variablesPage->onAddVariableClicked();
}

void ProjectSettingsDialog::onRemoveVariableClicked()
{
    if (m_variablesPage) m_variablesPage->onRemoveVariableClicked();
}

void ProjectSettingsDialog::onAddCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->addCustomNode(m_profile);
}

void ProjectSettingsDialog::onEditCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->editCustomNode(m_profile);
}

void ProjectSettingsDialog::onRemoveCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->removeCustomNode(m_profile);
}

void ProjectSettingsDialog::onImportCustomNodesClicked()
{
    if (m_customNodesPage) m_customNodesPage->importCustomNodes(m_profile);
}

void ProjectSettingsDialog::onExportCustomNodesClicked()
{
    if (m_customNodesPage) m_customNodesPage->exportCustomNodes(m_profile);
}

void ProjectSettingsDialog::onBoardComboChanged(int index)
{
    if (index < 0 || !m_targetBoardPage || !m_targetBoardPage->boardCombo()) return;
    QString id = m_targetBoardPage->boardCombo()->itemData(index).toString();

    if (id.startsWith("user:")) {
        QString key = id.mid(5);
        auto configs = BoardProfile::loadUserConfigs();
        if (configs.contains(key)) {
            m_profile = configs[key];
        }
    } else if (id.startsWith("builtin:")) {
        QString key = id.mid(8);
        auto builtins = BoardProfile::builtinProfiles();
        if (builtins.contains(key)) {
            m_profile = builtins[key];
        }
    } else if (id == "stm32") {
        m_profile = BoardProfile::createDefaultSTM32();
    } else if (id == "rp2040") {
        m_profile = BoardProfile::createDefaultRP2040();
    } else if (id == "avr") {
        m_profile = BoardProfile::createDefaultAVR();
    } else if (id == "sim") {
        m_profile = BoardProfile::createDefaultSimulator();
    }

    if (m_projectModel) {
        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            if (!it.value().isEmpty()) {
                m_profile.setPinAlias(it.key(), it.value());
            }
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            m_profile.setPinDebounce(it.key(), it.value());
        }
    }

    populateAllPages();
}

void ProjectSettingsDialog::onLoadProfileClicked()
{
    QString initialDir = BoardProfile::userConfigsDirectory();
    QString file = QFileDialog::getOpenFileName(this, "Open Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        BoardProfile p;
        if (p.loadFromFile(file)) {
            m_profile = p;
            if (m_projectModel) {
                for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
                    if (!it.value().isEmpty()) {
                        m_profile.setPinAlias(it.key(), it.value());
                    }
                }
            }
            if (m_targetBoardPage && m_targetBoardPage->boardCombo()) {
                int customIdx = m_targetBoardPage->boardCombo()->findData("custom");
                if (customIdx >= 0) m_targetBoardPage->boardCombo()->setCurrentIndex(customIdx);
            }
            populateAllPages();
        } else {
            QMessageBox::warning(this, "Load Error", "Failed to parse board profile .leconfig file.");
        }
    }
}

void ProjectSettingsDialog::onSaveProfileClicked()
{
    if (m_digitalInputsPage) m_digitalInputsPage->saveInputs(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->saveOutputs(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->saveAnalogs(m_profile);
        m_analogIoPage->saveAnalogOutputs(m_profile);
    }
    QString initialPath = QDir(BoardProfile::userConfigsDirectory()).filePath(m_profile.name() + ".leconfig");
    QString file = QFileDialog::getSaveFileName(this, "Export Board Configuration", initialPath, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        if (!m_profile.saveToFile(file)) {
            QMessageBox::warning(this, "Export Error", "Failed to write board configuration file.");
        }
    }
}

void ProjectSettingsDialog::onQueryLiveClicked()
{
    emit queryLiveBoardRequested();
    QMessageBox::information(this, "Live Query", "Querying connected microcontroller for hardware capabilities payload...");
}

void ProjectSettingsDialog::accept()
{
    saveAllPages();
    QDialog::accept();
}

void ProjectSettingsDialog::onApplyClicked()
{
    saveAllPages();
}

void ProjectSettingsDialog::onRestoreDefaultsClicked()
{
    int ret = QMessageBox::question(
        this, "Restore Defaults",
        "Are you sure you want to restore the default configuration for the active board profile?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret == QMessageBox::Yes && m_targetBoardPage && m_targetBoardPage->boardCombo()) {
        onBoardComboChanged(m_targetBoardPage->boardCombo()->currentIndex());
    }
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

QString ProjectSettingsDialog::projectName() const
{
    return m_generalPage ? m_generalPage->projectName() : QString();
}

QString ProjectSettingsDialog::projectVersion() const
{
    return m_generalPage ? m_generalPage->projectVersion() : QString();
}

QString ProjectSettingsDialog::projectDescription() const
{
    return m_generalPage ? m_generalPage->projectDescription() : QString();
}

int ProjectSettingsDialog::selectedOptLevel() const
{
    return m_generalPage ? m_generalPage->selectedOptLevel() : 2;
}

int ProjectSettingsDialog::scanRateHz() const
{
    return m_generalPage ? m_generalPage->scanRateHz() : 0;
}

int ProjectSettingsDialog::safetyMarginPct() const
{
    return m_generalPage ? m_generalPage->safetyMarginPct() : 150;
}

QTableWidget* ProjectSettingsDialog::registersTable() const
{
    return m_registersPage ? m_registersPage->registersTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::tagsTable() const
{
    return m_tagsPage ? m_tagsPage->tagsTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::variablesTable() const
{
    return m_variablesPage ? m_variablesPage->variablesTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::analogOutputsTable() const
{
    return m_analogIoPage ? m_analogIoPage->analogOutputsTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::analogInputsTable() const
{
    return m_analogIoPage ? m_analogIoPage->analogInputsTable() : nullptr;
}

QTabWidget* ProjectSettingsDialog::mainTabWidget() const
{
    return m_analogIoPage ? m_analogIoPage->tabWidget() : nullptr;
}

QTableWidget* ProjectSettingsDialog::eventRecorderRegistersTable(int level) const
{
    return m_eventRecorderPage ? m_eventRecorderPage->levelRegistersTable(level) : nullptr;
}

QTableWidget* ProjectSettingsDialog::eventRecorderTriggerTable() const
{
    return m_eventRecorderPage ? m_eventRecorderPage->triggerTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::serRegistersTable() const
{
    return m_eventRecorderPage ? m_eventRecorderPage->serRegistersTable() : nullptr;
}
