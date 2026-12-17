#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../elements/CustomNode.h"
#include "../elements/CodeBlockNode.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>

using namespace LogicElements;

void PropertiesPanel::populateModuleProperties(ModuleNode* node)
{
    if (!node) return;

    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. L1, FEEDER2, PH_A");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            notifyNodeChanged("alias", text);
        }
    });
    addTableRow("Alias", aliasEdit);

    // Dimensions (Width and Height)
    QSizeF minSize = node->minimumSize();
    qreal curWidth = node->boundingRect().width();
    qreal curHeight = node->boundingRect().height();

    QDoubleSpinBox* wSpin = new QDoubleSpinBox();
    wSpin->setRange(minSize.width(), 5000.0);
    wSpin->setSingleStep(20.0);
    wSpin->setDecimals(0);
    wSpin->setSuffix(" px");
    wSpin->setValue(curWidth);
    connect(wSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(v, node->boundingRect().height());
            notifyNodeChanged("width", v);
        }
    });
    addTableRow("Width", wSpin);

    QDoubleSpinBox* hSpin = new QDoubleSpinBox();
    hSpin->setRange(minSize.height(), 5000.0);
    hSpin->setSingleStep(20.0);
    hSpin->setDecimals(0);
    hSpin->setSuffix(" px");
    hSpin->setValue(curHeight);
    connect(hSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(node->boundingRect().width(), v);
            notifyNodeChanged("height", v);
        }
    });
    addTableRow("Height", hSpin);

    QPushButton* resetBtn = new QPushButton("Reset to Minimum Size");
    connect(resetBtn, &QPushButton::clicked, this, [this, node]() {
        if (!m_updating && node) {
            node->resetToMinimumSize();
            notifyNodeChanged("width", node->boundingRect().width());
            notifyNodeChanged("height", node->boundingRect().height());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Dimensions", resetBtn);

    ModuleDefinition* def = node->definition();
    if (!def) return;

    QList<VariableDefinition*> params = def->parameters();
    if (params.isEmpty()) {
        addTableRow("Parameters", "None");
    } else {
        for (VariableDefinition* param : params) {
            if (!param) continue;
            QString pName = param->name();
            DataType dt = param->dataType();
            QString typeStr = dataTypeToString(dt);

            // Literal value: use instance override if present, else default value
            QVariant litVal = node->instanceOverrides().contains(pName)
                ? node->instanceOverrides().value(pName)
                : param->defaultValue();

            QString tip = QString("Parameter: %1\nType: %2\nDefault: %3").arg(pName, typeStr, param->defaultValue().toString());
            if (!param->description().isEmpty()) {
                tip += QString("\nDescription: %1").arg(param->description());
            }

            auto onLiteralChanged = [this, node, pName](const QVariant& v) {
                if (!m_updating) {
                    node->setParameterOverride(pName, v);
                    node->setProperty(pName.toUtf8().constData(), v);
                    notifyNodeChanged(pName, v);
                }
            };

            if (dt == DataType::Boolean) {
                QCheckBox* chk = new QCheckBox();
                chk->setChecked(litVal.toBool());
                chk->setToolTip(tip);
                connect(chk, &QCheckBox::toggled, this, [this, node, pName](bool checked) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, checked);
                        node->setProperty(pName.toUtf8().constData(), checked);
                        notifyNodeChanged(pName, checked);
                    }
                });
                addBoundTableRow(pName, pName, chk, onLiteralChanged);
            } else if (dt == DataType::Integer) {
                QSpinBox* sb = new QSpinBox();
                sb->setRange(-1000000000, 1000000000);
                sb->setValue(litVal.toInt());
                sb->setToolTip(tip);
                connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, pName](int val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, sb, onLiteralChanged);
            } else if (dt == DataType::Float) {
                QDoubleSpinBox* dsb = new QDoubleSpinBox();
                dsb->setRange(-1e12, 1e12);
                dsb->setDecimals(4);
                dsb->setValue(litVal.toDouble());
                dsb->setToolTip(tip);
                connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, pName](double val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, dsb, onLiteralChanged);
            } else {
                QLineEdit* le = new QLineEdit(litVal.toString());
                le->setToolTip(tip);
                connect(le, &QLineEdit::textChanged, this, [this, node, pName](const QString& text) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, text);
                        node->setProperty(pName.toUtf8().constData(), text);
                        notifyNodeChanged(pName, text);
                    }
                });
                addBoundTableRow(pName, pName, le, onLiteralChanged);
            }
        }
    }
}

void PropertiesPanel::populateCustomNodeProperties(CustomNode* node)
{
    if (!node) return;
    const CustomNodeDefinition& def = node->definition();

    if (!def.category.isEmpty()) {
        addTableRow("Category", def.category);
    }
    if (!def.bspFunction.isEmpty()) {
        addTableRow("BSP Function", QString("%1 (0x%2)").arg(def.bspFunction).arg(def.functionId, 2, 16, QChar('0')));
    }
    if (!def.targetHardware.isEmpty()) {
        addTableRow("Target HW", def.targetHardware);
    }

    if (!def.properties.isEmpty()) {
        addTableRow("Status", "Not sent to the board yet. Use an input for a value that the firmware needs.");
    }
    for (const auto& prop : def.properties) {
        QString label = prop.label.isEmpty() ? prop.key : prop.label;
        QString key = prop.key;
        QString type = prop.type.toLower();

        if (type == "bool" || type == "boolean") {
            QCheckBox* chk = new QCheckBox();
            chk->setChecked(node->customProperty(key).toBool());
            connect(chk, &QCheckBox::toggled, this, [this, node, key](bool checked) {
                if (!m_updating) {
                    node->setCustomProperty(key, checked);
                    notifyNodeChanged(key, checked);
                }
            });
            addBoundTableRow(label, key, chk, [node, key](const QVariant& v) {
                node->setCustomProperty(key, v.toBool());
            });
        } else if (type == "int" || type == "integer") {
            QSpinBox* sb = new QSpinBox();
            int minV = static_cast<int>(prop.minVal);
            int maxV = static_cast<int>(prop.maxVal);
            sb->setRange(minV, maxV);
            if (!prop.unit.isEmpty()) {
                sb->setSuffix(" " + prop.unit);
            }
            sb->setValue(node->customProperty(key).toInt());
            connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, key](int val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, sb);
        } else if (type == "float" || type == "double") {
            QDoubleSpinBox* dsb = new QDoubleSpinBox();
            double minV = prop.minVal;
            double maxV = prop.maxVal;
            dsb->setRange(minV, maxV);
            dsb->setDecimals(3);
            if (!prop.unit.isEmpty()) {
                dsb->setSuffix(" " + prop.unit);
            }
            dsb->setValue(node->customProperty(key).toDouble());
            connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key](double val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, dsb);
        } else if (type == "enum" && !prop.enumOptions.isEmpty()) {
            QComboBox* cb = new QComboBox();
            for (const QString& opt : prop.enumOptions) {
                cb->addItem(opt);
            }
            cb->setCurrentText(node->customProperty(key).toString());
            connect(cb, &QComboBox::currentTextChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addTableRow(label, cb);
        } else {
            QLineEdit* le = new QLineEdit(node->customProperty(key).toString());
            connect(le, &QLineEdit::textChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addBoundTableRow(label, key, le);
        }
    }
}

void PropertiesPanel::populateCodeBlockProperties(CodeBlockNode* node)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    auto* editBtn = new QPushButton(tr("Open HDL Block Editor..."), this);
    editBtn->setStyleSheet(QString(
        "background-color: %1; color: #ffffff; font-weight: bold; padding: 5px 12px; border-radius: 3px; font-size: 11px; border: none;"
    ).arg(theme.primaryAccent.name()));
    connect(editBtn, &QPushButton::clicked, this, [node, this]() {
        node->openCodeBlockEditor();
        updateProperties();
    });
    addTableRow(tr("HDL Editor"), editBtn);

    QVariantList ins = node->inputsList();
    QStringList inSummary;
    for (const auto& item : ins) {
        QVariantMap m = item.toMap();
        inSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Inputs"), inSummary.isEmpty() ? tr("(none)") : inSummary.join(", "));

    QVariantList outs = node->outputsList();
    QStringList outSummary;
    for (const auto& item : outs) {
        QVariantMap m = item.toMap();
        outSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Outputs"), outSummary.isEmpty() ? tr("(none)") : outSummary.join(", "));

    QString codeText = node->code().trimmed();
    QStringList lines = codeText.split('\n');
    QStringList previewLines;
    for (const QString& line : lines) {
        QString trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith("//")) {
            previewLines << trimmed;
            if (previewLines.size() >= 3) break;
        }
    }
    if (previewLines.isEmpty() && !lines.isEmpty()) {
        previewLines << lines.first().trimmed();
    }
    addTableRow(tr("Code Snippet"), previewLines.join("; "));

    // In-scope variables summary
    if (VariableManager::instance()) {
        QString circ;
        QString mod;
        if (node->graph()) {
            circ = node->graph()->name();
        }
        if (circ.isEmpty()) circ = VariableManager::instance()->activeCircuit();
        mod = VariableManager::instance()->activeModule();
        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables(circ, mod);
        QStringList varNames;
        for (VariableDefinition* vd : vars) {
            if (vd && !vd->name().isEmpty()) {
                varNames << vd->name();
            }
        }
        QString varSummary = varNames.isEmpty() ? tr("(none)") :
            QString("%1 in scope (%2)").arg(varNames.size()).arg(varNames.join(", "));
        addTableRow(tr("In-Scope Variables"), varSummary);
    }
}
