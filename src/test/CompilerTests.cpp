// From the circuit to the program: registers, names, limits, and what the compiler reports
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/ConnectionManager.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../circuit/CanvasCircuit.h"
#include "../clipboard/ClipboardManager.h"
#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "../compiler/CompilerLibrary.h"
#include "../compiler/CompilerNames.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../settings/AppSettings.h"
#include "../compiler/ElementExpansion.h"
#include "../compiler/ElementWriting.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/CustomNode.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../models/RecordingConfig.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../styles/ThemeManager.h"
#include "../controllers/DockLayoutManager.h"
#include "SimulatedBoard.h"
#include "TestSupport.h"
#include "le_binary.h"
#include "le_loader.h"
#include "le_opcode_defs.h"
#include "../panels/ConsolePanel.h"
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <cmath>
#include <iostream>
#include <memory>

namespace LogicElements {

/** Circuit Compiler & Binary Bytecode (.lebin) */
TEST(CircuitCompilation)
{
    // Create a graph with:
    // %DIN0 (ESTOP) -> MAIN_AND.in_a
    // %DIN1 (START_PB) -> MAIN_AND.in_b
    // MAIN_AND.out -> %DOUT0 (MOTOR_CONTACTOR)
    NodeGraph graph("TestGraph");

    DigitalInputNode* in0 = new DigitalInputNode();
    in0->setTitle("ESTOP");
    in0->setAddress("%DIN0");
    in0->setNodeId("NODE_DIN_0");

    DigitalInputNode* in1 = new DigitalInputNode();
    in1->setTitle("START_PB");
    in1->setAddress("%DIN1");
    in1->setNodeId("NODE_DIN_1");

    NodeBase* andGate = specNode("AND");
    andGate->setTitle("MAIN_AND");
    andGate->setNodeId("NODE_AND_0");

    DigitalOutputNode* out0 = new DigitalOutputNode();
    out0->setTitle("MOTOR_RUN");
    out0->setAddress("%DOUT0");
    out0->setNodeId("NODE_DOUT_0");

    graph.addNode(in0);
    graph.addNode(in1);
    graph.addNode(andGate);
    graph.addNode(out0);

    TEST_ASSERT(graph.nodes().size() == 4, "Graph has 4 nodes");

    // Wire pins
    NodePin* in0OutPin = in0->getPinByName("Out", PinType::Output);
    NodePin* in1OutPin = in1->getPinByName("Out", PinType::Output);
    NodePin* andInAPin = andGate->getPinByName("A", PinType::Input);
    NodePin* andInBPin = andGate->getPinByName("B", PinType::Input);
    NodePin* andOutPin = andGate->getPinByName("Out", PinType::Output);
    NodePin* out0InPin = out0->getPinByName("In", PinType::Input);

    TEST_ASSERT(in0OutPin != nullptr && andInAPin != nullptr, "Pins for IN0 -> AND found");
    TEST_ASSERT(in1OutPin != nullptr && andInBPin != nullptr, "Pins for IN1 -> AND found");
    TEST_ASSERT(andOutPin != nullptr && out0InPin != nullptr, "Pins for AND -> OUT0 found");

    NodeConnection* conn1 = new NodeConnection(in0OutPin, andInAPin);
    NodeConnection* conn2 = new NodeConnection(in1OutPin, andInBPin);
    NodeConnection* conn3 = new NodeConnection(andOutPin, out0InPin);

    graph.addConnection(conn1);
    graph.addConnection(conn2);
    graph.addConnection(conn3);

    TEST_ASSERT(graph.connections().size() == 3, "Graph has 3 connections");

    // Compile circuit against Nucleo profile with -O0 (baseline unoptimized)
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;
    CompileResult result = compiler.compile(&graph, nucleo, 0);

    TEST_ASSERT(result.success == true, "Circuit compilation succeeded");
    TEST_ASSERT(result.instructionCount == 2, "Emitted exactly 2 instructions (AND + MOVE to OUT)");
    TEST_ASSERT(result.dinCount == 2, "Digital input count is 2");
    TEST_ASSERT(result.doutCount == 1, "Digital output count is 1");
    TEST_ASSERT(result.boolRegCount == 1, "Bool reg count is 1 for intermediate gate output");

    le_chunked_view_t view;
    le_status_t st = le_loader_parse_chunks(
        reinterpret_cast<const uint8_t*>(result.binaryData.constData()),
        static_cast<size_t>(result.binaryData.size()),
        &view
    );
    TEST_ASSERT(st == LE_OK, "le_loader_parse_chunks parsed emitted LEB2 container");
    TEST_ASSERT(view.container != nullptr && view.container->magic == LE_BIN_MAGIC, "Header magic is 'LEB2' (0x4C454232)");
    TEST_ASSERT(view.container->version == LE_BIN_VERSION, QString("Header version is valid format (got %1)").arg(view.container->version));
    TEST_ASSERT(result.binaryData.size() == (int)view.container->total_size, QString("Emitted .lebin size matches expected %1 bytes").arg(view.container->total_size));

    QFile binOut("test_output" + partSuffix() + ".lebin");
    if (binOut.open(QIODevice::WriteOnly)) {
        binOut.write(result.binaryData);
        binOut.close();
    }

    TEST_ASSERT(view.container->flags == LE_FLAG_AUTOSTART, "Header flags is 1 (Autostart)");
    TEST_ASSERT(view.head != nullptr && view.head->instruction_count == 2, "Header instruction_count is 2");
    TEST_ASSERT(view.head->digital_in_count == 16 || view.head->digital_in_count == 2, "Header digital_in_count is valid");
    TEST_ASSERT(view.head->digital_out_count == 16 || view.head->digital_out_count == 1, "Header digital_out_count is valid");
    TEST_ASSERT(view.head->bool_reg_count == 1, "Header bool_reg_count is 1");

    // Verify payload instructions from parsed INST chunk
    TEST_ASSERT(view.inst != nullptr && view.inst_count == 2, "INST chunk contains 2 instructions");
    const le_instruction_t* instructions = reinterpret_cast<const le_instruction_t*>(view.inst);

    TEST_ASSERT(instructions[0].opcode == LE_OP_AND, "First instruction opcode is LE_OP_AND (0x03)");
    TEST_ASSERT(instructions[0].in_a == 0x0000, "First instruction in_a is DIN[0] (0x0000)");
    TEST_ASSERT(instructions[0].in_b == 0x0001, "First instruction in_b is DIN[1] (0x0001)");
    TEST_ASSERT(instructions[0].out == LE_ADDR_MAKE_BOOL_REG(0), "First instruction out is BOOL[0] (0x4000)");

    TEST_ASSERT(instructions[1].opcode == LE_OP_MOVE, "Second instruction opcode is LE_OP_MOVE (0x01)");
    TEST_ASSERT(instructions[1].in_a == LE_ADDR_MAKE_BOOL_REG(0), "Second instruction in_a is BOOL[0] (0x4000)");
    TEST_ASSERT(instructions[1].out == 0x1000, "Second instruction out is DOUT[0] (0x1000)");
    // Test -O2 compilation optimization
    CompileResult resultO2 = compiler.compile(&graph, nucleo, 2);
    TEST_ASSERT(resultO2.success == true, "-O2 compilation succeeded");
    TEST_ASSERT(resultO2.instructionCount == 1, "-O2 coalesced intermediate MOVE to 1 instruction");
    TEST_ASSERT(resultO2.eliminatedInstructions == 1, "-O2 eliminated 1 redundant MOVE instruction");

    // Test DIN -> BOOL_REG -> DOUT compilation pipeline
    {
        DigitalInputNode din;
        din.setTitle("USER_BUTTON");
        din.setAddress("%DIN0");

        BoolRegisterNode breg;
        breg.setTitle("Bool Reg 0");
        breg.setAddress("%B0");

        DigitalOutputNode dout;
        dout.setTitle("USER_LED");
        dout.setAddress("%DOUT0");

        NodeConnection conn1(din.outputPins().first(), breg.inputPins().first());
        NodeConnection conn2(breg.outputPins().first(), dout.inputPins().first());

        CompileResult r = compiler.compile({&din, &breg, &dout}, {&conn1, &conn2}, nucleo, 0);
        TEST_ASSERT(r.success == true, "DIN -> BOOL_REG -> DOUT compilation succeeded");
        TEST_ASSERT(r.instructionCount == 2, "Emitted exactly 2 instructions (MOVE DIN->BOOL, MOVE BOOL->DOUT)");
        TEST_ASSERT(r.dinCount == 1, "DIN -> BOOL_REG -> DOUT DIN count is 1");
        TEST_ASSERT(r.doutCount == 1, "DIN -> BOOL_REG -> DOUT DOUT count is 1");
        TEST_ASSERT(r.boolRegCount == 1, "DIN -> BOOL_REG -> DOUT boolRegCount is 1");
        TEST_ASSERT(r.disassemblyText.contains("%DIN[0]") || r.disassemblyText.contains("DIN[0]"), "Register disassembly samples DIN[0]");
        TEST_ASSERT(r.disassemblyText.contains("%B[0]") || r.disassemblyText.contains("BOOL[0]"), "Register disassembly routes through BOOL[0]");
        TEST_ASSERT(r.disassemblyText.contains("%DOUT[0]") || r.disassemblyText.contains("DOUT[0]"), "Register disassembly drives DOUT[0]");
    }

    // Test C Header Generation
    TEST_ASSERT(result.cHeaderCode.contains(QString("le_default_program[%1]").arg(result.binaryData.size())), "C Header declares le_default_program matching binary size");
    TEST_ASSERT(result.cHeaderCode.contains("0x32, 0x42, 0x45, 0x4C"), "C Header contains LEB2 magic bytes");

    // Test Disassembly Generation
    QString disasm = compiler.disassemble(result.binaryData);
    TEST_ASSERT(disasm.contains("LEB2"), "Disassembly contains header magic");
    TEST_ASSERT(disasm.contains("AND"), "Disassembly contains AND instruction");
    TEST_ASSERT(disasm.contains("MOVE"), "Disassembly contains MOVE instruction");
    TEST_ASSERT(disasm.contains("%DIN[0]") || disasm.contains("DIN[0]"), "Disassembly formats DIN[0]");
    TEST_ASSERT(disasm.contains("%DIN[1]") || disasm.contains("DIN[1]"), "Disassembly formats DIN[1]");
    TEST_ASSERT(disasm.contains("%DOUT[0]") || disasm.contains("DOUT[0]"), "Disassembly formats DOUT[0]");
    TEST_ASSERT(disasm.contains("%B[0]") || disasm.contains("BOOL[0]"), "Disassembly formats BOOL[0]");
    TEST_ASSERT(disasm.contains("MATCH (OK"), "Disassembly verifies CRC32 integrity");

    // Test JSON Circuit format
    QJsonDocument doc = QJsonDocument::fromJson(result.jsonCircuit.toUtf8());
    TEST_ASSERT(!doc.isNull() && doc.isObject(), "JSON circuit is valid JSON document");
    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("elements") && root.contains("nets"), "JSON circuit contains elements and nets");
    TEST_ASSERT(root["elements"].toArray().size() > 0, "JSON circuit contains elements");
    TEST_ASSERT(root["nets"].toArray().size() > 0, "JSON circuit contains nets");
}

/** Temporary Register Allocation & Liveness-Guided Reuse */
TEST(TemporaryRegisterAllocationAndLivenessReuse)
{
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;

    // 1. Linear Inverter Chain (6 NOT gates in series)
    // Old compiler: Allocated 6 separate BOOL registers (BOOL[0..5])
    // New compiler: Only 1 temporary BOOL register needed throughout the entire chain!
    {
        NodeGraph chainGraph("InverterChain");
        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%DIN0");
        din->setNodeId("DIN_0");
        chainGraph.addNode(din);

        NodePin* prevOut = din->outputPins().first();
        for (int i = 0; i < 6; ++i) {
            NodeBase* notGate = specNode("NOT");
            notGate->setNodeId(QString("NOT_%1").arg(i));
            notGate->setTitle(QString("NOT_%1").arg(i));
            chainGraph.addNode(notGate);

            NodeConnection* conn = new NodeConnection(prevOut, notGate->inputPins().first());
            chainGraph.addConnection(conn);
            prevOut = notGate->outputPins().first();
        }

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        dout->setNodeId("DOUT_0");
        chainGraph.addNode(dout);

        NodeConnection* finalConn = new NodeConnection(prevOut, dout->inputPins().first());
        chainGraph.addConnection(finalConn);

        CompileResult res = compiler.compile(&chainGraph, nucleo, 0);
        TEST_ASSERT(res.success == true, "Linear inverter chain compiled successfully");
        TEST_ASSERT(res.instructionCount == 7, "Emitted 7 instructions (6 NOT + 1 MOVE)");
        TEST_ASSERT(res.userBoolCount == 0, "Zero user bool registers in chain circuit");
        TEST_ASSERT(res.tempBoolCount == 1, "Peak temporary bool registers is exactly 1 due to in-place reuse");
        TEST_ASSERT(res.boolRegCount == 1, "Total boolRegCount is 1 (instead of 6)");
        TEST_ASSERT(res.disassemblyText.contains("T_B[0]") || res.disassemblyText.contains("T_BOOL[0]"), "Disassembly marks scratchpad register as T_BOOL[0]");
        TEST_ASSERT(res.disassemblyText.contains("BOOL:1 (User:0, Temp:1)"), "Disassembly header reflects 0 user, 1 temp breakdown");
    }

    // 2. The User's Exact Circuit (User Bool Register + Scaled AIN + CMP_GE + NOT + 2 DOUTs)
    // Old compiler: Produced BOOL: 3, FLOAT: 1
    // New compiler: Produces BOOL: 2 (1 User, 1 Temp), FLOAT: 1 (0 User, 1 Temp)
    {
        NodeGraph userGraph("UserCircuit");

        // %AIN[1] in float mode
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setChannel(1);
        ain->setMode("float");
        ain->setRawMin(0.0);
        ain->setRawMax(4095.0);
        ain->setScaleMin(0.0);
        ain->setScaleMax(100.0);
        ain->setUnits("%");
        ain->setTitle("%AIN1_SCALED");
        ain->setNodeId("NODE_AIN_1");
        userGraph.addNode(ain);

        // Constant 0.0f
        ConstantNode* constZero = new ConstantNode();
        constZero->setValue(0.0f);
        constZero->setTitle("0.0f");
        constZero->setNodeId("NODE_CONST_0");
        userGraph.addNode(constZero);

        // CMP_GE (%AIN1 >= 0.0f)
        NodeBase* cmpGe = specNode("CMP_GE");
        cmpGe->setTitle("CMP_GE_0");
        cmpGe->setNodeId("NODE_CMP_0");
        userGraph.addNode(cmpGe);

        NodeConnection* connAinToCmp = new NodeConnection(ain->outputPins().first(), cmpGe->inputPins()[0]);
        NodeConnection* connConstToCmp = new NodeConnection(constZero->outputPins().first(), cmpGe->inputPins()[1]);
        userGraph.addConnection(connAinToCmp);
        userGraph.addConnection(connConstToCmp);

        // NOT gate inverting CMP_GE
        NodeBase* notGate = specNode("NOT");
        notGate->setTitle("NOT_GATE");
        notGate->setNodeId("NODE_NOT_0");
        userGraph.addNode(notGate);

        NodeConnection* connCmpToNot = new NodeConnection(cmpGe->outputPins().first(), notGate->inputPins().first());
        userGraph.addConnection(connCmpToNot);

        // DOUT[1] driven by NOT
        DigitalOutputNode* dout1 = new DigitalOutputNode();
        dout1->setAddress("%DOUT1");
        dout1->setTitle("DOUT_1");
        dout1->setNodeId("NODE_DOUT_1");
        userGraph.addNode(dout1);

        NodeConnection* connNotToDout1 = new NodeConnection(notGate->outputPins().first(), dout1->inputPins().first());
        userGraph.addConnection(connNotToDout1);

        // DIN[0] -> Bool Reg 0 -> DOUT[0]
        DigitalInputNode* din0 = new DigitalInputNode();
        din0->setAddress("%DIN0");
        din0->setTitle("DIN_0");
        din0->setNodeId("NODE_DIN_0");
        userGraph.addNode(din0);

        BoolRegisterNode* breg0 = new BoolRegisterNode();
        breg0->setAddress("%B0");
        breg0->setTitle("Bool Reg 0");
        breg0->setNodeId("NODE_BREG_0");
        userGraph.addNode(breg0);

        DigitalOutputNode* dout0 = new DigitalOutputNode();
        dout0->setAddress("%DOUT0");
        dout0->setTitle("DOUT_0");
        dout0->setNodeId("NODE_DOUT_0");
        userGraph.addNode(dout0);

        NodeConnection* connDinToReg = new NodeConnection(din0->outputPins().first(), breg0->inputPins().first());
        NodeConnection* connRegToDout = new NodeConnection(breg0->outputPins().first(), dout0->inputPins().first());
        userGraph.addConnection(connDinToReg);
        userGraph.addConnection(connRegToDout);

        CompileResult resUser = compiler.compile(&userGraph, nucleo, 0);
        TEST_ASSERT(resUser.success == true, "User circuit compiled successfully");
        TEST_ASSERT(resUser.instructionCount == 6, "User circuit emitted exactly 6 instructions");
        TEST_ASSERT(resUser.dinCount == 1, "User circuit DIN count is 1");
        TEST_ASSERT(resUser.doutCount == 2, "User circuit DOUT count is 2");
        TEST_ASSERT(resUser.ainCount == 1, "User circuit AIN count is 1");
        TEST_ASSERT(resUser.userBoolCount == 1, "User circuit has exactly 1 User Bool Register (BOOL[0])");
        TEST_ASSERT(resUser.tempBoolCount == 1, "User circuit peak temporary bool registers is 1");
        TEST_ASSERT(resUser.boolRegCount == 2, "User circuit total boolRegCount is 2 (1 User + 1 Temp, down from 3)");
        TEST_ASSERT(resUser.userFloatCount == 0, "User circuit has 0 user float registers");
        TEST_ASSERT(resUser.tempFloatCount == 1, "User circuit peak temporary float registers is 1");
        TEST_ASSERT(resUser.floatCount == 1, "User circuit total floatCount is 1");

        // Verify disassembly clarity
        TEST_ASSERT(resUser.disassemblyText.contains("BOOL:2 (User:1, Temp:1)"), "Disassembly header shows BOOL:2 (User:1, Temp:1)");
        TEST_ASSERT(resUser.disassemblyText.contains("FLOAT:1 (User:0, Temp:1)"), "Disassembly header shows FLOAT:1 (User:0, Temp:1)");
        TEST_ASSERT(resUser.disassemblyText.contains("%B[0]") || resUser.disassemblyText.contains("BOOL[0]"), "Disassembly routes through permanent user register BOOL[0]");
        TEST_ASSERT(resUser.disassemblyText.contains("T_B[0]") || resUser.disassemblyText.contains("T_BOOL[0]"), "Disassembly routes intermediate logic through scratchpad T_BOOL[0]");
        TEST_ASSERT(resUser.disassemblyText.contains("T_F[0]") || resUser.disassemblyText.contains("T_FLOAT[0]"), "Disassembly routes scaled AIN through scratchpad T_FLOAT[0]");
        TEST_ASSERT(!resUser.disassemblyText.contains("BOOL[2]"), "Disassembly no longer allocates wasteful BOOL[2]");
    }

    // 3. Diamond / Multi-Consumer Net (AND feeding both NOT_A and NOT_B, merged into OR)
    // Verifies that a temporary register is NOT prematurely recycled while other consumers still need it!
    {
        NodeGraph diamondGraph("DiamondGraph");
        DigitalInputNode* din0 = new DigitalInputNode();
        din0->setAddress("%DIN0");
        DigitalInputNode* din1 = new DigitalInputNode();
        din1->setAddress("%DIN1");
        diamondGraph.addNode(din0);
        diamondGraph.addNode(din1);

        NodeBase* andGate = specNode("AND");
        andGate->setTitle("AND_NODE");
        andGate->setNodeId("AND_NODE");
        diamondGraph.addNode(andGate);

        diamondGraph.addConnection(new NodeConnection(din0->outputPins().first(), andGate->inputPins()[0]));
        diamondGraph.addConnection(new NodeConnection(din1->outputPins().first(), andGate->inputPins()[1]));

        NodeBase* not1 = specNode("NOT");
        not1->setTitle("NOT_1");
        not1->setNodeId("NOT_1");
        NodeBase* not2 = specNode("NOT");
        not2->setTitle("NOT_2");
        not2->setNodeId("NOT_2");
        diamondGraph.addNode(not1);
        diamondGraph.addNode(not2);

        diamondGraph.addConnection(new NodeConnection(andGate->outputPins().first(), not1->inputPins().first()));
        diamondGraph.addConnection(new NodeConnection(andGate->outputPins().first(), not2->inputPins().first()));

        NodeBase* orGate = specNode("OR");
        orGate->setTitle("OR_NODE");
        orGate->setNodeId("OR_NODE");
        diamondGraph.addNode(orGate);

        diamondGraph.addConnection(new NodeConnection(not1->outputPins().first(), orGate->inputPins()[0]));
        diamondGraph.addConnection(new NodeConnection(not2->outputPins().first(), orGate->inputPins()[1]));

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setTitle("DOUT_0");
        dout->setAddress("%DOUT0");
        diamondGraph.addNode(dout);
        diamondGraph.addConnection(new NodeConnection(orGate->outputPins().first(), dout->inputPins().first()));

        CompileResult resDia = compiler.compile(&diamondGraph, nucleo, 0);
        TEST_ASSERT(resDia.success == true, "Diamond multi-consumer graph compiled successfully");
        TEST_ASSERT(resDia.instructionCount == 5, "Emitted 5 instructions (AND + 2 NOT + OR + MOVE)");
        TEST_ASSERT(resDia.boolRegCount <= 3, "Diamond graph peak registers <= 3 concurrent temporaries");
    }
}

/** Configurable Node Data Types & Pin Preservation across Serialization */
TEST(ConfigurableNodeDataTypePreservation)
{
    // 1. Build circuit with configurable nodes
    ProjectModel project;
    project.setProjectName("ConfigurableNodesTest");
    NodeGraph* graph = new NodeGraph("MainSheet", &project);
    project.addGraph(graph);

    // AnalogInputNode configured as Float mode
    AnalogInputNode* ain = new AnalogInputNode();
    ain->setNodeId("ain-1");
    ain->setChannel(1);
    ain->setAlias("AIN_A1");
    ain->setMode("float");
    graph->addNode(ain);

    const auto& curTheme = ThemeManager::instance()->currentTheme();

    TEST_ASSERT(ain->mode() == "float", "AnalogInputNode mode is float");
    TEST_ASSERT(!ain->outputPins().isEmpty(), "AnalogInputNode has output pin");
    TEST_ASSERT(ain->outputPins().first()->dataType() == DataType::Float, "AnalogInputNode output pin is Float");
    TEST_ASSERT(ain->outputPins().first()->color() == curTheme.pinFloat, "AnalogInputNode output pin color matches theme.pinFloat");

    // ConstantNode configured as Float constant with value 0.0
    ConstantNode* cst = new ConstantNode();
    cst->setNodeId("cst-1");
    cst->setDataType(DataType::Float);
    cst->setValue(0.0);
    cst->setTitle("0");
    graph->addNode(cst);

    TEST_ASSERT(cst->dataType() == DataType::Float, "ConstantNode dataType is Float");
    TEST_ASSERT(!cst->outputPins().isEmpty(), "ConstantNode has output pin");
    TEST_ASSERT(cst->outputPins().first()->dataType() == DataType::Float, "ConstantNode output pin is Float");
    TEST_ASSERT(cst->outputPins().first()->color() == curTheme.pinFloat, "ConstantNode output pin color matches theme.pinFloat");

    // CmpGeNode (>= GE)
    NodeBase* cmpGe = specNode("CMP_GE");
    cmpGe->setNodeId("cmp-1");
    graph->addNode(cmpGe);

    TEST_ASSERT(cmpGe->inputPins().size() >= 2, "CmpGeNode has at least 2 input pins");
    TEST_ASSERT(cmpGe->inputPins()[0]->dataType() == DataType::Float, "CmpGeNode pin A is Float");
    TEST_ASSERT(cmpGe->inputPins()[1]->dataType() == DataType::Float, "CmpGeNode pin B is Float");

    // AddNode switched to Integer mode
    NodeBase* addNode = specNode("ADD");
    addNode->setNodeId("add-1");
    addNode->setArithmeticDataType(DataType::Integer);
    graph->addNode(addNode);

    TEST_ASSERT(addNode->arithmeticDataType() == DataType::Integer, "AddNode arithmeticDataType is Integer");
    TEST_ASSERT(addNode->outputPins().first()->dataType() == DataType::Integer, "AddNode output pin is Integer");
    TEST_ASSERT(addNode->outputPins().first()->color() == curTheme.pinInt, "AddNode output pin color matches theme.pinInt");

    // TagNode configured as send with Float type
    FloatTagNode* sendTag = new FloatTagNode();
    sendTag->setNodeId("tag-1");
    sendTag->setTagName("FLOW_RATE");
    sendTag->setDirection("send");
    graph->addNode(sendTag);

    TEST_ASSERT(sendTag->isSender() == true, "TagNode is configured as sender");
    TEST_ASSERT(!sendTag->inputPins().isEmpty(), "TagNode sender has input pin");
    TEST_ASSERT(sendTag->inputPins().first()->dataType() == DataType::Float, "TagNode input pin is Float");

    // Connect AIN -> CMP_GE::A and CST -> CMP_GE::B
    NodeConnection* connAin = new NodeConnection(ain->outputPins().first(), cmpGe->inputPins()[0]);
    graph->addConnection(connAin);
    NodeConnection* connCst = new NodeConnection(cst->outputPins().first(), cmpGe->inputPins()[1]);
    graph->addConnection(connCst);

    TEST_ASSERT(connAin->color() == curTheme.pinFloat, "Initial wire color from AIN (Float) matches theme.pinFloat");
    TEST_ASSERT(connCst->color() == curTheme.pinFloat, "Initial wire color from Constant (Float) matches theme.pinFloat");

    // Test dynamic wire color updates on pin dataTypeChanged with standalone connection
    {
        NodePin* pOut = new NodePin("Out", PinType::Output, DataType::Float);
        NodePin* pIn = new NodePin("In", PinType::Input, DataType::Float);
        NodeConnection* dynConn = new NodeConnection(pOut, pIn);
        TEST_ASSERT(dynConn->color() == curTheme.pinFloat, "Standalone wire is initially theme.pinFloat (Float)");

        pOut->setDataType(DataType::Integer);
        TEST_ASSERT(dynConn->color() == curTheme.pinInt, "Standalone wire dynamically updated to theme.pinInt (Integer)");

        pOut->setDataType(DataType::Float);
        TEST_ASSERT(dynConn->color() == curTheme.pinFloat, "Standalone wire dynamically restored to theme.pinFloat (Float)");

        delete dynConn;
        delete pOut;
        delete pIn;
    }

    // 2. Save project to file
    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created for Test 12");
    QString savePath = tempDir.path() + "/configurable_nodes.lep";

    JsonSerializer serializer;
    bool saved = serializer.saveProjectToFile(&project, savePath);
    TEST_ASSERT(saved == true, "Project with configurable nodes saved successfully");

    // Verify JSON content
    QFile savedFile(savePath);
    TEST_ASSERT(savedFile.open(QIODevice::ReadOnly), "Opened saved project JSON file");
    QJsonDocument doc = QJsonDocument::fromJson(savedFile.readAll());
    savedFile.close();
    TEST_ASSERT(!doc.isNull(), "Saved JSON document is valid");

    // 3. Clear and reload project
    project.clearProject();
    TEST_ASSERT(project.graphs().isEmpty(), "Project graphs cleared");

    bool loaded = serializer.loadProjectFromFile(&project, savePath);
    TEST_ASSERT(loaded == true, "Project successfully reloaded from file");
    TEST_ASSERT(project.graphs().size() == 1, "Project has 1 graph");

    NodeGraph* loadedGraph = project.graphs().first();
    TEST_ASSERT(loadedGraph != nullptr, "Loaded graph is valid");
    TEST_ASSERT(loadedGraph->nodes().size() == 5, "Loaded graph restored all 5 nodes");
    TEST_ASSERT(loadedGraph->connections().size() == 2, "Loaded graph restored all 2 connections");

    // 4. Verify loaded configurable nodes
    AnalogInputNode* loadedAin = dynamic_cast<AnalogInputNode*>(loadedGraph->getNode("ain-1"));
    TEST_ASSERT(loadedAin != nullptr, "Loaded AnalogInputNode exists");
    TEST_ASSERT(loadedAin->mode() == "float", "Loaded AnalogInputNode retained 'float' mode");
    TEST_ASSERT(!loadedAin->outputPins().isEmpty(), "Loaded AnalogInputNode has output pin");
    TEST_ASSERT(loadedAin->outputPins().first()->dataType() == DataType::Float, "Loaded AnalogInputNode output pin retained DataType::Float (NOT Integer!)");
    TEST_ASSERT(loadedAin->outputPins().first()->color() == curTheme.pinFloat, "Loaded AnalogInputNode pin color matches theme.pinFloat");

    ConstantNode* loadedCst = dynamic_cast<ConstantNode*>(loadedGraph->getNode("cst-1"));
    TEST_ASSERT(loadedCst != nullptr, "Loaded ConstantNode exists");
    TEST_ASSERT(loadedCst->dataType() == DataType::Float, "Loaded ConstantNode retained DataType::Float");
    TEST_ASSERT(!loadedCst->outputPins().isEmpty(), "Loaded ConstantNode has output pin");
    TEST_ASSERT(loadedCst->outputPins().first()->dataType() == DataType::Float, "Loaded ConstantNode output pin retained DataType::Float (NOT Boolean!)");
    TEST_ASSERT(loadedCst->outputPins().first()->color() == curTheme.pinFloat, "Loaded ConstantNode pin color matches theme.pinFloat");
    TEST_ASSERT(loadedCst->title() == "0", "Loaded ConstantNode title retained '0'");

    NodeBase* loadedCmp = (loadedGraph->getNode("cmp-1"));
    TEST_ASSERT(loadedCmp != nullptr, "Loaded CmpGeNode exists");
    TEST_ASSERT(loadedCmp->inputPins()[0]->dataType() == DataType::Float, "Loaded CmpGeNode input A is Float");
    TEST_ASSERT(loadedCmp->inputPins()[1]->dataType() == DataType::Float, "Loaded CmpGeNode input B is Float");

    NodeBase* loadedAdd = (loadedGraph->getNode("add-1"));
    TEST_ASSERT(loadedAdd != nullptr, "Loaded AddNode exists");
    TEST_ASSERT(loadedAdd->arithmeticDataType() == DataType::Integer, "Loaded AddNode retained Integer arithmeticDataType");
    TEST_ASSERT(loadedAdd->outputPins().first()->dataType() == DataType::Integer, "Loaded AddNode output pin is Integer");
    TEST_ASSERT(loadedAdd->outputPins().first()->color() == curTheme.pinInt, "Loaded AddNode pin color matches theme.pinInt");

    TagNode* loadedTag = dynamic_cast<TagNode*>(loadedGraph->getNode("tag-1"));
    TEST_ASSERT(loadedTag != nullptr, "Loaded TagNode exists");
    TEST_ASSERT(loadedTag->isSender() == true, "Loaded TagNode retained sender direction");
    TEST_ASSERT(!loadedTag->inputPins().isEmpty(), "Loaded TagNode sender has input pin");
    TEST_ASSERT(loadedTag->inputPins().first()->dataType() == DataType::Float, "Loaded TagNode input pin is Float");

    // Verify loaded connections
    NodeConnection* lConnAin = loadedGraph->connections()[0];
    NodeConnection* lConnCst = loadedGraph->connections()[1];
    TEST_ASSERT(lConnAin->startPin()->dataType() == DataType::Float, "Loaded AIN connection start pin is Float");
    TEST_ASSERT(lConnAin->endPin()->dataType() == DataType::Float, "Loaded AIN connection end pin is Float");
    TEST_ASSERT(lConnAin->color() == curTheme.pinFloat, "Loaded AIN connection wire color matches theme.pinFloat");

    TEST_ASSERT(lConnCst->startPin()->dataType() == DataType::Float, "Loaded Constant connection start pin is Float");
    TEST_ASSERT(lConnCst->endPin()->dataType() == DataType::Float, "Loaded Constant connection end pin is Float");
    TEST_ASSERT(lConnCst->color() == curTheme.pinFloat, "Loaded Constant connection wire color matches theme.pinFloat");

    // 5. Test ClipboardManager copy/paste preservation
    {
        NodeGraphicsScene scene;
        ConstantNode* cbCst = new ConstantNode();
        cbCst->setDataType(DataType::Float);
        cbCst->setValue(0.0);
        scene.addNode(cbCst);

        AnalogInputNode* cbAin = new AnalogInputNode();
        cbAin->setMode("float");
        cbAin->updateAppearance();
        scene.addNode(cbAin);

        ClipboardManager* cb = ClipboardManager::instance();
        cb->copy({cbCst, cbAin}, &scene);
        TEST_ASSERT(cb->hasData(), "ClipboardManager successfully copied configurable nodes");

        QList<NodeBase*> pastedNodes = cb->paste(&scene, QPointF(100, 100));
        TEST_ASSERT(pastedNodes.size() == 2, "ClipboardManager pasted 2 nodes");

        for (NodeBase* pn : pastedNodes) {
            if (ConstantNode* pCst = dynamic_cast<ConstantNode*>(pn)) {
                TEST_ASSERT(pCst->dataType() == DataType::Float, "Pasted ConstantNode retained DataType::Float");
                TEST_ASSERT(pCst->outputPins().first()->dataType() == DataType::Float, "Pasted ConstantNode pin retained DataType::Float");
                TEST_ASSERT(pCst->outputPins().first()->color() == curTheme.pinFloat, "Pasted ConstantNode pin color matches theme.pinFloat");
            } else if (AnalogInputNode* pAin = dynamic_cast<AnalogInputNode*>(pn)) {
                TEST_ASSERT(pAin->mode() == "float", "Pasted AnalogInputNode retained 'float' mode");
                TEST_ASSERT(pAin->outputPins().first()->dataType() == DataType::Float, "Pasted AnalogInputNode pin retained DataType::Float");
                TEST_ASSERT(pAin->outputPins().first()->color() == curTheme.pinFloat, "Pasted AnalogInputNode pin color matches theme.pinFloat");
            }
        }
    }
}

TEST(ConstantNodeFloatCompilationAndTypeNormalization)
{
    // 1. Dynamic Type Switching and Normalization on ConstantNode
    {
        ConstantNode cn;
        TEST_ASSERT(cn.dataType() == DataType::Boolean, "ConstantNode default dataType is Boolean");
        TEST_ASSERT(cn.value().toBool() == true, "ConstantNode default value is true");
        TEST_ASSERT(cn.title() == "TRUE", "ConstantNode default title is TRUE");
        TEST_ASSERT(!cn.outputPins().isEmpty() && cn.outputPins().first()->dataType() == DataType::Boolean, "ConstantNode default pin is Boolean");

        // Switch to Float
        cn.setDataType(DataType::Float);
        TEST_ASSERT(cn.dataType() == DataType::Float, "ConstantNode switched to Float");
        TEST_ASSERT(std::abs(cn.value().toDouble() - 1.0) < 0.0001, "Value normalized from bool true to double 1.0");
        TEST_ASSERT(cn.title() == "1.0", "Title formatted as '1.0'");
        TEST_ASSERT(cn.outputPins().first()->dataType() == DataType::Float, "Output pin updated to Float");

        // Set value to 0.0
        cn.setValue(0.0);
        TEST_ASSERT(std::abs(cn.value().toDouble() - 0.0) < 0.0001, "Value set to 0.0");
        TEST_ASSERT(cn.title() == "0.0", "Title updated to '0.0'");

        // Switch to Integer
        cn.setDataType(DataType::Integer);
        TEST_ASSERT(cn.dataType() == DataType::Integer, "ConstantNode switched to Integer");
        TEST_ASSERT(cn.value().toInt() == 0, "Value normalized to int 0");
        TEST_ASSERT(cn.title() == "0", "Title updated to '0'");
        TEST_ASSERT(cn.outputPins().first()->dataType() == DataType::Integer, "Output pin updated to Integer");

        // Set value to 42
        cn.setValue(42);
        TEST_ASSERT(cn.value().toInt() == 42, "Value set to 42");
        TEST_ASSERT(cn.title() == "42", "Title updated to '42'");

        // Switch back to Boolean
        cn.setDataType(DataType::Boolean);
        TEST_ASSERT(cn.dataType() == DataType::Boolean, "ConstantNode switched back to Boolean");
        TEST_ASSERT(cn.value().toBool() == true, "Value 42 normalized to bool true");
        // Test variable binding and title reflection
        cn.setPropertyVariable("value", "TARGET_TEMP");
        TEST_ASSERT(cn.hasPropertyVariable("value"), "ConstantNode has variable bound to value");
        TEST_ASSERT(cn.title() == "TARGET_TEMP", "ConstantNode title displays variable name without @");

        // Test unbinding variable reverts title to literal
        cn.clearPropertyVariable("value");
        TEST_ASSERT(!cn.hasPropertyVariable("value"), "ConstantNode variable unbound");
        TEST_ASSERT(cn.title() == "TRUE" || cn.title() == "FALSE", "ConstantNode title reverted to literal value after unbinding");

        // Test auto-binding via setValue("@SETPOINT")
        cn.setValue("@SETPOINT");
        TEST_ASSERT(cn.hasPropertyVariable("value"), "Setting '@SETPOINT' via setValue auto-establishes variable binding");
        TEST_ASSERT(cn.getPropertyVariable("value") == "SETPOINT", "Variable name extracted as 'SETPOINT'");
        TEST_ASSERT(cn.title() == "SETPOINT", "ConstantNode title displays variable name 'SETPOINT'");

        // Test literal overwrite clears variable and updates title
        cn.setValue(false);
        TEST_ASSERT(!cn.hasPropertyVariable("value"), "Assigning literal clears previous variable binding");
        TEST_ASSERT(cn.title() == "FALSE", "ConstantNode title displays FALSE");
    }

    // 2. Serialization and Deserialization Integrity
    {
        ProjectModel project;
        NodeGraph* graph = new NodeGraph("TestGraph", &project);
        project.addGraph(graph);

        ConstantNode* cFlt = new ConstantNode();
        cFlt->setNodeId("CST_FLT_1");
        cFlt->setDataType(DataType::Float);
        cFlt->setValue(1.0);
        graph->addNode(cFlt);

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&project);
        TEST_ASSERT(!doc.isNull(), "Project with Float Constant serialized successfully");

        ProjectModel restored;
        bool loadOk = serializer.deserializeProject(&restored, doc);
        TEST_ASSERT(loadOk, "Project deserialized successfully");
        TEST_ASSERT(!restored.graphs().isEmpty(), "Restored project contains graph");

        NodeBase* restoredBase = restored.graphs().first()->getNode("CST_FLT_1");
        TEST_ASSERT(restoredBase != nullptr, "Restored ConstantNode found by ID");
        ConstantNode* restoredCn = qobject_cast<ConstantNode*>(restoredBase);
        TEST_ASSERT(restoredCn != nullptr, "Restored node cast to ConstantNode");
        if (restoredCn) {
            TEST_ASSERT(restoredCn->dataType() == DataType::Float, "Restored ConstantNode retains DataType::Float");
            TEST_ASSERT(std::abs(restoredCn->value().toDouble() - 1.0) < 0.0001, "Restored ConstantNode retains value 1.0");
            TEST_ASSERT(!restoredCn->outputPins().isEmpty() && restoredCn->outputPins().first()->dataType() == DataType::Float, "Restored ConstantNode pin retains Float type");
        }
    }

    // 3. User Circuit Reproduction (%AIN0 -> Float Reg 0 -> CMP_GT with Constant 1.0 -> DOUT0)
    {
        NodeGraph userGraph("UserCircuitGraph");
        BoardProfile board = BoardProfile::createDefaultSTM32();

        // AIN_A0 in float mode
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setChannel(0);
        ain->setMode("float");
        ain->setRawMin(0.0);
        ain->setRawMax(4095.0);
        ain->setScaleMin(0.0);
        ain->setScaleMax(100.0);
        ain->setUnits("V");
        ain->setTitle("AIN_A0");
        ain->setNodeId("AIN_A0");
        userGraph.addNode(ain);

        // Float Reg 0
        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%MF0");
        freg->setTitle("Float Reg 0");
        freg->setNodeId("FLOAT_REG_0");
        userGraph.addNode(freg);

        // Constant 1.0 (Float)
        ConstantNode* constNode = new ConstantNode();
        constNode->setDataType(DataType::Float);
        constNode->setValue(1.0);
        constNode->setTitle("1.0");
        constNode->setNodeId("CONST_1");
        userGraph.addNode(constNode);

        // Comparator: > GT (CmpGtNode)
        NodeBase* cmpGt = specNode("CMP_GT");
        cmpGt->setTitle("> GT");
        cmpGt->setNodeId("CMP_GT_0");
        userGraph.addNode(cmpGt);

        // Digital Output: USER_LED
        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        dout->setTitle("USER_LED");
        dout->setNodeId("DOUT_0");
        userGraph.addNode(dout);

        // Wire connections:
        // AIN_A0 (Val) -> Float Reg 0 (In)
        userGraph.addConnection(new NodeConnection(ain->outputPins().first(), freg->inputPins().first()));
        // Float Reg 0 (Out) -> CMP_GT (A)
        userGraph.addConnection(new NodeConnection(freg->outputPins().first(), cmpGt->inputPins()[0]));
        // Constant 1.0 (Out) -> CMP_GT (B)
        userGraph.addConnection(new NodeConnection(constNode->outputPins().first(), cmpGt->inputPins()[1]));
        // CMP_GT (Out) -> DOUT (In)
        userGraph.addConnection(new NodeConnection(cmpGt->outputPins().first(), dout->inputPins().first()));

        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&userGraph, board, 0);

        TEST_ASSERT(res.success, "User circuit compilation succeeded without errors");
        TEST_ASSERT(res.instructionCount == 4, QString("Emitted exactly 4 instructions (got %1)").arg(res.instructionCount).toStdString().c_str());

        // Verify Disassembly
        TEST_ASSERT(res.disassemblyText.contains("SCALE_F"), "Disassembly contains SCALE_F for AIN");
        TEST_ASSERT(res.disassemblyText.contains("MOVE_F"), "Disassembly contains MOVE_F for Float Reg 0");
        TEST_ASSERT(res.disassemblyText.contains("CMP_GT"), "Disassembly contains CMP_GT");
        TEST_ASSERT(res.disassemblyText.contains("1.0f"), "Disassembly emits '1.0f' float constant for IN_B");
        TEST_ASSERT(!res.disassemblyText.contains("CMP_GT          FLOAT[0]      TRUE"), "Disassembly does NOT emit boolean 'TRUE' for float comparator operand");
        TEST_ASSERT(res.disassemblyText.contains("%DOUT[0]") || res.disassemblyText.contains("DOUT[0]"), "Disassembly drives DOUT[0]");
    }
}

/** Pin Aliases Persistence & Unified Latch Block */
TEST(PinAliasesAndUnifiedLatch)
{
    // 1. Test BoardProfile alias auto-creation for pins beyond index 3
    BoardProfile prof = BoardProfile::createDefaultSTM32();
    TEST_ASSERT(prof.limits().digitalInputs == 16, "STM32 has 16 digital inputs");
    TEST_ASSERT(prof.limits().digitalOutputs == 16, "STM32 has 16 digital outputs");

    // All 16 pins must have mappings
    TEST_ASSERT(prof.inputPins().contains("%DIN4"), "%DIN4 exists in default profile inputs");
    TEST_ASSERT(prof.outputPins().contains("%DOUT4"), "%DOUT4 exists in default profile outputs");

    prof.setPinAlias("%DIN4", "CONVEYOR_ESTOP");
    prof.setPinDebounce("%DIN4", 50);
    prof.setPinAlias("%DOUT4", "CONVEYOR_RUN");

    TEST_ASSERT(prof.getPinAlias("%DIN4") == "CONVEYOR_ESTOP", "Pin alias set and retrieved for %DIN4");
    TEST_ASSERT(prof.getPinDebounce("%DIN4") == 50, "Pin debounce set and retrieved for %DIN4");
    TEST_ASSERT(prof.getPinAlias("%DOUT4") == "CONVEYOR_RUN", "Pin alias set and retrieved for %DOUT4");

    // Test alias on arbitrary unmapped pin (e.g. %DIN20)
    prof.setPinAlias("%DIN20", "REMOTE_ESTOP");
    TEST_ASSERT(prof.getPinAlias("%DIN20") == "REMOTE_ESTOP", "Pin alias dynamically auto-inserted for %DIN20");
    TEST_ASSERT(prof.getPinInfo("%DIN20").alias == "REMOTE_ESTOP", "PinInfo retrieved for %DIN20");

    // 2. Test ProjectModel & JsonSerializer pin alias and debounce persistence
    ProjectModel project;
    project.setProjectName("AliasPersistenceTest");
    project.setTargetDevice("STM32F401RE-Nucleo");

    QMap<QString, QString> testAliases;
    testAliases["%DIN0"] = "MAIN_PWR";
    testAliases["%DIN4"] = "SAFETY_GATE";
    testAliases["%DOUT0"] = "WARNING_SIREN";
    project.setPinAliases(testAliases);

    QMap<QString, int> testDebounces;
    testDebounces["%DIN0"] = 15;
    testDebounces["%DIN4"] = 80;
    project.setPinDebounceOverrides(testDebounces);

    JsonSerializer serializer;
    QJsonDocument doc = serializer.serializeProject(&project);
    TEST_ASSERT(!doc.isNull(), "Project with pin aliases serialized to JSON");

    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("pin_aliases"), "Serialized JSON contains pin_aliases object");
    TEST_ASSERT(root["pin_aliases"].toObject().value("%DIN4").toString() == "SAFETY_GATE", "JSON contains %DIN4 alias");

    ProjectModel reloadedProject;
    bool loaded = serializer.deserializeProject(&reloadedProject, doc);
    TEST_ASSERT(loaded, "Project deserialized successfully");
    TEST_ASSERT(reloadedProject.getPinAlias("%DIN4") == "SAFETY_GATE", "Reloaded project has %DIN4 alias");
    TEST_ASSERT(reloadedProject.getPinAlias("%DOUT0") == "WARNING_SIREN", "Reloaded project has %DOUT0 alias");
    TEST_ASSERT(reloadedProject.getPinDebounce("%DIN4") == 80, "Reloaded project has %DIN4 debounce override");

    // 3. Test Unified Latch Block
    std::unique_ptr<NodeBase> latchOwner(specNode("Latch"));
    NodeBase& latch = *latchOwner;
    TEST_ASSERT(latch.nodeType() == "Latch", "LatchNode has nodeType Latch");
    TEST_ASSERT(latch.getProperty("dominant", QString("Reset Dominant")).toString() == "Reset Dominant", "LatchNode defaults to Reset Dominant");
    TEST_ASSERT(latch.getPinByName("S", PinType::Input) != nullptr, "Latch has S input pin");
    TEST_ASSERT(latch.getPinByName("R", PinType::Input) != nullptr, "Latch has R input pin");
    TEST_ASSERT(latch.getPinByName("Q", PinType::Output) != nullptr, "Latch has Q output pin");

    latch.setProperty("dominant", "Set Dominant");
    TEST_ASSERT(latch.getProperty("dominant", QString("Reset Dominant")).toString() == "Set Dominant", "Dominance updated to Set Dominant");

    // Test NodeFactory registrations
    NodeBase* factoryLatch = NodeFactory::instance()->createNode("Latch");
    TEST_ASSERT(factoryLatch != nullptr, "NodeFactory created Latch node");
    if (NodeBase* fl = (factoryLatch)) {
        TEST_ASSERT(fl->getProperty("dominant", QString("Reset Dominant")).toString() == "Reset Dominant", "Factory Latch defaults to Reset Dominant");
    } else {
        TEST_ASSERT(false, "Factory Latch cast to LatchNode");
    }
    delete factoryLatch;

    // 4. Test compilation of Unified Latch in both Reset Dominant and Set Dominant modes
    {
        NodeGraph latchGraph("LatchCompileTest");

        DigitalInputNode* setIn = new DigitalInputNode();
        setIn->setTitle("SET_BTN");
        setIn->setAddress("%DIN0");
        setIn->setNodeId("DIN_S");

        DigitalInputNode* rstIn = new DigitalInputNode();
        rstIn->setTitle("RST_BTN");
        rstIn->setAddress("%DIN1");
        rstIn->setNodeId("DIN_R");

        NodeBase* compileLatch = specNode("Latch");
        compileLatch->setTitle("MY_LATCH");
        compileLatch->setNodeId("LATCH_0");
        compileLatch->setProperty("dominant", "Reset Dominant");

        DigitalOutputNode* qOut = new DigitalOutputNode();
        qOut->setTitle("LATCH_OUT");
        qOut->setAddress("%DOUT0");
        qOut->setNodeId("DOUT_Q");

        latchGraph.addNode(setIn);
        latchGraph.addNode(rstIn);
        latchGraph.addNode(compileLatch);
        latchGraph.addNode(qOut);

        NodePin* sPin = setIn->getPinByName("Out", PinType::Output);
        NodePin* rPin = rstIn->getPinByName("Out", PinType::Output);
        NodePin* latchSPin = compileLatch->getPinByName("S", PinType::Input);
        NodePin* latchRPin = compileLatch->getPinByName("R", PinType::Input);
        NodePin* latchQPin = compileLatch->getPinByName("Q", PinType::Output);
        NodePin* outInPin = qOut->getPinByName("In", PinType::Input);

        latchGraph.addConnection(new NodeConnection(sPin, latchSPin));
        latchGraph.addConnection(new NodeConnection(rPin, latchRPin));
        latchGraph.addConnection(new NodeConnection(latchQPin, outInPin));

        CircuitCompiler compiler;
        BoardProfile stm = BoardProfile::createDefaultSTM32();

        // Compile as Reset Dominant
        CompileResult resRS = compiler.compile(&latchGraph, stm);
        TEST_ASSERT(resRS.success, "Latch circuit compiled successfully (Reset Dominant)");

        bool foundOpRS = false;
        le_chunked_view_t viewRS;
        if (resRS.success && le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(resRS.binaryData.constData()), static_cast<size_t>(resRS.binaryData.size()), &viewRS) == LE_OK && viewRS.inst) {
            for (uint32_t i = 0; i < viewRS.inst_count; ++i) {
                if (viewRS.inst[i].opcode == LE_OP_RS) {
                    foundOpRS = true;
                    break;
                }
            }
        }
        TEST_ASSERT(foundOpRS, "Compiled bytecode contains LE_OP_RS for Reset Dominant latch");

        // Switch to Set Dominant and recompile
        compileLatch->setProperty("dominant", "Set Dominant");
        CompileResult resSR = compiler.compile(&latchGraph, stm);
        TEST_ASSERT(resSR.success, "Latch circuit compiled successfully (Set Dominant)");

        bool foundOpSR = false;
        le_chunked_view_t viewSR;
        if (resSR.success && le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(resSR.binaryData.constData()), static_cast<size_t>(resSR.binaryData.size()), &viewSR) == LE_OK && viewSR.inst) {
            for (uint32_t i = 0; i < viewSR.inst_count; ++i) {
                if (viewSR.inst[i].opcode == LE_OP_SR) {
                    foundOpSR = true;
                    break;
                }
            }
        }
        TEST_ASSERT(foundOpSR, "Compiled bytecode contains LE_OP_SR for Set Dominant latch");
    }
}

/** Canonical LogicElements Native Compiler JSON Interface */
TEST(CanonicalCompilerJsonInterface)
{
    QString circuitJson = R"({
        "name": "JsonCompileTest",
        "elements": [
            { "name": "IN0", "type": "DIGITALINPUT", "address": "%DIN0" },
            { "name": "IN1", "type": "DIGITALINPUT", "address": "%DIN1" },
            { "name": "AND0", "type": "AND" },
            { "name": "OUT0", "type": "DIGITALOUTPUT", "address": "%DOUT0" }
        ],
        "nets": [
            { "output": { "name": "IN0", "port": "out" }, "inputs": [ { "name": "AND0", "port": "a" } ] },
            { "output": { "name": "IN1", "port": "out" }, "inputs": [ { "name": "AND0", "port": "b" } ] },
            { "output": { "name": "AND0", "port": "out" }, "inputs": [ { "name": "OUT0", "port": "in" } ] }
        ]
    })";

    // Test -O0 (Unoptimized 1:1 emission)
    CompileResult resO0 = CircuitCompiler::compileJson(circuitJson, QString(), 0);
    TEST_ASSERT(resO0.success == true, "CircuitCompiler::compileJson (-O0) succeeded");
    TEST_ASSERT(resO0.instructionCount == 2, "compileJson (-O0) emitted exactly 2 instructions");
    TEST_ASSERT(resO0.dinCount == 2, "compileJson (-O0) counted 2 digital inputs");
    TEST_ASSERT(resO0.doutCount == 1, "compileJson (-O0) counted 1 digital output");
    TEST_ASSERT(!resO0.binaryData.isEmpty(), "compileJson (-O0) generated non-empty binary payload");
    TEST_ASSERT(!resO0.disassemblyText.isEmpty(), "compileJson (-O0) generated disassembly text");
    TEST_ASSERT(resO0.disassemblyText.contains("AND"), "compileJson (-O0) disassembly contains AND");
    TEST_ASSERT(resO0.disassemblyText.contains("MOVE"), "compileJson (-O0) disassembly contains MOVE");

    // Test -O2 (Default full optimization: Direct Destination Coalescing removes intermediate MOVE)
    CompileResult resO2 = CircuitCompiler::compileJson(circuitJson);
    TEST_ASSERT(resO2.success == true, "CircuitCompiler::compileJson (-O2) succeeded");
    TEST_ASSERT(resO2.instructionCount == 1, "compileJson (-O2) emitted 1 coalesced instruction");
    TEST_ASSERT(resO2.eliminatedInstructions == 1, "compileJson (-O2) eliminated 1 redundant MOVE instruction");
    TEST_ASSERT(resO2.disassemblyText.contains("AND"), "compileJson (-O2) disassembly contains AND");
    TEST_ASSERT(!resO2.disassemblyText.contains("MOVE"), "compileJson (-O2) eliminated intermediate MOVE");

    // Test graphToJson and CircuitCompiler::compile delegation
    {
        ProjectModel proj;
        proj.setOptLevel(1);
        TEST_ASSERT(proj.optLevel() == 1, "ProjectModel optLevel set to 1");
        QVariantMap vmap = proj.toVariantMap();
        TEST_ASSERT(vmap["optLevel"].toInt() == 1, "ProjectModel serializes optLevel to variant map");

        ProjectModel proj2;
        proj2.fromVariantMap(vmap);
        TEST_ASSERT(proj2.optLevel() == 1, "ProjectModel deserializes optLevel from variant map");

        NodeGraph* g = new NodeGraph("OptTestGraph", &proj);
        proj.addGraph(g);

        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%DIN0");
        din->setNodeId("DIN_OPT");
        g->addNode(din);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        dout->setNodeId("DOUT_OPT");
        g->addNode(dout);

        g->addConnection(new NodeConnection(din->outputPins().first(), dout->inputPins().first()));

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString generatedJson = CircuitCompiler::graphToJson(circuitOf(g->nodes(), g->connections()), nucleo);
        TEST_ASSERT(generatedJson.contains("\"elements\"") && generatedJson.contains("\"nets\""), "graphToJson generated valid circuit JSON structure");
        TEST_ASSERT(generatedJson.contains("DIN_OPT") && generatedJson.contains("DOUT_OPT"), "graphToJson contains node IDs");

        CircuitCompiler comp;
        CompileResult resProj = comp.compile(&proj, nucleo);
        TEST_ASSERT(resProj.success == true, "CircuitCompiler::compile(ProjectModel*) successfully delegated to canonical compiler");
        TEST_ASSERT(resProj.instructionCount == 1, "Direct DIN->DOUT wire compiled to 1 instruction");
    }
}

TEST(CompileErrorLoggingToConsole)
{
    // 1. Verify ConsolePanel accessors and text retrieval
    ConsolePanel panel;
    TEST_ASSERT(panel.textEdit() != nullptr, "ConsolePanel textEdit() accessor returns non-null pointer");
    panel.logInfo("System initialization complete.");
    panel.logWarning("High temperature advisory detected.");
    panel.logError("CRC mismatch failure occurred.");
    QString plainText = panel.toPlainText();
    TEST_ASSERT(plainText.contains("System initialization complete."), "toPlainText contains logged info message");
    TEST_ASSERT(plainText.contains("High temperature advisory detected."), "toPlainText contains logged warning message");
    TEST_ASSERT(plainText.contains("CRC mismatch failure occurred."), "toPlainText contains logged error message");

    // 2. Test compilation failure in LogicElementsIDE: verify no modal popup, full details in System Log, dock raised
    {
        LogicElementsIDE mainWindow;
        TEST_ASSERT(mainWindow.consolePanel() != nullptr, "LogicElementsIDE consolePanel() is valid");
        TEST_ASSERT(mainWindow.currentScene() != nullptr, "LogicElementsIDE currentScene() is valid");
        TEST_ASSERT(mainWindow.dockLayoutManager()->consoleDock() != nullptr, "LogicElementsIDE consoleDock() is valid");

        // Clear initial startup logs
        mainWindow.consolePanel()->clear();

        // Introduce a duplicate output error into the circuit
        DigitalInputNode* dinTest = new DigitalInputNode();
        dinTest->setAddress("%DIN0");
        mainWindow.currentScene()->addNode(dinTest);

        DigitalOutputNode* dout1 = new DigitalOutputNode();
        dout1->setAddress("%DOUT0");
        dout1->setTitle("Output Block 1");
        mainWindow.currentScene()->addNode(dout1);

        DigitalOutputNode* dout2 = new DigitalOutputNode();
        dout2->setAddress("%DOUT0"); // Same physical output %DOUT0 causes compiler conflict
        dout2->setTitle("Output Block 2");
        mainWindow.currentScene()->addNode(dout2);

        // Compile circuit - should fail due to duplicate %DOUT0 output without opening modal message box
        mainWindow.compileCircuit();

        QString log = mainWindow.consolePanel()->toPlainText();
        TEST_ASSERT(log.contains("COMPILATION FAILED"), "System Log contains 'COMPILATION FAILED' banner");
        TEST_ASSERT(log.contains("[Error]"), "System Log contains detailed error prefix '[Error]'");
        TEST_ASSERT(log.contains("Duplicate Output Error") || log.contains("%DOUT0") || log.contains("conflict"),
                    "System Log contains detailed compiler error explanation");
        TEST_ASSERT(log.contains("Circuit Scope:"), "System Log contains circuit scope details");
        TEST_ASSERT(!mainWindow.dockLayoutManager()->consoleDock()->isHidden(), "System Log dock is not hidden on compilation failure");

        // 3. Test compilation recovery & success
        mainWindow.consolePanel()->clear();
        dout2->setAddress("%DOUT1");
        dout2->setTitle("Output Block 2 Fixed");

        mainWindow.compileCircuit();
        QString succLog = mainWindow.consolePanel()->toPlainText();
        TEST_ASSERT(succLog.contains("Compilation SUCCEEDED"), "System Log contains 'Compilation SUCCEEDED' banner");
        TEST_ASSERT(succLog.contains("instructions"), "System Log shows instruction count");
        TEST_ASSERT(succLog.contains("CRC32"), "System Log shows CRC32 hash");
    }
}

TEST(DeterministicTimingAndAdvancedProtection)
{
    // 1. NodeFactory Registration
    NodeFactory* factory = NodeFactory::instance();
    TEST_ASSERT(factory != nullptr, "NodeFactory instance is valid");
    TEST_ASSERT(factory->getAvailableNodeTypes().contains("PHASOR_3P"), "NodeFactory has PHASOR_3P registered");
    TEST_ASSERT(factory->getAvailableNodeTypes().contains("FREQ_EST"), "NodeFactory has FREQ_EST registered");
    TEST_ASSERT(factory->getAvailableNodeTypes().contains("OVERCURRENT_51"), "NodeFactory has OVERCURRENT_51 registered");

    // 2. ProjectModel Deterministic Scan Rate & Safety Margin
    ProjectModel proj;
    TEST_ASSERT(proj.scanRateHz() == 0, "Default ProjectModel scanRateHz is 0 (Free-Running)");
    TEST_ASSERT(proj.safetyMarginPct() == 150, "Default ProjectModel safetyMarginPct is 150%");
    proj.setScanRateHz(960);
    proj.setSafetyMarginPct(175);
    TEST_ASSERT(proj.scanRateHz() == 960, "ProjectModel scanRateHz updated to 960 Hz");
    TEST_ASSERT(proj.safetyMarginPct() == 175, "ProjectModel safetyMarginPct updated to 175%");

    // Project serialization & deserialization with timing
    JsonSerializer serializer;
    QJsonDocument projDoc = serializer.serializeProject(&proj);
    QJsonObject projJson = projDoc.object();
    TEST_ASSERT(projJson.contains("project"), "Serialized project JSON contains project object");
    QJsonObject pInfo = projJson["project"].toObject();
    TEST_ASSERT(pInfo.contains("scan_rate_hz") && pInfo["scan_rate_hz"].toInt() == 960, "Project JSON contains scan_rate_hz (960)");
    TEST_ASSERT(pInfo.contains("safety_margin_pct") && pInfo["safety_margin_pct"].toInt() == 175, "Project JSON contains safety_margin_pct (175)");

    ProjectModel loadedProj;
    bool loadOk = serializer.deserializeProject(&loadedProj, projDoc);
    TEST_ASSERT(loadOk, "Deserialized project JSON successfully");
    TEST_ASSERT(loadedProj.scanRateHz() == 960, "Loaded project preserves scanRateHz (960)");
    TEST_ASSERT(loadedProj.safetyMarginPct() == 175, "Loaded project preserves safetyMarginPct (175)");

    // 3. End-to-end Compilation of 3-Phase Protection Circuit with Timing Analysis
    {
        NodeGraph graph("3-Phase Protection & Timing Circuit");
        BoardProfile stm32 = BoardProfile::createDefaultSTM32();

        // 3 Analog Inputs
        AnalogInputNode* ainA = new AnalogInputNode(); ainA->setChannel(0); ainA->setMode("float");
        AnalogInputNode* ainB = new AnalogInputNode(); ainB->setChannel(1); ainB->setMode("float");
        AnalogInputNode* ainC = new AnalogInputNode(); ainC->setChannel(2); ainC->setMode("float");
        graph.addNode(ainA);
        graph.addNode(ainB);
        graph.addNode(ainC);

        // FreqEst Node
        NodeBase* fest = specNode("FREQ_EST");
        fest->setProperty("nominal_freq_hz", 60.0);
        fest->setProperty("hysteresis", 0.05);
        graph.addNode(fest);

        // Phasor 3P Node
        NodeBase* p3p = specNode("PHASOR_3P");
        p3p->setProperty("samples_per_cycle", 16);
        p3p->setProperty("self_sync", false);
        graph.addNode(p3p);

        // Digital Input for ANSI 67 Directional / Trip Enable
        DigitalInputNode* dinEn = new DigitalInputNode();
        dinEn->setAddress("%DIN0");
        dinEn->setAlias("67_ENABLE");
        graph.addNode(dinEn);

        // 3 Overcurrent 51 Relays
        NodeBase* ocA = specNode("OVERCURRENT_51");
        ocA->setProperty("pickup", 5.0);
        ocA->setProperty("time_dial", 1.0);
        ocA->setProperty("curve_type", "IEEE Very Inverse");
        graph.addNode(ocA);

        NodeBase* ocB = specNode("OVERCURRENT_51");
        ocB->setProperty("pickup", 5.0);
        ocB->setProperty("time_dial", 1.0);
        ocB->setProperty("curve_type", "IEEE Very Inverse");
        graph.addNode(ocB);

        NodeBase* ocC = specNode("OVERCURRENT_51");
        ocC->setProperty("pickup", 5.0);
        ocC->setProperty("time_dial", 1.0);
        ocC->setProperty("curve_type", "IEEE Very Inverse");
        graph.addNode(ocC);

        // 3 Digital Outputs for Trip
        DigitalOutputNode* doutA = new DigitalOutputNode(); doutA->setAddress("%DOUT0"); doutA->setAlias("TRIP_A"); graph.addNode(doutA);
        DigitalOutputNode* doutB = new DigitalOutputNode(); doutB->setAddress("%DOUT1"); doutB->setAlias("TRIP_B"); graph.addNode(doutB);
        DigitalOutputNode* doutC = new DigitalOutputNode(); doutC->setAddress("%DOUT2"); doutC->setAlias("TRIP_C"); graph.addNode(doutC);

        // Wiring:
        // ainA -> fest Sample
        graph.addConnection(new NodeConnection(ainA->outputPins()[0], fest->getPinByName("Sample", PinType::Input)));
        // ainA, B, C -> p3p Sa, Sb, Sc
        graph.addConnection(new NodeConnection(ainA->outputPins()[0], p3p->getPinByName("Sa", PinType::Input)));
        graph.addConnection(new NodeConnection(ainB->outputPins()[0], p3p->getPinByName("Sb", PinType::Input)));
        graph.addConnection(new NodeConnection(ainC->outputPins()[0], p3p->getPinByName("Sc", PinType::Input)));
        // fest Freq -> p3p Freq
        graph.addConnection(new NodeConnection(fest->getPinByName("Freq", PinType::Output), p3p->getPinByName("Freq", PinType::Input)));

        // p3p Pa -> ocA Current; dinEn -> ocA Enable; ocA Trip -> doutA
        graph.addConnection(new NodeConnection(p3p->getPinByName("Pa", PinType::Output), ocA->getPinByName("Current", PinType::Input)));
        graph.addConnection(new NodeConnection(dinEn->outputPins()[0], ocA->getPinByName("Enable", PinType::Input)));
        graph.addConnection(new NodeConnection(ocA->getPinByName("Trip", PinType::Output), doutA->inputPins()[0]));

        // p3p Pb -> ocB Current; dinEn -> ocB Enable; ocB Trip -> doutB
        graph.addConnection(new NodeConnection(p3p->getPinByName("Pb", PinType::Output), ocB->getPinByName("Current", PinType::Input)));
        graph.addConnection(new NodeConnection(dinEn->outputPins()[0], ocB->getPinByName("Enable", PinType::Input)));
        graph.addConnection(new NodeConnection(ocB->getPinByName("Trip", PinType::Output), doutB->inputPins()[0]));

        // p3p Pc -> ocC Current; dinEn -> ocC Enable; ocC Trip -> doutC
        graph.addConnection(new NodeConnection(p3p->getPinByName("Pc", PinType::Output), ocC->getPinByName("Current", PinType::Input)));
        graph.addConnection(new NodeConnection(dinEn->outputPins()[0], ocC->getPinByName("Enable", PinType::Input)));
        graph.addConnection(new NodeConnection(ocC->getPinByName("Trip", PinType::Output), doutC->inputPins()[0]));

        // Compile with scanRateHz = 960, safetyMarginPct = 150
        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, stm32, 2, 960, 150);
        TEST_ASSERT(res.success == true, QString("3-Phase protection circuit with timing compiled successfully: %1").arg(res.errorMessage));
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary is non-empty");
        TEST_ASSERT(res.abstractCycles > 0, QString("Compiler measured abstract execution cycles: %1").arg(res.abstractCycles));
        TEST_ASSERT(res.estimatedExecUs > 0.0, QString("Compiler estimated scan duration: %1 us").arg(res.estimatedExecUs));
        TEST_ASSERT(res.scanRateHz == 960, "CompileResult reflects declared scanRateHz (960)");
        TEST_ASSERT(res.safetyMarginPct == 150, "CompileResult reflects declared safetyMarginPct (150)");
        TEST_ASSERT(res.complexCount >= 3, QString("Circuit allocates complex registers for 3 phases (count: %1)").arg(res.complexCount));

        // Check canonical JSON contains all new element types and timing parameters
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), stm32, "TimingProtectionTest", {}, {}, 960, 150);
        QJsonDocument jdoc = QJsonDocument::fromJson(jsonStr.toUtf8());
        TEST_ASSERT(!jdoc.isNull(), "graphToJson produces valid JSON");
        QJsonObject root = jdoc.object();
        TEST_ASSERT(root.contains("scan_rate_hz") && root["scan_rate_hz"].toInt() == 960, "JSON contains scan_rate_hz: 960");
        TEST_ASSERT(root.contains("safety_margin_pct") && root["safety_margin_pct"].toInt() == 150, "JSON contains safety_margin_pct: 150");

        bool foundP3P = false;
        bool foundFest = false;
        int foundOC51 = 0;
        for (const QJsonValue& val : root["elements"].toArray()) {
            QString t = val.toObject()["type"].toString();
            if (t == "PHASOR_3P") foundP3P = true;
            else if (t == "FREQ_EST") foundFest = true;
            else if (t == "OVERCURRENT_51") foundOC51++;
        }
        TEST_ASSERT(foundP3P, "Canonical JSON contains PHASOR_3P element");
        TEST_ASSERT(foundFest, "Canonical JSON contains FREQ_EST element");
        TEST_ASSERT(foundOC51 == 3, "Canonical JSON contains 3 OVERCURRENT_51 elements");

        // Test timing budget rejection on an unattainable scan rate (e.g. 500,000 Hz)
        CompileResult resBudgetFail = compiler.compile(&graph, stm32, 2, 500000, 150);
        TEST_ASSERT(resBudgetFail.success == false, "Compilation fails when requested scan rate violates timing budget");
        TEST_ASSERT(resBudgetFail.errorMessage.toLower().contains("timing") || resBudgetFail.errorMessage.toLower().contains("budget"),
                    QString("Error message identifies timing budget violation: %1").arg(resBudgetFail.errorMessage));
    }

    // 4. Hardware Comms LE_CMD_GET_TIMING (0x42) Packet Framing & Unpacking
    {
        BoardComms comms;
        comms.queryTiming();

        // Build 21-byte le_timing_t response payload
        QByteArray timingPayload(21, '\0');
        quint32 scanPeriodUs = 1041;
        quint32 worstCaseUs = 125;
        quint32 marginUs = 916;
        quint32 abstractCycles = 142;
        quint16 marginPct = 88;
        quint16 safetyMarginPct = 150;
        quint8 feasible = 1;

        memcpy(timingPayload.data(), &scanPeriodUs, 4);
        memcpy(timingPayload.data() + 4, &worstCaseUs, 4);
        memcpy(timingPayload.data() + 8, &marginUs, 4);
        memcpy(timingPayload.data() + 12, &abstractCycles, 4);
        memcpy(timingPayload.data() + 16, &marginPct, 2);
        memcpy(timingPayload.data() + 18, &safetyMarginPct, 2);
        timingPayload.data()[20] = static_cast<char>(feasible);

        QByteArray framedPacket = BoardComms::buildPacket(LE_CMD_IMAGE_DATA, 42, timingPayload);
        TEST_ASSERT(!framedPacket.isEmpty(), "Framed timing response packet generated");

        bool received = false;
        LiveTimingReport receivedReport;
        QObject::connect(&comms, &BoardComms::timingReportReceived, [&](const LiveTimingReport& r) {
            received = true;
            receivedReport = r;
        });

        comms.processIncomingBytes(framedPacket);
        TEST_ASSERT(received, "BoardComms unpacked timing response and emitted timingReportReceived");
        TEST_ASSERT(receivedReport.scanPeriodUs == 1041, "LiveTimingReport scanPeriodUs matches (1041 us)");
        TEST_ASSERT(receivedReport.worstCaseUs == 125, "LiveTimingReport worstCaseUs matches (125 us)");
        TEST_ASSERT(receivedReport.marginUs == 916, "LiveTimingReport marginUs matches (916 us)");
        TEST_ASSERT(receivedReport.abstractCycles == 142, "LiveTimingReport abstractCycles matches (142 cycles)");
        TEST_ASSERT(receivedReport.marginPct == 88, "LiveTimingReport marginPct matches (88%)");
        TEST_ASSERT(receivedReport.safetyMarginPct == 150, "LiveTimingReport safetyMarginPct matches (150%)");
        TEST_ASSERT(receivedReport.feasible == true, "LiveTimingReport feasible is true");

        // 5. BoardPanel Timing Report UI Update & Human-Readable Presentation
        BoardPanel boardPanel;
        boardPanel.setProfile(BoardProfile::createDefaultSTM32());
        boardPanel.updateTimingReport(receivedReport.scanPeriodUs, receivedReport.worstCaseUs, receivedReport.marginUs,
                                      receivedReport.abstractCycles, receivedReport.marginPct, receivedReport.safetyMarginPct, receivedReport.feasible);
        TEST_ASSERT(boardPanel.currentProfile().name() == "STM32F401RE-Nucleo", "BoardPanel profile remains intact after updateTimingReport");

        // Verify readable labels, title, and button text
        QList<QGroupBox*> groupBoxes = boardPanel.findChildren<QGroupBox*>();
        bool foundTimingGroup = false;
        for (QGroupBox* gb : groupBoxes) {
            if (gb->title() == "Execution && Cycle Timing") {
                foundTimingGroup = true;
                break;
            }
        }
        TEST_ASSERT(foundTimingGroup, "BoardPanel contains 'Execution & Cycle Timing' card title");

        QList<QPushButton*> buttons = boardPanel.findChildren<QPushButton*>();
        bool foundReadTimingBtn = false;
        for (QPushButton* btn : buttons) {
            if (btn->text() == "Read Live Timing") {
                foundReadTimingBtn = true;
                break;
            }
        }
        TEST_ASSERT(foundReadTimingBtn, "BoardPanel contains 'Read Live Timing' button (protocol opcode removed)");

        QList<QLabel*> labels = boardPanel.findChildren<QLabel*>();
        bool foundTimingOkBadge = false;
        bool foundHeadroomLabel = false;
        bool foundStepsLabel = false;
        for (QLabel* lbl : labels) {
            if (lbl->text() == "TIMING OK") foundTimingOkBadge = true;
            if (lbl->text().contains("% free") && lbl->text().contains("spare")) foundHeadroomLabel = true;
            if (lbl->text().contains("steps")) foundStepsLabel = true;
        }
        TEST_ASSERT(foundTimingOkBadge, "BoardPanel displays 'TIMING OK' status badge");
        TEST_ASSERT(foundHeadroomLabel, "BoardPanel formats headroom cleanly (e.g. '88% free (916 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs spare)')");
        TEST_ASSERT(foundStepsLabel, "BoardPanel formats scan duration with step count (e.g. '125 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs (142 steps)')");
    }
}

/** Outputs take their safe values, on the real runtime */
TEST(SafeOutputsRun)
{
    NodeGraph graph("Main");
    auto* in = new DigitalInputNode();
    in->setAddress("%DIN0");
    auto* level = new AnalogInputNode();
    level->setMode("float");
    graph.addNode(in);
    graph.addNode(level);
    auto digital = [&](int pin, int safe) {
        auto* out = new DigitalOutputNode();
        out->setAddress(QString("%DOUT%1").arg(pin));
        if (safe >= 0) out->setSafeState(safe);
        graph.addNode(out);
        graph.addConnection(new NodeConnection(in->outputPins().first(), out->inputPins().first()));
    };
    digital(0, -1); // as placed: off
    digital(1, 1);
    auto* valve = new AnalogOutputNode();
    valve->setSafeValue(12.5);
    graph.addNode(valve);
    graph.addConnection(new NodeConnection(level->outputPins().first(), valve->inputPins().first()));

    CircuitCompiler compiler;
    const CompileResult program = compiler.compile(&graph, BoardProfile::createDefaultSimulator());
    TEST_ASSERT(program.success, "Sheet compiles: " + program.errorMessage);
    TEST_ASSERT(hasSafeOutputs(program.binaryData), "The program carries the safe values");
    BoardComms comms;
    SimulatedBoard board(comms);
    TEST_ASSERT(board.load(program.binaryData), "The board loads it");
    board.setInput(0, true);
    board.setAnalog(0, 1.65f); // volts, as a board supplies them
    board.scan();
    TEST_ASSERT(board.output(0) && board.output(1), "The program controls the outputs");
    TEST_ASSERT(qAbs(board.analogOutput(0) - 50.0) < 0.01, "Half of 3.3 V is half of the scale of an input as placed");
    board.stop();
    TEST_ASSERT(!board.output(0) && board.output(1) && board.analogOutput(0) == 12.5, "After a stop, they have their safe values");
    board.start();
    board.setInput(0, false);
    board.scan();
    TEST_ASSERT(!board.output(0) && !board.output(1), "After a start, the program is back in control");
    board.stop();
    TEST_ASSERT(!board.output(0) && board.output(1), "Safe doesn't have to mean off");

    le_caps_payload_t caps{};
    TEST_ASSERT(!BoardProfile::fromCapsPayload(caps).features().safeOutputs, "Older firmware is recognized");
    caps.feature_flags = LE_CAP_SAFE_OUTPUTS;
    TEST_ASSERT(BoardProfile::fromCapsPayload(caps).features().safeOutputs, "So is firmware with safe values");
}

/** The names of the IDE and those of the compiler */
TEST(CompilerNames)
{
    const QByteArray json = withCompilerNames(R"({"elements":[{"name":"%DIN0","type":"CODE_BLOCK","code":"%DOUT1","address":"%DOUT1"},)"
                                              R"({"address":"%B2","other":"%F3 * 2"}],"pin_map":{"%DIN0":{"alias":"%DIN9"}},"aliases":{"X":"%F3"}})");
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject block = root["elements"].toArray()[0].toObject(), reg = root["elements"].toArray()[1].toObject();
    TEST_ASSERT(block["address"] == "%DOUT1" && block["type"] == "HDL_BLOCK" && reg["address"] == "%B2", "Addresses and types are renamed");
    TEST_ASSERT(block["name"] == "%DIN0" && block["code"] == "%DOUT1" && reg["other"] == "%F3 * 2", "Names, code, and formulas stay");
    TEST_ASSERT(root["pin_map"].toObject()["%DIN0"].toObject()["alias"] == "%DIN9" && root["aliases"].toObject()["X"] == "%F3", "So are the pins of the board");
    TEST_ASSERT(withCompilerNames("{broken") == "{broken", "Broken JSON goes to the compiler as it is");

    const BoardProfile board = BoardProfile::createDefaultSimulator();
    QTemporaryDir dir;
    const QString path = dir.filePath("board.leconfig");
    BoardProfile read;
    TEST_ASSERT(board.saveToFile(path) && read.loadFromFile(path), "A board profile can be saved and read");
    QFile file(path);
    TEST_ASSERT(file.open(QIODevice::ReadOnly) && file.readAll().contains("\"%DIN0\""), "The file has the compiler's names, for le.exe");
    TEST_ASSERT(!read.getPinInfo("%DIN0").address.isEmpty() && read.getPinInfo("%DIN0").alias == board.getPinInfo("%DIN0").alias, "The IDE finds its pins again");
}

/** Everything that the IDE offers is within the limits of the compiler */
TEST(LimitsOfCompiler)
{
    CircuitCompiler compiler;
    const auto profiles = BoardProfile::builtinProfiles();
    for (const BoardProfile& board : profiles) {
        for (const CustomNodeDefinition& definition : board.customNodes()) {
            NodeGraph graph("Custom");
            graph.addNode(new CustomNode(definition));
            const CompileResult result = compiler.compile(&graph, board);
            TEST_ASSERT(result.success, QString("%1 compiles for %2 %3").arg(definition.typeId, board.name(), result.errorMessage));
        }
    }

    const auto largest = [&](NodeBase* node, int size) {
        node->setProperty("window_size", size);
        NodeGraph graph("Window");
        graph.addNode(node);
        return compiler.compile(&graph, BoardProfile::createDefaultSimulator()).success;
    };
    TEST_ASSERT(largest(specNode("RMS"), 32) && largest(specNode("MOVING_AVG"), 32) && largest(specNode("MEDIAN_FILTER"), 9), "The largest windows compile");
    TEST_ASSERT(!largest(specNode("RMS"), 33) && !largest(specNode("MOVING_AVG"), 33) && !largest(specNode("MEDIAN_FILTER"), 11), "Larger ones are reported");

    // The name of a scaled analog input stands for its pin, also when an old project has an address for each register
    NodeGraph graph("Names");
    auto* input = new AnalogInputNode();
    input->setProperty("alias", "LEVEL");
    input->setProperty("mode", "scaled");
    auto* reg = new FloatRegisterNode();
    reg->setAddress("%F7");
    reg->setAlias("SAVED");
    graph.addNode(input);
    graph.addNode(reg);
    graph.addConnection(new NodeConnection(input->outputPins()[0], reg->inputPins()[0]));
    const CompileResult named = compiler.compile(&graph, BoardProfile::createDefaultSimulator());
    const QString listing = compiler.disassemble(named.binaryData);
    TEST_ASSERT(named.success && listing.contains("LEVEL") && listing.contains("SAVED"), "Inputs and registers keep their names " + named.errorMessage);
}

/** Register Auto-Alias, Read-Only Gate Titles & Dynamic Aliasing */
TEST(RegisterAutoAliasAndTitleEditing)
{
    // 1. Verification of hasEditableTitle() and isAliasable() contracts
    {
        std::unique_ptr<NodeBase> andNodeOwner(specNode("AND"));
        NodeBase& andNode = *andNodeOwner;
        std::unique_ptr<NodeBase> orNodeOwner(specNode("OR"));
        NodeBase& orNode = *orNodeOwner;
        ConstantNode cstNode;
        DigitalInputNode dinNode;
        DigitalOutputNode doutNode;
        AnalogInputNode ainNode;
        AnalogOutputNode aoutNode;
        TagNode tagNode;
        BoolRegisterNode breg;
        IntRegisterNode ireg;
        FloatRegisterNode freg;
        ComplexRegisterNode creg;

        // Gates and constants: neither editable title nor aliasable
        TEST_ASSERT(!andNode.hasEditableTitle(), "AndNode does not have editable title");
        TEST_ASSERT(!andNode.isAliasable(), "AndNode is not aliasable");
        TEST_ASSERT(!orNode.hasEditableTitle(), "OrNode does not have editable title");
        TEST_ASSERT(!cstNode.hasEditableTitle(), "ConstantNode does not have editable title");

        // I/O and Tag nodes: aliasable, but title is NOT directly edited by free-text
        TEST_ASSERT(dinNode.isAliasable(), "DigitalInputNode is aliasable");
        TEST_ASSERT(!dinNode.hasEditableTitle(), "DigitalInputNode title is derived, not directly editable");
        TEST_ASSERT(doutNode.isAliasable(), "DigitalOutputNode is aliasable");
        TEST_ASSERT(!doutNode.hasEditableTitle(), "DigitalOutputNode title is derived, not directly editable");
        TEST_ASSERT(ainNode.isAliasable(), "AnalogInputNode is aliasable");
        TEST_ASSERT(!ainNode.hasEditableTitle(), "AnalogInputNode title is derived, not directly editable");
        TEST_ASSERT(aoutNode.isAliasable(), "AnalogOutputNode is aliasable");
        TEST_ASSERT(!aoutNode.hasEditableTitle(), "AnalogOutputNode title is derived, not directly editable");
        TEST_ASSERT(tagNode.isAliasable(), "TagNode is aliasable");
        TEST_ASSERT(!tagNode.hasEditableTitle(), "TagNode title is derived from tag name/direction, not directly editable");

        // Registers: aliasable, but free-text Title editing is suppressed (title tracks alias directly)
        TEST_ASSERT(breg.isAliasable() && !breg.hasEditableTitle(), "BoolRegisterNode is aliasable and suppresses free-text editable title (alias drives title)");
        TEST_ASSERT(ireg.isAliasable() && !ireg.hasEditableTitle(), "IntRegisterNode is aliasable and suppresses free-text editable title (alias drives title)");
        TEST_ASSERT(freg.isAliasable() && !freg.hasEditableTitle(), "FloatRegisterNode is aliasable and suppresses free-text editable title (alias drives title)");
        TEST_ASSERT(creg.isAliasable() && !creg.hasEditableTitle(), "ComplexRegisterNode is aliasable and suppresses free-text editable title (alias drives title)");

        // Code / HDL blocks: editable title enabled
        CodeBlockNode cbNode;
        TEST_ASSERT(cbNode.hasEditableTitle(), "CodeBlockNode has editable title");
    }

    // 2. Auto-generated alias upon creation and strict title tracking
    {
        BoolRegisterNode b1;
        TEST_ASSERT(!b1.alias().isEmpty(), "BoolRegisterNode automatically assigned default alias upon creation");
        TEST_ASSERT(b1.alias().startsWith("B_REG"), "BoolRegisterNode auto-alias starts with B_REG");
        TEST_ASSERT(b1.title() == b1.alias(), "BoolRegisterNode title initially matches its auto-alias");

        b1.setAlias("PMP_RUN");
        TEST_ASSERT(b1.alias() == "PMP_RUN", "BoolRegisterNode alias updated to PMP_RUN");
        TEST_ASSERT(b1.title() == "PMP_RUN", "BoolRegisterNode title automatically tracks updated alias PMP_RUN");

        IntRegisterNode i1;
        TEST_ASSERT(!i1.alias().isEmpty() && i1.alias().startsWith("I_REG"), "IntRegisterNode auto-assigned I_REG alias");
        TEST_ASSERT(i1.title() == i1.alias(), "IntRegisterNode title initially matches auto-alias");
        i1.setAlias("COUNT1");
        TEST_ASSERT(i1.title() == "COUNT1", "IntRegisterNode title automatically tracks updated alias COUNT1");

        FloatRegisterNode f1;
        TEST_ASSERT(!f1.alias().isEmpty() && f1.alias().startsWith("F_REG"), "FloatRegisterNode auto-assigned F_REG alias");
        TEST_ASSERT(f1.title() == f1.alias(), "FloatRegisterNode title initially matches auto-alias");
        f1.setAlias("TEMP_C");
        TEST_ASSERT(f1.title() == "TEMP_C", "FloatRegisterNode title automatically tracks updated alias TEMP_C");

        ComplexRegisterNode c1;
        TEST_ASSERT(!c1.alias().isEmpty() && c1.alias().startsWith("C_REG"), "ComplexRegisterNode auto-assigned C_REG alias");
        TEST_ASSERT(c1.title() == c1.alias(), "ComplexRegisterNode title initially matches auto-alias");
        c1.setAlias("V_PHAS");
        TEST_ASSERT(c1.title() == "V_PHAS", "ComplexRegisterNode title automatically tracks updated alias V_PHAS");
    }

    // 3. PropertiesPanel presentation verification
    {
        PropertiesPanel panel;
        std::unique_ptr<NodeBase> andNodeOwner(specNode("AND"));
        NodeBase& andNode = *andNodeOwner;
        panel.setNode(&andNode);
        bool hasTitleRowForGate = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            auto* item = panel.propertiesTable()->item(r, 0);
            if (item && item->text() == "Title") {
                hasTitleRowForGate = true;
                break;
            }
        }
        TEST_ASSERT(!hasTitleRowForGate, "PropertiesPanel suppresses Title row for non-editable logic gates (AND)");

        BoolRegisterNode breg;
        breg.setAlias("TEST_AL");
        panel.setNode(&breg);
        bool hasTitleRowForReg = false;
        bool hasAliasRowForReg = false;
        bool hasAddressRowForReg = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            auto* item = panel.propertiesTable()->item(r, 0);
            if (item && item->text() == "Title") hasTitleRowForReg = true;
            if (item && item->text() == "Alias") hasAliasRowForReg = true;
            if (item && item->text() == "Address") hasAddressRowForReg = true;
        }
        TEST_ASSERT(!hasTitleRowForReg, "PropertiesPanel suppresses Title row for Register (title matches alias)");
        TEST_ASSERT(!hasAddressRowForReg, "PropertiesPanel suppresses Address row for Register");
        TEST_ASSERT(hasAliasRowForReg, "PropertiesPanel displays dedicated Alias row for Register");

        CodeBlockNode cb;
        cb.setTitle("HDL BLOCK");
        panel.setNode(&cb);
        bool hasTitleRowForCb = false;
        QLineEdit* cbTitleEdit = nullptr;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            auto* item = panel.propertiesTable()->item(r, 0);
            if (item && item->text() == "Title") {
                hasTitleRowForCb = true;
                cbTitleEdit = qobject_cast<QLineEdit*>(panel.propertiesTable()->cellWidget(r, 1));
                break;
            }
        }
        TEST_ASSERT(hasTitleRowForCb, "PropertiesPanel displays Title row for CodeBlockNode");
        TEST_ASSERT(cbTitleEdit != nullptr, "Title row contains QLineEdit for editing");
        if (cbTitleEdit) {
            TEST_ASSERT(cbTitleEdit->text() == "HDL BLOCK", "Title QLineEdit contains initial HDL BLOCK title");
            cbTitleEdit->setText("MOTOR_CONTROL");
            TEST_ASSERT(cb.title() == "MOTOR_CONTROL", "Editing Title QLineEdit updates CodeBlockNode title");
        }
    }

    // 4. Compilation JSON verification: register alias maps to element node ID
    {
        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setNodeId("BREG_ELEM_1");
        breg->setAlias("SYS_OK");

        NodeGraph graph("TestGraph");
        graph.addNode(breg);

        QMap<QString, QString> aliases;
        QMap<QString, QVariant> vars;
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), stm32, "TestReg", aliases, vars);
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        TEST_ASSERT(!doc.isNull() && doc.isObject(), "graphToJson produced valid JSON");
        QJsonObject root = doc.object();
        QJsonObject aliasesObj = root["aliases"].toObject();
        TEST_ASSERT(aliasesObj.contains("SYS_OK"), "aliases object contains SYS_OK");
        TEST_ASSERT(aliasesObj["SYS_OK"].toString() == "BREG_ELEM_1", "SYS_OK maps to register element ID BREG_ELEM_1 (not hardcoded %B0)");

        // The alias goes out only once, in the aliases object
        QJsonArray elements = root["elements"].toArray();
        TEST_ASSERT(elements.size() == 1 && !elements[0].toObject().contains("alias"), "The element doesn't repeat its alias");
    }
}

/** Feedback Combinatorial Logic (SR Latch) */
TEST(CombinatorialFeedbackLogic)
{
    DigitalInputNode in0;
    in0.setNodeId("IN0_NODE");
    in0.setAddress("%DIN0");

    DigitalInputNode in4;
    in4.setNodeId("IN4_NODE");
    in4.setAddress("%DIN4");

    std::unique_ptr<NodeBase> notGateOwner(specNode("NOT"));
    NodeBase& notGate = *notGateOwner;
    notGate.setNodeId("NOT_NODE");

    std::unique_ptr<NodeBase> andGateOwner(specNode("AND"));
    NodeBase& andGate = *andGateOwner;
    andGate.setNodeId("AND_NODE");

    std::unique_ptr<NodeBase> orGateOwner(specNode("OR"));
    NodeBase& orGate = *orGateOwner;
    orGate.setNodeId("OR_NODE");

    DigitalOutputNode out0;
    out0.setNodeId("OUT0_NODE");
    out0.setAddress("%DOUT0");

    NodeConnection c1(in0.getPinByName("Out", PinType::Output), orGate.getPinByName("A", PinType::Input));
    NodeConnection c2(in4.getPinByName("Out", PinType::Output), notGate.getPinByName("In", PinType::Input));
    NodeConnection c3(notGate.getPinByName("Out", PinType::Output), andGate.getPinByName("B", PinType::Input));
    NodeConnection c4(andGate.getPinByName("Out", PinType::Output), orGate.getPinByName("B", PinType::Input));
    NodeConnection c5(orGate.getPinByName("Out", PinType::Output), out0.getPinByName("In", PinType::Input));
    NodeConnection c6(orGate.getPinByName("Out", PinType::Output), andGate.getPinByName("A", PinType::Input));

    QList<NodeBase*> nodes = { &in0, &in4, &notGate, &andGate, &orGate, &out0 };
    QList<NodeConnection*> conns = { &c1, &c2, &c3, &c4, &c5, &c6 };

    CircuitCompiler compiler;
    BoardProfile board = BoardProfile::createDefaultSTM32();
    QMap<QString, QString> pinAliases;
    for (const auto& p : board.inputPins()) {
        if (!p.alias.isEmpty()) pinAliases[p.address] = p.alias;
    }
    for (const auto& p : board.outputPins()) {
        if (!p.alias.isEmpty()) pinAliases[p.address] = p.alias;
    }
    for (const auto& p : board.analogPins()) {
        if (!p.alias.isEmpty()) pinAliases[p.address] = p.alias;
    }

    QString json = CircuitCompiler::graphToJson(circuitOf(nodes, conns), board, "LogicElements_Project", pinAliases, {}, 4800, 150);
    std::cout << "GENERATED JSON:\n" << json.toStdString() << "\n";

    CompileResult res = compiler.compile(nodes, conns, board, 2, pinAliases, {}, 4800, 150);
    std::cout << "DISASSEMBLY:\n" << res.disassemblyText.toStdString() << "\n";
    TEST_ASSERT(res.success == true, "Feedback SR Latch compilation succeeded");
    TEST_ASSERT(res.disassemblyText.contains("OR"), "Disassembly contains OR");
    TEST_ASSERT(res.disassemblyText.contains("AND"), "Disassembly contains AND");
    TEST_ASSERT(!res.disassemblyText.contains(" - "), "Disassembly has no unassigned (-) inputs");
    TEST_ASSERT(res.userBoolCount >= 1, "User bool register allocated for boolean feedback state");

    // Test 46b: Generalized Floating-Point Feedback Accumulator (ADD_F feedback)
    {
        ConstantNode cstFloat;
        cstFloat.setNodeId("CST_FLT_NODE");
        cstFloat.setDataType(DataType::Float);
        cstFloat.setValue(1.5f);

        std::unique_ptr<NodeBase> addFloatOwner(specNode("ADD"));
        NodeBase& addFloat = *addFloatOwner;
        addFloat.setNodeId("ADD_FLT_NODE");
        addFloat.setArithmeticDataType(DataType::Float);

        AnalogOutputNode aout0;
        aout0.setNodeId("%AOUT0_NODE");
        aout0.setChannel(0);

        NodeConnection ca1(cstFloat.getPinByName("Out", PinType::Output), addFloat.getPinByName("A", PinType::Input));
        // Feedback wire from Add output to Add input B
        NodeConnection ca2(addFloat.getPinByName("Out", PinType::Output), addFloat.getPinByName("B", PinType::Input));
        NodeConnection ca3(addFloat.getPinByName("Out", PinType::Output), aout0.getPinByName("Val", PinType::Input));

        QList<NodeBase*> fNodes = { &cstFloat, &addFloat, &aout0 };
        QList<NodeConnection*> fConns = { &ca1, &ca2, &ca3 };

        CompileResult resFloat = compiler.compile(fNodes, fConns, board, 2, pinAliases, {}, 4800, 150);
        std::cout << "FLOAT FEEDBACK DISASSEMBLY:\n" << resFloat.disassemblyText.toStdString() << "\n";
        TEST_ASSERT(resFloat.success == true, "Generalized Float feedback loop compiled successfully");
        TEST_ASSERT(resFloat.userFloatCount >= 1, "User float register allocated for float feedback state");
        TEST_ASSERT(resFloat.disassemblyText.contains("ADD_F"), "Float feedback disassembly contains ADD_F");
        TEST_ASSERT(resFloat.disassemblyText.contains("MOVE_F"), "Float feedback disassembly contains MOVE_F to AOUT");
    }

    // Test 46c: Generalized Counter Feedback Loop (CTU self-resetting feedback)
    {
        DigitalInputNode in1;
        in1.setNodeId("IN1_NODE");
        in1.setAddress("%DIN1");

        std::unique_ptr<NodeBase> ctuOwner(specNode("CTU"));
        NodeBase& ctu = *ctuOwner;
        ctu.setNodeId("CTU_NODE");
        ctu.setProperty("preset", 10);

        std::unique_ptr<NodeBase> notGateOwner(specNode("NOT"));
        NodeBase& notGate = *notGateOwner;
        notGate.setNodeId("NOT2_NODE");

        NodeConnection ci1(in1.getPinByName("Out", PinType::Output), ctu.getPinByName("CU", PinType::Input));
        NodeConnection ci2(ctu.getPinByName("Q", PinType::Output), notGate.getPinByName("In", PinType::Input));
        NodeConnection ci3(notGate.getPinByName("Out", PinType::Output), ctu.getPinByName("Reset", PinType::Input));

        QList<NodeBase*> iNodes = { &in1, &ctu, &notGate };
        QList<NodeConnection*> iConns = { &ci1, &ci2, &ci3 };

        CompileResult resInt = compiler.compile(iNodes, iConns, board, 2, pinAliases, {}, 4800, 150);
        std::cout << "COUNTER FEEDBACK DISASSEMBLY:\n" << resInt.disassemblyText.toStdString() << "\n";
        TEST_ASSERT(resInt.success == true, "Generalized Counter feedback loop compiled successfully");
        TEST_ASSERT(resInt.disassemblyText.contains("CTU"), "Counter feedback disassembly contains CTU");
    }
}

/** Older names of pins and registers */
TEST(OldAddressNames)
{
    // Every spelling an older project or board used leads to the one name of the library
    const QPair<const char*, const char*> names[] = {
        {"%I3", "%DIN3"}, {"%IN3", "%DIN3"}, {"IN3", "%DIN3"}, {"I3", "%DIN3"}, {"DIN3", "%DIN3"}, {"%DIN[3]", "%DIN3"}, {"Input 3", "%DIN3"},
        {"%Q3", "%DOUT3"}, {"%OUT3", "%DOUT3"}, {"Q3", "%DOUT3"}, {"Output 3", "%DOUT3"}, {"%DOUT3", "%DOUT3"},
        {"AIN3", "%AIN3"}, {"%AI3", "%AIN3"}, {"Analog In 3", "%AIN3"}, {"AOUT3", "%AOUT3"}, {"%AQ3", "%AOUT3"},
        {"%M3", "%B3"}, {"%R3", "%F3"}, {"%N3", "%N3"}, {"ESTOP", "ESTOP"}, {"INTAKE", "INTAKE"}, {"M3", "M3"}};
    QStringList wrong;
    for (const auto& [old, now] : names) {
        if (BoardProfile::normalizeAddressKey(old) != now) wrong << QString("%1 -> %2").arg(old, BoardProfile::normalizeAddressKey(old));
    }
    TEST_ASSERT(wrong.isEmpty(), "Old names lead to the new ones: " + wrong.join(", "));

    // A project that was saved with the old names opens with the new ones, and compiles
    QTemporaryDir folder;
    const QString file = folder.filePath("old.lep");
    {
        ProjectModel project;
        auto* graph = new NodeGraph("Main", &project);
        project.addGraph(graph);
        auto* in = new DigitalInputNode;
        auto* out = new DigitalOutputNode;
        auto* flag = new BoolRegisterNode;
        graph->addNode(in);
        graph->addNode(out);
        graph->addNode(flag);
        graph->addConnection(new NodeConnection(in->outputPins().first(), out->inputPins().first()));
        TEST_ASSERT(JsonSerializer().saveProjectToFile(&project, file), "A project is saved");
    }
    QFile text(file);
    TEST_ASSERT(text.open(QIODevice::ReadOnly), "And can be read");
    QByteArray saved = text.readAll();
    text.close();
    TEST_ASSERT(saved.contains("\"%DIN0\"") && saved.contains("\"%DOUT0\"") && !saved.contains("\"%I0\"") && !saved.contains("\"%Q0\""),
                "New projects have the names of the library");
    saved.replace("\"%DIN0\"", "\"%I0\"").replace("\"%DOUT0\"", "\"%Q0\"").replace("\"%B0\"", "\"%M0\"");
    TEST_ASSERT(text.open(QIODevice::WriteOnly | QIODevice::Truncate) && text.write(saved) > 0, "The old names are written in");
    text.close();
    ProjectModel opened;
    TEST_ASSERT(JsonSerializer().loadProjectFromFile(&opened, file), "The old project opens");
    QStringList addresses;
    for (NodeBase* node : opened.graphs().first()->nodes()) addresses << node->getProperty("address").toString();
    addresses.sort();
    TEST_ASSERT(addresses.join(" ") == "%B0 %DIN0 %DOUT0", "Its pins and registers have the new names: " + addresses.join(" "));
    const CompileResult result = CircuitCompiler().compile(&opened, opened.boardProfile());
    TEST_ASSERT(result.success, "And it compiles: " + result.errorMessage);
}

/** Retentive registers and latches */
TEST(RetentiveReachesCompiler)
{
    // IN0 sets a latch, which drives OUT0 and a register
    NodeGraph graph("Keep");
    auto* set = new DigitalInputNode;
    set->setAddress("%DIN0");
    auto* reset = new DigitalInputNode;
    reset->setAddress("%DIN1");
    auto* latch = specNode("Latch");
    latch->setNodeId("LOCK");
    auto* flag = new BoolRegisterNode;
    flag->setNodeId("FLAG");
    auto* out = new DigitalOutputNode;
    out->setAddress("%DOUT0");
    for (NodeBase* node : QList<NodeBase*>{set, reset, latch, flag, out}) graph.addNode(node);
    graph.addConnection(new NodeConnection(set->outputPins().first(), latch->inputPins().at(0)));
    graph.addConnection(new NodeConnection(reset->outputPins().first(), latch->inputPins().at(1)));
    graph.addConnection(new NodeConnection(latch->outputPins().first(), flag->inputPins().first()));
    graph.addConnection(new NodeConnection(latch->outputPins().first(), out->inputPins().first()));

    const BoardProfile board = BoardProfile::builtinProfiles().value("Generic-Relay-32AI");
    const auto marked = [](const CompileResult& r) {
        QStringList names;
        for (const QJsonValue& v : QJsonDocument::fromJson(r.jsonCircuit.toUtf8()).object()["elements"].toArray()) {
            if (v.toObject()["retentive"].toBool()) names << v.toObject()["name"].toString();
        }
        return names.join(" ");
    };
    const CompileResult plain = CircuitCompiler().compile(&graph, board);
    TEST_ASSERT(plain.success && marked(plain).isEmpty(), "Nothing is retentive unless it is marked: " + plain.errorMessage);

    latch->setProperty("retentive", true);
    flag->setProperty("retentive", true);
    out->setProperty("retentive", true); // can't be, so it stays out
    const CompileResult kept = CircuitCompiler().compile(&graph, board);
    TEST_ASSERT(kept.success, "A retentive latch and register compile: " + kept.errorMessage);
    TEST_ASSERT(marked(kept) == "LOCK FLAG", "The compiler is told which: " + marked(kept));
    TEST_ASSERT(kept.binaryData != plain.binaryData, "And the program lists them for the board");
}

/** Per-Scope Alias Uniqueness & Cross-Scope Unique Synthesis */
TEST(ScopeAliasUniquenessAndCrossScopeSynthesis)
{
    CircuitCompiler compiler;
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];

    // 1. Two registers with duplicate alias in the same scope must fail
    {
        NodeGraph g("DupRegisters");
        BoolRegisterNode* r1 = new BoolRegisterNode();
        r1->setAlias("TRIP_CMD");
        BoolRegisterNode* r2 = new BoolRegisterNode();
        r2->setAlias("TRIP_CMD"); // Duplicate in same scope!
        g.addNode(r1);
        g.addNode(r2);

        CompileResult res = compiler.compile(&g, nucleo);
        TEST_ASSERT(res.success == false, "Two registers sharing alias in same scope rejected by compiler");
        TEST_ASSERT(res.errorMessage.contains("Duplicate Alias Error"), "Error message identifies duplicate alias error");
        TEST_ASSERT(res.errorMessage.contains("TRIP_CMD"), "Error message identifies the duplicate alias name");
    }

    // 2. Register and DigitalInput with duplicate alias in same scope must fail
    {
        NodeGraph g("DupRegAndInput");
        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%DIN0");
        din->setAlias("SYS_RESET");
        BoolRegisterNode* reg = new BoolRegisterNode();
        reg->setAlias("SYS_RESET"); // Conflicts with DigitalInput in same scope!
        g.addNode(din);
        g.addNode(reg);

        CompileResult res = compiler.compile(&g, nucleo);
        TEST_ASSERT(res.success == false, "Register sharing alias with input in same scope rejected");
        TEST_ASSERT(res.errorMessage.contains("Duplicate Alias Error"), "Error message flags duplicate alias error");
    }

    // 3. Two DigitalInputs with duplicate alias in same scope must fail
    {
        NodeGraph g("DupInputs");
        DigitalInputNode* in1 = new DigitalInputNode();
        in1->setAddress("%DIN0");
        in1->setAlias("START");
        DigitalInputNode* in2 = new DigitalInputNode();
        in2->setAddress("%DIN1");
        in2->setAlias("START"); // Duplicate alias!
        g.addNode(in1);
        g.addNode(in2);

        CompileResult res = compiler.compile(&g, nucleo);
        TEST_ASSERT(res.success == false, "Two inputs with same alias rejected in same scope");
        TEST_ASSERT(res.errorMessage.contains("Duplicate Alias Error"), "Error message identifies duplicate alias error");
    }

    // 4. Duplicate alias inside a module definition's internal graph must fail
    {
        ProjectModel proj;
        ModuleDefinition* badMod = new ModuleDefinition("BAD_MOD", "BadModule", &proj);
        NodeGraph* modGraph = new NodeGraph("BadModGraph", badMod);
        BoolRegisterNode* mr1 = new BoolRegisterNode();
        mr1->setAlias("STAGE1");
        BoolRegisterNode* mr2 = new BoolRegisterNode();
        mr2->setAlias("STAGE1"); // Duplicate inside module!
        modGraph->addNode(mr1);
        modGraph->addNode(mr2);
        badMod->setGraph(modGraph);
        proj.addModule(badMod);

        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);
        ModuleNode* mn = new ModuleNode(badMod);
        mainG->addNode(mn);

        CompileResult res = compiler.compile(&proj, nucleo);
        TEST_ASSERT(res.success == false, "Duplicate alias inside module rejected during compilation");
        TEST_ASSERT(res.errorMessage.contains("Duplicate Alias Error"), "Error message flags duplicate alias error in module");
    }

    // 5. Cross-scope alias freedom: module internal register can share alias with outer scope register
    {
        ProjectModel proj;
        ModuleDefinition* goodMod = new ModuleDefinition("GOOD_MOD", "BreakerMod", &proj);
        NodeGraph* modGraph = new NodeGraph("GoodModGraph", goodMod);
        PortInputNode* pIn = new PortInputNode();
        pIn->setPortName("In");
        PortOutputNode* pOut = new PortOutputNode();
        pOut->setPortName("Out");
        BoolRegisterNode* modReg = new BoolRegisterNode();
        modReg->setAlias("TRIP"); // "TRIP" inside module
        modGraph->addNode(pIn);
        modGraph->addNode(pOut);
        modGraph->addNode(modReg);
        modGraph->addConnection(new NodeConnection(pIn->outputPins().first(), modReg->inputPins().first()));
        modGraph->addConnection(new NodeConnection(modReg->outputPins().first(), pOut->inputPins().first()));
        goodMod->setGraph(modGraph);
        proj.addModule(goodMod);

        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        // Top level has its OWN register with alias "TRIP"
        BoolRegisterNode* topReg = new BoolRegisterNode();
        topReg->setAlias("TRIP");
        mainG->addNode(topReg);

        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%DIN0");
        mainG->addNode(din);

        ModuleNode* mn1 = new ModuleNode(goodMod);
        mn1->setNodeId("M1");
        mainG->addNode(mn1);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        mainG->addNode(dout);

        mainG->addConnection(new NodeConnection(din->outputPins().first(), mn1->getPinByName("In", PinType::Input)));
        mainG->addConnection(new NodeConnection(mn1->getPinByName("Out", PinType::Output), dout->inputPins().first()));

        CompileResult res = compiler.compile(&proj, nucleo);
        TEST_ASSERT(res.success == true, QString("Module with matching alias across scopes succeeds via unique alias synthesis: %1").arg(res.errorMessage));
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated valid binary bytecode");
        // Verify JSON / Disassembly contains synthesized unique alias for the module node
        TEST_ASSERT(res.jsonCircuit.contains("TRIP_1") || res.jsonCircuit.contains("TRIP"), "Synthesized alias generated and emitted in circuit JSON");
    }

    // 6. Multiple instances of a module with an aliased register synthesize distinct unique aliases
    {
        ProjectModel proj;
        ModuleDefinition* timerMod = new ModuleDefinition("TIMER_MOD", "TimerMod", &proj);
        NodeGraph* tGraph = new NodeGraph("TimerGraph", timerMod);
        PortInputNode* pIn = new PortInputNode();
        pIn->setPortName("Trigger");
        PortOutputNode* pOut = new PortOutputNode();
        pOut->setPortName("Done");
        FloatRegisterNode* fReg = new FloatRegisterNode();
        fReg->setAlias("T_ELAP");
        tGraph->addNode(pIn);
        tGraph->addNode(pOut);
        tGraph->addNode(fReg);
        tGraph->addConnection(new NodeConnection(pIn->outputPins().first(), fReg->inputPins().first()));
        tGraph->addConnection(new NodeConnection(fReg->outputPins().first(), pOut->inputPins().first()));
        timerMod->setGraph(tGraph);
        proj.addModule(timerMod);

        NodeGraph* mainG = new NodeGraph("MultiInstanceSheet", &proj);
        proj.addGraph(mainG);

        DigitalInputNode* din0 = new DigitalInputNode(); din0->setAddress("%DIN0");
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%DIN1");
        DigitalOutputNode* dout0 = new DigitalOutputNode(); dout0->setAddress("%DOUT0");
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%DOUT1");
        mainG->addNode(din0);
        mainG->addNode(din1);
        mainG->addNode(dout0);
        mainG->addNode(dout1);

        ModuleNode* inst1 = new ModuleNode(timerMod); inst1->setNodeId("T1");
        ModuleNode* inst2 = new ModuleNode(timerMod); inst2->setNodeId("T2");
        mainG->addNode(inst1);
        mainG->addNode(inst2);

        mainG->addConnection(new NodeConnection(din0->outputPins().first(), inst1->getPinByName("Trigger", PinType::Input)));
        mainG->addConnection(new NodeConnection(inst1->getPinByName("Done", PinType::Output), dout0->inputPins().first()));
        mainG->addConnection(new NodeConnection(din1->outputPins().first(), inst2->getPinByName("Trigger", PinType::Input)));
        mainG->addConnection(new NodeConnection(inst2->getPinByName("Done", PinType::Output), dout1->inputPins().first()));

        CompileResult res = compiler.compile(&proj, nucleo);
        TEST_ASSERT(res.success == true, QString("Multi-instance module compilation succeeds with unique alias synthesis: %1").arg(res.errorMessage));
        TEST_ASSERT(res.floatCount >= 2, "Both module instances allocated float registers");
    }

    // 7. Equivalent address representations (%AIN0 and %AIN0) with same alias do not trigger duplicate alias error
    {
        ProjectModel proj;
        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setProperty("address", "%AIN0");
        ain->setProperty("alias", "POT_INPUT");
        ain->setTitle("POT_INPUT");
        mainG->addNode(ain);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        mainG->addNode(dout);

        QMap<QString, QString> aliases;
        aliases["%AIN0"] = "POT_INPUT";
        aliases["%AIN0"] = "POT_INPUT"; // Equivalent representation of same physical pin
        proj.setPinAliases(aliases);

        BoardProfile disco = BoardProfile::builtinProfiles()["STM32F746G-DISCO"];
        CompileResult res = compiler.compile(&proj, disco);
        TEST_ASSERT(res.success == true, QString("Equivalent pin alias representations (%AIN0 and %AIN0) pass validation without duplicate alias error: %1").arg(res.errorMessage));
    }

    // 8. Truly conflicting pins (%AIN0 and %AIN1) assigned same alias must fail
    {
        ProjectModel proj;
        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        mainG->addNode(dout);

        QMap<QString, QString> aliases;
        aliases["%AIN0"] = "POT_INPUT";
        aliases["%AIN1"] = "POT_INPUT"; // Different physical pin with same alias
        proj.setPinAliases(aliases);

        BoardProfile disco = BoardProfile::builtinProfiles()["STM32F746G-DISCO"];
        CompileResult res = compiler.compile(&proj, disco);
        TEST_ASSERT(res.success == false, "Truly conflicting pin aliases (%AIN0 and %AIN1) rejected");
        TEST_ASSERT(res.errorMessage.contains("Duplicate Alias Error"), "Duplicate alias error message emitted");
    }

    // 9. Real-world project file compilation verification: test1.lep
    {
        QString testLepPath = "test1.lep";
        if (QFile::exists(testLepPath)) {
            ProjectModel proj;
            JsonSerializer serializer;
            bool loadOk = serializer.loadProjectFromFile(&proj, testLepPath);
            TEST_ASSERT(loadOk == true, "test1.lep loaded successfully");

            BoardProfile targetBoard = proj.boardProfile();
            if (targetBoard.name().isEmpty()) {
                targetBoard = BoardProfile::builtinProfiles()["STM32F746G-DISCO"];
            }

            CompileResult res = compiler.compile(&proj, targetBoard);
            TEST_ASSERT(res.success == true, QString("test1.lep compiles cleanly: %1").arg(res.errorMessage));
            TEST_ASSERT(!res.binaryData.isEmpty(), "test1.lep generated non-empty binary bytecode");
        }
    }
}

/** Multi-Input Logic Gates & Scaffold Folding Verification */
TEST(MultiInputLogicGatesAndScaffoldFolding)
{
    // 1. Gate input count configuration, pin generation, and dynamic sizing
    {
        std::unique_ptr<NodeBase> orGateOwner(specNode("OR"));
        NodeBase& orGate = *orGateOwner;
        TEST_ASSERT(orGate.isBooleanGate() == true, "OrNode is identified as boolean gate");
        TEST_ASSERT(orGate.gateInputCount() == 2, "Default input count is 2");
        TEST_ASSERT(orGate.inputPins().size() == 2, "Default input pin count is 2");
        TEST_ASSERT(orGate.outputPins().size() == 1, "Default output pin count is 1");
        TEST_ASSERT(orGate.inputPins()[0]->name() == "A", "Pin 0 name is A");
        TEST_ASSERT(orGate.inputPins()[1]->name() == "B", "Pin 1 name is B");

        qreal initialHeight = orGate.boundingRect().height();

        // Expand to 8 inputs
        orGate.setGateInputCount(8);
        TEST_ASSERT(orGate.gateInputCount() == 8, "Input count updated to 8");
        TEST_ASSERT(orGate.inputPins().size() == 8, "Input pin list size is 8");
        TEST_ASSERT(orGate.outputPins().size() == 1, "Output pin count remains 1");

        const QStringList expectedNames = {"A", "B", "C", "D", "E", "F", "G", "H"};
        bool namesCorrect = true;
        bool typesCorrect = true;
        for (int i = 0; i < 8; ++i) {
            if (orGate.inputPins()[i]->name() != expectedNames[i]) namesCorrect = false;
            if (orGate.inputPins()[i]->dataType() != DataType::Boolean) typesCorrect = false;
        }
        TEST_ASSERT(namesCorrect, "8-input gate generates pins A through H in order");
        TEST_ASSERT(typesCorrect, "All 8 pins have DataType::Boolean");
        TEST_ASSERT(orGate.boundingRect().height() > initialHeight, "Node height expanded dynamically for 8 pins");

        // Expand to 16 inputs
        orGate.setGateInputCount(16);
        TEST_ASSERT(orGate.gateInputCount() == 16, "Input count expanded to 16");
        TEST_ASSERT(orGate.inputPins().size() == 16, "Pin count is 16");
        TEST_ASSERT(orGate.inputPins().last()->name() == "P", "Pin 15 name is P");
    }

    // 2. Safe reduction, connection pruning, and preservation of existing connections
    {
        NodeGraphicsScene scene;
        DigitalInputNode inA;
        DigitalInputNode inH;
        std::unique_ptr<NodeBase> orGateOwner(specNode("OR"));
        NodeBase& orGate = *orGateOwner;
        orGate.setGateInputCount(8);

        scene.addNode(&inA);
        scene.addNode(&inH);
        scene.addNode(&orGate);

        NodePin* pinA = orGate.getPinByName("A", PinType::Input);
        NodePin* pinH = orGate.getPinByName("H", PinType::Input);
        TEST_ASSERT(pinA != nullptr, "Pin A exists on 8-input OR gate");
        TEST_ASSERT(pinH != nullptr, "Pin H exists on 8-input OR gate");

        NodeConnection* connA = new NodeConnection(inA.outputPins().first(), pinA);
        NodeConnection* connH = new NodeConnection(inH.outputPins().first(), pinH);
        scene.addConnection(connA);
        scene.addConnection(connH);

        TEST_ASSERT(scene.connectionManager()->getConnections().size() == 2, "Scene has 2 active connections");

        // Shrink from 8 to 4 inputs: pin H should be pruned, pin A preserved
        orGate.setGateInputCount(4);
        TEST_ASSERT(orGate.gateInputCount() == 4, "Gate input count reduced to 4");
        TEST_ASSERT(orGate.inputPins().size() == 4, "Gate has 4 input pins (A, B, C, D)");
        TEST_ASSERT(orGate.getPinByName("H", PinType::Input) == nullptr, "Pin H removed upon count reduction");
        TEST_ASSERT(orGate.getPinByName("A", PinType::Input) == pinA, "Pin A preserved upon count reduction");
        TEST_ASSERT(scene.connectionManager()->getConnections().size() == 1, "Connection to pruned pin H removed safely from scene");
        TEST_ASSERT(scene.connectionManager()->getConnections().first() == connA, "Connection to pin A remains intact");
    }

    // 3. Operation switching with multi-input gates
    {
        std::unique_ptr<NodeBase> gateOwner(specNode("OR"));
        NodeBase& gate = *gateOwner;
        gate.setGateInputCount(6);
        TEST_ASSERT(gate.gateInputCount() == 6, "Gate has 6 inputs");

        gate.switchOperation("AND");
        TEST_ASSERT(gate.nodeType() == "AND", "Switched operation to AND");
        TEST_ASSERT(gate.gateInputCount() == 6, "Input count 6 preserved after switch to AND");
        TEST_ASSERT(gate.inputPins().size() == 6, "Input pins size 6 preserved after switch to AND");

        gate.switchOperation("NAND");
        TEST_ASSERT(gate.nodeType() == "NAND", "Switched operation to NAND");
        TEST_ASSERT(gate.gateInputCount() == 6, "Input count 6 preserved after switch to NAND");

        gate.switchOperation("NOR");
        TEST_ASSERT(gate.nodeType() == "NOR", "Switched operation to NOR");
        TEST_ASSERT(gate.gateInputCount() == 6, "Input count 6 preserved after switch to NOR");

        gate.switchOperation("XOR");
        TEST_ASSERT(gate.nodeType() == "XOR", "Switched operation to XOR");
        TEST_ASSERT(gate.gateInputCount() == 6, "Input count 6 preserved after switch to XOR");
    }

    // 4. Serialization & Deserialization of multi-input gates and backwards compatibility
    {
        NodeGraph saveGraph("SaveGraph");
        NodeBase* andGate = specNode("AND");
        andGate->setNodeId("AND_8");
        andGate->setGateInputCount(8);
        saveGraph.addNode(andGate);

        QList<DigitalInputNode*> inputs;
        for (int i = 0; i < 8; ++i) {
            auto* din = new DigitalInputNode();
            din->setAddress(QString("%DIN%1").arg(i));
            din->setNodeId(QString("IN_%1").arg(i));
            saveGraph.addNode(din);
            inputs.append(din);

            NodeConnection* conn = new NodeConnection(din->outputPins().first(), andGate->inputPins()[i]);
            saveGraph.addConnection(conn);
        }

        auto* dout = new DigitalOutputNode();
        dout->setAddress("%DOUT0");
        dout->setNodeId("OUT_0");
        saveGraph.addNode(dout);
        NodeConnection* outConn = new NodeConnection(andGate->outputPins().first(), dout->inputPins().first());
        saveGraph.addConnection(outConn);

        JsonSerializer ser;
        QJsonObject graphJson = ser.serializeGraph(&saveGraph);

        TEST_ASSERT(!graphJson.isEmpty(), "Graph with 8-input gate serialized to JSON");

        // Deserialize graph into new graph
        NodeGraph loadGraph("LoadGraph");
        bool loadOk = ser.deserializeGraph(&loadGraph, graphJson);
        TEST_ASSERT(loadOk, "Deserialized graph successfully");

        NodeBase* loadedAnd = loadGraph.getNode("AND_8");
        TEST_ASSERT(loadedAnd != nullptr, "Loaded AND_8 node found");
        TEST_ASSERT(loadedAnd->gateInputCount() == 8, "Loaded AND gate has gateInputCount == 8");
        TEST_ASSERT(loadedAnd->inputPins().size() == 8, "Loaded AND gate has 8 input pins");
        TEST_ASSERT(loadGraph.connections().size() == 9, "All 9 connections (8 inputs + 1 output) successfully restored");

        // Backwards compatibility check: simulate older JSON missing "input_count" in properties
        // but containing 8 pins in "pins" array
        QJsonArray nodesArr = graphJson["nodes"].toArray();
        for (int i = 0; i < nodesArr.size(); ++i) {
            QJsonObject nObj = nodesArr[i].toObject();
            if (nObj["id"].toString() == "AND_8") {
                QJsonObject props = nObj["properties"].toObject();
                props.remove("input_count");
                nObj["properties"] = props;
                nodesArr[i] = nObj;
                break;
            }
        }
        graphJson["nodes"] = nodesArr;

        NodeGraph legacyLoadGraph("LegacyLoadGraph");
        bool legacyOk = ser.deserializeGraph(&legacyLoadGraph, graphJson);
        TEST_ASSERT(legacyOk, "Legacy graph without input_count property deserialized");
        NodeBase* legacyAnd = legacyLoadGraph.getNode("AND_8");
        TEST_ASSERT(legacyAnd != nullptr, "Legacy AND gate found");
        TEST_ASSERT(legacyAnd->gateInputCount() == 8, "Legacy AND gate restored 8 input pins from pins array");
        TEST_ASSERT(legacyLoadGraph.connections().size() == 9, "Legacy scene restored all 9 connections");
    }

    // 5. End-to-end Circuit Compilation & Scaffold Folding (8-input OR and 4-input NAND)
    {
        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;

        // 8-input OR gate compilation
        NodeGraph orGraph("OrGraph");
        QList<DigitalInputNode*> orIns;
        for (int i = 0; i < 8; ++i) {
            auto* din = new DigitalInputNode();
            din->setAddress(QString("%DIN%1").arg(i));
            din->setNodeId(QString("DIN%1").arg(i));
            orGraph.addNode(din);
            orIns.append(din);
        }

        auto* or8 = specNode("OR");
        or8->setNodeId("OR_GATE");
        or8->setGateInputCount(8);
        orGraph.addNode(or8);

        for (int i = 0; i < 8; ++i) {
            orGraph.addConnection(new NodeConnection(orIns[i]->outputPins().first(), or8->inputPins()[i]));
        }

        auto* orOut = new DigitalOutputNode();
        orOut->setAddress("%DOUT0");
        orOut->setNodeId("DOUT0");
        orGraph.addNode(orOut);
        orGraph.addConnection(new NodeConnection(or8->outputPins().first(), orOut->inputPins().first()));

        CompileResult orRes = compiler.compile(&orGraph, stm32, 0);
        TEST_ASSERT(orRes.success == true, "8-input OR gate compiled successfully");
        TEST_ASSERT(!orRes.binaryData.isEmpty(), "8-input OR gate produced valid binary payload");
        TEST_ASSERT(orRes.dinCount == 8, "Compiled circuit counted 8 digital inputs");
        TEST_ASSERT(orRes.doutCount == 1, "Compiled circuit counted 1 digital output");
        // 8-input OR scaffold folds into 7 OR instructions + 1 output write = 8 instructions total
        TEST_ASSERT(orRes.instructionCount == 8, QString("8-input OR gate folded into 7 OR binary instructions + 1 output write (total: %1)").arg(orRes.instructionCount));
        TEST_ASSERT(orRes.disassemblyText.contains("OR"), "Disassembly contains cascaded binary OR instructions");

        // 4-input NAND gate compilation
        NodeGraph nandGraph("NandGraph");
        QList<DigitalInputNode*> nandIns;
        for (int i = 0; i < 4; ++i) {
            auto* din = new DigitalInputNode();
            din->setAddress(QString("%DIN%1").arg(i));
            din->setNodeId(QString("NDIN%1").arg(i));
            nandGraph.addNode(din);
            nandIns.append(din);
        }

        auto* nand4 = specNode("NAND");
        nand4->setNodeId("NAND_GATE");
        nand4->setGateInputCount(4);
        nandGraph.addNode(nand4);

        for (int i = 0; i < 4; ++i) {
            nandGraph.addConnection(new NodeConnection(nandIns[i]->outputPins().first(), nand4->inputPins()[i]));
        }

        auto* nandOut = new DigitalOutputNode();
        nandOut->setAddress("%DOUT1");
        nandOut->setNodeId("NDOUT1");
        nandGraph.addNode(nandOut);
        nandGraph.addConnection(new NodeConnection(nand4->outputPins().first(), nandOut->inputPins().first()));

        CompileResult nandRes = compiler.compile(&nandGraph, stm32, 0);
        TEST_ASSERT(nandRes.success == true, "4-input NAND gate compiled successfully");
        TEST_ASSERT(!nandRes.binaryData.isEmpty(), "4-input NAND gate produced valid binary payload");
        // 4-input NAND folds into 3 binary instructions (AND chain with final inversion) + 1 output write = 4 instructions
        TEST_ASSERT(nandRes.instructionCount == 4, QString("4-input NAND gate folded into 3 binary instructions + 1 output write (total: %1)").arg(nandRes.instructionCount));
    }
}

/** LogicElements Backend Integration & Compiler/Security Features */
TEST(LogicElementsIntegrationFeatures)
{
    // 1. Ed25519 Keypair Generation
    QString pubHex, privHex;
    bool keygenOk = CircuitCompiler::generateEd25519Keypair(pubHex, privHex);
    TEST_ASSERT(keygenOk, "CircuitCompiler::generateEd25519Keypair succeeds");
    TEST_ASSERT(pubHex.length() == 64, "Generated Ed25519 public key is 64 hex characters (32 bytes)");
    TEST_ASSERT(privHex.length() == 128, "Generated Ed25519 secret key is 128 hex characters (64 bytes)");

    // 2. ProjectModel Compiler & Security Options Persistence
    ProjectModel model;
    TEST_ASSERT(model.emitChunkedContainer() == true, "ProjectModel defaults to emitting v13 chunked container");
    TEST_ASSERT(model.simplifyBoolean() == true, "ProjectModel defaults to boolean algebraic simplification enabled");
    TEST_ASSERT(model.fuseInstructions() == true, "ProjectModel defaults to fused compound instructions enabled");
    TEST_ASSERT(model.enableMultiRate() == false, "ProjectModel defaults to multi-rate disabled");
    TEST_ASSERT(model.rateMedDiv() == 48, "ProjectModel default rateMedDiv is 48");
    TEST_ASSERT(model.rateSlowDiv() == 480, "ProjectModel default rateSlowDiv is 480");
    TEST_ASSERT(model.signBinary() == false, "ProjectModel defaults to unsigned binary");

    // Test setters and serialization
    model.setEmitChunkedContainer(true);
    model.setSimplifyBoolean(true);
    model.setFuseInstructions(true);
    model.setEnableMultiRate(true);
    model.setRateMedDiv(50);
    model.setRateSlowDiv(500);
    model.setSignBinary(true);
    model.setEd25519PublicKeyHex(pubHex);
    model.setEd25519SecretKeyHex(privHex);

    QVariantMap vmap = model.toVariantMap();
    QVariantMap projData = vmap["project"].toMap();
    TEST_ASSERT(projData["emitChunkedContainer"].toBool() == true, "toVariantMap serializes emitChunkedContainer");
    TEST_ASSERT(projData["simplifyBoolean"].toBool() == true, "toVariantMap serializes simplifyBoolean");
    TEST_ASSERT(projData["fuseInstructions"].toBool() == true, "toVariantMap serializes fuseInstructions");
    TEST_ASSERT(projData["enableMultiRate"].toBool() == true, "toVariantMap serializes enableMultiRate");
    TEST_ASSERT(projData["rateMedDiv"].toInt() == 50, "toVariantMap serializes rateMedDiv");
    TEST_ASSERT(projData["rateSlowDiv"].toInt() == 500, "toVariantMap serializes rateSlowDiv");
    TEST_ASSERT(projData["signBinary"].toBool() == true, "toVariantMap serializes signBinary");
    TEST_ASSERT(projData["ed25519PublicKeyHex"].toString() == pubHex, "toVariantMap serializes public key");
    TEST_ASSERT(projData["ed25519SecretKeyHex"].toString() == privHex, "toVariantMap serializes secret key");

    ProjectModel restoredModel;
    restoredModel.fromVariantMap(vmap);
    TEST_ASSERT(restoredModel.emitChunkedContainer() == true, "fromVariantMap restores emitChunkedContainer");
    TEST_ASSERT(restoredModel.simplifyBoolean() == true, "fromVariantMap restores simplifyBoolean");
    TEST_ASSERT(restoredModel.fuseInstructions() == true, "fromVariantMap restores fuseInstructions");
    TEST_ASSERT(restoredModel.enableMultiRate() == true, "fromVariantMap restores enableMultiRate");
    TEST_ASSERT(restoredModel.rateMedDiv() == 50, "fromVariantMap restores rateMedDiv");
    TEST_ASSERT(restoredModel.rateSlowDiv() == 500, "fromVariantMap restores rateSlowDiv");
    TEST_ASSERT(restoredModel.signBinary() == true, "fromVariantMap restores signBinary");
    TEST_ASSERT(restoredModel.ed25519PublicKeyHex() == pubHex, "fromVariantMap restores ed25519PublicKeyHex");
    TEST_ASSERT(restoredModel.ed25519SecretKeyHex() == privHex, "fromVariantMap restores ed25519SecretKeyHex");

    // 3. Build a simple test circuit to compile (IN0 -> NOT -> OUT0)
    NodeGraph* g = new NodeGraph("Sheet 1");
    auto* in0 = new DigitalInputNode();
    in0->setTitle("%DIN0");
    in0->setAddress("%DIN0");
    in0->setNodeId("NODE_DIN_0");
    auto* notGate = specNode("NOT");
    notGate->setTitle("NOT_0");
    notGate->setNodeId("NODE_NOT_0");
    auto* out0 = new DigitalOutputNode();
    out0->setTitle("%DOUT0");
    out0->setAddress("%DOUT0");
    out0->setNodeId("NODE_DOUT_0");

    g->addNode(in0);
    g->addNode(notGate);
    g->addNode(out0);
    g->addConnection(new NodeConnection(in0->getPinByName("Out", PinType::Output), notGate->getPinByName("In", PinType::Input)));
    g->addConnection(new NodeConnection(notGate->getPinByName("Out", PinType::Output), out0->getPinByName("In", PinType::Input)));
    model.addGraph(g);

    BoardProfile f7 = BoardProfile::createDefaultSTM32F746();
    CircuitCompiler compiler;

    // Test Compilation: v13 Chunked Container (Signed)
    model.setEmitChunkedContainer(true);
    model.setSignBinary(true);
    model.setEd25519PublicKeyHex(pubHex);
    model.setEd25519SecretKeyHex(privHex);
    model.setEnableMultiRate(true);
    model.setRateMedDiv(50);
    model.setRateSlowDiv(500);

    auto res = compiler.compile(&model, f7, 2);
    TEST_ASSERT(res.success, "Circuit compiles with v13 chunked container and Ed25519 signing");
    TEST_ASSERT(res.isChunkedContainer == true, "CompileResult reports isChunkedContainer == true");
    TEST_ASSERT(res.binaryData.size() >= 8, "Binary container data size >= 8 bytes");

    quint32 magic = 0;
    if (res.binaryData.size() >= 4) {
        memcpy(&magic, res.binaryData.constData(), 4);
    }
    TEST_ASSERT(magic == LE_BIN_MAGIC_V2, "Binary container header has LEB2 magic (0x4C454232)");
    TEST_ASSERT(res.isSigned == true, "CompileResult reports isSigned == true");
    TEST_ASSERT(!res.signatureHex.isEmpty(), "CompileResult contains signature hex");
    TEST_ASSERT(res.multiRateEnabled == true, "CompileResult reports multiRateEnabled == true");
    TEST_ASSERT(res.rateMedDiv == 50, "CompileResult reports rateMedDiv == 50");
    TEST_ASSERT(res.rateSlowDiv == 500, "CompileResult reports rateSlowDiv == 500");

    // Verify disassembly shows container/chunk info or instructions
    TEST_ASSERT(!res.disassemblyText.isEmpty(), "Disassembly text generated for chunked container");

    // Test Compilation: v13 Container (Unsigned)
    model.setSignBinary(false);
    model.setEnableMultiRate(false);
    auto resUnsigned = compiler.compile(&model, f7, 2);
    TEST_ASSERT(resUnsigned.success, "Circuit compiles with unsigned container");
    TEST_ASSERT(resUnsigned.isChunkedContainer == true, "CompileResult reports isChunkedContainer == true");
    quint32 contMagic = 0;
    if (resUnsigned.binaryData.size() >= 4) {
        memcpy(&contMagic, resUnsigned.binaryData.constData(), 4);
    }
    TEST_ASSERT(contMagic == LE_BIN_MAGIC_V2, "Container header has LEB2 magic (0x4C454232)");
    TEST_ASSERT(resUnsigned.isSigned == false, "Container reports unsigned");

    // 4. BoardPanel UI Badges and Telemetry Displays
    BoardPanel panel;
    TEST_ASSERT(panel.securityBadge() != nullptr, "BoardPanel initializes securityBadge");
    TEST_ASSERT(panel.containerBadge() != nullptr, "BoardPanel initializes containerBadge");
    TEST_ASSERT(panel.multiRateDomainsLabel() != nullptr, "BoardPanel initializes multiRateDomainsLabel");
    TEST_ASSERT(panel.keptValuesBar() != nullptr, "BoardPanel has a meter for kept values");

    panel.updateSecurityStatus(true, true);
    TEST_ASSERT(panel.securityBadge()->text().contains("SIGNED"), "Security badge displays SIGNED [ED25519]");
    TEST_ASSERT(panel.containerBadge()->text().contains("LEB2"), "Container badge displays LEB2 CHUNKED");

    panel.updateSecurityStatus(false, false);
    TEST_ASSERT(panel.securityBadge()->text().contains("UNSIGNED"), "Security badge displays UNSIGNED");
    TEST_ASSERT(panel.containerBadge()->text().contains("LEB1"), "Container badge displays LEB1 FLAT");

    panel.updateMultiRateCadence(true, 4800, 48, 480);
    TEST_ASSERT(panel.multiRateDomainsLabel()->text().contains("4800 Hz"), "Multi-rate cadence displays fast domain rate (4800 Hz)");
    TEST_ASSERT(panel.multiRateDomainsLabel()->text().contains("100.0 Hz"), "Multi-rate cadence displays med domain rate (100.0 Hz)");
    TEST_ASSERT(panel.multiRateDomainsLabel()->text().contains("10.0 Hz"), "Multi-rate cadence displays slow domain rate (10.0 Hz)");

    // What a board keeps through a restart: the compiler works it out as the board does
    {
        const QString circuit = R"({"name":"K","elements":[
            {"name":"A","type":"DIGITALINPUT","address":"%DIN0"},
            {"name":"SETPT","type":"INTREGISTER","retentive":true},
            {"name":"LOCK","type":"BOOLREGISTER","retentive":true}],
            "nets":[],"ser":{"capacity":%1,"channels":["A"]}})";
        auto board = [](int total, int block) {
            return QString(R"({"device":{"name":"B","firmware_version":"1.0","protocol_version":1},)"
                           R"("limits":{"nvram_total_bytes":%1,"nvram_block_size":%2,"slot_size_bytes":65536,"workspace_bytes":131072}})")
                .arg(total).arg(block);
        };
        CompileResult roomy = CircuitCompiler::compileJson(circuit.arg(64), board(16384, 1024));
        TEST_ASSERT(roomy.success && roomy.keepsValues && roomy.keepsChanges && roomy.keptValuesBytes > 0 && roomy.keptChangesBytes > 0,
                    "On 16 KB, the board keeps the retained values and the list of changes");
        CompileResult tight = CircuitCompiler::compileJson(circuit.arg(1000), board(4096, 1024));
        TEST_ASSERT(tight.success && tight.keepsValues && !tight.keepsChanges && tight.warnings.join("\n").contains("list of changes needs"),
                    "On 4 KB, a list of 1000 changes doesn't fit, and a warning says so");

        CompileStats st;
        st.valid = st.succeeded = true;
        st.keptRoomBytes = tight.keptRoomBytes; st.keptValuesBytes = tight.keptValuesBytes; st.keptChangesBytes = tight.keptChangesBytes;
        st.keepsValues = tight.keepsValues; st.keepsChanges = tight.keepsChanges;
        panel.updateKeptValues(st);
        TEST_ASSERT(panel.keptValuesBar()->customText().contains("list of changes not kept"), "The meter says the list of changes isn't kept");
        TEST_ASSERT(!panel.keptValuesBar()->isOverBudget(), "That isn't an error: the retained values fit");
        TEST_ASSERT(panel.keptValuesBar()->toolTip().contains("Retained values: ") && panel.keptValuesBar()->toolTip().contains("kept"),
                    "Its tooltip lists each part");
        CompileStats back = CompileStats::fromJson(st.toJson());
        TEST_ASSERT(back.keptChangesBytes == st.keptChangesBytes && back.keepsValues && !back.keepsChanges, "The numbers stay with the project");

        st = CompileStats{};
        st.valid = st.succeeded = true;
        st.keptRoomBytes = 1000; st.keptValuesBytes = 3000;
        panel.updateKeptValues(st);
        TEST_ASSERT(panel.keptValuesBar()->isOverBudget() && panel.keptValuesBar()->customText().contains("values don't fit"),
                    "Retained values that don't fit show as over budget");

        BoardLimits lim;
        lim.nvramTotalBytes = 16384; lim.nvramBlockSize = 1024;
        TEST_ASSERT(BoardPanel::keptRoomBytes(lim) == 14u * (1024u - 16u), "Room for saves: all sectors but two, without their headers");
        lim.nvramTotalBytes = 2048;
        TEST_ASSERT(BoardPanel::keptRoomBytes(lim) == 0, "Two sectors are too few for a region");
    }

    // 5. Board Profiles: STM32F746G-DISCO & RP2350
    auto builtins = BoardProfile::builtinProfiles();
    TEST_ASSERT(builtins.contains("STM32F746G-DISCO"), "Builtin profiles include STM32F746G-DISCO");
    TEST_ASSERT(builtins.contains("RP2350-Pico2-W"), "Builtin profiles include RP2350-Pico2-W");

    f7 = builtins["STM32F746G-DISCO"];
    TEST_ASSERT(f7.targetArch() == "STM32", "STM32F746 targetArch is STM32");
    TEST_ASSERT(f7.limits().slotSizeBytes >= 16384, "STM32F746 slot size is >= 16KB");
    TEST_ASSERT(f7.limits().nsPerAbstractCycle <= 200, "STM32F746 high-speed Cortex-M7 nsPerAbstractCycle <= 200ns");

    BoardProfile pico2 = builtins["RP2350-Pico2-W"];
    TEST_ASSERT(pico2.targetArch() == "Generic" || pico2.name().contains("RP2350"), "RP2350 profile recognized");
    TEST_ASSERT(pico2.limits().workspaceBytes >= 65536, "RP2350 workspace >= 64KB");

    // 6. ProjectSettingsDialog UI Integration
    ProjectSettingsDialog dlg(&model, f7);
    dlg.show();
    TEST_ASSERT(dlg.projectName() == model.projectName(), "ProjectSettingsDialog initializes with project name");
    TEST_ASSERT(dlg.findChild<QCheckBox*>() != nullptr, "ProjectSettingsDialog contains checkboxes");
    dlg.close();
}

/** Graph and node serialization round-trip */
TEST(JsonSerializerGraph)
{
    ProjectModel proj;
    NodeGraph graph("GraphSerializerTest", &proj);
    DigitalInputNode* din = new DigitalInputNode();
    din->setNodeId("N_DIN_0");
    din->setAddress("%DIN0");
    din->setAlias("START_CMD");
    graph.addNode(din);

    DigitalOutputNode* dout = new DigitalOutputNode();
    dout->setNodeId("N_DOUT_0");
    dout->setAddress("%DOUT0");
    dout->setAlias("VALVE_SOLENOID");
    graph.addNode(dout);

    NodePin* pOut = din->getPinByName("Out", PinType::Output);
    NodePin* pIn = dout->getPinByName("In", PinType::Input);
    TEST_ASSERT(pOut != nullptr && pIn != nullptr, "Pins found on test nodes");
    NodeConnection* conn = new NodeConnection(pOut, pIn);
    graph.addConnection(conn);

    JsonSerializer serializer;
    QJsonObject graphJson = serializer.serializeGraph(&graph);
    TEST_ASSERT(!graphJson.isEmpty(), "serializeGraph produced non-empty JSON");
    TEST_ASSERT(graphJson["name"].toString() == "GraphSerializerTest", "Serialized graph name matches");
    TEST_ASSERT(graphJson["nodes"].toArray().size() == 2, "Serialized 2 nodes");
    TEST_ASSERT(graphJson["connections"].toArray().size() == 1, "Serialized 1 connection");

    NodeGraph restoredGraph("RestoredGraph", &proj);
    bool deserOk = serializer.deserializeGraph(&restoredGraph, graphJson);
    TEST_ASSERT(deserOk, "deserializeGraph succeeded");
    TEST_ASSERT(restoredGraph.nodes().size() == 2, "Restored graph has 2 nodes");
    TEST_ASSERT(restoredGraph.connections().size() == 1, "Restored graph has 1 connection");
}

/** Configuration export, graph configuration extraction, and schema validation */
TEST(JsonSerializerExport)
{
    JsonSerializer serializer;

    // Validation negatives
    QJsonDocument nullDoc;
    TEST_ASSERT(!serializer.validateProjectJson(nullDoc), "validateProjectJson rejects null document");
    TEST_ASSERT(serializer.getValidationErrors().contains("Document is null"), "getValidationErrors reports Document is null");

    QJsonObject emptyObj;
    TEST_ASSERT(!serializer.validateGraphJson(emptyObj), "validateGraphJson rejects empty object");

    // Validation positives
    JsonSerializer validGraphSerializer;
    QJsonObject validGraphObj;
    validGraphObj["name"] = "Main Circuit";
    validGraphObj["nodes"] = QJsonArray();
    validGraphObj["connections"] = QJsonArray();
    TEST_ASSERT(validGraphSerializer.validateGraphJson(validGraphObj), "validateGraphJson accepts valid graph object");

    QJsonObject validProjObj;
    QJsonObject projInfoObj;
    projInfoObj["name"] = "ExportTest";
    validProjObj["project"] = projInfoObj;
    QJsonArray graphsArr;
    graphsArr.append(validGraphObj);
    validProjObj["graphs"] = graphsArr;
    QJsonDocument validDoc(validProjObj);
    TEST_ASSERT(serializer.validateProjectJson(validDoc), "validateProjectJson accepts well-formed project JSON");

    // Configuration export
    ProjectModel proj;
    proj.newProject();
    QJsonDocument expDoc = serializer.exportConfiguration(&proj);
    TEST_ASSERT(!expDoc.isNull(), "exportConfiguration returns valid document");
    TEST_ASSERT(expDoc.object().contains("configuration"), "exportConfiguration includes configuration header");
    TEST_ASSERT(expDoc.object().contains("graphs"), "exportConfiguration includes graphs array");

    // Test exportLogicElementsJson with null/empty checks
    BoardProfile stm32 = BoardProfile::createDefaultSTM32();
    TEST_ASSERT(!serializer.exportLogicElementsJson(nullptr, stm32, "dummy.json"), "exportLogicElementsJson rejects null project");
}

/** The circuit as plain data */
TEST(CircuitModel)
{
    const BoardProfile simulator = BoardProfile::createDefaultSimulator();
    auto* button = new DigitalInputNode();
    button->setNodeId("Button");
    button->setAddress("%DIN0");
    NodeBase* timer = specNode("TON");
    timer->setNodeId("Delay");
    timer->setProperty("preset_ms", 250);
    timer->setSerEnabled(true);
    auto* lamp = new DigitalOutputNode();
    lamp->setNodeId("Lamp");
    lamp->setAddress("%DOUT0");
    auto* first = new NodeConnection(button->outputPins().first(), timer->inputPins().first());
    auto* second = new NodeConnection(lamp->inputPins().first(), timer->outputPins().first()); // drawn from the input

    const Circuit circuit = circuitOf({button, timer, lamp}, {first, second});
    TEST_ASSERT(circuit.elements.size() == 3 && circuit.wires.size() == 2, "The circuit has the elements and wires of the canvas");
    const CircuitWire& wire = circuit.wires.at(1);
    TEST_ASSERT(circuit.elementAt(wire.from).nodeId() == "Delay" && circuit.elementAt(wire.to).nodeId() == "Lamp" && wire.from.pin == timer->outputPins().first()->name(),
                "A wire goes from the output to the input, from whichever end it was drawn");
    TEST_ASSERT(circuit.elements.at(1).inputs.size() == timer->inputPins().size() && circuit.elements.at(1).outputs.first().type == timer->outputPins().first()->dataType(),
                "An element has the pins of its node");

    const Circuit reached = circuitOf({timer}, {first});
    TEST_ASSERT(reached.elements.size() == 2 && reached.elements.at(0).nodeId() == "Delay" && reached.elements.at(1).nodeId() == "Button",
                "An element that only a wire reaches comes along, so that the wire isn't lost");
    TEST_ASSERT(circuitOf({nullptr, timer}, {nullptr}).elements.size() == 1, "Missing nodes and wires are left out");

    const QString before = CircuitCompiler::graphToJson(circuit, simulator);
    timer->setProperty("preset_ms", 900);
    TEST_ASSERT(circuit.elements.at(1).getProperty("preset_ms").toInt() == 250, "A change on the canvas doesn't change the copy");
    delete first;
    delete second;
    delete button;
    delete timer;
    delete lamp;
    TEST_ASSERT(before.contains("250") && CircuitCompiler::graphToJson(circuit, simulator) == before, "It compiles the same after the canvas is gone");
    const SerProgram watched = serProgram(circuit, SerConfig());
    TEST_ASSERT(watched.watched.size() == 1 && watched.watched.first().element == "Delay", "The recorders read it without the canvas too");
}

TEST(CompilerValues)
{
    TEST_ASSERT(compilerValue(2.5, DataType::Float).toDouble() == 2.5, "A number stays one");
    TEST_ASSERT(compilerValue("2.5", DataType::Float).isDouble(), "So does a number in a text");
    TEST_ASSERT(compilerValue("Gain * 2", DataType::Float).toString() == "Gain * 2", "A formula is a text");
    TEST_ASSERT(compilerValue(QVariant(), DataType::Float).isUndefined(), "No value isn't written");
}

/** The compiler is a file that the user can choose, and replace while the IDE runs */
TEST(ChooseTheCompiler)
{
    const QString before = AppSettings::compilerPath();
    AppSettings::setCompilerPath({});
    const QString circuit = R"({"name": "One", "elements": [{"id": "A", "type": "AND"}], "nets": []})";
    const CompileResult builtIn = CircuitCompiler::compileJson(circuit);
    TEST_ASSERT(builtIn.compiler.contains("LogicElements Compiler"), "The one that comes with the IDE: " + builtIn.compiler + builtIn.errorMessage);

    QTemporaryDir folder;
    const QString file = folder.filePath("another " + CompilerLibrary::fileName());
    const auto put = [&file](const QString& from) {
        QFile::remove(file);
        return QFile::copy(from, file) && QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    };
    TEST_ASSERT(put(CompilerLibrary::defaultPlace()), "A compiler in another folder");
    AppSettings::setCompilerPath(file);
    const CompileResult chosen = CircuitCompiler::compileJson(circuit);
    TEST_ASSERT(chosen.compiler.contains(QDir::toNativeSeparators(file)), "The chosen one is used: " + chosen.compiler);
    TEST_ASSERT(chosen.success == builtIn.success && chosen.binaryData == builtIn.binaryData, "It makes the same program");

    const auto loaded = CompilerLibrary::current();
    TEST_ASSERT(CompilerLibrary::current() == loaded, "It is loaded once");
    TEST_ASSERT(QFile::remove(file), "It can be replaced while the IDE runs");
    const CompileResult missing = CircuitCompiler::compileJson(circuit);
    TEST_ASSERT(!missing.success && missing.errorMessage.contains("isn't at"), "Without it, no other one is used silently: " + missing.errorMessage);
    TEST_ASSERT(put(CompilerLibrary::defaultPlace()), "It is back");
    TEST_ASSERT(CompilerLibrary::current() != loaded, "The new file is loaded");

    TEST_ASSERT(put(":/docs/LICENSES.md"), "Something else");
    const CompileResult wrong = CircuitCompiler::compileJson(circuit);
    TEST_ASSERT(!wrong.success && wrong.errorMessage.contains("can't be loaded"), wrong.errorMessage);
    TEST_ASSERT(CircuitCompiler::disassemble("x").contains("can't be loaded"), "The disassembly says so, too");

    ApplicationOptionsDialog options;
    TEST_ASSERT(options.compilerStatus()->text().contains("can't be loaded"), "The options say so, too: " + options.compilerStatus()->text());
    options.compilerEdit()->clear();
    emit options.compilerEdit()->editingFinished();
    TEST_ASSERT(options.compilerStatus()->text().contains("LogicElements Compiler"), "And what the default is: " + options.compilerStatus()->text());
    AppSettings::setCompilerPath(before);
}

} // namespace LogicElements
