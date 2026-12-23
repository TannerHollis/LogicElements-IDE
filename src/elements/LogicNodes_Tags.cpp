#include "stdafx.h"
#include "LogicNodes.h"
#include "../nodes/NodePin.h"
#include <QtCore/QJsonObject>
#include "../canvas/NodeGraphicsScene.h"
#include "../models/ProjectModel.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenu>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtCore/QSet>

// =============================================================================
// System and User-Defined Tags
// =============================================================================

TagNode::TagNode(DataType dataType, const QString& typeName, QGraphicsItem* parent)
    : NodeBase(typeName, parent)
{
    setProperty("tag_name", "TAG_1");
    setProperty("direction", "receive");
    setProperty("data_type", static_cast<int>(dataType));

    if (dataType == DataType::Boolean) {
        setBackgroundColor(QColor(126, 87, 194));
    } else if (dataType == DataType::Integer) {
        setBackgroundColor(QColor(0, 137, 123));
    } else if (dataType == DataType::Complex) {
        setBackgroundColor(QColor(156, 39, 176));
    } else {
        setBackgroundColor(QColor(251, 140, 0));
    }

    updateAppearance();
}

QString TagNode::tagName() const
{
    return getProperty("tag_name").toString();
}

void TagNode::setTagName(const QString& name)
{
    setProperty("tag_name", name);
    updateAppearance();
}

QString TagNode::direction() const
{
    return getProperty("direction").toString().toLower();
}

void TagNode::setDirection(const QString& dir)
{
    setProperty("direction", dir.toLower());
    updateAppearance();
}

DataType TagNode::tagDataType() const
{
    return static_cast<DataType>(getProperty("data_type").toInt());
}

void TagNode::setTagDataType(DataType dt)
{
    setProperty("data_type", static_cast<int>(dt));
    if (dt == DataType::Boolean) {
        setBackgroundColor(QColor(126, 87, 194));
    } else if (dt == DataType::Integer) {
        setBackgroundColor(QColor(0, 137, 123));
    } else if (dt == DataType::Complex) {
        setBackgroundColor(QColor(156, 39, 176));
    } else {
        setBackgroundColor(QColor(251, 140, 0));
    }
    updateAppearance();
}

void TagNode::updateAppearance()
{
    QString name = tagName();
    if (name.isEmpty()) name = "UNNAMED";
    QString dir = direction();
    DataType dt = tagDataType();

    if (dir == "send") {
        if (inputPins().isEmpty() || !outputPins().isEmpty()) {
            clearPins();
            addInputPin("In", dt);
        } else if (!inputPins().isEmpty()) {
            inputPins().first()->setDataType(dt);
        }
        setTitle(QString("[%1 >>]").arg(name));
    } else { // receive
        if (outputPins().isEmpty() || !inputPins().isEmpty()) {
            clearPins();
            addOutputPin("Out", dt);
        } else if (!outputPins().isEmpty()) {
            outputPins().first()->setDataType(dt);
        }
        setTitle(QString("[>> %1]").arg(name));
    }
}

void TagNode::syncConfiguration()
{
    updateAppearance();
}

QList<TagNode::TagTargetInfo> TagNode::findMatchingReceivers() const
{
    QList<TagTargetInfo> result;
    QString myName = tagName().trimmed();
    if (myName.isEmpty()) return result;

    auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene());
    ProjectModel* pm = ngScene ? ngScene->projectModel() : nullptr;
    if (!pm && graph()) {
        pm = qobject_cast<ProjectModel*>(graph()->parent());
    }

    QSet<TagNode*> visited;

    if (pm) {
        for (NodeGraph* g : pm->graphs()) {
            if (!g) continue;
            for (NodeBase* nb : g->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isReceiver() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, g->name() });
                        }
                    }
                }
            }
        }
        for (ModuleDefinition* m : pm->modules()) {
            if (!m || !m->graph()) continue;
            for (NodeBase* nb : m->graph()->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isReceiver() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, QString("Module: %1").arg(m->moduleName()) });
                        }
                    }
                }
            }
        }
    }

    if (scene()) {
        QString currentSheet = "Current Sheet";
        if (ngScene && pm) {
            for (NodeGraph* g : pm->graphs()) {
                if (g && g->nodes().contains(const_cast<TagNode*>(this))) {
                    currentSheet = g->name();
                    break;
                }
            }
        }
        for (QGraphicsItem* item : scene()->items()) {
            if (auto* other = qobject_cast<TagNode*>(item->toGraphicsObject())) {
                if (other != this && other->isReceiver() &&
                    other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                    if (!visited.contains(other)) {
                        visited.insert(other);
                        result.append({ other, currentSheet });
                    }
                }
            }
        }
    }

    return result;
}

QList<TagNode::TagTargetInfo> TagNode::findMatchingSenders() const
{
    QList<TagTargetInfo> result;
    QString myName = tagName().trimmed();
    if (myName.isEmpty()) return result;

    auto* ngScene = qobject_cast<NodeGraphicsScene*>(scene());
    ProjectModel* pm = ngScene ? ngScene->projectModel() : nullptr;
    if (!pm && graph()) {
        pm = qobject_cast<ProjectModel*>(graph()->parent());
    }

    QSet<TagNode*> visited;

    if (pm) {
        for (NodeGraph* g : pm->graphs()) {
            if (!g) continue;
            for (NodeBase* nb : g->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isSender() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, g->name() });
                        }
                    }
                }
            }
        }
        for (ModuleDefinition* m : pm->modules()) {
            if (!m || !m->graph()) continue;
            for (NodeBase* nb : m->graph()->nodes()) {
                if (auto* other = qobject_cast<TagNode*>(nb)) {
                    if (other != this && other->isSender() &&
                        other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                        if (!visited.contains(other)) {
                            visited.insert(other);
                            result.append({ other, QString("Module: %1").arg(m->moduleName()) });
                        }
                    }
                }
            }
        }
    }

    if (scene()) {
        QString currentSheet = "Current Sheet";
        if (ngScene && pm) {
            for (NodeGraph* g : pm->graphs()) {
                if (g && g->nodes().contains(const_cast<TagNode*>(this))) {
                    currentSheet = g->name();
                    break;
                }
            }
        }
        for (QGraphicsItem* item : scene()->items()) {
            if (auto* other = qobject_cast<TagNode*>(item->toGraphicsObject())) {
                if (other != this && other->isSender() &&
                    other->tagName().trimmed().compare(myName, Qt::CaseInsensitive) == 0) {
                    if (!visited.contains(other)) {
                        visited.insert(other);
                        result.append({ other, currentSheet });
                    }
                }
            }
        }
    }

    return result;
}

void TagNode::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    if (scene() && scene()->selectedItems().size() > 1) {
        NodeBase::contextMenuEvent(event);
        return;
    }

    setSelected(true);

    QMenu contextMenu;

    if (isSender()) {
        QList<TagTargetInfo> recs = findMatchingReceivers();
        if (recs.isEmpty()) {
            QAction* act = contextMenu.addAction(QString("Go to Receiver (No matching receivers for '%1')").arg(tagName()));
            act->setEnabled(false);
        } else if (recs.size() == 1) {
            TagTargetInfo r = recs.first();
            QAction* act = contextMenu.addAction(QString("Go to Receiver: %1 ('%2')").arg(tagName(), r.sheetName));
            connect(act, &QAction::triggered, this, [this, r]() {
                emit tagNavigationRequested(r.node);
            });
        } else {
            QMenu* sub = contextMenu.addMenu(QString("Go to Receiver (%1 locations)...").arg(recs.size()));
            for (const auto& r : recs) {
                QString text = QString("Sheet '%1' at (%2, %3)").arg(r.sheetName).arg(qRound(r.node->pos().x())).arg(qRound(r.node->pos().y()));
                QAction* act = sub->addAction(text);
                connect(act, &QAction::triggered, this, [this, r]() {
                    emit tagNavigationRequested(r.node);
                });
            }
        }
    } else { // Receiver
        QList<TagTargetInfo> senders = findMatchingSenders();
        if (senders.isEmpty()) {
            QAction* act = contextMenu.addAction(QString("Go to Publisher (No matching publisher for '%1')").arg(tagName()));
            act->setEnabled(false);
        } else if (senders.size() == 1) {
            TagTargetInfo s = senders.first();
            QAction* act = contextMenu.addAction(QString("Go to Publisher: %1 ('%2')").arg(tagName(), s.sheetName));
            connect(act, &QAction::triggered, this, [this, s]() {
                emit tagNavigationRequested(s.node);
            });
        } else {
            QMenu* sub = contextMenu.addMenu(QString("Go to Publisher (%1 found)...").arg(senders.size()));
            for (const auto& s : senders) {
                QString text = QString("Sheet '%1' at (%2, %3)").arg(s.sheetName).arg(qRound(s.node->pos().x())).arg(qRound(s.node->pos().y()));
                QAction* act = sub->addAction(text);
                connect(act, &QAction::triggered, this, [this, s]() {
                    emit tagNavigationRequested(s.node);
                });
            }
        }
    }

    contextMenu.addSeparator();

    QAction* toggleDirAct = contextMenu.addAction(isSender() ? "Switch to Receive (Subscriber)" : "Switch to Send (Publisher)");
    connect(toggleDirAct, &QAction::triggered, this, [this]() {
        setDirection(isSender() ? "receive" : "send");
    });

    contextMenu.addSeparator();

    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    contextMenu.addSeparator();
    QAction* deleteAction = contextMenu.addAction("Delete");
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");

    connect(copyAction, &QAction::triggered, this, &NodeBase::copyRequested);
    connect(cutAction, &QAction::triggered, this, &NodeBase::cutRequested);
    connect(deleteAction, &QAction::triggered, this, &NodeBase::deleteRequested);
    connect(propertiesAction, &QAction::triggered, this, &NodeBase::propertiesRequested);

    contextMenu.exec(event->screenPos());
    event->accept();
}

void TagNode::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    if (isReceiver()) {
        QList<TagTargetInfo> senders = findMatchingSenders();
        if (!senders.isEmpty()) {
            emit tagNavigationRequested(senders.first().node);
            event->accept();
            return;
        }
    } else if (isSender()) {
        QList<TagTargetInfo> recs = findMatchingReceivers();
        if (recs.size() == 1) {
            emit tagNavigationRequested(recs.first().node);
            event->accept();
            return;
        }
    }
    NodeBase::mouseDoubleClickEvent(event);
}

BoolTagNode::BoolTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Boolean, "BoolTag", parent)
{
}

IntTagNode::IntTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Integer, "IntTag", parent)
{
}

FloatTagNode::FloatTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Float, "FloatTag", parent)
{
}

ComplexTagNode::ComplexTagNode(QGraphicsItem* parent)
    : TagNode(DataType::Complex, "ComplexTag", parent)
{
}

// =============================================================================
// For the compiler
// =============================================================================

void TagNode::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    Q_UNUSED(circuit);
    el["type"] = "TAG"; // for each data type
    el["direction"] = getProperty("direction").toString().toLower();
    const QString tag = getProperty("tag_name").toString().trimmed();
    el["tag_name"] = !tag.isEmpty() ? tag : !nodeId().isEmpty() ? nodeId() : title();
    el["data_type"] = getProperty("data_type").toInt();
}
