#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../modules/ModuleNode.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QTableWidget>

void PropertiesPanel::populateTable()
{
    if (!m_currentNode || !m_propertiesTable) return;

    m_propertiesTable->setRowCount(0);
    m_propertyRows.clear();

    // 1. Dedicated standalone configurations for I/O and Constant elements
    if (auto* cst = qobject_cast<ConstantNode*>(m_currentNode)) {
        populateConstantProperties(cst);
        populatePinSummary();
        return;
    }
    if (auto* din = qobject_cast<DigitalInputNode*>(m_currentNode)) {
        populateDigitalInputProperties(din);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* dout = qobject_cast<DigitalOutputNode*>(m_currentNode)) {
        populateDigitalOutputProperties(dout);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* ain = qobject_cast<AnalogInputNode*>(m_currentNode)) {
        populateAnalogInputProperties(ain);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* aout = qobject_cast<AnalogOutputNode*>(m_currentNode)) {
        populateAnalogOutputProperties(aout);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* pinIn = qobject_cast<PortInputNode*>(m_currentNode)) {
        populatePortInputProperties(pinIn);
        populatePinSummary();
        return;
    }
    if (auto* pinOut = qobject_cast<PortOutputNode*>(m_currentNode)) {
        populatePortOutputProperties(pinOut);
        populatePinSummary();
        return;
    }

    // Register elements: only show Alias, SER, and Event Recorder (no title or address)
    if (auto* breg = qobject_cast<BoolRegisterNode*>(m_currentNode)) {
        populateBoolRegisterProperties(breg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* ireg = qobject_cast<IntRegisterNode*>(m_currentNode)) {
        populateIntRegisterProperties(ireg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* freg = qobject_cast<FloatRegisterNode*>(m_currentNode)) {
        populateFloatRegisterProperties(freg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* creg = qobject_cast<ComplexRegisterNode*>(m_currentNode)) {
        populateComplexRegisterProperties(creg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }

    // Module elements: only show Parameters (read-only), Input Pins, and Output Pins
    if (auto* modNode = qobject_cast<ModuleNode*>(m_currentNode)) {
        populateModuleProperties(modNode);
        populatePinSummary();
        return;
    }

    // Region elements: show Subtitle, Width, and Height
    if (auto* regNode = qobject_cast<RegionNode*>(m_currentNode)) {
        QLineEdit* subEdit = new QLineEdit(regNode->subtitle());
        subEdit->setPlaceholderText("e.g. Overcurrent Protection Stage");
        connect(subEdit, &QLineEdit::textChanged, this, [this, regNode](const QString& text) {
            if (!m_updating && regNode) {
                regNode->setSubtitle(text);
                notifyNodeChanged("subtitle", text);
            }
        });
        addTableRow("Subtitle", subEdit);

        auto* noteEdit = new QPlainTextEdit(regNode->note());
        noteEdit->setObjectName("regionNote");
        noteEdit->setPlaceholderText("Text at the foot of the region");
        noteEdit->setTabChangesFocus(true);
        connect(noteEdit, &QPlainTextEdit::textChanged, this, [this, regNode, noteEdit]() {
            if (!m_updating && regNode) {
                regNode->setNote(noteEdit->toPlainText());
                notifyNodeChanged("note", noteEdit->toPlainText());
            }
        });
        addTableRow("Note", noteEdit);
        m_propertiesTable->setRowHeight(m_propertiesTable->rowCount() - 1, 110);

        QDoubleSpinBox* wSpin = new QDoubleSpinBox();
        wSpin->setRange(100.0, 5000.0);
        wSpin->setSingleStep(20.0);
        wSpin->setSuffix(" px");
        wSpin->setValue(regNode->regionWidth());
        connect(wSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, regNode](double v) {
            if (!m_updating && regNode) {
                regNode->setRegionWidth(v);
                notifyNodeChanged("width", v);
            }
        });
        addTableRow("Width", wSpin);

        QDoubleSpinBox* hSpin = new QDoubleSpinBox();
        hSpin->setRange(80.0, 5000.0);
        hSpin->setSingleStep(20.0);
        hSpin->setSuffix(" px");
        hSpin->setValue(regNode->regionHeight());
        connect(hSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, regNode](double v) {
            if (!m_updating && regNode) {
                regNode->setRegionHeight(v);
                notifyNodeChanged("height", v);
            }
        });
        addTableRow("Height", hSpin);
        return;
    }

    // 2. Common Identification: only nodes with editable titles show a Title row
    if (m_currentNode->hasEditableTitle()) {
        QLineEdit* titleEdit = new QLineEdit(m_currentNode->title());
        connect(titleEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
            if (m_currentNode && !m_updating) {
                m_currentNode->setTitle(text);
                notifyNodeChanged("title", text);
                if (m_headerTitleLabel) {
                    m_headerTitleLabel->setText(text.isEmpty() ? m_currentNode->nodeType() : text);
                }
            }
        });
        addTableRow("Title", titleEdit);
    }

    // 3. Type-Specific rows via Registry
    bool handled = false;
    auto it = m_typeBuilders.find(m_currentNode->nodeType());
    if (it != m_typeBuilders.end()) {
        it.value()(m_currentNode);
        handled = true;
    } else {
        for (const auto& pair : m_predicateBuilders) {
            if (pair.first(m_currentNode)) {
                pair.second(m_currentNode);
                handled = true;
                break;
            }
        }
    }

    // 4. Dynamic generic properties from property map for unhandled / generic node types
    if (!handled) {
        populateGenericProperties();
    }

    // 5. SER and Event Recorder Configuration
    populateSerAndEventRecorderProperties(m_currentNode);

    // 6. Pin Summary rows
    populatePinSummary();
}
