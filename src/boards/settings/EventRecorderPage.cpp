#include "stdafx.h"
#include "EventRecorderPage.h"
#include "../../widgets/Tables.h"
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
    , m_memoryBudgetLabel(nullptr)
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

namespace {

QSpinBox* makeSpin(int lowest, int highest, int value, const QString& suffix, QWidget* parent)
{
    auto* spin = new QSpinBox(parent);
    spin->setRange(lowest, highest);
    spin->setValue(value);
    spin->setSuffix(suffix);
    return spin;
}

QLabel* makeLabel(const QString& text, const char* role, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("role", role);
    return label;
}

/** A page of the tabs, with its layout */
QVBoxLayout* makePage(int margin, int spacing)
{
    auto* layout = new QVBoxLayout(new QWidget());
    layout->setSpacing(spacing);
    layout->setContentsMargins(margin, margin, margin, margin);
    return layout;
}

} // namespace

void EventRecorderPage::setupUI()
{
    QVBoxLayout* tabLayout = new QVBoxLayout(this);
    tabLayout->setSpacing(6);
    tabLayout->setContentsMargins(0, 0, 0, 0);

    QTabWidget* recSubTabs = new QTabWidget(this);
    recSubTabs->addTab(makeWaveformTab(), "Oscillography (Waveforms)");
    recSubTabs->addTab(makeSerTab(), "Sequence of Events (SER)");
    recSubTabs->addTab(makeBudgetTab(), "Memory Budget");
    tabLayout->addWidget(recSubTabs);
}

QWidget* EventRecorderPage::makeWaveformTab()
{
    QVBoxLayout* layout = makePage(8, 8);
    layout->addWidget(makeTriggerGroup());

    QTabWidget* levelsTab = new QTabWidget();
    for (int l = 0; l < 3; ++l) levelsTab->addTab(makeLevelTab(l), QString("Level %1").arg(l + 1));
    layout->addWidget(levelsTab, 1);
    return layout->parentWidget();
}

QGroupBox* EventRecorderPage::makeTriggerGroup()
{
    QGroupBox* group = new QGroupBox("Disturbance Waveform Recording && Triggers");
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(6);

    m_eventRecEnableCheck = new QCheckBox("Enable Event Recorder (Disturbance Waveform Recording)", group);
    m_eventRecEnableCheck->setProperty("role", "heading");
    connect(m_eventRecEnableCheck, &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);
    layout->addWidget(m_eventRecEnableCheck);

    m_eventRecTriggerStatusLabel = makeLabel("Trigger blocks configured in circuit ('EVENT_REC_TRIG'):", "muted", group);
    layout->addWidget(m_eventRecTriggerStatusLabel);

    m_eventRecTriggerTable = makeReadOnlyTable({"Block Title", "Target Level", "Trigger Edge", "Input Signal Source", "Sheet"}, group);
    m_eventRecTriggerTable->setMaximumHeight(100);
    layout->addWidget(m_eventRecTriggerTable);
    return group;
}

QWidget* EventRecorderPage::makeLevelTab(int l)
{
    QVBoxLayout* layout = makePage(6, 6);
    QWidget* page = layout->parentWidget();

    QHBoxLayout* settings = new QHBoxLayout();
    m_levelEnableCheck[l] = new QCheckBox(QString("Enable Level %1 Recording").arg(l + 1), page);
    m_levelEnableCheck[l]->setProperty("role", "muted");
    connect(m_levelEnableCheck[l], &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);
    settings->addWidget(m_levelEnableCheck[l]);

    const auto addSpin = [settings, page](const QString& label, QSpinBox* spin) {
        settings->addWidget(new QLabel(label, page));
        settings->addWidget(spin);
        return spin;
    };
    m_levelRateDivSpin[l] = addSpin("Decimation:", makeSpin(1, 1024, kUsualRateDiv[l], " scans", page));
    m_levelLengthSpin[l] = addSpin("Capacity:", makeSpin(8, 2048, 32, " samples", page));
    m_levelPreTriggerSpin[l] = addSpin("Pre-Trigger:", makeSpin(0, 1024, 8, " samples", page));
    settings->addStretch();
    layout->addLayout(settings);

    // At least one sample has to come after the trigger
    auto limitPreTrigger = [this, l]() { m_levelPreTriggerSpin[l]->setMaximum(m_levelLengthSpin[l]->value() - 1); };
    connect(m_levelLengthSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, limitPreTrigger);
    limitPreTrigger();
    for (QSpinBox* spin : {m_levelRateDivSpin[l], m_levelLengthSpin[l], m_levelPreTriggerSpin[l]}) {
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
    }

    layout->addWidget(makeLabel(QString("Monitored Registers Assigned to Level %1 (Registers Only):").arg(l + 1), "muted", page));
    m_levelRegistersTable[l] = makeReadOnlyTable({"Register Type", "Address", "Alias / Name", "Sheet"}, page);
    layout->addWidget(m_levelRegistersTable[l], 1);
    layout->addWidget(makeLabel("Tip: Click registers in canvas Event Recorder Overlay mode to toggle assignment to this level.", "muted", page));
    return page;
}

QWidget* EventRecorderPage::makeSerTab()
{
    QVBoxLayout* pageLayout = makePage(8, 8);
    QGroupBox* group = new QGroupBox("Sequence of Events Recorder (SER)");
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(8);

    QHBoxLayout* settings = new QHBoxLayout();
    m_serEnableCheck = new QCheckBox("List changes on the board", group);
    m_serEnableCheck->setChecked(true);
    m_serEnableCheck->setProperty("role", "heading");
    connect(m_serEnableCheck, &QCheckBox::toggled, this, &EventRecorderPage::budgetChanged);
    settings->addWidget(m_serEnableCheck);

    settings->addWidget(new QLabel("Changes to keep:", group));
    m_serCapacitySpin = makeSpin(16, 512, 64, " changes", group);
    connect(m_serCapacitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &EventRecorderPage::budgetChanged);
    settings->addWidget(m_serCapacitySpin);
    settings->addStretch();
    layout->addLayout(settings);

    layout->addWidget(makeLabel("Marked signals:", "heading", group));
    m_serRegistersTable = makeReadOnlyTable({"Address", "Alias / Name", "Transition Edge", "Sheet"}, group);
    layout->addWidget(m_serRegistersTable, 1);
    layout->addWidget(makeLabel("Tip: In the SER Overlay, a click on a digital input, output, or Boolean register goes from rising to falling, both, and off.", "muted", group));

    pageLayout->addWidget(group, 1);
    return pageLayout->parentWidget();
}

QWidget* EventRecorderPage::makeBudgetTab()
{
    QVBoxLayout* pageLayout = makePage(8, 8);
    QGroupBox* group = new QGroupBox("Memory for records and lists");
    QVBoxLayout* layout = new QVBoxLayout(group);
    m_memoryBudgetLabel = new QLabel(group);
    m_memoryBudgetLabel->setWordWrap(true);
    m_memoryBudgetLabel->setStyleSheet("padding: 8px; font-family: monospace; font-size: 11px;");
    layout->addWidget(m_memoryBudgetLabel);
    pageLayout->addWidget(group);
    pageLayout->addStretch();
    return pageLayout->parentWidget();
}
