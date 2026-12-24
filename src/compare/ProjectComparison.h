#pragma once

#include "ElementMatching.h"

/** One line of the comparison */
struct Difference
{
    QString what;              // the element, variable, or pin
    QString setting;           // what about it, such as "Pickup" or "only in Feeder 2"
    QString left, right;       // the values
    QString sheet;
    bool affectsRelay = true;  // false for names, notes, and positions
    // The element, to jump to it and to correct its partner. Empty if there is none on that side
    QString leftId, rightId, moduleId;
    QList<Difference> details; // the settings that use a variable, the lines of a code block, and so on
};

struct DifferenceGroup
{
    QString title;             // "Settings", or a module
    QList<Difference> items;
};

/** What differs between two projects. The left one is the one that is open */
class ProjectComparison
{
public:
    ProjectComparison() = default;
    ProjectComparison(const ProjectSnapshot& left, const ProjectSnapshot& right, const MatchCorrections& corrections = {});

    /** The groups that have lines. all: also what doesn't change the relay */
    QList<DifferenceGroup> groups(bool all) const;
    int count(bool all) const;
    /** What the lines and headings call the projects */
    QString leftName() const { return m_leftName; }
    QString rightName() const { return m_rightName; }

private:
    QList<DifferenceGroup> m_groups;
    QString m_leftName, m_rightName;
};
