#pragma once

#include "ProjectComparison.h"
#include <QtCore/QDateTime>

/** What a report says about one of the projects */
struct ReportedProject
{
    QString name;
    QString file;              // without its folder. Empty if it was never saved
    QDateTime modified;
};

/** A comparison to keep or to hand on */
class ComparisonReport
{
public:
    /** all: also what doesn't change the relay */
    ComparisonReport(const ProjectComparison& comparison, const ReportedProject& left, const ReportedProject& right, bool all);

    /** A table that Excel opens: a row for each line, and for each of its details */
    QString toCsv() const;
    QString toHtml() const;
    bool saveCsv(const QString& path, QString* error = nullptr) const;
    bool savePdf(const QString& path, QString* error = nullptr) const;

private:
    const ProjectComparison& m_comparison;
    ReportedProject m_left, m_right;
    bool m_all;
    QDateTime m_made = QDateTime::currentDateTime();
};
