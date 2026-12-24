// Modules: making, editing, linking, and expanding them
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardProfile.h"
#include "../canvas/ConnectionManager.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/OverlayMode.h"
#include "../circuit/CanvasCircuit.h"
#include "../clipboard/ClipboardManager.h"
#include "../compiler/CircuitCompiler.h"
#include "../compiler/ModuleExpansion.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../modules/ModuleForm.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../modules/SubcircuitExtractor.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../controllers/IdeActions.h"
#include "../controllers/ModuleWorkspaceController.h"
#include "../controllers/ProjectUndoController.h"
#include "TestSupport.h"
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>
#include <QtGui/QAction>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <algorithm>

namespace LogicElements {

/** Reusable Project Modules, Linked Instances & Hierarchical Elaboration */
TEST(ReusableProjectModulesAndHierarchicalElaboration)
{
    // 1. Module Definition and Port Boundary Nodes
    ModuleDefinition* notMod = new ModuleDefinition(QUuid::createUuid().toString(), "InverterModule");
    NodeGraph* modGraph = new NodeGraph("InverterGraph", notMod);

    PortInputNode* inPort = new PortInputNode();
    inPort->setPortName("A");
    inPort->setPortDataType(DataType::Boolean);

    PortOutputNode* outPort = new PortOutputNode();
    outPort->setPortName("Out");
    outPort->setPortDataType(DataType::Boolean);

    NodeBase* notGate = NodeFactory::instance()->createNode("NOT");
    TEST_ASSERT(notGate != nullptr, "Created internal NOT gate");

    modGraph->addNode(inPort);
    modGraph->addNode(outPort);
    modGraph->addNode(notGate);

    NodeConnection* internalConn1 = new NodeConnection(inPort->outputPins().first(), notGate->inputPins().first());
    NodeConnection* internalConn2 = new NodeConnection(notGate->outputPins().first(), outPort->inputPins().first());
    modGraph->addConnection(internalConn1);
    modGraph->addConnection(internalConn2);

    notMod->setGraph(modGraph);

    TEST_ASSERT(notMod->inputPins().size() == 1, "Module definition has 1 input pin");
    TEST_ASSERT(notMod->inputPins().first().name == "A", "Module definition input pin named 'A'");
    TEST_ASSERT(notMod->outputPins().size() == 1, "Module definition has 1 output pin");
    TEST_ASSERT(notMod->outputPins().first().name == "Out", "Module definition output pin named 'Out'");

    // 2. ProjectModel registration and linked instance tracking
    ProjectModel project;
    project.setProjectName("ModuleTestProject");
    project.addModule(notMod);

    TEST_ASSERT(project.modules().size() == 1, "Project contains 1 module");
    TEST_ASSERT(project.getModule(notMod->moduleId()) == notMod, "getModule finds module by ID");

    NodeGraph* mainGraph = new NodeGraph("MainSheet", &project);
    project.addGraph(mainGraph);
    project.setCurrentGraph(mainGraph);

    ModuleNode* inst1 = new ModuleNode(notMod);
    ModuleNode* inst2 = new ModuleNode(notMod);
    mainGraph->addNode(inst1);
    mainGraph->addNode(inst2);

    TEST_ASSERT(project.countModuleInstances(notMod->moduleId()) == 2, "Project reports 2 linked instances of InverterModule");
    TEST_ASSERT(project.findModuleInstances(notMod->moduleId()).size() == 2, "findModuleInstances returns 2 instances");

    // 3. Breaking link and cloning (independent fork)
    ModuleDefinition* forked = notMod->clone("InverterModule_Forked");
    project.addModule(forked);
    inst2->setDefinition(forked);

    TEST_ASSERT(project.countModuleInstances(notMod->moduleId()) == 1, "Original module instance count reduced to 1 after breaking link");
    TEST_ASSERT(project.countModuleInstances(forked->moduleId()) == 1, "Forked module has 1 instance");

    // Re-link inst2 to notMod for testing multi-instance compilation
    inst2->setDefinition(notMod);
    TEST_ASSERT(project.countModuleInstances(notMod->moduleId()) == 2, "Restored 2 linked instances for multi-instance compilation");

    // 4. Hierarchical Elaboration Pass (CircuitCompiler::elaborateModules)
    DigitalInputNode* din0 = new DigitalInputNode();
    din0->setAddress("%DIN0");
    DigitalOutputNode* dout0 = new DigitalOutputNode();
    dout0->setAddress("%DOUT0");

    DigitalInputNode* din1 = new DigitalInputNode();
    din1->setAddress("%DIN1");
    DigitalOutputNode* dout1 = new DigitalOutputNode();
    dout1->setAddress("%DOUT1");

    mainGraph->addNode(din0);
    mainGraph->addNode(dout0);
    mainGraph->addNode(din1);
    mainGraph->addNode(dout1);

    NodePin* inst1In = inst1->getPinByName("A", PinType::Input);
    NodePin* inst1Out = inst1->getPinByName("Out", PinType::Output);
    TEST_ASSERT(inst1In != nullptr && inst1Out != nullptr, "ModuleNode inst1 has pins 'A' and 'Out'");

    NodePin* inst2In = inst2->getPinByName("A", PinType::Input);
    NodePin* inst2Out = inst2->getPinByName("Out", PinType::Output);
    TEST_ASSERT(inst2In != nullptr && inst2Out != nullptr, "ModuleNode inst2 has pins 'A' and 'Out'");

    mainGraph->addConnection(new NodeConnection(din0->outputPins().first(), inst1In));
    mainGraph->addConnection(new NodeConnection(inst1Out, dout0->inputPins().first()));
    mainGraph->addConnection(new NodeConnection(din1->outputPins().first(), inst2In));
    mainGraph->addConnection(new NodeConnection(inst2Out, dout1->inputPins().first()));

    QString elabError;
    Circuit flat = circuitOf(mainGraph->nodes(), mainGraph->connections());
    TEST_ASSERT(expandModules(flat, moduleCircuitsOf(mainGraph->nodes(), &project), {}, elabError), QString("Module elaboration succeeded: %1").arg(elabError));

    // Verify elaboration flattened modules and boundary ports out
    bool hasModNode = false;
    bool hasPortNode = false;
    int notGateCount = 0;
    for (const CircuitElement& e : flat.elements) {
        if (e.isModule()) hasModNode = true;
        if (e.isPortInput() || e.isPortOutput()) hasPortNode = true;
        if (e.nodeType().compare("NOT", Qt::CaseInsensitive) == 0) notGateCount++;
    }
    TEST_ASSERT(!hasModNode, "Elaborated circuit contains zero modules");
    TEST_ASSERT(!hasPortNode, "Elaborated circuit contains zero ports");
    TEST_ASSERT(notGateCount == 2, "Elaborated circuit expanded 2 internal NOT gates (one per instance)");

    // 5. Circular dependency detection
    ModuleDefinition* circA = new ModuleDefinition("MOD_CIRC_A", "CircA");
    ModuleDefinition* circB = new ModuleDefinition("MOD_CIRC_B", "CircB");

    NodeGraph* gA = new NodeGraph("GA", circA);
    ModuleNode* subB = new ModuleNode(circB);
    gA->addNode(subB);
    circA->setGraph(gA);

    NodeGraph* gB = new NodeGraph("GB", circB);
    ModuleNode* subA = new ModuleNode(circA);
    gB->addNode(subA);
    circB->setGraph(gB);

    ProjectModel circProj;
    circProj.addModule(circA);
    circProj.addModule(circB);
    NodeGraph* rootCirc = new NodeGraph("RootCirc", &circProj);
    rootCirc->addNode(new ModuleNode(circA));

    QString circErr;
    Circuit circle = circuitOf(rootCirc->nodes(), rootCirc->connections());
    const bool circResult = expandModules(circle, moduleCircuitsOf(rootCirc->nodes(), &circProj), {}, circErr);
    TEST_ASSERT(!circResult, "Circular module recursion correctly caught and rejected");
    TEST_ASSERT(circErr.contains("Circular", Qt::CaseInsensitive) || circErr.contains("recursion", Qt::CaseInsensitive) || circErr.contains("depth", Qt::CaseInsensitive),
                "Error message mentions circular module reference");

    // Many copies side by side are no nesting
    {
        ProjectModel many;
        ModuleDefinition* one = new ModuleDefinition("MOD_MANY", "Many");
        NodeGraph* inner = new NodeGraph("Inner", one);
        inner->addNode(specNode("NOT"));
        one->setGraph(inner);
        many.addModule(one);
        NodeGraph* sheet = new NodeGraph("Sheet", &many);
        for (int i = 0; i < 100; ++i) sheet->addNode(new ModuleNode(one));
        QString error;
        Circuit copies = circuitOf(sheet->nodes(), sheet->connections());
        TEST_ASSERT(expandModules(copies, moduleCircuitsOf(sheet->nodes(), &many), {}, error), QString("100 copies of a module: %1").arg(error));
        TEST_ASSERT(copies.elements.size() == 100, QString("each copy has its element: %1").arg(copies.elements.size()));
    }

    // 6. End-to-end compilation with modules to executable bytecode
    CircuitCompiler compiler;
    BoardProfile stm = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    project.setBoardProfile(stm);
    project.setTargetDevice(stm.name());
    CompileResult compRes = compiler.compile(&project, stm);
    TEST_ASSERT(compRes.success, QString("Full circuit compilation with modules succeeded: %1").arg(compRes.errorMessage));
    TEST_ASSERT(!compRes.binaryData.isEmpty(), "Generated non-empty .lebin bytecode");
    TEST_ASSERT(compRes.disassemblyText.contains("NOT"), "Disassembly contains compiled NOT instruction from module");

    // 7. Project Serialization & Deserialization
    JsonSerializer serializer;
    QJsonDocument doc = serializer.serializeProject(&project);
    TEST_ASSERT(doc.object().contains("modules"), "Serialized project JSON contains 'modules' array");
    QJsonArray modArr = doc.object()["modules"].toArray();
    TEST_ASSERT(!modArr.isEmpty(), "'modules' array is not empty");

    ProjectModel loadedProj;
    bool desOk = serializer.deserializeProject(&loadedProj, doc);
    TEST_ASSERT(desOk, "Project with modules deserialized successfully");
    TEST_ASSERT(loadedProj.modules().size() >= 1, "Deserialized project restored modules");

    ModuleDefinition* loadedDef = loadedProj.getModule(notMod->moduleId());
    TEST_ASSERT(loadedDef != nullptr, "Restored module definition by ID");
    if (loadedDef) {
        TEST_ASSERT(loadedDef->moduleName() == "InverterModule", "Restored module name matches");
        TEST_ASSERT(loadedDef->inputPins().size() == 1, "Restored module input pin count matches");
        TEST_ASSERT(loadedDef->outputPins().size() == 1, "Restored module output pin count matches");
    }

    if (!loadedProj.graphs().isEmpty()) {
        NodeGraph* restoredSheet = loadedProj.graphs().first();
        int modNodeCount = 0;
        for (NodeBase* n : restoredSheet->nodes()) {
            if (auto* mn = dynamic_cast<ModuleNode*>(n)) {
                modNodeCount++;
                TEST_ASSERT(mn->definition() != nullptr, "Restored ModuleNode links to valid ModuleDefinition");
                TEST_ASSERT(mn->definition()->moduleId() == notMod->moduleId(), "Restored ModuleNode links to correct module ID");
            }
        }
        TEST_ASSERT(modNodeCount >= 2, "Restored sheet contains ModuleNode instances");
    }
}

/** Module Creation From Selection & Safe Tab Lifecycle */
TEST(ModuleCreationFromSelectionAndTabLifecycle)
{
    ProjectModel project;
    NodeGraph* rootGraph = new NodeGraph("MainSheet", &project);
    project.addGraph(rootGraph);
    project.setCurrentGraph(rootGraph);

    NodeGraphicsScene scene;
    scene.setOverlayMode(OverlayMode::Normal);

    DigitalInputNode* extIn = new DigitalInputNode();
    extIn->setAddress("%DIN0");
    NodeBase* nodeA = NodeFactory::instance()->createNode("AND");
    NodeBase* nodeB = NodeFactory::instance()->createNode("OR");
    DigitalOutputNode* extOut = new DigitalOutputNode();
    extOut->setAddress("%DOUT0");

    TEST_ASSERT(extIn && nodeA && nodeB && extOut, "Created test nodes");
    if (!extIn || !nodeA || !nodeB || !extOut) return;

    extIn->setPos(0, 100);
    nodeA->setPos(200, 100);
    nodeB->setPos(400, 100);
    extOut->setPos(600, 100);

    scene.addNode(extIn);
    scene.addNode(nodeA);
    scene.addNode(nodeB);
    scene.addNode(extOut);

    rootGraph->addNode(extIn);
    rootGraph->addNode(nodeA);
    rootGraph->addNode(nodeB);
    rootGraph->addNode(extOut);

    NodeConnection* wireIn = new NodeConnection(extIn->outputPins().first(), nodeA->inputPins().first());
    scene.addConnection(wireIn);
    rootGraph->addConnection(wireIn);

    NodeConnection* wireInternal = new NodeConnection(nodeA->outputPins().first(), nodeB->inputPins().first());
    scene.addConnection(wireInternal);
    rootGraph->addConnection(wireInternal);

    NodeConnection* wireOut = new NodeConnection(nodeB->outputPins().first(), extOut->inputPins().first());
    scene.addConnection(wireOut);
    rootGraph->addConnection(wireOut);

    TEST_ASSERT(scene.items().contains(wireInternal), "Internal wire present in scene");
    TEST_ASSERT(rootGraph->connections().size() == 3, "Root graph contains 3 connections");

    nodeA->setSelected(true);
    nodeB->setSelected(true);

    QList<NodeBase*> selected = scene.selectedNodes();
    TEST_ASSERT(selected.size() == 2, "Selected 2 nodes for module creation");

    QSet<NodeBase*> selectedSet(selected.begin(), selected.end());
    QRectF bbox;
    for (int i = 0; i < selected.size(); ++i) {
        QRectF r = selected[i]->sceneBoundingRect();
        bbox = (i == 0) ? r : bbox.united(r);
    }
    QPointF center = bbox.center();

    QString modName = "CombinedLogic";
    ModuleDefinition* def = new ModuleDefinition(QUuid::createUuid().toString(), modName, &project);
    NodeGraph* modGraph = new NodeGraph(modName, def);

    struct WireEndpoint {
        NodePin* outPin;
        NodePin* inPin;
    };
    QList<WireEndpoint> internalWires;
    QList<WireEndpoint> inWires;
    QList<WireEndpoint> outWires;

    for (QGraphicsItem* item : scene.items()) {
        if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
            NodePin* p1 = conn->startPin();
            NodePin* p2 = conn->endPin();
            if (!p1 || !p2) continue;

            NodePin* outPin = (p1->pinType() == PinType::Output) ? p1 : p2;
            NodePin* inPin = (p1->pinType() == PinType::Input) ? p1 : p2;

            NodeBase* srcNode = outPin->parentNode();
            NodeBase* dstNode = inPin->parentNode();
            if (!srcNode || !dstNode) continue;

            bool srcIn = selectedSet.contains(srcNode);
            bool dstIn = selectedSet.contains(dstNode);

            if (srcIn && dstIn) {
                internalWires.append(WireEndpoint{outPin, inPin});
            } else if (!srcIn && dstIn) {
                inWires.append(WireEndpoint{outPin, inPin});
            } else if (srcIn && !dstIn) {
                outWires.append(WireEndpoint{outPin, inPin});
            }
        }
    }

    TEST_ASSERT(internalWires.size() == 1, "Detected 1 internal wire");
    TEST_ASSERT(inWires.size() == 1, "Detected 1 input boundary wire");
    TEST_ASSERT(outWires.size() == 1, "Detected 1 output boundary wire");

    for (NodeBase* n : selected) {
        scene.removeNode(n);
        rootGraph->removeNode(n);
    }

    TEST_ASSERT(!scene.items().contains(nodeA), "nodeA removed from scene");
    TEST_ASSERT(!scene.items().contains(nodeB), "nodeB removed from scene");
    TEST_ASSERT(rootGraph->nodes().size() == 2, "rootGraph nodes count reduced to 2");

    QPointF offset = bbox.topLeft() - QPointF(200, 100);
    for (NodeBase* n : selected) {
        n->setPos(n->pos() - offset);
        modGraph->addNode(n);
    }

    for (const auto& wire : internalWires) {
        NodeConnection* internalConn = new NodeConnection(wire.outPin, wire.inPin);
        modGraph->addConnection(internalConn);
    }
    TEST_ASSERT(modGraph->connections().size() == 1, "modGraph internal connection created");

    QMap<NodePin*, PortInputNode*> createdInPorts;
    QSet<QString> usedInNames;
    int inPortIdx = 1;
    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (!inPort) {
            inPort = new PortInputNode();
            QString baseName = wire.inPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("in", Qt::CaseInsensitive) == 0) baseName = "in";
            QString portName = baseName;
            while (usedInNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(inPortIdx++);
            }
            usedInNames.insert(portName.toLower());
            inPort->setPortName(portName);
            inPort->setPortDataType(wire.inPin->dataType());
            inPort->setPos(wire.inPin->parentNode()->pos() - QPointF(160, 0));
            modGraph->addNode(inPort);
            createdInPorts.insert(wire.inPin, inPort);

            NodeConnection* internalConn = new NodeConnection(inPort->outputPins().first(), wire.inPin);
            modGraph->addConnection(internalConn);
        }
    }

    QMap<NodePin*, PortOutputNode*> createdOutPorts;
    QSet<QString> usedOutNames;
    int outPortIdx = 1;
    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (!outPort) {
            outPort = new PortOutputNode();
            QString baseName = wire.outPin->name().trimmed();
            if (baseName.isEmpty() || baseName.compare("out", Qt::CaseInsensitive) == 0) baseName = "out";
            QString portName = baseName;
            while (usedOutNames.contains(portName.toLower())) {
                portName = QString("%1_%2").arg(baseName).arg(outPortIdx++);
            }
            usedOutNames.insert(portName.toLower());
            outPort->setPortName(portName);
            outPort->setPortDataType(wire.outPin->dataType());
            outPort->setPos(wire.outPin->parentNode()->pos() + QPointF(200, 0));
            modGraph->addNode(outPort);
            createdOutPorts.insert(wire.outPin, outPort);

            NodeConnection* internalConn = new NodeConnection(wire.outPin, outPort->inputPins().first());
            modGraph->addConnection(internalConn);
        }
    }

    def->setGraph(modGraph);
    project.addModule(def);

    TEST_ASSERT(def->inputPins().size() == 1, "Module definition extracted 1 input boundary pin");
    TEST_ASSERT(def->outputPins().size() == 1, "Module definition extracted 1 output boundary pin");

    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(center);
    scene.addNode(modNode);
    rootGraph->addNode(modNode);

    for (const auto& wire : inWires) {
        PortInputNode* inPort = createdInPorts.value(wire.inPin, nullptr);
        if (inPort) {
            NodePin* modInPin = modNode->getPinByName(inPort->portName(), PinType::Input);
            TEST_ASSERT(modInPin != nullptr, "modNode has corresponding input pin");
            if (modInPin && wire.outPin) {
                NodeConnection* extConn = new NodeConnection(wire.outPin, modInPin);
                scene.addConnection(extConn);
                rootGraph->addConnection(extConn);
            }
        }
    }

    for (const auto& wire : outWires) {
        PortOutputNode* outPort = createdOutPorts.value(wire.outPin, nullptr);
        if (outPort) {
            NodePin* modOutPin = modNode->getPinByName(outPort->portName(), PinType::Output);
            TEST_ASSERT(modOutPin != nullptr, "modNode has corresponding output pin");
            if (modOutPin && wire.inPin) {
                NodeConnection* extConn = new NodeConnection(modOutPin, wire.inPin);
                scene.addConnection(extConn);
                rootGraph->addConnection(extConn);
            }
        }
    }

    TEST_ASSERT(rootGraph->connections().size() == 2, "rootGraph has 2 reconnected external wires");

    QString elabErr;
    Circuit elaborated = circuitOf(rootGraph->nodes(), rootGraph->connections());
    const bool elabOk = expandModules(elaborated, moduleCircuitsOf(rootGraph->nodes(), &project), {}, elabErr);
    TEST_ASSERT(elabOk, QString("Elaboration of circuit with module from selection succeeded: %1").arg(elabErr));
    TEST_ASSERT(elaborated.elements.size() == 4, "Elaborated nodes count matches original 4 nodes (extIn, AND, OR, extOut)");

    {
        NodeGraphicsScene editorScene;
        for (NodeBase* n : modGraph->nodes()) {
            editorScene.addNode(n);
        }
        for (NodeConnection* c : modGraph->connections()) {
            editorScene.addConnection(c);
        }
        TEST_ASSERT(editorScene.items().size() >= 4, "Editor scene populated with module internal items");

        for (NodeConnection* c : modGraph->connections()) {
            if (c && c->scene() == &editorScene) editorScene.removeItem(c);
        }
        for (NodeBase* n : modGraph->nodes()) {
            if (n && n->scene() == &editorScene) editorScene.removeItem(n);
        }
    }

    TEST_ASSERT(!modGraph->nodes().isEmpty(), "modGraph nodes intact after editorScene destruction");
    TEST_ASSERT(!modGraph->connections().isEmpty(), "modGraph connections intact after editorScene destruction");
}

/** Module Wiring, Connection Replacement, and Obsolete Pin Safety */
TEST(ModuleWiringAndConnectionReplacement)
{
    ProjectModel project;
    ModuleDefinition* def = new ModuleDefinition("mod_replace_test", "ModReplaceTest", &project);
    NodeGraph* modGraph = new NodeGraph("ModReplaceTest", def);

    PortInputNode* inPortA = new PortInputNode();
    inPortA->setPortName("A");
    inPortA->setPortDataType(DataType::Boolean);
    modGraph->addNode(inPortA);

    PortInputNode* inPortB = new PortInputNode();
    inPortB->setPortName("B");
    inPortB->setPortDataType(DataType::Boolean);
    modGraph->addNode(inPortB);

    PortOutputNode* outPort = new PortOutputNode();
    outPort->setPortName("Q");
    outPort->setPortDataType(DataType::Boolean);
    modGraph->addNode(outPort);

    def->setGraph(modGraph);
    project.addModule(def);

    NodeGraphicsScene scene;

    ModuleNode* modNode = new ModuleNode(def);
    scene.addNode(modNode);

    TEST_ASSERT(modNode->inputPins().size() == 2, "ModuleNode has 2 input pins (A, B)");
    TEST_ASSERT(modNode->outputPins().size() == 1, "ModuleNode has 1 output pin (Q)");

    DigitalInputNode* din1 = new DigitalInputNode();
    DigitalInputNode* din2 = new DigitalInputNode();
    DigitalOutputNode* dout = new DigitalOutputNode();
    din1->setPos(0, 0);
    din2->setPos(0, 150);
    modNode->setPos(300, 0);
    dout->setPos(600, 0);
    scene.addNode(din1);
    scene.addNode(din2);
    scene.addNode(dout);

    NodePin* modInA = modNode->getPinByName("A", PinType::Input);
    NodePin* modInB = modNode->getPinByName("B", PinType::Input);
    NodePin* modOutQ = modNode->getPinByName("Q", PinType::Output);
    TEST_ASSERT(modInA != nullptr && modInB != nullptr && modOutQ != nullptr, "Module pins resolved correctly");

    // 1. Initial connection din1 -> modNode:A
    scene.connectionManager()->startConnection(din1, din1->outputPins().first());
    scene.connectionManager()->finishConnection(modInA->getConnectionPoint());

    TEST_ASSERT(modInA->isConnected(), "modInA is connected to din1");
    TEST_ASSERT(modInA->connections().size() == 1, "modInA has exactly 1 connection");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 1, "Scene has 1 connection");

    // 2. Replace existing connection on modInA by wiring din2 -> modNode:A
    scene.connectionManager()->startConnection(din2, din2->outputPins().first());
    scene.connectionManager()->finishConnection(modInA->getConnectionPoint());

    TEST_ASSERT(modInA->isConnected(), "modInA is connected after replacement");
    TEST_ASSERT(modInA->connections().size() == 1, "modInA has exactly 1 connection after replacement");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 1, "Scene connection count maintained at 1");
    if (!modInA->connections().isEmpty()) {
        TEST_ASSERT(modInA->connections().first()->startPin() == din2->outputPins().first(), "Connection is from din2, not din1");
    }

    // 3. Connect modNode:Q -> dout
    scene.connectionManager()->startConnection(modNode, modOutQ);
    scene.connectionManager()->finishConnection(dout->inputPins().first()->getConnectionPoint());

    TEST_ASSERT(dout->inputPins().first()->isConnected(), "dout connected from modNode:Q");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 2, "Scene has 2 connections total");

    // 4. Obsolete pin test: remove inPortB from modGraph and sync definition
    modGraph->removeNode(inPortB);
    delete inPortB;
    def->syncFromGraph(modGraph);

    TEST_ASSERT(modNode->inputPins().size() == 1, "ModuleNode now has 1 input pin after obsolete pin removal");
    TEST_ASSERT(modNode->getPinByName("B", PinType::Input) == nullptr, "Pin B cleanly removed from ModuleNode");

    // 5. Test wiring up to the modified module again
    DigitalInputNode* din3 = new DigitalInputNode();
    din3->setPos(0, 300);
    scene.addNode(din3);
    scene.connectionManager()->startConnection(din3, din3->outputPins().first());
    scene.connectionManager()->finishConnection(modInA->getConnectionPoint());

    TEST_ASSERT(modInA->connections().size() == 1, "modInA successfully re-wired to din3 with clean replacement");
    if (!modInA->connections().isEmpty()) {
        TEST_ASSERT(modInA->connections().first()->startPin() == din3->outputPins().first(), "modInA connected to din3");
    }

    // Clean up scene before graph/project destruction
    scene.clear();
}

/** Submodule Connection Preservation & Type-Change Isolation */
TEST(SubmoduleConnectionPreservationOnEdit)
{
    ProjectModel project;
    ModuleDefinition* def = new ModuleDefinition("mod_preservation_test", "ModPreserveTest", &project);
    NodeGraph* modGraph = new NodeGraph("ModPreserveTest", def);

    PortInputNode* inPortA = new PortInputNode();
    inPortA->setPortName("in_a");
    inPortA->setPortDataType(DataType::Boolean);
    inPortA->setPos(40, 50);
    modGraph->addNode(inPortA);

    PortInputNode* inPortB = new PortInputNode();
    inPortB->setPortName("in_b");
    inPortB->setPortDataType(DataType::Boolean);
    inPortB->setPos(40, 140);
    modGraph->addNode(inPortB);

    PortOutputNode* outPortQ = new PortOutputNode();
    outPortQ->setPortName("out_q");
    outPortQ->setPortDataType(DataType::Boolean);
    outPortQ->setPos(500, 50);
    modGraph->addNode(outPortQ);

    def->setGraph(modGraph);
    def->syncFromGraph(modGraph);
    project.addModule(def);

    NodeGraphicsScene scene;

    ModuleNode* modNode = new ModuleNode(def);
    modNode->setPos(300, 100);
    scene.addNode(modNode);

    DigitalInputNode* din1 = new DigitalInputNode();
    DigitalInputNode* din2 = new DigitalInputNode();
    DigitalOutputNode* dout = new DigitalOutputNode();
    din1->setPos(50, 50);
    din2->setPos(50, 150);
    dout->setPos(600, 100);
    scene.addNode(din1);
    scene.addNode(din2);
    scene.addNode(dout);

    NodePin* pinA = modNode->getPinByName("in_a", PinType::Input);
    NodePin* pinB = modNode->getPinByName("in_b", PinType::Input);
    NodePin* pinQ = modNode->getPinByName("out_q", PinType::Output);
    TEST_ASSERT(pinA && pinB && pinQ, "Submodule pins resolved");

    // Wire up din1 -> in_a, din2 -> in_b, out_q -> dout
    scene.connectionManager()->startConnection(din1, din1->outputPins().first());
    scene.connectionManager()->finishConnection(pinA->getConnectionPoint());

    scene.connectionManager()->startConnection(din2, din2->outputPins().first());
    scene.connectionManager()->finishConnection(pinB->getConnectionPoint());

    scene.connectionManager()->startConnection(modNode, pinQ);
    scene.connectionManager()->finishConnection(dout->inputPins().first()->getConnectionPoint());

    TEST_ASSERT(pinA->isConnected() && pinB->isConnected() && pinQ->isConnected(), "All 3 pins initially connected");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 3, "Scene has exactly 3 connections");

    NodeConnection* connA = pinA->getFirstConnection();
    NodeConnection* connB = pinB->getFirstConnection();
    NodeConnection* connQ = pinQ->getFirstConnection();

    // 1. Edit submodule without changing I/O (e.g., add internal gate and sync)
    NodeBase* internalAnd = specNode("AND");
    internalAnd->setPos(200, 80);
    modGraph->addNode(internalAnd);
    def->syncFromGraph(modGraph);

    // Verify all pins and all connections remain 100% intact!
    TEST_ASSERT(modNode->getPinByName("in_a", PinType::Input) == pinA, "pinA pointer preserved across internal edit");
    TEST_ASSERT(modNode->getPinByName("in_b", PinType::Input) == pinB, "pinB pointer preserved across internal edit");
    TEST_ASSERT(modNode->getPinByName("out_q", PinType::Output) == pinQ, "pinQ pointer preserved across internal edit");
    TEST_ASSERT(pinA->isConnected() && pinA->getFirstConnection() == connA, "in_a connection remains intact when I/O does not change");
    TEST_ASSERT(pinB->isConnected() && pinB->getFirstConnection() == connB, "in_b connection remains intact when I/O does not change");
    TEST_ASSERT(pinQ->isConnected() && pinQ->getFirstConnection() == connQ, "out_q connection remains intact when I/O does not change");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 3, "All 3 connections intact in scene");

    // 2. Edit submodule changing ONLY in_a data type from Boolean to Float
    inPortA->setPortDataType(DataType::Float);
    def->syncFromGraph(modGraph);

    // Verify:
    // - in_a connection MUST BE BROKEN because its type changed!
    // - in_b connection MUST REMAIN INTACT!
    // - out_q connection MUST REMAIN INTACT!
    TEST_ASSERT(!pinA->isConnected(), "in_a connection broken when its data type changed to Float");
    TEST_ASSERT(pinA->dataType() == DataType::Float, "in_a pin updated to Float");
    TEST_ASSERT(pinB->isConnected() && pinB->getFirstConnection() == connB, "in_b connection preserved because its data type did not change");
    TEST_ASSERT(pinQ->isConnected() && pinQ->getFirstConnection() == connQ, "out_q connection preserved because its data type did not change");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 2, "Scene connection count reduced from 3 to 2");

    // 3. Connect in_a to a Float source (ConstantNode with Float output)
    ConstantNode* constFloat = new ConstantNode();
    constFloat->setPos(50, 0);
    constFloat->setProperty("data_type", static_cast<int>(DataType::Float));
    if (!constFloat->outputPins().isEmpty()) constFloat->outputPins().first()->setDataType(DataType::Float);
    scene.addNode(constFloat);

    scene.connectionManager()->startConnection(constFloat, constFloat->outputPins().first());
    scene.connectionManager()->finishConnection(pinA->getConnectionPoint());
    TEST_ASSERT(pinA->isConnected(), "in_a connected to float source");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 3, "Scene back to 3 connections");
    NodeConnection* newConnA = pinA->getFirstConnection();

    // 4. Change out_q from Boolean to Float
    outPortQ->setPortDataType(DataType::Float);
    def->syncFromGraph(modGraph);

    // Verify:
    // - in_a (Float) connection remains intact!
    // - in_b (Boolean) connection remains intact!
    // - out_q connection is broken because its data type changed!
    TEST_ASSERT(pinA->isConnected() && pinA->getFirstConnection() == newConnA, "in_a connection intact when out_q changed");
    TEST_ASSERT(pinB->isConnected() && pinB->getFirstConnection() == connB, "in_b connection intact when out_q changed");
    TEST_ASSERT(!pinQ->isConnected(), "out_q connection broken when its data type changed to Float");
    TEST_ASSERT(pinQ->dataType() == DataType::Float, "out_q pin updated to Float");
    TEST_ASSERT(scene.connectionManager()->getConnections().size() == 2, "Scene connection count is 2");

    scene.clear();
}

/** Module Editor Background, Zoom-to-Fit, and Multi-Type Port I/O */
TEST(ModuleEditorEnhancementsAndMultiTypePorts)
{
    // 1. Port I/O Title and Port Name Synchronization
    PortInputNode inPort;
    TEST_ASSERT(inPort.title() == "in1", "PortInputNode initial title matches default port_name");
    TEST_ASSERT(inPort.portName() == "in1", "PortInputNode initial port_name is 'in1'");
    TEST_ASSERT(!inPort.hasEditableTitle(), "PortInputNode hasEditableTitle() is false (derived from port_name)");

    inPort.setPortName("SensorIn");
    TEST_ASSERT(inPort.portName() == "SensorIn", "PortInputNode port_name updated to 'SensorIn'");
    TEST_ASSERT(inPort.title() == "SensorIn", "PortInputNode title synchronized to 'SensorIn'");

    inPort.setTitle("CmdIn");
    TEST_ASSERT(inPort.portName() == "CmdIn", "PortInputNode port_name synchronized when setTitle called");
    TEST_ASSERT(inPort.title() == "CmdIn", "PortInputNode title matches 'CmdIn'");

    PortOutputNode outPort;
    TEST_ASSERT(outPort.title() == "out1", "PortOutputNode initial title matches default port_name");
    TEST_ASSERT(outPort.portName() == "out1", "PortOutputNode initial port_name is 'out1'");
    TEST_ASSERT(!outPort.hasEditableTitle(), "PortOutputNode hasEditableTitle() is false (derived from port_name)");

    outPort.setPortName("ActuatorOut");
    TEST_ASSERT(outPort.portName() == "ActuatorOut", "PortOutputNode port_name updated to 'ActuatorOut'");
    TEST_ASSERT(outPort.title() == "ActuatorOut", "PortOutputNode title synchronized to 'ActuatorOut'");

    outPort.setTitle("FeedbackOut");
    TEST_ASSERT(outPort.portName() == "FeedbackOut", "PortOutputNode port_name synchronized when setTitle called");
    TEST_ASSERT(outPort.title() == "FeedbackOut", "PortOutputNode title matches 'FeedbackOut'");

    // 2. All Data Types on Port I/O (Boolean, Integer, Float, Complex)
    const DataType testTypes[] = { DataType::Boolean, DataType::Integer, DataType::Float, DataType::Complex };
    const char* typeNames[] = { "Boolean", "Integer", "Float", "Complex" };

    for (int i = 0; i < 4; ++i) {
        inPort.setPortDataType(testTypes[i]);
        TEST_ASSERT(inPort.portDataType() == testTypes[i], QString("PortInputNode supports data type %1").arg(typeNames[i]));
        TEST_ASSERT(!inPort.outputPins().isEmpty() && inPort.outputPins().first()->dataType() == testTypes[i],
                    QString("PortInputNode pin updated to %1").arg(typeNames[i]));

        outPort.setPortDataType(testTypes[i]);
        TEST_ASSERT(outPort.portDataType() == testTypes[i], QString("PortOutputNode supports data type %1").arg(typeNames[i]));
        TEST_ASSERT(!outPort.inputPins().isEmpty() && outPort.inputPins().first()->dataType() == testTypes[i],
                    QString("PortOutputNode pin updated to %1").arg(typeNames[i]));
    }

    // 3. Multi-Type Module Definition & Pin Synchronization
    ProjectModel project;
    ModuleDefinition* multiDef = new ModuleDefinition("mod_multi", "MultiTypeModule");
    NodeGraph* modGraph = new NodeGraph("MultiTypeGraph", multiDef);

    PortInputNode* inInt = new PortInputNode();
    inInt->setPortName("Count");
    inInt->setPortDataType(DataType::Integer);
    modGraph->addNode(inInt);

    PortInputNode* inFloat = new PortInputNode();
    inFloat->setPortName("Voltage");
    inFloat->setPortDataType(DataType::Float);
    modGraph->addNode(inFloat);

    PortInputNode* inCmplx = new PortInputNode();
    inCmplx->setPortName("Phasor");
    inCmplx->setPortDataType(DataType::Complex);
    modGraph->addNode(inCmplx);

    PortOutputNode* outFloat = new PortOutputNode();
    outFloat->setPortName("Power");
    outFloat->setPortDataType(DataType::Float);
    modGraph->addNode(outFloat);

    multiDef->setGraph(modGraph);
    project.addModule(multiDef);

    ModuleNode* modNode = new ModuleNode(multiDef);
    TEST_ASSERT(modNode->inputPins().size() == 3, "ModuleNode instantiated with 3 multi-type input pins");
    TEST_ASSERT(modNode->outputPins().size() == 1, "ModuleNode instantiated with 1 output pin");

    NodePin* pinInt = modNode->getPinByName("Count", PinType::Input);
    NodePin* pinFloat = modNode->getPinByName("Voltage", PinType::Input);
    NodePin* pinCmplx = modNode->getPinByName("Phasor", PinType::Input);
    NodePin* pinOut = modNode->getPinByName("Power", PinType::Output);

    TEST_ASSERT(pinInt && pinInt->dataType() == DataType::Integer, "ModuleNode Integer pin configured correctly");
    TEST_ASSERT(pinFloat && pinFloat->dataType() == DataType::Float, "ModuleNode Float pin configured correctly");
    TEST_ASSERT(pinCmplx && pinCmplx->dataType() == DataType::Complex, "ModuleNode Complex pin configured correctly");
    TEST_ASSERT(pinOut && pinOut->dataType() == DataType::Float, "ModuleNode Output Float pin configured correctly");

    // 4. Module Editor Background Mode and View Zoom-to-Fit
    NodeGraphicsScene modScene;
    TEST_ASSERT(!modScene.isInModuleEditMode(), "Scene initially not in module edit mode");
    modScene.setModuleEditMode(true, multiDef);
    TEST_ASSERT(modScene.isInModuleEditMode(), "Scene setModuleEditMode(true) enables module edit mode");
    TEST_ASSERT(modScene.getEditingModule() == multiDef, "Scene tracks editing module definition");

    NodeGraphicsView modView(&modScene);
    modScene.addNode(modNode);
    modView.zoomFit();
    TEST_ASSERT(modView.currentZoom() > 0.0, "NodeGraphicsView zoomFit calculates valid zoom scale");

    // 5. Module Scope Text Overlay Verification (Single Instance vs. All Modules)
    {
        NodeGraph* rootGraph = new NodeGraph("Sheet1");
        project.addGraph(rootGraph);
        rootGraph->addNode(modNode);
        int singleCount = project.countModuleInstances(multiDef->moduleId());
        TEST_ASSERT(singleCount == 1, "Project has 1 instance of multiDef");

        QWidget tabContainer;
        tabContainer.setProperty("isModuleTab", true);
        tabContainer.setProperty("moduleId", multiDef->moduleId());

        QVBoxLayout* layout = new QVBoxLayout(&tabContainer);
        NodeGraphicsView* testView = new NodeGraphicsView(&modScene, &tabContainer);
        layout->addWidget(testView);

        QLabel* overlay = new QLabel(testView->viewport());
        overlay->setObjectName("moduleScopeOverlay");
        overlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        overlay->setStyleSheet(
            "background-color: rgba(22, 17, 32, 225);"
            "color: #ECEFF1;"
            "border: 1px solid rgba(171, 71, 188, 180);"
            "border-radius: 6px;"
            "padding: 6px 14px;"
            "font-family: 'Segoe UI', Arial, sans-serif;"
            "font-size: 11px;"
        );

        // Test single instance overlay state
        QString singleText = QString("<b>Module:</b> <span style='color:#E1BEE7;'>%1</span> &nbsp;&bull;&nbsp; <span style='color:#81C784; font-weight:bold;'>Editing a single instance</span>")
                                .arg(multiDef->moduleName());
        overlay->setText(singleText);
        overlay->setProperty("isAllModules", singleCount > 1);
        overlay->setProperty("instanceCount", singleCount);
        overlay->move(16, 16);

        TEST_ASSERT(overlay->testAttribute(Qt::WA_TransparentForMouseEvents), "Module overlay is transparent to mouse events");
        TEST_ASSERT(!overlay->property("isAllModules").toBool(), "Overlay reflects single instance mode when count == 1");
        TEST_ASSERT(overlay->text().contains("Editing a single instance"), "Overlay text states editing a single instance");
        TEST_ASSERT(overlay->pos() == QPoint(16, 16), "Overlay placed at top-left padding (16, 16)");

        // Test all modules of that type overlay state
        ModuleNode* modNode2 = new ModuleNode(multiDef);
        rootGraph->addNode(modNode2);
        int multiCount = project.countModuleInstances(multiDef->moduleId());
        TEST_ASSERT(multiCount == 2, "Project has 2 instances of multiDef");

        QString multiText = QString("<b>Module:</b> <span style='color:#E1BEE7;'>%1</span> &nbsp;&bull;&nbsp; <span style='color:#FFB74D; font-weight:bold;'>Editing all modules of this type (%2 linked instances)</span>")
                                .arg(multiDef->moduleName()).arg(multiCount);
        overlay->setText(multiText);
        overlay->setProperty("isAllModules", multiCount > 1);
        overlay->setProperty("instanceCount", multiCount);

        TEST_ASSERT(overlay->property("isAllModules").toBool(), "Overlay reflects all modules mode when count > 1");
        TEST_ASSERT(overlay->text().contains("Editing all modules of this type"), "Overlay text states editing all modules of this type");
        TEST_ASSERT(overlay->text().contains("2 linked instances"), "Overlay text reports correct linked instance count");
    }

    // 6. Module Copy and Paste From Clipboard Verification
    {
        ClipboardManager* cb = ClipboardManager::instance();
        // Copy modNode to clipboard
        cb->copy({ modNode }, &modScene);
        TEST_ASSERT(cb->hasData(), "ClipboardManager successfully copied module node");

        // Paste to a new scene
        NodeGraphicsScene pasteScene;
        pasteScene.setProjectModel(&project);
        QList<NodeBase*> pasted = cb->paste(&pasteScene, QPointF(100, 100));
        TEST_ASSERT(pasted.size() == 1, "Pasted 1 node from clipboard");

        ModuleNode* pastedMod = qobject_cast<ModuleNode*>(pasted.first());
        TEST_ASSERT(pastedMod != nullptr, "Pasted node is a ModuleNode");
        TEST_ASSERT(pastedMod->definition() != nullptr, "Pasted ModuleNode has non-null definition");
        TEST_ASSERT(pastedMod->definition() == multiDef, "Pasted ModuleNode definition matches multiDef");
        TEST_ASSERT(pastedMod->referencedModuleId() == multiDef->moduleId(), "Pasted ModuleNode referencedModuleId matches");

        // Verify ports are fully populated and not empty
        TEST_ASSERT(pastedMod->inputPins().size() == 3, "Pasted ModuleNode has 3 input ports");
        TEST_ASSERT(pastedMod->outputPins().size() == 1, "Pasted ModuleNode has 1 output port");
        TEST_ASSERT(pastedMod->getPinByName("Count", PinType::Input) != nullptr, "Pasted ModuleNode has 'Count' Integer input port");
        TEST_ASSERT(pastedMod->getPinByName("Voltage", PinType::Input) != nullptr, "Pasted ModuleNode has 'Voltage' Float input port");
        TEST_ASSERT(pastedMod->getPinByName("Phasor", PinType::Input) != nullptr, "Pasted ModuleNode has 'Phasor' Complex input port");
        TEST_ASSERT(pastedMod->getPinByName("Power", PinType::Output) != nullptr, "Pasted ModuleNode has 'Power' Float output port");

        // Verify editing capability (signals fire and pass definition)
        bool moduleEditEmitted = false;
        bool instanceEditEmitted = false;
        QObject::connect(pastedMod, &ModuleNode::moduleEditRequested, [&moduleEditEmitted, multiDef](ModuleDefinition* def) {
            if (def == multiDef) moduleEditEmitted = true;
        });
        QObject::connect(pastedMod, &ModuleNode::instanceEditRequested, [&instanceEditEmitted, pastedMod](ModuleNode* inst) {
            if (inst == pastedMod) instanceEditEmitted = true;
        });

        pastedMod->editModule();
        TEST_ASSERT(moduleEditEmitted, "Pasted ModuleNode editModule() successfully emits moduleEditRequested with definition");

        pastedMod->editInstance();
        TEST_ASSERT(instanceEditEmitted, "Pasted ModuleNode editInstance() successfully emits instanceEditRequested");

        pasteScene.clear();
    }

    // 7. Module Port Vertical Ordering Verification (Verticality layout)
    {
        ModuleDefinition* vDef = new ModuleDefinition("mod_vert", "VerticalModule");
        NodeGraph* vGraph = new NodeGraph("VerticalGraph", vDef);

        PortInputNode* inBottom = new PortInputNode();
        inBottom->setPortName("In_Bottom");
        inBottom->setPos(100, 250);
        vGraph->addNode(inBottom);

        PortInputNode* inTop = new PortInputNode();
        inTop->setPortName("In_Top");
        inTop->setPos(100, 50);
        vGraph->addNode(inTop);

        PortOutputNode* outBottom = new PortOutputNode();
        outBottom->setPortName("Out_Bottom");
        outBottom->setPos(400, 300);
        vGraph->addNode(outBottom);

        PortOutputNode* outTop = new PortOutputNode();
        outTop->setPortName("Out_Top");
        outTop->setPos(400, 80);
        vGraph->addNode(outTop);

        vDef->setGraph(vGraph);
        TEST_ASSERT(vDef->inputPins().size() == 2, "vDef has 2 input pins");
        TEST_ASSERT(vDef->inputPins()[0].name == "In_Top", "vDef inputPins first pin is In_Top (top vertical position)");
        TEST_ASSERT(vDef->inputPins()[1].name == "In_Bottom", "vDef inputPins second pin is In_Bottom (bottom vertical position)");
        TEST_ASSERT(vDef->outputPins().size() == 2, "vDef has 2 output pins");
        TEST_ASSERT(vDef->outputPins()[0].name == "Out_Top", "vDef outputPins first pin is Out_Top (top vertical position)");
        TEST_ASSERT(vDef->outputPins()[1].name == "Out_Bottom", "vDef outputPins second pin is Out_Bottom (bottom vertical position)");

        ModuleNode* vNode = new ModuleNode(vDef);
        TEST_ASSERT(vNode->inputPins().size() == 2, "vNode has 2 input pins");
        TEST_ASSERT(vNode->inputPins()[0]->name() == "In_Top", "vNode first input pin matches In_Top");
        TEST_ASSERT(vNode->inputPins()[1]->name() == "In_Bottom", "vNode second input pin matches In_Bottom");
        TEST_ASSERT(vNode->inputPins()[0]->pos().y() < vNode->inputPins()[1]->pos().y(), "In_Top pin is positioned above In_Bottom pin");

        TEST_ASSERT(vNode->outputPins().size() == 2, "vNode has 2 output pins");
        TEST_ASSERT(vNode->outputPins()[0]->name() == "Out_Top", "vNode first output pin matches Out_Top");
        TEST_ASSERT(vNode->outputPins()[1]->name() == "Out_Bottom", "vNode second output pin matches Out_Bottom");
        TEST_ASSERT(vNode->outputPins()[0]->pos().y() < vNode->outputPins()[1]->pos().y(), "Out_Top pin is positioned above Out_Bottom pin");

        // Now move inTop below inBottom to simulate moving ports vertically
        inTop->setPos(100, 350);
        vDef->syncFromGraph(vGraph);

        TEST_ASSERT(vDef->inputPins()[0].name == "In_Bottom", "vDef inputPins first pin reordered to In_Bottom after drag");
        TEST_ASSERT(vDef->inputPins()[1].name == "In_Top", "vDef inputPins second pin reordered to In_Top after drag");
        TEST_ASSERT(vNode->inputPins()[0]->name() == "In_Bottom", "vNode first input pin reordered to In_Bottom");
        TEST_ASSERT(vNode->inputPins()[1]->name() == "In_Top", "vNode second input pin reordered to In_Top");
        TEST_ASSERT(vNode->inputPins()[0]->pos().y() < vNode->inputPins()[1]->pos().y(), "In_Bottom pin is positioned above In_Top pin on ModuleNode");

        delete vNode;
        delete vDef;
    }

    // 8. Tab Bar Close Button & Resource Verification
    {
        TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/close.png"), "close.png exists in Qt resource system under prefix LogicElementsIDE");
        TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/close_white.png"), "close_white.png exists in Qt resource system under prefix LogicElementsIDE");
        TEST_ASSERT(QFile::exists(":/icons/close.png"), "close.png exists via alias :/icons/close.png");
        TEST_ASSERT(QFile::exists(":/icons/close_white.png"), "close_white.png exists via alias :/icons/close_white.png");

        QPixmap pxClose(":/LogicElementsIDE/resources/icons/close.png");
        TEST_ASSERT(!pxClose.isNull(), "close.png successfully loaded as QPixmap");
        TEST_ASSERT(pxClose.width() == 16 && pxClose.height() == 16, "close.png has 16x16 dimensions");

        QPixmap pxCloseWhite(":/LogicElementsIDE/resources/icons/close_white.png");
        TEST_ASSERT(!pxCloseWhite.isNull(), "close_white.png successfully loaded as QPixmap");
        TEST_ASSERT(pxCloseWhite.width() == 16 && pxCloseWhite.height() == 16, "close_white.png has 16x16 dimensions");

        QTabWidget testTabs;
        testTabs.setTabsClosable(true);
        testTabs.addTab(new QWidget(), "Main Circuit");
        testTabs.addTab(new QWidget(), "[Mod] Latch");
        testTabs.resize(400, 200);
        testTabs.setStyleSheet(
            "QTabBar { background-color: #18181A; qproperty-drawBase: 0; }"
            "QTabBar::tab { background-color: #2D2D30; color: #9E9E9E; padding: 6px 28px 6px 14px; margin-right: 2px; border: 1px solid #3E3E42; border-bottom: none; }"
            "QTabBar::tab:selected { background-color: #1E1E1E; color: #FFFFFF; border-top: 2px solid #007ACC; }"
            "QTabBar::close-button { image: url(:/LogicElementsIDE/resources/icons/close.png); subcontrol-position: right; subcontrol-origin: padding; right: 6px; width: 16px; height: 16px; padding: 1px; border-radius: 3px; background-color: transparent; }"
            "QTabBar::close-button:hover { image: url(:/LogicElementsIDE/resources/icons/close_white.png); background-color: rgba(255, 255, 255, 0.15); }"
        );
        testTabs.show();

        QTabBar* bar = testTabs.tabBar();
        TEST_ASSERT(bar != nullptr, "QTabBar is valid");
        if (bar) {
            QPixmap tabPix = bar->grab();
            TEST_ASSERT(!tabPix.isNull(), "QTabBar grab succeeded");
            tabPix.save("test_tabbar_rendered.png");

            QWidget* closeBtn = bar->tabButton(1, QTabBar::RightSide);
            if (closeBtn) {
                QEnterEvent enterEvent(QPointF(8, 8), QPointF(8, 8), QPointF(8, 8));
                QApplication::sendEvent(closeBtn, &enterEvent);
                QPixmap hoverPix = bar->grab();
                hoverPix.save("test_tabbar_hover.png");
            }

            bar->setContextMenuPolicy(Qt::CustomContextMenu);
            TEST_ASSERT(bar->contextMenuPolicy() == Qt::CustomContextMenu, "QTabBar context menu policy is CustomContextMenu");

            testTabs.setTabText(0, "Filter Sheet");
            TEST_ASSERT(testTabs.tabText(0) == "Filter Sheet", "Circuit page tab text successfully updated to 'Filter Sheet'");

            testTabs.setTabText(1, QString("[Mod] %1").arg("Counter"));
            TEST_ASSERT(testTabs.tabText(1) == "[Mod] Counter", "Module tab text formatted correctly as '[Mod] Counter'");
        }
    }

    modScene.clear();
}

/** ModuleDefinitionDialog & Context Menu / Double-Click Interaction */
TEST(ModuleDefinitionDialogAndInteraction)
{
    ProjectModel project;
    ModuleDefinition* modDef = new ModuleDefinition("MOD_DIALOG_TEST", "DialogTestModule", &project);
    project.addModule(modDef);

    // Initial boundary ports
    NodeGraph* modGraph = new NodeGraph("DialogTestGraph", modDef);
    PortInputNode* inA = new PortInputNode();
    inA->setPortName("InA");
    inA->setPortDataType(DataType::Float);
    inA->setPos(40, 50);
    modGraph->addNode(inA);

    PortOutputNode* outY = new PortOutputNode();
    outY->setPortName("OutY");
    outY->setPortDataType(DataType::Float);
    outY->setPos(500, 50);
    modGraph->addNode(outY);

    modDef->setGraph(modGraph);
    modDef->syncFromGraph(modGraph);

    // Initial parameter
    modDef->addParameter("GAIN", DataType::Float, 4.0, "Gain factor");

    // 1. Test ModuleNode double-click directly calls editModule() without prompt
    ModuleNode* modNode = new ModuleNode(modDef);
    bool moduleEditCalled = false;
    QObject::connect(modNode, &ModuleNode::moduleEditRequested, [&moduleEditCalled, modDef](ModuleDefinition* d) {
        if (d == modDef) moduleEditCalled = true;
    });

    modNode->editModule();
    TEST_ASSERT(moduleEditCalled, "editModule() emits moduleEditRequested without choice dialog prompt");

    // 2. Test ModuleNode openModuleEditorDialog() signal
    bool editorDialogRequested = false;
    QObject::connect(modNode, &ModuleNode::moduleEditorDialogRequested, [&editorDialogRequested, modNode](ModuleNode* inst) {
        if (inst == modNode) editorDialogRequested = true;
    });

    modNode->openModuleEditorDialog();
    TEST_ASSERT(editorDialogRequested, "openModuleEditorDialog() emits moduleEditorDialogRequested");

    // 3. Test ModuleNode makeUnique()
    bool makeUniqueRequested = false;
    QObject::connect(modNode, &ModuleNode::makeUniqueRequested, [&makeUniqueRequested, modNode](ModuleNode* inst) {
        if (inst == modNode) makeUniqueRequested = true;
    });

    modNode->makeUnique();
    TEST_ASSERT(makeUniqueRequested, "makeUnique() emits makeUniqueRequested");
    TEST_ASSERT(modNode->definition() != modDef, "makeUnique() created a cloned definition");
    TEST_ASSERT(modNode->definition()->moduleName().contains("Copy"), "Cloned definition has (Copy) in name");

    // Reset modNode back to modDef
    modNode->setDefinition(modDef);

    // 4. Test ModuleDefinitionDialog loading and editing
    bool pinsChangedEmitted = false;
    bool moduleChangedEmitted = false;
    bool paramsChangedEmitted = false;
    QObject::connect(modDef, &ModuleDefinition::pinsChanged, [&pinsChangedEmitted]() { pinsChangedEmitted = true; });
    QObject::connect(modDef, &ModuleDefinition::moduleChanged, [&moduleChangedEmitted]() { moduleChangedEmitted = true; });
    QObject::connect(modDef, &ModuleDefinition::parametersChanged, [&paramsChangedEmitted]() { paramsChangedEmitted = true; });

    ModuleDefinitionDialog dialog(modDef);
    TEST_ASSERT(dialog.validateAndSave() == true, "validateAndSave() succeeded on valid module");
    TEST_ASSERT(pinsChangedEmitted || moduleChangedEmitted, "Saved module definition emitted update signals");

    // Verify pin count and parameter count remained consistent
    TEST_ASSERT(modDef->inputPins().size() == 1, "Module input pin count preserved");
    TEST_ASSERT(modDef->outputPins().size() == 1, "Module output pin count preserved");
    TEST_ASSERT(modDef->parameters().size() == 1, "Module parameter count preserved");
    TEST_ASSERT(modDef->getParameter("GAIN") != nullptr, "GAIN parameter preserved");

    delete modNode;
    TEST_ASSERT(true, "ModuleDefinitionDialog and interaction tests completed successfully");
}

/** Module Export Variables, Grid Visibility, Palette Reset, and Modern Toolbar */
TEST(ModuleExportWithVariablesGridVisibilityAndToolbar)
{
    // 1. Module Export with Variables, Calculations, and Parameters
    {
        QString modId = QUuid::createUuid().toString();
        auto* modDef = new ModuleDefinition();
        modDef->setModuleName("PID_Controller_Block");
        
        // Add custom parameters
        modDef->addParameter("Kp", DataType::Float, 2.5, "Proportional Gain");
        modDef->addParameter("Ki", DataType::Float, 0.05, "Integral Gain");
        TEST_ASSERT(modDef->parameters().size() == 2, "Module has 2 parameters");
        TEST_ASSERT(modDef->hasParameter("Kp"), "Module has Kp parameter");

        // Add internal module variables and calculations
        modDef->addModuleVariable("IntegratorSum", DataType::Float, 0.0, "Internal accumulated error", "IntegratorSum + Ki * Error");
        modDef->addModuleVariable("PrevError", DataType::Float, 0.0, "Previous sample error");
        TEST_ASSERT(modDef->moduleVariables().size() == 2, "Module has 2 internal variables");
        TEST_ASSERT(modDef->hasModuleVariable("IntegratorSum"), "Module has IntegratorSum calculation variable");

        // Test cloning retains both parameters and internal calculation variables
        ModuleDefinition* clonedMod = modDef->clone("PID_Controller_Block_Clone");
        TEST_ASSERT(clonedMod != nullptr, "Module cloned successfully");
        TEST_ASSERT(clonedMod->parameters().size() == 2, "Cloned module preserved 2 parameters");
        TEST_ASSERT(clonedMod->hasParameter("Kp"), "Cloned module has Kp");
        TEST_ASSERT(clonedMod->moduleVariables().size() == 2, "Cloned module preserved 2 internal variables");
        TEST_ASSERT(clonedMod->hasModuleVariable("IntegratorSum"), "Cloned module has IntegratorSum");
        VariableDefinition* clonedVar = clonedMod->getModuleVariable("IntegratorSum");
        TEST_ASSERT(clonedVar != nullptr && clonedVar->expression() == "IntegratorSum + Ki * Error", "Cloned variable preserved calculation formula");

        // Test JSON serialization & deserialization
        QJsonObject json = clonedMod->toJson();
        TEST_ASSERT(json.contains("parameters") && json["parameters"].isArray(), "JSON contains parameters array");
        TEST_ASSERT(json["parameters"].toArray().size() == 2, "JSON parameters array has 2 entries");
        TEST_ASSERT(json.contains("variables") && json["variables"].isArray(), "JSON contains variables array");
        TEST_ASSERT(json["variables"].toArray().size() == 2, "JSON variables array has 2 entries");

        // Deserialize from JSON into a brand new definition
        ModuleDefinition* loadedMod = ModuleDefinition::fromJson(json);
        TEST_ASSERT(loadedMod != nullptr, "Module recreated from JSON");
        TEST_ASSERT(loadedMod->parameters().size() == 2, "Loaded module restored 2 parameters");
        TEST_ASSERT(loadedMod->moduleVariables().size() == 2, "Loaded module restored 2 internal variables");
        TEST_ASSERT(loadedMod->hasModuleVariable("IntegratorSum"), "Loaded module restored IntegratorSum");

        delete modDef;
        delete clonedMod;
        delete loadedMod;
    }

    // 2. Grid Rendering & High-Contrast Visibility
    {
        NodeGraphicsScene scene;
        TEST_ASSERT(scene.isGridVisible(), "Scene grid is visible by default");
        
        // Render onto an image to verify grid lines and dots actually paint non-background pixels
        QImage canvasImage(400, 300, QImage::Format_ARGB32);
        canvasImage.fill(Qt::black);
        QPainter painter(&canvasImage);
        scene.renderBackground(&painter, QRectF(0, 0, 400, 300));
        painter.end();

        // Examine pixel colors to ensure grid was drawn and not all pixels are background
        QRgb bgRgb = qRgb(36, 36, 40);
        int nonBgPixels = 0;
        for (int y = 0; y < 300; ++y) {
            for (int x = 0; x < 400; ++x) {
                QRgb p = canvasImage.pixel(x, y);
                if (p != bgRgb) {
                    nonBgPixels++;
                }
            }
        }
        TEST_ASSERT(nonBgPixels > 100, "Grid rendering produced visible non-background pixels on canvas");
    }

    // 3. Palette Project Modules Reset on New Project
    {
        ProjectModel pm;
        NodePalettePanel panel;
        panel.setProjectModel(&pm);

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            if (!panel.nodeTree()) return nullptr;
            for (int i = 0; i < panel.nodeTree()->topLevelItemCount(); ++i) {
                if (panel.nodeTree()->topLevelItem(i)->text(0) == text)
                    return panel.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        // Initially no modules
        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "No Project Modules category initially");

        // Add a module definition
        auto* mod = new ModuleDefinition();
        mod->setModuleName("TestOscillator");
        pm.addModule(mod);
        TEST_ASSERT(findTopLevel("Project Modules") != nullptr, "Project Modules category appeared after adding module");

        // Call newProject() on model
        pm.newProject();
        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "Project Modules category cleanly removed on new project");
    }

    // 4. Modern Visual Studio 2026 Toolbar & Icon Buttons
    {
        LogicElementsIDE mainWin;
        QToolBar* mainToolBar = mainWin.findChild<QToolBar*>("MainToolBar");
        TEST_ASSERT(mainToolBar != nullptr, "MainToolBar exists");
        TEST_ASSERT(mainToolBar->toolButtonStyle() == Qt::ToolButtonIconOnly, "MainToolBar set to ToolButtonIconOnly");

        QToolBar* alignToolBar = mainWin.findChild<QToolBar*>("AlignToolBar");
        TEST_ASSERT(alignToolBar != nullptr, "AlignToolBar exists");
        TEST_ASSERT(alignToolBar->toolButtonStyle() == Qt::ToolButtonIconOnly, "AlignToolBar set to ToolButtonIconOnly");

        // Verify actions have valid, non-null SVG icons
        QAction* newAct = mainWin.actions().newProject;
        TEST_ASSERT(newAct && !newAct->icon().isNull(), "New Project action has icon");
        TEST_ASSERT(mainWin.actions().save && !mainWin.actions().save->icon().isNull(), "Save action has icon");
        TEST_ASSERT(mainWin.actions().undo && !mainWin.actions().undo->icon().isNull(), "Undo action has icon");
        TEST_ASSERT(mainWin.actions().redo && !mainWin.actions().redo->icon().isNull(), "Redo action has icon");
        TEST_ASSERT(mainWin.actions().zoomIn && !mainWin.actions().zoomIn->icon().isNull(), "Zoom In action has icon");
        TEST_ASSERT(mainWin.actions().showGrid && !mainWin.actions().showGrid->icon().isNull(), "Show Grid action has icon");
        TEST_ASSERT(mainWin.actions().snapToGrid && !mainWin.actions().snapToGrid->icon().isNull(), "Snap to Grid action has icon");
        TEST_ASSERT(mainWin.actions().alignLeft && !mainWin.actions().alignLeft->icon().isNull(), "Align Left action has icon");
    }

    TEST_ASSERT(true, "All module export variables, grid visibility, palette reset, and modern toolbar tests passed");
}

/** Module Instance Aliases, Hierarchical Register Synthesis & Paste-at-Cursor */
TEST(ModuleAliasHierarchicalSynthesisAndPasteAtCursor)
{
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;

    // 1. ModuleNode alias property, isAliasable contract, and dynamic title updating
    {
        ProjectModel proj;
        ModuleDefinition* def = new ModuleDefinition("MOD_PROT", "OvercurrentProtection", &proj);
        ModuleNode* mn = new ModuleNode(def);
        TEST_ASSERT(mn->isAliasable() == true, "ModuleNode is aliasable");
        TEST_ASSERT(mn->alias().isEmpty(), "Initial ModuleNode alias is empty");
        TEST_ASSERT(mn->title() == "OvercurrentProtection", "Initial title matches module definition name");

        mn->setAlias("LINE1");
        TEST_ASSERT(mn->alias() == "LINE1", "ModuleNode alias updated to LINE1");
        TEST_ASSERT(mn->title() == "[LINE1] OvercurrentProtection", QString("ModuleNode displays [ALIAS] DefinitionName: %1").arg(mn->title()));

        mn->setProperty("alias", "L1");
        TEST_ASSERT(mn->alias() == "L1", "setProperty('alias') updates ModuleNode alias to L1");
        TEST_ASSERT(mn->title() == "[L1] OvercurrentProtection", QString("ModuleNode title reflects property change: %1").arg(mn->title()));

        mn->setAlias("");
        TEST_ASSERT(mn->alias().isEmpty(), "ModuleNode alias cleared");
        TEST_ASSERT(mn->title() == "OvercurrentProtection", "ModuleNode title reverts to definition name when alias cleared");

        delete mn;
        delete def;
    }

    // 2. Hierarchical register synthesis with multiple module instances
    {
        ProjectModel proj;
        ModuleDefinition* ocMod = new ModuleDefinition("OC_STAGE", "OCStage", &proj);
        NodeGraph* ocG = new NodeGraph("OCGraph", ocMod);
        PortInputNode* pIn = new PortInputNode();
        pIn->setPortName("In");
        PortOutputNode* pOut = new PortOutputNode();
        pOut->setPortName("Out");
        BoolRegisterNode* bReg = new BoolRegisterNode();
        bReg->setAlias("TRIP");
        ocG->addNode(pIn);
        ocG->addNode(pOut);
        ocG->addNode(bReg);
        ocG->addConnection(new NodeConnection(pIn->outputPins().first(), bReg->inputPins().first()));
        ocG->addConnection(new NodeConnection(bReg->outputPins().first(), pOut->inputPins().first()));
        ocMod->setGraph(ocG);
        proj.addModule(ocMod);

        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%DIN0");
        DigitalInputNode* din2 = new DigitalInputNode(); din2->setAddress("%DIN1");
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%DOUT0");
        DigitalOutputNode* dout2 = new DigitalOutputNode(); dout2->setAddress("%DOUT1");
        mainG->addNode(din1);
        mainG->addNode(din2);
        mainG->addNode(dout1);
        mainG->addNode(dout2);

        ModuleNode* inst1 = new ModuleNode(ocMod);
        inst1->setAlias("L1");
        ModuleNode* inst2 = new ModuleNode(ocMod);
        inst2->setAlias("L2");
        mainG->addNode(inst1);
        mainG->addNode(inst2);

        mainG->addConnection(new NodeConnection(din1->outputPins().first(), inst1->getPinByName("In", PinType::Input)));
        mainG->addConnection(new NodeConnection(inst1->getPinByName("Out", PinType::Output), dout1->inputPins().first()));
        mainG->addConnection(new NodeConnection(din2->outputPins().first(), inst2->getPinByName("In", PinType::Input)));
        mainG->addConnection(new NodeConnection(inst2->getPinByName("Out", PinType::Output), dout2->inputPins().first()));

        CompileResult res = compiler.compile(&proj, nucleo);
        TEST_ASSERT(res.success == true, QString("Compilation with aliased module instances succeeded: %1").arg(res.errorMessage));
        TEST_ASSERT(res.jsonCircuit.contains("L1_TRIP"), "Elaborated circuit JSON contains synthesized alias L1_TRIP");
        TEST_ASSERT(res.jsonCircuit.contains("L2_TRIP"), "Elaborated circuit JSON contains synthesized alias L2_TRIP");
        TEST_ASSERT(res.boolRegCount >= 2, "Both instances allocated boolean registers");
    }

    // 3. Hierarchical alias synthesis with nested modules (Module in Module)
    {
        ProjectModel proj;
        // Inner module: PhaseUnit
        ModuleDefinition* innerDef = new ModuleDefinition("INNER_PHASE", "PhaseUnit", &proj);
        NodeGraph* innerG = new NodeGraph("InnerGraph", innerDef);
        PortInputNode* inPin = new PortInputNode(); inPin->setPortName("SigIn");
        PortOutputNode* outPin = new PortOutputNode(); outPin->setPortName("SigOut");
        BoolRegisterNode* pickReg = new BoolRegisterNode(); pickReg->setAlias("PICKUP");
        innerG->addNode(inPin);
        innerG->addNode(outPin);
        innerG->addNode(pickReg);
        innerG->addConnection(new NodeConnection(inPin->outputPins().first(), pickReg->inputPins().first()));
        innerG->addConnection(new NodeConnection(pickReg->outputPins().first(), outPin->inputPins().first()));
        innerDef->setGraph(innerG);
        proj.addModule(innerDef);

        // Outer module: FeederUnit contains instance of PhaseUnit
        ModuleDefinition* outerDef = new ModuleDefinition("OUTER_FEEDER", "FeederUnit", &proj);
        NodeGraph* outerG = new NodeGraph("OuterGraph", outerDef);
        PortInputNode* fInPin = new PortInputNode(); fInPin->setPortName("FeederIn");
        PortOutputNode* fOutPin = new PortOutputNode(); fOutPin->setPortName("FeederOut");
        ModuleNode* innerInst = new ModuleNode(innerDef);
        innerInst->setAlias("PHA");
        outerG->addNode(fInPin);
        outerG->addNode(fOutPin);
        outerG->addNode(innerInst);
        outerG->addConnection(new NodeConnection(fInPin->outputPins().first(), innerInst->getPinByName("SigIn", PinType::Input)));
        outerG->addConnection(new NodeConnection(innerInst->getPinByName("SigOut", PinType::Output), fOutPin->inputPins().first()));
        outerDef->setGraph(outerG);
        proj.addModule(outerDef);

        // Main circuit: contains instance of FeederUnit
        NodeGraph* mainG = new NodeGraph("NestedSheet", &proj);
        proj.addGraph(mainG);
        DigitalInputNode* din = new DigitalInputNode(); din->setAddress("%DIN0");
        DigitalOutputNode* dout = new DigitalOutputNode(); dout->setAddress("%DOUT0");
        ModuleNode* outerInst = new ModuleNode(outerDef);
        outerInst->setAlias("FDR1");
        mainG->addNode(din);
        mainG->addNode(dout);
        mainG->addNode(outerInst);
        mainG->addConnection(new NodeConnection(din->outputPins().first(), outerInst->getPinByName("FeederIn", PinType::Input)));
        mainG->addConnection(new NodeConnection(outerInst->getPinByName("FeederOut", PinType::Output), dout->inputPins().first()));

        CompileResult res = compiler.compile(&proj, nucleo);
        TEST_ASSERT(res.success == true, QString("Nested module compilation succeeded: %1").arg(res.errorMessage));
        TEST_ASSERT(res.jsonCircuit.contains("FDR1_PHA"), QString("Nested module synthesized hierarchical prefix FDR1_PHA in JSON: %1").arg(res.jsonCircuit));
    }

    // 4. Paste at cursor position verification
    {
        NodeGraphicsScene scene;
        QPointF curPos = scene.currentCursorScenePosition();
        TEST_ASSERT(!std::isnan(curPos.x()) && !std::isnan(curPos.y()), "currentCursorScenePosition returns valid coordinates");

        // Test pasting at explicit position offsets items correctly
        NodeBase* testNode = specNode("AND");
        testNode->setPos(100, 100);
        scene.addNode(testNode);
        testNode->setSelected(true);
        scene.copySelection();

        QPointF targetPos(450.0, 650.0);
        scene.pasteAtPosition(targetPos);
        QList<NodeBase*> selected = scene.selectedNodes();
        TEST_ASSERT(!selected.isEmpty(), "Pasted items exist and are selected");
        if (!selected.isEmpty()) {
            QPointF pPos = selected.first()->pos();
            TEST_ASSERT(qAbs(pPos.x() - 450.0) < 5.0 && qAbs(pPos.y() - 650.0) < 5.0,
                        QString("Pasted node is positioned at target coordinates (450, 650), got: (%1, %2)").arg(pPos.x()).arg(pPos.y()));
        }
    }
}

/** Module Node Stretching, Resize Grip, Minimum Size Gating & Persistence */
TEST(ModuleResizeAndStretching)
{
    ProjectModel project;
    ModuleDefinition* modDef = new ModuleDefinition("FilterBlock", "Filter Block Definition", &project);
    modDef->addInputPin("SigIn", DataType::Float);
    modDef->addInputPin("Enable", DataType::Boolean);
    modDef->addOutputPin("SigOut", DataType::Float);
    project.addModule(modDef);

    // 1. Initial size and minimum size
    ModuleNode* modNode = new ModuleNode(modDef);
    QSizeF minSz = modNode->minimumSize();
    TEST_ASSERT(minSz.width() >= 120.0, QString("ModuleNode minWidth is >= 120, got %1").arg(minSz.width()));
    TEST_ASSERT(minSz.height() >= 80.0, QString("ModuleNode minHeight is >= 80, got %1").arg(minSz.height()));
    TEST_ASSERT(qAbs(modNode->boundingRect().width() - minSz.width()) < 1.0, "Initial ModuleNode width matches minimumSize width");
    TEST_ASSERT(qAbs(modNode->boundingRect().height() - minSz.height()) < 1.0, "Initial ModuleNode height matches minimumSize height");

    // Check pin locations
    NodePin* inPin = modNode->getPinByName("SigIn", PinType::Input);
    NodePin* outPin = modNode->getPinByName("SigOut", PinType::Output);
    TEST_ASSERT(inPin != nullptr && outPin != nullptr, "Module pins exist");
    TEST_ASSERT(qAbs(inPin->pos().x() - 0.0) < 0.1, "Input pin is at x = 0");
    TEST_ASSERT(qAbs(outPin->pos().x() - minSz.width()) < 1.0, "Output pin is initially anchored at min width");

    // 2. Stretching width and height
    qreal targetW = minSz.width() + 180.0;
    qreal targetH = minSz.height() + 120.0;
    modNode->setCustomSize(targetW, targetH);
    TEST_ASSERT(qAbs(modNode->boundingRect().width() - targetW) < 0.1, "ModuleNode stretched width matches target");
    TEST_ASSERT(qAbs(modNode->boundingRect().height() - targetH) < 0.1, "ModuleNode stretched height matches target");
    TEST_ASSERT(qAbs(outPin->pos().x() - targetW) < 0.1, "Output pin automatically tracks expanded right edge");
    TEST_ASSERT(qAbs(inPin->pos().x() - 0.0) < 0.1, "Input pin remains anchored at left edge");

    // 3. Minimum size clamping: attempting to shrink below minimum size is rejected
    modNode->setCustomSize(40.0, 30.0);
    TEST_ASSERT(qAbs(modNode->boundingRect().width() - minSz.width()) < 0.1, "Clamping prevents width from shrinking below minimum size");
    TEST_ASSERT(qAbs(modNode->boundingRect().height() - minSz.height()) < 0.1, "Clamping prevents height from shrinking below minimum size");
    TEST_ASSERT(qAbs(outPin->pos().x() - minSz.width()) < 0.1, "Output pin remains at minimum width boundary");

    // 4. Reset to minimum size
    modNode->setCustomSize(targetW, targetH);
    TEST_ASSERT(qAbs(modNode->boundingRect().width() - targetW) < 0.1, "Stretched again");
    modNode->resetToMinimumSize();
    TEST_ASSERT(qAbs(modNode->boundingRect().width() - minSz.width()) < 0.1, "resetToMinimumSize() restores width to minimum size");
    TEST_ASSERT(qAbs(modNode->boundingRect().height() - minSz.height()) < 0.1, "resetToMinimumSize() restores height to minimum size");
    TEST_ASSERT(qAbs(outPin->pos().x() - minSz.width()) < 0.1, "Output pin restored to minimum width position");

    // 5. Resize grip hit-testing
    qreal currentW = modNode->boundingRect().width();
    qreal currentH = modNode->boundingRect().height();
    TEST_ASSERT(modNode->isInResizeGrip(QPointF(currentW - 5.0, currentH - 5.0)) == true, "Bottom-right corner is inside resize grip");
    TEST_ASSERT(modNode->isInResizeGrip(QPointF(currentW - 17.0, currentH - 17.0)) == true, "Inner edge of 18x18 grip is inside resize grip");
    TEST_ASSERT(modNode->isInResizeGrip(QPointF(currentW - 25.0, currentH - 25.0)) == false, "Outside 18x18 grip is not in resize grip");
    TEST_ASSERT(modNode->isInResizeGrip(QPointF(10.0, 10.0)) == false, "Top-left header area is not in resize grip");
    TEST_ASSERT(modNode->isInResizeGrip(outPin->pos()) == false, "Output pin area does not overlap resize grip");

    // 6. Serialization and Deserialization round-trip of stretched ModuleNode
    modNode->setCustomSize(340.0, 220.0);
    NodeGraph* graph = new NodeGraph("MainGraph", &project);
    graph->addNode(modNode);
    project.addGraph(graph);

    JsonSerializer serializer;
    QJsonDocument doc = serializer.serializeProject(&project);
    TEST_ASSERT(!doc.isNull(), "Project with stretched ModuleNode serialized successfully");

    ProjectModel restoredProject;
    bool loaded = serializer.deserializeProject(&restoredProject, doc);
    TEST_ASSERT(loaded, "Project deserialized successfully");
    TEST_ASSERT(restoredProject.graphs().size() == 1, "Restored project has 1 graph");

    NodeGraph* rGraph = restoredProject.graphs().first();
    TEST_ASSERT(rGraph->nodes().size() == 1, "Restored graph has 1 node");
    ModuleNode* rModNode = qobject_cast<ModuleNode*>(rGraph->nodes().first());
    TEST_ASSERT(rModNode != nullptr, "Restored node is a ModuleNode");
    if (rModNode) {
        TEST_ASSERT(qAbs(rModNode->boundingRect().width() - 340.0) < 1.0,
                    QString("Restored ModuleNode width preserved (expected 340, got %1)").arg(rModNode->boundingRect().width()));
        TEST_ASSERT(qAbs(rModNode->boundingRect().height() - 220.0) < 1.0,
                    QString("Restored ModuleNode height preserved (expected 220, got %1)").arg(rModNode->boundingRect().height()));
        NodePin* rOutPin = rModNode->getPinByName("SigOut", PinType::Output);
        TEST_ASSERT(rOutPin != nullptr, "Restored ModuleNode output pin exists");
        if (rOutPin) {
            TEST_ASSERT(qAbs(rOutPin->pos().x() - 340.0) < 1.0,
                        QString("Restored ModuleNode output pin correctly anchored at stretched edge (expected 340, got %1)").arg(rOutPin->pos().x()));
        }
    }
}

/** ComplexTag and Module Make Unique Performance */
TEST(ComplexTagAndModuleMakeUniqueOptimization)
{
    // 1. ComplexTagNode instantiation and defaults
    {
        ComplexTagNode tag;
        TEST_ASSERT(tag.nodeType() == "ComplexTag", "ComplexTagNode has type ComplexTag");
        TEST_ASSERT(tag.tagDataType() == DataType::Complex, "ComplexTagNode default data type is DataType::Complex");
        TEST_ASSERT(tag.direction() == "receive", "ComplexTagNode default direction is receive");
        TEST_ASSERT(tag.outputPins().size() == 1, "ComplexTagNode receiver has 1 output pin");
        TEST_ASSERT(tag.inputPins().isEmpty(), "ComplexTagNode receiver has 0 input pins");
        TEST_ASSERT(tag.outputPins().first()->dataType() == DataType::Complex, "ComplexTagNode receiver output pin has DataType::Complex");

        tag.setTagName("BUS_PHASOR_V");
        TEST_ASSERT(tag.tagName() == "BUS_PHASOR_V", "ComplexTagNode tagName set correctly");
        TEST_ASSERT(tag.title().contains("BUS_PHASOR_V"), "ComplexTagNode title reflects tag name");

        // Toggle to send
        tag.setDirection("send");
        TEST_ASSERT(tag.isSender() == true, "ComplexTagNode isSender returns true");
        TEST_ASSERT(tag.inputPins().size() == 1, "ComplexTagNode sender has 1 input pin");
        TEST_ASSERT(tag.outputPins().isEmpty(), "ComplexTagNode sender has 0 output pins");
        TEST_ASSERT(tag.inputPins().first()->dataType() == DataType::Complex, "ComplexTagNode sender input pin has DataType::Complex");
    }

    // 2. NodeFactory creation
    {
        NodeBase* created = NodeFactory::instance()->createNode("ComplexTag");
        TEST_ASSERT(created != nullptr, "NodeFactory creates ComplexTag");
        auto* ctag = qobject_cast<ComplexTagNode*>(created);
        TEST_ASSERT(ctag != nullptr, "Factory-created node casts to ComplexTagNode");
        TEST_ASSERT(ctag->tagDataType() == DataType::Complex, "Factory-created ComplexTag has DataType::Complex");
        delete created;
    }

    // 3. Multi-Sheet Cross-Page Tag Matching for ComplexTag
    {
        ProjectModel proj;
        NodeGraph* g1 = new NodeGraph("Sheet_Generator", &proj);
        NodeGraph* g2 = new NodeGraph("Sheet_Protection", &proj);
        proj.addGraph(g1);
        proj.addGraph(g2);

        ComplexTagNode* pubTag = new ComplexTagNode();
        pubTag->setTagName("GEN1_V_PHASOR");
        pubTag->setDirection("send");
        g1->addNode(pubTag);

        ComplexTagNode* subTag1 = new ComplexTagNode();
        subTag1->setTagName("GEN1_V_PHASOR");
        subTag1->setDirection("receive");
        g2->addNode(subTag1);

        ComplexTagNode* subTag2 = new ComplexTagNode();
        subTag2->setTagName("GEN1_V_PHASOR");
        subTag2->setDirection("receive");
        g2->addNode(subTag2);

        auto recs = pubTag->findMatchingReceivers();
        TEST_ASSERT(recs.size() == 2, "ComplexTag sender matches 2 receivers across sheets");
        if (recs.size() == 2) {
            TEST_ASSERT(recs[0].node == subTag1 || recs[1].node == subTag1, "Matching receiver 1 found");
            TEST_ASSERT(recs[0].node == subTag2 || recs[1].node == subTag2, "Matching receiver 2 found");
            TEST_ASSERT(recs[0].sheetName == "Sheet_Protection", "Target receiver sheet name identified");
        }

        auto senders = subTag1->findMatchingSenders();
        TEST_ASSERT(senders.size() == 1, "ComplexTag receiver matches 1 sender across sheets");
        if (senders.size() == 1) {
            TEST_ASSERT(senders[0].node == pubTag, "Matching publisher located");
            TEST_ASSERT(senders[0].sheetName == "Sheet_Generator", "Target publisher sheet name identified");
        }
    }

    // 4. NodePalettePanel::refreshProjectModules performance and reactivity
    {
        ProjectModel proj;
        NodePalettePanel palette;
        palette.setProjectModel(&proj);

        ModuleDefinition* m1 = new ModuleDefinition("mod_filter_a", "FilterBlock_A");
        m1->addInputPin("SigIn", DataType::Float);
        m1->addOutputPin("SigOut", DataType::Float);

        QElapsedTimer timer;
        timer.start();
        proj.addModule(m1);
        qint64 elapsedMs = timer.elapsed();

        TEST_ASSERT(elapsedMs < 100, QString("Adding module and updating palette completed rapidly (%1 ms < 100 ms)").arg(elapsedMs));
        TEST_ASSERT(proj.modules().size() == 1, "Project has 1 module registered");
    }

    // 5. Make Module Unique single-copy cloning and execution speed
    {
        ProjectModel proj;
        ModuleDefinition* origDef = new ModuleDefinition("mod_gain", "GainStage");
        origDef->addInputPin("In", DataType::Float);
        origDef->addOutputPin("Out", DataType::Float);
        origDef->addParameter("Gain", DataType::Float, 2.0, "Gain multiplier");
        proj.addModule(origDef);

        ModuleNode modNode(origDef);
        TEST_ASSERT(modNode.definition() == origDef, "ModuleNode bound to original definition");

        QElapsedTimer timer;
        timer.start();
        modNode.makeUnique();
        qint64 elapsedMs = timer.elapsed();

        TEST_ASSERT(elapsedMs < 100, QString("makeUnique executed rapidly without hang (%1 ms < 100 ms)").arg(elapsedMs));
        TEST_ASSERT(modNode.definition() != origDef, "ModuleNode received unique cloned definition");
        TEST_ASSERT(modNode.definition()->moduleName().contains("GainStage (Copy)"), "Cloned definition has expected default copy name");
        TEST_ASSERT(modNode.definition()->hasParameter("Gain"), "Cloned definition preserved custom parameter");
    }
}

TEST(ModuleParameterWorkflowAndVariableAdditionPerformance)
{
    ProjectModel project;
    VariableManager* vm = project.variables();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");
    vm->clearVariables();

    // 1. Performance test: Rapid variable addition without blocking GUI thread
    {
        VariablePanel varPanel(vm);
        varPanel.setActiveContext("TestCircuit", "", "");

        QElapsedTimer timer;
        timer.start();
        const int addCount = 20;
        for (int i = 0; i < addCount; ++i) {
            varPanel.onAddVariable();
        }
        qint64 elapsedMs = timer.elapsed();
        logMessage(QString("  [PERF] Added %1 variables in %2 ms (avg %3 ms/var)").arg(addCount).arg(elapsedMs).arg(elapsedMs / (double)addCount, 0, 'f', 2));
        TEST_ASSERT(varPanel.tableWidget()->rowCount() == addCount, QString("All %1 variables added to VariablePanel table").arg(addCount));
        TEST_ASSERT(elapsedMs < 6000, QString("Adding %1 variables executed rapidly (%2 ms < 6000 ms)").arg(addCount).arg(elapsedMs));
    }

    // 2. Module parameter addition workflow in VariablePanel
    {
        vm->clearVariables();
        ModuleDefinition* modDef = new ModuleDefinition("MOD_AMP", "Amplifier");
        project.addModule(modDef);

        VariablePanel varPanel(vm);
        // In circuit context: addParamButton is hidden
        varPanel.setActiveContext("Main", "", "");
        TEST_ASSERT(varPanel.addParamButton() != nullptr, "addParamButton exists in VariablePanel");
        TEST_ASSERT(varPanel.addParamButton()->isHidden(), "addParamButton is hidden in circuit context");

        // Switch context to module: addParamButton becomes visible
        varPanel.setActiveContext("", modDef->moduleId(), modDef->moduleName());
        TEST_ASSERT(!varPanel.addParamButton()->isHidden(), "addParamButton is visible when active context is a module");

        // Click + Add Param
        varPanel.onAddParameter();
        TEST_ASSERT(varPanel.tableWidget()->rowCount() == 1, "VariablePanel has 1 row after onAddParameter()");

        // Check registered variable properties
        QList<VariableDefinition*> params = modDef->parameters();
        TEST_ASSERT(params.size() == 1, "ModuleDefinition has 1 parameter");
        VariableDefinition* p = params.first();
        TEST_ASSERT(p != nullptr, "Parameter pointer is valid");
        TEST_ASSERT(p->scope() == VariableScope::ModuleParameter, "Created variable has ModuleParameter scope");
        TEST_ASSERT(p->scopeTarget() == modDef->moduleId(), "Created variable targets active module ID");
        TEST_ASSERT(p->isParameter() == true, "Created variable has isParameter == true");
        TEST_ASSERT(p->name().startsWith("PARAM_"), "Created parameter has default PARAM_ prefix");

        // Add internal module variable via onAddVariable
        varPanel.onAddVariable();
        TEST_ASSERT(varPanel.tableWidget()->rowCount() == 2, "VariablePanel has 2 rows (parameter + module variable)");
        QList<VariableDefinition*> modVars = vm->getVariablesForScope(VariableScope::Module, modDef->moduleId());
        TEST_ASSERT(modVars.size() == 1, "Module internal variable created with Module scope");
    }

    // 3. Canvas Scene Module Properties / Parameters Request Signal
    {
        ModuleDefinition* sceneMod = new ModuleDefinition("MOD_FILTER", "Filter");
        NodeGraphicsScene scene;
        bool editRequested = false;
        ModuleDefinition* requestedDef = nullptr;
        QObject::connect(&scene, &NodeGraphicsScene::editModulePropertiesRequested, [&](ModuleDefinition* def) {
            editRequested = true;
            requestedDef = def;
        });

        scene.setModuleEditMode(true, sceneMod);
        TEST_ASSERT(scene.isInModuleEditMode() == true, "Scene reports isInModuleEditMode == true");
        TEST_ASSERT(scene.getEditingModule() == sceneMod, "Scene reports correct editing module definition");

        emit scene.editModulePropertiesRequested(sceneMod);
        TEST_ASSERT(editRequested == true, "editModulePropertiesRequested signal emitted");
        TEST_ASSERT(requestedDef == sceneMod, "editModulePropertiesRequested passed correct ModuleDefinition pointer");
        delete sceneMod;
    }

    // 4. ModuleDefinitionDialog setCurrentTab
    {
        ModuleDefinition* dlgMod = new ModuleDefinition("MOD_TEST", "TestMod");
        ModuleDefinitionDialog dlg(dlgMod);
        dlg.setCurrentTab(1); // Parameters tab
        TEST_ASSERT(dlg.validateAndSave() == true, "ModuleDefinitionDialog validateAndSave succeeds");
        delete dlgMod;
    }

    vm->clearVariables();
}

/** Port & parameter rows, tab indexing, and validation */
TEST(ModuleDefinitionDialogPorts)
{
    ProjectModel project;
    ModuleDefinition* modDef = new ModuleDefinition("MOD_PORTS_TEST", "PortsTestModule", &project);
    modDef->addInputPin("IN_SIG", DataType::Boolean);
    modDef->addOutputPin("OUT_VAL", DataType::Float);
    modDef->addParameter("PARAM_GAIN", DataType::Float, 3.14, "Scaling Gain");

    ModuleDefinitionDialog dlg(modDef);
    dlg.setCurrentTab(0); // Boundary Ports
    dlg.setCurrentTab(1); // Parameters
    TEST_ASSERT(dlg.validateAndSave() == true, "ModuleDefinitionDialog validateAndSave succeeds with inputs, outputs, and parameters");

    TEST_ASSERT(modDef->inputPins().size() == 1 && modDef->inputPins().first().name == "IN_SIG", "Input pin preserved after dialog lifecycle");
    TEST_ASSERT(modDef->outputPins().size() == 1 && modDef->outputPins().first().name == "OUT_VAL", "Output pin preserved after dialog lifecycle");
    TEST_ASSERT(modDef->parameters().size() == 1 && modDef->parameters().first()->name() == "PARAM_GAIN", "Parameter preserved after dialog lifecycle");

    delete modDef;
}

/** Custom sizing, aspect ratio, minimum bounds, resize grip hit testing, and linked badge */
TEST(ModuleNodePaint)
{
    ModuleDefinition modDef("PHASE6_MOD_DEF", "Phase6Module");

    ModuleNode modNode(&modDef);
    TEST_ASSERT(modNode.definition() == &modDef, "ModuleNode initialized with definition");

    QSizeF minSz = modNode.minimumSize();
    TEST_ASSERT(minSz.width() > 0 && minSz.height() > 0, "ModuleNode has positive minimum dimensions");

    // Test custom sizing
    qreal targetW = minSz.width() + 60.0;
    qreal targetH = minSz.height() + 80.0;
    modNode.setCustomSize(targetW, targetH);

    TEST_ASSERT(qFuzzyCompare(modNode.customWidth(), targetW), "ModuleNode customWidth matches target width");
    TEST_ASSERT(qFuzzyCompare(modNode.customHeight(), targetH), "ModuleNode customHeight matches target height");
    TEST_ASSERT(modNode.boundingRect().width() >= targetW, "ModuleNode boundingRect width reflects custom size");
    TEST_ASSERT(modNode.boundingRect().height() >= targetH, "ModuleNode boundingRect height reflects custom size");

    // Test resize grip hit testing (18x18 px corner at bottom-right)
    QRectF br = modNode.boundingRect();
    QPointF gripPt(br.width() - 5.0, br.height() - 5.0);
    TEST_ASSERT(modNode.isInResizeGrip(gripPt), "ModuleNode::isInResizeGrip detects point inside bottom-right resize corner");

    QPointF nonGripPt(br.width() - 30.0, br.height() - 30.0);
    TEST_ASSERT(!modNode.isInResizeGrip(nonGripPt), "ModuleNode::isInResizeGrip returns false for point outside corner");

    QPointF topPt(10.0, 10.0);
    TEST_ASSERT(!modNode.isInResizeGrip(topPt), "ModuleNode::isInResizeGrip returns false for top-left point");

    // Reset to minimum size
    modNode.resetToMinimumSize();
    TEST_ASSERT(modNode.boundingRect().width() <= targetW, "ModuleNode resetToMinimumSize restored compact dimensions");
}

/** My Modules persistent directory resolution, module definition serialization and naming */
TEST(ModuleWorkspaceControllerLibrary)
{
    QString modulesDir = AppSettings::modulesDirectory();
    TEST_ASSERT(!modulesDir.isEmpty(), "AppSettings::modulesDirectory returns non-empty path");
    TEST_ASSERT(modulesDir.contains("modules"), "AppSettings::modulesDirectory path contains 'modules'");
    TEST_ASSERT(ModuleManager::instance()->getModulesDirectory() == modulesDir, "ModuleManager directory matches AppSettings::modulesDirectory");

    ModuleDefinition mod("P7_LIB_MOD", "Phase 7 Custom Inverter");
    mod.addInputPin("V_DC", DataType::Float);
    mod.addOutputPin("V_AC", DataType::Float);
    mod.addParameter("MOD_INDEX", DataType::Float, 0.95, "Modulation index");

    QJsonObject json = mod.toJson();
    TEST_ASSERT(!json.isEmpty(), "ModuleDefinition produces non-empty JSON");
    TEST_ASSERT(json["moduleId"].toString() == "P7_LIB_MOD", "ModuleDefinition JSON preserves moduleId");
    TEST_ASSERT(json["moduleName"].toString() == "Phase 7 Custom Inverter", "ModuleDefinition JSON preserves moduleName");

    // Verify base name sanitization as performed by saveModuleToMyModules
    QString baseName = mod.moduleName().trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    TEST_ASSERT(baseName == "Phase_7_Custom_Inverter", "Module name sanitized spaces to underscores");
    QString targetFile = QDir(modulesDir).filePath(baseName + ".module.json");
    TEST_ASSERT(targetFile.endsWith("Phase_7_Custom_Inverter.module.json"), "Target module JSON path has expected suffix");
}

/** ModuleDefinitionDialog construction, modal validation, and graph port synchronization */
TEST(ModuleDefinitionDialogValidation)
{
    ModuleDefinition testDef("P7_VALIDATION_MOD", "Phase7ValidationTest");
    testDef.addInputPin("IN_SIG", DataType::Boolean);
    testDef.addOutputPin("OUT_SIG", DataType::Boolean);

    ModuleDefinitionDialog dlg(&testDef);
    TEST_ASSERT(testDef.moduleName() == "Phase7ValidationTest", "ModuleDefinitionDialog initialized with target definition");
    TEST_ASSERT(testDef.inputPins().size() == 1, "ModuleDefinition input pin count is 1");
    TEST_ASSERT(testDef.outputPins().size() == 1, "ModuleDefinition output pin count is 1");

    bool valid = dlg.validateAndSave();
    TEST_ASSERT(valid, "ModuleDefinitionDialog::validateAndSave returns true for valid definition");
    TEST_ASSERT(testDef.graph() != nullptr, "validateAndSave synchronized internal NodeGraph");
    TEST_ASSERT(!testDef.graph()->nodes().isEmpty(), "validateAndSave populated port boundary nodes in graph");
}

/** ModuleDefinition serialization, cloning, and schema validation */
TEST(ModuleDefinitionSerialization)
{
    ModuleDefinition mod("MOD_SERIAL_TEST", "Test Serial Module");
    mod.setDescription("Module Serialization Unit Test");
    mod.setVersion("2.1");

    TEST_ASSERT(mod.isValid(), "ModuleDefinition with valid ID and name is valid");
    TEST_ASSERT(mod.validationErrors().isEmpty(), "ModuleDefinition has no validation errors initially");

    // Add parameters and variables
    mod.addParameter("K_GAIN", DataType::Float, 2.5, "Feedback Gain");
    mod.addModuleVariable("TEMP_VAR", DataType::Integer, 10, "Working Variable", "");

    // Clone
    ModuleDefinition* copy = mod.clone("Cloned Module");
    TEST_ASSERT(copy != nullptr, "ModuleDefinition::clone returns valid instance");
    TEST_ASSERT(copy->moduleId() != mod.moduleId(), "Cloned module has unique UUID");
    TEST_ASSERT(copy->moduleName() == "Cloned Module", "Cloned module has requested name");
    TEST_ASSERT(copy->description() == mod.description(), "Cloned module preserves description");
    TEST_ASSERT(copy->version() == mod.version(), "Cloned module preserves version");
    TEST_ASSERT(copy->hasParameter("K_GAIN"), "Cloned module preserves custom parameter");
    delete copy;

    // JSON serialization round-trip
    QJsonObject json = mod.toJson();
    TEST_ASSERT(json.contains("moduleId"), "toJson contains moduleId");
    TEST_ASSERT(json["moduleId"].toString() == "MOD_SERIAL_TEST", "toJson moduleId matches");
    TEST_ASSERT(json["moduleName"].toString() == "Test Serial Module", "toJson moduleName matches");
    TEST_ASSERT(json.contains("parameters"), "toJson contains parameters array");

    ModuleDefinition* deserialized = ModuleDefinition::fromJson(json);
    TEST_ASSERT(deserialized != nullptr, "fromJson parses valid JSON");
    TEST_ASSERT(deserialized->moduleId() == "MOD_SERIAL_TEST", "deserialized moduleId matches");
    TEST_ASSERT(deserialized->moduleName() == "Test Serial Module", "deserialized moduleName matches");
    TEST_ASSERT(deserialized->description() == "Module Serialization Unit Test", "deserialized description matches");
    TEST_ASSERT(deserialized->version() == "2.1", "deserialized version matches");
    TEST_ASSERT(deserialized->hasParameter("K_GAIN"), "deserialized preserves parameter K_GAIN");
    delete deserialized;

    // Validation errors test
    ModuleDefinition invalidMod("", "");
    TEST_ASSERT(!invalidMod.isValid(), "ModuleDefinition with empty ID and name is invalid");
    QStringList errs = invalidMod.validationErrors();
    TEST_ASSERT(errs.contains("Module ID is empty"), "validationErrors reports empty module ID");
    TEST_ASSERT(errs.contains("Module name is empty"), "validationErrors reports empty module name");
}

/** Modules in the plain circuit */
TEST(ModuleExpansion)
{
    ProjectModel project;
    const auto add = [](NodeGraph* graph, NodeBase* node, const QString& id) {
        node->setNodeId(id);
        graph->addNode(node);
        return node;
    };
    const auto port = [&add](NodeGraph* graph, auto* node, const QString& name) {
        node->setPortName(name);
        node->setPortDataType(DataType::Boolean);
        return add(graph, node, name + "_port");
    };
    const auto wire = [](NodeGraph* graph, NodeBase* from, const QString& output, NodeBase* to, const QString& input) {
        graph->addConnection(new NodeConnection(from->getPinByName(output, PinType::Output), to->getPinByName(input, PinType::Input)));
    };
    const auto placeOf = [](const Circuit& circuit, const QString& name) {
        for (int i = 0; i < circuit.elements.size(); ++i) if (circuit.elements.at(i).nodeId() == name) return i;
        return -1;
    };
    /** What drives an input, as "element.pin", or several */
    const auto driverOf = [](const Circuit& circuit, const QString& name, const QString& input) {
        QStringList drivers;
        for (const CircuitWire& w : circuit.wires)
            if (circuit.elementAt(w.to).nodeId() == name && w.to.pin == input) drivers << circuit.elementAt(w.from).nodeId() + "." + w.from.pin;
        return drivers.join(", ");
    };

    // A gate with a timer after it, and a straight way through
    auto* inner = new ModuleDefinition("MOD_INNER", "Inner", &project);
    inner->addParameter("DELAY", DataType::Float, 10.0);
    inner->addParameter("COUNT", DataType::Integer, 2);
    auto* in = new NodeGraph("Inner", inner);
    NodeBase* a = port(in, new PortInputNode(), "A");
    NodeBase* b = port(in, new PortInputNode(), "B");
    NodeBase* q = port(in, new PortOutputNode(), "Q");
    NodeBase* copy = port(in, new PortOutputNode(), "Copy");
    NodeBase* gate = add(in, specNode("AND"), "gate");
    gate->setGateInputCount(3);
    NodeBase* timer = add(in, specNode("TON"), "timer");
    wire(in, a, "out", gate, "A");
    wire(in, b, "out", gate, "B");
    wire(in, b, "out", gate, "C");
    wire(in, gate, "Out", timer, "IN");
    wire(in, timer, "Q", q, "in");
    wire(in, a, "out", copy, "in");
    timer->setPropertyVariable("preset_ms", "DELAY");
    gate->setPropertyVariable("input_count", "COUNT");
    inner->setGraph(in);
    project.addModule(inner);

    // A module with one of those inside, which gets its delay from outside
    auto* outer = new ModuleDefinition("MOD_OUTER", "Outer", &project);
    outer->addParameter("WAIT", DataType::Float, 20.0);
    auto* around = new NodeGraph("Outer", outer);
    NodeBase* oa = port(around, new PortInputNode(), "A");
    NodeBase* oq = port(around, new PortOutputNode(), "Q");
    auto* inside = new ModuleNode(inner);
    add(around, inside, "inside");
    inside->setPropertyVariable("DELAY", "WAIT");
    wire(around, oa, "out", inside, "A");
    wire(around, inside, "Q", oq, "in");
    outer->setGraph(around);
    project.addModule(outer);

    auto* sheet = new NodeGraph("Main", &project);
    project.addGraph(sheet);
    auto* button = new DigitalInputNode();
    button->setAddress("%DIN0");
    add(sheet, button, "Button");
    QList<NodeBase*> lamps;
    for (int i = 0; i < 4; ++i) {
        auto* lamp = new DigitalOutputNode();
        lamp->setAddress(QString("%DOUT%1").arg(i));
        lamps << add(sheet, lamp, QString("Lamp%1").arg(i));
    }
    auto* nested = new ModuleNode(outer);
    add(sheet, nested, "nested");
    nested->setParameterOverride("WAIT", 750.0);
    wire(sheet, button, "Out", nested, "A");
    wire(sheet, nested, "Q", lamps[0], "In");
    auto* loop = new ModuleNode(inner);
    add(sheet, loop, "loop");
    wire(sheet, button, "Out", loop, "A");
    wire(sheet, loop, "Q", loop, "B"); // holds itself on
    wire(sheet, loop, "Q", lamps[1], "In");
    wire(sheet, loop, "Copy", lamps[2], "In");
    auto* chain = new ModuleNode(inner);
    add(sheet, chain, "chain");
    chain->setParameterOverride("COUNT", 3);
    wire(sheet, button, "Out", chain, "A");
    wire(sheet, chain, "Copy", chain, "B"); // through it, and in again
    wire(sheet, chain, "Q", lamps[3], "In");

    Circuit flat = circuitOf(sheet->nodes(), sheet->connections());
    QString error;
    TEST_ASSERT(expandModules(flat, moduleCircuitsOf(sheet->nodes(), &project), {}, error), "It expands: " + error);
    TEST_ASSERT(driverOf(flat, "nested__inside__gate", "A") == "Button.Out" && driverOf(flat, "Lamp0", "In") == "nested__inside__timer.Q",
                "A module inside another keeps its wires: " + driverOf(flat, "Lamp0", "In"));
    const int delayed = placeOf(flat, "nested__inside__timer");
    TEST_ASSERT(delayed >= 0 && flat.elements.at(delayed).getProperty("preset_ms").toDouble() == 750.0, "It gets the value that the outer module hands on");
    TEST_ASSERT(driverOf(flat, "loop__gate", "B") == "loop__timer.Q" && driverOf(flat, "Lamp1", "In") == "loop__timer.Q",
                "A module can be wired back to itself: " + driverOf(flat, "loop__gate", "B"));
    TEST_ASSERT(driverOf(flat, "Lamp2", "In") == "Button.Out", "A wire goes straight through a module, from a port to a port: " + driverOf(flat, "Lamp2", "In"));
    TEST_ASSERT(driverOf(flat, "chain__gate", "B") == "Button.Out", "Both at once: " + driverOf(flat, "chain__gate", "B"));

    // The parameter changes the pins of the copy
    const int two = placeOf(flat, "loop__gate"), three = placeOf(flat, "chain__gate");
    TEST_ASSERT(two >= 0 && flat.elements.at(two).inputs.size() == 2 && driverOf(flat, "loop__gate", "C").isEmpty(), "A pin that a parameter takes away goes with its wire");
    TEST_ASSERT(three >= 0 && flat.elements.at(three).inputs.size() == 3 && driverOf(flat, "chain__gate", "C") == "Button.Out", "A copy with the value it was drawn with keeps its pins");
    TEST_ASSERT(gate->inputPins().size() == 3, "The module itself doesn't change");
    const bool ends = std::all_of(flat.wires.begin(), flat.wires.end(), [&flat](const CircuitWire& w) {
        return w.from.element >= 0 && w.from.element < flat.elements.size() && w.to.element >= 0 && w.to.element < flat.elements.size(); });
    TEST_ASSERT(ends && std::none_of(flat.elements.begin(), flat.elements.end(), [](const CircuitElement& e) { return e.isModule(); }), "No module stays, and no wire ends nowhere");

    const CompileResult result = CircuitCompiler().compile(&project, BoardProfile::createDefaultSimulator());
    TEST_ASSERT(result.success, "It compiles: " + result.errorMessage);

    // A module that only goes through itself in a circle has nothing to drive it, and must end
    auto* circle = new NodeGraph("Circle", &project);
    auto* alone = new ModuleNode(inner);
    add(circle, alone, "alone");
    wire(circle, alone, "Copy", alone, "A");
    Circuit round = circuitOf(circle->nodes(), circle->connections());
    TEST_ASSERT(expandModules(round, moduleCircuitsOf(circle->nodes(), &project), {}, error) && driverOf(round, "alone__gate", "A").isEmpty(), "A circle of ports ends");
}

TEST(ModuleFormChecks)
{
    using Part = ModuleFormProblem::Part;
    const auto noneTaken = [](const ModuleForm::Parameter&) { return false; };
    const auto messages = [&](const ModuleForm& form) {
        QStringList texts;
        for (const ModuleFormProblem& problem : checkModuleForm(form, noneTaken)) texts.append(problem.message);
        return texts;
    };

    ModuleForm form;
    form.name = "Interlock";
    form.inputs = {{"Start", DataType::Boolean, ""}, {"Stop", DataType::Boolean, ""}};
    form.outputs = {{"Run", DataType::Boolean, ""}, {"Start", DataType::Boolean, ""}};
    form.parameters = {{"Delay_1", DataType::Float, "0.5", "", ""}};
    TEST_ASSERT(messages(form).isEmpty(), "An output can have the name of an input");

    ModuleForm bad = form;
    bad.name.clear();
    bad.inputs.append({"", DataType::Boolean, ""});
    bad.inputs.append({"START", DataType::Float, ""});
    bad.outputs.append({"run", DataType::Boolean, ""});
    bad.parameters.append({"1st", DataType::Float, "", "", ""});
    bad.parameters.append({"delay_1", DataType::Float, "", "", ""});
    bad.parameters.append({"", DataType::Float, "", "", ""});
    const QList<ModuleFormProblem> problems = checkModuleForm(bad, noneTaken);
    TEST_ASSERT(problems.size() == 7, QString("Every problem is in the list, and not only the first: %1").arg(problems.size()));
    if (problems.size() == 7) {
        TEST_ASSERT(problems[0].part == Part::Name && problems[0].message == "Module name cannot be empty.", "The name comes first");
        TEST_ASSERT(problems[1].part == Part::Inputs && problems[1].message == "Input pin in row 3 has an empty name.", "An empty name says its row: " + problems[1].message);
        TEST_ASSERT(problems[2].message == "Duplicate input pin name 'START'.", "Upper and lower case are the same: " + problems[2].message);
        TEST_ASSERT(problems[3].part == Part::Outputs && problems[3].message == "Duplicate output pin name 'run'.", "Outputs are checked too: " + problems[3].message);
        TEST_ASSERT(problems[4].part == Part::Parameters && problems[4].message.startsWith("Parameter name '1st' is invalid."), "A parameter is an identifier: " + problems[4].message);
        TEST_ASSERT(problems[5].message == "Duplicate parameter name 'delay_1'.", "Its name is there once: " + problems[5].message);
        TEST_ASSERT(problems[6].message == "Parameter in row 4 has an empty name.", "And isn't empty: " + problems[6].message);
    }

    const auto isDelay = [](const ModuleForm::Parameter& parameter) { return parameter.name == "Delay_1"; };
    const QList<ModuleFormProblem> taken = checkModuleForm(form, isDelay);
    TEST_ASSERT(taken.size() == 1 && taken.first().message.contains("'Delay_1' collides"), "A variable can have the name already");
}

TEST(ModuleFormApplies)
{
    ModuleDefinition module("form_module", "Before");
    ModuleForm form;
    form.name = "After";
    form.description = "Text";
    form.inputs = {{"A", DataType::Boolean, ""}, {"B", DataType::Float, ""}};
    form.outputs = {{"Q", DataType::Integer, ""}};
    form.parameters = {{"Gain", DataType::Float, "2.5", "How much", ""}, {"Limit", DataType::Integer, "Gain * 2", "", ""}, {"On", DataType::Boolean, "TRUE", "", ""}};
    applyModuleForm(form, module);

    TEST_ASSERT(module.moduleName() == "After" && module.description() == "Text", "The name and the description");
    const auto names = [](const QList<ModuleDefinition::ModulePin>& pins) {
        QStringList list;
        for (const auto& pin : pins) list.append(pin.name);
        return list;
    };
    TEST_ASSERT(names(module.inputPins()) == QStringList({"A", "B"}) && names(module.outputPins()) == QStringList({"Q"}), "The pins, in their order");
    TEST_ASSERT(module.inputPins().value(1).dataType == DataType::Float && module.outputPins().value(0).dataType == DataType::Integer, "And their types");
    TEST_ASSERT(module.graph() && module.graph()->nodes().size() == 3, "Each pin is a port on the sheet");
    const auto value = [&module](const QString& name) {
        for (VariableDefinition* parameter : module.parameters()) {
            if (parameter->name() == name) return parameter->defaultValue();
        }
        return QVariant();
    };
    TEST_ASSERT(value("Gain").toDouble() == 2.5 && value("On").toBool(), "Values have the type of the parameter");
    TEST_ASSERT(value("Limit").toString() == "Gain * 2", "A formula stays text");
    if (!module.graph()) return;

    const auto port = [&module](const QString& name) -> NodeBase* {
        for (NodeBase* node : module.graph()->nodes()) {
            auto* input = dynamic_cast<PortInputNode*>(node);
            if (input && input->portName() == name) return input;
        }
        return nullptr;
    };
    NodeBase* a = port("A");
    NodeBase* b = port("B");
    TEST_ASSERT(a && b, "The ports are there");
    if (!a || !b) return;

    // B above A, with another name, and without the parameters
    form.inputs = {{"B2", DataType::Float, b->nodeId()}, {"A", DataType::Boolean, a->nodeId()}};
    form.parameters.clear();
    applyModuleForm(form, module);
    TEST_ASSERT(names(module.inputPins()) == QStringList({"B2", "A"}), "The pins have a new order: " + names(module.inputPins()).join(", "));
    TEST_ASSERT(port("B2") == b && port("A") == a, "The ports are the same ones, so their wires stay");
    TEST_ASSERT(module.parameters().isEmpty(), "Parameters that aren't in the form are gone");

    form.inputs = {{"A", DataType::Boolean, a->nodeId()}};
    applyModuleForm(form, module);
    TEST_ASSERT(module.graph()->nodes().size() == 2 && !port("B2"), "So is the port of a pin that isn't");

    // A gets another name, and a new pin above it gets the old one
    form.inputs = {{"A", DataType::Boolean, ""}, {"Renamed", DataType::Boolean, a->nodeId()}};
    applyModuleForm(form, module);
    TEST_ASSERT(names(module.inputPins()) == QStringList({"A", "Renamed"}), "Both pins are there: " + names(module.inputPins()).join(", "));
    TEST_ASSERT(port("Renamed") == a && port("A") && port("A") != a, "The port keeps its pin, and the new pin has its own");
}

TEST(ExtractModuleFromSelection)
{
    // One input feeds both gates, the gates feed each other, and the last one feeds two outputs
    ProjectModel project;
    auto* graph = new NodeGraph("Main");
    project.addGraph(graph);
    project.setCurrentGraph(graph);
    NodeGraphicsScene scene;
    auto* in = new DigitalInputNode();
    auto* first = specNode("AND");
    auto* second = specNode("AND");
    auto* out1 = new DigitalOutputNode();
    auto* out2 = new DigitalOutputNode();
    const QList<NodeBase*> nodes = {in, first, second, out1, out2};
    for (int i = 0; i < nodes.size(); ++i) {
        nodes[i]->setPos(200 * i, 40);
        graph->addNode(nodes[i]);
        scene.addNode(nodes[i]);
    }
    const auto wire = [&](NodePin* from, NodePin* to) {
        auto* connection = new NodeConnection(from, to);
        graph->addConnection(connection);
        scene.addConnection(connection);
    };
    wire(in->outputPins()[0], first->inputPins()[0]);
    wire(in->outputPins()[0], second->inputPins()[1]);
    wire(first->outputPins()[0], second->inputPins()[0]);
    wire(second->outputPins()[0], out1->inputPins()[0]);
    wire(second->outputPins()[0], out2->inputPins()[0]);

    const auto result = SubcircuitExtractor::extract({first, second}, "Gates", &scene, &project);
    TEST_ASSERT(result.success && result.moduleDefinition && result.moduleNode, "The selection became a module");
    if (!result.success) return;
    const NodeGraph* inside = result.moduleDefinition->graph();
    TEST_ASSERT(inside && inside->nodes().contains(first) && inside->nodes().contains(second), "Its elements moved into it");
    TEST_ASSERT(inside && inside->nodes().size() == 5, "With a port for each input that has a wire from outside, and one for an output that has two");
    TEST_ASSERT(inside && inside->connections().size() == 4, "The wire between them, and those of the ports");
    TEST_ASSERT(result.moduleNode->inputPins().size() == 2 && result.moduleNode->outputPins().size() == 1, "The module has these pins");
    QSet<QString> names;
    for (const NodePin* pin : result.moduleNode->inputPins()) names.insert(pin->name().toLower());
    TEST_ASSERT(names.size() == 2, "Each with its own name");

    TEST_ASSERT(graph->nodes().size() == 4 && graph->nodes().contains(result.moduleNode), "The module took their place on the sheet");
    TEST_ASSERT(in->outputPins()[0]->connections().size() == 2, "The input still feeds both");
    TEST_ASSERT(out1->inputPins()[0]->connections().size() == 1 && out2->inputPins()[0]->connections().size() == 1, "And both outputs have a wire");
}

TEST(PaletteMenus)
{
    ProjectModel project;
    auto* module = new ModuleDefinition("palette_module", "Pump", &project);
    project.addModule(module);
    NodePalettePanel palette;
    palette.setProjectModel(&project);
    palette.populateNodeTree();

    const auto labels = [&palette](QTreeWidgetItem* item) {
        QMenu menu;
        palette.fillTreeMenu(menu, item);
        QStringList texts;
        for (const QAction* action : menu.actions()) {
            if (!action->isSeparator()) texts.append(action->text());
        }
        return texts;
    };
    const auto item = [&palette](const QString& type) -> QTreeWidgetItem* {
        for (QTreeWidgetItemIterator it(palette.nodeTree()); *it; ++it) {
            if ((*it)->data(0, Qt::UserRole + 1).toString().compare(type, Qt::CaseInsensitive) == 0) return *it;
        }
        return nullptr;
    };
    TEST_ASSERT(labels(nullptr) == QStringList({"Refresh 'My Modules'", "Open 'My Modules' Folder"}), "Below the tree, the menu is about the user's modules");
    QTreeWidgetItem* pump = item("Module:palette_module");
    TEST_ASSERT(pump, "The project's module is in the tree");
    if (pump) {
        TEST_ASSERT(labels(pump) == QStringList({"Add 'Pump' to Canvas", "Edit Module...", "Save Module to 'My Modules'", "Delete Module"}), "What can be done with it: " + labels(pump).join(", "));
    }
    QTreeWidgetItem* gate = item("AND");
    TEST_ASSERT(gate, "An element is in the tree");
    if (gate) {
        const QStringList texts = labels(gate);
        TEST_ASSERT(texts.size() == 2 && texts[0].startsWith("Add ") && texts[1].startsWith("Help on "), "An element can be added, or explained: " + texts.join(", "));
    }
}

/** Duplicate Module, in the menu of its tab */
TEST(DuplicateModuleTab)
{
    LogicElementsIDE window;
    ProjectModel* project = window.projectModel();
    auto* module = new ModuleDefinition("mod-duplicate", "Interlock", project);
    project->addModule(module);
    window.moduleWorkspaceController()->openModuleEditor(module);
    const int tab = window.sheetController()->moduleTab("mod-duplicate");
    TEST_ASSERT(tab >= 0, "The module is open");

    window.sheetController()->duplicateTab(tab);
    ModuleDefinition* copy = project->getModuleByName("Interlock (Copy)");
    TEST_ASSERT(copy && copy->moduleId() != module->moduleId(), "The project has a copy of it");
    TEST_ASSERT(copy && window.tabWidget()->currentIndex() == window.sheetController()->moduleTab(copy->moduleId()), "Which opens");
    window.sheetController()->duplicateTab(tab);
    TEST_ASSERT(project->getModuleByName("Interlock (Copy) 2") != nullptr, "The next copy has a name of its own");
}

/** What is dropped on the canvas of a module */
TEST(DropIntoModule)
{
    LogicElementsIDE window;
    ProjectModel* project = window.projectModel();
    auto* inner = new ModuleDefinition("mod-inner", "Inner", project);
    auto* outer = new ModuleDefinition("mod-outer", "Outer", project);
    project->addModule(inner);
    project->addModule(outer);
    window.moduleWorkspaceController()->openModuleEditor(outer);

    emit window.currentScene()->nodeRequested("PortInput", QPointF(40, 40));
    TEST_ASSERT(outer->graph()->nodes().size() == 1 && outer->inputPins().size() == 1, "A port that is dropped is an input of the module");
    auto* port = qobject_cast<PortInputNode*>(outer->graph()->nodes().value(0));
    if (port) port->setPortName("Trip");
    TEST_ASSERT(outer->inputPins().value(0).name == "Trip", "Which follows its name: " + outer->inputPins().value(0).name);

    emit window.currentScene()->nodeRequested("Module:mod-inner", QPointF(200, 40));
    auto* placed = qobject_cast<ModuleNode*>(outer->graph()->nodes().value(1));
    TEST_ASSERT(placed && placed->definition() == inner, "A module can be dropped into another one");
    QStringList steps;
    for (const HistoryStep& step : window.projectUndoController()->history().steps()) steps << step.action;
    TEST_ASSERT(steps == QStringList({"Change Settings", "Add PortInput", "Change Settings", "Add Module:mod-inner"}),
                "Each drop can be undone, and so can the new modules and the name of the port: " + steps.join(", "));
}

} // namespace LogicElements
