#include "stdafx.h"
#include "ProjectComparison.h"
#include "../dialogs/HdlLanguage.h"
#include "../elements/ElementSpec.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QRegularExpression>

static QString tr(const char* text) { return QCoreApplication::translate("ProjectComparison", text); }

namespace {

// --- Values ---------------------------------------------------------------------------------------------------------

/** The same number is the same value however it's written: 5, 5.0, "5", and true and 1 */
bool sameValue(const QVariant& a, const QVariant& b)
{
    const auto number = [](const QVariant& v, bool* ok) {
        const QString text = v.toString().trimmed();
        if (v.typeId() == QMetaType::Bool || text == "true" || text == "false") {
            *ok = true;
            return v.toBool() ? 1.0 : 0.0;
        }
        return text.toDouble(ok);
    };
    const auto isUnset = [](const QVariant& v) { return !v.isValid() || v.isNull() || (v.typeId() == QMetaType::QString && v.toString().trimmed().isEmpty()); };
    if (isUnset(a) || isUnset(b)) return (isUnset(a) || a.toString() == "false") && (isUnset(b) || b.toString() == "false");
    bool isNumber = false, areNumbers = false;
    const double x = number(a, &isNumber), y = number(b, &areNumbers);
    if (isNumber && areNumbers) return x == y || qAbs(x - y) <= 1e-9 * qMax(qAbs(x), qAbs(y));
    if (a.typeId() == QMetaType::QVariantList || a.typeId() == QMetaType::QVariantMap) return QJsonValue::fromVariant(a) == QJsonValue::fromVariant(b);
    return a.toString().trimmed() == b.toString().trimmed();
}

/** "reset_time" as "Reset time" */
QString words(QString key)
{
    key.replace(QRegularExpression("([a-z])([A-Z])"), "\\1 \\2").replace('_', ' ');
    key = key.trimmed().toLower();
    if (!key.isEmpty()) key[0] = key[0].toUpper();
    return key;
}

/** The pins of a code block, as "va: complex, hz: float" */
QString pinList(const QVariantList& pins)
{
    QStringList names;
    for (const QVariant& pin : pins) {
        const QVariantMap m = pin.toMap();
        names << (m.isEmpty() ? pin.toString() : m.value("type").toString().isEmpty() ? m.value("name").toString() : m.value("name").toString() + ": " + m.value("type").toString());
    }
    return names.join(", ");
}

QString valueText(const SettingSpec* setting, const QVariant& value)
{
    if (value.typeId() == QMetaType::QVariantList) return pinList(value.toList());
    const QString text = value.toString().trimmed();
    if (!value.isValid() || text.isEmpty()) return tr("not set");
    if (setting) {
        const int choice = int(setting->choiceValues.indexOf(value));
        if (choice >= 0) return setting->choices.value(choice, text);
    }
    if (value.typeId() == QMetaType::Bool || (setting && setting->kind == SettingSpec::Kind::Check)) return value.toBool() ? tr("on") : tr("off");
    bool isNumber = false;
    const double number = text.toDouble(&isNumber);
    if (!isNumber) return text;
    return QString::number(number, 'g', 10) + (setting ? setting->suffix : QString());
}

// --- Code -----------------------------------------------------------------------------------------------------------

/** The code as the compiler reads it: without comments and white space */
QStringList codeWords(const QString& code)
{
    QStringList words;
    for (const Hdl::Token& token : Hdl::tokenize(code)) {
        if (!token.isComment()) words << token.text;
    }
    return words;
}

/** The lines that differ, each with its number */
QList<Difference> changedLines(const QString& left, const QString& right)
{
    const QStringList a = left.split('\n'), b = right.split('\n');
    // The longest run of lines that both have, from each pair of lines on
    QVector<QVector<int>> run(a.size() + 1, QVector<int>(b.size() + 1, 0));
    const auto same = [&](qsizetype i, qsizetype j) { return a[i].simplified() == b[j].simplified(); };
    for (qsizetype i = a.size() - 1; i >= 0; --i) {
        for (qsizetype j = b.size() - 1; j >= 0; --j) run[i][j] = same(i, j) ? run[i + 1][j + 1] + 1 : qMax(run[i + 1][j], run[i][j + 1]);
    }
    QList<Difference> lines;
    QList<qsizetype> gone, added;
    const auto flush = [&] {
        for (qsizetype k = 0; k < qMax(gone.size(), added.size()); ++k) {
            Difference line;
            const qsizetype i = gone.value(k, -1), j = added.value(k, -1);
            line.what = i >= 0 && j >= 0 && i != j ? tr("Line %1, %2").arg(i + 1).arg(j + 1) : tr("Line %1").arg((i >= 0 ? i : j) + 1);
            if (i >= 0) line.left = a[i].trimmed();
            if (j >= 0) line.right = b[j].trimmed();
            lines.append(line);
        }
        gone.clear();
        added.clear();
    };
    for (qsizetype i = 0, j = 0; i < a.size() || j < b.size();) {
        if (i < a.size() && j < b.size() && same(i, j)) {
            flush();
            ++i, ++j;
        } else if (j >= b.size() || (i < a.size() && run[i + 1][j] >= run[i][j + 1])) {
            if (!a[i].trimmed().isEmpty()) gone << i;
            ++i;
        } else {
            if (!b[j].trimmed().isEmpty()) added << j;
            ++j;
        }
    }
    flush();
    return lines;
}

// --- Settings -------------------------------------------------------------------------------------------------------

/** What people read or see, and the relay doesn't */
bool isForPeople(const QString& key)
{
    static const QSet<QString> keys{"alias", "title", "subtitle", "note", "description", "units", "color", "width", "height"};
    return keys.contains(key);
}

/** The marks for the recorders, which projects keep in several ways. Compared by what they mean */
bool isRecorderMark(const QString& key)
{
    static const QSet<QString> keys{"ser", "serEnabled", "serTrigger", "ser_trigger", "eventRecEnabled", "event_rec_enabled", "eventRecLevel", "event_rec_levels_mask"};
    return keys.contains(key);
}

QString serMark(const SnapshotElement& element)
{
    return element.isSerEnabled() ? words(element.serTrigger()) : tr("off");
}

QString eventMark(const SnapshotElement& element)
{
    QStringList levels;
    for (int level : element.eventRecLevels()) levels << QString::number(level);
    return levels.isEmpty() ? tr("off") : tr("level %1").arg(levels.join(", "));
}

/** The two projects, with what is known about both while their differences are collected */
class Collector
{
public:
    Collector(const ProjectSnapshot& left, const ProjectSnapshot& right, const MatchCorrections& corrections, const QString& leftName, const QString& rightName)
        : m_left(left), m_right(right), m_corrections(corrections), m_onlyLeft(tr("only in %1").arg(leftName)), m_onlyRight(tr("only in %1").arg(rightName))
    {
        matchModules();
        matchVariables();
    }

    QList<DifferenceGroup> collect()
    {
        const DifferenceGroup project{tr("Project"), projectLines()};
        Lines sheets = compareCircuits(m_left.circuit, m_right.circuit, {}, {});
        QList<DifferenceGroup> modules = moduleGroups(); // before the variables, which list who uses them
        for (const QString& sheet : m_left.sheets) {
            if (!m_right.sheets.contains(sheet, Qt::CaseInsensitive)) sheets.elements.append(forPeople(tr("Sheet %1").arg(sheet), m_onlyLeft));
        }
        for (const QString& sheet : m_right.sheets) {
            if (!m_left.sheets.contains(sheet, Qt::CaseInsensitive)) sheets.elements.append(forPeople(tr("Sheet %1").arg(sheet), m_onlyRight));
        }
        QList<DifferenceGroup> groups{project,
                                      {tr("Settings"), sheets.settings},
                                      {tr("Elements"), sheets.elements},
                                      {tr("Wires"), sheets.wires},
                                      {tr("Variables"), variableLines({})},
                                      {tr("Pins"), pinLines()},
                                      {tr("Recorders"), recorderLines()}};
        return groups + modules;
    }

private:
    struct Lines { QList<Difference> settings, elements, wires; };
    /** A setting that takes its value from a variable */
    struct Use { QString what, setting, sheet, leftId, rightId, moduleId; };

    static Difference line(const QString& what, const QString& setting, const QString& left, const QString& right)
    {
        Difference d;
        d.what = what;
        d.setting = setting;
        d.left = left;
        d.right = right;
        return d;
    }

    static Difference forPeople(const QString& what, const QString& setting, const QString& left = {}, const QString& right = {})
    {
        Difference d = line(what, setting, left, right);
        d.affectsRelay = false;
        return d;
    }

    // --- What belongs together ---

    void matchModules()
    {
        QSet<QString> taken;
        const auto match = [&](auto same) {
            for (const SnapshotModule& a : m_left.modules) {
                if (m_modules.contains(a.id)) continue;
                for (const SnapshotModule& b : m_right.modules) {
                    if (taken.contains(b.id) || !same(a, b)) continue;
                    m_modules.insert(a.id, b.id);
                    taken.insert(b.id);
                    break;
                }
            }
        };
        match([](const SnapshotModule& a, const SnapshotModule& b) { return a.id == b.id; });
        match([](const SnapshotModule& a, const SnapshotModule& b) { return a.name.compare(b.name, Qt::CaseInsensitive) == 0; });
    }

    void matchVariables()
    {
        QSet<int> taken;
        const auto match = [&](auto same) {
            for (int i = 0; i < m_left.variables.size(); ++i) {
                if (m_variables.contains(i)) continue;
                for (int j = 0; j < m_right.variables.size(); ++j) {
                    const SnapshotVariable& a = m_left.variables[i];
                    const SnapshotVariable& b = m_right.variables[j];
                    const bool sameModule = a.inModule() == b.inModule() && (!a.inModule() || m_modules.value(a.target, a.target) == b.target);
                    if (taken.contains(j) || !sameModule || !same(a, b)) continue;
                    m_variables.insert(i, j);
                    taken.insert(j);
                    break;
                }
            }
        };
        const auto sameName = [](const SnapshotVariable& a, const SnapshotVariable& b) { return a.name.compare(b.name, Qt::CaseInsensitive) == 0; };
        const auto samePlace = [](const SnapshotVariable& a, const SnapshotVariable& b) {
            return a.scope == b.scope && (a.inModule() || a.target.compare(b.target, Qt::CaseInsensitive) == 0);
        };
        match([&](const SnapshotVariable& a, const SnapshotVariable& b) { return !a.id.isEmpty() && a.id == b.id; });
        match([&](const SnapshotVariable& a, const SnapshotVariable& b) { return sameName(a, b) && samePlace(a, b); });
        match(sameName); // on a sheet that is called otherwise, or for the project instead of one sheet
    }

    /** The place of a variable in the list of its project, or -1 */
    static int placeOf(const ProjectSnapshot& project, const QString& name, const QString& sheet, const QString& moduleId)
    {
        const SnapshotVariable* found = name.isEmpty() ? nullptr : project.variable(name, sheet, moduleId);
        return found ? int(found - project.variables.constData()) : -1;
    }

    static QString variableOf(const SnapshotElement& element, const QString& key)
    {
        const QString name = element.getPropertyVariable(key);
        return name.startsWith('@') || name.startsWith('$') ? name.mid(1) : name;
    }

    // --- Elements and wires ---

    Lines compareCircuits(const SnapshotCircuit& left, const SnapshotCircuit& right, const QString& leftModule, const QString& rightModule)
    {
        Lines lines;
        const WireSources leftSources(left), rightSources(right);
        const ElementMatching matching(left, leftSources, right, rightSources, m_modules, m_corrections, leftModule);

        for (int i = 0; i < left.elements.size(); ++i) {
            const SnapshotElement& a = left.elements[i];
            const int j = matching.rightOf(i);
            if (j < 0) {
                addAlone(lines, a, right, true, leftModule);
                rememberUses(&a, nullptr, leftModule, {});
                continue;
            }
            const SnapshotElement& b = right.elements[j];
            const auto place = [&](Difference d) {
                d.sheet = a.sheet;
                d.leftId = a.nodeId();
                d.rightId = b.nodeId();
                d.moduleId = leftModule;
                return d;
            };
            rememberUses(&a, &b, leftModule, rightModule);
            for (const Difference& d : settingLines(a, b, leftModule, rightModule)) lines.settings.append(place(d));
            if (a.isTag() || a.isNote()) continue;
            for (const Difference& d : wireLines(left, i, leftSources, right, j, rightSources, matching)) lines.wires.append(place(d));
        }
        for (int j = 0; j < right.elements.size(); ++j) {
            if (matching.leftOf(j) >= 0) continue;
            addAlone(lines, right.elements[j], left, false, leftModule);
            rememberUses(nullptr, &right.elements[j], leftModule, rightModule);
        }
        return lines;
    }

    void addAlone(Lines& lines, const SnapshotElement& element, const SnapshotCircuit& other, bool isLeft, const QString& moduleId)
    {
        if (element.isTag()) {
            // Only a name: worth a line if the other project doesn't have it, and then one for all its places
            const auto sameTag = [&](const Difference& d) { return d.what == tr("Tag %1").arg(element.label()); };
            const bool known = std::any_of(other.elements.begin(), other.elements.end(), [&](const SnapshotElement& e) { return e.isTag() && e.label() == element.label(); });
            if (known || std::any_of(lines.elements.begin(), lines.elements.end(), sameTag)) return;
        }
        const ElementSpec* spec = ElementSpecs::find(element.nodeType());
        QString type = spec && !spec->name.isEmpty() ? spec->name : words(element.nodeType());
        if (element.isModule()) {
            const SnapshotModule* module = (isLeft ? m_left : m_right).module(element.instanceOf);
            type = module ? tr("Module %1").arg(module->name) : tr("Module");
        }
        Difference d = line(element.isTag() ? tr("Tag %1").arg(element.label()) : element.label(), isLeft ? m_onlyLeft : m_onlyRight, isLeft ? type : QString(), isLeft ? QString() : type);
        d.affectsRelay = !element.isTag() && !element.isNote();
        d.sheet = element.sheet;
        (isLeft ? d.leftId : d.rightId) = element.nodeId();
        d.moduleId = moduleId;
        lines.elements.append(d);
    }

    QString sourceText(const SnapshotCircuit& circuit, const QList<WireSource>& sources) const
    {
        QStringList names;
        for (const WireSource& source : sources) {
            if (source.element < 0) {
                names << tr("tag %1").arg(source.tag);
                continue;
            }
            const SnapshotElement& element = circuit.elements[source.element];
            const ElementSpec* spec = ElementSpecs::find(element.nodeType());
            const bool oneOutput = spec && !spec->pinsOf ? spec->outputs.size() == 1 : !element.isModule() && element.nodeType() != "HDL_BLOCK";
            names << (oneOutput ? element.label() : element.label() + "." + source.output);
        }
        names.sort();
        return names.isEmpty() ? tr("no wire") : tr("from %1").arg(names.join(", "));
    }

    QList<Difference> wireLines(const SnapshotCircuit& left, int i, const WireSources& leftSources, const SnapshotCircuit& right, int j,
                                const WireSources& rightSources, const ElementMatching& matching) const
    {
        const auto sameSource = [&](const WireSource& a, const WireSource& b) {
            if (a.element < 0 || b.element < 0) return a.element == b.element && a.tag == b.tag;
            return matching.rightOf(a.element) == b.element && a.output == b.output;
        };
        const auto sameSources = [&](const QList<WireSource>& a, QList<WireSource> b) {
            if (a.size() != b.size()) return false;
            for (const WireSource& source : a) {
                const auto found = std::find_if(b.begin(), b.end(), [&](const WireSource& other) { return sameSource(source, other); });
                if (found == b.end()) return false;
                b.erase(found);
            }
            return true;
        };
        const SnapshotElement& element = left.elements[i];
        QStringList leftInputs = leftSources.inputsOf(i), rightInputs = rightSources.inputsOf(j);
        QList<Difference> lines;
        const auto add = [&](const QString& input, const QList<WireSource>& a, const QList<WireSource>& b) {
            lines.append(line(element.label() + "." + input, {}, sourceText(left, a), sourceText(right, b)));
        };

        if (element.isBooleanGate()) {
            // Which input of a gate a wire goes to makes no difference
            for (const QString& input : QStringList(leftInputs)) {
                for (const QString& other : rightInputs) {
                    if (!sameSources(leftSources.of(i, input), rightSources.of(j, other))) continue;
                    leftInputs.removeOne(input);
                    rightInputs.removeOne(other);
                    break;
                }
            }
            for (qsizetype k = 0; k < qMax(leftInputs.size(), rightInputs.size()); ++k) {
                add(k < leftInputs.size() ? leftInputs[k] : rightInputs[k], k < leftInputs.size() ? leftSources.of(i, leftInputs[k]) : QList<WireSource>(),
                    k < rightInputs.size() ? rightSources.of(j, rightInputs[k]) : QList<WireSource>());
            }
            return lines;
        }
        for (const QString& input : rightInputs) {
            if (!leftInputs.contains(input)) leftInputs << input;
        }
        for (const QString& input : leftInputs) {
            const QList<WireSource> a = leftSources.of(i, input), b = rightSources.of(j, input);
            if (!sameSources(a, b)) add(input, a, b);
        }
        return lines;
    }

    // --- Settings ---

    /** The value that counts: the one of the element, or else the default */
    static QVariant valueOf(const ProjectSnapshot& project, const SnapshotElement& element, const QString& key)
    {
        const QVariant value = element.getProperty(key);
        if (value.isValid()) return value;
        if (element.isModule()) {
            for (const SnapshotVariable& parameter : project.variables) {
                if (parameter.scope == "ModuleParameter" && parameter.target == element.instanceOf && parameter.name == key) return parameter.value;
            }
        }
        if (const ElementSpec* spec = ElementSpecs::find(element.nodeType())) {
            if (const SettingSpec* setting = spec->setting(key)) return setting->value;
            for (const auto& [name, usual] : spec->properties) {
                if (name == key) return usual;
            }
        }
        if (key == "input_count" && element.isBooleanGate()) return element.inputs.size();
        return {};
    }

    static QString labelOf(const SnapshotElement& element, const QString& key)
    {
        if (element.isModule() && !isForPeople(key)) return key; // the name of a parameter
        const ElementSpec* spec = ElementSpecs::find(element.nodeType());
        const SettingSpec* setting = spec ? spec->setting(key) : nullptr;
        QString label = setting ? setting->label.trimmed() : QString();
        if (label.endsWith(':')) label.chop(1);
        return label.isEmpty() ? words(key) : label;
    }

    static QString textOf(const SnapshotElement& element, const QString& key, const QVariant& value)
    {
        const ElementSpec* spec = ElementSpecs::find(element.nodeType());
        const QString text = valueText(spec ? spec->setting(key) : nullptr, value);
        const QString variable = variableOf(element, key);
        return variable.isEmpty() ? text : tr("%1 (%2)").arg(text, variable);
    }

    QList<Difference> settingLines(const SnapshotElement& a, const SnapshotElement& b, const QString& leftModule, const QString& rightModule) const
    {
        QList<Difference> lines;
        const QString what = a.label();
        if (a.label() != b.label() || a.title() != b.title()) {
            const bool labels = a.label() != b.label();
            lines.append(forPeople(what, tr("Name"), labels ? a.label() : a.title(), labels ? b.label() : b.title()));
        }
        if (a.isModule() && m_modules.value(a.instanceOf, a.instanceOf) != b.instanceOf) {
            const SnapshotModule* from = m_left.module(a.instanceOf);
            const SnapshotModule* to = m_right.module(b.instanceOf);
            lines.append(line(what, tr("Module"), from ? from->name : tr("not set"), to ? to->name : tr("not set")));
        }

        const ElementSpec* spec = ElementSpecs::find(a.nodeType());
        const QVariantMap mine = a.properties(), others = b.properties();
        QStringList keys = (spec ? spec->keys() : QStringList()) + mine.keys() + others.keys() + a.propertyVariableBindings().keys() + b.propertyVariableBindings().keys();
        if (a.isBooleanGate()) keys << "input_count";
        keys.removeDuplicates();
        for (const QString& key : keys) {
            // The name has its line already
            if (isRecorderMark(key) || key == "alias" || key == "title" || key == "tag_name" || (a.isNote() && key == "subtitle")) continue;
            const QVariant x = valueOf(m_left, a, key), y = valueOf(m_right, b, key);
            const int from = placeOf(m_left, variableOf(a, key), a.sheet, leftModule), to = placeOf(m_right, variableOf(b, key), b.sheet, rightModule);
            if (from >= 0 && to >= 0 && m_variables.value(from, -1) == to) continue; // the line of the variable says it
            const bool same = sameValue(x, y);
            if (same && variableOf(a, key) == variableOf(b, key)) continue;

            Difference d = line(what, labelOf(a, key), textOf(a, key, x), textOf(b, key, y));
            const SettingSpec* setting = spec ? spec->setting(key) : nullptr;
            const bool counts = !setting || !setting->shown || setting->shown(a) || setting->shown(b); // or else another setting makes it idle
            d.affectsRelay = !same && counts && !isForPeople(key) && !a.isNote() && !a.isTag();
            if (key == "code") {
                d.left = d.right = QString();
                d.details = changedLines(x.toString(), y.toString());
                d.affectsRelay = codeWords(x.toString()) != codeWords(y.toString());
                d.setting = d.affectsRelay ? tr("Code") : tr("Comments in the code");
                d.right = d.details.size() == 1 ? tr("1 line differs") : tr("%1 lines differ").arg(d.details.size());
            }
            lines.append(d);
        }
        if (serMark(a) != serMark(b)) lines.append(line(what, tr("In the list of events"), serMark(a), serMark(b)));
        if (eventMark(a) != eventMark(b)) lines.append(line(what, tr("In the event recorder"), eventMark(a), eventMark(b)));

        if (a.sheet.compare(b.sheet, Qt::CaseInsensitive) != 0) lines.append(forPeople(what, tr("Sheet"), a.sheet, b.sheet));
        if (a.position != b.position) {
            const auto at = [](const QPointF& p) { return QString("%1, %2").arg(p.x()).arg(p.y()); };
            lines.append(forPeople(what, tr("Position"), at(a.position), at(b.position)));
        }
        return lines;
    }

    // --- Modules ---

    QList<DifferenceGroup> moduleGroups()
    {
        QList<DifferenceGroup> groups;
        Lines alone;
        for (const SnapshotModule& a : m_left.modules) {
            const SnapshotModule* b = m_modules.contains(a.id) ? m_right.module(m_modules.value(a.id)) : nullptr;
            if (!b) {
                Difference d = line(tr("Module %1").arg(a.name), m_onlyLeft, {}, {});
                d.affectsRelay = a.used;
                alone.elements.append(d);
                compareCircuits(a.circuit, {}, a.id, {}); // for the variables that it uses
                continue;
            }
            const Lines lines = compareCircuits(a.circuit, b->circuit, a.id, b->id);
            QList<Difference> all;
            if (a.name != b->name) all.append(forPeople(tr("The module"), tr("Name"), a.name, b->name));
            if (a.description.trimmed() != b->description.trimmed()) all.append(forPeople(tr("The module"), tr("Description"), a.description, b->description));
            all += variableLines(a.id) + lines.settings + lines.elements + lines.wires;
            if (!a.used && !b->used) { // the compiler leaves it out
                for (Difference& d : all) d.affectsRelay = false;
            }
            groups.append({tr("Module %1").arg(a.name), all});
        }
        for (const SnapshotModule& b : m_right.modules) {
            if (!m_modules.key(b.id).isEmpty()) continue;
            Difference d = line(tr("Module %1").arg(b.name), m_onlyRight, {}, {});
            d.affectsRelay = b.used;
            alone.elements.append(d);
            compareCircuits({}, b.circuit, {}, b.id);
        }
        if (!alone.elements.isEmpty()) groups.prepend({tr("Modules"), alone.elements});
        return groups;
    }

    // --- Variables ---

    void rememberUses(const SnapshotElement* a, const SnapshotElement* b, const QString& leftModule, const QString& rightModule)
    {
        const SnapshotElement& shown = a ? *a : *b;
        Use use{shown.label(), {}, shown.sheet, a ? a->nodeId() : QString(), b ? b->nodeId() : QString(), leftModule};
        const auto remember = [&](const ProjectSnapshot& project, const SnapshotElement& element, const QString& moduleId, QHash<int, QList<Use>>& uses) {
            const QMap<QString, QString> bindings = element.propertyVariableBindings();
            for (auto it = bindings.begin(); it != bindings.end(); ++it) {
                use.setting = labelOf(element, it.key());
                const int place = placeOf(project, variableOf(element, it.key()), element.sheet, moduleId);
                if (place >= 0) uses[place].append(use);
            }
            // The code of a block names the variables it uses
            QStringList names = codeWords(element.getRawProperty("code").toString());
            names.removeDuplicates();
            for (const QString& name : names) {
                const int place = placeOf(project, name, element.sheet, moduleId);
                if (place < 0) continue;
                use.setting = tr("Code");
                uses[place].append(use);
            }
        };
        if (a) remember(m_left, *a, leftModule, m_leftUses);
        if (b) remember(m_right, *b, rightModule, m_rightUses);
    }

    /** The settings that change with a variable, also through other variables */
    QList<Difference> usesOf(const ProjectSnapshot& project, int place, const QHash<int, QList<Use>>& uses, QSet<int>& seen) const
    {
        if (seen.contains(place)) return {};
        seen.insert(place);
        QList<Difference> lines;
        for (const Use& use : uses.value(place)) {
            Difference d = line(use.what, use.setting, {}, {});
            d.sheet = use.sheet;
            d.leftId = use.leftId;
            d.rightId = use.rightId;
            d.moduleId = use.moduleId;
            lines.append(d);
        }
        const SnapshotVariable& variable = project.variables[place];
        for (int i = 0; i < project.variables.size(); ++i) {
            const SnapshotVariable& other = project.variables[i];
            if (i == place || !names(other.expression, variable.name)) continue;
            if (placeOf(project, variable.name, other.scope == "Circuit" ? other.target : QString(), other.inModule() ? other.target : QString()) != place) continue;
            for (Difference d : usesOf(project, i, uses, seen)) {
                d.setting += tr(", through %1").arg(other.name);
                lines.append(d);
            }
        }
        return lines;
    }

    static bool names(const QString& expression, const QString& variable)
    {
        return QRegularExpression("(?<![A-Za-z0-9_])" + QRegularExpression::escape(variable) + "(?![A-Za-z0-9_])", QRegularExpression::CaseInsensitiveOption).match(expression).hasMatch();
    }

    /** Of a module, or of the project and its sheets */
    QList<Difference> variableLines(const QString& leftModule) const
    {
        QList<Difference> lines;
        const auto text = [](const SnapshotVariable& v) { return v.expression == v.value || v.expression.isEmpty() ? v.value : tr("%1 = %2").arg(v.value, v.expression); };
        const auto isHere = [&](const SnapshotVariable& v, const QString& moduleId) { return moduleId.isEmpty() ? !v.inModule() : v.inModule() && v.target == moduleId; };
        const auto placed = [&](Difference d, const SnapshotVariable& v) {
            if (v.scope == "Circuit") d.sheet = v.target;
            d.moduleId = leftModule;
            return d;
        };
        for (int i = 0; i < m_left.variables.size(); ++i) {
            const SnapshotVariable& a = m_left.variables[i];
            if (!isHere(a, leftModule)) continue;
            const int j = m_variables.value(i, -1);
            QSet<int> seen;
            if (j < 0) {
                Difference d = placed(line(a.name, m_onlyLeft, text(a), {}), a);
                d.details = usesOf(m_left, i, m_leftUses, seen);
                lines.append(d);
                continue;
            }
            const SnapshotVariable& b = m_right.variables[j];
            if (a.name != b.name) lines.append(placed(forPeople(a.name, tr("Name"), a.name, b.name), a));
            if (a.description.trimmed() != b.description.trimmed()) lines.append(placed(forPeople(a.name, tr("Description"), a.description, b.description), a));
            const auto plain = [](QString expression) { return expression.remove(' '); };
            if (sameValue(a.expression, b.expression) || plain(a.expression) == plain(b.expression)) continue; // what it is worked out from has its own line
            Difference d = placed(line(a.name, a.scope == "ModuleParameter" ? tr("Default") : tr("Value"), text(a), text(b)), a);
            d.affectsRelay = a.inModule() || !sameValue(a.value, b.value); // in a module, each use has other values
            d.details = usesOf(m_left, i, m_leftUses, seen);
            if (d.details.isEmpty()) {
                seen.clear();
                d.details = usesOf(m_right, j, m_rightUses, seen);
            }
            lines.append(d);
        }
        const QString rightModule = m_modules.value(leftModule);
        const QSet<int> matched = [&] {
            const QList<int> places = m_variables.values();
            return QSet<int>(places.begin(), places.end());
        }();
        for (int j = 0; j < m_right.variables.size(); ++j) {
            const SnapshotVariable& b = m_right.variables[j];
            if (matched.contains(j) || !isHere(b, rightModule)) continue;
            QSet<int> seen;
            Difference d = placed(line(b.name, m_onlyRight, {}, text(b)), b);
            d.details = usesOf(m_right, j, m_rightUses, seen);
            lines.append(d);
        }
        return lines;
    }

    // --- The project, its board, and its recorders ---

    QList<Difference> projectLines() const
    {
        QList<Difference> lines;
        const QString what = tr("Project");
        const auto add = [&](const QString& label, const QString& a, const QString& b, bool affectsRelay) {
            if (a == b) return;
            lines.append(affectsRelay ? line(what, label, a, b) : forPeople(what, label, a, b));
        };
        const auto rate = [](const ProjectSnapshot& p) {
            const int hz = p.info["scan_rate_hz"].toInt(p.info["scanRateHz"].toInt());
            return hz > 0 ? tr("%1 Hz").arg(hz) : tr("as fast as it can");
        };
        const auto margin = [](const ProjectSnapshot& p) { return tr("%1 %").arg(p.info["safety_margin_pct"].toInt(p.info["safetyMarginPct"].toInt(150))); };
        const auto level = [](const ProjectSnapshot& p) { return QString::number(p.info["optLevel"].toInt(2)); };
        add(tr("Scan rate"), rate(m_left), rate(m_right), true);
        add(tr("Safety margin"), margin(m_left), margin(m_right), true);
        add(tr("Optimization level"), level(m_left), level(m_right), true);
        const QList<QPair<const char*, QString>> texts{{"name", tr("Name")}, {"description", tr("Description")}, {"author", tr("Author")}, {"site", tr("Site")}, {"version", tr("Version")}};
        for (const auto& [key, label] : texts) add(label, m_left.info[key].toString(), m_right.info[key].toString(), false);

        const QList<Difference> board = boardLines();
        if (!board.isEmpty() || m_left.board.name() != m_right.board.name()) {
            Difference d = line(tr("Board"), {}, m_left.board.name(), m_right.board.name());
            d.details = board;
            lines.append(d);
        }
        return lines;
    }

    QList<Difference> boardLines() const
    {
        QList<Difference> lines;
        const QJsonObject a = m_left.board.toJson(), b = m_right.board.toJson();
        for (const char* group : {"device", "limits", "features"}) {
            const QJsonObject x = a[group].toObject(), y = b[group].toObject();
            QStringList keys = x.keys() + y.keys();
            keys.removeDuplicates();
            for (const QString& key : keys) {
                if (key == "active_slot" || key == "firmware_version" || key == "name" || x[key] == y[key]) continue;
                lines.append(line(words(key), {}, valueText(nullptr, x[key].toVariant()), valueText(nullptr, y[key].toVariant())));
            }
        }
        for (const CustomNodeDefinition& node : m_left.board.customNodes()) {
            const CustomNodeDefinition* other = m_right.board.findCustomNode(node.typeId);
            if (!other) lines.append(line(tr("Element %1").arg(node.displayName), m_onlyLeft, {}, {}));
            else if (other->functionId != node.functionId) lines.append(line(tr("Element %1").arg(node.displayName), tr("Number"), QString::number(node.functionId), QString::number(other->functionId)));
        }
        for (const CustomNodeDefinition& node : m_right.board.customNodes()) {
            if (!m_left.board.hasCustomNode(node.typeId)) lines.append(line(tr("Element %1").arg(node.displayName), m_onlyRight, {}, {}));
        }
        return lines;
    }

    QList<Difference> pinLines() const
    {
        QList<Difference> lines;
        QStringList pins = m_left.pinNames.keys() + m_right.pinNames.keys() + m_left.pinDebounces.keys() + m_right.pinDebounces.keys();
        pins.removeDuplicates();
        std::sort(pins.begin(), pins.end(), [](const QString& a, const QString& b) { // %DIN2 before %DIN10
            const auto split = [](const QString& s) {
                qsizetype i = s.size();
                while (i > 0 && s[i - 1].isDigit()) --i;
                return std::make_pair(s.left(i), s.mid(i).toInt());
            };
            return split(a) < split(b);
        });
        for (const QString& pin : pins) {
            const bool both = m_left.pinDebounces.contains(pin) && m_right.pinDebounces.contains(pin); // or else the board's line says it
            const int a = m_left.pinDebounces.value(pin), b = m_right.pinDebounces.value(pin);
            if (both && a != b) lines.append(line(pin, tr("Debounce"), tr("%1 ms").arg(a), tr("%1 ms").arg(b)));
            const QString x = m_left.pinNames.value(pin), y = m_right.pinNames.value(pin);
            if (x != y) lines.append(forPeople(pin, tr("Name"), x, y));
        }
        return lines;
    }

    QList<Difference> recorderLines() const
    {
        QList<Difference> lines;
        const auto add = [&](const QString& what, const QString& setting, const QString& a, const QString& b) {
            if (a != b) lines.append(line(what, setting, a, b));
        };
        const auto state = [](const QJsonObject& recorder) { return recorder["off"].toBool() ? tr("off") : tr("on"); };
        const QString events = tr("List of events"), recorder = tr("Event recorder");
        add(events, {}, state(m_left.ser), state(m_right.ser));
        add(events, tr("Room for"), tr("%1 changes").arg(m_left.ser["capacity"].toInt(64)), tr("%1 changes").arg(m_right.ser["capacity"].toInt(64)));

        const auto recorderState = [](const QJsonObject& r) { return r["off"].toBool() ? tr("off") : r["enabled"].toBool() ? tr("on") : tr("only if an element asks for it"); };
        const auto trigger = [](const QJsonObject& r) {
            const QString signal = r["trigger"].toString().trimmed();
            return signal.isEmpty() ? tr("none") : tr("%1, %2").arg(signal, r["trigger_edge"].toString("rising"));
        };
        add(recorder, {}, recorderState(m_left.eventRecorder), recorderState(m_right.eventRecorder));
        add(recorder, tr("Trigger"), trigger(m_left.eventRecorder), trigger(m_right.eventRecorder));
        const auto level = [](const QJsonObject& r, int id) {
            for (const QJsonValue& value : r["levels"].toArray()) {
                if (value["level_id"].toInt(1) != id || !value["enabled"].toBool(true)) continue;
                return tr("%1 samples, %2 before the trigger, every %3 scans").arg(value["length"].toInt(32)).arg(value["pre_trigger"].toInt(8)).arg(value["rate_div"].toInt(1));
            }
            return tr("not set");
        };
        for (int id = 1; id <= 3; ++id) add(recorder, tr("Level %1").arg(id), level(m_left.eventRecorder, id), level(m_right.eventRecorder, id));
        return lines;
    }

    const ProjectSnapshot& m_left;
    const ProjectSnapshot& m_right;
    const MatchCorrections& m_corrections;
    const QString m_onlyLeft, m_onlyRight;
    QHash<QString, QString> m_modules;   // ids, from left to right
    QHash<int, int> m_variables;         // places in the lists, from left to right
    QHash<int, QList<Use>> m_leftUses, m_rightUses;
};

} // namespace

ProjectComparison::ProjectComparison(const ProjectSnapshot& left, const ProjectSnapshot& right, const MatchCorrections& corrections)
{
    m_leftName = left.name.isEmpty() ? tr("The open project") : left.name;
    m_rightName = right.name.isEmpty() ? right.file : right.name;
    if (m_leftName == m_rightName) { // two states of one project
        m_leftName = tr("Open project");
        m_rightName = right.file.isEmpty() ? tr("Other project") : right.file;
    }
    m_groups = Collector(left, right, corrections, m_leftName, m_rightName).collect();
}

QList<DifferenceGroup> ProjectComparison::groups(bool all) const
{
    QList<DifferenceGroup> shown;
    for (const DifferenceGroup& group : m_groups) {
        DifferenceGroup kept{group.title, {}};
        for (const Difference& d : group.items) {
            if (all || d.affectsRelay) kept.items.append(d);
        }
        if (!kept.items.isEmpty()) shown.append(kept);
    }
    return shown;
}

int ProjectComparison::count(bool all) const
{
    int count = 0;
    for (const DifferenceGroup& group : groups(all)) count += int(group.items.size());
    return count;
}
