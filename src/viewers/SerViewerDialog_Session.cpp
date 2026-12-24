#include "stdafx.h"
#include "SerViewerDialog.h"
#include "../styles/ThemeManager.h"
#include "../models/ProjectModel.h"

#include <QtWidgets/QHeaderView>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

namespace LogicElements {

class NumericTableWidgetItem : public QTableWidgetItem
{
public:
    NumericTableWidgetItem(const QString& text, qint64 numVal)
        : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, numVal);
    }

    NumericTableWidgetItem(const QString& text, double doubleVal)
        : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, doubleVal);
    }

    bool operator<(const QTableWidgetItem& other) const override
    {
        QVariant v1 = data(Qt::UserRole);
        QVariant v2 = other.data(Qt::UserRole);
        if (v1.isValid() && v2.isValid()) {
            if (v1.typeId() == QMetaType::Double || v2.typeId() == QMetaType::Double) {
                return v1.toDouble() < v2.toDouble();
            }
            return v1.toLongLong() < v2.toLongLong();
        }
        return text() < other.text();
    }
};

QJsonObject SerEventItem::toJson() const
{
    QJsonObject obj;
    obj["sequence_id"] = static_cast<qint64>(sequenceId);
    obj["timestamp_us"] = timestampUs;
    obj["datetime"] = dateTime.isValid() ? dateTime.toString(Qt::ISODateWithMs) : "";
    obj["address"] = address;
    obj["alias"] = alias;
    obj["direction"] = direction;
    obj["value"] = value;
    obj["delta_ms"] = deltaMs;
    obj["clock"] = byBoard ? "board" : "computer";
    return obj;
}

SerEventItem SerEventItem::fromJson(const QJsonObject& obj)
{
    SerEventItem item;
    item.sequenceId = static_cast<quint32>(obj.value("sequence_id").toInt(0));
    item.timestampUs = obj.value("timestamp_us").toVariant().toLongLong();
    QString dtStr = obj.value("datetime").toString();
    if (!dtStr.isEmpty()) {
        item.dateTime = QDateTime::fromString(dtStr, Qt::ISODateWithMs);
    }
    item.address = obj.value("address").toString();
    item.alias = obj.value("alias").toString();
    item.direction = obj.value("direction").toString("Rising");
    item.value = obj.value("value").toInt(0);
    item.deltaMs = obj.value("delta_ms").toDouble(0.0);
    item.byBoard = obj.value("clock").toString() == "board";
    return item;
}

void SerViewerDialog::populateTableRow(int row, const SerEventItem& item)
{
    // 0. Seq #
    auto* seqItem = new NumericTableWidgetItem(QString::number(item.sequenceId), static_cast<qint64>(item.sequenceId));
    seqItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 0, seqItem);

    const ThemeColors& theme = ThemeManager::instance()->currentTheme();

    // 1. Timestamp
    QString timeText = item.dateTime.isValid() ? item.dateTime.toString("HH:mm:ss.zzz") : QString("+%1 us").arg(item.timestampUs);
    if (item.byBoard && item.dateTime.isValid()) timeText += QString("%1").arg(item.timestampUs % 1000, 3, 10, QChar('0'));
    auto* timeItem = new NumericTableWidgetItem(timeText, item.timestampUs);
    timeItem->setToolTip(item.byBoard ? tr("Timed by the board, in step with its scans") : tr("Timed by this computer when it saw the change"));
    timeItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->setItem(row, 1, timeItem);

    // 2. Alias
    QString aliasText = item.alias.isEmpty() ? item.address : item.alias;
    auto* aliasItem = new QTableWidgetItem(aliasText);
    aliasItem->setFont(QFont("Segoe UI", 9, QFont::Bold));
    m_table->setItem(row, 2, aliasItem);

    // 3. Address
    auto* addrItem = new QTableWidgetItem(item.address);
    addrItem->setTextAlignment(Qt::AlignCenter);
    addrItem->setForeground(theme.info());
    m_table->setItem(row, 3, addrItem);

    // 4. Direction
    auto* dirItem = new QTableWidgetItem(item.direction == "Rising" ? "Rising (0 -> 1)" : "Falling (1 -> 0)");
    dirItem->setTextAlignment(Qt::AlignCenter);
    dirItem->setForeground(item.direction == "Rising" ? theme.success() : theme.error());
    m_table->setItem(row, 4, dirItem);

    // 5. Value
    auto* valItem = new NumericTableWidgetItem(QString::number(item.value), static_cast<qint64>(item.value));
    valItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 5, valItem);

    // 6. Delta (ms)
    QString deltaText = QString("%1 ms").arg(QString::number(item.deltaMs, 'f', item.byBoard ? 3 : 2));
    auto* deltaItem = new NumericTableWidgetItem(deltaText, item.deltaMs);
    deltaItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_table->setItem(row, 6, deltaItem);
}

void SerViewerDialog::applyFilters()
{
    QString query = m_searchFilter ? m_searchFilter->text().trimmed().toLower() : "";
    int dirIndex = m_directionFilter ? m_directionFilter->currentIndex() : 0;
    int typeIndex = m_typeFilter ? m_typeFilter->currentIndex() : 0;

    int visibleCount = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        bool match = true;

        // Search text check
        if (!query.isEmpty()) {
            QString alias = m_table->item(r, 2) ? m_table->item(r, 2)->text().toLower() : "";
            QString addr = m_table->item(r, 3) ? m_table->item(r, 3)->text().toLower() : "";
            if (!alias.contains(query) && !addr.contains(query)) {
                match = false;
            }
        }

        // Direction check (1 = Rising, 2 = Falling)
        if (match && dirIndex > 0) {
            QString dir = m_table->item(r, 4) ? m_table->item(r, 4)->text() : "";
            if (dirIndex == 1 && !dir.contains("Rising")) match = false;
            if (dirIndex == 2 && !dir.contains("Falling")) match = false;
        }

        // Type check (1 = Inputs %DIN, 2 = Outputs %DOUT, 3 = Internal %B)
        if (match && typeIndex > 0) {
            QString addr = m_table->item(r, 3) ? m_table->item(r, 3)->text() : "";
            if (typeIndex == 1 && !addr.startsWith("%DIN")) match = false;
            if (typeIndex == 2 && !addr.startsWith("%DOUT")) match = false;
            if (typeIndex == 3 && !addr.startsWith("%B")) match = false;
        }

        m_table->setRowHidden(r, !match);
        if (match) visibleCount++;
    }

    if (m_statsLabel) {
        QString pollState = m_isOffline ? "Offline" : (m_isPaused ? "Paused" : QString("%1 ms").arg(pollingIntervalMs()));
        QString text = QString("Events: %1 recorded (%2 displayed) | Polling: %3").arg(m_events.size()).arg(visibleCount).arg(pollState);
        if (!m_isOffline) text += " | " + boardState();
        m_statsLabel->setText(text);
    }
}

bool SerViewerDialog::exportSession(const QString& filePath)
{
    QJsonObject root;
    root["format"] = "LogicElements_SER_Session";
    root["version"] = 1;
    root["export_time"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    root["total_events"] = m_events.size();

    if (m_projectModel) {
        root["project_name"] = m_projectModel->projectName();
        root["target_device"] = m_projectModel->targetDevice();
    }

    QJsonArray evArray;
    for (const auto& ev : m_events) {
        evArray.append(ev.toJson());
    }
    root["events"] = evArray;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    emit sessionExported(filePath);
    return true;
}

bool SerViewerDialog::importSession(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();
    if (root.value("format").toString() != "LogicElements_SER_Session") {
        return false;
    }

    clearEvents();

    QJsonArray evArray = root.value("events").toArray();
    QList<SerEventItem> loaded;
    for (const auto& val : evArray) {
        if (val.isObject()) {
            loaded.append(SerEventItem::fromJson(val.toObject()));
        }
    }

    addEvents(loaded);
    setOffline(true, QFileInfo(filePath).fileName());
    emit sessionImported(filePath);
    return true;
}

void SerViewerDialog::onExportClicked()
{
    QString fileName = QFileDialog::getSaveFileName(
        this, "Export SER Session", "ser_session.leser", "SER Session Files (*.leser *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (exportSession(fileName)) {
        QMessageBox::information(this, "Session Exported", QString("Successfully exported %1 SER events to:\n%2").arg(m_events.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Export Failed", QString("Failed to export SER session to %1").arg(fileName));
    }
}

void SerViewerDialog::onImportClicked()
{
    QString fileName = QFileDialog::getOpenFileName(
        this, "Import SER Session", "", "SER Session Files (*.leser *.json);;All Files (*.*)"
    );
    if (fileName.isEmpty()) return;

    if (importSession(fileName)) {
        QMessageBox::information(this, "Session Imported", QString("Successfully imported %1 offline SER events from:\n%2").arg(m_events.size()).arg(fileName));
    } else {
        QMessageBox::critical(this, "Import Failed", QString("Failed to load SER session from %1").arg(fileName));
    }
}

} // namespace LogicElements
