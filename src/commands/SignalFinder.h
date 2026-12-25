#pragma once

#include "../circuit/DataType.h"
#include "../compiler/CircuitProbes.h"
#include "EditedProject.h"
#include <QtCore/QList>
#include <QtCore/QString>

class ModuleNode;

/** What a simulation can read or set: a pin of the board, or an output of an element */
struct Signal
{
    QString name;          ///< As it was asked for
    DataType type = DataType::Boolean;
    QString address;       ///< Of a pin of the board. Otherwise empty, and there is a probe
    CircuitProbe probe;
    bool canBeSet = false; ///< An input of the board, or a register that nothing is wired to
};

/** Finds signals by the names that people and agents give them. What isn't there throws a CommandError */
class SignalFinder
{
public:
    explicit SignalFinder(EditedProject& project) : m_project(project) {}

    /** "%DIN0" or the name of a pin, "Element.Q", or "Instance/Element.Q" for one inside a module */
    Signal find(const QString& name) const;

    static const QString Help; ///< What find() takes, as a sentence

private:
    using Instances = QList<ModuleNode*>; ///< The modules around an element, from outside to inside
    struct Output
    {
        Instances instances;
        NodePin* pin = nullptr;
    };

    QString pinNamed(const QString& name) const;
    EditPlace insideOf(const Instances& instances) const;
    Output output(const QString& name, const Instances& instances) const;
    NodePin* outputHere(const QString& name, const EditPlace& place) const;
    Output source(const Output& output, int depth = 0) const;

    EditedProject& m_project;
};
