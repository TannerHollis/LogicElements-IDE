#include "stdafx.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../utils/HelpManager.h"
#include "../canvas/OverlayMode.h"
#include "../circuit/DataType.h"
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtWidgets/QGraphicsSceneContextMenuEvent>
#include <QtGui/QIcon>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <algorithm>

namespace {

bool isOneOf(const NodeBase& node, const QStringList& types)
{
    return types.contains(node.nodeType(), Qt::CaseInsensitive);
}

/** Aligns, spaces, and snaps the elements that are selected */
void addArrangeMenus(QMenu& menu, NodeGraphicsScene* scene, qsizetype count)
{
    using Align = NodeGraphicsScene::AlignType;
    using Distribute = NodeGraphicsScene::DistributeType;

    QMenu* align = menu.addMenu("Align");
    const auto addAlign = [align, scene](const QString& label, Align type) {
        align->addAction(label, scene, [scene, type] { scene->alignSelectedNodes(type); });
    };
    addAlign("Align Left", Align::Left);
    addAlign("Align Right", Align::Right);
    addAlign("Align Top", Align::Top);
    addAlign("Align Bottom", Align::Bottom);
    align->addSeparator();
    addAlign("Align Centers Horizontally", Align::CenterHorizontal);
    addAlign("Align Centers Vertically", Align::CenterVertical);

    if (count >= 3) {
        QMenu* distribute = menu.addMenu("Distribute");
        distribute->addAction("Distribute Horizontally", scene, [scene] { scene->distributeSelectedNodes(Distribute::Horizontal); });
        distribute->addAction("Distribute Vertically", scene, [scene] { scene->distributeSelectedNodes(Distribute::Vertical); });
    }

    menu.addAction("Snap Selection to Grid", scene, [scene] { scene->snapSelectedNodesToGrid(); });
    menu.addSeparator();
}

/** An action with a check mark if it's what the element has now */
template <typename Change>
void addChoice(QMenu* menu, const QString& label, bool isCurrent, NodeBase* node, Change change)
{
    QAction* action = menu->addAction(label, node, change);
    action->setCheckable(true);
    action->setChecked(isCurrent);
}

struct Operation
{
    QString type;
    QString label;
    QString shortType; ///< Another name of the type, in older projects
};

void addOperationMenu(QMenu& menu, const QString& title, NodeBase* node, const QList<Operation>& operations)
{
    QMenu* choices = menu.addMenu(title);
    const QString current = node->nodeType().toUpper();
    for (const Operation& operation : operations) {
        const bool isCurrent = current == operation.type || (!operation.shortType.isEmpty() && current == operation.shortType);
        addChoice(choices, operation.label, isCurrent, node, [node, type = operation.type] { node->switchOperation(type); });
    }
}

/** Turns a gate, an arithmetic element, or a comparator into another one like it */
void addSwitchMenus(QMenu& menu, NodeBase* node)
{
    if (node->isBooleanGate()) {
        addOperationMenu(menu, "Operation", node, {{"AND", "AND Gate"}, {"OR", "OR Gate"}, {"XOR", "XOR Gate"}, {"NAND", "NAND Gate"}, {"NOR", "NOR Gate"}});
        QMenu* inputs = menu.addMenu("Inputs");
        for (int count : {2, 3, 4, 5, 6, 7, 8, 12, 16}) {
            addChoice(inputs, QString("%1 Inputs").arg(count), node->gateInputCount() == count, node, [node, count] { node->setGateInputCount(count); });
        }
    } else if (node->isArithmeticOp()) {
        addOperationMenu(menu, "Operation", node, {{"ADD", "Add (+)"}, {"SUBTRACT", "Subtract (-)", "SUB"}, {"MULTIPLY", "Multiply (*)", "MUL"},
                                                   {"DIVIDE", "Divide (/)", "DIV"}, {"MIN", "Minimum"}, {"MAX", "Maximum"}});
        QMenu* types = menu.addMenu("Data Type");
        const DataType current = node->arithmeticDataType();
        addChoice(types, "Float", current == DataType::Float, node, [node] { node->setArithmeticDataType(DataType::Float); });
        addChoice(types, "Integer", current == DataType::Integer, node, [node] { node->setArithmeticDataType(DataType::Integer); });
    } else if (node->isComparator()) {
        addOperationMenu(menu, "Comparison", node, {{"CMP_GT", "> (Greater Than)"}, {"CMP_LT", "< (Less Than)"}, {"CMP_GE", ">= (Greater Equal)"},
                                                    {"CMP_LE", "<= (Less Equal)"}, {"CMP_EQ", "== (Equal)"}, {"CMP_NE", "!= (Not Equal)"}});
    } else {
        return;
    }
    menu.addSeparator();
}

/** The sequence of events lists changes, so it takes only signals that are on or off */
bool canBeInSer(const NodeBase& node)
{
    if (isOneOf(node, {"BoolRegister", "DigitalOutput", "Output", "DigitalInput", "Input"})) return true;
    if (!isOneOf(node, {"PortInput", "PortOutput"})) return false;
    const auto isBoolean = [](const QList<NodePin*>& pins) { return !pins.isEmpty() && pins.first()->dataType() == DataType::Boolean; };
    return isBoolean(node.inputPins()) || isBoolean(node.outputPins());
}

void addRecorderChoices(QMenu& menu, NodeBase* node)
{
    const auto addToggle = [&menu, node](const QString& label, bool isOn, void (NodeBase::*set)(bool)) {
        QAction* action = menu.addAction(label);
        action->setCheckable(true);
        action->setChecked(isOn);
        QObject::connect(action, &QAction::toggled, node, set);
    };
    if (canBeInSer(*node)) addToggle("SER: Monitored Channel", node->isSerEnabled(), &NodeBase::setSerEnabled);
    if (isOneOf(*node, {"BoolRegister", "IntRegister", "FloatRegister", "ComplexRegister"})) {
        addToggle("Event Recorder: Monitored Channel", node->isEventRecEnabled(), &NodeBase::setEventRecEnabled);
    }
    menu.addSeparator();
}

} // namespace

void NodeBase::fillContextMenu(QMenu& menu)
{
    auto* sheet = dynamic_cast<NodeGraphicsScene*>(scene());
    // An overlay only marks signals, and doesn't change the circuit
    const bool canEdit = !sheet || sheet->overlayMode() == OverlayMode::Normal;
    const QList<QGraphicsItem*> selected = scene() ? scene()->selectedItems() : QList<QGraphicsItem*>();
    const auto count = std::count_if(selected.begin(), selected.end(), [](QGraphicsItem* item) { return dynamic_cast<NodeBase*>(item) != nullptr; });

    if (count > 1 && sheet) addArrangeMenus(menu, sheet, count);
    if (count <= 1 && canEdit) addSwitchMenus(menu, this);

    const auto addEdit = [this, &menu, canEdit](const QString& label, void (NodeBase::*requested)()) {
        menu.addAction(label, this, requested)->setEnabled(canEdit);
    };
    menu.addAction("Copy", this, &NodeBase::copyRequested);
    addEdit("Cut", &NodeBase::cutRequested);
    menu.addSeparator();
    addEdit("Create Module", &NodeBase::createModuleRequested);
    addEdit("Create Region...", &NodeBase::createRegionRequested);
    menu.addSeparator();
    addRecorderChoices(menu, this);
    addEdit("Delete", &NodeBase::deleteRequested);
    menu.addSeparator();
    menu.addAction("Properties", this, &NodeBase::propertiesRequested);
    menu.addSeparator();
    menu.addAction(QIcon::fromTheme("help-browser"), QString("Help on %1... (F1)").arg(m_title), this, [this] { HelpManager::openElementDoc(m_nodeType); });
}

void NodeBase::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // A click on one of several selected elements keeps the others selected
    if (scene()->selectedItems().isEmpty()) {
        setSelected(true);
    }

    QMenu contextMenu;
    fillContextMenu(contextMenu);
    contextMenu.exec(event->screenPos());

    event->accept();
}
