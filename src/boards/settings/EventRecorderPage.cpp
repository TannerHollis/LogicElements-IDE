#include "stdafx.h"
#include "EventRecorderPage.h"
#include "../../models/ProjectModel.h"
#include "../../models/NodeGraph.h"
#include "../../elements/LogicNodes.h"
#include "../../nodes/NodeConnection.h"
#include "../../nodes/NodePin.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QTabWidget>

EventRecorderPage::EventRecorderPage(QWidget* parent)
    : QWidget(parent)
    , m_eventRecEnableCheck(nullptr)
    , m_eventRecTriggerStatusLabel(nullptr)
    , m_eventRecTriggerTable(nullptr)
    , m_nvramBudgetLabel(nullptr)
    , m_serEnableCheck(nullptr)
    , m_serCapacitySpin(nullptr)
    , m_serRegistersTable(nullptr)
{
    for (int i = 0; i < 3; ++i) {
        m_levelEnableCheck[i] = nullptr;
        m_levelRateDivSpin[i] = nullptr;
        m_levelLengthSpin[i] = nullptr;
        m_levelPreTriggerSpin[i] = nullptr;
        m_levelRegistersTable[i] = nullptr;
    }
    setupUI();
}

void EventRecorderPage::setupUI()
{
    QVBoxLayout* tabLayout = new QVBoxLayout(this);
    tabLayout->setSpacing(6);
    tabLayout->setContentsMargins(0, 0, 0, 0);

    QTabWidget* recSubTabs = new QTabWidget(this);
    recSubTabs->setStyleSheet(
        "QTabWidget::pane { border: 1px solid #3e3e42; background-color: #1e1e1e; }"
        "QTabBar::tab { background: #252526; color: #cccccc; border: 1px solid #3e3e42; border-bottom: none; padding: 6px 16px; font-weight: 500; min-height: 20px; }"
        "QTabBar::tab:selected { background: #1e1e1e; color: #ffffff; border-top: 2px solid #007acc; font-weight: bold; }"
        "QTabBar::tab:hover:!selected { background: #2d2d30; color: #ffffff; }"
    );

    // 1. Oscillography Sub-Tab (Disturbance Waveforms)
    QWidget* oscSubTab = new QWidget(recSubTabs);
    QVBoxLayout* oscLayout = new QVBoxLayout(oscSubTab);
    oscLayout->setSpacing(8);
    oscLayout->setContentsMargins(8, 8, 8, 8);

    // Trigger Overview Group
    QGroupBox* triggerGroup = new QGroupBox("Disturbance Waveform Recording & Triggers", oscSubTab);
    QVBoxLayout* trigVBox = new QVBoxLayout(triggerGroup);
    trigVBox->setSpacing(6);

    m_eventRecEnableCheck = new QCheckBox("Enable Event Recorder (Disturbance Waveform Recording)", triggerGroup);
    m_eventRecEnableCheck->setStyleSheet("font-weight: bold; color: #64b5f6;");
    trigVBox->addWidget(m_eventRecEnableCheck);

    m_eventRecTriggerStatusLabel = new QLabel("Trigger blocks configured in circuit ('EVENT_REC_TRIG'):", triggerGroup);
    m_eventRecTriggerStatusLabel->setStyleSheet("color: #b0bec5; font-size: 11px;");
    trigVBox->addWidget(m_eventRecTriggerStatusLabel);

    m_eventRecTriggerTable = new QTableWidget(triggerGroup);
    m_eventRecTriggerTable->setColumnCount(5);
    m_eventRecTriggerTable->setHorizontalHeaderLabels(QStringList() << "Block Title" << "Target Level" << "Trigger Edge" << "Input Signal Source" << "Sheet");
    m_eventRecTriggerTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_eventRecTriggerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_eventRecTriggerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_eventRecTriggerTable->setAlternatingRowColors(true);
    m_eventRecTriggerTable->setMaximumHeight(100);
    trigVBox->addWidget(m_eventRecTriggerTable);
    oscLayout->addWidget(triggerGroup);

    // Recording Levels (Up to 3 levels)
    QTabWidget* levelsTab = new QTabWidget(oscSubTab);
    for (int l = 0; l < 3; ++l) {
        QWidget* lvlWidget = new QWidget(levelsTab);
        QVBoxLayout* lvlVBox = new QVBoxLayout(lvlWidget);
        lvlVBox->setSpacing(6);
        lvlVBox->setContentsMargins(6, 6, 6, 6);

        QHBoxLayout* cfgRow = new QHBoxLayout();
        m_levelEnableCheck[l] = new QCheckBox(QString("Enable Level %1 Recording").arg(l + 1), lvlWidget);
        m_levelEnableCheck[l]->setStyleSheet("font-weight: bold; color: #81c784;");
        cfgRow->addWidget(m_levelEnableCheck[l]);

        cfgRow->addWidget(new QLabel("Decimation:", lvlWidget));
        m_levelRateDivSpin[l] = new QSpinBox(lvlWidget);
        m_levelRateDivSpin[l]->setRange(1, 1024);
        m_levelRateDivSpin[l]->setValue(l == 0 ? 1 : (l == 1 ? 4 : 8));
        m_levelRateDivSpin[l]->setSuffix(" scans");
        cfgRow->addWidget(m_levelRateDivSpin[l]);

        cfgRow->addWidget(new QLabel("Capacity:", lvlWidget));
        m_levelLengthSpin[l] = new QSpinBox(lvlWidget);
        m_levelLengthSpin[l]->setRange(8, 2048);
        m_levelLengthSpin[l]->setValue(32);
        m_levelLengthSpin[l]->setSuffix(" samples");
        cfgRow->addWidget(m_levelLengthSpin[l]);

        cfgRow->addWidget(new QLabel("Pre-Trigger:", lvlWidget));
        m_levelPreTriggerSpin[l] = new QSpinBox(lvlWidget);
        m_levelPreTriggerSpin[l]->setRange(0, 1024);
        m_levelPreTriggerSpin[l]->setValue(8);
        m_levelPreTriggerSpin[l]->setSuffix(" samples");
        cfgRow->addWidget(m_levelPreTriggerSpin[l]);
        cfgRow->addStretch();
        lvlVBox->addLayout(cfgRow);

        QLabel* tableTitle = new QLabel(QString("Monitored Registers Assigned to Level %1 (Registers Only):").arg(l + 1), lvlWidget);
        tableTitle->setStyleSheet("color: #90caf9; font-weight: bold; font-size: 11px;");
        lvlVBox->addWidget(tableTitle);

        m_levelRegistersTable[l] = new QTableWidget(lvlWidget);
        m_levelRegistersTable[l]->setColumnCount(4);
        m_levelRegistersTable[l]->setHorizontalHeaderLabels(QStringList() << "Register Type" << "Address" << "Alias / Name" << "Sheet");
        m_levelRegistersTable[l]->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_levelRegistersTable[l]->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_levelRegistersTable[l]->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_levelRegistersTable[l]->setAlternatingRowColors(true);
        lvlVBox->addWidget(m_levelRegistersTable[l], 1);

        QLabel* hintLabel = new QLabel("Tip: Click registers in canvas Event Recorder Overlay mode to toggle assignment to this level.", lvlWidget);
        hintLabel->setStyleSheet("color: #757575; font-size: 10px; font-style: italic;");
        lvlVBox->addWidget(hintLabel);

        connect(m_levelRateDivSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
        connect(m_levelLengthSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
        connect(m_levelPreTriggerSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
        connect(m_levelEnableCheck[l], &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);

        levelsTab->addTab(lvlWidget, QString("Level %1").arg(l + 1));
    }
    oscLayout->addWidget(levelsTab, 1);
    recSubTabs->addTab(oscSubTab, "Oscillography (Waveforms)");

    // 2. Sequence of Events Recorder (SER) Sub-Tab
    QWidget* serSubTab = new QWidget(recSubTabs);
    QVBoxLayout* serLayout = new QVBoxLayout(serSubTab);
    serLayout->setSpacing(8);
    serLayout->setContentsMargins(8, 8, 8, 8);

    QGroupBox* serGroup = new QGroupBox("Sequence of Events Recorder (SER)", serSubTab);
    QVBoxLayout* serVBox = new QVBoxLayout(serGroup);
    serVBox->setSpacing(8);

    QHBoxLayout* serRow = new QHBoxLayout();
    m_serEnableCheck = new QCheckBox("Enable SER Event Buffer", serGroup);
    m_serEnableCheck->setChecked(true);
    m_serEnableCheck->setStyleSheet("font-weight: bold; color: #ffb74d;");
    serRow->addWidget(m_serEnableCheck);

    serRow->addWidget(new QLabel("Event Buffer Capacity:", serGroup));
    m_serCapacitySpin = new QSpinBox(serGroup);
    m_serCapacitySpin->setRange(16, 512);
    m_serCapacitySpin->setValue(64);
    m_serCapacitySpin->setSuffix(" events");
    serRow->addWidget(m_serCapacitySpin);
    serRow->addStretch();
    serVBox->addLayout(serRow);

    QLabel* serTableTitle = new QLabel("Monitored Boolean Registers Assigned to SER:", serGroup);
    serTableTitle->setStyleSheet("color: #ffb74d; font-weight: bold; font-size: 11px;");
    serVBox->addWidget(serTableTitle);

    m_serRegistersTable = new QTableWidget(serGroup);
    m_serRegistersTable->setColumnCount(4);
    m_serRegistersTable->setHorizontalHeaderLabels(QStringList() << "Address" << "Alias / Name" << "Transition Edge" << "Sheet");
    m_serRegistersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_serRegistersTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_serRegistersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_serRegistersTable->setAlternatingRowColors(true);
    serVBox->addWidget(m_serRegistersTable, 1);

    QLabel* serHintLabel = new QLabel("Tip: Click boolean registers in canvas SER Overlay mode to cycle: Rising -> Falling -> Both -> Off.", serGroup);
    serHintLabel->setStyleSheet("color: #757575; font-size: 10px; font-style: italic;");
    serVBox->addWidget(serHintLabel);

    connect(m_serEnableCheck, &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);
    connect(m_serCapacitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
    serLayout->addWidget(serGroup, 1);
    recSubTabs->addTab(serSubTab, "Sequence of Events (SER)");

    // 3. NVRAM Storage Budget Sub-Tab
    QWidget* budgetSubTab = new QWidget(recSubTabs);
    QVBoxLayout* budgetLayout = new QVBoxLayout(budgetSubTab);
    budgetLayout->setSpacing(8);
    budgetLayout->setContentsMargins(8, 8, 8, 8);

    QGroupBox* budgetGroup = new QGroupBox("Hardware NVRAM Allocation & Budget Preview", budgetSubTab);
    QVBoxLayout* bLayout = new QVBoxLayout(budgetGroup);
    m_nvramBudgetLabel = new QLabel(budgetGroup);
    m_nvramBudgetLabel->setWordWrap(true);
    m_nvramBudgetLabel->setStyleSheet("padding: 8px; font-family: monospace; font-size: 11px;");
    bLayout->addWidget(m_nvramBudgetLabel);
    budgetLayout->addWidget(budgetGroup);
    budgetLayout->addStretch();
    recSubTabs->addTab(budgetSubTab, "NVRAM Budget");

    tabLayout->addWidget(recSubTabs);
    connect(m_eventRecEnableCheck, &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);
}

