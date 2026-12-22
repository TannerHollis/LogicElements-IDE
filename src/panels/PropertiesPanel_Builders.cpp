#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "PropertiesPanel.h"
#include "BoundPropertyEditor.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/CustomNode.h"
#include "../elements/PortNodes.h"
#include "../variables/VariableNode.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTableWidget>

// ============================================================================
// Property Builder Dispatch Registration & Generic Inspect Generators
// ============================================================================

void PropertiesPanel::initializePropertyBuilders()
{
    m_typeBuilders.clear();
    m_predicateBuilders.clear();

    auto reg = [this](const QString& type, std::function<void(NodeBase*)> fn) {
        m_typeBuilders.insert(type, fn);
    };

    // Tag
    reg("TAG", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("TAG_IN", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("TAG_OUT", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("BoolTag", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("IntTag", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("FloatTag", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });
    reg("ComplexTag", [this](NodeBase* n) { if (auto* t = qobject_cast<TagNode*>(n)) populateTagProperties(t); });

    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<TagNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateTagProperties(qobject_cast<TagNode*>(n)); }
    });

    // Registers
    reg("BOOL_REG", [this](NodeBase* n) { if (auto* r = qobject_cast<BoolRegisterNode*>(n)) populateBoolRegisterProperties(r); });
    reg("INT_REG", [this](NodeBase* n) { if (auto* r = qobject_cast<IntRegisterNode*>(n)) populateIntRegisterProperties(r); });
    reg("FLOAT_REG", [this](NodeBase* n) { if (auto* r = qobject_cast<FloatRegisterNode*>(n)) populateFloatRegisterProperties(r); });
    reg("COMPLEX_REG", [this](NodeBase* n) { if (auto* r = qobject_cast<ComplexRegisterNode*>(n)) populateComplexRegisterProperties(r); });

    // Constant
    reg("Constant", [this](NodeBase* n) { if (auto* c = qobject_cast<ConstantNode*>(n)) populateConstantProperties(c); });
    reg("CONST", [this](NodeBase* n) { if (auto* c = qobject_cast<ConstantNode*>(n)) populateConstantProperties(c); });
    reg("CONSTANT", [this](NodeBase* n) { if (auto* c = qobject_cast<ConstantNode*>(n)) populateConstantProperties(c); });

    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<ConstantNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateConstantProperties(qobject_cast<ConstantNode*>(n)); }
    });

    // Timers
    for (const QString& t : {"TON", "TOF", "TP"}) {
        reg(t, [this](NodeBase* n) { populateTimerProperties(n); });
    }

    // Counters
    for (const QString& t : {"CTU", "CTD", "CTUD"}) {
        reg(t, [this](NodeBase* n) { populateCounterProperties(n); });
    }

    // Scale / Clamp
    reg("SCALE", [this](NodeBase* n) { populateScaleProperties(n); });
    reg("CLAMP", [this](NodeBase* n) { populateClampProperties(n); });

    // Comparators
    for (const QString& t : {"CMP", "COMPARE", "EQ", "NE", "LT", "LE", "GT", "GE"}) {
        reg(t, [this](NodeBase* n) { populateComparatorProperties(n); });
    }

    // Arithmetic
    for (const QString& t : {"ADD", "SUBTRACT", "SUB", "MULTIPLY", "MUL", "DIVIDE", "DIV", "MIN", "MAX"}) {
        reg(t, [this](NodeBase* n) { populateArithmeticProperties(n); });
    }

    // Logic Gates
    for (const QString& t : {"AND", "OR", "XOR", "NAND", "NOR", "NOT"}) {
        reg(t, [this](NodeBase* n) { populateLogicGateProperties(n); });
    }

    // Latch / Triggers
    for (const QString& t : {"RTRIG", "FTRIG", "LATCH", "EVENT_REC_TRIG"}) {
        reg(t, [this](NodeBase* n) { populateLatchTriggerProperties(n); });
    }

    // Control & Protection
    reg("PID", [this](NodeBase* n) { populatePidProperties(n); });
    reg("OVERCURRENT", [this](NodeBase* n) { populateOvercurrentProperties(n); });
    reg("OC_51", [this](NodeBase* n) { populateOvercurrentProperties(n); });
    reg("DIFF_87", [this](NodeBase* n) { populateDiff87Properties(n); });
    reg("DIST_21", [this](NodeBase* n) { populateDist21Properties(n); });
    // The elements with a description: their rows, then what can't be described, such as a plot
    static const QMap<QString, void (PropertiesPanel::*)(NodeBase*)> extras{{"DISTANCE_21", &PropertiesPanel::addDistancePlot}};
    for (const ElementSpec& spec : ElementSpecs::all()) {
        const auto extra = extras.value(spec.type);
        reg(spec.type, [this, &spec, extra](NodeBase* n) {
            populateSpecProperties(n, spec);
            if (extra && n) (this->*extra)(n);
        });
    }
    reg("FREQ_EST", [this](NodeBase* n) { populateFreqEstProperties(n); });
    reg("PHASOR_1P", [this](NodeBase* n) { populatePhasorProperties(n); });
    reg("PHASOR_3P", [this](NodeBase* n) { populatePhasorProperties(n); });
    reg("SYM_COMP", [this](NodeBase* n) { populatePhasorProperties(n); });
    reg("PHASE_COMP", [this](NodeBase* n) { populatePhaseCompProperties(n); });

    // Comm
    reg("I2C_MASTER", [this](NodeBase* n) { populateI2CProperties(n); });
    reg("I2C", [this](NodeBase* n) { populateI2CProperties(n); });
    reg("SPI_MASTER", [this](NodeBase* n) { populateSpiProperties(n); });
    reg("SPI", [this](NodeBase* n) { populateSpiProperties(n); });

    // DSP & Filtering
    for (const QString& t : {"LPF", "BIQUAD", "FIR_FILTER", "MOVING_AVG"}) {
        reg(t, [this](NodeBase* n) { populateDspProperties(n); });
    }

    // Signal Conditioning & Dynamic Elements
    for (const QString& t : {"RATE_LIMITER", "DEADBAND", "WASHOUT", "PEAK_DETECTOR", "RMS",
                             "MEDIAN_FILTER", "MEDIAN", "DERIVATIVE", "ZERO_CROSSING", "LUT_1D",
                             "TOTALIZER", "MIN_MAX_HOLD"}) {
        reg(t, [this](NodeBase* n) { populateConditioningProperties(n); });
    }

    // Predicate builders
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && n->isComparator(); },
        [this](NodeBase* n) { populateComparatorProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && n->isArithmeticOp(); },
        [this](NodeBase* n) { populateArithmeticProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && n->isBooleanGate(); },
        [this](NodeBase* n) { populateLogicGateProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<LatchNode*>(n) || qobject_cast<EventRecTriggerNode*>(n)); },
        [this](NodeBase* n) { populateLatchTriggerProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<ScaleNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateScaleProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<ClampNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateClampProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<PidNode*>(n) != nullptr); },
        [this](NodeBase* n) { populatePidProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<OvercurrentNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateOvercurrentProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<Diff87Node*>(n) != nullptr); },
        [this](NodeBase* n) { populateDiff87Properties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<Dist21Node*>(n) != nullptr); },
        [this](NodeBase* n) { populateDist21Properties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<FreqEstNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateFreqEstProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<PhaseCompNode*>(n) != nullptr); },
        [this](NodeBase* n) { populatePhaseCompProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<I2CNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateI2CProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<SpiNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateSpiProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) {
            return n && (qobject_cast<LpfNode*>(n) || qobject_cast<BiquadNode*>(n) ||
                         qobject_cast<FirFilterNode*>(n) || qobject_cast<MovingAvgNode*>(n) ||
                         qobject_cast<RateLimiterNode*>(n) || qobject_cast<DeadbandNode*>(n) ||
                         qobject_cast<WashoutNode*>(n) || qobject_cast<PeakDetectorNode*>(n) ||
                         qobject_cast<RmsNode*>(n) || qobject_cast<MedianFilterNode*>(n) ||
                         qobject_cast<DerivativeNode*>(n) || qobject_cast<ZeroCrossingNode*>(n) ||
                         qobject_cast<Lut1DNode*>(n) || qobject_cast<TotalizerNode*>(n) ||
                         qobject_cast<MinMaxHoldNode*>(n));
        },
        [this](NodeBase* n) { populateDspProperties(n); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<CustomNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateCustomNodeProperties(qobject_cast<CustomNode*>(n)); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<CodeBlockNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateCodeBlockProperties(qobject_cast<CodeBlockNode*>(n)); }
    });
    m_predicateBuilders.append({
        [](NodeBase* n) { return n && (qobject_cast<VariableNode*>(n) != nullptr); },
        [this](NodeBase* n) { populateVariableProperties(n); }
    });
}

void PropertiesPanel::populateGenericProperties()
{
    if (!m_currentNode) return;

    auto* cnode = qobject_cast<CustomNode*>(m_currentNode);

    QVariantMap props = m_currentNode->properties();
    for (auto it = props.begin(); it != props.end(); ++it) {
        QString key = it.key();
        if (key == "title" || key == "nodeId" || key == "nodeType" ||
            key == "address" || key == "alias" || key == "debounceMs" ||
            key == "mode" || key == "outputType" || key == "channel" ||
            key == "safe_state" || key == "raw_min" || key == "raw_max" ||
            key == "rawMin" || key == "rawMax" || key == "scaleMin" || key == "scaleMax" ||
            key == "scale_min" || key == "scale_max" || key == "units" ||
            key == "clamp" || key == "inverted" || key == "initial_value" ||
            key == "initialValue" || key == "register_mode" || key == "registerMode" ||
            key == "retentive" || key == "tag_name" || key == "tagName" ||
            key == "data_type" || key == "tagDataType" || key == "dataType" || key == "value") {
            continue;
        }

        if (cnode) {
            bool isCustomProp = false;
            for (const auto& cp : cnode->definition().properties) {
                if (cp.key == key) {
                    isCustomProp = true;
                    break;
                }
            }
            if (isCustomProp) continue;
        }

        // Check if key is already an item in column 0
        bool exists = false;
        for (int r = 0; r < m_propertiesTable->rowCount(); ++r) {
            if (m_propertiesTable->item(r, 0) && m_propertiesTable->item(r, 0)->text().compare(key, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (exists) continue;

        QLineEdit* valEdit = new QLineEdit(m_currentNode->getRawProperty(key).toString());
        connect(valEdit, &QLineEdit::textChanged, this, [this, key](const QString& text) {
            if (!m_updating && m_currentNode) {
                m_currentNode->setProperty(key.toUtf8().constData(), text);
                notifyNodeChanged(key, text);
            }
        });
        addBoundTableRow(key, key, valEdit);
        m_propertyRows[key] = m_propertiesTable->rowCount() - 1;
    }
}

void PropertiesPanel::populatePinSummary()
{
    if (!m_currentNode) return;

    // Inputs summary
    QStringList inPins;
    for (NodePin* p : m_currentNode->inputPins()) {
        inPins.append(QString("%1 [%2]").arg(p->name(), dataTypeToString(p->dataType())));
    }
    addTableRow("Input Pins", inPins.isEmpty() ? "None" : inPins.join(", "));

    // Outputs summary
    QStringList outPins;
    for (NodePin* p : m_currentNode->outputPins()) {
        outPins.append(QString("%1 [%2]").arg(p->name(), dataTypeToString(p->dataType())));
    }
    addTableRow("Output Pins", outPins.isEmpty() ? "None" : outPins.join(", "));
}
