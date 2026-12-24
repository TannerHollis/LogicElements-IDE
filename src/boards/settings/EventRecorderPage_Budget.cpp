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
#include "../../widgets/Tables.h"
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QLabel>
#include <QtCore/QStringList>

namespace {

/** Calls visit(graph, node) for each element on the sheets */
template <typename Visit>
void forEachNode(const ProjectModel& model, Visit visit)
{
    for (const NodeGraph* graph : model.graphs()) {
        if (!graph) continue;
        for (NodeBase* node : graph->nodes()) {
            if (node) visit(*graph, *node);
        }
    }
}

bool isTriggerBlock(const NodeBase& node)
{
    return node.nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0;
}

/** Marks and trigger blocks on the sheets turn the recorder on by themselves. */
bool usesRecorder(const ProjectModel& model)
{
    bool uses = false;
    forEachNode(model, [&uses](const NodeGraph&, const NodeBase& node) { uses = uses || node.isEventRecEnabled() || node.isEventRecTrigger(); });
    return uses;
}

QString titleOf(const NodeBase& node)
{
    return !node.title().isEmpty() ? node.title() : node.nodeId();
}

/** What a trigger block waits for: the element that is wired to its TRIG pin */
QString triggerSource(const NodeGraph& graph, const NodeBase& block)
{
    for (const NodeConnection* wire : graph.connections()) {
        if (!wire || !wire->startPin() || !wire->endPin()) continue;
        const NodePin* input = wire->startPin()->pinType() == PinType::Input ? wire->startPin() : wire->endPin();
        const NodePin* output = wire->startPin()->pinType() == PinType::Output ? wire->startPin() : wire->endPin();
        if (input->parentItem() != &block || input->name().compare("TRIG", Qt::CaseInsensitive) != 0) continue;

        const auto* source = dynamic_cast<const NodeBase*>(output->parentItem());
        if (!source) break;
        const QString address = source->getProperty("address").toString().trimmed();
        const QString alias = source->getProperty("alias").toString().trimmed();
        if (address.isEmpty()) return titleOf(*source);
        return alias.isEmpty() ? address : QString("%1 (%2)").arg(alias, address);
    }
    return "Unconnected";
}

/** Title, level, edge, signal, and sheet of each trigger block */
QList<QStringList> triggerRows(const ProjectModel& model)
{
    QList<QStringList> rows;
    forEachNode(model, [&rows](const NodeGraph& graph, const NodeBase& node) {
        if (!isTriggerBlock(node)) return;
        const QString level = node.getProperty("target_level").toString();
        rows.append({titleOf(node), level.toInt() == 0 ? QString("All Levels") : QString("Level %1").arg(level),
                     node.getProperty("trigger_edge", "rising").toString().toUpper(), triggerSource(graph, node), graph.name()});
    });
    return rows;
}

/** Type, address, name, and sheet of each register that is marked for a level, from 1 */
QList<QStringList> recordedRows(const ProjectModel& model, int level)
{
    QList<QStringList> rows;
    forEachNode(model, [&rows, level](const NodeGraph& graph, const NodeBase& node) {
        if (!node.isEventRecEnabledForLevel(level)) return;
        const QString type = qobject_cast<const IntRegisterNode*>(&node) ? "Integer" : qobject_cast<const FloatRegisterNode*>(&node) ? "Float"
                           : qobject_cast<const ComplexRegisterNode*>(&node) ? "Complex" : "Boolean";
        const QString alias = node.getProperty("alias").toString().trimmed();
        rows.append({type, node.getProperty("address").toString().trimmed(), alias.isEmpty() ? node.title() : alias, graph.name()});
    });
    return rows;
}

/** Address, name, edge, and sheet of each signal that is marked for the sequence of events */
QList<QStringList> serRows(const ProjectModel& model)
{
    QList<QStringList> rows;
    forEachNode(model, [&rows, &model](const NodeGraph& graph, const NodeBase& node) {
        if (!node.isSerEnabled()) return;
        rows.append({node.getProperty("address").toString().trimmed(), recordedLabel(node, model.pinAliases()), node.serTrigger().toUpper(), graph.name()});
    });
    return rows;
}

/** The bytes of a value on the board, by the name of its type */
quint32 valueBytes(const QString& type)
{
    if (type.contains("BOOL", Qt::CaseInsensitive)) return 1;
    if (type.contains("COMPLEX", Qt::CaseInsensitive)) return 8;
    return 4;
}

/** What the registers that the board keeps take in its storage */
quint32 keptBytes(const ProjectModel& model)
{
    quint32 bytes = 0;
    forEachNode(model, [&bytes](const NodeGraph&, const NodeBase& node) {
        if (node.getProperty("retentive").toBool()) bytes += valueBytes(node.nodeType());
    });
    return bytes > 0 ? bytes + 32 : 0; // with a header
}

/** One sample of a level: the board's time, and a value for each register in the table */
quint32 sampleBytes(const QTableWidget& registers)
{
    quint32 bytes = 8;
    for (int row = 0; row < registers.rowCount(); ++row) {
        const QTableWidgetItem* type = registers.item(row, 0);
        bytes += valueBytes(type ? type->text() : QString());
    }
    return bytes;
}

} // namespace

void EventRecorderPage::populateEventRecorderSettings(ProjectModel* model, const BoardProfile& profile)
{
    if (!model) return;

    showTriggers(*model);
    const EventRecorderConfig& er = model->eventRecorderConfig();
    m_eventRecEnableCheck->setChecked(!er.off && (er.enabled || usesRecorder(*model)));
    for (int l = 0; l < 3; ++l) {
        showLevel(l, er);
        showRows(m_levelRegistersTable[l], recordedRows(*model, l + 1), 2);
    }

    m_serEnableCheck->setChecked(!model->serConfig().off);
    m_serCapacitySpin->setValue(model->serConfig().capacity);
    showRows(m_serRegistersTable, serRows(*model), 1);

    updateMemoryBudget(model, profile);
}

void EventRecorderPage::showTriggers(const ProjectModel& model)
{
    const QList<QStringList> rows = triggerRows(model);
    showRows(m_eventRecTriggerTable, rows);
    const QString& fromFile = model.eventRecorderConfig().trigger;
    if (!rows.isEmpty()) m_eventRecTriggerStatusLabel->setText(QString("%1 Trigger Block(s) active in circuit:").arg(rows.size()));
    else if (!fromFile.isEmpty()) m_eventRecTriggerStatusLabel->setText(QString("No trigger block in the circuit. The project file names '%1' as the trigger.").arg(fromFile));
    else m_eventRecTriggerStatusLabel->setText("No 'EVENT_REC_TRIG' element blocks in circuit. Place one from Latches & Triggers palette.");
    setRole(m_eventRecTriggerStatusLabel, rows.isEmpty() ? "warning" : "success");
}

void EventRecorderPage::showLevel(int l, const EventRecorderConfig& er)
{
    if (l < er.levels.size()) {
        const auto& lvl = er.levels[l];
        m_levelEnableCheck[l]->setChecked(lvl.enabled);
        m_levelRateDivSpin[l]->setValue(lvl.rateDiv > 0 ? lvl.rateDiv : 1);
        m_levelLengthSpin[l]->setValue(lvl.length > 0 ? lvl.length : 32);
        m_levelPreTriggerSpin[l]->setValue(lvl.preTrigger);
    } else {
        m_levelEnableCheck[l]->setChecked(l == 0 && er.enabled);
        m_levelRateDivSpin[l]->setValue(kUsualRateDiv[l]);
        m_levelLengthSpin[l]->setValue(32);
        m_levelPreTriggerSpin[l]->setValue(8);
    }
}

void EventRecorderPage::saveEventRecorderSettings(ProjectModel* model)
{
    if (!model) return;

    EventRecorderConfig er = model->eventRecorderConfig();
    er.enabled = m_eventRecEnableCheck->isChecked();
    er.off = !er.enabled && usesRecorder(*model);

    // The last sheet with a trigger block says the edge, by its first one
    for (const NodeGraph* g : model->graphs()) {
        if (!g) continue;
        for (const NodeBase* n : g->nodes()) {
            if (!n || !isTriggerBlock(*n)) continue;
            const QString edge = n->getProperty("trigger_edge", "rising").toString().toLower();
            if (!edge.isEmpty()) er.triggerEdge = edge;
            break;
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

    const quint32 retentiveBytes = keptBytes(*model);

    quint32 serBytes = 0;
    if (m_serEnableCheck->isChecked() && m_serRegistersTable->rowCount() > 0) {
        serBytes = le_ser_pool_bytes(static_cast<uint16_t>(m_serCapacitySpin->value()));
    }

    quint32 eventRecBytes = 0;
    if (m_eventRecEnableCheck->isChecked()) {
        for (int l = 0; l < 3; ++l) {
            if (!m_levelEnableCheck[l]->isChecked() || m_levelRegistersTable[l]->rowCount() == 0) continue;
            eventRecBytes += static_cast<quint32>(m_levelLengthSpin[l]->value()) * sampleBytes(*m_levelRegistersTable[l]);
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
