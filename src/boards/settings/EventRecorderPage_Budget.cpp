#include "stdafx.h"
#include "../../styles/ThemeManager.h"
#include "EventRecorderPage.h"
#include "../../models/ProjectModel.h"
#include "../../models/NodeGraph.h"
#include "../../nodes/NodeBase.h"
#include "../../nodes/NodePin.h"
#include "../../nodes/NodeConnection.h"
#include "../../elements/LogicNodes.h"
#include "../../compiler/RecordedLevel.h"
#include "le_ser.h"
#include "le_nvram.h"
#include "../../models/RecordingConfig.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QLabel>
#include <QtCore/QSet>

namespace {

/** Marks and trigger blocks on the sheets turn the recorder on by themselves. */
bool usesRecorder(const ProjectModel* model)
{
    for (const NodeGraph* graph : model->graphs()) {
        if (!graph) continue;
        for (const NodeBase* node : graph->nodes()) {
            if (node && (node->isEventRecEnabled() || node->isEventRecTrigger())) return true;
        }
    }
    return false;
}

} // namespace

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
                    QString title = !n->title().isEmpty() ? n->title() : n->nodeId();
                    QString lvl = n->getProperty("target_level").toString();
                    if (lvl.toInt() == 0) lvl = "All Levels";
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
                                else srcSig = !srcNode->title().isEmpty() ? srcNode->title() : srcNode->nodeId();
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
            m_eventRecTriggerStatusLabel->setText(!model->eventRecorderConfig().trigger.isEmpty()
                ? QString("No trigger block in the circuit. The project file names '%1' as the trigger.").arg(model->eventRecorderConfig().trigger)
                : "No 'EVENT_REC_TRIG' element blocks in circuit. Place one from Latches & Triggers palette.");
            setRole(m_eventRecTriggerStatusLabel, "warning");
        } else {
            m_eventRecTriggerStatusLabel->setText(QString("%1 Trigger Block(s) active in circuit:").arg(trigRows.size()));
            setRole(m_eventRecTriggerStatusLabel, "success");
        }
    }

    const auto& er = model->eventRecorderConfig();
    m_eventRecEnableCheck->setChecked(!er.off && (er.enabled || usesRecorder(model)));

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

            // Collect all registers marked for Event Recorder on canvas
            for (NodeGraph* g : model->graphs()) {
                if (!g) continue;
                QString sheet = g->name();
                for (NodeBase* n : g->nodes()) {
                    if (!n) continue;
                    if (n->isEventRecEnabledForLevel(l + 1)) {
                        QString addr = n->getProperty("address").toString().trimmed();
                        QString al = n->getProperty("alias").toString().trimmed();
                        if (al.isEmpty()) al = n->title();

                        QString tStr = "Boolean";
                        if (qobject_cast<IntRegisterNode*>(n)) tStr = "Integer";
                        else if (qobject_cast<FloatRegisterNode*>(n)) tStr = "Float";
                        else if (qobject_cast<ComplexRegisterNode*>(n)) tStr = "Complex";

                        entries.append({ tStr, addr, al, sheet });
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

    // 3. Sequence of events
    m_serEnableCheck->setChecked(!model->serConfig().off);
    m_serCapacitySpin->setValue(model->serConfig().capacity);
    if (m_serRegistersTable) {
        m_serRegistersTable->setRowCount(0);
        for (NodeGraph* graph : model->graphs()) {
            if (!graph) continue;
            for (NodeBase* node : graph->nodes()) {
                if (!node || !node->isSerEnabled()) continue;
                const QStringList cells = {node->getProperty("address").toString().trimmed(), recordedLabel(*node, model->pinAliases()),
                                           node->serTrigger().toUpper(), graph->name()};
                const int row = m_serRegistersTable->rowCount();
                m_serRegistersTable->insertRow(row);
                for (int column = 0; column < cells.size(); ++column) {
                    auto* item = new QTableWidgetItem(cells.at(column));
                    if (column != 1) item->setTextAlignment(Qt::AlignCenter);
                    m_serRegistersTable->setItem(row, column, item);
                }
            }
        }
    }

    updateMemoryBudget(model, profile);
}

void EventRecorderPage::saveEventRecorderSettings(ProjectModel* model)
{
    if (!model) return;

    EventRecorderConfig er = model->eventRecorderConfig();
    er.enabled = m_eventRecEnableCheck->isChecked();
    er.off = !er.enabled && usesRecorder(model);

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
        er.levels.append(lvl);
    }
    model->setEventRecorderConfig(er);

    SerConfig ser = model->serConfig();
    ser.off = !m_serEnableCheck->isChecked();
    ser.capacity = m_serCapacitySpin->value();
    model->setSerConfig(ser);
}

void EventRecorderPage::updateMemoryBudget(ProjectModel* model, const BoardProfile& profile)
{
    if (!model || !m_memoryBudgetLabel) return;

    quint32 retentiveBytes = 0;
    int retCount = 0;
    for (NodeGraph* g : model->graphs()) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (!n) continue;
            if (n->getProperty("retentive").toBool()) {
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
    if (m_serEnableCheck->isChecked() && m_serRegistersTable->rowCount() > 0) {
        serBytes = le_ser_pool_bytes(static_cast<uint16_t>(m_serCapacitySpin->value()));
    }

    quint32 eventRecBytes = 0;
    if (m_eventRecEnableCheck->isChecked()) {
        for (int l = 0; l < 3; ++l) {
            if (!m_levelEnableCheck[l]->isChecked() || m_levelRegistersTable[l]->rowCount() == 0) continue;
            quint32 rowSize = 8; // board time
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

    const quint32 ramBytes = eventRecBytes + serBytes;
    // The board's own rule for what it keeps; compile to see the list of changes and the records in it too
    le_nvram_plan_t kept;
    const bool planned = le_nvram_plan(static_cast<uint32_t>(profile.limits().nvramTotalBytes), static_cast<uint32_t>(profile.limits().nvramBlockSize),
                                       1u, retentiveBytes, 0u, nullptr, 0u, &kept);

    const quint32 workspace = static_cast<quint32>(profile.limits().workspaceBytes);

    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    const auto said = [](const QString& text, const QColor& color) {
        return QString("<span style='color:%1; font-weight:bold;'>%2</span>").arg(color.name(), text);
    };
    const auto verdict = [&](bool fits) { return fits ? said("Fits", theme.success()) : said("Too large for this board", theme.error()); };
    QString records = QString("<b>RAM for records:</b> %1 of %2 bytes (waveforms: %3, sequence of events: %4). The circuit itself uses the same memory, "
                              "so compile it to see whether both fit. %5")
                          .arg(ramBytes).arg(workspace).arg(eventRecBytes).arg(serBytes).arg(verdict(ramBytes <= workspace));
    if (ramBytes > 0 && !profile.features().eventRecorder) {
        records = said("This board has no event recorder.", theme.error());
    }
    m_memoryBudgetLabel->setText(QString("<b>Kept values:</b> the retained registers take %1 of %2 bytes for saves. %3<br>%4")
                                     .arg(planned ? kept.values_need : 0u).arg(planned ? kept.room : 0u)
                                     .arg(verdict(retentiveBytes == 0 || (planned && kept.keeps_values)), records));
}
