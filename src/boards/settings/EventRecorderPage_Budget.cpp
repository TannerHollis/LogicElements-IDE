#include "stdafx.h"
#include "EventRecorderPage.h"
#include "../../models/ProjectModel.h"
#include "../../models/NodeGraph.h"
#include "../../nodes/NodeBase.h"
#include "../../nodes/NodePin.h"
#include "../../nodes/NodeConnection.h"
#include "../../elements/LogicNodes.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QLabel>
#include <QtCore/QSet>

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
                if (n->isSerEnabled()) {
                    QString addr = n->getProperty("address").toString().trimmed();
                    if (addr.isEmpty()) addr = !n->nodeId().isEmpty() ? n->nodeId() : n->title();
                    QString al = n->getProperty("alias").toString().trimmed();
                    if (al.isEmpty()) al = n->title();
                    QString trig = n->serTrigger().isEmpty() ? "rising" : n->serTrigger();

                    serEntries.append({ addr, al, trig, sheet });
                    addedSer.insert(addr.toUpper());
                    if (!al.isEmpty()) addedSer.insert(al.toUpper());
                }
            }
        }

        // Also include any channels configured in project not explicitly on canvas
        for (const auto& ch : ser.channels) {
            QString aTrim = ch.address.trimmed();
            if (!aTrim.isEmpty() && !addedSer.contains(aTrim.toUpper())) {
                serEntries.append({ aTrim, aTrim, ch.trigger, "Project Settings" });
                addedSer.insert(aTrim.toUpper());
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

            auto* it2 = new QTableWidgetItem(se.trigger.toUpper());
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
