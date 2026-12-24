#include "stdafx.h"
#include "ElementMatching.h"
#include <algorithm>

// --- Wires ----------------------------------------------------------------------------------------------------------

WireSources::WireSources(const SnapshotCircuit& circuit)
{
    QHash<QPair<int, QString>, QList<QPair<int, QString>>> wires; // from an input to the outputs on it
    QHash<QString, QList<int>> senders;
    for (const SnapshotWire& wire : circuit.wires) wires[{wire.to, wire.input}].append({wire.from, wire.output});
    for (int i = 0; i < circuit.elements.size(); ++i) {
        if (circuit.elements[i].isTag() && !circuit.elements[i].receives()) senders[circuit.elements[i].label()] << i;
    }

    QHash<int, QStringList> wiredInputs;
    for (const SnapshotWire& wire : circuit.wires) {
        if (!wiredInputs[wire.to].contains(wire.input)) wiredInputs[wire.to] << wire.input;
    }

    const auto follow = [&](auto self, int element, const QString& output, QSet<int>& seen, QList<WireSource>& found) -> void {
        const SnapshotElement& source = circuit.elements[element];
        if (!source.isTag()) {
            found.append({element, output, {}});
            return;
        }
        if (seen.contains(element)) return;
        seen.insert(element);
        const QList<int> sending = senders.value(source.label());
        if (sending.isEmpty()) found.append({-1, {}, source.label()});
        for (int sender : sending) {
            for (const QString& input : wiredInputs.value(sender)) {
                for (const auto& [from, pin] : wires.value({sender, input})) self(self, from, pin, seen, found);
            }
        }
    };

    for (int i = 0; i < circuit.elements.size(); ++i) {
        const SnapshotElement& element = circuit.elements[i];
        if (element.isTag()) continue;
        QStringList inputs = wiredInputs.value(i);
        std::sort(inputs.begin(), inputs.end(), [&](const QString& a, const QString& b) { return element.inputs.indexOf(a) < element.inputs.indexOf(b); });
        m_inputs[i] = inputs;
        for (const QString& input : inputs) {
            QList<WireSource> found;
            QSet<int> seen;
            for (const auto& [from, pin] : wires.value({i, input})) follow(follow, from, pin, seen, found);
            m_sources[{i, input}] = found;
            for (const WireSource& source : found) {
                if (source.element >= 0) m_targets[source.element].append({i, input, source.output});
            }
        }
    }
}

// --- What the user said ---------------------------------------------------------------------------------------------

void MatchCorrections::forget(const QString& moduleId, const QString& left, const QString& right)
{
    m_pairs.remove(moduleId + left);
    m_pairs.removeIf([&](const std::pair<const QString&, QString&>& pair) { return pair.second == right && pair.first.startsWith(moduleId); });
    m_left.remove(moduleId + left);
    m_right.remove(moduleId + right);
}

void MatchCorrections::pair(const QString& moduleId, const QString& left, const QString& right)
{
    forget(moduleId, left, right);
    m_pairs.insert(moduleId + left, right);
}

void MatchCorrections::separate(const QString& moduleId, const QString& left, const QString& right)
{
    forget(moduleId, left, right);
    m_left.insert(moduleId + left);
    m_right.insert(moduleId + right);
}

// --- Matching -------------------------------------------------------------------------------------------------------

ElementMatching::ElementMatching(const SnapshotCircuit& left, const WireSources& leftSources, const SnapshotCircuit& right,
                                 const WireSources& rightSources, const QHash<QString, QString>& modules,
                                 const MatchCorrections& corrections, const QString& moduleId)
    : m_leftCircuit(left), m_rightCircuit(right), m_modules(modules)
{
    QHash<QString, int> places;
    for (int i = 0; i < right.elements.size(); ++i) {
        places.insert(right.elements[i].nodeId(), i);
        if (!corrections.isAloneRight(moduleId, right.elements[i].nodeId())) m_openRight.insert(i);
    }
    for (int i = 0; i < left.elements.size(); ++i) {
        const QString id = left.elements[i].nodeId();
        if (corrections.isAloneLeft(moduleId, id)) continue;
        const int partner = places.value(corrections.partnerOf(moduleId, id), -1);
        if (partner >= 0) match(i, partner);
        else m_openLeft.insert(i);
    }

    matchBy([](const SnapshotElement& e) { return e.nodeId(); });
    matchBy([](const SnapshotElement& e) { return e.label().toLower(); });
    matchBy([](const SnapshotElement& e) { return e.label().toLower() + '\n' + e.sheet.toLower(); });
    matchBy([](const SnapshotElement& e) { return e.getRawProperty("address").toString().toUpper(); });
    matchByWiring(leftSources, rightSources);
}

void ElementMatching::match(int left, int right)
{
    m_right[left] = right;
    m_left[right] = left;
    m_openLeft.remove(left);
    m_openRight.remove(right);
}

bool ElementMatching::canMatch(int left, int right) const
{
    const SnapshotElement& a = m_leftCircuit.elements[left];
    const SnapshotElement& b = m_rightCircuit.elements[right];
    return a.nodeType() == b.nodeType() && (!a.isModule() || m_modules.value(a.instanceOf, a.instanceOf) == b.instanceOf);
}

/** Matches those whose key only one element has on each side */
void ElementMatching::matchBy(const std::function<QString(const SnapshotElement&)>& key)
{
    const auto byKey = [&](const SnapshotCircuit& circuit, const QSet<int>& open) {
        QHash<QString, QList<int>> found;
        for (int i : open) {
            const QString value = key(circuit.elements[i]);
            if (!value.isEmpty()) found[circuit.elements[i].nodeType() + '\n' + value] << i;
        }
        return found;
    };
    const auto left = byKey(m_leftCircuit, m_openLeft), right = byKey(m_rightCircuit, m_openRight);
    for (auto it = left.begin(); it != left.end(); ++it) {
        const QList<int> others = right.value(it.key());
        if (it->size() == 1 && others.size() == 1 && canMatch(it->first(), others.first())) match(it->first(), others.first());
    }
}

void ElementMatching::matchByWiring(const WireSources& leftSources, const WireSources& rightSources)
{
    struct Candidate { int left, right; double score; };
    const auto inOrder = [](const QSet<int>& open, const SnapshotCircuit& circuit) {
        QMap<QString, QList<int>> byType;
        QList<int> sorted(open.begin(), open.end());
        std::sort(sorted.begin(), sorted.end());
        for (int i : sorted) {
            if (!circuit.elements[i].isTag() && !circuit.elements[i].isNote()) byType[circuit.elements[i].nodeType()] << i;
        }
        return byType;
    };
    // The wires that two elements have in common, as far as their neighbors match
    const auto commonWires = [&](int left, int right) {
        int common = 0;
        for (const QString& input : leftSources.inputsOf(left)) {
            const QList<WireSource> others = rightSources.of(right, input);
            for (const WireSource& source : leftSources.of(left, input)) {
                common += std::any_of(others.begin(), others.end(), [&](const WireSource& other) {
                    if (source.element < 0 || other.element < 0) return source.element == other.element && source.tag == other.tag;
                    return rightOf(source.element) == other.element && source.output == other.output;
                });
            }
        }
        const auto driven = rightSources.drivenBy(right);
        for (const WireSources::Target& target : leftSources.drivenBy(left)) {
            const int partner = rightOf(target.element);
            common += partner >= 0 && std::any_of(driven.begin(), driven.end(), [&](const WireSources::Target& other) {
                return other.element == partner && other.input == target.input && other.output == target.output;
            });
        }
        return common;
    };
    // How much of their settings is the same, from 0 to 1
    const auto alike = [](const SnapshotElement& a, const SnapshotElement& b) {
        const QVariantMap x = a.properties(), y = b.properties();
        if (x.isEmpty() && y.isEmpty()) return 1.0;
        int same = 0;
        for (auto it = x.begin(); it != x.end(); ++it) same += y.contains(it.key()) && y[it.key()] == it.value();
        return double(same) / qMax(x.size(), y.size());
    };

    // Each round knows more neighbors than the one before. Without any left, the best guess helps the next round on
    for (bool guess = false;;) {
        QList<Candidate> candidates;
        const auto left = inOrder(m_openLeft, m_leftCircuit), right = inOrder(m_openRight, m_rightCircuit);
        for (auto it = left.begin(); it != left.end(); ++it) {
            const QList<int> others = right.value(it.key());
            for (int a : *it) {
                for (int b : others) {
                    if (!canMatch(a, b)) continue;
                    const SnapshotElement& x = m_leftCircuit.elements[a];
                    const SnapshotElement& y = m_rightCircuit.elements[b];
                    const int wires = commonWires(a, b);
                    const double same = alike(x, y);
                    const bool sameSheet = x.sheet.compare(y.sheet, Qt::CaseInsensitive) == 0;
                    const bool only = it->size() == 1 && others.size() == 1; // the only one of its type that is left
                    if (guess ? !wires && !only && !(sameSheet && same == 1.0) : !wires) continue;
                    candidates.append({a, b, 3.0 * wires + 2.0 * same + (sameSheet ? 1.0 : 0.0)
                                                            + (x.label().compare(y.label(), Qt::CaseInsensitive) == 0 ? 1.0 : 0.0)});
                }
            }
        }
        if (candidates.isEmpty()) {
            if (guess) return;
            guess = true;
            continue;
        }
        std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
        if (guess) {
            match(candidates.first().left, candidates.first().right);
            guess = false;
            continue;
        }
        for (const Candidate& candidate : candidates) {
            if (isFree(candidate.left, candidate.right)) match(candidate.left, candidate.right);
        }
    }
}
