#pragma once

#include "../boards/BoardProfile.h"
#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "SimulatedBoard.h"
#include "TestSupport.h"
#include <cmath>
#include <complex>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QSpinBox>

namespace LogicElements {

/** One element, with a register on each pin, running on the simulated board. */
class ElementBench
{
public:
    /** phasors: each complex input gets two analog inputs, for its real and imaginary part. Otherwise the imaginary part is 3. */
    ElementBench(NodeBase* node, const QStringList& wired, double fullScale = 1000.0, bool phasors = false) : m_graph("Main"), m_board(m_comms)
    {
        m_graph.addNode(node);
        int digital = 0, analog = 0;
        for (NodePin* pin : node->inputPins()) {
            const QString name = pin->name().toUpper();
            if (!wired.contains(name)) continue;
            NodeBase* source = nullptr;
            if (pin->dataType() == DataType::Boolean) {
                auto* in = new DigitalInputNode();
                in->setAddress(QString("%DIN%1").arg(digital));
                m_inputs[name] = {false, digital++};
                source = in;
            } else {
                auto* in = new AnalogInputNode();
                in->setChannel(analog);
                in->setMode("float");
                in->setRawMin(0.0);
                in->setRawMax(1000.0);
                in->setScaleMin(0.0);
                in->setScaleMax(fullScale);
                in->setClamp(false);
                m_inputs[name] = {true, analog++};
                source = in;
            }
            m_graph.addNode(source);
            NodePin* from = source->outputPins().first();
            if (pin->dataType() == DataType::Complex) {
                NodeBase* imaginary = nullptr;
                if (phasors) {
                    auto* part = new AnalogInputNode();
                    part->setChannel(analog);
                    part->setMode("float");
                    part->setRawMin(0.0);
                    part->setRawMax(1000.0);
                    part->setScaleMin(0.0);
                    part->setScaleMax(fullScale);
                    part->setClamp(false);
                    m_imaginary[name] = analog++;
                    imaginary = part;
                } else {
                    imaginary = new ConstantNode();
                    imaginary->setProperty("dataType", "Float");
                    imaginary->setProperty("value", 3.0);
                }
                NodeBase* phasor = NodeFactory::instance()->createNode("RECT2COMPLEX");
                m_graph.addNode(imaginary);
                m_graph.addNode(phasor);
                m_graph.addConnection(new NodeConnection(from, phasor->inputPins()[0]));
                m_graph.addConnection(new NodeConnection(imaginary->outputPins().first(), phasor->inputPins()[1]));
                from = phasor->outputPins().first();
            }
            if (pin->dataType() == DataType::Integer) {
                auto* whole = new IntRegisterNode();
                m_graph.addNode(whole);
                m_graph.addConnection(new NodeConnection(from, whole->inputPins().first()));
                from = whole->outputPins().first();
            }
            m_graph.addConnection(new NodeConnection(from, pin));
        }
        QList<NodePin*> outputs = node->outputPins();
        for (NodePin* pin : node->outputPins()) {
            if (pin->dataType() != DataType::Complex) continue;
            NodeBase* parts = NodeFactory::instance()->createNode("COMPLEX2RECT");
            m_graph.addNode(parts);
            m_graph.addConnection(new NodeConnection(pin, parts->inputPins().first()));
            outputs.removeOne(pin);
            for (NodePin* part : parts->outputPins()) outputs.append(part);
        }
        for (NodePin* pin : outputs) {
            NodeBase* reg = pin->dataType() == DataType::Float ? static_cast<NodeBase*>(new FloatRegisterNode()) :
                            pin->dataType() == DataType::Integer ? static_cast<NodeBase*>(new IntRegisterNode()) : new BoolRegisterNode();
            reg->setProperty("alias", QString("OUT%1").arg(m_outputs.size()));
            m_outputs << pin->name().toUpper();
            m_graph.addNode(reg);
            m_graph.addConnection(new NodeConnection(pin, reg->inputPins().first()));
        }
        CircuitCompiler compiler;
        m_program = compiler.compile(&m_graph, BoardProfile::createDefaultSimulator(), 2, 1000); // scan() takes steps of 1 ms
        ok = m_program.success && m_board.load(m_program.binaryData);
        if (!ok) logMessage("  " + m_program.errorMessage);
    }
    void set(const QString& pin, double value)
    {
        const auto input = m_inputs.value(pin);
        if (input.first) m_board.setAnalog(input.second, static_cast<float>(value));
        else m_board.setInput(input.second, value != 0.0);
    }
    /** For a bench with phasors */
    void set(const QString& pin, std::complex<double> value)
    {
        set(pin, value.real());
        m_board.setAnalog(m_imaginary.value(pin), static_cast<float>(value.imag()));
    }
    void scan() { m_board.scan(); }
    double out(const QString& pin) const
    {
        return m_board.value(m_program, QString("OUT%1").arg(m_outputs.indexOf(pin)));
    }
    /** Everything the element does with inputs that rise, fall, and oscillate. */
    QString behavior()
    {
        QString trace;
        for (int i = 0; i < 2400; ++i) {
            if (m_inputs.isEmpty()) { // the element is an input itself
                m_board.setInput(0, (i / 37) % 2);
                m_board.setAnalog(0, i % 1000);
            }
            for (const QString& pin : m_inputs.keys()) {
                const auto input = m_inputs.value(pin);
                const double level = std::pow(1.6, (i / 150) - 2) * (1.0 + 0.3 * input.second);
                set(pin, input.first ? level * (0.5 * ((i / 400) % 2) + std::sin(0.37699 * i + input.second)) : (i / (37 + 60 * input.second)) % 2);
            }
            scan();
            if (i % 7) continue;
            for (int o = 0; o < m_outputs.size(); ++o) trace += QString::number(m_board.value(m_program, QString("OUT%1").arg(o)), 'g', 5) + ' ';
        }
        return trace;
    }
    const CompileResult& program() const { return m_program; }

    bool ok = false;

private:
    NodeGraph m_graph;
    BoardComms m_comms;
    SimulatedBoard m_board;
    CompileResult m_program;
    QMap<QString, QPair<bool, int>> m_inputs;
    QMap<QString, int> m_imaginary; // analog input of the imaginary part
    QStringList m_outputs;
};

/** Editors of a row in the inspector, without the parts of a spin box or a list. */
inline QList<QWidget*> rowEditors(QWidget* cell)
{
    QList<QWidget*> editors;
    if (!cell) return editors;
    QList<QWidget*> all = cell->findChildren<QWidget*>();
    all.prepend(cell);
    for (QWidget* w : all) {
        if (!w->isEnabled() || qobject_cast<QAbstractSpinBox*>(w->parentWidget()) || qobject_cast<QComboBox*>(w->parentWidget())) continue;
        if (qobject_cast<QSpinBox*>(w) || qobject_cast<QDoubleSpinBox*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QCheckBox*>(w)) editors << w;
    }
    return editors;
}

} // namespace LogicElements
