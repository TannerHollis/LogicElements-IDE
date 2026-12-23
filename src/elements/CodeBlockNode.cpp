#include "stdafx.h"
#include "CodeBlockNode.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../models/NodeGraph.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableManager.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleDefinition.h"
#include "../variables/VariableDefinition.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QMenu>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtGui/QPainter>

static bool areIoListsEquivalent(const QVariantList& a, const QVariantList& b)
{
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        QVariantMap ma = a[i].toMap();
        QVariantMap mb = b[i].toMap();
        if (ma.value("name").toString().trimmed() != mb.value("name").toString().trimmed()) {
            return false;
        }
        if (ma.value("type").toString().trimmed().toLower() != mb.value("type").toString().trimmed().toLower()) {
            return false;
        }
    }
    return true;
}

CodeBlockNode::CodeBlockNode(QGraphicsItem* parent, const QString& typeId)
    : NodeBase(typeId, parent)
{
    if (typeId == "CODE_BLOCK") {
        setTitle("CODE BLOCK");
    } else {
        setTitle("HDL BLOCK");
    }
    setBackgroundColor(QColor(40, 53, 147)); // Deep Indigo

    // Default HDL block logic
    QString defaultCode = QStringLiteral(
        "// LogicElements HDL Block\n"
        "// Inputs: in_a, in_b\n"
        "// Outputs: out\n"
        "// Use 'wire' for combinational nets and 'reg' for clocked registers (z^-1)\n"
        "out = in_a + in_b;\n"
    );
    setProperty("code", defaultCode);

    QVariantList defaultInputs = {
        QVariantMap{{"name", "in_a"}, {"type", "float"}},
        QVariantMap{{"name", "in_b"}, {"type", "float"}}
    };
    setProperty("inputs", defaultInputs);

    QVariantList defaultOutputs = {
        QVariantMap{{"name", "out"}, {"type", "float"}}
    };
    setProperty("outputs", defaultOutputs);

    rebuildPins();
}

QString CodeBlockNode::code() const
{
    return getProperty("code").toString();
}

void CodeBlockNode::setCode(const QString& code)
{
    setProperty("code", code);
}

QVariantList CodeBlockNode::inputsList() const
{
    return getProperty("inputs").toList();
}

void CodeBlockNode::setInputsList(const QVariantList& inputs)
{
    setProperty("inputs", inputs);
    rebuildPins();
}

QVariantList CodeBlockNode::outputsList() const
{
    return getProperty("outputs").toList();
}

void CodeBlockNode::setOutputsList(const QVariantList& outputs)
{
    setProperty("outputs", outputs);
    rebuildPins();
}

void CodeBlockNode::syncConfiguration()
{
    rebuildPins();
}

void CodeBlockNode::rebuildPins()
{
    const QList<NodePin*> retyped = matchPins();
    auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene());
    if (!sheet) return;
    // A wire doesn't stay on a pin that now has another type than its other end
    for (NodePin* pin : retyped) {
        const auto wires = pin->connections();
        for (NodeConnection* wire : wires) {
            if (!wire) continue;
            const NodePin* other = wire->startPin() == pin ? wire->endPin() : wire->startPin();
            if (other && other->dataType() != pin->dataType()) sheet->removeConnection(wire);
        }
    }
    sheet->update();
}

void CodeBlockNode::openCodeBlockEditor()
{
    QWidget* parentWidget = nullptr;
    if (scene() && !scene()->views().isEmpty()) {
        parentWidget = scene()->views().first();
    }

    QString activeCircuit;
    QString activeModule;

    if (graph()) {
        activeCircuit = graph()->name();
        if (ModuleManager::instance()) {
            for (ModuleDefinition* mod : ModuleManager::instance()->getAllModules()) {
                if (mod && mod->graph() == graph()) {
                    activeModule = mod->moduleId();
                    break;
                }
            }
        }
    }

    if (VariableManager::instance()) {
        if (activeCircuit.isEmpty()) {
            activeCircuit = VariableManager::instance()->activeCircuit();
        }
        if (activeModule.isEmpty()) {
            activeModule = VariableManager::instance()->activeModule();
        }
    }

    CodeBlockEditorDialog dlg(code(), inputsList(), outputsList(), parentWidget, activeCircuit, activeModule, title());
    if (dlg.exec() == QDialog::Accepted) {
        bool codeChanged = (code() != dlg.code());
        bool inputsChanged = !areIoListsEquivalent(inputsList(), dlg.inputs());
        bool outputsChanged = !areIoListsEquivalent(outputsList(), dlg.outputs());
        QString newTitle = dlg.blockTitle().trimmed();
        if (newTitle.isEmpty()) {
            newTitle = (nodeType() == "CODE_BLOCK") ? tr("CODE BLOCK") : tr("HDL BLOCK");
        }
        bool titleChanged = (title() != newTitle);

        if (titleChanged) {
            setTitle(newTitle);
            emit propertyChanged("title", newTitle);
        }
        if (codeChanged) {
            setCode(dlg.code());
            emit propertyChanged("code", code());
        }
        if (inputsChanged) {
            setProperty("inputs", dlg.inputs());
            emit propertyChanged("inputs", dlg.inputs());
        }
        if (outputsChanged) {
            setProperty("outputs", dlg.outputs());
            emit propertyChanged("outputs", dlg.outputs());
        }

        if (inputsChanged || outputsChanged) {
            rebuildPins();
        }

        if (graph() && (codeChanged || inputsChanged || outputsChanged || titleChanged)) {
            emit graph()->graphChanged();
        }
    }
}

void CodeBlockNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    event->accept();
    openCodeBlockEditor();
}

void CodeBlockNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Ensure node is selected
    if (!isSelected()) {
        if (scene()) scene()->clearSelection();
        setSelected(true);
    }

    QMenu contextMenu;
    QAction* editAction = contextMenu.addAction(tr("Edit HDL Block..."));
    editAction->setFont(QFont(contextMenu.font().family(), contextMenu.font().pointSize(), QFont::Bold));
    connect(editAction, &QAction::triggered, this, &CodeBlockNode::openCodeBlockEditor);

    QAction* renameAction = contextMenu.addAction(tr("Rename Block..."));
    connect(renameAction, &QAction::triggered, this, [this]() {
        bool ok = false;
        QString newTitle = QInputDialog::getText(nullptr, tr("Rename HDL Block"),
                                                 tr("Block Title:"), QLineEdit::Normal,
                                                 title(), &ok);
        if (ok) {
            QString trimmed = newTitle.trimmed();
            if (trimmed.isEmpty()) {
                trimmed = (nodeType() == "CODE_BLOCK") ? tr("CODE BLOCK") : tr("HDL BLOCK");
            }
            if (trimmed != title()) {
                setTitle(trimmed);
                emit propertyChanged("title", trimmed);
                if (graph()) {
                    emit graph()->graphChanged();
                }
            }
        }
    });

    contextMenu.addSeparator();

    // Standard items
    QAction* copyAction = contextMenu.addAction(tr("Copy"));
    QAction* delAction = contextMenu.addAction(tr("Delete"));
    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(delAction, &QAction::triggered, this, &NodeBase::deleteRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}
