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

void EventRecorderPage::populateEventRecorderSettings(ProjectModel* model, const BoardProfile& profile)
{
    if (!model) return;

    // 1. Populate Event Recorder Trigger elements
    if (m_eventRecTriggerTable) {
        m_eventRecTriggerTable->setRowCount(0);
        struct TrigRow {
            QString title;
            QString targetLevel;
            QString edge;
            QString sourceSignal;
            QString sheet;
        };
        QList<TrigRow> trigRows;

        for (NodeGraph* g : model->graphs()) {
            if (!g) continue;
            QString sheet = g->name();
            for (NodeBase* n : g->nodes()) {
                if (!n) continue;
                if (n->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
                    QString title = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
                    QString lvl = n->getProperty("target_level").toString();
                    if (lvl.isEmpty() || lvl.toLower() == "all") lvl = "All Levels";
                    else lvl = QString("Level %1").arg(lvl);
                    QString edge = n->getProperty("trigger_edge", "rising").toString().toUpper();

                    // Find connected input to TRIG pin
                    QString srcSig = "Unconnected";
                    for (NodeConnection* conn : g->connections()) {
                        if (!conn || !conn->startPin() || !conn->endPin()) continue;
                        NodePin* inPin = (conn->startPin()->pinType() == PinType::Input) ? conn->startPin() : conn->endPin();
                        NodePin* outPin = (conn->startPin()->pinType() == PinType::Output) ? conn->startPin() : conn->endPin();
                        if (inPin && inPin->parentItem() == n && inPin->name().compare("TRIG", Qt::CaseInsensitive) == 0) {
                            NodeBase* srcNode = dynamic_cast<NodeBase*>(outPin->parentItem());
                            if (srcNode) {
                                QString addr = srcNode->getProperty("address").toString().trimmed();
                                QString al = srcNode->getProperty("alias").toString().trimmed();
                                if (!al.isEmpty() && !addr.isEmpty()) srcSig = QString("%1 (%2)").arg(al, addr);
                                else if (!addr.isEmpty()) srcSig = addr;
                                else srcSig = !srcNode->nodeId().isEmpty() ? srcNode->nodeId() : srcNode->title();
                            }
                            break;
                        }
                    }
                    trigRows.append({ title, lvl, edge, srcSig, sheet });
                }
            }
        }

        m_eventRecTriggerTable->setRowCount(trigRows.size());
        for (int i = 0; i < trigRows.size(); ++i) {
            const auto& tr = trigRows[i];
            auto* tItem = new QTableWidgetItem(tr.title);
            tItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 0, tItem);

            auto* lItem = new QTableWidgetItem(tr.targetLevel);
            lItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 1, lItem);

            auto* eItem = new QTableWidgetItem(tr.edge);
            eItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 2, eItem);

            auto* sItem = new QTableWidgetItem(tr.sourceSignal);
            sItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 3, sItem);

            auto* shItem = new QTableWidgetItem(tr.sheet);
            shItem->setTextAlignment(Qt::AlignCenter);
            m_eventRecTriggerTable->setItem(i, 4, shItem);
        }

        if (trigRows.isEmpty()) {
            m_eventRecTriggerStatusLabel->setText("No 'EVENT_REC_TRIG' element blocks in circuit. Place one from Latches & Triggers palette.");
            m_eventRecTriggerStatusLabel->setStyleSheet("color: #ffb74d; font-size: 11px;");
        } else {
            m_eventRecTriggerStatusLabel->setText(QString("%1 Trigger Block(s) active in circuit:").arg(trigRows.size()));
            m_eventRecTriggerStatusLabel->setStyleSheet("color: #81c784; font-size: 11px; font-weight: bold;");
        }
    }

    const auto& er = model->eventRecorderConfig();
    m_eventRecEnableCheck->setChecked(er.enabled);

    // 2. Populate Event Recorder Levels & Monitored Registers
    for (int l = 0; l < 3; ++l) {
        if (l < er.levels.size()) {
            const auto& lvl = er.levels[l];
            m_levelEnableCheck[l]->setChecked(lvl.enabled);
            m_levelRateDivSpin[l]->setValue(lvl.rateDiv > 0 ? lvl.rateDiv : 1);
            m_levelLengthSpin[l]->setValue(lvl.length > 0 ? lvl.length : 32);
            m_levelPreTriggerSpin[l]->setValue(lvl.preTrigger);
        } else {
            m_levelEnableCheck[l]->setChecked(l == 0 && er.enabled);
            m_levelRateDivSpin[l]->setValue(l == 0 ? 1 : (l == 1 ? 4 : 8));
            m_levelLengthSpin[l]->setValue(32);
            m_levelPreTriggerSpin[l]->setValue(8);
        }

        if (m_levelRegistersTable[l]) {
            m_levelRegistersTable[l]->setRowCount(0);
            struct RegEntry {
                QString type;
                QString address;
                QString alias;
                QString sheet;
            };
            QList<RegEntry> entries;
            QSet<QString> addedAddrs;

            // Collect all registers marked for Event Recorder on canvas
            for (NodeGraph* g : model->graphs()) {
                if (!g) continue;
                QString sheet = g->name();
                for (NodeBase* n : g->nodes()) {
                    if (!n) continue;
                    if (n->isEventRecEnabledForLevel(l + 1)) {
                        QString addr = n->getProperty("address").toString().trimmed();
                        if (addr.isEmpty()) addr = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
                        QString al = n->getProperty("alias").toString().trimmed();
                        if (al.isEmpty()) al = n->title();

                        QString tStr = "Boolean";
                        if (qobject_cast<IntRegisterNode*>(n)) tStr = "Integer";
                        else if (qobject_cast<FloatRegisterNode*>(n)) tStr = "Float";
                        else if (qobject_cast<ComplexRegisterNode*>(n)) tStr = "Complex";

                        entries.append({ tStr, addr, al, sheet });
                        addedAddrs.insert(addr.toUpper());
                        if (!al.isEmpty()) addedAddrs.insert(al.toUpper());
                    }
                }
            }

            // Also include any registers present in saved project config that weren't on canvas
            if (l < er.levels.size()) {
                for (const QString& r : er.levels[l].registers) {
                    QString rTrim = r.trimmed();
                    if (!rTrim.isEmpty() && !addedAddrs.contains(rTrim.toUpper())) {
                        QString tStr = "Integer";
                        QString ru = rTrim.toUpper();
                        if (ru.startsWith("%M") || ru.startsWith("%B") || ru.startsWith("B")) tStr = "Boolean";
                        else if (ru.startsWith("%R") || ru.startsWith("R")) tStr = "Float";
                        else if (ru.startsWith("%C") || ru.startsWith("C")) tStr = "Complex";
                        entries.append({ tStr, rTrim, rTrim, "Project Settings" });
                        addedAddrs.insert(rTrim.toUpper());
                    }
                }
            }

            m_levelRegistersTable[l]->setRowCount(entries.size());
            for (int r = 0; r < entries.size(); ++r) {
                const auto& ent = entries[r];
                auto* it0 = new QTableWidgetItem(ent.type);
                it0->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 0, it0);

                auto* it1 = new QTableWidgetItem(ent.address);
                it1->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 1, it1);

                auto* it2 = new QTableWidgetItem(ent.alias);
                m_levelRegistersTable[l]->setItem(r, 2, it2);

                auto* it3 = new QTableWidgetItem(ent.sheet);
                it3->setTextAlignment(Qt::AlignCenter);
                m_levelRegistersTable[l]->setItem(r, 3, it3);
            }
        }
    }

    // 3. Populate SER Overview
    const auto& ser = model->serConfig();
    m_serEnableCheck->setChecked(ser.enabled || !ser.channels.isEmpty());
    m_serCapacitySpin->setValue(ser.capacity > 0 ? ser.capacity : 64);

    if (m_serRegistersTable) {
        m_serRegistersTable->setRowCount(0);
        struct SerEntry {
            QString address;
            QString alias;
            QString trigger;
            QString sheet;
        };
        QList<SerEntry> serEntries;
        QSet<QString> addedSer;

        for (NodeGraph* g : model->graphs()) {
            if (!g) continue;
            QString sheet = g->name();
            for (NodeBase* n : g->nodes()) {
                if (!n) continue;
                if (auto* breg = qobject_cast<BoolRegisterNode*>(n)) {
                    if (breg->isSerEnabled()) {
                        QString addr = breg->address();
                        QString al = breg->alias().isEmpty() ? breg->title() : breg->alias();
                        QString edge = breg->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                } else if (auto* dout = qobject_cast<DigitalOutputNode*>(n)) {
                    if (dout->isSerEnabled()) {
                        QString addr = dout->address();
                        if (addr.isEmpty()) addr = model->boardProfile().resolvePinAlias(dout->title());
                        if (addr.isEmpty()) addr = dout->title();
                        QString al = dout->alias().isEmpty() ? dout->title() : dout->alias();
                        QString edge = dout->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                } else if (auto* din = qobject_cast<DigitalInputNode*>(n)) {
                    if (din->isSerEnabled()) {
                        QString addr = din->address();
                        if (addr.isEmpty()) addr = model->boardProfile().resolvePinAlias(din->title());
                        if (addr.isEmpty()) addr = din->title();
                        QString al = din->alias().isEmpty() ? din->title() : din->alias();
                        QString edge = din->serTrigger();
                        serEntries.append({ addr, al, edge, sheet });
                        addedSer.insert(addr.toUpper());
                    }
                }
            }
        }

        for (const auto& ch : ser.channels) {
            if (!ch.address.isEmpty() && !addedSer.contains(ch.address.toUpper())) {
                serEntries.append({ ch.address, ch.address, ch.trigger, "Project Settings" });
                addedSer.insert(ch.address.toUpper());
            }
        }

        m_serRegistersTable->setRowCount(serEntries.size());
        for (int r = 0; r < serEntries.size(); ++r) {
            const auto& se = serEntries[r];
            auto* it0 = new QTableWidgetItem(se.address);
            it0->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 0, it0);

            auto* it1 = new QTableWidgetItem(se.alias);
            m_serRegistersTable->setItem(r, 1, it1);

            auto* it2 = new QTableWidgetItem(se.trigger);
            it2->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 2, it2);

            auto* it3 = new QTableWidgetItem(se.sheet);
            it3->setTextAlignment(Qt::AlignCenter);
            m_serRegistersTable->setItem(r, 3, it3);
        }
    }

    updateNvramBudgetPreview(model, profile);
}

void EventRecorderPage::saveEventRecorderSettings(ProjectModel* model)
{
    if (!model) return;

    EventRecorderConfig er = model->eventRecorderConfig();
    er.enabled = m_eventRecEnableCheck->isChecked();

    // Look for any trigger blocks in circuit to update trigger/triggerEdge
    for (NodeGraph* g : model->graphs()) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (n && n->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
                QString edge = n->getProperty("trigger_edge", "rising").toString().toLower();
                if (!edge.isEmpty()) er.triggerEdge = edge;
                break;
            }
        }
    }

    er.levels.clear();
    for (int l = 0; l < 3; ++l) {
        EventRecLevelConfig lvl;
        lvl.levelId = l + 1;
        lvl.enabled = m_levelEnableCheck[l]->isChecked();
        lvl.rateDiv = m_levelRateDivSpin[l]->value();
        lvl.length = m_levelLengthSpin[l]->value();
        lvl.preTrigger = m_levelPreTriggerSpin[l]->value();

        if (m_levelRegistersTable[l]) {
            for (int r = 0; r < m_levelRegistersTable[l]->rowCount(); ++r) {
                QTableWidgetItem* addrItem = m_levelRegistersTable[l]->item(r, 1);
                if (addrItem && !addrItem->text().trimmed().isEmpty()) {
                    lvl.registers.append(addrItem->text().trimmed());
                }
            }
        }
        er.levels.append(lvl);
    }
    model->setEventRecorderConfig(er);

    SerConfig ser = model->serConfig();
    ser.enabled = m_serEnableCheck->isChecked();
    ser.capacity = m_serCapacitySpin->value();
    ser.channels.clear();
    if (m_serRegistersTable) {
        for (int r = 0; r < m_serRegistersTable->rowCount(); ++r) {
            QTableWidgetItem* addrItem = m_serRegistersTable->item(r, 0);
            QTableWidgetItem* trigItem = m_serRegistersTable->item(r, 2);
            if (addrItem && !addrItem->text().trimmed().isEmpty()) {
                SerChannelConfig ch;
                ch.address = addrItem->text().trimmed();
                ch.trigger = trigItem ? trigItem->text().trimmed() : "rising";
                ser.channels.append(ch);
            }
        }
    }
    model->setSerConfig(ser);
}

void EventRecorderPage::updateNvramBudgetPreview(ProjectModel* model, const BoardProfile& profile)
{
    if (!model || !m_nvramBudgetLabel) return;

    quint32 retentiveBytes = 0;
    int retCount = 0;
    for (NodeGraph* g : model->graphs()) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (!n) continue;
            if (n->property("retentive").toBool()) {
                retCount++;
                QString t = n->nodeType().toUpper();
                if (t.contains("BOOL")) retentiveBytes += 1;
                else if (t.contains("COMPLEX")) retentiveBytes += 8;
                else retentiveBytes += 4;
            }
        }
    }
    if (retCount > 0) retentiveBytes += 32;

    quint32 serBytes = 0;
    if (m_serEnableCheck->isChecked()) {
        serBytes = 20 + static_cast<quint32>(m_serCapacitySpin->value() * 16);
    }

    quint32 eventRecBytes = 0;
    if (m_eventRecEnableCheck->isChecked()) {
        eventRecBytes = 100;
        for (int l = 0; l < 3; ++l) {
            if (!m_levelEnableCheck[l]->isChecked()) continue;
            quint32 rowSize = 8;
            if (m_levelRegistersTable[l]) {
                for (int r = 0; r < m_levelRegistersTable[l]->rowCount(); ++r) {
                    QTableWidgetItem* typeItem = m_levelRegistersTable[l]->item(r, 0);
                    QString t = typeItem ? typeItem->text().toUpper() : "";
                    if (t.contains("BOOL")) {
                        rowSize += 1;
                    } else if (t.contains("COMPLEX")) {
                        rowSize += 8;
                    } else {
                        rowSize += 4;
                    }
                }
            }
            eventRecBytes += static_cast<quint32>(m_levelLengthSpin[l]->value() * rowSize);
        }
    }

    quint32 totalRequired = retentiveBytes + serBytes + eventRecBytes;
    quint32 boardCapacity = profile.limits().slotNvramBytes > 0 ? static_cast<quint32>(profile.limits().slotNvramBytes) : 4096;

    bool feasible = totalRequired <= boardCapacity;
    QString color = feasible ? "#4caf50" : "#f44336";
    QString statusText = feasible ? "FEASIBLE (within hardware NVRAM allocation)" : "EXCEEDS TARGET BOARD NVRAM LIMIT!";

    QString summary = QString(
        "<b>NVRAM Footprint:</b> %1 bytes total (Retentive: %2 B | SER: %3 B | Event Recorder: %4 B)<br>"
        "<b>Board Allocation:</b> %5 bytes per slot | Status: <span style='color:%6; font-weight:bold;'>%7</span>"
    ).arg(totalRequired).arg(retentiveBytes).arg(serBytes).arg(eventRecBytes).arg(boardCapacity).arg(color).arg(statusText);

    m_nvramBudgetLabel->setText(summary);
}
