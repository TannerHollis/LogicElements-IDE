#pragma once

#include "DataType.h"
#include "ElementData.h"
#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <memory>

struct CustomNodeDefinition;

struct CircuitPin
{
    QString name;
    DataType type = DataType::Boolean;
};

/** An element of a circuit: what it is, its pins, and where it came from */
struct CircuitElement : ElementData
{
    explicit CircuitElement(const ElementData& data);

    const VariableManager* variables() const override;

    /** Its name for the compiler, and the name that lists show */
    void setNames(const QString& id, const QString& title) { m_nodeId = id; m_title = title; }
    void setProperty(const QString& name, const QVariant& value) { storeProperty(name, value); }
    void clearPropertyVariable(const QString& name) { releaseProperty(name); }

    bool isModule() const { return m_nodeType.compare(QLatin1String("Module"), Qt::CaseInsensitive) == 0; }
    bool isPortInput() const { return m_nodeType.compare(QLatin1String("PortInput"), Qt::CaseInsensitive) == 0; }
    bool isPortOutput() const { return m_nodeType.compare(QLatin1String("PortOutput"), Qt::CaseInsensitive) == 0; }
    bool isRegister() const;
    /** The name that other elements can use for it: its alias, or for a register without one its title or id. Can be empty */
    QString nameForOthers() const;

    QList<CircuitPin> inputs, outputs;
    std::shared_ptr<const CustomNodeDefinition> custom; ///< Of a custom element that carries its own, or empty
    QString sheet, module;                              ///< Where it is, which says what variables it sees
    QString instanceOf;                                 ///< Of a module on a sheet: which one, by its id in ModuleCircuits
    QVariantMap parameters;                             ///< Of a module on a sheet: the values it gives its parameters
    QStringList path;                                   ///< The ids of the modules it is in, from outside to inside, and its own

private:
    QPointer<const VariableManager> m_variables; ///< Of the project it came from, which can be closed before the circuit goes
};

/** A wire, from an output to an input. The elements are places in Circuit::elements */
struct CircuitWire
{
    struct End
    {
        int element = -1;
        QString pin;
    };
    End from, to;
};

/**
 * A circuit as plain data: elements and wires, without a canvas, a scene or a window.
 *
 * It is a copy. What changes on the canvas later doesn't change it, and it outlives the nodes it came from.
 * circuitOf() in CanvasCircuit.h makes one.
 */
struct Circuit
{
    QList<CircuitElement> elements;
    QList<CircuitWire> wires;
    QPointer<const VariableManager> variables; ///< Those of its project. Empty if it has none
    QMap<QString, QString> moreNames;          ///< For the names in the program, besides the aliases: the register that each stands for

    const CircuitElement& elementAt(const CircuitWire::End& end) const { return elements.at(end.element); }
};

/** The circuit inside a module, which takes the place of each of its instances */
struct ModuleCircuit
{
    QString name;
    QVariantMap parameters; ///< With the values for an instance that gives none
    Circuit circuit;
};
using ModuleCircuits = QHash<QString, ModuleCircuit>; ///< By the id of the module
