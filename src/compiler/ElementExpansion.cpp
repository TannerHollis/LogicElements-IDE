#include "stdafx.h"
#include "ElementExpansion.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "le_loader.h"
#include <QtCore/QJsonObject>
#include <QtCore/QMap>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QStringList>

namespace {

QString number(double value)
{
    QString text = QString::number(value, 'g', 9);
    if (!text.contains('.') && !text.contains('e')) text += ".0";
    return value < 0.0 ? "(" + text + ")" : text;
}

/** An HDL block that takes the place of an element. Pins that aren't wired are replaced by a value. */
class Block
{
public:
    Block(const QJsonObject& element, const QSet<QString>& wired) : m_element(element), m_wired(wired) {}

    /** Name of an input in the code, or the value that stands for it. */
    QString input(const QString& port, const char* type, const QString& unwired)
    {
        if (!m_wired.contains(port)) return unwired;
        m_inputs.append(QJsonObject{{"name", port}, {"type", type}});
        return port;
    }
    void output(const char* port, const char* type) { m_outputs.append(QJsonObject{{"name", port}, {"type", type}}); }

    QJsonObject finish(const QString& code) const
    {
        QJsonObject block{{"name", m_element["name"]}, {"type", "HDL_BLOCK"}, {"code", code}, {"inputs", m_inputs}, {"outputs", m_outputs}};
        if (m_element.contains("alias")) block["alias"] = m_element["alias"];
        return block;
    }

private:
    QJsonObject m_element;
    QSet<QString> m_wired;
    QJsonArray m_inputs, m_outputs;
};

QJsonObject scale(const QJsonObject& el, const QSet<QString>& wired)
{
    Block block(el, wired);
    const QString x = block.input("in", "float", "0.0");
    const QString inMin = block.input("inmin", "float", number(el["in_min"].toDouble(0.0)));
    const QString inMax = block.input("inmax", "float", number(el["in_max"].toDouble(100.0)));
    const QString outMin = block.input("outmin", "float", number(el["out_min"].toDouble(0.0)));
    const QString outMax = block.input("outmax", "float", number(el["out_max"].toDouble(1000.0)));
    block.output("out", "float");

    // The same rules as for a scaled analog input: an empty range gives the lower end
    QString code = QString("float span = %1 - %2;\n"
                           "float empty = abs(span) <= 0.000000001 ? 1.0 : 0.0;\n"
                           "float safe = empty > 0.5 ? 1.0 : span;\n"
                           "float result = empty > 0.5 ? %3 : %3 + (%4 - %2) / safe * (%5 - %3);\n")
                       .arg(inMax, inMin, outMin, x, outMax);
    code += el["clamp"].toBool(true) ? QString("out = max(min(%1, %2), min(max(%1, %2), result));\n").arg(outMin, outMax)
                                     : QString("out = result;\n");
    return block.finish(code);
}

QJsonObject firFilter(const QJsonObject& el, const QSet<QString>& wired)
{
    QList<double> weights;
    static const QRegularExpression separators("[,;\\s]+");
    for (const QString& part : el["coefficients"].toString().split(separators, Qt::SkipEmptyParts)) {
        bool ok = false;
        const double value = part.toDouble(&ok);
        if (ok) weights.append(value);
    }
    if (weights.isEmpty()) { // a moving average, as the inspector draws it
        const int taps = qBound(2, el["taps"].toInt(16), 128);
        weights.fill(1.0 / taps, taps);
    }

    Block block(el, wired);
    const QString x = block.input("in", "float", "0.0");
    block.output("out", "float");
    QString declarations, shifts;
    QStringList sums{QString("float s0 = %1 * %2;\n").arg(number(weights[0]), x)};
    for (int i = 1; i < weights.size(); ++i) {
        declarations += QString("reg float z%1 = 0.0;\n").arg(i);
        sums += QString("float s%1 = s%2 + %3 * z%1;\n").arg(i).arg(i - 1).arg(number(weights[i]));
        shifts += QString("z%1 = %2;\n").arg(i).arg(i == 1 ? x : QString("z%1").arg(i - 1));
    }
    return block.finish(declarations + sums.join(QString()) + QString("out = s%1;\n").arg(weights.size() - 1) + shifts);
}

/** A comparison that changes back only when the values are further apart than the hysteresis. */
QJsonObject comparator(const QJsonObject& el, const QSet<QString>& wired)
{
    const QString type = el["type"].toString(), h = number(el["hysteresis"].toDouble());
    Block block(el, wired);
    const QString a = block.input("a", "float", "0.0"), b = block.input("b", "float", "0.0");
    block.output("out", "bool");
    const bool equality = type == "CMP_EQ" || type == "CMP_NE";
    const QString sign = type == "CMP_GT" ? ">" : type == "CMP_GE" ? ">=" : type == "CMP_LT" ? "<" : "<=";
    const QString first = equality ? QString("%1 == %2").arg(a, b) : QString("%1 %2 %3").arg(a, sign, b);
    const QString then = equality ? QString("abs(%1 - %2) <= %3").arg(a, b, h)
                                  : QString("%1 %2 %3 %4 %5").arg(a, sign, b, sign.startsWith('>') ? "-" : "+", h);
    return block.finish(QString("reg bool was = false;\n"
                                "bool now = was ? (%1) : (%2);\n"
                                "out = %3now;\n"
                                "was = now;\n").arg(then, first, type == "CMP_NE" ? "!" : ""));
}

/** Counters follow the rules of the built-in ones: every pin acts when it switches on. */
QJsonObject counter(const QJsonObject& el, const QSet<QString>& wired)
{
    const QString type = el["type"].toString();
    Block block(el, wired);
    const QString pv = block.input("pv", "int", QString("(%1)").arg(el["preset"].toInt()));
    QString code = "reg int count = 0;\n", memory;
    auto edge = [&](const QString& port) {
        const QString pin = block.input(port, "bool", "false");
        if (pin == "false") return pin;
        code += QString("reg bool %1_was = false;\n").arg(port);
        memory += QString("%1_was = %1;\n").arg(port);
        return QString("(%1 && !%1_was)").arg(port);
    };

    if (type == "CTD") {
        const QString down = edge("cd"), load = edge("load");
        code += QString("reg bool started = false;\n"
                        "int before = started ? count : %1;\n"
                        "int counted = (%2 && before > 0) ? before - 1 : before;\n"
                        "cv = %3 ? %1 : counted;\n"
                        "q = cv <= 0;\n").arg(pv, down, load);
        memory += "started = true;\n";
        block.output("q", "bool");
    } else {
        const bool both = type == "CTUD";
        const QString up = edge("cu"), down = both ? edge("cd") : "false", load = both ? edge("load") : "false", reset = edge("reset");
        code += QString("int raised = %1 ? count + 1 : count;\n"
                        "int lowered = (%2 && raised > 0) ? raised - 1 : raised;\n"
                        "int loaded = %3 ? %4 : lowered;\n"
                        "int cleared = %5 ? 0 : loaded;\n"
                        "cv = cleared > %4 ? %4 : cleared;\n"
                        "%6 = cv >= %4;\n").arg(up, down, load, pv, reset, both ? "qu" : "q");
        block.output(both ? "qu" : "q", "bool");
        if (both) {
            code += "qd = cv <= 0;\n";
            block.output("qd", "bool");
        }
    }
    block.output("cv", "int");
    return block.finish(code + memory + "count = cv;\n");
}

} // namespace

void expandElements(QJsonArray& elements, QJsonArray& nets)
{
    QMap<QString, QSet<QString>> wiredPorts;
    for (const auto& net : std::as_const(nets)) {
        for (const auto& input : net.toObject()["inputs"].toArray()) {
            wiredPorts[input.toObject()["name"].toString()].insert(input.toObject()["port"].toString());
        }
    }

    auto addConstant = [&](const QString& element, const QString& port, double value) {
        const QString constant = element + "_" + port;
        elements.append(QJsonObject{{"name", constant}, {"type", "CONSTANT"}, {"dataType", "Float"}, {"value", value}});
        nets.append(QJsonObject{{"output", QJsonObject{{"name", constant}, {"port", "out"}}},
                                {"inputs", QJsonArray{QJsonObject{{"name", element}, {"port", port}}}}});
    };

    const qsizetype count = elements.size();
    for (qsizetype i = 0; i < count; ++i) {
        QJsonObject el = elements[i].toObject();
        const QString type = el["type"].toString(), name = el["name"].toString();
        const QSet<QString> wired = wiredPorts.value(name);

        if (type == "SCALE") {
            el = scale(el, wired);
        } else if (type == "FIR_FILTER") {
            el = firFilter(el, wired);
        } else if (((type == "CTU" || type == "CTD" || type == "CTUD") && wired.contains("pv")) ||
                   (type == "CTUD" && (wired.contains("reset") || wired.contains("load")))) {
            el = counter(el, wired);
        } else if (type == "CLAMP") {
            for (const char* port : {"min", "max"}) {
                const double limit = el.take(port).toDouble();
                if (wired.contains(port)) continue;
                addConstant(name, port, limit);
            }
        } else if ((type == "LPF" || type == "DERIVATIVE") && !wired.contains("alpha")) {
            // Without a wire, the compiler passes 0 here, which wins over the property and stops the filter
            addConstant(name, "alpha", el["alpha"].toDouble());
        } else if (type.startsWith("CMP_") && el.contains("hysteresis")) {
            el = comparator(el, wired);
        } else if (el.take("invert_out").toBool()) {
            const QString inverter = name + "_inverted";
            for (qsizetype n = 0; n < nets.size(); ++n) {
                QJsonObject net = nets[n].toObject(), output = net["output"].toObject();
                if (output["name"].toString() != name) continue;
                output["name"] = inverter;
                net["output"] = output;
                nets[n] = net;
            }
            QJsonObject gate{{"name", inverter}, {"type", "NOT"}};
            if (el.contains("alias")) gate["alias"] = el.take("alias");
            elements.append(gate);
            nets.append(QJsonObject{{"output", QJsonObject{{"name", name}, {"port", "out"}}},
                                    {"inputs", QJsonArray{QJsonObject{{"name", inverter}, {"port", "in"}}}}});
        } else {
            continue;
        }
        elements[i] = el;
    }
}

bool hasSafeOutputs(const QByteArray& program)
{
    le_chunked_view_t view;
    return le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(program.constData()), static_cast<size_t>(program.size()), &view) == LE_OK &&
           view.safe_len > 0;
}

QString unsupportedElements(const QList<NodeBase*>& nodes, const QList<NodeConnection*>& connections)
{
    QStringList problems;
    for (const NodeBase* node : nodes) {
        const QString type = node ? node->nodeType().toUpper() : QString();
        if (type == "I2C" || type == "SPI") {
            problems << QString("'%1': %2 blocks can't exchange data with a device yet. Remove the block, or use a custom node.").arg(node->title(), type);
        }
    }
    for (const NodeConnection* connection : connections) {
        if (!connection || !connection->startPin() || !connection->endPin()) continue;
        for (const NodePin* pin : {connection->startPin(), connection->endPin()}) {
            const auto* node = dynamic_cast<const NodeBase*>(pin->parentItem());
            if (node && pin->pinType() == PinType::Output && node->nodeType().compare("EVENT_REC_TRIG", Qt::CaseInsensitive) == 0) {
                problems << QString("'%1': the ACTIVE pin doesn't work yet. Remove its wire.").arg(node->title());
            }
        }
    }
    problems.removeDuplicates();
    return problems.join("\n");
}
