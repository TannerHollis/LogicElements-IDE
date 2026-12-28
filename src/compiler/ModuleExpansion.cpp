#include "stdafx.h"
#include "ModuleExpansion.h"
#include "CircuitCompiler.h"
#include "../elements/ElementSpec.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QSet>
#include <functional>

namespace {

constexpr int SHORT_ALIAS = 7; // The board keeps names up to this long, so a short one stays short

/** Changes the pins of an element into those that its settings ask for */
void matchPins(CircuitElement& element)
{
    const auto described = [](const QList<CircuitPin>& pins) {
        QVector<PinSpec> list;
        for (const CircuitPin& pin : pins) list.append({pin.name, pin.type});
        return list;
    };
    const auto plain = [](const QVector<PinSpec>& pins) {
        QList<CircuitPin> list;
        for (const PinSpec& pin : pins) list.append({pin.name, pin.type});
        return list;
    };
    QVector<PinSpec> inputs = described(element.inputs), outputs = described(element.outputs);
    ElementSpecs::matchPins(element, inputs, outputs);
    element.inputs = plain(inputs);
    element.outputs = plain(outputs);
}

bool hasPin(const QList<CircuitPin>& pins, const QString& name)
{
    return std::any_of(pins.begin(), pins.end(), [&name](const CircuitPin& pin) { return pin.name == name; });
}

/** The pin of an instance that belongs to a port inside the module. Empty: it has none */
QString pinOfPort(const QList<CircuitPin>& pins, const CircuitElement& port)
{
    QString name = port.getProperty("port_name").toString().trimmed();
    if (name.isEmpty()) name = port.title().trimmed();
    if (hasPin(pins, name)) return name;
    for (const CircuitPin& pin : pins) {
        if (pin.name.compare(name, Qt::CaseInsensitive) == 0) return pin.name;
    }
    return {};
}

/** The value a variable of the sheet gives to a parameter */
QVariant valueForParameter(const QString& variable, const VariableManager* variables)
{
    if (!variables) return {};
    const VariableDefinition* definition = variables->getVariableByName(variable);
    if (!definition) return variables->resolveVariableValue(variable);
    return definition->currentValue().isValid() ? definition->currentValue() : definition->defaultValue();
}

/** The parameters and variables of a module, with the values that they have in this instance */
QVariantMap valuesOf(const CircuitElement& instance, const ModuleCircuit& module)
{
    QVariantMap parameters = module.parameters;
    parameters.insert(instance.parameters);
    const QMap<QString, QString> variables = instance.propertyVariableBindings();
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        const QVariant value = valueForParameter(it.value(), instance.variables());
        if (value.isValid()) parameters[it.key()] = value;
    }

    QVariantMap values = parameters;
    if (const VariableManager* manager = module.circuit.variables) {
        const auto results = manager->evaluateModuleInstanceVariables(instance.instanceOf, parameters);
        for (auto it = results.begin(); it != results.end(); ++it) {
            if (it->isValid) values[it.key()] = it->numericValue;
        }
    }
    return values;
}

/** Gives the settings of a copied element the values that the instance has for them */
void applyValues(CircuitElement& element, const QVariantMap& values)
{
    if (values.isEmpty()) return;
    QStringList changed;
    const auto set = [&](const QString& setting, const QVariant& value) {
        element.setProperty(setting, value);
        changed << setting;
    };
    const QMap<QString, QString> variables = element.propertyVariableBindings();
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        if (!values.contains(it.value())) continue;
        set(it.key(), values.value(it.value()));
        if (element.isModule()) element.parameters[it.key()] = values.value(it.value()); // handed on to a module inside
    }
    // A parameter with the name of a setting gives its value too
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (element.properties().contains(it.key())) set(it.key(), it.value());
    }

    if (!changed.isEmpty()) {
        matchPins(element);
        const ElementSpec* spec = ElementSpecs::find(element.nodeType());
        const auto inTitle = [spec](const QString& setting) { return spec->titleFrom.contains(setting); };
        if (spec && spec->titleOf && std::any_of(changed.begin(), changed.end(), inTitle)) element.setNames(element.nodeId(), spec->titleOf(element));
    }

    if (element.nodeType() == "CODE_BLOCK" || element.nodeType() == "HDL_BLOCK") {
        QVariantMap seen; // The code can use the variables of the project, and those of the instance before them
        if (const VariableManager* manager = element.variables()) {
            for (const VariableDefinition* variable : manager->getVariablesForScope(VariableScope::Project)) {
                if (variable && !variable->name().isEmpty()) seen[variable->name()] = manager->resolveVariableValue(variable->name());
            }
        }
        seen.insert(values);
        element.setProperty("_scoped_variables", seen);
    }
}

/** The names that a circuit has already. Case doesn't matter in them */
class Names
{
public:
    bool contains(const QString& name) const { return m_names.contains(name.toUpper()); }
    void add(const QString& name) { if (!name.isEmpty()) m_names.insert(name.toUpper()); }

private:
    QSet<QString> m_names;
};

class Expansion
{
public:
    Expansion(Circuit& circuit, const ModuleCircuits& modules, const QMap<QString, QString>& pinAliases) : m_circuit(circuit), m_modules(modules)
    {
        for (const QString& alias : pinAliases) m_aliases.add(alias.trimmed());
        for (const CircuitElement& element : circuit.elements) {
            m_insideOf.append(QStringList());
            if (element.isModule()) continue;
            m_ids.add(element.compilerName());
            m_aliases.add(element.nameForOthers());
        }
    }

    bool run(QString& error)
    {
        // A copy goes to the end of the list, so this also reaches the modules inside it
        for (int place = 0; place < m_circuit.elements.size(); ++place) {
            if (m_circuit.elements.at(place).isModule() && !expand(place, error)) return false;
        }
        removeInstances();
        return true;
    }

private:
    bool expand(int place, QString& error)
    {
        const CircuitElement instance = m_circuit.elements.at(place); // the list grows below
        const auto found = m_modules.constFind(instance.instanceOf);
        if (found == m_modules.constEnd()) {
            error = QString("Module instance '%1' is missing its module definition.").arg(instance.title());
            return false;
        }
        const ModuleCircuit& module = *found;
        QStringList around = m_insideOf.at(place);
        if (around.contains(instance.instanceOf)) {
            error = QString("Circular module dependency detected involving module '%1'.").arg(module.name);
            return false;
        }
        around << instance.instanceOf;
        if (!CircuitCompiler::validateScopeAliases(module.circuit, QString("Module '%1'").arg(module.name), {}, error)) return false;

        const QString alias = instance.getProperty("alias").toString().trimmed();
        const QString prefix = prefixOf(instance, alias);
        const QVariantMap values = valuesOf(instance, module);
        QHash<int, int> copies; // the place of each copy, by the place in the module
        for (int inside = 0; inside < module.circuit.elements.size(); ++inside) {
            const CircuitElement& original = module.circuit.elements.at(inside);
            if (original.isPortInput() || original.isPortOutput()) continue;
            CircuitElement copy = original;
            copy.sheet.clear(); // its values are the ones of the instance, not of a sheet
            copy.module.clear();
            copy.path = instance.path + original.path;
            nameCopy(copy, prefix, alias);
            applyValues(copy, values);
            copies.insert(inside, static_cast<int>(m_circuit.elements.size()));
            m_circuit.elements.append(copy);
            m_insideOf.append(around);
        }
        wireCopy(place, module.circuit, copies);
        return true;
    }

    /** What the names of the elements of a copy start with */
    QString prefixOf(const CircuitElement& instance, const QString& alias)
    {
        QString base = !alias.isEmpty() ? alias : !instance.nodeId().isEmpty() ? instance.nodeId() : instance.title().trimmed().replace(' ', '_');
        if (base.isEmpty()) base = "M";
        QString prefix = base;
        for (int number = 2; m_prefixes.contains(prefix); ++number) prefix = QString("%1_%2").arg(base).arg(number);
        m_prefixes.add(prefix);
        return prefix;
    }

    void nameCopy(CircuitElement& copy, const QString& prefix, const QString& instanceAlias)
    {
        const QString own = copy.compilerName();
        QString id = prefix + "__" + own;
        for (int number = 2; m_ids.contains(id); ++number) id = QString("%1__%2_%3").arg(prefix, own).arg(number);
        m_ids.add(id);

        const QString alias = copy.nameForOthers();
        copy.setNames(id, id);
        if (copy.isModule()) {
            if (!instanceAlias.isEmpty()) copy.setProperty("alias", alias.isEmpty() ? instanceAlias : instanceAlias + "_" + alias);
        } else if (!alias.isEmpty()) {
            const QString unique = aliasOfCopy(alias, instanceAlias);
            m_aliases.add(unique);
            copy.setProperty("alias", unique);
            copy.setNames(id, unique);
        }
    }

    bool isFree(const QString& alias) const { return !m_aliases.contains(alias) && !m_ids.contains(alias); }

    /** An alias for a copy that nothing else has: <instance>_<alias>, and short if the alias is */
    QString aliasOfCopy(const QString& alias, const QString& instanceAlias) const
    {
        bool isShort = alias.length() <= SHORT_ALIAS;
        QString candidate = alias;
        if (instanceAlias.isEmpty()) {
            if (!m_aliases.contains(alias)) return alias;
        } else {
            candidate = instanceAlias + "_" + alias;
            if (isShort && candidate.length() > SHORT_ALIAS) {
                // Shorten the name of the instance rather than the alias, if there is room for some of it
                const int room = SHORT_ALIAS - 1 - static_cast<int>(alias.length());
                const QString shorter = instanceAlias.left(room) + "_" + alias;
                candidate = room > 0 && isFree(shorter) ? shorter : candidate.left(SHORT_ALIAS);
            }
            if (isFree(candidate)) return candidate;
            isShort = isShort || candidate.length() <= SHORT_ALIAS;
        }
        for (int number = 1;; ++number) {
            const QString suffix = QString("_%1").arg(number);
            const QString numbered = (isShort ? candidate.left(qMax(1, SHORT_ALIAS - static_cast<int>(suffix.length()))) : candidate) + suffix;
            if (isFree(numbered)) return numbered;
        }
    }

    /** Wires a copy: its elements among each other, and through the ports with what the instance is wired to */
    void wireCopy(int place, const Circuit& module, const QHash<int, int>& copies)
    {
        const CircuitElement instance = m_circuit.elements.at(place);
        const QList<CircuitWire> outside = m_circuit.wires;
        // An end inside the module, at its copy. Without an element if it has none, such as a pin its settings took away
        const auto copyOf = [&](const CircuitWire::End& end, QList<CircuitPin> CircuitElement::*pins) {
            const int copy = copies.value(end.element, -1);
            return copy >= 0 && hasPin(m_circuit.elements.at(copy).*pins, end.pin) ? CircuitWire::End{copy, end.pin} : CircuitWire::End{};
        };
        const auto connect = [this](const CircuitWire::End& from, const CircuitWire::End& to) {
            if (from.element >= 0 && to.element >= 0) m_circuit.wires.append(CircuitWire{from, to});
        };

        // What drives an end inside the module: a copy, or through a port, what the instance is wired to. That can be
        // the instance itself, so it goes back inside then. A port met twice is a circle that nothing drives.
        std::function<QList<CircuitWire::End>(const CircuitWire::End&, QStringList)> sourcesOf;
        sourcesOf = [&](const CircuitWire::End& from, QStringList met) -> QList<CircuitWire::End> {
            if (!module.elementAt(from).isPortInput()) return {copyOf(from, &CircuitElement::outputs)};
            const QString pin = pinOfPort(instance.inputs, module.elementAt(from));
            if (met.contains(pin)) return {};
            met << pin;
            QList<CircuitWire::End> sources;
            for (const CircuitWire& outer : outside) {
                if (outer.to.element != place || outer.to.pin != pin) continue;
                if (outer.from.element != place) {
                    sources << outer.from;
                    continue;
                }
                for (const CircuitWire& wire : module.wires) {
                    const CircuitElement& end = module.elementAt(wire.to);
                    if (end.isPortOutput() && pinOfPort(instance.outputs, end) == outer.from.pin) sources << sourcesOf(wire.from, met);
                }
            }
            return sources;
        };

        for (const CircuitWire& wire : module.wires) connect(copyOf(wire.from, &CircuitElement::outputs), copyOf(wire.to, &CircuitElement::inputs));
        for (const CircuitWire& wire : module.wires) {
            if (!module.elementAt(wire.from).isPortInput()) continue;
            for (const CircuitWire::End& source : sourcesOf(wire.from, {})) connect(source, copyOf(wire.to, &CircuitElement::inputs));
        }
        for (const CircuitWire& wire : module.wires) {
            if (!module.elementAt(wire.to).isPortOutput()) continue;
            const QString pin = pinOfPort(instance.outputs, module.elementAt(wire.to));
            const QList<CircuitWire::End> sources = sourcesOf(wire.from, {});
            for (const CircuitWire& outer : outside) {
                if (outer.from.element != place || outer.from.pin != pin || outer.to.element == place) continue;
                for (const CircuitWire::End& source : sources) connect(source, outer.to);
            }
        }
        m_circuit.wires.removeIf([place](const CircuitWire& wire) { return wire.from.element == place || wire.to.element == place; });
    }

    void removeInstances()
    {
        QList<CircuitElement> kept;
        QList<int> places; // the new place of each element
        for (const CircuitElement& element : std::as_const(m_circuit.elements)) {
            places.append(element.isModule() ? -1 : static_cast<int>(kept.size()));
            if (!element.isModule()) kept.append(element);
        }
        for (CircuitWire& wire : m_circuit.wires) {
            wire.from.element = places.at(wire.from.element);
            wire.to.element = places.at(wire.to.element);
        }
        m_circuit.elements = kept;
    }

    Circuit& m_circuit;
    const ModuleCircuits& m_modules;
    QList<QStringList> m_insideOf; ///< For each element: the modules that it is in, from outside to inside
    Names m_ids, m_aliases, m_prefixes;
};

} // namespace

bool expandModules(Circuit& circuit, const ModuleCircuits& modules, const QMap<QString, QString>& pinAliases, QString& error)
{
    return Expansion(circuit, modules, pinAliases).run(error);
}
