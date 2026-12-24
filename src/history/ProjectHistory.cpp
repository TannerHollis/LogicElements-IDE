#include "stdafx.h"
#include "ProjectHistory.h"
#include "JsonDifference.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QJsonDocument>
#include <algorithm>

namespace {

constexpr int Format = 1;

QString tr(const char* text) { return QCoreApplication::translate("ProjectHistory", text); }

QJsonObject withoutEmpty(QJsonObject object)
{
    for (auto it = object.begin(); it != object.end();) it = it->toString("-").isEmpty() ? object.erase(it) : ++it;
    return object;
}

QString toText(const QDateTime& time) { return time.toUTC().toString(Qt::ISODateWithMs); }
QDateTime toTime(const QJsonValue& text) { return QDateTime::fromString(text.toString(), Qt::ISODateWithMs).toLocalTime(); }

} // namespace

QJsonObject ProjectHistory::stateOf(QJsonObject project)
{
    // The history itself, times of saving, and what a compile found
    for (const char* key : {"history", "created", "statistics"}) project.remove(QLatin1String(key));
    QJsonObject info = project["project"].toObject();
    info.remove("modifiedDate");
    info.remove("ed25519SecretKeyHex"); // a key that was taken out of the project must not stay here
    project["project"] = info;
    return project;
}

// --- Steps and marks

int ProjectHistory::nextNumber() const
{
    int last = m_first;
    for (const HistoryStep& step : m_steps) last = qMax(last, step.number);
    for (const HistoryMark& mark : m_marks) last = qMax(last, mark.number);
    return last + 1;
}

void ProjectHistory::addStep(const HistoryStep& step, const QJsonObject& state, int limit)
{
    if (!unpack()) *this = ProjectHistory(m_states.state());
    m_steps.resize(index());
    m_steps.append(step);
    m_steps.last().number = nextNumber();
    m_states.append(state);

    const int tooMany = int(m_steps.size()) - qMax(1, limit);
    if (tooMany <= 0) return;
    m_first = m_steps[tooMany - 1].number;
    m_steps.remove(0, tooMany);
    m_states.dropFirst(tooMany);
}

bool ProjectHistory::addMark(const QDateTime& time, const QString& author)
{
    if (!unpack()) *this = ProjectHistory(m_states.state());
    if (!m_marks.isEmpty() && m_saved.state() == state()) return false;
    m_saved.append(state());
    m_marks.append({numberAt(index()), time, author, {}});
    return true;
}

void ProjectHistory::settle(const QJsonObject& state)
{
    if (state == m_states.state()) return;
    if (!unpack()) *this = ProjectHistory(m_states.state());
    if (!m_marks.isEmpty() && m_saved.state() == m_states.state()) m_saved.replace(state);
    m_states.replace(state);
}

bool ProjectHistory::goTo(int index)
{
    return unpack() && m_states.goTo(index);
}

int ProjectHistory::indexOf(const HistoryPlace& place) const
{
    if (!place.isMark()) return place.index;
    const int number = m_marks[place.index].number;
    for (int i = 0; i <= m_steps.size(); ++i) {
        if (numberAt(i) == number) return i;
    }
    return -1;
}

QJsonObject ProjectHistory::stateAt(const HistoryPlace& place) const
{
    if (!unpack()) return {};
    StateChain chain = place.isMark() ? m_saved : m_states;
    return chain.goTo(place.index) ? chain.state() : QJsonObject();
}

QString ProjectHistory::titleOf(const HistoryPlace& place) const
{
    if (!place.isMark()) return place.index == 0 ? tr("Start") : m_steps[place.index - 1].action;
    const QString note = m_marks[place.index].note;
    return note.isEmpty() ? tr("Saved") : tr("Saved: %1").arg(note);
}

QDateTime ProjectHistory::timeOf(const HistoryPlace& place) const
{
    if (place.isMark()) return m_marks[place.index].time;
    return place.index == 0 ? QDateTime() : m_steps[place.index - 1].time;
}

QString ProjectHistory::authorOf(const HistoryPlace& place) const
{
    if (place.isMark()) return m_marks[place.index].author;
    return place.index == 0 ? QString() : m_steps[place.index - 1].author;
}

QList<HistoryPlace> ProjectHistory::timeline() const
{
    QList<HistoryPlace> places;
    int mark = 0;
    const auto takeMarks = [&](const auto& isDue) {
        while (mark < m_marks.size() && isDue(m_marks[mark])) places.append({HistoryPlace::Kind::Mark, mark++});
    };
    // The start has no time. A save of it is its line too
    const auto beforeSteps = [this](const HistoryMark& saved) { return m_steps.isEmpty() || saved.time < m_steps.first().time; };
    takeMarks([&](const HistoryMark& saved) { return saved.number != m_first && beforeSteps(saved); });
    if (mark == m_marks.size() || !beforeSteps(m_marks[mark])) places.append({HistoryPlace::Kind::Step, 0});
    for (int i = 0; i < m_steps.size(); ++i) {
        takeMarks([&](const HistoryMark& saved) { return saved.time < m_steps[i].time; });
        places.append({HistoryPlace::Kind::Step, i + 1});
    }
    takeMarks([](const HistoryMark&) { return true; });
    return places;
}

// --- In the file

QByteArray ProjectHistory::pack() const
{
    if (!m_packed.isEmpty()) return m_packed;
    QJsonObject changes{{"steps", m_states.changes()}, {"marks", m_saved.changes()}};
    // The last save is the project itself, except in an autosave
    if (!m_marks.isEmpty()) changes["last_mark"] = JsonDifference::between(state(), m_saved.state());
    return qCompress(QJsonDocument(changes).toJson(QJsonDocument::Compact), 9);
}

bool ProjectHistory::unpack() const
{
    if (m_packed.isEmpty()) return true;
    const QJsonObject changes = QJsonDocument::fromJson(qUncompress(m_packed)).object();
    const QJsonArray steps = changes["steps"].toArray(), marks = changes["marks"].toArray();
    QJsonValue lastMark = state();
    if (steps.size() != m_steps.size() || marks.size() != qMax<qsizetype>(0, m_marks.size() - 1)) return false;
    if (!JsonDifference::apply(lastMark, changes["last_mark"], JsonDifference::Direction::Forward)) return false;
    m_states = StateChain(m_states.state(), m_states.index(), steps);
    if (!m_marks.isEmpty()) m_saved = StateChain(lastMark.toObject(), int(marks.size()), marks);
    m_packed.clear();
    return true;
}

QByteArray ProjectHistory::checkOf(const QJsonObject& state, const QByteArray& packed)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QJsonDocument(state).toJson(QJsonDocument::Compact));
    hash.addData(packed);
    return hash.result().toBase64();
}

QJsonObject ProjectHistory::toJson() const
{
    QJsonArray steps, marks;
    for (const HistoryStep& s : m_steps) {
        steps.append(withoutEmpty({{"number", s.number}, {"action", s.action}, {"time", toText(s.time)}, {"author", s.author}, {"sheet", s.sheet}}));
    }
    for (const HistoryMark& m : m_marks) {
        marks.append(withoutEmpty({{"number", m.number}, {"time", toText(m.time)}, {"author", m.author}, {"note", m.note}}));
    }
    const QByteArray packed = pack();
    return {{"format", Format}, {"first", m_first}, {"done", index()}, {"steps", steps}, {"marks", marks},
            {"changes", QString::fromLatin1(packed.toBase64())}, {"check", QString::fromLatin1(checkOf(state(), packed))}};
}

ProjectHistory ProjectHistory::ofFile(const QJsonObject& file, QString* error)
{
    const QJsonObject state = stateOf(file);
    ProjectHistory history = file.contains("history") ? fromJson(file["history"].toObject(), state, error) : ProjectHistory(state);
    if (history.m_marks.isEmpty()) history.addMark(QDateTime::fromString(file["created"].toString(), Qt::ISODate), {}); // it was saved then
    return history;
}

ProjectHistory ProjectHistory::fromJson(const QJsonObject& saved, const QJsonObject& state, QString* error)
{
    const auto fail = [&](const QString& why) {
        if (error) *error = why;
        return ProjectHistory(state);
    };
    if (saved["format"].toInt() > Format) return fail(tr("it is from a newer version of the IDE"));

    ProjectHistory history;
    history.m_first = saved["first"].toInt();
    for (const QJsonValue& s : saved["steps"].toArray()) {
        history.m_steps.append({s["number"].toInt(), s["action"].toString(), toTime(s["time"]), s["author"].toString(), s["sheet"].toString()});
    }
    for (const QJsonValue& m : saved["marks"].toArray()) {
        history.m_marks.append({m["number"].toInt(), toTime(m["time"]), m["author"].toString(), m["note"].toString()});
    }
    const int done = saved["done"].toInt(-1);
    history.m_states = StateChain(state, done);
    history.m_packed = QByteArray::fromBase64(saved["changes"].toString().toLatin1());
    if (done < 0 || done > history.m_steps.size() || history.m_packed.isEmpty()) return fail(tr("it is damaged"));
    if (saved["check"].toString().toLatin1() != checkOf(state, history.m_packed)) {
        return fail(tr("it is damaged, or something else has changed the file"));
    }
    return history;
}
