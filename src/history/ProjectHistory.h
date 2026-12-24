#pragma once

#include "StateChain.h"
#include <QtCore/QByteArray>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QString>

/** Something that was done, which can be undone */
struct HistoryStep
{
    int number = 0;     // of the state that it led to, for HistoryMark::number
    QString action;     // "Add AND"
    QDateTime time;
    QString author;     // empty if they never gave a name
    QString sheet;      // where it was done
};

/** A save. It stays when the steps around it are gone */
struct HistoryMark
{
    int number = 0;     // of the state that was saved
    QDateTime time;
    QString author;
    QString note;       // empty until somebody writes one
};

/** A line of the history: the state after so many steps, or the one of a mark */
struct HistoryPlace
{
    enum class Kind { Step, Mark };
    Kind kind = Kind::Step;
    int index = 0;      // the number of steps that are done there, or the place in marks()

    bool isMark() const { return kind == Kind::Mark; }
    bool operator==(const HistoryPlace& other) const { return kind == other.kind && index == other.index; }
};

/**
 * What was done in a project, as plain data: the steps that undo and redo go through, and a mark for each save. The
 * project file keeps it, so both work after a restart and on another computer.
 *
 * A state is what JsonSerializer makes of the project, without what isn't the user's work: see stateOf().
 */
class ProjectHistory
{
public:
    ProjectHistory() = default;
    /** Nothing was done yet */
    explicit ProjectHistory(const QJsonObject& state) : m_states(state) {}

    static QJsonObject stateOf(QJsonObject project);

    /** From a project file, whose state is given. If the two don't fit, error says why and the history is empty */
    static ProjectHistory fromJson(const QJsonObject& saved, const QJsonObject& state, QString* error = nullptr);
    QJsonObject toJson() const;
    /** The history of a project that a file has, as it is opened to work on. It starts with a mark for the save. If the
     *  file has none, or one that can't be used, which error says, it starts here */
    static ProjectHistory ofFile(const QJsonObject& file, QString* error = nullptr);

    /** The present one */
    const QJsonObject& state() const { return m_states.state(); }
    /** How many of the steps are done. Those after them were undone */
    int index() const { return m_states.index(); }
    const QList<HistoryStep>& steps() const { return m_steps; }
    const QList<HistoryMark>& marks() const { return m_marks; }

    /** What was undone is gone then, except for the marks. Beyond the limit, the oldest steps go */
    void addStep(const HistoryStep& step, const QJsonObject& state, int limit);
    /** A save of the present state. False if the last one saved the same */
    bool addMark(const QDateTime& time, const QString& author);
    void setNote(int mark, const QString& note) { m_marks[mark].note = note; }
    /** The present state reads a little differently now, such as with another version of the program. Nothing was done */
    void settle(const QJsonObject& state);

    /** As undo and redo do. False if the changes can't be read */
    bool goTo(int index);
    /** How many steps lead to a place, or -1 for a mark that they don't lead to any more */
    int indexOf(const HistoryPlace& place) const;
    /** Empty if the changes can't be read */
    QJsonObject stateAt(const HistoryPlace& place) const;
    /** What to call it */
    QString titleOf(const HistoryPlace& place) const;
    /** Not valid for the start */
    QDateTime timeOf(const HistoryPlace& place) const;
    QString authorOf(const HistoryPlace& place) const;
    /** All places, from the oldest one */
    QList<HistoryPlace> timeline() const;

private:
    int numberAt(int index) const { return index == 0 ? m_first : m_steps[index - 1].number; }
    int nextNumber() const;
    QByteArray pack() const;
    bool unpack() const;
    static QByteArray checkOf(const QJsonObject& state, const QByteArray& packed);

    QList<HistoryStep> m_steps;
    QList<HistoryMark> m_marks;
    int m_first = 0;                 // number of the state before the steps
    // The changes of a file stay packed until something needs them
    mutable StateChain m_states;     // before and after each step
    mutable StateChain m_saved;      // of each mark
    mutable QByteArray m_packed;
};
