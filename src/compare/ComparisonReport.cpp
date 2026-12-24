#include "stdafx.h"
#include "ComparisonReport.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QLocale>
#include <QtCore/QSaveFile>
#include <QtGui/QPageLayout>
#include <QtGui/QPdfWriter>
#include <QtGui/QTextDocument>

static QString tr(const char* text) { return QCoreApplication::translate("ComparisonReport", text); }

ComparisonReport::ComparisonReport(const ProjectComparison& comparison, const ReportedProject& left, const ReportedProject& right, bool all)
    : m_comparison(comparison), m_left(left), m_right(right), m_all(all)
{
}

// --- CSV ------------------------------------------------------------------------------------------------------------

/** One cell. Excel would take a text that starts like a formula for one, so it gets an apostrophe */
static QString cell(QString text)
{
    bool isNumber = false;
    text.toDouble(&isNumber);
    if (!isNumber && !text.isEmpty() && QString("=+-@\t").contains(text[0])) text.prepend('\'');
    if (text.contains('"') || text.contains(',') || text.contains('\n') || text.contains('\r')) text = '"' + text.replace('"', "\"\"") + '"';
    return text;
}

static QString row(const QStringList& texts)
{
    QStringList cells;
    for (const QString& text : texts) cells << cell(text);
    return cells.join(',') + "\r\n";
}

/** What a detail is about: "T1, Preset", or "Line 7" */
static QString detailText(const Difference& detail)
{
    return detail.setting.isEmpty() ? detail.what : detail.what + ", " + detail.setting;
}

QString ComparisonReport::toCsv() const
{
    QString csv = row({tr("Group"), tr("Element"), tr("Setting"), m_comparison.leftName(), m_comparison.rightName(), tr("Sheet"), tr("Detail")});
    for (const DifferenceGroup& group : m_comparison.groups(m_all)) {
        for (const Difference& d : group.items) {
            csv += row({group.title, d.what, d.setting, d.left, d.right, d.sheet, {}});
            for (const Difference& detail : d.details) csv += row({group.title, d.what, d.setting, detail.left, detail.right, detail.sheet, detailText(detail)});
        }
    }
    return csv;
}

bool ComparisonReport::saveCsv(const QString& path, QString* error) const
{
    QSaveFile out(path);
    const bool saved = out.open(QIODevice::WriteOnly) && out.write("\xEF\xBB\xBF" + toCsv().toUtf8()) > 0 && out.commit(); // the mark tells Excel that it's UTF-8
    if (!saved && error) *error = out.errorString();
    return saved;
}

// --- PDF ------------------------------------------------------------------------------------------------------------

QString ComparisonReport::toHtml() const
{
    const auto text = [](const QString& s) { return s.toHtmlEscaped().replace('\n', "<br>"); };
    const auto date = [](const QDateTime& when) { return when.isValid() ? QLocale().toString(when, QLocale::ShortFormat) : tr("never"); };
    QString html = "<style>body { color: #1f2328; font-size: 9pt; } h1 { font-size: 17pt; } h2 { font-size: 12pt; }"
                   "th { background-color: #e7ebf0; text-align: left; } .detail { color: #57606a; } td, th { padding: 3px 5px; }</style>";
    html += "<h1>" + tr("Comparison of two projects") + "</h1>";
    html += "<table cellspacing='0'><tr><th></th><th>" + tr("Project") + "</th><th>" + tr("File") + "</th><th>" + tr("Last saved") + "</th></tr>";
    const auto about = [&](const QString& heading, const ReportedProject& project) {
        html += QString("<tr><td><b>%1</b></td><td>%2</td><td>%3</td><td>%4</td></tr>")
                    .arg(text(heading), text(project.name), text(project.file.isEmpty() ? tr("not saved yet") : project.file), text(date(project.modified)));
    };
    about(m_comparison.leftName(), m_left);
    about(m_comparison.rightName(), m_right);
    html += "</table>";

    const int count = m_comparison.count(m_all);
    QString summary = count == 0 ? tr("No differences.") : count == 1 ? tr("1 difference.") : tr("%1 differences.").arg(count);
    summary += ' ' + (m_all ? tr("With names, notes, and positions.") : tr("Only what changes the relay, without names, notes, and positions."));
    html += "<p>" + text(summary) + "<br>" + text(tr("Made on %1.").arg(date(m_made))) + "</p>";

    for (const DifferenceGroup& group : m_comparison.groups(m_all)) {
        html += "<h2>" + text(group.title) + "</h2><table width='100%' cellspacing='0' border='1' style='border-collapse: collapse; border-color: #d0d7de;'><thead><tr>";
        const QList<QPair<QString, int>> columns{{tr("Element"), 20}, {tr("Setting"), 20}, {m_comparison.leftName(), 23}, {m_comparison.rightName(), 23}, {tr("Sheet"), 14}};
        for (const auto& [title, width] : columns) html += QString("<th width='%1%'>%2</th>").arg(width).arg(text(title));
        html += "</tr></thead>";
        for (const Difference& d : group.items) {
            html += "<tr>";
            for (const QString& s : {d.what, d.setting, d.left, d.right, d.sheet}) html += "<td>" + text(s) + "</td>";
            html += "</tr>";
            for (const Difference& detail : d.details) {
                html += "<tr class='detail'>";
                html += "<td class='detail'>&nbsp;&nbsp;&nbsp;" + text(detail.what) + "</td>";
                for (const QString& s : {detail.setting, detail.left, detail.right, detail.sheet}) html += "<td class='detail'>" + text(s) + "</td>";
                html += "</tr>";
            }
        }
        html += "</table>";
    }
    return html;
}

bool ComparisonReport::savePdf(const QString& path, QString* error) const
{
    QSaveFile out(path); // a report that is open in a viewer can't be written, and must not end up half
    if (!out.open(QIODevice::WriteOnly)) {
        if (error) *error = out.errorString();
        return false;
    }
    {
        QPdfWriter writer(&out);
        writer.setTitle(tr("%1 and %2").arg(m_comparison.leftName(), m_comparison.rightName()));
        writer.setCreator("LogicElements IDE");
        const bool letter = QLocale().measurementSystem() == QLocale::ImperialUSSystem;
        writer.setPageLayout(QPageLayout(QPageSize(letter ? QPageSize::Letter : QPageSize::A4), QPageLayout::Landscape, QMarginsF(0, 0, 0, 0)));
        QTextDocument document;
        document.setDefaultFont(QFont("Segoe UI", 9));
        document.setHtml(toHtml());
        document.print(&writer); // it numbers the pages
    }
    if (out.commit()) return true;
    if (error) *error = out.errorString();
    return false;
}
