#include "stdafx.h"
#include "BoardChange.h"
#include "../styles/ThemeManager.h"
#include "BoardProfile.h"
#include "../utils/FormatBytes.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QJsonDocument>

static QString tr(const char* text) { return QCoreApplication::translate("BoardChange", text); }

QByteArray BoardChange::identity(const BoardProfile& board)
{
    // What the board is and can do. The names and times of pins, and the slot that runs, don't make another board.
    const QJsonObject json = board.toJson();
    QJsonObject device = json["device"].toObject();
    device.remove("firmware_version");
    QJsonObject limits = json["limits"].toObject();
    limits.remove("active_slot");
    QStringList custom;
    for (const CustomNodeDefinition& node : board.customNodes()) custom << QString("%1=%2").arg(node.typeId).arg(node.functionId);
    custom.sort();
    QJsonObject id{{"device", device}, {"limits", limits}, {"features", json["features"]}, {"custom", custom.join(',')}};
    return QJsonDocument(id).toJson(QJsonDocument::Compact);
}

bool BoardChange::sameBoard(const BoardProfile& a, const BoardProfile& b)
{
    return identity(a) == identity(b);
}

BoardChange BoardChange::compare(const BoardProfile& from, const BoardProfile& to)
{
    BoardChange change;
    if (from.name() == to.name()) {
        // Two profiles of one board: say what makes them differ, as nothing else will
        const QJsonObject a = from.toJson(), b = to.toJson();
        for (const char* group : {"device", "limits", "features"}) {
            const QJsonObject x = a[group].toObject(), y = b[group].toObject();
            QStringList keys = x.keys() + y.keys();
            keys.removeDuplicates();
            for (const QString& key : keys) {
                if (key == "active_slot" || key == "firmware_version" || x[key] == y[key]) continue;
                const auto text = [](const QJsonValue& v) { return v.isUndefined() ? tr("nothing") : v.toVariant().toString(); };
                change.differences << tr("%1: %2 instead of %3.").arg(QString(key).replace('_', ' '), text(y[key]), text(x[key]));
            }
        }
        change.resets << tr("The compiled program and the timing of this project are cleared. Compile again before you upload.");
        return change;
    }
    const BoardLimits was = from.limits();
    const BoardLimits will = to.limits();
    const auto fewer = [&](const QString& what, int before, int after) {
        if (after < before) change.differences << tr("%1: %2 instead of %3.").arg(what).arg(after).arg(before);
    };
    fewer(tr("Digital inputs"), was.digitalInputs, will.digitalInputs);
    fewer(tr("Digital outputs"), was.digitalOutputs, will.digitalOutputs);
    fewer(tr("Analog inputs"), was.analogInputs, will.analogInputs);
    fewer(tr("Analog outputs"), was.analogOutputs, will.analogOutputs);
    fewer(tr("Slots"), was.configSlots, will.configSlots);
    if (will.slotSizeBytes < was.slotSizeBytes) {
        change.differences << tr("Room for a program: %1 instead of %2.")
                                  .arg(LogicElements::formatBytes(will.slotSizeBytes), LogicElements::formatBytes(was.slotSizeBytes));
    }
    if (will.workspaceBytes < was.workspaceBytes) {
        change.differences << tr("Memory for registers and element state: %1 instead of %2.")
                                  .arg(LogicElements::formatBytes(will.workspaceBytes), LogicElements::formatBytes(was.workspaceBytes));
    }
    if (will.nsPerAbstractCycle > was.nsPerAbstractCycle && was.nsPerAbstractCycle > 0) {
        change.differences << tr("Slower: %1 ns per step instead of %2, so a scan takes %3 times as long.")
                                  .arg(will.nsPerAbstractCycle).arg(was.nsPerAbstractCycle)
                                  .arg(double(will.nsPerAbstractCycle) / was.nsPerAbstractCycle, 0, 'f', 1);
    }

    const BoardFeatures had = from.features();
    const BoardFeatures has = to.features();
    QStringList lost;
    if (had.analog && !has.analog) lost << tr("analog");
    if (had.dsp && !has.dsp) lost << tr("filters");
    if (had.protection && !has.protection) lost << tr("protection relays");
    if (had.complex && !has.complex) lost << tr("phasors");
    if (had.serialBus && !has.serialBus) lost << tr("I2C and SPI");
    if (had.eventRecorder && !has.eventRecorder) lost << tr("the event recorder");
    if (had.safeOutputs && !has.safeOutputs) lost << tr("safe outputs");
    if (!lost.isEmpty()) change.differences << tr("Its firmware has no %1.").arg(lost.join(", "));

    change.resets << tr("The compiled program and the timing of this project are cleared. Compile again before you upload.");
    return change;
}

QString BoardChange::toHtml(const QString& from, const QString& to) const
{
    const ThemeColors& theme = ThemeManager::instance()->currentTheme();
    const QString heading = from == to ? tr("Another profile of %1").arg(from) : tr("From %1 to %2").arg(from, to);
    QString html = QString("<p><b>%1</b></p>").arg(heading.toHtmlEscaped());
    // Paragraphs, not a list: a label works out the height of a list too small and cuts the end off
    const auto list = [&](const QString& heading, const QStringList& items, const QString& color) {
        if (items.isEmpty()) return;
        html += color.isEmpty() ? QString("<p><b>%1</b>").arg(heading) : QString("<p><b style='color:%1'>%2</b>").arg(color, heading);
        for (const QString& item : items) html += "<br>&nbsp;&nbsp;•&nbsp;" + item.toHtmlEscaped();
        html += "</p>";
    };
    list(tr("The circuit doesn't fit:"), problems, theme.error().name());
    if (problems.isEmpty()) html += QString("<p style='color:%1'><b>%2</b></p>").arg(theme.success().name(), tr("The circuit fits."));
    list(tr("Different on the new board:"), differences, theme.warning().name());
    list(tr("When you apply:"), resets, QString());
    return html;
}
