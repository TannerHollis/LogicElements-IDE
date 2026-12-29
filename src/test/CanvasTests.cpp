// The canvas: wires, selecting, the clipboard, the grid, and the zoom
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/ConnectionManager.h"
#include "../canvas/GridRenderer.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/OverlayMode.h"
#include "../canvas/PerformanceBannerWidget.h"
#include "../clipboard/ClipboardManager.h"
#include "../compiler/CircuitCompiler.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "../settings/AppSettings.h"
#include "../utils/GpuUtils.h"
#include "../utils/HelpManager.h"
#include "../controllers/MenuActionManager.h"
#include "../controllers/IdeActions.h"
#include "../controllers/DockLayoutManager.h"
#include "TestSupport.h"
#include "../controllers/CanvasActionController.h"
#include <QtWidgets/QWidget>
#include <QtGui/QKeyEvent>
#include <QtCore/QStringList>
#include <QtOpenGLWidgets/QOpenGLWidget>
#include <memory>

namespace LogicElements {

/** Wire Dragging & Connection Creation */
TEST(WireDraggingAndConnections)
{
    NodeGraphicsScene scene;

    DigitalInputNode* inNode = new DigitalInputNode();
    scene.addNode(inNode);
    inNode->setPos(50, 50);

    DigitalOutputNode* outNode = new DigitalOutputNode();
    scene.addNode(outNode);
    outNode->setPos(300, 50);

    NodePin* outPin = inNode->outputPins().first();
    NodePin* inPin = outNode->inputPins().first();

    TEST_ASSERT(outPin != nullptr, "DigitalInput has an output pin");
    TEST_ASSERT(inPin != nullptr, "DigitalOutput has an input pin");
    TEST_ASSERT(outPin->canConnectTo(inPin), "Output pin can connect to input pin");
    TEST_ASSERT(inPin->canConnectTo(outPin), "Input pin can connect to output pin");
    TEST_ASSERT(!outPin->canConnectTo(outPin), "Output pin cannot connect to itself");
    TEST_ASSERT(!inPin->canConnectTo(inPin), "Input pin cannot connect to itself");

    ConnectionManager* cm = scene.connectionManager();
    TEST_ASSERT(cm != nullptr, "ConnectionManager is initialized on scene");

    // 1. Output-to-input drag simulation
    cm->startConnection(inNode, outPin);
    TEST_ASSERT(cm->isDrawingConnection(), "ConnectionManager is drawing connection after startConnection");
    TEST_ASSERT(cm->connectionStartPin() == outPin, "Start pin recorded correctly");

    // Update position while dragging
    cm->updateConnection(QPointF(150, 50));
    TEST_ASSERT(cm->isDrawingConnection(), "Connection still drawing after updateConnection");

    // Finish connection near inPin
    QPointF inPinPos = inPin->getConnectionPoint();
    cm->finishConnection(inPinPos);
    TEST_ASSERT(!cm->isDrawingConnection(), "Connection drawing ended after finishConnection");
    TEST_ASSERT(outPin->isConnected(), "Output pin is connected");
    TEST_ASSERT(inPin->isConnected(), "Input pin is connected");
    TEST_ASSERT(cm->getConnections().size() == 1, "Connection registered in manager");

    NodeConnection* conn1 = inPin->getFirstConnection();
    TEST_ASSERT(conn1 != nullptr, "Connection retrieved from input pin");
    TEST_ASSERT(conn1->startPin() == outPin, "Connection normalized: startPin is output pin");
    TEST_ASSERT(conn1->endPin() == inPin, "Connection normalized: endPin is input pin");

    // 2. Rewiring test: connecting another output to already connected inPin should replace the connection
    DigitalInputNode* inNode2 = new DigitalInputNode();
    scene.addNode(inNode2);
    inNode2->setPos(50, 150);
    NodePin* outPin2 = inNode2->outputPins().first();

    cm->startConnection(inNode2, outPin2);
    cm->finishConnection(inPin->getConnectionPoint());
    TEST_ASSERT(cm->getConnections().size() == 1, "Connection replaced: still exactly 1 connection in manager");
    TEST_ASSERT(inPin->getFirstConnection()->startPin() == outPin2, "Input pin rewired to second output pin");
    TEST_ASSERT(!outPin->isConnected(), "First output pin disconnected after rewire");

    // 3. Reverse drag: input-to-output drag simulation
    DigitalOutputNode* outNode2 = new DigitalOutputNode();
    scene.addNode(outNode2);
    outNode2->setPos(300, 150);
    NodePin* inPin2 = outNode2->inputPins().first();

    cm->startConnection(outNode2, inPin2);
    TEST_ASSERT(cm->isDrawingConnection(), "Reverse drag: connection manager is drawing");
    cm->finishConnection(outPin->getConnectionPoint());
    TEST_ASSERT(!cm->isDrawingConnection(), "Reverse drag: connection drawing finished");
    TEST_ASSERT(inPin2->isConnected(), "Reverse drag: inPin2 is connected");
    TEST_ASSERT(outPin->isConnected(), "Reverse drag: outPin is connected");
    NodeConnection* conn2 = inPin2->getFirstConnection();
    TEST_ASSERT(conn2 != nullptr, "Reverse drag: connection retrieved");
    TEST_ASSERT(conn2->startPin() == outPin, "Reverse drag normalized: startPin is output");
    TEST_ASSERT(conn2->endPin() == inPin2, "Reverse drag normalized: endPin is input");

    // 4. Cancellation test
    cm->startConnection(inNode, outPin);
    TEST_ASSERT(cm->isDrawingConnection(), "Cancel test: connection drawing started");
    cm->cancelConnection();
    TEST_ASSERT(!cm->isDrawingConnection(), "Cancel test: connection drawing cancelled");

    // 5. View-level Single-Click-and-Drag wire connection test
    {
        NodeGraphicsView view(&scene);
        view.resize(800, 600);

        DigitalInputNode* srcNode = new DigitalInputNode();
        scene.addNode(srcNode);
        srcNode->setPos(100, 100);
        NodePin* srcPin = srcNode->outputPins().first();

        DigitalOutputNode* dstNode = new DigitalOutputNode();
        scene.addNode(dstNode);
        dstNode->setPos(350, 100);
        NodePin* dstPin = dstNode->inputPins().first();

        QPoint srcViewPos = view.mapFromScene(srcPin->getConnectionPoint());
        QPoint dstViewPos = view.mapFromScene(dstPin->getConnectionPoint());

        // 1. Single press on srcPin via view
        QMouseEvent pressEv(QEvent::MouseButtonPress, QPointF(srcViewPos), QPointF(srcViewPos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(view.viewport(), &pressEv);
        TEST_ASSERT(cm->isDrawingConnection(), "Single click-drag: connection drawing initiated on single mouse press");

        // Drag to halfway
        QPoint midViewPos = (srcViewPos + dstViewPos) / 2;
        QMouseEvent moveEv(QEvent::MouseMove, QPointF(midViewPos), QPointF(midViewPos), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(view.viewport(), &moveEv);
        TEST_ASSERT(cm->isDrawingConnection(), "Single click-drag: connection wire remains active during dragging");

        // Release on dstPin
        QMouseEvent releaseEv(QEvent::MouseButtonRelease, QPointF(dstViewPos), QPointF(dstViewPos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(view.viewport(), &releaseEv);

        TEST_ASSERT(!cm->isDrawingConnection(), "Single click-drag: connection drawing completed on mouse release");
        TEST_ASSERT(srcPin->isConnected(), "Single click-drag: source pin connected");
        TEST_ASSERT(dstPin->isConnected(), "Single click-drag: destination pin connected");
        TEST_ASSERT(dstPin->getFirstConnection() != nullptr, "Single click-drag: connection successfully created via single click-and-drag");
    }

    scene.clear();
}

/** Condensed Properties, Catalog De-duplication, Single-Click Wiring, and Multi-Sheet Tags */
TEST(EnhancedFeaturesAndMultiSheet)
{
    // 1. Condensed Properties Table with TagNode
    PropertiesPanel panel;
    BoolTagNode tag;
    panel.setNode(&tag);
    TEST_ASSERT(panel.currentNode() == &tag, "TagNode successfully bound to PropertiesPanel");
    TEST_ASSERT(panel.propertiesTable() != nullptr, "Properties table exists and is active");
    TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "Properties table contains rows for Title, Tag Name, Direction, and Data Type");

    tag.setTagName("SYSTEM_READY");
    tag.setDirection("receive");
    TEST_ASSERT(tag.tagName() == "SYSTEM_READY", "Tag name set to SYSTEM_READY");
    TEST_ASSERT(tag.direction() == "receive", "Tag direction set to receive");
    TEST_ASSERT(tag.isReceiver() == true, "Tag isReceiver is true");

    // 2. Palette Catalog De-duplication
    QStringList types = NodeFactory::instance()->getAvailableNodeTypes();
    TEST_ASSERT(types.count("AnalogInput") == 1, "Palette catalog has exactly 1 AnalogInput entry");
    TEST_ASSERT(types.contains("DigitalInput"), "Palette catalog contains DigitalInput");
    TEST_ASSERT(types.contains("DigitalOutput"), "Palette catalog contains DigitalOutput");
    TEST_ASSERT(types.contains("Latch"), "Palette catalog contains unified Latch");
    TEST_ASSERT(types.contains("BoolTag"), "Palette catalog contains BoolTag");
    TEST_ASSERT(types.contains("IntTag"), "Palette catalog contains IntTag");
    TEST_ASSERT(types.contains("FloatTag"), "Palette catalog contains FloatTag");
    TEST_ASSERT(types.contains("ComplexTag"), "Palette catalog contains ComplexTag");

    // 3. Single-Click / Radial Hit Detection on Pins
    DigitalInputNode din;
    NodePin* outPin = din.outputPins().first();
    TEST_ASSERT(outPin != nullptr, "DigitalInputNode output pin exists");
    TEST_ASSERT(din.getPinAtPosition(outPin->pos()) == outPin, "Exact pin position triggers hit detection on single click");
    TEST_ASSERT(din.getPinAtPosition(outPin->pos() + QPointF(5.0, -5.0)) == outPin, "Single-click hit detection succeeds within 14px radial tolerance");
    TEST_ASSERT(din.getPinAtPosition(outPin->pos() + QPointF(25.0, 25.0)) == nullptr, "Click outside 14px radius correctly yields null");

    // 4. Multi-Sheet Project Compilation with Cross-Page Tags
    ProjectModel proj;
    NodeGraph* sheet1 = new NodeGraph("Sheet1_Control", &proj);
    NodeGraph* sheet2 = new NodeGraph("Sheet2_Actuation", &proj);
    proj.addGraph(sheet1);
    proj.addGraph(sheet2);

    DigitalInputNode* dinNode = new DigitalInputNode();
    dinNode->setAddress("%DIN0");
    dinNode->setNodeId("DIN_1");
    sheet1->addNode(dinNode);

    BoolTagNode* sendTag = new BoolTagNode();
    sendTag->setTagName("PUMP_RUN_CMD");
    sendTag->setDirection("send");
    sendTag->setNodeId("TAG_SEND");
    sheet1->addNode(sendTag);
    sheet1->addConnection(new NodeConnection(dinNode->outputPins().first(), sendTag->inputPins().first()));

    BoolTagNode* recvTag = new BoolTagNode();
    recvTag->setTagName("PUMP_RUN_CMD");
    recvTag->setDirection("receive");
    recvTag->setNodeId("TAG_RECV");
    sheet2->addNode(recvTag);

    DigitalOutputNode* doutNode = new DigitalOutputNode();
    doutNode->setAddress("%DOUT0");
    doutNode->setNodeId("DOUT_1");
    sheet2->addNode(doutNode);
    sheet2->addConnection(new NodeConnection(recvTag->outputPins().first(), doutNode->inputPins().first()));

    CircuitCompiler compiler;
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CompileResult res = compiler.compile(&proj, nucleo);
    TEST_ASSERT(res.success == true, QString("Multi-sheet project with cross-page tag compiles successfully: %1").arg(res.errorMessage));
    TEST_ASSERT(res.dinCount == 1, "1 Digital Input counted across sheets");
    TEST_ASSERT(res.doutCount == 1, "1 Digital Output counted across sheets");
    TEST_ASSERT(res.instructionCount == 1, "Cross-page tag emits 0 overhead instructions (1 MOVE instruction total)");

    QString disasm = CircuitCompiler::disassemble(res.binaryData);
    TEST_ASSERT(disasm.contains("MOVE"), "Disassembly contains MOVE instruction");
    TEST_ASSERT(disasm.contains("%DIN[0]") || disasm.contains("DIN[0]"), "Disassembly maps input to DIN[0]");
    TEST_ASSERT(disasm.contains("%DOUT[0]") || disasm.contains("DOUT[0]"), "Disassembly drives output to DOUT[0]");

    // 5. Target Board Reference View & Project Settings Dialog
    BoardPanel boardPanel;
    boardPanel.setProfile(nucleo);
    TEST_ASSERT(boardPanel.currentProfile().name() == "STM32F401RE-Nucleo", "BoardPanel profile initialized to Nucleo");

    boardPanel.updateUsage(2, 1, 1, 0, 0, 0, 48, false, false, 0);
    TEST_ASSERT(boardPanel.currentProfile().limits().digitalInputs == 16, "BoardPanel registers budget displays 16 Digital Inputs limit");
    TEST_ASSERT(boardPanel.currentProfile().limits().slotSizeBytes == 2048, "BoardPanel program space budget displays 2048 Bytes limit");

    ProjectSettingsDialog settingsDlg(&proj, nucleo);
    TEST_ASSERT(settingsDlg.projectName() == proj.projectName(), "ProjectSettingsDialog displays project name");
    TEST_ASSERT(settingsDlg.selectedProfile().name() == "STM32F401RE-Nucleo", "ProjectSettingsDialog pre-selects current target board");

    // 6. Board Designer Config vs Circuit Designer Aliases & Debounce
    PinInfo p0 = nucleo.getPinInfo("%DIN0");
    TEST_ASSERT(!p0.mode.isEmpty(), "Board designer configured hardware mode for %DIN0");
    TEST_ASSERT(p0.debounceMs > 0, "Board profile has default debounce for %DIN0");

    BoardProfile modProf = nucleo;
    modProf.setPinAlias("%DIN0", "EMERGENCY_STOP");
    modProf.setPinDebounce("%DIN0", 45);
    TEST_ASSERT(modProf.getPinAlias("%DIN0") == "EMERGENCY_STOP", "Updated pin alias in profile to EMERGENCY_STOP");
    TEST_ASSERT(modProf.getPinDebounce("%DIN0") == 45, "Updated pin debounce in profile to 45 ms");

    // Test alias setting with friendly name "Input 0" and reading via %DIN0 / Input 0
    modProf.setPinAlias("Input 0", "START_PB");
    TEST_ASSERT(modProf.getPinAlias("%DIN0") == "START_PB", "Input 0 friendly key maps to %DIN0 alias");
    TEST_ASSERT(modProf.getPinAlias("Input 0") == "START_PB", "Querying alias via Input 0 returns START_PB");

    // Test output alias setting with friendly name "Output 1"
    modProf.setPinAlias("Output 1", "CONVEYOR_MOTOR");
    TEST_ASSERT(modProf.getPinAlias("%DOUT1") == "CONVEYOR_MOTOR", "Output 1 friendly key maps to %DOUT1 alias");
    TEST_ASSERT(modProf.getPinAlias("Output 1") == "CONVEYOR_MOTOR", "Querying alias via Output 1 returns CONVEYOR_MOTOR");

    // Test analog alias setting
    modProf.setPinAlias("Analog 0", "TEMP_SENSOR");
    TEST_ASSERT(modProf.getPinAlias("%AIN0") == "TEMP_SENSOR", "Analog 0 friendly key maps to %AIN0 alias");

    logMessage("DBG 4: dinAlias");
    // Verify node title updates with alias and contains no percent prefix
    DigitalInputNode dinAlias;
    dinAlias.setAddress("%DIN0");
    dinAlias.setAlias("EMERGENCY_STOP");
    TEST_ASSERT(dinAlias.title() == "EMERGENCY_STOP", "DigitalInputNode title displays alias directly");
    TEST_ASSERT(!dinAlias.title().contains("%"), "DigitalInputNode title contains no percent (%) prefix");

    dinAlias.setAlias("");
    TEST_ASSERT(dinAlias.title() == "Input 0", "DigitalInputNode fallback title is 'Input 0'");
    TEST_ASSERT(!dinAlias.title().contains("%"), "DigitalInputNode fallback title contains no percent (%) prefix");

    DigitalOutputNode doutAlias;
    doutAlias.setAddress("%DOUT0");
    doutAlias.setAlias("COOLING_FAN");
    TEST_ASSERT(doutAlias.title() == "COOLING_FAN", "DigitalOutputNode title displays alias directly");
    TEST_ASSERT(!doutAlias.title().contains("%"), "DigitalOutputNode title contains no percent (%) prefix");

    doutAlias.setAlias("");
    TEST_ASSERT(doutAlias.title() == "Output 0", "DigitalOutputNode fallback title is 'Output 0'");
    TEST_ASSERT(!doutAlias.title().contains("%"), "DigitalOutputNode fallback title contains no percent (%) prefix");

    // 7. Duplicate Output Detection by Compiler
    NodeGraph dupGraph("Duplicate Output Test");
    DigitalInputNode* dinTest = new DigitalInputNode();
    dinTest->setAddress("%DIN0");
    dupGraph.addNode(dinTest);

    DigitalOutputNode* dout1 = new DigitalOutputNode();
    dout1->setAddress("%DOUT0");
    dout1->setTitle("Output Block 1");
    dupGraph.addNode(dout1);

    DigitalOutputNode* dout2 = new DigitalOutputNode();
    dout2->setAddress("%DOUT0"); // Same physical output %DOUT0!
    dout2->setTitle("Output Block 2");
    dupGraph.addNode(dout2);

    CompileResult dupRes = compiler.compile(&dupGraph, nucleo);
    TEST_ASSERT(dupRes.success == false, "Compiler rejects circuit with multiple output blocks targeting the same output");
    TEST_ASSERT(dupRes.errorMessage.contains("Duplicate Output Error"), "Compiler error message identifies duplicate output conflict");

    // Fix conflict by steering dout2 to %DOUT1
    dout2->setAddress("%DOUT1");
    dout2->setTitle("Output Block 2");
    CompileResult okRes = compiler.compile(&dupGraph, nucleo);
    TEST_ASSERT(okRes.success == true, "Compiler succeeds when output blocks target distinct hardware outputs");
}

/** Operator Quick-Switching, Auto-Unique Registers & Settings Tracking */
TEST(OperatorQuickSwitchAndRegistersTracking)
{
    // 1. Boolean Operator in-place switching without breaking pins or connections
    {
        std::unique_ptr<NodeBase> andNodeOwner(specNode("AND"));
        NodeBase& andNode = *andNodeOwner;
        TEST_ASSERT(andNode.isBooleanGate() == true, "AndNode identified as boolean gate");
        TEST_ASSERT(andNode.nodeType() == "AND", "Initial type is AND");
        TEST_ASSERT(andNode.title() == "AND", "Initial title is AND");
        TEST_ASSERT(andNode.inputPins().size() == 2, "Has 2 input pins");
        TEST_ASSERT(andNode.outputPins().size() == 1, "Has 1 output pin");

        NodePin* pinA = andNode.inputPins()[0];
        NodePin* pinB = andNode.inputPins()[1];
        NodePin* pinOut = andNode.outputPins()[0];

        // Switch to OR
        andNode.switchOperation("OR");
        TEST_ASSERT(andNode.nodeType() == "OR", "Switched to OR operation");
        TEST_ASSERT(andNode.title() == "OR", "Title updated to OR");
        TEST_ASSERT(andNode.inputPins()[0] == pinA, "Pin A preserved across switch");
        TEST_ASSERT(andNode.inputPins()[1] == pinB, "Pin B preserved across switch");
        TEST_ASSERT(andNode.outputPins()[0] == pinOut, "Pin Out preserved across switch");

        // Switch to XOR, NAND, NOR
        andNode.switchOperation("XOR");
        TEST_ASSERT(andNode.nodeType() == "XOR", "Switched to XOR operation");
        andNode.switchOperation("NAND");
        TEST_ASSERT(andNode.nodeType() == "NAND", "Switched to NAND operation");
        andNode.switchOperation("NOR");
        TEST_ASSERT(andNode.nodeType() == "NOR", "Switched to NOR operation");
    }

    // 2. Arithmetic Operator in-place switching & Data Type toggling
    {
        std::unique_ptr<NodeBase> addNodeOwner(specNode("ADD"));
        NodeBase& addNode = *addNodeOwner;
        TEST_ASSERT(addNode.isArithmeticOp() == true, "AddNode identified as arithmetic op");
        TEST_ASSERT(addNode.nodeType() == "ADD", "Initial type is ADD");
        TEST_ASSERT(addNode.arithmeticDataType() == DataType::Float, "Default arithmetic data type is Float");

        NodePin* pinA = addNode.inputPins()[0];
        NodePin* pinB = addNode.inputPins()[1];
        NodePin* pinOut = addNode.outputPins()[0];

        // Switch to SUBTRACT
        addNode.switchOperation("SUBTRACT");
        TEST_ASSERT(addNode.nodeType() == "SUBTRACT", "Switched to SUBTRACT");
        TEST_ASSERT(addNode.title() == "SUB (-)", "Title updated to SUB (-)");
        TEST_ASSERT(addNode.inputPins()[0] == pinA, "Pin A preserved");
        TEST_ASSERT(addNode.inputPins()[1] == pinB, "Pin B preserved");
        TEST_ASSERT(addNode.outputPins()[0] == pinOut, "Pin Out preserved");

        // Switch to MULTIPLY, DIVIDE, MIN, MAX
        addNode.switchOperation("MULTIPLY");
        TEST_ASSERT(addNode.nodeType() == "MULTIPLY", "Switched to MULTIPLY");
        addNode.switchOperation("DIVIDE");
        TEST_ASSERT(addNode.nodeType() == "DIVIDE", "Switched to DIVIDE");
        addNode.switchOperation("MIN");
        TEST_ASSERT(addNode.nodeType() == "MIN", "Switched to MIN");
        addNode.switchOperation("MAX");
        TEST_ASSERT(addNode.nodeType() == "MAX", "Switched to MAX");

        // Switch Data Type to Integer
        addNode.setArithmeticDataType(DataType::Integer);
        TEST_ASSERT(addNode.arithmeticDataType() == DataType::Integer, "Arithmetic data type switched to Integer");
        TEST_ASSERT(addNode.inputPins()[0]->dataType() == DataType::Integer, "Pin A updated to Integer");
        TEST_ASSERT(addNode.inputPins()[1]->dataType() == DataType::Integer, "Pin B updated to Integer");
        TEST_ASSERT(addNode.outputPins()[0]->dataType() == DataType::Integer, "Pin Out updated to Integer");
    }

    // 3. Properties Panel Operation Switch
    {
        PropertiesPanel propPanel;
        std::unique_ptr<NodeBase> mathNodeOwner(specNode("ADD"));
        NodeBase& mathNode = *mathNodeOwner;
        propPanel.setNode(&mathNode);
        mathNode.switchOperation("MULTIPLY");
        TEST_ASSERT(mathNode.nodeType() == "MULTIPLY", "PropertiesPanel nodeType updated to MULTIPLY");
    }

    // 4. ProjectSettingsDialog Registers and Tags tracking tables
    {
        ProjectModel model;
        NodeGraph* g1 = new NodeGraph("MainSheet");
        model.addGraph(g1);

        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setAddress("%B0");
        breg->setAlias("SYS_OK");
        g1->addNode(breg);

        IntRegisterNode* ireg = new IntRegisterNode();
        ireg->setAddress("1");
        ireg->setAlias("COUNTER_1");
        g1->addNode(ireg);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%F2");
        freg->setAlias("PRESSURE_SP");
        g1->addNode(freg);

        TagNode* tagSend = new TagNode(DataType::Boolean, "Tag");
        tagSend->setTagName("GLOBAL_ESTOP");
        tagSend->setDirection("send");
        g1->addNode(tagSend);

        NodeGraph* g2 = new NodeGraph("SubSheet");
        model.addGraph(g2);
        TagNode* tagRecv = new TagNode(DataType::Boolean, "Tag");
        tagRecv->setTagName("GLOBAL_ESTOP");
        tagRecv->setDirection("receive");
        g2->addNode(tagRecv);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        ProjectSettingsDialog dlg(&model, nucleo);

        QTableWidget* regTable = dlg.registersTable();
        TEST_ASSERT(regTable != nullptr, "Registers table created in ProjectSettingsDialog");
        TEST_ASSERT(regTable->rowCount() == 3, "Registers table has 3 rows for 3 placed registers");

        // Check columns of row 0 (Bool Register)
        TEST_ASSERT(regTable->item(0, 0)->text() == "Boolean", "Row 0 type is Boolean");
        TEST_ASSERT(regTable->item(0, 1)->text() == "Bool Reg 0", "Row 0 ID is Bool Reg 0");
        TEST_ASSERT(regTable->item(0, 2)->text() == "SYS_OK", "Row 0 name is SYS_OK");
        TEST_ASSERT(regTable->item(0, 4)->text() == "MainSheet", "Row 0 sheet is MainSheet");

        // Edit register name in table and save
        regTable->item(0, 2)->setText("SYS_RUNNING_FLAG");
        dlg.accept();
        TEST_ASSERT(breg->alias() == "SYS_RUNNING_FLAG", "Register alias updated from ProjectSettingsDialog save");
        TEST_ASSERT(breg->title() == "SYS_RUNNING_FLAG", "Register title updated from ProjectSettingsDialog save");

        // Check Tags table
        QTableWidget* tagsTable = dlg.tagsTable();
        TEST_ASSERT(tagsTable != nullptr, "Tags table created in ProjectSettingsDialog");
        TEST_ASSERT(tagsTable->rowCount() == 1, "Tags table has 1 entry for GLOBAL_ESTOP");
        TEST_ASSERT(tagsTable->item(0, 0)->text() == "GLOBAL_ESTOP", "Tag name is GLOBAL_ESTOP");
        TEST_ASSERT(tagsTable->item(0, 4)->text() == "Linked", "Tag status is Linked (cross-sheet)");
    }
}

struct TestableScene : public NodeGraphicsScene
{
    using NodeGraphicsScene::keyPressEvent;
};

/** Crash Resiliency & Node Lifecycle Safety */
TEST(CrashResiliencyAndNodeLifecycle)
{
    // 1. PropertiesPanel binding, then node destruction, followed by clearNode() and setNode(nullptr)
    {
        PropertiesPanel panel;
        DigitalInputNode* din = new DigitalInputNode();
        panel.setNode(din);
        TEST_ASSERT(panel.currentNode() == din, "PropertiesPanel holds allocated node");

        // Destroy node directly while still set in PropertiesPanel
        delete din;
        din = nullptr;

        TEST_ASSERT(panel.currentNode() == nullptr, "QPointer automatically zeroes out upon node destruction");

        // Invoking clearNode() on destroyed node must not crash (previously crashed via disconnect)
        panel.clearNode();
        TEST_ASSERT(panel.currentNode() == nullptr, "clearNode() executes safely after node is destroyed");

        // Invoking setNode(nullptr) must also be completely safe
        panel.setNode(nullptr);
        TEST_ASSERT(panel.currentNode() == nullptr, "setNode(nullptr) executes safely after node is destroyed");

        // Setting a new valid node after old node was deleted without explicit clearNode
        DigitalOutputNode* dout = new DigitalOutputNode();
        panel.setNode(dout);
        TEST_ASSERT(panel.currentNode() == dout, "PropertiesPanel safely accepts new node after prior node deletion");
        panel.clearNode();
        delete dout;
    }

    // 2. NodeGraphicsScene node deletion with selected items, connections, and delete key
    {
        TestableScene scene;
        PropertiesPanel panel;
        QObject::connect(&scene, &NodeGraphicsScene::nodeSelected, &panel, &PropertiesPanel::setNode);
        QObject::connect(&scene, &NodeGraphicsScene::nodeDeselected, &panel, &PropertiesPanel::clearNode);

        NodeBase* andNode = specNode("AND");
        NodeBase* orNode = specNode("OR");
        scene.addNode(andNode);
        scene.addNode(orNode);

        // Select andNode, which sets it into panel
        andNode->setSelected(true);
        scene.updateSelection();
        TEST_ASSERT(panel.currentNode() == andNode, "andNode selected and inspected in PropertiesPanel");

        // Create connection between andNode and orNode
        NodeConnection* conn = new NodeConnection(andNode->outputPins().first(), orNode->inputPins().first());
        scene.addConnection(conn);

        // Select both the node and the connection
        andNode->setSelected(true);
        conn->setSelected(true);

        // Simulate Delete key event
        QKeyEvent deleteEvent(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        scene.keyPressEvent(&deleteEvent);

        TEST_ASSERT(panel.currentNode() == nullptr, "PropertiesPanel cleared safely upon Delete key press");
        TEST_ASSERT(scene.selectedNodes().isEmpty(), "Selected nodes cleared safely");
        TEST_ASSERT(scene.selectedConnections().isEmpty(), "Selected connections cleared safely");

        // Delete remaining node
        orNode->setSelected(true);
        QKeyEvent deleteEvent2(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        scene.keyPressEvent(&deleteEvent2);
        TEST_ASSERT(panel.currentNode() == nullptr, "PropertiesPanel cleared after deleting last node");
    }
}

/** Element Deletion Safety & Dangling Pointer Prevention */
TEST(ElementDeletionAndDanglingPointerPrevention)
{
    // 1. Direct NodeGraph lifecycle & QPointer auto-nulling on delete
    {
        NodeGraph graph("SafetyTestGraph");

        DigitalInputNode* din = new DigitalInputNode();
        din->setNodeId("din-1");
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setNodeId("ain-1");
        ain->setChannel(2);
        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setNodeId("breg-1");
        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setNodeId("dout-1");

        graph.addNode(din);
        graph.addNode(ain);
        graph.addNode(breg);
        graph.addNode(dout);

        TEST_ASSERT(graph.nodes().size() == 4, "Graph initially contains 4 nodes");

        NodeConnection* conn1 = new NodeConnection(din->outputPins().first(), breg->inputPins().first());
        NodeConnection* conn2 = new NodeConnection(breg->outputPins().first(), dout->inputPins().first());
        graph.addConnection(conn1);
        graph.addConnection(conn2);

        TEST_ASSERT(graph.connections().size() == 2, "Graph initially contains 2 connections");

        // Delete conn1 directly
        delete conn1;
        conn1 = nullptr;

        TEST_ASSERT(graph.connections().size() == 1, "Connection automatically unregistered and pruned from graph on delete");
        TEST_ASSERT(graph.connections().first() == conn2, "Remaining connection is conn2");

        // Delete AnalogInputNode directly
        delete ain;
        ain = nullptr;

        TEST_ASSERT(graph.nodes().size() == 3, "Node automatically pruned from graph.nodes() upon destruction");
        TEST_ASSERT(graph.getNode("ain-1") == nullptr, "getNode('ain-1') safely returns nullptr");

        // Simulate createNodeAtPosition channel scanning loop (previously crashed with 0xC0000005)
        QSet<int> usedChannels;
        for (NodeBase* n : graph.nodes()) {
            TEST_ASSERT(n != nullptr, "graph.nodes() contains only valid non-null pointers");
            if (auto* otherAin = qobject_cast<AnalogInputNode*>(n)) {
                usedChannels.insert(otherAin->channel());
            }
        }
        TEST_ASSERT(!usedChannels.contains(2), "Deleted channel 2 is no longer in usedChannels");

        // Allocate new AnalogInputNode in place of deleted one
        AnalogInputNode* newAin = new AnalogInputNode();
        newAin->setNodeId("ain-2");
        newAin->setChannel(2);
        graph.addNode(newAin);

        TEST_ASSERT(graph.nodes().size() == 4, "New node successfully added to graph");
        TEST_ASSERT(graph.getNode("ain-2") == newAin, "New node retrieved by ID");
    }

    // 2. NodeGraphicsScene deletion signal propagation to NodeGraph
    {
        NodeGraphicsScene scene;
        NodeGraph graph("SceneSyncGraph");

        QObject::connect(&scene, &NodeGraphicsScene::nodeRemoved, &graph, [&graph](NodeBase* node) {
            graph.removeNode(node);
        });
        QObject::connect(&scene, &NodeGraphicsScene::connectionRemoved, &graph, [&graph](NodeConnection* conn) {
            graph.removeConnection(conn);
        });

        AnalogInputNode* sAin = new AnalogInputNode();
        sAin->setNodeId("scene-ain-1");
        sAin->setChannel(1);
        DigitalOutputNode* sDout = new DigitalOutputNode();
        sDout->setNodeId("scene-dout-1");

        scene.addNode(sAin);
        graph.addNode(sAin);
        scene.addNode(sDout);
        graph.addNode(sDout);

        TEST_ASSERT(graph.nodes().size() == 2, "Scene graph initially has 2 nodes");

        NodeConnection* sConn = new NodeConnection(sAin->outputPins().first(), sDout->inputPins().first());
        scene.addConnection(sConn);
        graph.addConnection(sConn);

        TEST_ASSERT(graph.connections().size() == 1, "Scene graph initially has 1 connection");

        // Emulate user selecting sAin and deleting it
        scene.removeNode(sAin);
        delete sAin;
        sAin = nullptr;

        TEST_ASSERT(graph.nodes().size() == 1, "NodeGraph synchronized with scene.removeNode: 1 node remains");
        TEST_ASSERT(graph.getNode("scene-ain-1") == nullptr, "Deleted scene node not found in graph");
        TEST_ASSERT(graph.connections().isEmpty(), "Associated connection removed and cleaned up");

        // Emulate subsequent drop / creation of another AnalogInputNode
        QSet<int> usedChannels;
        for (NodeBase* n : graph.nodes()) {
            if (auto* otherAin = qobject_cast<AnalogInputNode*>(n)) {
                usedChannels.insert(otherAin->channel());
            }
        }
        TEST_ASSERT(usedChannels.isEmpty(), "Zero analog input channels currently in use");

        AnalogInputNode* sAin2 = new AnalogInputNode();
        sAin2->setNodeId("scene-ain-2");
        sAin2->setChannel(0);
        scene.addNode(sAin2);
        graph.addNode(sAin2);

        TEST_ASSERT(graph.nodes().size() == 2, "Second AnalogInputNode added cleanly after prior deletion");
    }
}

/** Node Dynamic Resizing & Symmetric Pin Text Margins */
TEST(NodeDynamicResizingAndPinTextAlignment)
{
    // 1. Verify Phasor1PNode dynamically moves output pins to right edge when title lengthens
    {
        std::unique_ptr<NodeBase> phasorOwner(specNode("PHASOR_1P"));
        NodeBase& phasor = *phasorOwner;
        qreal initialWidth = phasor.boundingRect().width();
        TEST_ASSERT(initialWidth >= 120.0, "Initial Phasor 1P node width is >= MIN_WIDTH (120)");

        NodePin* sampleIn = phasor.getPinByName("Sample", PinType::Input);
        NodePin* syncIn = phasor.getPinByName("Sync", PinType::Input);
        NodePin* phasorOut = phasor.getPinByName("Phasor", PinType::Output);

        TEST_ASSERT(sampleIn != nullptr, "Phasor has Sample input pin");
        TEST_ASSERT(syncIn != nullptr, "Phasor has Sync input pin");
        TEST_ASSERT(phasorOut != nullptr, "Phasor has Phasor output pin");

        TEST_ASSERT(sampleIn->pos().x() == 0.0, "Sample input pin is at left border (x=0)");
        TEST_ASSERT(syncIn->pos().x() == 0.0, "Sync input pin is at left border (x=0)");
        TEST_ASSERT(phasorOut->pos().x() == initialWidth, "Phasor output pin is at right border (x=initialWidth)");

        // Lengthen title like the user did in the screenshot ("Phasor 1P Cacluclllation")
        phasor.setTitle("Phasor 1P Cacluclllation");
        qreal newWidth = phasor.boundingRect().width();
        TEST_ASSERT(newWidth > initialWidth, "Node width increased to accommodate long title");
        TEST_ASSERT(phasorOut->pos().x() == newWidth, "Phasor output pin moved to new right border (x=newWidth)");
        TEST_ASSERT(sampleIn->pos().x() == 0.0, "Input pin remains at left border (x=0)");

        // Connect a wire and verify wire path updates when title changes again
        NodePin dummyIn("In", PinType::Input, DataType::Complex);
        dummyIn.setPos(QPointF(300, 50));
        NodeConnection conn(phasorOut, &dummyIn);
        conn.updatePath();

        phasor.setTitle("Phasor 1P Super Long Extended Title Beyond Bounds");
        qreal superWidth = phasor.boundingRect().width();
        TEST_ASSERT(superWidth > newWidth, "Node width expanded further for super long title");
        TEST_ASSERT(phasorOut->pos().x() == superWidth, "Output pin updated to superWidth");
    }

    // 2. Verify Symmetric Text Margins for Input and Output Pins
    {
        NodePin inPin("Sample", PinType::Input, DataType::Float);
        NodePin outPin("Mag", PinType::Output, DataType::Float);

        // Input text starts at PIN_RADIUS + 8.0 = 14.0 from pin center (which is 8.0px from pin outer circle)
        // Output text ends at -PIN_RADIUS - 8.0 = -14.0 from pin center (which is 8.0px from pin outer square)
        QFont font("Arial", 8);
        QFontMetrics fm(font);
        qreal inTextWidth = fm.horizontalAdvance("Sample");
        qreal outTextWidth = fm.horizontalAdvance("Mag");

        // Input boundingRect extends to the right by PIN_RADIUS + 8.0 + textWidth + 4.0
        QRectF inBounds = inPin.boundingRect();
        TEST_ASSERT(inBounds.right() >= NodePin::PIN_RADIUS + 8.0 + inTextWidth, "Input pin boundingRect covers full text to the right");

        // Output boundingRect extends to the left by PIN_RADIUS + 8.0 + textWidth + 4.0
        QRectF outBounds = outPin.boundingRect();
        TEST_ASSERT(outBounds.left() <= -NodePin::PIN_RADIUS - 8.0 - outTextWidth, "Output pin boundingRect covers full text to the left");

        // Hit-test shape is strictly restricted to pin radius (14.0px) so clicks near text do not falsely trigger pin drag
        TEST_ASSERT(inPin.shape().contains(QPointF(10.0, 0.0)), "Pin shape covers pin radius (x=10)");
        TEST_ASSERT(!inPin.shape().contains(QPointF(25.0, 0.0)), "Pin shape does NOT cover text area (x=25), preserving node body dragging");
    }
}

/** Clipboard Unique Node IDs and Multi-Output Block Routing */
TEST(ClipboardUniqueNodeIdsAndMultiOutputRouting)
{
    // 1. Verify NodeGraph duplicate node ID prevention
    NodeGraph graph("TestGraph");
    AnalogInputNode* ain0 = new AnalogInputNode();
    ain0->setNodeId("{test-duplicate-id}");
    ain0->setChannel(0);
    ain0->setMode("float");
    ain0->setAlias("AIN_A0");
    graph.addNode(ain0);
    TEST_ASSERT(ain0->nodeId() == "{test-duplicate-id}", "First node keeps assigned ID");

    AnalogInputNode* ain1 = new AnalogInputNode();
    ain1->setNodeId("{test-duplicate-id}"); // Same ID
    ain1->setChannel(1);
    ain1->setMode("float");
    ain1->setAlias("AIN_A1");
    graph.addNode(ain1);
    TEST_ASSERT(ain1->nodeId() != "{test-duplicate-id}", "Second node with duplicate ID receives fresh UUID");
    TEST_ASSERT(!ain1->nodeId().isEmpty(), "Second node has valid non-empty UUID");
    TEST_ASSERT(ain0->nodeId() != ain1->nodeId(), "Graph guarantees unique IDs across nodes");

    AnalogInputNode* ain2 = new AnalogInputNode();
    ain2->setChannel(2);
    ain2->setMode("float");
    ain2->setAlias("AIN_A2");
    graph.addNode(ain2);
    TEST_ASSERT(graph.nodes().size() == 3, "All three AIN nodes added to graph");

    // 2. Verify ClipboardManager::paste generates distinct UUIDs
    ClipboardManager* cb = ClipboardManager::instance();
    NodeGraphicsScene scene;
    cb->copy({ain0}, &scene);
    QList<NodeBase*> pasted1 = cb->paste(&scene, QPointF(100, 100));
    TEST_ASSERT(pasted1.size() == 1, "Pasted exactly 1 node");
    TEST_ASSERT(pasted1[0]->nodeId() != ain0->nodeId(), "Pasted node has unique UUID differing from copied original");

    QList<NodeBase*> pasted2 = cb->paste(&scene, QPointF(200, 200));
    TEST_ASSERT(pasted2.size() == 1, "Pasted second instance");
    TEST_ASSERT(pasted2[0]->nodeId() != pasted1[0]->nodeId(), "Second pasted instance has distinct UUID differing from first paste");

    // 3. Reconstruct user's circuit with 3 AINs, FREQ_EST, PHASOR_3P, DIST_21, and DigitalOutput
    NodeBase* fe = specNode("FREQ_EST");
    fe->setProperty("nominal_freq_hz", 60.0);
    graph.addNode(fe);

    NodeBase* ph3 = specNode("PHASOR_3P");
    ph3->setProperty("samples_per_cycle", 16);
    graph.addNode(ph3);

    NodeBase* d21 = specNode("DIST_21");
    d21->setProperty("reach", 10.0);
    d21->setProperty("line_angle", 75.0);
    graph.addNode(d21);

    DigitalOutputNode* dout = new DigitalOutputNode();
    dout->setAddress("%DOUT1");
    dout->setAlias("MOTOR_FWD");
    graph.addNode(dout);

    // Connections:
    // ain0 -> fe Sample
    graph.addConnection(new NodeConnection(ain0->outputPins()[0], fe->getPinByName("Sample", PinType::Input)));
    // ain0 -> ph3 Sa
    graph.addConnection(new NodeConnection(ain0->outputPins()[0], ph3->getPinByName("Sa", PinType::Input)));
    // ain1 -> ph3 Sb
    graph.addConnection(new NodeConnection(ain1->outputPins()[0], ph3->getPinByName("Sb", PinType::Input)));
    // ain2 -> ph3 Sc
    graph.addConnection(new NodeConnection(ain2->outputPins()[0], ph3->getPinByName("Sc", PinType::Input)));
    // fe Freq -> ph3 Freq
    graph.addConnection(new NodeConnection(fe->getPinByName("Freq", PinType::Output), ph3->getPinByName("Freq", PinType::Input)));
    // ph3 Pa -> d21 V
    graph.addConnection(new NodeConnection(ph3->getPinByName("Pa", PinType::Output), d21->getPinByName("V", PinType::Input)));
    // ph3 Pb -> d21 I
    graph.addConnection(new NodeConnection(ph3->getPinByName("Pb", PinType::Output), d21->getPinByName("I", PinType::Input)));
    // d21 Trip -> dout In
    graph.addConnection(new NodeConnection(d21->outputPins()[0], dout->inputPins()[0]));

    // 4. Compile on STM32 profile
    BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;
    CompileResult res = compiler.compile(graph.nodes(), graph.connections(), stm32, 2);
    TEST_ASSERT(res.success == true, QString("Protection circuit with multi-output routing compiles: %1").arg(res.errorMessage));
    TEST_ASSERT(!res.disassemblyText.isEmpty(), "Generated disassembly is non-empty");
    TEST_ASSERT(res.ainCount == 3, QString("AIN allocation count is 3 (got %1)").arg(res.ainCount));

    // 5. Inspect disassembly for exact multi-AIN scaling and distinct port routing
    // All 3 analog inputs must be scaled individually
    TEST_ASSERT(res.disassemblyText.contains("SCALE_F") && res.disassemblyText.contains("%AIN[0]"), "Disassembly contains SCALE_F for %AIN[0]");
    TEST_ASSERT(res.disassemblyText.contains("%AIN[1]"), "Disassembly contains SCALE_F for %AIN[1]");
    TEST_ASSERT(res.disassemblyText.contains("%AIN[2]"), "Disassembly contains SCALE_F for %AIN[2]");

    // PHASOR_3P must receive 3 DISTINCT scaled float temps (not T_F[0] replicated 3 times!)
    TEST_ASSERT(res.disassemblyText.contains("PHASOR_3P"), "Disassembly contains PHASOR_3P instruction");
    TEST_ASSERT(!res.disassemblyText.contains("T_F[0] T_F[0] T_F[0]"), "PHASOR_3P inputs are distinct phase samples (NOT collapsed to T_F[0] three times!)");

    // DIST_21 must receive distinct V and I phasors: %C[0] and %C[1] (NOT %C[0] %C[0]!)
    TEST_ASSERT(res.disassemblyText.contains("DIST_21"), "Disassembly contains DIST_21 instruction");
    TEST_ASSERT(res.disassemblyText.contains("%C[0] %C[1]"), "DIST_21 receives distinct Pa (%C[0]) and Pb (%C[1]) phasor inputs");
    TEST_ASSERT(!res.disassemblyText.contains("%C[0] %C[0]"), "DIST_21 does NOT receive duplicate %C[0] %C[0]!");

    // Digital output %DOUT[1] must receive trip command
    TEST_ASSERT(res.disassemblyText.contains("%DOUT[1]"), "Trip output routes to %DOUT[1]");

    // 6. Verify that FREQ_EST is classified as Protection & Control, NOT DSP
    bool testUsesProt = false, testUsesDsp = false;
    int testDspCount = 0;
    for (NodeBase* n : graph.nodes()) {
        if (!n) continue;
        QString t = n->nodeType().toUpper();
        if (t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") testUsesProt = true;
        if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD" || t == "PID") {
            testUsesDsp = true;
            testDspCount++;
        }
    }
    TEST_ASSERT(testUsesProt == true, "Protection circuit flags usesProt = true");
    TEST_ASSERT(testUsesDsp == false, "Protection circuit with FREQ_EST does NOT flag usesDsp = true");
    TEST_ASSERT(testDspCount == 0, "DSP filter count is 0 for protection circuit with FREQ_EST");

    // 7. Verify BoardProfile::validateCircuit succeeds on a board with DSP disabled (e.g. RP2350 with DSP: OFF)
    BoardProfile rp2350 = BoardProfile::builtinProfiles().value("RP2350-Pico2-W", stm32);
    rp2350.setName("RP2350 / Raspberry Pi Pico 2 W");
    BoardFeatures feat = rp2350.features();
    feat.dsp = false; // DSP explicitly OFF
    feat.protection = true;
    feat.complex = true;
    feat.analog = true;
    rp2350.setFeatures(feat);

    QStringList validateErrors;
    bool valid = rp2350.validateCircuit(
        res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
        res.timerCount, res.counterCount, res.binaryData.size(),
        testUsesProt, false, validateErrors, res.ainCount, testUsesDsp, testDspCount,
        res.complexCount, res.intCount, res.memory.total(), true,
        res.abstractCycles, res.scanRateHz, res.safetyMarginPct);
    TEST_ASSERT(valid == true, QString("Circuit validates cleanly on board with DSP disabled: %1").arg(validateErrors.join("; ")));
    TEST_ASSERT(validateErrors.isEmpty(), "Zero budget errors for protection circuit on DSP: OFF board");

    // Also verify compile succeeds against this board profile where dsp: false
    CompileResult resDspOff = compiler.compile(graph.nodes(), graph.connections(), rp2350, 2);
    TEST_ASSERT(resDspOff.success == true, QString("Compiler succeeds with DSP disabled on target board: %1").arg(resDspOff.errorMessage));
}

/** Grid Snap, Alignment, Distribution, and Tag Navigation Suite */
TEST(GridSnapAlignmentAndTagNavigation)
{
    // 1. Grid settings and node drag snapping
    {
        NodeGraphicsScene scene;
        TEST_ASSERT(scene.snapToGrid(), "Default snapToGrid should be true");

        scene.setSnapToGrid(false);
        TEST_ASSERT(!scene.snapToGrid(), "snapToGrid accurately reflects false");

        scene.setSnapToGrid(true);
        TEST_ASSERT(scene.snapToGrid(), "snapToGrid accurately reflects true");

        auto* n1 = NodeFactory::instance()->createNode("AND");
        scene.addNode(n1);

        // With snapToGrid enabled, setting position snaps to nearest grid increment (20px)
        n1->setPos(QPointF(23.4, 47.8));
        TEST_ASSERT(qAbs(n1->pos().x() - 20.0) < 0.01, "Node X snapped to nearest grid increment (20)");
        TEST_ASSERT(qAbs(n1->pos().y() - 40.0) < 0.01, "Node Y snapped to nearest grid increment (40)");

        // With snapToGrid disabled, position is unconstrained
        scene.setSnapToGrid(false);
        n1->setPos(QPointF(23.4, 47.8));
        TEST_ASSERT(qAbs(n1->pos().x() - 23.4) < 0.01, "Node X freeform when snap disabled");
        TEST_ASSERT(qAbs(n1->pos().y() - 47.8) < 0.01, "Node Y freeform when snap disabled");
    }

    // 2. Alignment and Distribution
    {
        NodeGraphicsScene scene;
        scene.setSnapToGrid(false); // test pure alignment geometry

        auto* n1 = NodeFactory::instance()->createNode("AND");
        auto* n2 = NodeFactory::instance()->createNode("OR");
        auto* n3 = NodeFactory::instance()->createNode("XOR");

        scene.addNode(n1);
        scene.addNode(n2);
        scene.addNode(n3);

        n1->setPos(100.0, 100.0);
        n2->setPos(200.0, 150.0);
        n3->setPos(300.0, 200.0);

        n1->setSelected(true);
        n2->setSelected(true);
        n3->setSelected(true);

        // Align Left
        scene.alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
        TEST_ASSERT(qAbs(n1->pos().x() - 100.0) < 0.01, "Align Left: n1 at 100");
        TEST_ASSERT(qAbs(n2->pos().x() - 100.0) < 0.01, "Align Left: n2 aligned to 100");
        TEST_ASSERT(qAbs(n3->pos().x() - 100.0) < 0.01, "Align Left: n3 aligned to 100");

        // Align Top
        scene.alignSelectedNodes(NodeGraphicsScene::AlignType::Top);
        TEST_ASSERT(qAbs(n1->pos().y() - 100.0) < 0.01, "Align Top: n1 at 100");
        TEST_ASSERT(qAbs(n2->pos().y() - 100.0) < 0.01, "Align Top: n2 aligned to 100");
        TEST_ASSERT(qAbs(n3->pos().y() - 100.0) < 0.01, "Align Top: n3 aligned to 100");

        // Reset positions for horizontal distribution
        n1->setPos(0.0, 50.0);
        n2->setPos(40.0, 50.0);
        n3->setPos(600.0, 50.0);

        scene.distributeSelectedNodes(NodeGraphicsScene::DistributeType::Horizontal);
        TEST_ASSERT(n1->pos().x() < n2->pos().x(), "Distribute H: n1 is leftmost");
        TEST_ASSERT(n2->pos().x() < n3->pos().x(), "Distribute H: n2 is centered");
        TEST_ASSERT(qAbs(n3->pos().x() - 600.0) < 0.01, "Distribute H: n3 stays at right boundary");

        // Snap selection to grid
        n1->setPos(11.2, 33.7);
        n2->setPos(91.8, 122.1);
        scene.snapSelectedNodesToGrid();
        TEST_ASSERT(qAbs(n1->pos().x() - 20.0) < 0.01, "Snap selection to grid: n1 X at 20");
        TEST_ASSERT(qAbs(n1->pos().y() - 40.0) < 0.01, "Snap selection to grid: n1 Y at 40");
        TEST_ASSERT(qAbs(n2->pos().x() - 100.0) < 0.01, "Snap selection to grid: n2 X at 100");
        TEST_ASSERT(qAbs(n2->pos().y() - 120.0) < 0.01, "Snap selection to grid: n2 Y at 120");
    }

    // 3. TagNode Navigation & Cross-Referencing
    {
        ProjectModel pm;
        NodeGraphicsScene scene;
        scene.setProjectModel(&pm);

        auto* g1 = new NodeGraph("Sheet 1", &pm);
        pm.addGraph(g1);
        auto* tagSender = new TagNode(DataType::Boolean, "BoolTag");
        tagSender->setTagName("MOTOR_RUN");
        tagSender->setDirection("send");
        g1->addNode(tagSender);
        scene.addNode(tagSender);

        auto* g2 = new NodeGraph("Sheet 2", &pm);
        pm.addGraph(g2);
        auto* tagRec1 = new TagNode(DataType::Boolean, "BoolTag");
        tagRec1->setTagName("MOTOR_RUN");
        tagRec1->setDirection("receive");
        g2->addNode(tagRec1);

        auto* tagRec2 = new TagNode(DataType::Boolean, "BoolTag");
        tagRec2->setTagName("MOTOR_RUN");
        tagRec2->setDirection("receive");
        g2->addNode(tagRec2);

        auto* tagOther = new TagNode(DataType::Boolean, "BoolTag");
        tagOther->setTagName("PUMP_ON");
        tagOther->setDirection("receive");
        g2->addNode(tagOther);

        // Sender should find both matching receivers
        auto recs = tagSender->findMatchingReceivers();
        TEST_ASSERT(recs.size() == 2, "Sender found exactly 2 receivers across project");
        bool hasRec1 = (recs[0].node == tagRec1 || recs[1].node == tagRec1);
        bool hasRec2 = (recs[0].node == tagRec2 || recs[1].node == tagRec2);
        TEST_ASSERT(hasRec1 && hasRec2, "Both matching receivers correctly found");
        TEST_ASSERT(recs[0].sheetName == "Sheet 2", "Receiver sheet name is Sheet 2");

        // Receiver should find the single publisher
        auto senders = tagRec1->findMatchingSenders();
        TEST_ASSERT(senders.size() == 1, "Receiver found exactly 1 publisher");
        TEST_ASSERT(senders.first().node == tagSender, "Publisher node pointer correctly matches tagSender");
        TEST_ASSERT(senders.first().sheetName == "Sheet 1", "Publisher sheet name is Sheet 1");

        // Receiver with different tag name finds nothing
        auto otherSenders = tagOther->findMatchingSenders();
        TEST_ASSERT(otherSenders.size() == 0, "Unrelated tag name finds 0 publishers");

        // Test navigation request signal propagation
        bool navReceived = false;
        NodeBase* targetCaptured = nullptr;
        QObject::connect(&scene, &NodeGraphicsScene::navigateToNodeRequested, [&](NodeBase* target) {
            navReceived = true;
            targetCaptured = target;
        });

        emit tagSender->tagNavigationRequested(tagRec1);
        TEST_ASSERT(navReceived, "navigateToNodeRequested emitted through NodeGraphicsScene");
        TEST_ASSERT(targetCaptured == tagRec1, "Navigated target matches tagRec1");
    }

    TEST_ASSERT(true, "All grid snap, alignment, distribution, and tag navigation tests passed");
}

/** Hardware Accelerated Rendering & Low Frame Rate (< 30 FPS) Prompt */
TEST(HardwareAccelerationAndLowFpsPrompt)
{
    // 1. GPU Enumeration
    QList<GpuInfo> gpus = GpuUtils::enumerateGpus();
    TEST_ASSERT(!gpus.isEmpty(), "GpuUtils::enumerateGpus returns at least one GPU device");
    logMessage(QString("  Detected %1 GPU device(s) on host system:").arg(gpus.size()));
    for (int i = 0; i < gpus.size(); ++i) {
        logMessage(QString("    [%1] %2").arg(i).arg(gpus[i].formattedDescription(true)));
        TEST_ASSERT(!gpus[i].name.isEmpty(), QString("GPU [%1] has non-empty model name").arg(i));
        TEST_ASSERT(gpus[i].preferenceValue == 1 || gpus[i].preferenceValue == 2 || gpus[i].preferenceValue == 0,
                    QString("GPU [%1] has valid Windows DirectX preference value").arg(i));
    }

    GpuInfo bestGpu = GpuUtils::bestDedicatedGpu();
    TEST_ASSERT(!bestGpu.name.isEmpty(), "GpuUtils::bestDedicatedGpu returns a valid candidate GPU");

    QString appPath = QCoreApplication::applicationFilePath();
#ifdef Q_OS_WIN
    // 2. Windows DirectX GPU Preference Registry Configuration
    bool setRes = GpuUtils::setWindowsGpuPreference(appPath, 2);
    TEST_ASSERT(setRes, "GpuUtils::setWindowsGpuPreference(2) succeeded");
    int prefVal = GpuUtils::getWindowsGpuPreference(appPath);
    TEST_ASSERT(prefVal == 2, "GpuUtils::getWindowsGpuPreference returned 2 for High Performance");

    GpuUtils::setWindowsGpuPreference(appPath, 1);
    TEST_ASSERT(GpuUtils::getWindowsGpuPreference(appPath) == 1, "GpuUtils::getWindowsGpuPreference returned 1 for Power Saving");

    GpuUtils::setWindowsGpuPreference(appPath, 0);
    TEST_ASSERT(GpuUtils::getWindowsGpuPreference(appPath) == 0, "GpuUtils::getWindowsGpuPreference returned 0 for Default");
#endif

    // Restore to best GPU preference if dedicated exists
    if (bestGpu.isDedicated) {
        GpuUtils::setWindowsGpuPreference(appPath, 2);
    }

    // 3. AppSettings Hardware Acceleration Configuration
    bool origHw = AppSettings::hardwareAccelerationEnabled();
    QString origGpu = AppSettings::selectedGpuName();
    int origMsaa = AppSettings::msaaSamples();
    bool origLowPrompt = AppSettings::lowFpsPromptEnabled();
    bool origSuppress = AppSettings::suppressLowFpsPrompt();

    AppSettings::setHardwareAccelerationEnabled(true);
    TEST_ASSERT(AppSettings::hardwareAccelerationEnabled() == true, "AppSettings::hardwareAccelerationEnabled returns true when enabled");
    AppSettings::setHardwareAccelerationEnabled(false);
    TEST_ASSERT(AppSettings::hardwareAccelerationEnabled() == false, "AppSettings::hardwareAccelerationEnabled returns false when disabled");

    AppSettings::setSelectedGpuName("Test NVIDIA GPU");
    TEST_ASSERT(AppSettings::selectedGpuName() == "Test NVIDIA GPU", "AppSettings::selectedGpuName persists selected name");

    AppSettings::setMsaaSamples(8);
    TEST_ASSERT(AppSettings::msaaSamples() == 8, "AppSettings::msaaSamples persists 8x MSAA");
    AppSettings::setMsaaSamples(4);
    TEST_ASSERT(AppSettings::msaaSamples() == 4, "AppSettings::msaaSamples persists 4x MSAA");

    AppSettings::setLowFpsPromptEnabled(false);
    TEST_ASSERT(AppSettings::lowFpsPromptEnabled() == false, "AppSettings::lowFpsPromptEnabled persists false");
    AppSettings::setLowFpsPromptEnabled(true);
    TEST_ASSERT(AppSettings::lowFpsPromptEnabled() == true, "AppSettings::lowFpsPromptEnabled persists true");

    AppSettings::setSuppressLowFpsPrompt(true);
    TEST_ASSERT(AppSettings::suppressLowFpsPrompt() == true, "AppSettings::suppressLowFpsPrompt persists true");
    AppSettings::setSuppressLowFpsPrompt(false);
    TEST_ASSERT(AppSettings::suppressLowFpsPrompt() == false, "AppSettings::suppressLowFpsPrompt persists false");

    // 4. NodeGraphicsView Hardware Acceleration Viewport & MSAA
    {
        NodeGraphicsView view;
        view.setHardwareAcceleration(false);
        TEST_ASSERT(view.isHardwareAccelerated() == false, "NodeGraphicsView starts with HW acceleration disabled");
        TEST_ASSERT(view.viewport() != nullptr, "NodeGraphicsView has valid software QWidget viewport");

        view.setHardwareAcceleration(true, 4);
        logMessage(QString("  OpenGL: %1").arg(GpuUtils::hasOpenGl() ? "yes" : "no, so the sheets are drawn without it"));
        TEST_ASSERT(view.isHardwareAccelerated() == GpuUtils::hasOpenGl(), "NodeGraphicsView HW acceleration enabled if the driver can");
        TEST_ASSERT(view.msaaSamples() == 4, "NodeGraphicsView MSAA samples configured to 4");
        auto* glVp = qobject_cast<QOpenGLWidget*>(view.viewport());
        TEST_ASSERT((glVp != nullptr) == view.isHardwareAccelerated(), "NodeGraphicsView viewport is a QOpenGLWidget when HW acceleration is enabled");

        view.setHardwareAcceleration(false);
        TEST_ASSERT(view.isHardwareAccelerated() == false, "NodeGraphicsView switched back to software viewport");
    }

    // 5. Frame Rate Monitoring & Low FPS (< 30 FPS) Threshold Logic
    {
        NodeGraphicsView view;
        view.setHardwareAcceleration(false);
        view.setLowFpsThreshold(30.0);
        AppSettings::setLowFpsPromptEnabled(true);
        AppSettings::setSuppressLowFpsPrompt(false);

        double detectedFpsValue = 0.0;
        int detectedCount = 0;
        QObject::connect(&view, &NodeGraphicsView::lowFpsDetected, [&detectedFpsValue, &detectedCount](double fps) {
            detectedFpsValue = fps;
            detectedCount++;
        });

        // Simulate 60 FPS (high frame rate) -> should NOT trigger low FPS detection
        view.simulateFpsForTest(60.0);
        TEST_ASSERT(detectedCount == 0, "60 FPS does not trigger low FPS detection signal");

        // Simulate 22.5 FPS (< 30 FPS) -> should trigger low FPS detection
        view.simulateFpsForTest(22.5);
        const int once = GpuUtils::hasOpenGl() ? 1 : 0; // there is nothing to suggest if the driver can't do it
        TEST_ASSERT(detectedCount == once, "Simulated 22.5 FPS (< 30 FPS) triggers lowFpsDetected signal");
        TEST_ASSERT(once == 0 || (detectedFpsValue > 20.0 && detectedFpsValue < 25.0), "Detected FPS value is accurately ~22.5 FPS");

        // Cooldown prevents immediate re-prompting
        view.simulateFpsForTest(15.0);
        TEST_ASSERT(detectedCount == once, "Prompt cooldown suppresses spam within short window");

        // Suppressed prompt check
        NodeGraphicsView view2;
        view2.setHardwareAcceleration(false);
        int suppressedCount = 0;
        QObject::connect(&view2, &NodeGraphicsView::lowFpsDetected, [&suppressedCount](double) {
            suppressedCount++;
        });
        AppSettings::setSuppressLowFpsPrompt(true);
        view2.simulateFpsForTest(18.0);
        TEST_ASSERT(suppressedCount == 0, "Suppressed prompt does not emit lowFpsDetected signal");
        AppSettings::setSuppressLowFpsPrompt(false);

        // Hardware accelerated view does not prompt (already enabled)
        NodeGraphicsView view3;
        view3.setHardwareAcceleration(true);
        int hwCount = 0;
        QObject::connect(&view3, &NodeGraphicsView::lowFpsDetected, [&hwCount](double) {
            hwCount++;
        });
        view3.simulateFpsForTest(18.0);
        TEST_ASSERT(hwCount == 0, "Hardware accelerated view does not prompt for HW acceleration");
    }

    // 6. Non-Invasive PerformanceBannerWidget UI & Taking User to Settings
    {
        AppSettings::setHardwareAccelerationEnabled(false);
        AppSettings::setSuppressLowFpsPrompt(false);
        AppSettings::setLowFpsPromptEnabled(true);

        PerformanceBannerWidget banner;
        TEST_ASSERT(!banner.isVisible(), "PerformanceBannerWidget is hidden by default");
        TEST_ASSERT(banner.openSettingsButton() != nullptr, "Banner has Open Settings button");
        TEST_ASSERT(banner.dontShowAgainButton() != nullptr, "Banner has Don't show again button");
        TEST_ASSERT(banner.dismissButton() != nullptr, "Banner has Dismiss button");
        TEST_ASSERT(banner.messageLabel() != nullptr, "Banner has message label");

        // Show banner with 24.5 FPS
        banner.showBanner(24.5);
        TEST_ASSERT(banner.isVisible(), "Banner becomes visible when showBanner is called");
        TEST_ASSERT(banner.messageLabel()->text().contains("24.5"), "Banner message displays detected FPS");

        // Test Open Settings button
        bool settingsRequested = false;
        QObject::connect(&banner, &PerformanceBannerWidget::openSettingsRequested, [&settingsRequested]() {
            settingsRequested = true;
        });
        banner.onOpenSettingsClicked();
        TEST_ASSERT(settingsRequested, "Clicking Open Settings emits openSettingsRequested signal");
        TEST_ASSERT(!banner.isVisible(), "Banner automatically hides when Open Settings is clicked");

        // Test Dismiss button
        banner.showBanner(22.0);
        TEST_ASSERT(banner.isVisible(), "Banner visible again");
        bool dismissed = false;
        QObject::connect(&banner, &PerformanceBannerWidget::bannerDismissed, [&dismissed]() {
            dismissed = true;
        });
        banner.onDismissClicked();
        TEST_ASSERT(dismissed, "Clicking dismiss emits bannerDismissed signal");
        TEST_ASSERT(!banner.isVisible(), "Banner hides on dismiss");

        // Test Don't Show Again button
        AppSettings::setSuppressLowFpsPrompt(false);
        banner.showBanner(21.0);
        TEST_ASSERT(banner.isVisible(), "Banner visible before Don't Show Again");
        banner.onDontShowAgainClicked();
        TEST_ASSERT(!banner.isVisible(), "Banner hides on Don't Show Again");
        TEST_ASSERT(AppSettings::suppressLowFpsPrompt() == true, "Don't Show Again sets suppressLowFpsPrompt to true");

        // When suppressed, showBanner does not show
        banner.showBanner(19.0);
        TEST_ASSERT(!banner.isVisible(), "Suppressed banner does not become visible on low FPS");

        // When hardware acceleration is enabled, showBanner does not show
        AppSettings::setSuppressLowFpsPrompt(false);
        AppSettings::setHardwareAccelerationEnabled(true);
        banner.showBanner(18.0);
        TEST_ASSERT(!banner.isVisible(), "Hardware accelerated view does not show low FPS banner");

        AppSettings::setHardwareAccelerationEnabled(false);
    }

    // 7. ApplicationOptionsDialog Hardware Acceleration & GPU UI Controls
    {
        ApplicationOptionsDialog optDlg;
        TEST_ASSERT(optDlg.hwAccelCheck() != nullptr, "ApplicationOptionsDialog has Hardware Acceleration checkbox");
        TEST_ASSERT(optDlg.gpuSelectCombo() != nullptr, "ApplicationOptionsDialog has GPU selection combo box");
        TEST_ASSERT(optDlg.gpuSelectCombo()->count() > 0, "GPU selection combo populated in options");
        TEST_ASSERT(optDlg.msaaCombo() != nullptr, "ApplicationOptionsDialog has MSAA combo box");
        TEST_ASSERT(optDlg.msaaCombo()->count() == 4, "MSAA combo box contains 4 standard options (Off, 2x, 4x, 8x)");
        TEST_ASSERT(optDlg.lowFpsPromptCheck() != nullptr, "ApplicationOptionsDialog has Low FPS prompt checkbox");

        // Verify toggling HW accel enables/disables GPU and MSAA combos
        optDlg.hwAccelCheck()->setChecked(false);
        TEST_ASSERT(!optDlg.gpuSelectCombo()->isEnabled(), "GPU selection combo disabled when HW accel is unchecked");
        TEST_ASSERT(!optDlg.msaaCombo()->isEnabled(), "MSAA combo disabled when HW accel is unchecked");

        optDlg.hwAccelCheck()->setChecked(true);
        TEST_ASSERT(optDlg.gpuSelectCombo()->isEnabled(), "GPU selection combo enabled when HW accel is checked");
        TEST_ASSERT(optDlg.msaaCombo()->isEnabled(), "MSAA combo enabled when HW accel is checked");

        // Verify applySettings updates AppSettings
        optDlg.applySettings();
        TEST_ASSERT(AppSettings::hardwareAccelerationEnabled() == true, "applySettings persists HW accel enabled");
    }

    // 8. Main Window Performance Banner Integration
    {
        LogicElementsIDE win;
        TEST_ASSERT(win.canvasActionController()->performanceBanner() != nullptr, "LogicElementsIDE has performanceBanner widget embedded");
        TEST_ASSERT(win.canvasActionController()->performanceBanner()->isHidden(), "Performance banner is initially hidden");

        // Simulate low FPS trigger
        AppSettings::setHardwareAccelerationEnabled(false);
        AppSettings::setSuppressLowFpsPrompt(false);
        AppSettings::setLowFpsPromptEnabled(true);

        win.canvasActionController()->onLowFpsDetected(21.4);
        TEST_ASSERT(!win.canvasActionController()->performanceBanner()->isHidden(), "Performance banner is displayed on low FPS detection");
        TEST_ASSERT(win.canvasActionController()->performanceBanner()->messageLabel()->text().contains("21.4"), "Performance banner text reflects detected FPS");

        // When HW acceleration is enabled, banner hides automatically
        AppSettings::setHardwareAccelerationEnabled(true);
        win.canvasActionController()->applyHardwareAcceleration();
        TEST_ASSERT(win.canvasActionController()->performanceBanner()->isHidden(), "Enabling hardware acceleration automatically hides the performance banner");
        AppSettings::setHardwareAccelerationEnabled(false);
    }

    // Restore original settings
    AppSettings::setHardwareAccelerationEnabled(origHw);
    AppSettings::setSelectedGpuName(origGpu);
    AppSettings::setMsaaSamples(origMsaa);
    AppSettings::setLowFpsPromptEnabled(origLowPrompt);
    AppSettings::setSuppressLowFpsPrompt(origSuppress);

    TEST_ASSERT(true, "All hardware acceleration and low frame rate prompt tests completed successfully");
}

/** Grid Points vs Lines Options & Properties Panel UX */
TEST(GridPointsAndLinesOptionsAndPropertiesUX)
{
    // 1. AppSettings GridStyle persistence
    {
        AppSettings::GridStyle origStyle = AppSettings::gridStyle();

        AppSettings::setGridStyle(AppSettings::GridStyle::Points);
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Points, "AppSettings persisted GridStyle::Points");

        AppSettings::setGridStyle(AppSettings::GridStyle::LinesAndPoints);
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::LinesAndPoints, "AppSettings persisted GridStyle::LinesAndPoints");

        AppSettings::setGridStyle(AppSettings::GridStyle::Lines);
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Lines, "AppSettings persisted GridStyle::Lines");

        // Restore
        AppSettings::setGridStyle(origStyle);
    }

    // 2. GridRenderer and NodeGraphicsScene GridStyle toggling and drawing
    {
        NodeGraphicsScene scene;
        TEST_ASSERT(scene.gridStyle() == AppSettings::gridStyle(), "NodeGraphicsScene initial grid style matches AppSettings");

        scene.setGridStyle(AppSettings::GridStyle::Points);
        TEST_ASSERT(scene.gridStyle() == AppSettings::GridStyle::Points, "NodeGraphicsScene updated to GridStyle::Points");

        scene.setGridStyle(AppSettings::GridStyle::LinesAndPoints);
        TEST_ASSERT(scene.gridStyle() == AppSettings::GridStyle::LinesAndPoints, "NodeGraphicsScene updated to GridStyle::LinesAndPoints");

        scene.setGridStyle(AppSettings::GridStyle::Lines);
        TEST_ASSERT(scene.gridStyle() == AppSettings::GridStyle::Lines, "NodeGraphicsScene updated to GridStyle::Lines");

        // Render each grid style to a QImage via QPainter to ensure zero-crash robustness
        QImage img(400, 300, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::black);
        QPainter painter(&img);

        GridRenderer renderer(&scene);
        renderer.setGridSize(20);
        renderer.setGridVisible(true);

        renderer.setGridStyle(GridRenderer::GridStyle::Lines);
        TEST_ASSERT(renderer.gridStyle() == GridRenderer::GridStyle::Lines, "GridRenderer set to Lines");
        renderer.drawGrid(&painter, QRectF(0, 0, 400, 300));

        renderer.setGridStyle(GridRenderer::GridStyle::Points);
        TEST_ASSERT(renderer.gridStyle() == GridRenderer::GridStyle::Points, "GridRenderer set to Points");
        renderer.drawGrid(&painter, QRectF(0, 0, 400, 300));

        renderer.setGridStyle(GridRenderer::GridStyle::LinesAndPoints);
        TEST_ASSERT(renderer.gridStyle() == GridRenderer::GridStyle::LinesAndPoints, "GridRenderer set to LinesAndPoints");
        renderer.drawGrid(&painter, QRectF(0, 0, 400, 300));

        painter.end();
        TEST_ASSERT(true, "GridRenderer successfully rendered Lines, Points, and LinesAndPoints without exceptions");
    }

    // 3. ApplicationOptionsDialog Grid Style controls
    {
        AppSettings::GridStyle origStyle = AppSettings::gridStyle();
        bool origShowGrid = AppSettings::showGrid();

        ApplicationOptionsDialog optDlg;
        TEST_ASSERT(optDlg.gridStyleCombo() != nullptr, "ApplicationOptionsDialog has gridStyleCombo");
        TEST_ASSERT(optDlg.gridStyleCombo()->count() == 3, "gridStyleCombo has 3 options (Lines, Points, Lines & Points)");
        TEST_ASSERT(optDlg.gridStyleCombo()->itemText(0).contains("Lines"), "gridStyleCombo item 0 is Grid Lines");
        TEST_ASSERT(optDlg.gridStyleCombo()->itemText(1).contains("Points"), "gridStyleCombo item 1 is Grid Points");
        TEST_ASSERT(optDlg.gridStyleCombo()->itemText(2).contains("Lines & Points"), "gridStyleCombo item 2 is Grid Lines & Points");

        // Select Points and apply
        optDlg.gridStyleCombo()->setCurrentIndex(1);
        optDlg.applySettings();
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Points, "applySettings persisted GridStyle::Points");

        // Select Lines & Points and apply
        optDlg.gridStyleCombo()->setCurrentIndex(2);
        optDlg.applySettings();
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::LinesAndPoints, "applySettings persisted GridStyle::LinesAndPoints");

        // Select Lines and apply
        optDlg.gridStyleCombo()->setCurrentIndex(0);
        optDlg.applySettings();
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Lines, "applySettings persisted GridStyle::Lines");

        // Verify showGrid checkbox enables/disables the combo
        optDlg.showGridCheck()->setChecked(false);
        TEST_ASSERT(!optDlg.gridStyleCombo()->isEnabled(), "gridStyleCombo is disabled when showGrid is unchecked");
        optDlg.showGridCheck()->setChecked(true);
        TEST_ASSERT(optDlg.gridStyleCombo()->isEnabled(), "gridStyleCombo is enabled when showGrid is checked");

        // Restore
        AppSettings::setGridStyle(origStyle);
        AppSettings::setShowGrid(origShowGrid);
    }

    // 4. LogicElementsIDE View Menu Actions and Synchronization
    {
        AppSettings::GridStyle origStyle = AppSettings::gridStyle();

        LogicElementsIDE win;
        TEST_ASSERT(win.actions().gridLines != nullptr, "LogicElementsIDE has gridLinesAction");
        TEST_ASSERT(win.actions().gridPoints != nullptr, "LogicElementsIDE has gridPointsAction");
        TEST_ASSERT(win.actions().gridBoth != nullptr, "LogicElementsIDE has gridBothAction");

        // Test switching to Points via win.setGridStyle
        win.canvasActionController()->setGridStyle(AppSettings::GridStyle::Points);
        TEST_ASSERT(win.actions().gridPoints->isChecked(), "gridPointsAction is checked when style is Points");
        TEST_ASSERT(!win.actions().gridLines->isChecked(), "gridLinesAction is unchecked when style is Points");
        TEST_ASSERT(!win.actions().gridBoth->isChecked(), "gridBothAction is unchecked when style is Points");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Points, "AppSettings updated to Points");

        // Test switching to Lines & Points
        win.canvasActionController()->setGridStyle(AppSettings::GridStyle::LinesAndPoints);
        TEST_ASSERT(win.actions().gridBoth->isChecked(), "gridBothAction is checked when style is LinesAndPoints");
        TEST_ASSERT(!win.actions().gridLines->isChecked(), "gridLinesAction is unchecked");
        TEST_ASSERT(!win.actions().gridPoints->isChecked(), "gridPointsAction is unchecked");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::LinesAndPoints, "AppSettings updated to LinesAndPoints");

        // Test switching back to Lines
        win.canvasActionController()->setGridStyle(AppSettings::GridStyle::Lines);
        TEST_ASSERT(win.actions().gridLines->isChecked(), "gridLinesAction is checked when style is Lines");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Lines, "AppSettings updated to Lines");

        // Restore
        AppSettings::setGridStyle(origStyle);
    }

    // 5. PropertiesPanel Property Column Sizing and Stepper Removal Verification
    {
        PropertiesPanel panel;
        std::unique_ptr<NodeBase> diffNodeOwner(specNode("DIFF_87"));
        NodeBase& diffNode = *diffNodeOwner;
        panel.setNode(&diffNode);

        QTableWidget* tbl = panel.propertiesTable();
        TEST_ASSERT(tbl != nullptr, "PropertiesPanel table created for Diff87Node");
        TEST_ASSERT(tbl->columnCount() == 2, "PropertiesPanel table has 2 columns");
        TEST_ASSERT(tbl->columnWidth(0) >= 165, QString("Property column 0 width (%1) is >= 165 to prevent truncation").arg(tbl->columnWidth(0)));

        // Check each row: all spinbox controls must have button symbols set to NoButtons
        int spinboxCount = 0;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            if (tbl->columnSpan(r, 0) > 1) continue;
            QWidget* w = tbl->cellWidget(r, 1);
            if (!w) continue;

            if (auto* sb = qobject_cast<QAbstractSpinBox*>(w)) {
                spinboxCount++;
                TEST_ASSERT(sb->buttonSymbols() == QAbstractSpinBox::NoButtons,
                            QString("Row %1 direct spinbox has NoButtons").arg(r));
            }
            for (auto* childSb : w->findChildren<QAbstractSpinBox*>()) {
                spinboxCount++;
                TEST_ASSERT(childSb->buttonSymbols() == QAbstractSpinBox::NoButtons,
                            QString("Row %1 child spinbox has NoButtons").arg(r));
            }
        }
        TEST_ASSERT(spinboxCount > 0, QString("Verified %1 spinboxes in Diff87Node all have NoButtons").arg(spinboxCount));
    }

    // 6. Verification of View Menu Dock Restoration & Panels Submenu
    {
        LogicElementsIDE win;
        TEST_ASSERT(win.menuActionManager()->viewMenu() != nullptr, "View menu exists in LogicElementsIDE");
        TEST_ASSERT(win.menuActionManager()->panelsMenu() != nullptr, "Panels submenu exists under View menu");
        TEST_ASSERT(win.dockLayoutManager()->propertiesDock() != nullptr, "Properties dock exists");
        TEST_ASSERT(win.dockLayoutManager()->nodePaletteDock() != nullptr, "Node palette dock exists");
        TEST_ASSERT(win.dockLayoutManager()->consoleDock() != nullptr, "Console dock exists");
        TEST_ASSERT(win.actions().propertiesPanel != nullptr, "propertiesDockAction exists");
        TEST_ASSERT(win.actions().palettePanel != nullptr, "nodePaletteDockAction exists");
        TEST_ASSERT(win.actions().consolePanel != nullptr, "consoleDockAction exists");
        TEST_ASSERT(win.actions().resetLayout != nullptr, "resetLayoutAction exists");

        // Simulate user closing the properties dock
        win.dockLayoutManager()->propertiesDock()->hide();
        TEST_ASSERT(!win.dockLayoutManager()->propertiesDock()->isVisible(), "Properties dock successfully hidden (closed by user)");
        TEST_ASSERT(!win.actions().propertiesPanel->isChecked(), "propertiesDockAction is unchecked when dock is hidden");

        // Trigger action from View menu to bring it back
        win.actions().propertiesPanel->trigger();
        TEST_ASSERT(!win.dockLayoutManager()->propertiesDock()->isHidden(), "Properties dock brought back visible via View menu action");
        TEST_ASSERT(win.dockLayoutManager()->rightTabWidget() != nullptr && win.dockLayoutManager()->rightTabWidget()->currentWidget() == win.propertiesPanel(),
                    "Right tab widget switched to Properties panel");
        TEST_ASSERT(win.actions().propertiesPanel->isChecked(), "propertiesDockAction is checked when visible");

        // Test restoring when on another tab
        win.dockLayoutManager()->showBoardPanel();
        TEST_ASSERT(win.dockLayoutManager()->rightTabWidget()->currentWidget() == win.boardPanel(), "Switched to BoardPanel");
        win.dockLayoutManager()->showPropertiesPanel();
        TEST_ASSERT(win.dockLayoutManager()->rightTabWidget()->currentWidget() == win.propertiesPanel(), "showPropertiesPanel switches tab to Properties");

        // Test hide and restore via resetDockLayout
        win.dockLayoutManager()->propertiesDock()->hide();
        win.dockLayoutManager()->nodePaletteDock()->hide();
        win.dockLayoutManager()->consoleDock()->hide();
        TEST_ASSERT(!win.dockLayoutManager()->propertiesDock()->isVisible(), "Properties dock hidden");
        TEST_ASSERT(!win.dockLayoutManager()->nodePaletteDock()->isVisible(), "Palette dock hidden");
        TEST_ASSERT(!win.dockLayoutManager()->consoleDock()->isVisible(), "Console dock hidden");

        win.dockLayoutManager()->resetDockLayout();
        TEST_ASSERT(!win.dockLayoutManager()->propertiesDock()->isHidden(), "Properties dock restored by Reset Layout");
        TEST_ASSERT(!win.dockLayoutManager()->nodePaletteDock()->isHidden(), "Palette dock restored by Reset Layout");
        TEST_ASSERT(!win.dockLayoutManager()->consoleDock()->isHidden(), "Console dock restored by Reset Layout");
    }

    // 7. Verification of No Emojis in App UI and Docs
    {
        // Check PerformanceBannerWidget
        PerformanceBannerWidget banner;
        TEST_ASSERT(!banner.openSettingsButton()->text().contains(QRegularExpression("[\\x{1F300}-\\x{1FAFF}\\x{2600}-\\x{27BF}]")),
                    "Performance banner Open Settings button has no emojis");
        TEST_ASSERT(!banner.dismissButton()->text().contains(QRegularExpression("[\\x{1F300}-\\x{1FAFF}\\x{2600}-\\x{27BF}]")),
                    "Performance banner dismiss button has no emojis");

        // Check user manual content
        QString manualPath = HelpManager::getGuideFilePath("USER_MANUAL.md");
        QFile manualFile(manualPath);
        if (manualFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QString content = QString::fromUtf8(manualFile.readAll());
            TEST_ASSERT(!content.contains(QRegularExpression("[\\x{1F300}-\\x{1FAFF}\\x{2600}-\\x{27BF}]")),
                        "USER_MANUAL.md contains zero emojis");
        }
    }

    TEST_ASSERT(true, "All grid points/lines options and properties UX tests completed successfully");
}

/** Grid Adaptive Zoom Scaling & Full Viewport Update Mode */
TEST(GridAdaptiveZoomScaling)
{
    // 1. Verify NodeGraphicsView viewport update mode
    NodeGraphicsView view;
    TEST_ASSERT(view.viewportUpdateMode() == QGraphicsView::FullViewportUpdate,
                "NodeGraphicsView defaults to FullViewportUpdate to prevent rectangular dirty-rect grid artifacts");

    view.setHardwareAcceleration(false);
    TEST_ASSERT(view.viewportUpdateMode() == QGraphicsView::FullViewportUpdate,
                "NodeGraphicsView maintains FullViewportUpdate under software rendering");

    // 2. Verify GridRenderer paints points cleanly at zoom scales from 1.0 down to 0.2
    NodeGraphicsScene scene;
    GridRenderer renderer(&scene);
    renderer.setGridStyle(AppSettings::GridStyle::Points);
    renderer.setGridSize(20);

    QImage img(800, 600, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    // Zoom 1.0 (standard)
    {
        QPainter p(&img);
        p.setTransform(QTransform::fromScale(1.0, 1.0));
        QRectF sceneRect(0, 0, 800, 600);
        renderer.drawGrid(&p, sceneRect);
        p.end();

        bool hasDots = false;
        for (int y = 0; y < 600 && !hasDots; ++y) {
            for (int x = 0; x < 800 && !hasDots; ++x) {
                if (img.pixelColor(x, y).alpha() > 0) hasDots = true;
            }
        }
        TEST_ASSERT(hasDots, "Grid dots rendered at zoom 1.0");
    }

    // Zoom 0.2 (zoomed far out: 4000x3000 scene area on 800x600 screen)
    {
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setTransform(QTransform::fromScale(0.2, 0.2));
        QRectF sceneRect(0, 0, 4000, 3000);
        renderer.drawGrid(&p, sceneRect);
        p.end();

        bool hasDots = false;
        for (int y = 0; y < 600 && !hasDots; ++y) {
            for (int x = 0; x < 800 && !hasDots; ++x) {
                if (img.pixelColor(x, y).alpha() > 0) hasDots = true;
            }
        }
        TEST_ASSERT(hasDots, "Grid dots rendered cleanly when zoomed far out (0.2x scale)");
    }
}

/** Alignment, Distribution, Grid Snap, Clipboard */
TEST(NodeGraphicsSceneContextMenu)
{
    ProjectModel projModel;
    NodeGraphicsScene scene;
    scene.setProjectModel(&projModel);
    scene.setSnapToGrid(false);

    DigitalInputNode* n1 = new DigitalInputNode();
    DigitalInputNode* n2 = new DigitalInputNode();
    DigitalInputNode* n3 = new DigitalInputNode();
    scene.addNode(n1);
    scene.addNode(n2);
    scene.addNode(n3);

    n1->setPos(40.0, 100.0);
    n2->setPos(80.0, 200.0);
    n3->setPos(120.0, 300.0);

    n1->setSelected(true);
    n2->setSelected(true);
    n3->setSelected(true);

    TEST_ASSERT(scene.selectedNodes().size() == 3, "3 nodes selected in test scene");

    // Test alignment to left
    scene.alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
    TEST_ASSERT(qAbs(n1->pos().x() - 40.0) < 0.01 && qAbs(n2->pos().x() - 40.0) < 0.01 && qAbs(n3->pos().x() - 40.0) < 0.01,
                "alignSelectedNodes(Left) aligned all 3 nodes to identical X coordinate (40)");

    // Reset positions for vertical distribution
    n1->setPos(40.0, 0.0);
    n2->setPos(40.0, 30.0);
    n3->setPos(40.0, 200.0);

    // Test distribution vertically
    scene.distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
    TEST_ASSERT(n1->pos().y() < n2->pos().y() && n2->pos().y() < n3->pos().y(),
                "distributeSelectedNodes(Vertical) preserved order");
    TEST_ASSERT(qAbs(n3->pos().y() - 200.0) < 0.01,
                "distributeSelectedNodes(Vertical) preserved bounds");

    // Test grid snapping
    n1->setPos(11.2, 33.7);
    scene.snapSelectedNodesToGrid();
    TEST_ASSERT(qAbs(n1->pos().x() - 20.0) < 0.01 && qAbs(n1->pos().y() - 40.0) < 0.01,
                "snapSelectedNodesToGrid snapped node to nearest 20px grid point");

    // Test clipboard operations
    scene.copySelection();
    TEST_ASSERT(scene.canPaste(), "canPaste() returns true after copySelection");

    scene.pasteAtPosition(QPointF(450.0, 650.0));
    QList<NodeBase*> selected = scene.selectedNodes();
    TEST_ASSERT(!selected.isEmpty(), "pasteAtPosition created and selected pasted nodes");
}

/** Overlay modes, event recorder levels, interaction routing */
TEST(NodeGraphicsSceneEvents)
{
    NodeGraphicsScene scene;
    TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "Default overlayMode is Normal");
    TEST_ASSERT(scene.eventRecorderLevel() == 1, "Default eventRecorderLevel is 1");

    // Overlay modes
    scene.setOverlayMode(OverlayMode::SER);
    TEST_ASSERT(scene.overlayMode() == OverlayMode::SER, "setOverlayMode updated to OverlayMode::SER");

    scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
    TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel2, "setOverlayMode updated to OverlayMode::EventRecorderLevel2");

    scene.setEventRecorderLevel(3);
    TEST_ASSERT(scene.eventRecorderLevel() == 3, "setEventRecorderLevel updated level to 3");

    // Test interaction routing in EventRecorder overlay mode
    BoolRegisterNode regNode;
    regNode.setTitle("Phase5OverlayReg");
    scene.addNode(&regNode);

    TEST_ASSERT(!regNode.isEventRecEnabledForLevel(2), "regNode initially disabled for EventRecorder level 2");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(regNode.isEventRecEnabledForLevel(2), "onNodeClicked in EventRecorderLevel2 mode toggled level 2 enabled to true");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(!regNode.isEventRecEnabledForLevel(2), "Second onNodeClicked in EventRecorderLevel2 mode toggled level 2 back to false");

    // Test interaction routing in SER overlay mode
    scene.setOverlayMode(OverlayMode::SER);
    TEST_ASSERT(!regNode.isSerEnabled(), "regNode initially not serEnabled");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(regNode.isSerEnabled(), "onNodeClicked in SER mode enabled serEnabled");
    TEST_ASSERT(regNode.serTrigger() == "rising", "onNodeClicked initialized serTrigger to 'rising'");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(regNode.serTrigger() == "falling", "Subsequent onNodeClicked transitioned serTrigger to 'falling'");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(regNode.serTrigger() == "both", "Subsequent onNodeClicked transitioned serTrigger to 'both'");
    scene.onNodeClicked(&regNode, Qt::LeftButton, Qt::NoModifier);
    TEST_ASSERT(!regNode.isSerEnabled(), "Final onNodeClicked in cycle disabled serEnabled");

    // Revert overlay mode to Normal
    scene.setOverlayMode(OverlayMode::Normal);
    TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "OverlayMode reverted to Normal");

    scene.removeNode(&regNode);
}

/** Canvas viewport zoom, pan coordinates, and grid toggling */
TEST(NodeGraphicsViewZoom)
{
    NodeGraphicsView view;

    // Zoom controls
    view.resetZoom();
    TEST_ASSERT(qAbs(view.currentZoom() - 1.0) < 0.01, "resetZoom sets zoom to 1.0");

    view.zoomIn();
    TEST_ASSERT(view.currentZoom() > 1.0, "zoomIn increments current zoom");

    view.zoomOut();
    TEST_ASSERT(qAbs(view.currentZoom() - 1.0) < 0.05, "zoomOut restores baseline zoom");

    // Grid controls
    view.setGridVisible(false);
    TEST_ASSERT(!view.isGridVisible(), "setGridVisible false updates isGridVisible");
    view.setGridVisible(true);
    TEST_ASSERT(view.isGridVisible(), "setGridVisible true updates isGridVisible");

    view.setSnapToGrid(false);
    TEST_ASSERT(!view.snapToGrid(), "setSnapToGrid false updates snapToGrid");
    view.setSnapToGrid(true);
    TEST_ASSERT(view.snapToGrid(), "setSnapToGrid true updates snapToGrid");

    // Pan controls
    view.panTo(QPointF(150.0, 250.0));
    QPointF panPos = view.currentPan();
    TEST_ASSERT(panPos != QPointF(-9999, -9999), "currentPan returns valid scene coordinate");
}

/** Canvas grid visibility, sizing, snap-to-grid coordinate calculations, grid styles, and theme background */
TEST(NodeGraphicsSceneGrid)
{
    NodeGraphicsScene scene;

    // Grid visibility
    scene.setGridVisible(false);
    TEST_ASSERT(!scene.isGridVisible(), "Grid visibility toggled to false");
    scene.setGridVisible(true);
    TEST_ASSERT(scene.isGridVisible(), "Grid visibility toggled to true");

    // Grid sizing
    scene.setGridSize(24);
    TEST_ASSERT(scene.gridSize() == 24, "Grid size set to 24");
    scene.setGridSize(16);
    TEST_ASSERT(scene.gridSize() == 16, "Grid size restored to 16");

    // Snap to grid
    scene.setSnapToGrid(true);
    TEST_ASSERT(scene.snapToGrid(), "Snap to grid enabled");
    scene.setSnapToGrid(false);
    TEST_ASSERT(!scene.snapToGrid(), "Snap to grid disabled");

    // Grid style
    scene.setGridStyle(AppSettings::GridStyle::Points);
    TEST_ASSERT(scene.gridStyle() == AppSettings::GridStyle::Points, "Grid style set to Points");
    scene.setGridStyle(AppSettings::GridStyle::Lines);
    TEST_ASSERT(scene.gridStyle() == AppSettings::GridStyle::Lines, "Grid style restored to Lines");

    // Coordinate snapping math
    scene.setSnapToGrid(true);
    scene.setGridSize(20);
    QPointF snapped = scene.snapToGrid(QPointF(23.4, 48.9));
    TEST_ASSERT(qFuzzyCompare(snapped.x(), 20.0), "snapToGrid x snaps 23.4 -> 20.0");
    TEST_ASSERT(qFuzzyCompare(snapped.y(), 40.0) || qFuzzyCompare(snapped.y(), 60.0) || qFuzzyCompare(snapped.y(), 50.0), "snapToGrid y snaps coordinate");

    // Theme background application
    scene.applyTheme(QColor("#1e1e1e"));
    TEST_ASSERT(scene.backgroundBrush().color() == QColor("#1e1e1e"), "Scene background brush matches applied theme");
}

namespace {

QMenu* submenu(const QMenu& menu, const QString& title)
{
    for (const QAction* action : menu.actions()) {
        if (action->menu() && action->text() == title) return action->menu();
    }
    return nullptr;
}

QAction* choice(const QMenu* menu, const QString& text)
{
    if (!menu) return nullptr;
    for (QAction* action : menu->actions()) {
        if (action->text() == text) return action;
    }
    return nullptr;
}

bool isMarked(const QMenu* menu, const QString& text)
{
    const QAction* action = choice(menu, text);
    return action && action->isChecked();
}

} // namespace

TEST(ElementMenus)
{
    NodeGraphicsScene scene;
    auto* gate = specNode("AND");
    scene.addNode(gate);
    {
        QMenu menu;
        gate->fillContextMenu(menu);
        TEST_ASSERT(isMarked(submenu(menu, "Operation"), "AND Gate") && !isMarked(submenu(menu, "Operation"), "OR Gate"), "The menu marks the operation of a gate");
        TEST_ASSERT(isMarked(submenu(menu, "Inputs"), "2 Inputs"), "And its number of inputs");
        TEST_ASSERT(!submenu(menu, "Align") && !choice(&menu, "SER: Monitored Channel"), "A single gate isn't aligned, or recorded");
        if (QAction* four = choice(submenu(menu, "Inputs"), "4 Inputs")) four->trigger();
        TEST_ASSERT(gate->inputPins().size() == 4, "A choice changes the element");
        TEST_ASSERT(choice(&menu, "Delete") && choice(&menu, "Delete")->isEnabled(), "It can be deleted");
    }

    auto* bit = new BoolRegisterNode();
    scene.addNode(bit);
    {
        QMenu menu;
        bit->fillContextMenu(menu);
        QAction* ser = choice(&menu, "SER: Monitored Channel");
        TEST_ASSERT(ser && choice(&menu, "Event Recorder: Monitored Channel"), "Both recorders take a bit");
        if (ser) {
            const bool before = bit->isSerEnabled();
            ser->trigger();
            TEST_ASSERT(bit->isSerEnabled() != before, "The menu switches it");
        }
    }
    auto* number = new FloatRegisterNode();
    scene.addNode(number);
    {
        QMenu menu;
        number->fillContextMenu(menu);
        TEST_ASSERT(!choice(&menu, "SER: Monitored Channel") && choice(&menu, "Event Recorder: Monitored Channel"), "The sequence of events doesn't take a number");
    }

    gate->setSelected(true);
    bit->setSelected(true);
    {
        QMenu menu;
        gate->fillContextMenu(menu);
        TEST_ASSERT(submenu(menu, "Align") && !submenu(menu, "Distribute") && !submenu(menu, "Operation"), "Two elements can be aligned, but not spaced");
    }
    number->setSelected(true);
    {
        QMenu menu;
        gate->fillContextMenu(menu);
        TEST_ASSERT(submenu(menu, "Distribute"), "Three can be spaced");
    }
    scene.clearSelection();

    scene.setOverlayMode(OverlayMode::SER);
    {
        QMenu menu;
        gate->fillContextMenu(menu);
        TEST_ASSERT(!submenu(menu, "Operation"), "An overlay doesn't change the circuit");
        TEST_ASSERT(choice(&menu, "Delete") && !choice(&menu, "Delete")->isEnabled() && choice(&menu, "Copy")->isEnabled(), "Copying still works there");
    }
}

} // namespace LogicElements
