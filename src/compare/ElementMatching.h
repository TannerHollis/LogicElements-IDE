#pragma once

#include "ProjectSnapshot.h"
#include <QtCore/QPair>
#include <QtCore/QSet>
#include <functional>

/** What drives an input: the output of an element, or a tag that nothing here sends */
struct WireSource
{
    int element = -1;
    QString output;
    QString tag;
};

/** What drives each input of a circuit. Tags are followed to what sends them, as they are only names for wires */
class WireSources
{
public:
    explicit WireSources(const SnapshotCircuit& circuit);
    /** For the input of an element, by its place */
    QList<WireSource> of(int element, const QString& input) const { return m_sources.value({element, input}); }
    /** The wired inputs of an element, in the order of its pins */
    QStringList inputsOf(int element) const { return m_inputs.value(element); }
    /** The inputs that an element drives: their elements, with the input and the output */
    struct Target { int element; QString input, output; };
    QList<Target> drivenBy(int element) const { return m_targets.value(element); }

private:
    QHash<QPair<int, QString>, QList<WireSource>> m_sources;
    QHash<int, QStringList> m_inputs;
    QHash<int, QList<Target>> m_targets;
};

/** What the user said about elements that belong together, or don't. By the id of their module, empty on the sheets */
class MatchCorrections
{
public:
    void pair(const QString& moduleId, const QString& left, const QString& right);
    /** They aren't the same element, and neither gets another one by itself */
    void separate(const QString& moduleId, const QString& left, const QString& right);
    void clear() { *this = {}; }
    bool isEmpty() const { return m_pairs.isEmpty() && m_left.isEmpty() && m_right.isEmpty(); }

    QString partnerOf(const QString& moduleId, const QString& left) const { return m_pairs.value(moduleId + left); }
    bool isAloneLeft(const QString& moduleId, const QString& left) const { return m_left.contains(moduleId + left); }
    bool isAloneRight(const QString& moduleId, const QString& right) const { return m_right.contains(moduleId + right); }

private:
    void forget(const QString& moduleId, const QString& left, const QString& right);

    QHash<QString, QString> m_pairs;
    QSet<QString> m_left, m_right;
};

/** Which element of one circuit is which of the other, by their places */
class ElementMatching
{
public:
    /**
     * First what the user said, then the same id, the same name, the same address, and at last what they are wired to
     * and how they are set. Only elements of one type match, and instances only of modules that match.
     */
    ElementMatching(const SnapshotCircuit& left, const WireSources& leftSources, const SnapshotCircuit& right, const WireSources& rightSources,
                    const QHash<QString, QString>& modules, const MatchCorrections& corrections, const QString& moduleId);

    int rightOf(int left) const { return m_right.value(left, -1); }
    int leftOf(int right) const { return m_left.value(right, -1); }

private:
    void match(int left, int right);
    void matchBy(const std::function<QString(const SnapshotElement&)>& key);
    void matchByWiring(const WireSources& leftSources, const WireSources& rightSources);
    bool canMatch(int left, int right) const;
    bool isFree(int left, int right) const { return m_openLeft.contains(left) && m_openRight.contains(right); }

    const SnapshotCircuit& m_leftCircuit;
    const SnapshotCircuit& m_rightCircuit;
    const QHash<QString, QString>& m_modules;
    QHash<int, int> m_right, m_left;
    QSet<int> m_openLeft, m_openRight; // without a partner yet
};
