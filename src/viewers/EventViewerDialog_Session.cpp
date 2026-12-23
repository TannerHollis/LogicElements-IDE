#include "stdafx.h"
#include "EventViewerDialog.h"
#include "EventTabWidget.h"
#include "../circuit/CanvasCircuit.h"
#include "../comms/BoardComms.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeBase.h"

#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QDateTime>
#include <QtCore/QUuid>
#include <cmath>

namespace LogicElements {

void EventViewerDialog::triggerSimulatedEvent()
{
    qint64 nowUs = QDateTime::currentMSecsSinceEpoch() * 1000;
    RecordedEventData ev;
    ev.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.simulated = true;
    ev.timestamp = QDateTime::currentDateTime();
    ev.triggerTimeUs = nowUs;
    ev.levelId = 1;
    ev.sampleRateHz = 1000; // 1 kHz
    ev.preTriggerSamples = 8;
    ev.postTriggerSamples = 24;

    QString trigAddr = "%DIN0";
    QString trigEdge = "rising";
    QStringList addresses;
    QMap<QString, QString> labels = m_projectModel ? m_projectModel->pinAliases() : QMap<QString, QString>();

    if (m_projectModel) {
        QList<NodeBase*> nodes;
        QList<NodeConnection*> wires;
        for (NodeGraph* graph : m_projectModel->graphs()) {
            if (!graph) continue;
            nodes.append(graph->nodes());
            wires.append(graph->connections());
        }
        const QList<RecordedLevel> levels = recordedLevels(circuitOf(nodes, wires), m_projectModel->eventRecorderConfig(), labels);
        if (!levels.isEmpty()) {
            const RecordedLevel& level = levels.first();
            if (!level.trigger.isEmpty()) {
                trigAddr = level.triggerAddress.isEmpty() ? level.triggerLabel : level.triggerAddress;
                trigEdge = level.triggerEdge;
                labels.insert(trigAddr, level.triggerLabel);
            }
            for (const RecordedLevel::Channel& channel : level.channels) {
                const QString address = channel.address.isEmpty() ? channel.label : channel.address;
                labels.insert(address, channel.label);
                if (!addresses.contains(address)) addresses.append(address);
            }
        }
    }

    ev.triggerAddress = trigAddr;
    ev.triggerEdge = trigEdge;
    ev.triggerAlias = labels.value(trigAddr, trigAddr);
    ev.title = QString("Simulated #%1: %2").arg(m_eventCounter++).arg(ev.triggerAlias);

    int totalSamples = ev.preTriggerSamples + ev.postTriggerSamples;

    if (!addresses.contains(trigAddr)) {
        addresses.prepend(trigAddr);
    }
    if (addresses.size() <= 1) {
        QStringList fallbacks = {"%DOUT0", "%B0", "%AIN0", "%F0"};
        for (const QString& fb : fallbacks) {
            if (!addresses.contains(fb)) addresses.append(fb);
        }
    }
    for (const QString& addr : addresses) {
        EventSignalData sig;
        sig.address = addr;
        sig.isDigital = !addr.startsWith("%AIN") && !addr.startsWith("%F");
        sig.alias = labels.value(addr, addr);
        sig.name = QString("%1 (%2)").arg(sig.alias, sig.address);

        for (int s = 0; s < totalSamples; ++s) {
            qint64 t = nowUs + static_cast<qint64>((s - ev.preTriggerSamples) * (1000000.0 / ev.sampleRateHz));
            sig.timestampsUs.append(t);

            if (sig.isDigital) {
                if (addr == trigAddr) {
                    sig.values.append(s >= ev.preTriggerSamples ? 1.0f : 0.0f);
                } else if (addr == "%DOUT0") {
                    sig.values.append(s >= ev.preTriggerSamples + 2 ? 1.0f : 0.0f);
                } else {
                    sig.values.append((s % 4 < 2) ? 1.0f : 0.0f);
                }
            } else {
                if (addr == "%AIN0") {
                    float base = 120.0f;
                    float ripple = (s >= ev.preTriggerSamples) ? 25.0f : 5.0f;
                    sig.values.append(base + ripple * std::sin(s * 0.35f));
                } else {
                    float ramp = static_cast<float>(s * 2.5f);
                    sig.values.append(ramp);
                }
            }
        }
        ev.signalList.append(sig);
    }

    addEvent(ev);
}

bool EventViewerDialog::exportSession(const QString& filePath)
{
    QJsonObject root;
    root["format"] = "LogicElements_EVR_Session";
    root["version"] = 1;
    root["export_time"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    root["total_events"] = m_events.size();

    if (m_projectModel) {
        root["project_name"] = m_projectModel->projectName();
        root["target_device"] = m_projectModel->targetDevice();
    }

    // 1. All Events and All Signal Samples (seen and unseen)
    QJsonArray evArray;
    for (const auto& ev : m_events) {
        evArray.append(ev.toJson());
    }
    root["events"] = evArray;

    // 2. Open Tabs and Modular Graph States
    QJsonArray tabsArr;
    for (int i = 0; i < m_eventTabs->count(); ++i) {
        auto* tab = qobject_cast<EventTabWidget*>(m_eventTabs->widget(i));
        if (tab) {
            tabsArr.append(tab->saveState());
        }
    }
    root["open_tabs"] = tabsArr;
    root["active_tab_index"] = m_eventTabs->currentIndex();

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    emit sessionExported(filePath);
    return true;
}

bool EventViewerDialog::importSession(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();
    if (root.value("format").toString() != "LogicElements_EVR_Session") {
        return false;
    }

    clearEvents();

    // 1. Load All Recorded Events
    QJsonArray evArray = root.value("events").toArray();
    for (const auto& val : evArray) {
        if (val.isObject()) {
            m_events.append(RecordedEventData::fromJson(val.toObject()));
        }
    }

    updateEventsListUI();

    // 2. Re-create Open Tabs and Modular Graphs
    QJsonArray tabsArr = root.value("open_tabs").toArray();
    for (const auto& val : tabsArr) {
        if (val.isObject()) {
            QJsonObject tabObj = val.toObject();
            QString evId = tabObj.value("event_id").toString();

            // Find event data
            for (const auto& ev : m_events) {
                if (ev.id == evId) {
                    auto* tab = new EventTabWidget(ev, m_eventTabs);
                    tab->restoreState(tabObj);
                    m_eventTabs->addTab(tab, ev.title);
                    break;
                }
            }
        }
    }

    int activeIdx = root.value("active_tab_index").toInt(0);
    if (activeIdx >= 0 && activeIdx < m_eventTabs->count()) {
        m_eventTabs->setCurrentIndex(activeIdx);
    }

    // Set first event in list if available
    if (!m_events.isEmpty()) {
        m_eventsList->setCurrentRow(0);
        onEventSelected();
    }

    setOffline(true, QFileInfo(filePath).fileName());
    emit sessionImported(filePath);
    return true;
}

void EventViewerDialog::onExportClicked()
{
    QString fileName = QFileDialog::getSaveFileName(
        this, "Export Event Session", "event_session.leevr", "Event Session Files (*.leevr *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (exportSession(fileName)) {
        QMessageBox::information(this, "Session Exported", QString("Successfully exported event session to:\n%1").arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Failed", QString("Failed to export event session to %1").arg(fileName));
    }
}

void EventViewerDialog::onImportClicked()
{
    QString fileName = QFileDialog::getOpenFileName(
        this, "Import Event Session", "", "Event Session Files (*.leevr *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (importSession(fileName)) {
        QMessageBox::information(this, "Session Imported", QString("Successfully imported offline event session from:\n%1").arg(fileName));
    } else {
        QMessageBox::critical(this, "Import Failed", QString("Failed to load event session from %1").arg(fileName));
    }
}

} // namespace LogicElements
