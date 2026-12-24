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

void NodeBase::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // Only select this node if no nodes are currently selected
    // This preserves multi-selection when right-clicking on a selected node
    QList<QGraphicsItem*> selectedItems = scene()->selectedItems();
    if (selectedItems.isEmpty()) {
        setSelected(true);
    }
    
    // Create context menu
    QMenu contextMenu;
    
    // Check if multiple nodes are selected
    QList<NodeBase*> selectedNodes;
    for (QGraphicsItem* item : selectedItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        if (node) {
            selectedNodes.append(node);
        }
    }
    
    bool multipleSelected = selectedNodes.size() > 1;
    NodeGraphicsScene* nodeScene = dynamic_cast<NodeGraphicsScene*>(scene());
    bool inOverlay = (nodeScene && nodeScene->overlayMode() != OverlayMode::Normal);
    
    // Multi-selection alignment and organization
    if (multipleSelected && nodeScene) {
        QMenu* alignMenu = contextMenu.addMenu("Align");
        QAction* aLeft = alignMenu->addAction("Align Left");
        QAction* aRight = alignMenu->addAction("Align Right");
        QAction* aTop = alignMenu->addAction("Align Top");
        QAction* aBottom = alignMenu->addAction("Align Bottom");
        alignMenu->addSeparator();
        QAction* aCenterH = alignMenu->addAction("Align Centers Horizontally");
        QAction* aCenterV = alignMenu->addAction("Align Centers Vertically");

        connect(aLeft, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
        });
        connect(aRight, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Right);
        });
        connect(aTop, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
        });
        connect(aBottom, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::Bottom);
        });
        connect(aCenterH, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterHorizontal);
        });
        connect(aCenterV, &QAction::triggered, this, [nodeScene]() {
            nodeScene->alignSelectedNodes(NodeGraphicsScene::AlignType::CenterVertical);
        });

        if (selectedNodes.size() >= 3) {
            QMenu* distMenu = contextMenu.addMenu("Distribute");
            QAction* dH = distMenu->addAction("Distribute Horizontally");
            QAction* dV = distMenu->addAction("Distribute Vertically");
            connect(dH, &QAction::triggered, this, [nodeScene]() {
                nodeScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
            });
            connect(dV, &QAction::triggered, this, [nodeScene]() {
                nodeScene->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
            });
        }

        QAction* snapAction = contextMenu.addAction("Snap Selection to Grid");
        connect(snapAction, &QAction::triggered, this, [nodeScene]() {
            nodeScene->snapSelectedNodesToGrid();
        });
        contextMenu.addSeparator();
    }

    // Quick-switch menus for operator blocks (disabled in overlay modes)
    if (!inOverlay && !multipleSelected && isBooleanGate()) {
        QMenu* opMenu = contextMenu.addMenu("Operation");
        QString curType = m_nodeType.toUpper();
        struct GateOption { QString type; QString label; };
        QList<GateOption> options = {
            {"AND", "AND Gate"},
            {"OR", "OR Gate"},
            {"XOR", "XOR Gate"},
            {"NAND", "NAND Gate"},
            {"NOR", "NOR Gate"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type) a->setChecked(true);
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }

        QMenu* inMenu = contextMenu.addMenu("Inputs");
        int curCount = gateInputCount();
        const QList<int> countOptions = {2, 3, 4, 5, 6, 7, 8, 12, 16};
        for (int c : countOptions) {
            QAction* ca = inMenu->addAction(QString("%1 Inputs").arg(c));
            ca->setCheckable(true);
            if (curCount == c) ca->setChecked(true);
            connect(ca, &QAction::triggered, this, [this, c]() {
                setGateInputCount(c);
            });
        }
        contextMenu.addSeparator();
    } else if (!inOverlay && !multipleSelected && isArithmeticOp()) {
        QMenu* opMenu = contextMenu.addMenu("Operation");
        QString curType = m_nodeType.toUpper();
        struct MathOption { QString type; QString label; };
        QList<MathOption> options = {
            {"ADD", "Add (+)"},
            {"SUBTRACT", "Subtract (-)"},
            {"MULTIPLY", "Multiply (*)"},
            {"DIVIDE", "Divide (/)"},
            {"MIN", "Minimum"},
            {"MAX", "Maximum"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type || (curType == "SUB" && opt.type == "SUBTRACT") || (curType == "MUL" && opt.type == "MULTIPLY") || (curType == "DIV" && opt.type == "DIVIDE")) {
                a->setChecked(true);
            }
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }

        QMenu* dtMenu = contextMenu.addMenu("Data Type");
        DataType curDt = arithmeticDataType();
        QAction* floatAct = dtMenu->addAction("Float");
        floatAct->setCheckable(true);
        if (curDt == DataType::Float) floatAct->setChecked(true);
        connect(floatAct, &QAction::triggered, this, [this]() {
            setArithmeticDataType(DataType::Float);
        });

        QAction* intAct = dtMenu->addAction("Integer");
        intAct->setCheckable(true);
        if (curDt == DataType::Integer) intAct->setChecked(true);
        connect(intAct, &QAction::triggered, this, [this]() {
            setArithmeticDataType(DataType::Integer);
        });

        contextMenu.addSeparator();
    } else if (!inOverlay && !multipleSelected && isComparator()) {
        QMenu* opMenu = contextMenu.addMenu("Comparison");
        QString curType = m_nodeType.toUpper();
        struct CmpOption { QString type; QString label; };
        QList<CmpOption> options = {
            {"CMP_GT", "> (Greater Than)"},
            {"CMP_LT", "< (Less Than)"},
            {"CMP_GE", ">= (Greater Equal)"},
            {"CMP_LE", "<= (Less Equal)"},
            {"CMP_EQ", "== (Equal)"},
            {"CMP_NE", "!= (Not Equal)"}
        };
        for (const auto& opt : options) {
            QAction* a = opMenu->addAction(opt.label);
            a->setCheckable(true);
            if (curType == opt.type) a->setChecked(true);
            connect(a, &QAction::triggered, this, [this, opt]() {
                switchOperation(opt.type);
            });
        }
        contextMenu.addSeparator();
    }

    // Add menu actions
    QAction* copyAction = contextMenu.addAction("Copy");
    QAction* cutAction = contextMenu.addAction("Cut");
    if (inOverlay) cutAction->setEnabled(false);
    contextMenu.addSeparator();
    
    // Create Module action - available for both single and multiple selections
    QAction* createModuleAction = contextMenu.addAction("Create Module");
    if (inOverlay) createModuleAction->setEnabled(false);
    connect(createModuleAction, &QAction::triggered, this, [this]() {
        // Emit signal to create module from selection
        emit createModuleRequested();
    });

    QAction* createRegionAction = contextMenu.addAction("Create Region...");
    if (inOverlay) createRegionAction->setEnabled(false);
    connect(createRegionAction, &QAction::triggered, this, [this]() {
        emit createRegionRequested();
    });
    contextMenu.addSeparator();

    // SER & Event Recorder quick-toggles
    bool isBoolReg = (m_nodeType.compare("BoolRegister", Qt::CaseInsensitive) == 0);
    bool isPort = (m_nodeType.compare("PortInput", Qt::CaseInsensitive) == 0) ||
                  (m_nodeType.compare("PortOutput", Qt::CaseInsensitive) == 0);
    bool isPortBool = false;
    if (isPort) {
        if (!m_outputPins.isEmpty() && m_outputPins.first()->dataType() == DataType::Boolean) isPortBool = true;
        if (!m_inputPins.isEmpty() && m_inputPins.first()->dataType() == DataType::Boolean) isPortBool = true;
    }
    bool isDigitalIO = (m_nodeType.compare("DigitalOutput", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("Output", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("DigitalInput", Qt::CaseInsensitive) == 0) ||
                       (m_nodeType.compare("Input", Qt::CaseInsensitive) == 0) ||
                       isPortBool;
    bool isRegister = isBoolReg ||
                      (m_nodeType.compare("IntRegister", Qt::CaseInsensitive) == 0) ||
                      (m_nodeType.compare("FloatRegister", Qt::CaseInsensitive) == 0) ||
                      (m_nodeType.compare("ComplexRegister", Qt::CaseInsensitive) == 0);

    if (isBoolReg || isDigitalIO) {
        QAction* serAction = contextMenu.addAction("SER: Monitored Channel");
        serAction->setCheckable(true);
        serAction->setChecked(isSerEnabled());
        connect(serAction, &QAction::toggled, this, [this](bool checked) {
            setSerEnabled(checked);
        });
    }

    if (isRegister) {
        QAction* recAction = contextMenu.addAction("Event Recorder: Monitored Channel");
        recAction->setCheckable(true);
        recAction->setChecked(isEventRecEnabled());
        connect(recAction, &QAction::toggled, this, [this](bool checked) {
            setEventRecEnabled(checked);
        });
    }
    contextMenu.addSeparator();
    
    QAction* deleteAction = contextMenu.addAction("Delete");
    if (inOverlay) deleteAction->setEnabled(false);
    contextMenu.addSeparator();
    QAction* propertiesAction = contextMenu.addAction("Properties");
    
    // Connect actions
    connect(copyAction, &QAction::triggered, this, [this]() {
        emit copyRequested();
    });
    
    connect(cutAction, &QAction::triggered, this, [this]() {
        emit cutRequested();
    });
    
    connect(deleteAction, &QAction::triggered, this, [this]() {
        emit deleteRequested();
    });
    
    connect(propertiesAction, &QAction::triggered, this, [this]() {
        emit propertiesRequested();
    });
    
    // Documentation & Help Action
    contextMenu.addSeparator();
    QAction* helpAction = contextMenu.addAction(QString("Help on %1... (F1)").arg(m_title));
    helpAction->setIcon(QIcon::fromTheme("help-browser"));
    connect(helpAction, &QAction::triggered, this, [this]() {
        HelpManager::openElementDoc(m_nodeType);
    });

    // Show context menu
    contextMenu.exec(event->screenPos());
    
    event->accept();
}

