#include "stdafx.h"
#include "CodeBlockNode.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../models/NodeGraph.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../variables/VariableManager.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleDefinition.h"
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>

static DataType parseDataTypeString(const QString& typeStr)
{
    QString s = typeStr.toLower().trimmed();
    if (s.startsWith("bool")) return DataType::Boolean;
    if (s.startsWith("int")) return DataType::Integer;
    if (s.startsWith("complex")) return DataType::Complex;
    return DataType::Float;
}

CodeBlockNode::CodeBlockNode(QGraphicsItem* parent)
    : NodeBase("CODE_BLOCK", parent)
{
    setTitle("CODE BLOCK");
    setBackgroundColor(QColor(40, 53, 147)); // Deep Indigo

    // Default code block logic
    QString defaultCode = QStringLiteral(
        "// C-Style Code Block\n"
        "// Inputs: in_a, in_b\n"
        "// Outputs: out\n"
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
    clearPins();

    // Reconstruct input pins
    QVariantList ins = inputsList();
    for (const auto& item : ins) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString().trimmed();
        QString typeStr = m.value("type").toString().trimmed();
        if (name.isEmpty()) continue;

        DataType dt = parseDataTypeString(typeStr);
        // Check for array syntax e.g. float[4]
        int bpos = typeStr.indexOf('[');
        if (bpos != -1) {
            int endpos = typeStr.indexOf(']', bpos);
            if (endpos != -1) {
                int arrLen = typeStr.mid(bpos + 1, endpos - bpos - 1).trimmed().toInt();
                if (arrLen > 0 && arrLen <= 32) {
                    for (int k = 0; k < arrLen; ++k) {
                        addInputPin(QString("%1_%2").arg(name).arg(k), dt);
                    }
                    continue;
                }
            }
        }
        addInputPin(name, dt);
    }

    // Reconstruct output pins
    QVariantList outs = outputsList();
    for (const auto& item : outs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString().trimmed();
        QString typeStr = m.value("type").toString().trimmed();
        if (name.isEmpty()) continue;

        DataType dt = parseDataTypeString(typeStr);
        int bpos = typeStr.indexOf('[');
        if (bpos != -1) {
            int endpos = typeStr.indexOf(']', bpos);
            if (endpos != -1) {
                int arrLen = typeStr.mid(bpos + 1, endpos - bpos - 1).trimmed().toInt();
                if (arrLen > 0 && arrLen <= 32) {
                    for (int k = 0; k < arrLen; ++k) {
                        addOutputPin(QString("%1_%2").arg(name).arg(k), dt);
                    }
                    continue;
                }
            }
        }
        addOutputPin(name, dt);
    }

    updateNodeSize();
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

    CodeBlockEditorDialog dlg(code(), inputsList(), outputsList(), parentWidget, activeCircuit, activeModule);
    if (dlg.exec() == QDialog::Accepted) {
        setCode(dlg.code());
        setProperty("inputs", dlg.inputs());
        setProperty("outputs", dlg.outputs());
        rebuildPins();

        if (graph()) {
            emit graph()->graphChanged();
        }
        emit propertyChanged("code", code());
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
    QAction* editAction = contextMenu.addAction(tr("Edit Code Block..."));
    editAction->setFont(QFont(contextMenu.font().family(), contextMenu.font().pointSize(), QFont::Bold));
    connect(editAction, &QAction::triggered, this, &CodeBlockNode::openCodeBlockEditor);

    contextMenu.addSeparator();

    // Standard items
    QAction* copyAction = contextMenu.addAction(tr("Copy"));
    QAction* delAction = contextMenu.addAction(tr("Delete"));
    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(delAction, &QAction::triggered, this, &NodeBase::deleteRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}

void CodeBlockNode::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    NodeBase::paint(painter, option, widget);

    // Render stylish { C } badge in the title bar
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QRectF r = boundingRect();
    QRectF badgeRect(r.width() - 36, 6, 28, 16);

    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(63, 81, 181, 180));
    painter->drawRoundedRect(badgeRect, 3, 3);

    QFont font("Consolas", 8, QFont::Bold);
    painter->setFont(font);
    painter->setPen(QColor(232, 234, 246));
    painter->drawText(badgeRect, Qt::AlignCenter, "{ C }");
    painter->restore();
}
