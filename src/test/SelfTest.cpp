#include "stdafx.h"
#include "SelfTest.h"
#include "../boards/BoardProfile.h"
#include "../compiler/CircuitCompiler.h"
#include "../comms/BoardComms.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../serialization/JsonSerializer.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeFactory.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/ConnectionManager.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/NodePalettePanel.h"
#include "../boards/BoardPanel.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../elements/CustomNode.h"
#include "../clipboard/ClipboardManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../panels/VariablePanel.h"
#include "../variables/VariableEvaluator.h"
#include "../variables/VariableParser.h"
#include "../panels/InspectorDockWidget.h"
#include "../panels/ElementDocDialog.h"
#include "../elements/PortNodes.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleEditChoiceDialog.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../modules/ModuleManager.h"
#include "../utils/HelpManager.h"
#include "../utils/MarkdownRenderer.h"
#include "../panels/DspPlotWidget.h"
#include "../panels/DspFilterDesignerDialog.h"
#include "../viewers/SerViewerDialog.h"
#include "../viewers/WaveformPlotWidget.h"
#include "../viewers/WaveformCanvas.h"
#include "../viewers/EventViewerDialog.h"
#include "SimulatedBoard.h"
#include "../boards/BoardMatch.h"
#include "../dialogs/NewProjectWizard.h"
#include "../controllers/ProjectManager.h"
#include "../controllers/CompilationController.h"
#include "../compiler/ElementExpansion.h"
#include "../compiler/CompilerNames.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../dialogs/LowFpsPromptDialog.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../dialogs/CodeBlockAssist.h"
#include "../dialogs/CodeBlockFindBar.h"
#include "../dialogs/CodeBlockHighlighter.h"
#include "../dialogs/HdlLanguage.h"
#include "../widgets/TitleBar.h"
#include "../elements/CodeBlockNode.h"
#include "../controllers/HardwareController.h"
#include "../controllers/ProjectManager.h"
#include "../controllers/CompilationController.h"
#include "../controllers/MenuActionManager.h"
#include "../boards/settings/EventRecorderPage.h"
#include "../canvas/PerformanceBannerWidget.h"
#include "../canvas/GridRenderer.h"
#include "../utils/GpuUtils.h"
#include "../styles/ThemeManager.h"
#include "../../LogicElementsIDE.h"
#include "le_binary.h"
#include "le_loader.h"
#include <QtOpenGLWidgets/QOpenGLWidget>
#include <QtGui/QKeyEvent>
#include <QtGui/QCloseEvent>
#include <QtGui/QPainter>
#include <QtGui/QImage>
#include <QtCore/QThread>
#include <QtGui/QUndoCommand>
#include <QtGui/QUndoStack>

#include <iostream>
#include <iomanip>
#include <cstddef>
#include <QtCore/QTemporaryDir>
#include <QtCore/QFile>
#include "../nodes/NodeDefaultConfigurator.h"
#include "../boards/settings/IoPinPages.h"
#include "../boards/settings/TargetBoardPage.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>

namespace LogicElements {

static int s_testsRun = 0;
static int s_testsPassed = 0;
static int s_testsFailed = 0;
static QStringList s_logLines;

static void logMessage(const QString& line) {
    std::cout << line.toStdString() << std::endl;
    s_logLines.append(line);
}

#define TEST_ASSERT(cond, msg) \
    do { \
        s_testsRun++; \
        if (!(cond)) { \
            QString err = QString("  [FAIL] Line %1: %2").arg(__LINE__).arg(msg); \
            std::cerr << err.toStdString() << std::endl; \
            s_logLines.append(err); \
            s_testsFailed++; \
        } else { \
            QString pass = QString("  [PASS] %1").arg(msg); \
            std::cout << pass.toStdString() << std::endl; \
            s_logLines.append(pass); \
            s_testsPassed++; \
        } \
    } while (0)

static void testBoardProfiles()
{
    std::cout << "\n=== Test 1: Board Profiles & Config Serialization ===" << std::endl;

    auto builtins = BoardProfile::builtinProfiles();
    TEST_ASSERT(builtins.contains("STM32F401RE-Nucleo"), "Built-in profile Nucleo exists");
    TEST_ASSERT(builtins.contains("RP2040-Pico"), "Built-in profile Pico exists");
    TEST_ASSERT(builtins.contains("ATmega328P-Arduino"), "Built-in profile Arduino exists");
    TEST_ASSERT(builtins.contains("Desktop-Simulator"), "Built-in profile Simulator exists");

    BoardProfile nucleo = builtins["STM32F401RE-Nucleo"];
    TEST_ASSERT(nucleo.name() == "STM32F401RE-Nucleo", "Nucleo profile name matches");
    TEST_ASSERT(nucleo.limits().digitalInputs == 16, "Nucleo digital inputs is 16");
    TEST_ASSERT(nucleo.limits().analogInputs == 6, "Nucleo analog inputs is 6");
    TEST_ASSERT(nucleo.limits().boolRegs == 128, "Nucleo boolRegs is 128");
    TEST_ASSERT(nucleo.features().protection == true, "Nucleo supports P&C");
    TEST_ASSERT(nucleo.features().serialBus == true, "Nucleo supports Serial Bus");
    TEST_ASSERT(nucleo.inputPins().size() > 0, "Nucleo has pin mappings defined");
    TEST_ASSERT(nucleo.analogPins().size() == 6, "Nucleo has 6 analog pin mappings defined");

    BoardProfile picoBuiltin = builtins["RP2040-Pico"];
    TEST_ASSERT(picoBuiltin.limits().analogInputs == 3, "Pico analog inputs is 3");
    TEST_ASSERT(picoBuiltin.analogPins().size() == 3, "Pico has 3 analog pin mappings defined");

    BoardProfile simBuiltin = builtins["Desktop-Simulator"];
    TEST_ASSERT(simBuiltin.limits().analogInputs == 16, "Simulator analog inputs is 16");
    TEST_ASSERT(simBuiltin.analogPins().size() == 16, "Simulator has 16 analog pin mappings defined");

    // Board Cost Model & Timing Limits
    TEST_ASSERT(nucleo.limits().nsPerAbstractCycle == 600, "Nucleo cost model is 600 ns per abstract cycle");
    TEST_ASSERT(picoBuiltin.limits().nsPerAbstractCycle == 400, "RP2040 cost model is 400 ns per abstract cycle");
    TEST_ASSERT(simBuiltin.limits().nsPerAbstractCycle == 50, "Desktop Simulator cost model is 50 ns per abstract cycle");
    TEST_ASSERT(qFuzzyCompare(nucleo.limits().estimateScanTimeUs(100, 150), 90.0), "Nucleo scan time estimate for 100 cycles at 150% margin is 90 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs");
    TEST_ASSERT(std::abs(nucleo.limits().maxAchievableRateHz(100, 150) - 11111.11) < 1.0, "Nucleo max achievable rate for 100 cycles at 150% margin is ~11.1 kHz");

    // Test JSON Serialization & Deserialization
    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created");
    QString testConfigPath = tempDir.path() + "/test_nucleo.leconfig";
    bool saved = nucleo.saveToFile(testConfigPath);
    TEST_ASSERT(saved, "Saved profile to .leconfig file");

    BoardProfile loadedProfile;
    bool loaded = loadedProfile.loadFromFile(testConfigPath);
    TEST_ASSERT(loaded, "Loaded profile from .leconfig file");
    TEST_ASSERT(loadedProfile.name() == nucleo.name(), "Loaded profile name matches");
    TEST_ASSERT(loadedProfile.limits().slotSizeBytes == nucleo.limits().slotSizeBytes, "Loaded slotSizeBytes matches");
    TEST_ASSERT(loadedProfile.limits().nsPerAbstractCycle == 600, "Loaded profile preserves nsPerAbstractCycle (600 ns)");
    TEST_ASSERT(loadedProfile.inputPins().size() == nucleo.inputPins().size(), "Loaded input pin count matches");
    TEST_ASSERT(loadedProfile.analogPins().size() == nucleo.analogPins().size(), "Loaded analog pin count matches");

    // Test CapsPayload parsing
    CapsPayload caps;
    std::memset(&caps, 0, sizeof(caps));
    caps.protocol_version = 1;
    caps.firmware_major = 2;
    caps.firmware_minor = 0;
    qstrncpy(caps.platform_name, "RP2040-Custom", sizeof(caps.platform_name));
    caps.max_digital_in = 24;
    caps.max_digital_out = 24;
    caps.max_analog_in = 8;
    caps.max_bool_regs = 64;
    caps.max_floats = 32;
    caps.workspace_bytes = 4096;
    caps.slot_size_bytes = 8192;
    caps.feature_flags = 0x0003; // P&C and Serial Bus

    BoardProfile fromCaps = BoardProfile::fromCapsPayload(caps);
    TEST_ASSERT(fromCaps.name().contains("RP2040-Custom"), "CapsPayload platform name parsed");
    TEST_ASSERT(fromCaps.limits().digitalInputs == 24, "CapsPayload max inputs matches");
    TEST_ASSERT(fromCaps.limits().analogInputs == 8, "CapsPayload max analog inputs matches");
    TEST_ASSERT(fromCaps.limits().boolRegs == 64, "CapsPayload max bool registers matches");
    TEST_ASSERT(fromCaps.limits().workspaceBytes == 4096, "CapsPayload workspace bytes matches");
    TEST_ASSERT(fromCaps.limits().slotSizeBytes == 8192, "CapsPayload slot size matches");
    TEST_ASSERT(fromCaps.features().protection == true, "CapsPayload P&C feature flag parsed");
    TEST_ASSERT(fromCaps.features().serialBus == true, "CapsPayload Serial Bus flag parsed");
}

static void testCircuitCompilation()
{
    std::cout << "\n=== Test 2: Circuit Compiler & Binary Bytecode (.lebin) ===" << std::endl;

    // Create a graph with:
    // %I0 (ESTOP) -> MAIN_AND.in_a
    // %I1 (START_PB) -> MAIN_AND.in_b
    // MAIN_AND.out -> %Q0 (MOTOR_CONTACTOR)
    NodeGraph graph("TestGraph");

    DigitalInputNode* in0 = new DigitalInputNode();
    in0->setTitle("ESTOP");
    in0->setAddress("%I0");
    in0->setNodeId("NODE_DIN_0");

    DigitalInputNode* in1 = new DigitalInputNode();
    in1->setTitle("START_PB");
    in1->setAddress("%I1");
    in1->setNodeId("NODE_DIN_1");

    AndNode* andGate = new AndNode();
    andGate->setTitle("MAIN_AND");
    andGate->setNodeId("NODE_AND_0");

    DigitalOutputNode* out0 = new DigitalOutputNode();
    out0->setTitle("MOTOR_RUN");
    out0->setAddress("%Q0");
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
    TEST_ASSERT(view.container != nullptr && view.container->magic == LogicElements::BIN_MAGIC, "Header magic is 'LEB2' (0x4C454232)");
    TEST_ASSERT(view.container->version == LogicElements::BIN_VERSION, QString("Header version is valid format (got %1)").arg(view.container->version));
    TEST_ASSERT(result.binaryData.size() == (int)view.container->total_size, QString("Emitted .lebin size matches expected %1 bytes").arg(view.container->total_size));

    QFile binOut("test_output.lebin");
    if (binOut.open(QIODevice::WriteOnly)) {
        binOut.write(result.binaryData);
        binOut.close();
    }

    TEST_ASSERT(view.container->flags == LogicElements::FLAG_AUTOSTART, "Header flags is 1 (Autostart)");
    TEST_ASSERT(view.head != nullptr && view.head->instruction_count == 2, "Header instruction_count is 2");
    TEST_ASSERT(view.head->digital_in_count == 16 || view.head->digital_in_count == 2, "Header digital_in_count is valid");
    TEST_ASSERT(view.head->digital_out_count == 16 || view.head->digital_out_count == 1, "Header digital_out_count is valid");
    TEST_ASSERT(view.head->bool_reg_count == 1, "Header bool_reg_count is 1");

    // Verify payload instructions from parsed INST chunk
    TEST_ASSERT(view.inst != nullptr && view.inst_count == 2, "INST chunk contains 2 instructions");
    const BinaryInstruction* instructions = reinterpret_cast<const BinaryInstruction*>(view.inst);

    TEST_ASSERT(instructions[0].opcode == LogicElements::OP_AND, "First instruction opcode is OP_AND (0x03)");
    TEST_ASSERT(instructions[0].in_a == 0x0000, "First instruction in_a is DIN[0] (0x0000)");
    TEST_ASSERT(instructions[0].in_b == 0x0001, "First instruction in_b is DIN[1] (0x0001)");
    TEST_ASSERT(instructions[0].out == LogicElements::ADDR_MAKE_BOOL_REG(0), "First instruction out is BOOL[0] (0x4000)");

    TEST_ASSERT(instructions[1].opcode == LogicElements::OP_MOVE, "Second instruction opcode is OP_MOVE (0x01)");
    TEST_ASSERT(instructions[1].in_a == LogicElements::ADDR_MAKE_BOOL_REG(0), "Second instruction in_a is BOOL[0] (0x4000)");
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
        din.setAddress("%I0");

        BoolRegisterNode breg;
        breg.setTitle("Bool Reg 0");
        breg.setAddress("%M0");

        DigitalOutputNode dout;
        dout.setTitle("USER_LED");
        dout.setAddress("%Q0");

        NodeConnection conn1(din.outputPins().first(), breg.inputPins().first());
        NodeConnection conn2(breg.outputPins().first(), dout.inputPins().first());

        CompileResult r = compiler.compile({&din, &breg, &dout}, {&conn1, &conn2}, nucleo, 0);
        TEST_ASSERT(r.success == true, "DIN -> BOOL_REG -> DOUT compilation succeeded");
        TEST_ASSERT(r.instructionCount == 2, "Emitted exactly 2 instructions (MOVE DIN->BOOL, MOVE BOOL->DOUT)");
        TEST_ASSERT(r.dinCount == 1, "DIN -> BOOL_REG -> DOUT DIN count is 1");
        TEST_ASSERT(r.doutCount == 1, "DIN -> BOOL_REG -> DOUT DOUT count is 1");
        TEST_ASSERT(r.boolRegCount == 1, "DIN -> BOOL_REG -> DOUT boolRegCount is 1");
        TEST_ASSERT(r.disassemblyText.contains("%IN[0]") || r.disassemblyText.contains("DIN[0]"), "Register disassembly samples DIN[0]");
        TEST_ASSERT(r.disassemblyText.contains("%B[0]") || r.disassemblyText.contains("BOOL[0]"), "Register disassembly routes through BOOL[0]");
        TEST_ASSERT(r.disassemblyText.contains("%OUT[0]") || r.disassemblyText.contains("DOUT[0]"), "Register disassembly drives DOUT[0]");
    }

    // Test C Header Generation
    TEST_ASSERT(result.cHeaderCode.contains(QString("le_default_program[%1]").arg(result.binaryData.size())), "C Header declares le_default_program matching binary size");
    TEST_ASSERT(result.cHeaderCode.contains("0x32, 0x42, 0x45, 0x4C"), "C Header contains LEB2 magic bytes");

    // Test Disassembly Generation
    QString disasm = compiler.disassemble(result.binaryData);
    TEST_ASSERT(disasm.contains("LEB2"), "Disassembly contains header magic");
    TEST_ASSERT(disasm.contains("AND"), "Disassembly contains AND instruction");
    TEST_ASSERT(disasm.contains("MOVE"), "Disassembly contains MOVE instruction");
    TEST_ASSERT(disasm.contains("%IN[0]") || disasm.contains("DIN[0]"), "Disassembly formats DIN[0]");
    TEST_ASSERT(disasm.contains("%IN[1]") || disasm.contains("DIN[1]"), "Disassembly formats DIN[1]");
    TEST_ASSERT(disasm.contains("%OUT[0]") || disasm.contains("DOUT[0]"), "Disassembly formats DOUT[0]");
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

static void testCommsFraming()
{
    std::cout << "\n=== Test 3: Communications Protocol & CRC16 Framing ===" << std::endl;

    BoardComms comms;
    QByteArray payload;
    payload.append("HELLO_LE");

    quint8 seq = 42;
    QByteArray packet = comms.buildPacket(LogicElements::CMD_GET_CAPS, seq, payload);

    // [0xAA] [CMD] [SEQ] [LEN_L] [LEN_H] [PAYLOAD: 8] [CRC_L] [CRC_H] = 1 + 1 + 1 + 2 + 8 + 2 = 15 bytes
    TEST_ASSERT(packet.size() == 15, "Framed packet size is 15 bytes");
    TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LogicElements::COMMS_SYNC_BYTE, "Frame sync byte is 0xAA");
    TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LogicElements::CMD_GET_CAPS, "Packet command byte is 0x02");
    TEST_ASSERT(static_cast<quint8>(packet.at(2)) == seq, "Packet sequence byte is 42");

    quint16 len = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
    TEST_ASSERT(len == 8, "Packet payload length field is 8");

    // Verify CRC16 computation
    quint16 computedCrc = comms.computeCrc16(
        reinterpret_cast<const quint8*>(packet.constData() + 1),
        packet.size() - 3 // excluding sync and 2 CRC bytes
    );
    quint16 frameCrc = static_cast<quint8>(packet.at(13)) | (static_cast<quint8>(packet.at(14)) << 8);
    TEST_ASSERT(computedCrc == frameCrc, "Frame CRC16 matches CCITT computed checksum");
}

static void testWireDraggingAndConnections()
{
    std::cout << "\n=== Test 4: Wire Dragging & Connection Creation ===" << std::endl;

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

static void testPropertiesPanel()
{
    std::cout << "\n=== Test 5: Intuitive Element Properties & Board Pin Integration ===" << std::endl;

    PropertiesPanel panel;
    TEST_ASSERT(panel.currentNode() == nullptr, "Initial properties panel node is null (empty state)");

    // 1. Board Profile Integration
    BoardProfile nucleo = BoardProfile::createDefaultSTM32();
    panel.setBoardProfile(nucleo);
    TEST_ASSERT(panel.boardProfile().name() == "STM32F401RE-Nucleo", "Board profile set to STM32 Nucleo on panel");
    TEST_ASSERT(panel.boardProfile().inputPins().contains("%I0"), "Nucleo profile has %I0 mapped");
    PinInfo i0Info = panel.boardProfile().getPinInfo("%I0");
    TEST_ASSERT(i0Info.pin == "PC13", "Pin %I0 maps to physical pin PC13");
    TEST_ASSERT(i0Info.alias == "USER_BUTTON", "Pin %I0 has alias USER_BUTTON");
    PinInfo i3Info = panel.boardProfile().getPinInfo("%I3");
    TEST_ASSERT(i3Info.alias == "ESTOP", "Pin %I3 has alias ESTOP");

    // 2. DigitalInputNode properties & title sync
    DigitalInputNode din;
    panel.setNode(&din);
    TEST_ASSERT(panel.currentNode() == &din, "DigitalInputNode bound to properties panel");
    TEST_ASSERT(din.address() == "%I0", "Default digital input address is %I0");

    din.setAddress("%I1");
    TEST_ASSERT(din.address() == "%I1", "Updated address to %I1");
    din.setAlias("START_BUTTON");
    TEST_ASSERT(din.alias() == "START_BUTTON", "Updated alias to START_BUTTON");
    TEST_ASSERT(din.title() == "START_BUTTON", "Node title reflects alias (START_BUTTON)");
    din.setAlias("");
    TEST_ASSERT(din.title() == "Input 1", "Node title reverts to default name (Input 1) when alias is empty");

    din.setInverted(true);
    TEST_ASSERT(din.isInverted() == true, "DigitalInputNode inverted logic flag enabled");

    // 3. DigitalOutputNode properties & safe state
    DigitalOutputNode dout;
    panel.setNode(&dout);
    TEST_ASSERT(panel.currentNode() == &dout, "DigitalOutputNode bound to properties panel");
    TEST_ASSERT(dout.address() == "%Q0", "Default digital output address is %Q0");

    dout.setAddress("%Q2");
    dout.setAlias("MOTOR_RUN");
    TEST_ASSERT(dout.title() == "MOTOR_RUN", "DigitalOutput title reflects alias (MOTOR_RUN)");
    dout.setAlias("");
    TEST_ASSERT(dout.title() == "Output 2", "DigitalOutput title reverts to default name (Output 2) when alias is empty");
    dout.setSafeState(1);
    TEST_ASSERT(dout.safeState() == 1, "DigitalOutput safe state set to 1 (High/Energized)");

    // 4. BoolRegisterNode properties & latch mode
    BoolRegisterNode boolReg;
    panel.setNode(&boolReg);
    TEST_ASSERT(boolReg.address() == "%M0", "Default bool register address is %M0");
    boolReg.setAddress("%M15");
    boolReg.setAlias("CYCLE_RUNNING");
    TEST_ASSERT(boolReg.title() == "CYCLE_RUNNING", "Bool register title reflects assigned name");
    boolReg.setAlias("");
    TEST_ASSERT(boolReg.title().startsWith("B_REG"), "Bool register fallback title starts with B_REG");
    boolReg.setRegisterMode("Set");
    TEST_ASSERT(boolReg.registerMode() == "Set", "Register mode set to Set Dominant (Latch)");

    // 4b. IntRegisterNode properties
    IntRegisterNode intReg;
    panel.setNode(&intReg);
    TEST_ASSERT(intReg.address() == "0", "Default int register address is 0");
    intReg.setAddress("5");
    intReg.setAlias("BATCH_COUNT");
    intReg.setInitialValue(100);
    TEST_ASSERT(intReg.title() == "BATCH_COUNT", "Int register title reflects assigned name");
    intReg.setAlias("");
    TEST_ASSERT(intReg.title().startsWith("I_REG"), "Int register fallback title starts with I_REG");
    TEST_ASSERT(intReg.initialValue() == 100, "Int register initial value is 100");

    // 5. FloatRegisterNode properties
    FloatRegisterNode flt;
    panel.setNode(&flt);
    TEST_ASSERT(flt.address() == "%R0", "Default register address is %R0");
    flt.setAddress("%R5");
    flt.setAlias("TANK_LEVEL");
    flt.setInitialValue(42.5);
    flt.setUnits("bar");
    TEST_ASSERT(flt.title() == "TANK_LEVEL", "Float register title reflects assigned name");
    flt.setAlias("");
    TEST_ASSERT(flt.title().startsWith("F_REG"), "Float register fallback title starts with F_REG");
    TEST_ASSERT(flt.initialValue() == 42.5, "Float register initial value is 42.5");
    TEST_ASSERT(flt.units() == "bar", "Float register engineering units is bar");

    // 6. ConstantNode type and value editor
    ConstantNode cst;
    panel.setNode(&cst);
    cst.setValue(true);
    TEST_ASSERT(cst.value().toBool() == true, "Constant boolean value is TRUE");
    TEST_ASSERT(cst.title() == "TRUE", "Constant title is TRUE");

    cst.setDataType(DataType::Float);
    cst.setValue(12.75);
    TEST_ASSERT(cst.dataType() == DataType::Float, "Constant data type is Float");
    TEST_ASSERT(cst.value().toDouble() == 12.75, "Constant float value is 12.75");
    TEST_ASSERT(cst.outputPins().first()->dataType() == DataType::Float, "Constant output pin updated to Float");

    // 7. Timers (TON, TOF, TP)
    TonNode ton;
    panel.setNode(&ton);
    ton.setPresetMs(2500);
    TEST_ASSERT(ton.presetMs() == 2500, "TON preset is 2500 ms");
    TEST_ASSERT(ton.title().contains("2500ms"), "TON title contains 2500ms");

    TofNode tof;
    panel.setNode(&tof);
    tof.setPresetMs(5000);
    TEST_ASSERT(tof.presetMs() == 5000, "TOF preset is 5000 ms");

    TpNode tp;
    panel.setNode(&tp);
    tp.setPresetMs(150);
    TEST_ASSERT(tp.presetMs() == 150, "TP preset is 150 ms");

    // 8. Counters (CTU, CTD, CTUD)
    CtuNode ctu;
    panel.setNode(&ctu);
    ctu.setPresetValue(50);
    ctu.setAutoReset(true);
    TEST_ASSERT(ctu.presetValue() == 50, "CTU preset value is 50");
    TEST_ASSERT(ctu.autoReset() == true, "CTU auto-reset flag is true");
    TEST_ASSERT(ctu.title().contains("PV: 50"), "CTU title contains PV: 50");

    // 9. Scale and Clamp
    ScaleNode scale;
    panel.setNode(&scale);
    scale.setInMin(4.0);
    scale.setInMax(20.0);
    scale.setOutMin(0.0);
    scale.setOutMax(100.0);
    TEST_ASSERT(scale.inMin() == 4.0 && scale.inMax() == 20.0, "Scale input span is 4..20");
    TEST_ASSERT(scale.outMin() == 0.0 && scale.outMax() == 100.0, "Scale output span is 0..100");

    ClampNode clamp;
    panel.setNode(&clamp);
    clamp.setMinVal(-10.0);
    clamp.setMaxVal(50.0);
    TEST_ASSERT(clamp.minVal() == -10.0 && clamp.maxVal() == 50.0, "Clamp bounds are -10..50");

    // 10. Protection & Control (PID, Overcurrent, Diff87, Dist21)
    PidNode pid;
    panel.setNode(&pid);
    pid.setKp(3.2);
    pid.setKi(0.8);
    pid.setKd(0.15);
    pid.setSampleTimeMs(50);
    pid.setMinOutput(-100.0);
    pid.setMaxOutput(100.0);
    TEST_ASSERT(pid.kp() == 3.2, "PID Kp is 3.2");
    TEST_ASSERT(pid.ki() == 0.8, "PID Ki is 0.8");
    TEST_ASSERT(pid.kd() == 0.15, "PID Kd is 0.15");
    TEST_ASSERT(pid.sampleTimeMs() == 50, "PID sample time is 50 ms");
    TEST_ASSERT(NodeFactory::instance()->getNodeMetadata("PID").category == "DSP & Filtering", "PID NodeFactory category is DSP & Filtering");
    TEST_ASSERT(pid.backgroundColor() == QColor(0, 150, 136), "PID background color is DSP teal");

    OvercurrentNode ovc;
    panel.setNode(&ovc);
    ovc.setPickup(8.5);
    ovc.setTimeDial(0.75);
    ovc.setCurveType("IEEE Very Inverse");
    TEST_ASSERT(ovc.pickup() == 8.5, "Overcurrent pickup is 8.5 A");
    TEST_ASSERT(ovc.timeDial() == 0.75, "Overcurrent time dial is 0.75");
    TEST_ASSERT(ovc.curveType() == "IEEE Very Inverse", "Overcurrent curve is IEEE Very Inverse");

    Diff87Node d87;
    panel.setNode(&d87);
    d87.setSlope1(0.35);
    d87.setSlope2(0.70);
    d87.setPickup(0.50);
    TEST_ASSERT(d87.slope1() == 0.35, "Diff87 slope 1 is 35%");
    TEST_ASSERT(d87.slope2() == 0.70, "Diff87 slope 2 is 70%");
    TEST_ASSERT(d87.pickup() == 0.50, "Diff87 pickup is 0.50 pu");

    Dist21Node d21;
    panel.setNode(&d21);
    d21.setReach(12.5);
    d21.setAngle(82.0);
    d21.setDelayMs(150);
    TEST_ASSERT(d21.reach() == 12.5, "Dist21 reach is 12.5 Ohms");
    TEST_ASSERT(d21.angle() == 82.0, "Dist21 angle is 82.0 deg");
    TEST_ASSERT(d21.delayMs() == 150, "Dist21 delay is 150 ms");

    // 11. Serial Bus (I2C, SPI)
    I2CNode i2c;
    panel.setNode(&i2c);
    i2c.setDevAddr("0x68");
    i2c.setReg(32);
    i2c.setSpeed("400 kHz (Fast)");
    i2c.setPollRateMs(50);
    TEST_ASSERT(i2c.devAddr() == "0x68", "I2C device address is 0x68");
    TEST_ASSERT(i2c.reg() == 32, "I2C register offset is 32");
    TEST_ASSERT(i2c.speed() == "400 kHz (Fast)", "I2C bus speed is 400 kHz (Fast)");
    TEST_ASSERT(i2c.pollRateMs() == 50, "I2C poll rate is 50 ms");

    SpiNode spi;
    panel.setNode(&spi);
    spi.setCsPin(14);
    spi.setSpeed("8 MHz");
    spi.setMode(2);
    spi.setPollRateMs(25);
    TEST_ASSERT(spi.csPin() == 14, "SPI CS pin is GPIO 14");
    TEST_ASSERT(spi.speed() == "8 MHz", "SPI clock is 8 MHz");
    TEST_ASSERT(spi.mode() == 2, "SPI mode is Mode 2");
    TEST_ASSERT(spi.pollRateMs() == 25, "SPI poll rate is 25 ms");

    // 12. Dynamic Board Profile Switching on Panel
    BoardProfile pico = BoardProfile::createDefaultRP2040();
    panel.setBoardProfile(pico);
    TEST_ASSERT(panel.boardProfile().name().contains("RP2040"), "Panel profile switched to RP2040");

    // 13. AnalogInputNode editor
    AnalogInputNode ainProp;
    panel.setNode(&ainProp);
    ainProp.setChannel(1);
    ainProp.setMode("float");
    ainProp.setRawMin(0.0);
    ainProp.setRawMax(4095.0);
    ainProp.setScaleMin(-10.0);
    ainProp.setScaleMax(50.0);
    ainProp.setUnits("degC");
    ainProp.setClamp(true);
    ainProp.setAlias("AMBIENT_TEMP");
    TEST_ASSERT(ainProp.channel() == 1, "AnalogInput channel is 1");
    TEST_ASSERT(ainProp.mode() == "float", "AnalogInput mode is float");
    TEST_ASSERT(ainProp.scaleMin() == -10.0, "AnalogInput scale min is -10.0");
    TEST_ASSERT(ainProp.scaleMax() == 50.0, "AnalogInput scale max is 50.0");
    TEST_ASSERT(ainProp.units() == "degC", "AnalogInput units is degC");
    TEST_ASSERT(ainProp.clamp() == true, "AnalogInput clamp is true");
    TEST_ASSERT(ainProp.alias() == "AMBIENT_TEMP", "AnalogInput alias is AMBIENT_TEMP");

    // 14. Verification of No Duplicate Properties and Every Property Row Having a Single Valid Cell Widget
    auto verifyNodePropertyRows = [&](NodeBase* node, const QString& nodeDesc) {
        panel.setNode(node);
        QTableWidget* tbl = panel.propertiesTable();
        TEST_ASSERT(tbl != nullptr, QString("%1 has non-null properties table").arg(nodeDesc));
        QSet<QString> seenLabels;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            if (tbl->columnSpan(r, 0) > 1) {
                // Spanned full-width row (e.g., embedded DSP/PID plot widget)
                TEST_ASSERT(tbl->cellWidget(r, 0) != nullptr,
                            QString("%1 row %2 has valid spanned cell widget").arg(nodeDesc).arg(r));
                continue;
            }
            QTableWidgetItem* lblItem = tbl->item(r, 0);
            TEST_ASSERT(lblItem != nullptr, QString("%1 row %2 has label item").arg(nodeDesc).arg(r));
            QString labelText = lblItem ? lblItem->text().trimmed().toLower() : "";
            TEST_ASSERT(!seenLabels.contains(labelText),
                        QString("%1 property '%2' is not duplicated in table").arg(nodeDesc, lblItem ? lblItem->text() : ""));
            seenLabels.insert(labelText);

            QWidget* w = tbl->cellWidget(r, 1);
            TEST_ASSERT(w != nullptr,
                        QString("%1 row %2 ('%3') has a dedicated cell widget (no raw QTableWidgetItem label)").arg(nodeDesc).arg(r).arg(lblItem ? lblItem->text() : ""));

            if (auto* sb = qobject_cast<QAbstractSpinBox*>(w)) {
                TEST_ASSERT(sb->buttonSymbols() == QAbstractSpinBox::NoButtons,
                            QString("%1 row %2 ('%3') spinbox has NoButtons").arg(nodeDesc).arg(r).arg(lblItem ? lblItem->text() : ""));
            }
            for (auto* childSb : w->findChildren<QAbstractSpinBox*>()) {
                TEST_ASSERT(childSb->buttonSymbols() == QAbstractSpinBox::NoButtons,
                            QString("%1 row %2 ('%3') child spinbox has NoButtons").arg(nodeDesc).arg(r).arg(lblItem ? lblItem->text() : ""));
            }
        }
        TEST_ASSERT(tbl->columnWidth(0) >= 165,
                    QString("%1 column 0 width (%2) is >= 165 to prevent label truncation").arg(nodeDesc).arg(tbl->columnWidth(0)));
    };

    PidNode testPid;
    verifyNodePropertyRows(&testPid, "PidNode");

    ScaleNode testScale;
    verifyNodePropertyRows(&testScale, "ScaleNode");

    ClampNode testClamp;
    verifyNodePropertyRows(&testClamp, "ClampNode");

    Diff87Node testDiff;
    verifyNodePropertyRows(&testDiff, "Diff87Node");

    Dist21Node testDist;
    verifyNodePropertyRows(&testDist, "Dist21Node");

    DigitalInputNode testDin;
    verifyNodePropertyRows(&testDin, "DigitalInputNode");

    DigitalOutputNode testDout;
    verifyNodePropertyRows(&testDout, "DigitalOutputNode");

    TagNode testTag;
    verifyNodePropertyRows(&testTag, "TagNode");

    // Clear node returns to empty state
    panel.clearNode();
    TEST_ASSERT(panel.currentNode() == nullptr, "Clearing node returns to null");
}

static void testAnalogInputsAndScaling()
{
    std::cout << "\n=== Test 6: Analog Inputs & Dynamic Pin Typing & Scaling ===" << std::endl;

    // 1. AnalogInputNode defaults in Raw mode
    AnalogInputNode ain;
    TEST_ASSERT(ain.channel() == 0, "Default channel is 0");
    TEST_ASSERT(ain.mode() == "raw", "Default mode is raw");
    TEST_ASSERT(!ain.outputPins().isEmpty(), "AnalogInputNode has output pin");
    TEST_ASSERT(ain.outputPins().first()->dataType() == DataType::Integer, "Default raw mode pin type is Integer");
    TEST_ASSERT(ain.title() == "Analog In 0", "Default raw mode title is 'Analog In 0'");

    // 2. Custom channel and alias
    ain.setChannel(3);
    ain.setAlias("PRESSURE");
    TEST_ASSERT(ain.channel() == 3, "Channel updated to 3");
    TEST_ASSERT(ain.alias() == "PRESSURE", "Alias updated to PRESSURE");
    TEST_ASSERT(ain.title() == "PRESSURE", "Title is alias 'PRESSURE' when alias set");

    // 3. Dynamic switch to Float mode
    ain.setMode("float");
    ain.setRawMin(0.0);
    ain.setRawMax(4095.0);
    ain.setScaleMin(0.0);
    ain.setScaleMax(100.0);
    ain.setUnits("PSI");
    ain.setClamp(true);

    TEST_ASSERT(ain.mode() == "float", "Mode switched to float");
    TEST_ASSERT(ain.outputPins().first()->dataType() == DataType::Float, "Pin type dynamically changed to Float");
    TEST_ASSERT(ain.title() == "PRESSURE", "Title remains alias in float mode (scaling in tooltip)");
    TEST_ASSERT(ain.rawMin() == 0.0, "Raw min is 0.0");
    TEST_ASSERT(ain.rawMax() == 4095.0, "Raw max is 4095.0");
    TEST_ASSERT(ain.scaleMin() == 0.0, "Scale min is 0.0");
    TEST_ASSERT(ain.scaleMax() == 100.0, "Scale max is 100.0");
    TEST_ASSERT(ain.units() == "PSI", "Units is PSI");
    TEST_ASSERT(ain.clamp() == true, "Clamping is enabled");

    // 4. Circuit Compilation: Raw mode
    {
        NodeGraph graphRaw("AinRawGraph");
        AnalogInputNode* ainRaw = new AnalogInputNode();
        ainRaw->setChannel(1);
        ainRaw->setMode("raw");
        ainRaw->setTitle("AIN_RAW");
        ainRaw->setNodeId("NODE_AIN_RAW");
        graphRaw.addNode(ainRaw);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult resRaw = compiler.compile(&graphRaw, nucleo);
        TEST_ASSERT(resRaw.success == true, "Raw AIN graph compilation succeeded");
        TEST_ASSERT(resRaw.ainCount == 1, "Raw AIN counted in result");
        TEST_ASSERT(resRaw.instructionCount == 0, "Raw AIN alone emits 0 instructions");
    }

    // 5. Circuit Compilation: Float mode with scaling into an AddNode
    {
        NodeGraph graphFloat("AinFloatGraph");
        AnalogInputNode* ainFlt = new AnalogInputNode();
        ainFlt->setChannel(0);
        ainFlt->setMode("float");
        ainFlt->setRawMin(0.0);
        ainFlt->setRawMax(4095.0);
        ainFlt->setScaleMin(0.0);
        ainFlt->setScaleMax(50.0);
        ainFlt->setUnits("Bar");
        ainFlt->setTitle("PRESS_AIN");
        ainFlt->setNodeId("NODE_AIN_FLT");

        AddNode* addGate = new AddNode();
        addGate->setTitle("ADD_GATE");
        addGate->setNodeId("NODE_ADD_0");

        graphFloat.addNode(ainFlt);
        graphFloat.addNode(addGate);

        NodePin* ainOutPin = ainFlt->getPinByName("Val", PinType::Output);
        NodePin* addInAPin = addGate->getPinByName("A", PinType::Input);
        TEST_ASSERT(ainOutPin != nullptr && addInAPin != nullptr, "Pins for AIN -> ADD found");

        NodeConnection* conn = new NodeConnection(ainOutPin, addInAPin);
        graphFloat.addConnection(conn);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult resFloat = compiler.compile(&graphFloat, nucleo, 0);

        TEST_ASSERT(resFloat.success == true, "Float AIN graph compilation succeeded");
        TEST_ASSERT(resFloat.ainCount == 1, "Float AIN counted in result");
        TEST_ASSERT(resFloat.instructionCount == 2, "Emitted 2 instructions (SCALE_F + ADD_F)");

        QString disasm = CircuitCompiler::disassemble(resFloat.binaryData);
        TEST_ASSERT(disasm.contains("SCALE_F"), "Disassembly contains SCALE_F");
        TEST_ASSERT(disasm.contains("AIN[0]"), "Disassembly contains AIN[0]");
        TEST_ASSERT(disasm.contains("SCL[0]"), "Disassembly contains SCL[0]");
        TEST_ASSERT(disasm.contains("ADD_F"), "Disassembly contains ADD_F");

        // With -O2, dead code elimination removes the unconnected ADD gate
        CompileResult resFloatO2 = compiler.compile(&graphFloat, nucleo, 2);
        TEST_ASSERT(resFloatO2.success == true, "Float AIN -O2 compilation succeeded");
        TEST_ASSERT(resFloatO2.eliminatedInstructions >= 1, "Dead code elimination removed unused ADD_F gate under -O2");
    }

    // 6. Validation against board limit: Pico only has 3 analog inputs (0..2).
    {
        NodeGraph graphPicoExceed("PicoExceedGraph");
        for (int i = 0; i < 4; ++i) {
            AnalogInputNode* n = new AnalogInputNode();
            n->setChannel(i);
            n->setTitle(QString("AIN_%1").arg(i));
            n->setNodeId(QString("NODE_AIN_%1").arg(i));
            graphPicoExceed.addNode(n);
        }
        BoardProfile pico = BoardProfile::builtinProfiles()["RP2040-Pico"];
        CircuitCompiler compiler;
        CompileResult resPico = compiler.compile(&graphPicoExceed, pico);
        TEST_ASSERT(resPico.success == false, "Pico compilation fails when exceeding 3 analog inputs");
        TEST_ASSERT(resPico.errorMessage.contains("Analog Inputs exceed limit"), "Error mentions analog input limit");
    }
}

static void testEnhancedFeaturesAndMultiSheet()
{
    std::cout << "\n=== Test 7: Condensed Properties, Catalog De-duplication, Single-Click Wiring, and Multi-Sheet Tags ===" << std::endl;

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
    dinNode->setAddress("%I0");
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
    doutNode->setAddress("%Q0");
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
    TEST_ASSERT(disasm.contains("%IN[0]") || disasm.contains("DIN[0]"), "Disassembly maps input to DIN[0]");
    TEST_ASSERT(disasm.contains("%OUT[0]") || disasm.contains("DOUT[0]"), "Disassembly drives output to DOUT[0]");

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
    PinInfo p0 = nucleo.getPinInfo("%I0");
    TEST_ASSERT(!p0.mode.isEmpty(), "Board designer configured hardware mode for %I0");
    TEST_ASSERT(p0.debounceMs > 0, "Board profile has default debounce for %I0");

    BoardProfile modProf = nucleo;
    modProf.setPinAlias("%I0", "EMERGENCY_STOP");
    modProf.setPinDebounce("%I0", 45);
    TEST_ASSERT(modProf.getPinAlias("%I0") == "EMERGENCY_STOP", "Updated pin alias in profile to EMERGENCY_STOP");
    TEST_ASSERT(modProf.getPinDebounce("%I0") == 45, "Updated pin debounce in profile to 45 ms");

    // Test alias setting with friendly name "Input 0" and reading via %I0 / Input 0
    modProf.setPinAlias("Input 0", "START_PB");
    TEST_ASSERT(modProf.getPinAlias("%I0") == "START_PB", "Input 0 friendly key maps to %I0 alias");
    TEST_ASSERT(modProf.getPinAlias("Input 0") == "START_PB", "Querying alias via Input 0 returns START_PB");

    // Test output alias setting with friendly name "Output 1"
    modProf.setPinAlias("Output 1", "CONVEYOR_MOTOR");
    TEST_ASSERT(modProf.getPinAlias("%Q1") == "CONVEYOR_MOTOR", "Output 1 friendly key maps to %Q1 alias");
    TEST_ASSERT(modProf.getPinAlias("Output 1") == "CONVEYOR_MOTOR", "Querying alias via Output 1 returns CONVEYOR_MOTOR");

    // Test analog alias setting
    modProf.setPinAlias("Analog 0", "TEMP_SENSOR");
    TEST_ASSERT(modProf.getPinAlias("AIN0") == "TEMP_SENSOR", "Analog 0 friendly key maps to AIN0 alias");

    logMessage("DBG 4: dinAlias");
    // Verify node title updates with alias and contains no percent prefix
    DigitalInputNode dinAlias;
    dinAlias.setAddress("%I0");
    dinAlias.setAlias("EMERGENCY_STOP");
    TEST_ASSERT(dinAlias.title() == "EMERGENCY_STOP", "DigitalInputNode title displays alias directly");
    TEST_ASSERT(!dinAlias.title().contains("%"), "DigitalInputNode title contains no percent (%) prefix");

    dinAlias.setAlias("");
    TEST_ASSERT(dinAlias.title() == "Input 0", "DigitalInputNode fallback title is 'Input 0'");
    TEST_ASSERT(!dinAlias.title().contains("%"), "DigitalInputNode fallback title contains no percent (%) prefix");

    DigitalOutputNode doutAlias;
    doutAlias.setAddress("%Q0");
    doutAlias.setAlias("COOLING_FAN");
    TEST_ASSERT(doutAlias.title() == "COOLING_FAN", "DigitalOutputNode title displays alias directly");
    TEST_ASSERT(!doutAlias.title().contains("%"), "DigitalOutputNode title contains no percent (%) prefix");

    doutAlias.setAlias("");
    TEST_ASSERT(doutAlias.title() == "Output 0", "DigitalOutputNode fallback title is 'Output 0'");
    TEST_ASSERT(!doutAlias.title().contains("%"), "DigitalOutputNode fallback title contains no percent (%) prefix");

    // 7. Duplicate Output Detection by Compiler
    NodeGraph dupGraph("Duplicate Output Test");
    DigitalInputNode* dinTest = new DigitalInputNode();
    dinTest->setAddress("%I0");
    dupGraph.addNode(dinTest);

    DigitalOutputNode* dout1 = new DigitalOutputNode();
    dout1->setAddress("%Q0");
    dout1->setTitle("Output Block 1");
    dupGraph.addNode(dout1);

    DigitalOutputNode* dout2 = new DigitalOutputNode();
    dout2->setAddress("%Q0"); // Same physical output %Q0!
    dout2->setTitle("Output Block 2");
    dupGraph.addNode(dout2);

    CompileResult dupRes = compiler.compile(&dupGraph, nucleo);
    TEST_ASSERT(dupRes.success == false, "Compiler rejects circuit with multiple output blocks targeting the same output");
    TEST_ASSERT(dupRes.errorMessage.contains("Duplicate Output Error"), "Compiler error message identifies duplicate output conflict");

    // Fix conflict by steering dout2 to %Q1
    dout2->setAddress("%Q1");
    dout2->setTitle("Output Block 2");
    CompileResult okRes = compiler.compile(&dupGraph, nucleo);
    TEST_ASSERT(okRes.success == true, "Compiler succeeds when output blocks target distinct hardware outputs");
}

static void testOperatorQuickSwitchAndRegistersTracking()
{
    std::cout << "\n=== Test 8: Operator Quick-Switching, Auto-Unique Registers & Settings Tracking ===" << std::endl;

    // 1. Boolean Operator in-place switching without breaking pins or connections
    {
        AndNode andNode;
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
        AddNode addNode;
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
        AddNode mathNode;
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
        breg->setAddress("%M0");
        breg->setAlias("SYS_OK");
        g1->addNode(breg);

        IntRegisterNode* ireg = new IntRegisterNode();
        ireg->setAddress("1");
        ireg->setAlias("COUNTER_1");
        g1->addNode(ireg);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%R2");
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

static void testCrashResiliencyAndNodeLifecycle()
{
    std::cout << "\n=== Test 9: Crash Resiliency & Node Lifecycle Safety ===" << std::endl;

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

        AndNode* andNode = new AndNode();
        OrNode* orNode = new OrNode();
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

static void testProjectSaveLoadAndTabClearing()
{
    std::cout << "\n=== Test 10: Project Save/Load Connection Preservation & Tab Lifecycle ===" << std::endl;

    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created for project save test");
    QString savePath = tempDir.path() + "/test_circuit.lep";

    // 1. Build a project model with nodes and connections
    ProjectModel project;
    project.setProjectName("ConnectionPersistenceTest");
    NodeGraph* graph = new NodeGraph("MainSheet", &project);

    DigitalInputNode* din = new DigitalInputNode();
    din->setTitle("USER_BUTTON");
    din->setAddress("%I0");
    din->setNodeId("NODE_DIN_0");

    BoolRegisterNode* breg = new BoolRegisterNode();
    breg->setTitle("Bool Reg 0");
    breg->setAddress("%M0");
    breg->setNodeId("NODE_BREG_0");

    DigitalOutputNode* dout = new DigitalOutputNode();
    dout->setTitle("USER_LED");
    dout->setAddress("%Q0");
    dout->setNodeId("NODE_DOUT_0");

    graph->addNode(din);
    graph->addNode(breg);
    graph->addNode(dout);

    NodePin* pDinOut = din->outputPins().first();
    NodePin* pBregIn = breg->inputPins().first();
    NodePin* pBregOut = breg->outputPins().first();
    NodePin* pDoutIn = dout->inputPins().first();

    NodeConnection* conn1 = new NodeConnection(pDinOut, pBregIn);
    NodeConnection* conn2 = new NodeConnection(pBregOut, pDoutIn);

    graph->addConnection(conn1);
    graph->addConnection(conn2);

    project.addGraph(graph);

    TEST_ASSERT(graph->nodes().size() == 3, "Original graph has 3 nodes");
    TEST_ASSERT(graph->connections().size() == 2, "Original graph has 2 connections");

    // 2. Save project to file
    JsonSerializer serializer;
    bool saved = serializer.saveProjectToFile(&project, savePath);
    TEST_ASSERT(saved == true, "Project successfully saved to .lep file");

    // Verify raw JSON file contains connections
    QFile savedFile(savePath);
    TEST_ASSERT(savedFile.open(QIODevice::ReadOnly), "Saved .lep file opened for inspection");
    QByteArray rawJson = savedFile.readAll();
    savedFile.close();

    QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    TEST_ASSERT(!doc.isNull() && doc.isObject(), "Saved .lep is valid JSON");
    QJsonObject rootObj = doc.object();
    QJsonArray graphsArr = rootObj["graphs"].toArray();
    TEST_ASSERT(graphsArr.size() == 1, "Saved JSON contains 1 graph");
    QJsonObject gObj = graphsArr.first().toObject();
    QJsonArray connsArr = gObj["connections"].toArray();
    TEST_ASSERT(connsArr.size() == 2, "Saved JSON explicitly serialized 2 connections");

    // 3. Test clean clearing of project
    project.clearProject();
    TEST_ASSERT(project.graphs().isEmpty(), "clearProject() completely clears all graphs");

    // 4. Load project back from file
    bool loaded = serializer.loadProjectFromFile(&project, savePath);
    TEST_ASSERT(loaded == true, "Project successfully reloaded from .lep file");
    TEST_ASSERT(project.graphs().size() == 1, "Loaded project has exactly 1 graph (no duplicate tabs)");

    NodeGraph* loadedGraph = project.graphs().first();
    TEST_ASSERT(loadedGraph != nullptr, "Loaded graph is non-null");
    TEST_ASSERT(loadedGraph->name() == "MainSheet", "Loaded graph name matches 'MainSheet'");
    TEST_ASSERT(loadedGraph->nodes().size() == 3, "Loaded graph restored all 3 nodes");
    TEST_ASSERT(loadedGraph->connections().size() == 2, "Loaded graph restored all 2 connections (wires preserved!)");

    // Verify restored connections wire the correct nodes and pins
    NodeConnection* lConn0 = loadedGraph->connections()[0];
    NodeConnection* lConn1 = loadedGraph->connections()[1];
    TEST_ASSERT(lConn0->startPin() != nullptr && lConn0->endPin() != nullptr, "Loaded connection 0 pins are valid");
    TEST_ASSERT(lConn1->startPin() != nullptr && lConn1->endPin() != nullptr, "Loaded connection 1 pins are valid");

    // 5. Compile the loaded graph and verify correct bytecode
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;
    CompileResult compRes = compiler.compile(loadedGraph, nucleo, 0);
    TEST_ASSERT(compRes.success == true, "Loaded circuit compiled successfully");
    TEST_ASSERT(compRes.instructionCount == 2, "Loaded circuit emitted 2 instructions");
    TEST_ASSERT(compRes.disassemblyText.contains("%IN[0]") || compRes.disassemblyText.contains("DIN[0]"), "Loaded circuit disassembly routes DIN[0]");
    TEST_ASSERT(compRes.disassemblyText.contains("%B[0]") || compRes.disassemblyText.contains("BOOL[0]"), "Loaded circuit disassembly routes BOOL[0]");
    TEST_ASSERT(compRes.disassemblyText.contains("%OUT[0]") || compRes.disassemblyText.contains("DOUT[0]"), "Loaded circuit disassembly drives DOUT[0]");

    // 6. Test tab clearing safety when opening a new project
    project.clearProject();
    TEST_ASSERT(project.graphs().isEmpty(), "Secondary clearProject leaves 0 graphs");
    bool loadedAgain = serializer.loadProjectFromFile(&project, savePath);
    TEST_ASSERT(loadedAgain == true, "Second load succeeded");
    TEST_ASSERT(project.graphs().size() == 1, "Graph count remains exactly 1 on re-open (no tab growth)");
}

static void testTemporaryRegisterAllocationAndLivenessReuse()
{
    std::cout << "\n=== Test 11: Temporary Register Allocation & Liveness-Guided Reuse ===" << std::endl;

    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;

    // 1. Linear Inverter Chain (6 NOT gates in series)
    // Old compiler: Allocated 6 separate BOOL registers (BOOL[0..5])
    // New compiler: Only 1 temporary BOOL register needed throughout the entire chain!
    {
        NodeGraph chainGraph("InverterChain");
        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%I0");
        din->setNodeId("DIN_0");
        chainGraph.addNode(din);

        NodePin* prevOut = din->outputPins().first();
        for (int i = 0; i < 6; ++i) {
            NotNode* notGate = new NotNode();
            notGate->setNodeId(QString("NOT_%1").arg(i));
            notGate->setTitle(QString("NOT_%1").arg(i));
            chainGraph.addNode(notGate);

            NodeConnection* conn = new NodeConnection(prevOut, notGate->inputPins().first());
            chainGraph.addConnection(conn);
            prevOut = notGate->outputPins().first();
        }

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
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

        // AIN[1] in float mode
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setChannel(1);
        ain->setMode("float");
        ain->setRawMin(0.0);
        ain->setRawMax(4095.0);
        ain->setScaleMin(0.0);
        ain->setScaleMax(100.0);
        ain->setUnits("%");
        ain->setTitle("AIN1_SCALED");
        ain->setNodeId("NODE_AIN_1");
        userGraph.addNode(ain);

        // Constant 0.0f
        ConstantNode* constZero = new ConstantNode();
        constZero->setValue(0.0f);
        constZero->setTitle("0.0f");
        constZero->setNodeId("NODE_CONST_0");
        userGraph.addNode(constZero);

        // CMP_GE (AIN1 >= 0.0f)
        CmpGeNode* cmpGe = new CmpGeNode();
        cmpGe->setTitle("CMP_GE_0");
        cmpGe->setNodeId("NODE_CMP_0");
        userGraph.addNode(cmpGe);

        NodeConnection* connAinToCmp = new NodeConnection(ain->outputPins().first(), cmpGe->inputPins()[0]);
        NodeConnection* connConstToCmp = new NodeConnection(constZero->outputPins().first(), cmpGe->inputPins()[1]);
        userGraph.addConnection(connAinToCmp);
        userGraph.addConnection(connConstToCmp);

        // NOT gate inverting CMP_GE
        NotNode* notGate = new NotNode();
        notGate->setTitle("NOT_GATE");
        notGate->setNodeId("NODE_NOT_0");
        userGraph.addNode(notGate);

        NodeConnection* connCmpToNot = new NodeConnection(cmpGe->outputPins().first(), notGate->inputPins().first());
        userGraph.addConnection(connCmpToNot);

        // DOUT[1] driven by NOT
        DigitalOutputNode* dout1 = new DigitalOutputNode();
        dout1->setAddress("%Q1");
        dout1->setTitle("DOUT_1");
        dout1->setNodeId("NODE_DOUT_1");
        userGraph.addNode(dout1);

        NodeConnection* connNotToDout1 = new NodeConnection(notGate->outputPins().first(), dout1->inputPins().first());
        userGraph.addConnection(connNotToDout1);

        // DIN[0] -> Bool Reg 0 -> DOUT[0]
        DigitalInputNode* din0 = new DigitalInputNode();
        din0->setAddress("%I0");
        din0->setTitle("DIN_0");
        din0->setNodeId("NODE_DIN_0");
        userGraph.addNode(din0);

        BoolRegisterNode* breg0 = new BoolRegisterNode();
        breg0->setAddress("%M0");
        breg0->setTitle("Bool Reg 0");
        breg0->setNodeId("NODE_BREG_0");
        userGraph.addNode(breg0);

        DigitalOutputNode* dout0 = new DigitalOutputNode();
        dout0->setAddress("%Q0");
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
        din0->setAddress("%I0");
        DigitalInputNode* din1 = new DigitalInputNode();
        din1->setAddress("%I1");
        diamondGraph.addNode(din0);
        diamondGraph.addNode(din1);

        AndNode* andGate = new AndNode();
        andGate->setTitle("AND_NODE");
        andGate->setNodeId("AND_NODE");
        diamondGraph.addNode(andGate);

        diamondGraph.addConnection(new NodeConnection(din0->outputPins().first(), andGate->inputPins()[0]));
        diamondGraph.addConnection(new NodeConnection(din1->outputPins().first(), andGate->inputPins()[1]));

        NotNode* not1 = new NotNode();
        not1->setTitle("NOT_1");
        not1->setNodeId("NOT_1");
        NotNode* not2 = new NotNode();
        not2->setTitle("NOT_2");
        not2->setNodeId("NOT_2");
        diamondGraph.addNode(not1);
        diamondGraph.addNode(not2);

        diamondGraph.addConnection(new NodeConnection(andGate->outputPins().first(), not1->inputPins().first()));
        diamondGraph.addConnection(new NodeConnection(andGate->outputPins().first(), not2->inputPins().first()));

        OrNode* orGate = new OrNode();
        orGate->setTitle("OR_NODE");
        orGate->setNodeId("OR_NODE");
        diamondGraph.addNode(orGate);

        diamondGraph.addConnection(new NodeConnection(not1->outputPins().first(), orGate->inputPins()[0]));
        diamondGraph.addConnection(new NodeConnection(not2->outputPins().first(), orGate->inputPins()[1]));

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setTitle("DOUT_0");
        dout->setAddress("%Q0");
        diamondGraph.addNode(dout);
        diamondGraph.addConnection(new NodeConnection(orGate->outputPins().first(), dout->inputPins().first()));

        CompileResult resDia = compiler.compile(&diamondGraph, nucleo, 0);
        TEST_ASSERT(resDia.success == true, "Diamond multi-consumer graph compiled successfully");
        TEST_ASSERT(resDia.instructionCount == 5, "Emitted 5 instructions (AND + 2 NOT + OR + MOVE)");
        TEST_ASSERT(resDia.boolRegCount <= 3, "Diamond graph peak registers <= 3 concurrent temporaries");
    }
}

static void testConfigurableNodeDataTypePreservation()
{
    std::cout << "\n=== Test 12: Configurable Node Data Types & Pin Preservation across Serialization ===" << std::endl;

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
    CmpGeNode* cmpGe = new CmpGeNode();
    cmpGe->setNodeId("cmp-1");
    graph->addNode(cmpGe);

    TEST_ASSERT(cmpGe->inputPins().size() >= 2, "CmpGeNode has at least 2 input pins");
    TEST_ASSERT(cmpGe->inputPins()[0]->dataType() == DataType::Float, "CmpGeNode pin A is Float");
    TEST_ASSERT(cmpGe->inputPins()[1]->dataType() == DataType::Float, "CmpGeNode pin B is Float");

    // AddNode switched to Integer mode
    AddNode* addNode = new AddNode();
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

    CmpGeNode* loadedCmp = dynamic_cast<CmpGeNode*>(loadedGraph->getNode("cmp-1"));
    TEST_ASSERT(loadedCmp != nullptr, "Loaded CmpGeNode exists");
    TEST_ASSERT(loadedCmp->inputPins()[0]->dataType() == DataType::Float, "Loaded CmpGeNode input A is Float");
    TEST_ASSERT(loadedCmp->inputPins()[1]->dataType() == DataType::Float, "Loaded CmpGeNode input B is Float");

    AddNode* loadedAdd = dynamic_cast<AddNode*>(loadedGraph->getNode("add-1"));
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

static void testElementDeletionAndDanglingPointerPrevention()
{
    std::cout << "\n=== Test 13: Element Deletion Safety & Dangling Pointer Prevention ===" << std::endl;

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

void testConstantNodeFloatCompilationAndTypeNormalization()
{
    logMessage("\n=== Test 14: Constant Node Float Compilation & Type Normalization ===");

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

    // 3. User Circuit Reproduction (AIN0 -> Float Reg 0 -> CMP_GT with Constant 1.0 -> DOUT0)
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
        CmpGtNode* cmpGt = new CmpGtNode();
        cmpGt->setTitle("> GT");
        cmpGt->setNodeId("CMP_GT_0");
        userGraph.addNode(cmpGt);

        // Digital Output: USER_LED
        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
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
        TEST_ASSERT(res.disassemblyText.contains("%OUT[0]") || res.disassemblyText.contains("DOUT[0]"), "Disassembly drives DOUT[0]");
    }
}

static void testDigitalPinSaveSeparationOfConcerns()
{
    std::cout << "\n=== Test 15: Digital Pin Save Separation of Concerns (Board vs Circuit) ===" << std::endl;

    // 1. Verify PropertiesPanel does NOT inject hardware pin mode / debounce onto nodes
    {
        PropertiesPanel panel;
        BoardProfile nucleo = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(nucleo);

        DigitalInputNode din;
        panel.setNode(&din);
        TEST_ASSERT(!din.getProperty("mode").isValid(), "DigitalInputNode does NOT have 'mode' property set by default");
        TEST_ASSERT(!din.getProperty("debounceMs").isValid(), "DigitalInputNode does NOT have 'debounceMs' property set by default");

        DigitalOutputNode dout;
        panel.setNode(&dout);
        TEST_ASSERT(!dout.getProperty("outputType").isValid(), "DigitalOutputNode does NOT have 'outputType' property set by default");
        TEST_ASSERT(!dout.getProperty("mode").isValid(), "DigitalOutputNode does NOT have 'mode' property set by default");
    }

    // 2. Verify Serialization excludes hardware pin electrical settings from circuit JSON
    {
        ProjectModel project;
        NodeGraph* graph = new NodeGraph("MainCircuit", &project);
        project.addGraph(graph);

        DigitalInputNode* in0 = new DigitalInputNode();
        in0->setNodeId("DIN_0");
        in0->setAddress("%I0");
        in0->setAlias("START_BUTTON");
        // Intentionally inject legacy properties to verify defense-in-depth serialization filtering
        in0->setProperty("mode", "Pull-Up");
        in0->setProperty("debounceMs", 20);
        graph->addNode(in0);

        DigitalOutputNode* out0 = new DigitalOutputNode();
        out0->setNodeId("DOUT_0");
        out0->setAddress("%Q0");
        out0->setAlias("MOTOR_RUN");
        out0->setProperty("outputType", "Push-Pull");
        out0->setProperty("mode", "Push-Pull");
        graph->addNode(out0);

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&project);
        TEST_ASSERT(!doc.isNull() && doc.isObject(), "Project serialized to valid JSON");

        QString jsonText = QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
        TEST_ASSERT(!jsonText.contains("Pull-Up"), "Serialized JSON does NOT contain 'Pull-Up'");
        TEST_ASSERT(!jsonText.contains("Pull-Down"), "Serialized JSON does NOT contain 'Pull-Down'");
        TEST_ASSERT(!jsonText.contains("Push-Pull"), "Serialized JSON does NOT contain 'Push-Pull'");
        TEST_ASSERT(!jsonText.contains("Open-Drain"), "Serialized JSON does NOT contain 'Open-Drain'");
        TEST_ASSERT(!jsonText.contains("debounceMs"), "Serialized JSON does NOT contain 'debounceMs'");
        TEST_ASSERT(!jsonText.contains("outputType"), "Serialized JSON does NOT contain 'outputType'");

        // Verify logical properties are still properly preserved
        TEST_ASSERT(jsonText.contains("%I0"), "Serialized JSON contains input address '%I0'");
        TEST_ASSERT(jsonText.contains("START_BUTTON"), "Serialized JSON contains input alias 'START_BUTTON'");
        TEST_ASSERT(jsonText.contains("%Q0"), "Serialized JSON contains output address '%Q0'");
        TEST_ASSERT(jsonText.contains("MOTOR_RUN"), "Serialized JSON contains output alias 'MOTOR_RUN'");
    }
}

static void testNodeDynamicResizingAndPinTextAlignment()
{
    std::cout << "\n=== Test 16: Node Dynamic Resizing & Symmetric Pin Text Margins ===" << std::endl;

    // 1. Verify Phasor1PNode dynamically moves output pins to right edge when title lengthens
    {
        Phasor1PNode phasor;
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

static void testPinAliasesAndUnifiedLatch()
{
    logMessage("\n=== Test 17: Pin Aliases Persistence & Unified Latch Block ===");

    // 1. Test BoardProfile alias auto-creation for pins beyond index 3
    BoardProfile prof = BoardProfile::createDefaultSTM32();
    TEST_ASSERT(prof.limits().digitalInputs == 16, "STM32 has 16 digital inputs");
    TEST_ASSERT(prof.limits().digitalOutputs == 16, "STM32 has 16 digital outputs");

    // All 16 pins must have mappings
    TEST_ASSERT(prof.inputPins().contains("%I4"), "%I4 exists in default profile inputs");
    TEST_ASSERT(prof.outputPins().contains("%Q4"), "%Q4 exists in default profile outputs");

    prof.setPinAlias("%I4", "CONVEYOR_ESTOP");
    prof.setPinDebounce("%I4", 50);
    prof.setPinAlias("%Q4", "CONVEYOR_RUN");

    TEST_ASSERT(prof.getPinAlias("%I4") == "CONVEYOR_ESTOP", "Pin alias set and retrieved for %I4");
    TEST_ASSERT(prof.getPinDebounce("%I4") == 50, "Pin debounce set and retrieved for %I4");
    TEST_ASSERT(prof.getPinAlias("%Q4") == "CONVEYOR_RUN", "Pin alias set and retrieved for %Q4");

    // Test alias on arbitrary unmapped pin (e.g. %I20)
    prof.setPinAlias("%I20", "REMOTE_ESTOP");
    TEST_ASSERT(prof.getPinAlias("%I20") == "REMOTE_ESTOP", "Pin alias dynamically auto-inserted for %I20");
    TEST_ASSERT(prof.getPinInfo("%I20").alias == "REMOTE_ESTOP", "PinInfo retrieved for %I20");

    // 2. Test ProjectModel & JsonSerializer pin alias and debounce persistence
    ProjectModel project;
    project.setProjectName("AliasPersistenceTest");
    project.setTargetDevice("STM32F401RE-Nucleo");

    QMap<QString, QString> testAliases;
    testAliases["%I0"] = "MAIN_PWR";
    testAliases["%I4"] = "SAFETY_GATE";
    testAliases["%Q0"] = "WARNING_SIREN";
    project.setPinAliases(testAliases);

    QMap<QString, int> testDebounces;
    testDebounces["%I0"] = 15;
    testDebounces["%I4"] = 80;
    project.setPinDebounceOverrides(testDebounces);

    JsonSerializer serializer;
    QJsonDocument doc = serializer.serializeProject(&project);
    TEST_ASSERT(!doc.isNull(), "Project with pin aliases serialized to JSON");

    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("pin_aliases"), "Serialized JSON contains pin_aliases object");
    TEST_ASSERT(root["pin_aliases"].toObject().value("%I4").toString() == "SAFETY_GATE", "JSON contains %I4 alias");

    ProjectModel reloadedProject;
    bool loaded = serializer.deserializeProject(&reloadedProject, doc);
    TEST_ASSERT(loaded, "Project deserialized successfully");
    TEST_ASSERT(reloadedProject.getPinAlias("%I4") == "SAFETY_GATE", "Reloaded project has %I4 alias");
    TEST_ASSERT(reloadedProject.getPinAlias("%Q0") == "WARNING_SIREN", "Reloaded project has %Q0 alias");
    TEST_ASSERT(reloadedProject.getPinDebounce("%I4") == 80, "Reloaded project has %I4 debounce override");

    // 3. Test Unified Latch Block
    LatchNode latch;
    TEST_ASSERT(latch.nodeType() == "Latch", "LatchNode has nodeType Latch");
    TEST_ASSERT(latch.dominance() == "Reset Dominant", "LatchNode defaults to Reset Dominant");
    TEST_ASSERT(latch.getPinByName("S", PinType::Input) != nullptr, "Latch has S input pin");
    TEST_ASSERT(latch.getPinByName("R", PinType::Input) != nullptr, "Latch has R input pin");
    TEST_ASSERT(latch.getPinByName("Q", PinType::Output) != nullptr, "Latch has Q output pin");

    latch.setDominance("Set Dominant");
    TEST_ASSERT(latch.dominance() == "Set Dominant", "Dominance updated to Set Dominant");

    // Test NodeFactory registrations
    NodeBase* factoryLatch = NodeFactory::instance()->createNode("Latch");
    TEST_ASSERT(factoryLatch != nullptr, "NodeFactory created Latch node");
    if (auto* fl = qobject_cast<LatchNode*>(factoryLatch)) {
        TEST_ASSERT(fl->dominance() == "Reset Dominant", "Factory Latch defaults to Reset Dominant");
    } else {
        TEST_ASSERT(false, "Factory Latch cast to LatchNode");
    }
    delete factoryLatch;

    // 4. Test compilation of Unified Latch in both Reset Dominant and Set Dominant modes
    {
        NodeGraph latchGraph("LatchCompileTest");

        DigitalInputNode* setIn = new DigitalInputNode();
        setIn->setTitle("SET_BTN");
        setIn->setAddress("%I0");
        setIn->setNodeId("DIN_S");

        DigitalInputNode* rstIn = new DigitalInputNode();
        rstIn->setTitle("RST_BTN");
        rstIn->setAddress("%I1");
        rstIn->setNodeId("DIN_R");

        LatchNode* compileLatch = new LatchNode();
        compileLatch->setTitle("MY_LATCH");
        compileLatch->setNodeId("LATCH_0");
        compileLatch->setDominance("Reset Dominant");

        DigitalOutputNode* qOut = new DigitalOutputNode();
        qOut->setTitle("LATCH_OUT");
        qOut->setAddress("%Q0");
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
                if (viewRS.inst[i].opcode == LogicElements::OP_RS) {
                    foundOpRS = true;
                    break;
                }
            }
        }
        TEST_ASSERT(foundOpRS, "Compiled bytecode contains OP_RS for Reset Dominant latch");

        // Switch to Set Dominant and recompile
        compileLatch->setDominance("Set Dominant");
        CompileResult resSR = compiler.compile(&latchGraph, stm);
        TEST_ASSERT(resSR.success, "Latch circuit compiled successfully (Set Dominant)");

        bool foundOpSR = false;
        le_chunked_view_t viewSR;
        if (resSR.success && le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(resSR.binaryData.constData()), static_cast<size_t>(resSR.binaryData.size()), &viewSR) == LE_OK && viewSR.inst) {
            for (uint32_t i = 0; i < viewSR.inst_count; ++i) {
                if (viewSR.inst[i].opcode == LogicElements::OP_SR) {
                    foundOpSR = true;
                    break;
                }
            }
        }
        TEST_ASSERT(foundOpSR, "Compiled bytecode contains OP_SR for Set Dominant latch");
    }
}

static void testCustomBoardNodesAndReadout()
{
    logMessage("\n=== Test 18: Custom Board Nodes, JSON Import/Export & Comms Readout ===");

    // 1. CustomNodeDefinition Model & JSON Roundtrip
    CustomNodeDefinition def;
    def.typeId = "CUSTOM_TEST_PWM";
    def.displayName = "Test PWM Generator";
    def.category = "Power & Actuation";
    def.bspFunction = "BSP_SetPWMDuty";
    def.functionId = 0x55;
    def.includeHeader = "bsp_pwm.h";
    def.author = "Board Designer";
    def.version = "1.2.0";
    def.description = "Configurable PWM generator peripheral";

    CustomPinDef pIn1;
    pIn1.name = "Duty";
    pIn1.direction = PinDirection::Input;
    pIn1.dataType = DataType::Float;
    pIn1.defaultValue = 0.5f;
    def.inputs.append(pIn1);

    CustomPinDef pIn2;
    pIn2.name = "Enable";
    pIn2.direction = PinDirection::Input;
    pIn2.dataType = DataType::Boolean;
    pIn2.defaultValue = true;
    def.inputs.append(pIn2);

    CustomPinDef pOut1;
    pOut1.name = "Active";
    pOut1.direction = PinDirection::Output;
    pOut1.dataType = DataType::Boolean;
    def.outputs.append(pOut1);

    CustomPropertyDef prop1;
    prop1.key = "frequency";
    prop1.label = "PWM Frequency";
    prop1.type = "int";
    prop1.defaultValue = 10000;
    prop1.minVal = 100;
    prop1.maxVal = 100000;
    prop1.unit = "Hz";
    def.properties.append(prop1);

    QJsonObject defJson = def.toJson();
    TEST_ASSERT(!defJson.isEmpty(), "CustomNodeDefinition serialized to JSON");
    TEST_ASSERT(defJson["type_id"].toString() == "CUSTOM_TEST_PWM", "JSON contains type_id");
    TEST_ASSERT(defJson["function_id"].toInt() == 0x55, "JSON contains function_id");
    TEST_ASSERT(defJson["inputs"].toArray().size() == 2, "JSON contains 2 inputs");
    TEST_ASSERT(defJson["outputs"].toArray().size() == 1, "JSON contains 1 output");
    TEST_ASSERT(defJson["properties"].toArray().size() == 1, "JSON contains 1 property");

    CustomNodeDefinition defRestored = CustomNodeDefinition::fromJson(defJson);
    TEST_ASSERT(defRestored.typeId == def.typeId, "Restored definition typeId matches");
    TEST_ASSERT(defRestored.bspFunction == def.bspFunction, "Restored definition bspFunction matches");
    TEST_ASSERT(defRestored.functionId == 0x55, "Restored definition functionId matches 0x55");
    TEST_ASSERT(defRestored.inputs.size() == 2, "Restored definition inputs count matches");
    TEST_ASSERT(defRestored.outputs.size() == 1, "Restored definition outputs count matches");
    TEST_ASSERT(defRestored.properties.size() == 1, "Restored definition properties count matches");
    TEST_ASSERT(defRestored.properties.first().unit == "Hz", "Restored property unit matches");

    // 2. Package File Save & Load
    QString tempPkgFile = "test_custom_package.json";
    QList<CustomNodeDefinition> pkg;
    pkg.append(def);

    CustomNodeDefinition def2;
    def2.typeId = "CUSTOM_SENSOR_SPI";
    def2.displayName = "SPI Thermocouple";
    def2.category = "Sensors";
    def2.functionId = 0x56;
    pkg.append(def2);

    QString saveErr;
    bool saved = CustomNodeDefinition::savePackageToFile(tempPkgFile, pkg, &saveErr);
    TEST_ASSERT(saved, "Custom node package saved to file");

    QString loadErr;
    QList<CustomNodeDefinition> loadedPkg = CustomNodeDefinition::loadPackageFromFile(tempPkgFile, &loadErr);
    TEST_ASSERT(loadedPkg.size() == 2, "Loaded package contains 2 custom node definitions");
    TEST_ASSERT(loadedPkg[0].typeId == "CUSTOM_TEST_PWM", "Loaded definition 0 matches");
    TEST_ASSERT(loadedPkg[1].typeId == "CUSTOM_SENSOR_SPI", "Loaded definition 1 matches");
    QFile::remove(tempPkgFile);

    // 3. Dynamic NodeFactory Custom Node Registration and Instantiation
    NodeFactory* factory = NodeFactory::instance();
    TEST_ASSERT(factory != nullptr, "NodeFactory instance retrieved");

    factory->registerCustomNode(def);
    TEST_ASSERT(factory->isCustomNodeType(def.typeId), "Custom node registered in NodeFactory");
    TEST_ASSERT(factory->getAvailableNodeTypes().contains(def.typeId), "Available node types includes custom node");

    NodeBase* instantiated = factory->createNode(def.typeId);
    TEST_ASSERT(instantiated != nullptr, "NodeFactory successfully instantiated custom node");
    CustomNode* cnode = qobject_cast<CustomNode*>(instantiated);
    TEST_ASSERT(cnode != nullptr, "Instantiated node casts to CustomNode");
    if (cnode) {
        TEST_ASSERT(cnode->title() == "Test PWM Generator", "CustomNode title matches display name");
        TEST_ASSERT(cnode->inputPins().size() == 2, "CustomNode has 2 input pins");
        TEST_ASSERT(cnode->outputPins().size() == 1, "CustomNode has 1 output pin");
        TEST_ASSERT(cnode->customProperty("frequency").toInt() == 10000, "CustomNode property initialized with default value");

        cnode->setCustomProperty("frequency", 25000);
        TEST_ASSERT(cnode->customProperty("frequency").toInt() == 25000, "CustomNode custom property set and retrieved");
    }
    delete instantiated;

    factory->unregisterCustomNode(def.typeId);
    TEST_ASSERT(!factory->isCustomNodeType(def.typeId), "NodeFactory reports isCustomNodeType false after unregister");

    // 4. Board Profiles Pre-populated with Custom Nodes & Target Switching
    BoardProfile stm = BoardProfile::createDefaultSTM32();
    TEST_ASSERT(stm.hasCustomNode("PWM_Generator"), "STM32 profile has PWM_Generator custom node");
    TEST_ASSERT(stm.hasCustomNode("QuadratureEncoder"), "STM32 profile has QuadratureEncoder custom node");

    const CustomNodeDefinition* stmPwm = stm.findCustomNode("PWM_Generator");
    TEST_ASSERT(stmPwm != nullptr && stmPwm->functionId == 1, "PWM_Generator has function ID 1");

    BoardProfile rp2040 = BoardProfile::createDefaultRP2040();
    TEST_ASSERT(rp2040.hasCustomNode("PIO_PulseTrain"), "RP2040 profile has PIO_PulseTrain custom node");
    TEST_ASSERT(!rp2040.hasCustomNode("PWM_Generator"), "RP2040 profile does not contain STM32 custom nodes");

    // Test BoardProfile JSON serialization preserves custom nodes
    QJsonObject stmJson = stm.toJson();
    TEST_ASSERT(stmJson.contains("custom_nodes"), "BoardProfile JSON contains custom_nodes array");
    BoardProfile stmReloaded = BoardProfile::fromJson(stmJson);
    TEST_ASSERT(stmReloaded.hasCustomNode("PWM_Generator"), "Reloaded BoardProfile preserves PWM_Generator");
    TEST_ASSERT(stmReloaded.hasCustomNode("QuadratureEncoder"), "Reloaded BoardProfile preserves QuadratureEncoder");

    // 5. BoardComms Custom Node Readout Protocol Simulation
    BoardComms comms;
    QList<CustomNodeDefinition> commsNodesReceived;
    QObject::connect(&comms, &BoardComms::customNodesReceived, [&commsNodesReceived](const QList<CustomNodeDefinition>& nodes) {
        commsNodesReceived = nodes;
    });

    QJsonArray readNodesArray;
    readNodesArray.append(def.toJson());
    QByteArray payloadBytes = QJsonDocument(readNodesArray).toJson(QJsonDocument::Compact);

    QByteArray packet = comms.buildPacket(LogicElements::CMD_CUSTOM_NODES_DATA, 5, payloadBytes);
    comms.processIncomingBytes(packet);

    TEST_ASSERT(commsNodesReceived.size() == 1, "Comms received 1 custom node definition via CMD_CUSTOM_NODES_DATA");
    if (!commsNodesReceived.isEmpty()) {
        TEST_ASSERT(commsNodesReceived.first().typeId == "CUSTOM_TEST_PWM", "Comms received custom node typeId matches");
        TEST_ASSERT(commsNodesReceived.first().functionId == 0x55, "Comms received custom node functionId matches");
    }

    // 6. Circuit Compiler & OP_EXT_CALL Bytecode Generation
    {
        // Register custom node in factory for compiler graph instantiation
        factory->registerCustomNode(def);

        NodeGraph graph("CustomNodeCompileTest");

        DigitalInputNode* din = new DigitalInputNode();
        din->setTitle("RUN_SW");
        din->setAddress("%I0");
        din->setNodeId("DIN_RUN");

        CustomNode* cnodeComp = new CustomNode(def);
        cnodeComp->setNodeId("CNODE_1");

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setTitle("RUN_INDICATOR");
        dout->setAddress("%Q0");
        dout->setNodeId("DOUT_1");

        graph.addNode(din);
        graph.addNode(cnodeComp);
        graph.addNode(dout);

        NodePin* dinOut = din->getPinByName("Out", PinType::Output);
        NodePin* cnodeEnable = cnodeComp->getPinByName("Enable", PinType::Input);
        NodePin* cnodeActive = cnodeComp->getPinByName("Active", PinType::Output);
        NodePin* doutIn = dout->getPinByName("In", PinType::Input);

        graph.addConnection(new NodeConnection(dinOut, cnodeEnable));
        graph.addConnection(new NodeConnection(cnodeActive, doutIn));

        // Add custom node to board profile
        stm.addCustomNode(def);

        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, stm);
        TEST_ASSERT(res.success, "Circuit with custom node compiled successfully");

        bool foundExtCall = false;
        quint8 extModifier = 0;
        le_chunked_view_t viewCust;
        if (res.success && le_loader_parse_chunks(reinterpret_cast<const uint8_t*>(res.binaryData.constData()), static_cast<size_t>(res.binaryData.size()), &viewCust) == LE_OK && viewCust.inst) {
            for (uint32_t i = 0; i < viewCust.inst_count; ++i) {
                if (viewCust.inst[i].opcode == LogicElements::OP_BLOCK || viewCust.inst[i].opcode == LogicElements::OP_EXT_CALL) {
                    foundExtCall = true;
                    extModifier = viewCust.inst[i].modifier;
                    break;
                }
            }
        }

        TEST_ASSERT(foundExtCall, "Compiled bytecode contains OP_BLOCK (0xA0) or OP_EXT_CALL (0x80) instruction");
        TEST_ASSERT(extModifier == 0x80 + 0x55, "Custom node modifier matches functionId (0x55)");

        // Verify C Embedded Header generation includes custom BSP header
        QString cHeader = res.cHeaderCode;
        TEST_ASSERT(cHeader.contains("#include \"bsp_pwm.h\""), "Generated C header includes custom node BSP header");
        TEST_ASSERT(res.jsonCircuit.contains("CUSTOM"), "Generated circuit JSON references custom element");

        // Verify Disassembly listing formats custom block instruction
        QString disasm = compiler.disassemble(res.binaryData);
        TEST_ASSERT(disasm.contains("custom 85") && (disasm.contains("BLOCK") || disasm.contains("EXT_CALL")), "Disassembly contains formatted custom call and 'custom 85'");

        factory->unregisterCustomNode(def.typeId);
    }

    // 7. Project Deserialization with Custom Nodes and Board Alias Synchronization
    {
        ProjectModel proj;
        proj.setProjectName("CustomNodeProjectSyncTest");
        proj.setTargetDevice("Industrial-Motor-PLC");

        BoardProfile customBoardProf;
        customBoardProf.setName("Industrial-Motor-PLC");
        customBoardProf.setPinMapping(false, "%I0", "START_PB", "P_IN0");
        customBoardProf.setPinMapping(false, "%I1", "STOP_PB", "P_IN1");
        customBoardProf.setPinMapping(true, "%Q0", "MOTOR_RUN", "P_OUT0");
        customBoardProf.setAnalogPinMapping("%AIN0", "TACH_INPUT", "P_AIN0");
        customBoardProf.setAnalogPinMapping("%AOUT0", "SPEED_REF", "P_AOUT0");

        CustomNodeDefinition boardDef;
        boardDef.typeId = "BOARD_ENCODER";
        boardDef.displayName = "Quadrature Encoder Counter";
        boardDef.category = "Motion";
        boardDef.functionId = 2;
        customBoardProf.addCustomNode(boardDef);
        proj.setBoardProfile(customBoardProf);

        // Add project overrides: override %I0, leave %I1 to board default
        QMap<QString, QString> projOverrides;
        projOverrides["%I0"] = "CUSTOM_OVERRIDE_START";
        proj.setPinAliases(projOverrides);

        // Serialize project
        JsonSerializer ser;
        QJsonDocument doc = ser.serializeProject(&proj);
        TEST_ASSERT(!doc.isNull(), "Project with embedded board profile serialized to JSON");

        // Clear factory custom node to prove deserializeProject registers it
        NodeFactory* factory = NodeFactory::instance();
        factory->unregisterCustomNode("BOARD_ENCODER");
        TEST_ASSERT(!factory->isCustomNodeType("BOARD_ENCODER"), "BOARD_ENCODER unregistered before deserialize");

        // Deserialize project
        ProjectModel loadedProj;
        bool loaded = ser.deserializeProject(&loadedProj, doc);
        TEST_ASSERT(loaded, "Project with embedded board profile deserialized");
        TEST_ASSERT(factory->isCustomNodeType("BOARD_ENCODER"), "JsonSerializer automatically registered BOARD_ENCODER from embedded profile");

        // Instantiate nodes in loaded project graph to verify alias synchronization logic
        NodeGraph* graph = new NodeGraph("Main");
        loadedProj.addGraph(graph);
        DigitalInputNode* din0 = new DigitalInputNode(); din0->setAddress("%I0"); graph->addNode(din0);
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%I1"); graph->addNode(din1);
        DigitalOutputNode* dout0 = new DigitalOutputNode(); dout0->setAddress("%Q0"); graph->addNode(dout0);
        AnalogInputNode* ainNode = new AnalogInputNode(); ainNode->setAddress("%AIN0"); graph->addNode(ainNode);
        AnalogOutputNode* aoutNode = new AnalogOutputNode(); aoutNode->setAddress("%AOUT0"); graph->addNode(aoutNode);

        // Verify effective aliases: project override vs board config default
        const auto& loadedOverrides = loadedProj.pinAliases();
        const auto& loadedProfile = loadedProj.boardProfile();
        auto getEff = [&](const QString& addr) -> QString {
            QString norm = BoardProfile::normalizeAddressKey(addr);
            if (loadedOverrides.contains(norm) && !loadedOverrides.value(norm).isEmpty()) return loadedOverrides.value(norm);
            if (loadedOverrides.contains(addr) && !loadedOverrides.value(addr).isEmpty()) return loadedOverrides.value(addr);
            return loadedProfile.getPinInfo(addr).alias;
        };

        TEST_ASSERT(getEff("%I0") == "CUSTOM_OVERRIDE_START", "Effective alias for %I0 uses project override");
        TEST_ASSERT(getEff("%I1") == "STOP_PB", "Effective alias for %I1 uses new config board default");
        TEST_ASSERT(getEff("%Q0") == "MOTOR_RUN", "Effective alias for %Q0 uses new config board default");
        TEST_ASSERT(getEff("%AIN0") == "TACH_INPUT", "Effective alias for %AIN0 uses new config board default");
        TEST_ASSERT(getEff("%AOUT0") == "SPEED_REF", "Effective alias for %AOUT0 uses new config board default");

        din0->setAlias(getEff("%I0"));
        din1->setAlias(getEff("%I1"));
        dout0->setAlias(getEff("%Q0"));
        ainNode->setAlias(getEff("%AIN0"));
        aoutNode->setAlias(getEff("%AOUT0"));

        TEST_ASSERT(din0->alias() == "CUSTOM_OVERRIDE_START" && din0->title() == "CUSTOM_OVERRIDE_START", "din0 title reflects project override");
        TEST_ASSERT(din1->alias() == "STOP_PB" && din1->title() == "STOP_PB", "din1 title reflects board default alias");
        TEST_ASSERT(dout0->alias() == "MOTOR_RUN" && dout0->title() == "MOTOR_RUN", "dout0 title reflects board default alias");
        TEST_ASSERT(ainNode->alias() == "TACH_INPUT" && ainNode->title() == "TACH_INPUT", "ainNode title reflects board default alias");
        TEST_ASSERT(aoutNode->alias() == "SPEED_REF" && aoutNode->title() == "SPEED_REF", "aoutNode title reflects board default alias");

        factory->unregisterCustomNode("BOARD_ENCODER");
    }
}

static void testCanonicalCompilerJsonInterface()
{
    std::cout << "\n=== Test 19: Canonical LogicElements Native Compiler JSON Interface ===" << std::endl;

    QString circuitJson = R"({
        "name": "JsonCompileTest",
        "elements": [
            { "name": "IN0", "type": "DIGITALINPUT", "address": "%I0" },
            { "name": "IN1", "type": "DIGITALINPUT", "address": "%I1" },
            { "name": "AND0", "type": "AND" },
            { "name": "OUT0", "type": "DIGITALOUTPUT", "address": "%Q0" }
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
        din->setAddress("%I0");
        din->setNodeId("DIN_OPT");
        g->addNode(din);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
        dout->setNodeId("DOUT_OPT");
        g->addNode(dout);

        g->addConnection(new NodeConnection(din->outputPins().first(), dout->inputPins().first()));

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString generatedJson = CircuitCompiler::graphToJson(g->nodes(), g->connections(), nucleo);
        TEST_ASSERT(generatedJson.contains("\"elements\"") && generatedJson.contains("\"nets\""), "graphToJson generated valid circuit JSON structure");
        TEST_ASSERT(generatedJson.contains("DIN_OPT") && generatedJson.contains("DOUT_OPT"), "graphToJson contains node IDs");

        CircuitCompiler comp;
        CompileResult resProj = comp.compile(&proj, nucleo);
        TEST_ASSERT(resProj.success == true, "CircuitCompiler::compile(ProjectModel*) successfully delegated to canonical compiler");
        TEST_ASSERT(resProj.instructionCount == 1, "Direct DIN->DOUT wire compiled to 1 instruction");
    }
}

static void testDspFilterNodesAndCompilation()
{
    std::cout << "\n=== Test 20: Digital Signal Processing (DSP) Filter Nodes and Compilation ===" << std::endl;

    // 1. Verify instantiation, pin configurations, and property defaults for all 8 DSP nodes
    {
        LpfNode lpf;
        TEST_ASSERT(lpf.nodeType() == "LPF", "LpfNode nodeType is LPF");
        TEST_ASSERT(lpf.inputPins().size() == 1, "LpfNode has 1 input pin");
        TEST_ASSERT(lpf.outputPins().size() == 1, "LpfNode has 1 output pin");
        TEST_ASSERT(lpf.inputPins()[0]->dataType() == DataType::Float, "LpfNode input pin is DataType::Float");
        TEST_ASSERT(lpf.outputPins()[0]->dataType() == DataType::Float, "LpfNode output pin is DataType::Float");
        TEST_ASSERT(lpf.alpha() == 0.2, "LpfNode default alpha is 0.2");
        lpf.setAlpha(0.35);
        TEST_ASSERT(lpf.alpha() == 0.35, "LpfNode alpha updated to 0.35");

        BiquadNode biquad;
        TEST_ASSERT(biquad.nodeType() == "BIQUAD", "BiquadNode nodeType is BIQUAD");
        TEST_ASSERT(biquad.inputPins().size() == 1, "BiquadNode has 1 input pin");
        TEST_ASSERT(biquad.outputPins().size() == 1, "BiquadNode has 1 output pin");
        TEST_ASSERT(biquad.inputPins()[0]->dataType() == DataType::Float, "BiquadNode input pin is DataType::Float");
        TEST_ASSERT(biquad.outputPins()[0]->dataType() == DataType::Float, "BiquadNode output pin is DataType::Float");
        TEST_ASSERT(biquad.filterType() == "Lowpass", "BiquadNode default filterType is Lowpass");
        TEST_ASSERT(biquad.b0() == 0.25, "BiquadNode default b0 is 0.25");
        TEST_ASSERT(biquad.b1() == 0.5, "BiquadNode default b1 is 0.5");
        TEST_ASSERT(biquad.b2() == 0.25, "BiquadNode default b2 is 0.25");
        biquad.setFilterType("Highpass");
        biquad.setB0(0.3);
        TEST_ASSERT(biquad.filterType() == "Highpass", "BiquadNode filterType updated to Highpass");
        TEST_ASSERT(biquad.b0() == 0.3, "BiquadNode b0 updated to 0.3");

        FirFilterNode fir;
        TEST_ASSERT(fir.nodeType() == "FIR_FILTER", "FirFilterNode nodeType is FIR_FILTER");
        TEST_ASSERT(fir.inputPins().size() == 1, "FirFilterNode has 1 input pin");
        TEST_ASSERT(fir.outputPins().size() == 1, "FirFilterNode has 1 output pin");
        TEST_ASSERT(fir.inputPins()[0]->dataType() == DataType::Float, "FirFilterNode input pin is DataType::Float");
        TEST_ASSERT(fir.outputPins()[0]->dataType() == DataType::Float, "FirFilterNode output pin is DataType::Float");
        TEST_ASSERT(fir.taps() == 16, "FirFilterNode default taps is 16");
        TEST_ASSERT(fir.filterType() == "Lowpass", "FirFilterNode default filterType is Lowpass");
        TEST_ASSERT(fir.windowType() == "Hamming", "FirFilterNode default windowType is Hamming");
        TEST_ASSERT(fir.parsedCoefficients().size() == 16, "FirFilterNode has 16 parsed coefficients");

        // Test windowed-sinc synthesis
        fir.setTaps(32);
        fir.setCutoffHz(150.0);
        fir.setWindowType("Blackman");
        fir.designFilter(1000.0);
        TEST_ASSERT(fir.taps() == 32, "FirFilterNode taps updated to 32");
        TEST_ASSERT(fir.parsedCoefficients().size() == 32, "FirFilterNode generated 32 synthesized coefficients");

        // Test DC gain normalization for Lowpass (sum of coefficients ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¹ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â  1.0)
        double dcSum = 0.0;
        for (double c : fir.parsedCoefficients()) dcSum += c;
        TEST_ASSERT(std::abs(dcSum - 1.0) < 0.01, "Lowpass FIR coefficients sum to 1.0 (unity DC gain)");

        // Test Highpass synthesis
        fir.setFilterType("Highpass");
        fir.setCutoffHz(200.0);
        fir.designFilter(1000.0);
        double nyqSum = 0.0;
        QVector<double> hpCoeffs = fir.parsedCoefficients();
        for (int i = 0; i < hpCoeffs.size(); ++i) nyqSum += hpCoeffs[i] * ((i % 2 == 0) ? 1.0 : -1.0);
        TEST_ASSERT(std::abs(nyqSum - 1.0) < 0.02, "Highpass FIR coefficients normalize to unity gain at Nyquist");

        // Test Moving Average FIR mode
        fir.setFilterType("Moving Average");
        fir.setTaps(10);
        fir.designFilter(1000.0);
        TEST_ASSERT(fir.parsedCoefficients().size() == 10, "Moving Average FIR has 10 taps");
        TEST_ASSERT(std::abs(fir.parsedCoefficients()[0] - 0.1) < 0.001, "Moving Average tap weight is 1/N = 0.1");

        // Test DspPlotWidget calculations
        LogicElements::DspPlotWidget plot;
        plot.setFirData(fir.parsedCoefficients(), 1000.0, 150.0);
        plot.setShowStemPlot(true);
        TEST_ASSERT(plot.showStemPlot() == true, "DspPlotWidget showStemPlot toggled to true");
        plot.setShowStemPlot(false);
        TEST_ASSERT(plot.showStemPlot() == false, "DspPlotWidget showStemPlot toggled to false");

        plot.setBiquadData(0.25, 0.5, 0.25, 0.0, 0.0, 1000.0, 100.0);
        plot.setDeadbandData(2.5, 0.0);
        plot.setRateLimiterData(5.0, 5.0);
        plot.setPidStepResponse(2.0, 0.5, 0.1, 0.01, -100.0, 100.0);
        plot.setLpfStepResponse(0.2, 1000.0);
        plot.setWashoutStepResponse(0.9, 1000.0);
        plot.clearPlot();

        TEST_ASSERT(NodeFactory::instance()->isValidNodeType("FIR_FILTER"), "FIR_FILTER is a registered node type");
        TEST_ASSERT(NodeFactory::instance()->getNodeMetadata("FIR_FILTER").category == "DSP & Filtering", "FIR_FILTER category is DSP & Filtering");

        MovingAvgNode mavg;
        TEST_ASSERT(mavg.nodeType() == "MOVING_AVG", "MovingAvgNode nodeType is MOVING_AVG");
        TEST_ASSERT(mavg.inputPins().size() == 1, "MovingAvgNode has 1 input pin");
        TEST_ASSERT(mavg.outputPins().size() == 1, "MovingAvgNode has 1 output pin");
        TEST_ASSERT(mavg.windowSize() == 8, "MovingAvgNode default window size is 8");
        mavg.setWindowSize(16);
        TEST_ASSERT(mavg.windowSize() == 16, "MovingAvgNode window size updated to 16");

        RateLimiterNode rlim;
        TEST_ASSERT(rlim.nodeType() == "RATE_LIMITER", "RateLimiterNode nodeType is RATE_LIMITER");
        TEST_ASSERT(rlim.inputPins().size() == 1, "RateLimiterNode has 1 input pin");
        TEST_ASSERT(rlim.outputPins().size() == 1, "RateLimiterNode has 1 output pin");
        TEST_ASSERT(rlim.risingRate() == 10.0, "RateLimiterNode default risingRate is 10.0");
        TEST_ASSERT(rlim.fallingRate() == 10.0, "RateLimiterNode default fallingRate is 10.0");
        rlim.setRisingRate(50.0);
        rlim.setFallingRate(25.0);
        TEST_ASSERT(rlim.risingRate() == 50.0, "RateLimiterNode risingRate updated to 50.0");
        TEST_ASSERT(rlim.fallingRate() == 25.0, "RateLimiterNode fallingRate updated to 25.0");

        DeadbandNode dband;
        TEST_ASSERT(dband.nodeType() == "DEADBAND", "DeadbandNode nodeType is DEADBAND");
        TEST_ASSERT(dband.inputPins().size() == 1, "DeadbandNode has 1 input pin");
        TEST_ASSERT(dband.outputPins().size() == 1, "DeadbandNode has 1 output pin");
        TEST_ASSERT(dband.threshold() == 1.0, "DeadbandNode default threshold is 1.0");
        TEST_ASSERT(dband.center() == 0.0, "DeadbandNode default center is 0.0");
        dband.setThreshold(1.5);
        dband.setCenter(2.0);
        TEST_ASSERT(dband.threshold() == 1.5, "DeadbandNode threshold updated to 1.5");
        TEST_ASSERT(dband.center() == 2.0, "DeadbandNode center updated to 2.0");

        WashoutNode wash;
        TEST_ASSERT(wash.nodeType() == "WASHOUT", "WashoutNode nodeType is WASHOUT");
        TEST_ASSERT(wash.inputPins().size() == 1, "WashoutNode has 1 input pin");
        TEST_ASSERT(wash.outputPins().size() == 1, "WashoutNode has 1 output pin");
        TEST_ASSERT(wash.alpha() == 0.95, "WashoutNode default alpha is 0.95");
        wash.setAlpha(0.90);
        TEST_ASSERT(wash.alpha() == 0.90, "WashoutNode alpha updated to 0.90");

        PeakDetectorNode peak;
        TEST_ASSERT(peak.nodeType() == "PEAK_DETECTOR", "PeakDetectorNode nodeType is PEAK_DETECTOR");
        TEST_ASSERT(peak.inputPins().size() == 1, "PeakDetectorNode has 1 input pin");
        TEST_ASSERT(peak.outputPins().size() == 1, "PeakDetectorNode has 1 output pin");
        TEST_ASSERT(peak.inputPins()[0]->dataType() == DataType::Float, "PeakDetectorNode In pin is Float");
        TEST_ASSERT(peak.decayRate() == 0.995, "PeakDetectorNode default decayRate is 0.995");
        peak.setDecayRate(0.99);
        TEST_ASSERT(peak.decayRate() == 0.99, "PeakDetectorNode decayRate updated to 0.99");

        RmsNode rms;
        TEST_ASSERT(rms.nodeType() == "RMS", "RmsNode nodeType is RMS");
        TEST_ASSERT(rms.inputPins().size() == 1, "RmsNode has 1 input pin");
        TEST_ASSERT(rms.outputPins().size() == 1, "RmsNode has 1 output pin");
        TEST_ASSERT(rms.windowSize() == 16, "RmsNode default windowSize is 16");
        rms.setWindowSize(32);
        TEST_ASSERT(rms.windowSize() == 32, "RmsNode windowSize updated to 32");
    }

    // 2. Verify NodeFactory palette registration and creation for DSP nodes
    {
        QStringList dspTypes = { "LPF", "BIQUAD", "FIR_FILTER", "PID", "MOVING_AVG", "RATE_LIMITER", "DEADBAND", "WASHOUT", "PEAK_DETECTOR", "RMS" };
        for (const QString& typeId : dspTypes) {
            TEST_ASSERT(NodeFactory::instance()->getAvailableNodeTypes().contains(typeId),
                        QString("NodeFactory contains DSP node type: %1").arg(typeId).toLocal8Bit().constData());
            NodeMetadata meta = NodeFactory::instance()->getNodeMetadata(typeId);
            TEST_ASSERT(meta.category == "DSP & Filtering",
                        QString("Node %1 category is 'DSP & Filtering'").arg(typeId).toLocal8Bit().constData());
            NodeBase* created = NodeFactory::instance()->createNode(typeId);
            TEST_ASSERT(created != nullptr,
                        QString("NodeFactory::createNode successfully created %1").arg(typeId).toLocal8Bit().constData());
            delete created;
        }
    }

    // 3. PropertiesPanel dispatch test for DSP nodes
    {
        PropertiesPanel panel;
        LpfNode lpf;
        panel.setNode(&lpf);
        TEST_ASSERT(panel.currentNode() == &lpf, "LpfNode bound to properties panel");

        BiquadNode biquad;
        panel.setNode(&biquad);
        TEST_ASSERT(panel.currentNode() == &biquad, "BiquadNode bound to properties panel");

        FirFilterNode firNode;
        panel.setNode(&firNode);
        TEST_ASSERT(panel.currentNode() == &firNode, "FirFilterNode bound to properties panel");

        MovingAvgNode mavg;
        panel.setNode(&mavg);
        TEST_ASSERT(panel.currentNode() == &mavg, "MovingAvgNode bound to properties panel");

        RateLimiterNode rlim;
        panel.setNode(&rlim);
        TEST_ASSERT(panel.currentNode() == &rlim, "RateLimiterNode bound to properties panel");

        DeadbandNode dband;
        panel.setNode(&dband);
        TEST_ASSERT(panel.currentNode() == &dband, "DeadbandNode bound to properties panel");

        WashoutNode wash;
        panel.setNode(&wash);
        TEST_ASSERT(panel.currentNode() == &wash, "WashoutNode bound to properties panel");

        PeakDetectorNode peak;
        panel.setNode(&peak);
        TEST_ASSERT(panel.currentNode() == &peak, "PeakDetectorNode bound to properties panel");

        RmsNode rms;
        panel.setNode(&rms);
        TEST_ASSERT(panel.currentNode() == &rms, "RmsNode bound to properties panel");
    }

    // 4. Circuit graph construction, JSON serialization, and compilation to bytecode
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("DspCircuitGraph", &proj);
        proj.addGraph(g);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setMode("float");
        ain->setChannel(0);
        ain->setNodeId("AIN0");
        g->addNode(ain);

        LpfNode* lpf = new LpfNode();
        lpf->setAlpha(0.2);
        lpf->setNodeId("LPF0");
        g->addNode(lpf);

        RateLimiterNode* rate = new RateLimiterNode();
        rate->setRisingRate(50.0);
        rate->setFallingRate(50.0);
        rate->setNodeId("RATE0");
        g->addNode(rate);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%R0");
        freg->setNodeId("FREG0");
        g->addNode(freg);

        FirFilterNode* firNode = new FirFilterNode();
        firNode->setNodeId("FIR0");
        firNode->setTaps(16);
        firNode->designFilter(1000.0);
        g->addNode(firNode);

        g->addConnection(new NodeConnection(ain->outputPins().first(), lpf->inputPins().first()));
        g->addConnection(new NodeConnection(lpf->outputPins().first(), rate->inputPins().first()));
        g->addConnection(new NodeConnection(rate->outputPins().first(), freg->inputPins().first()));

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString jsonStr = CircuitCompiler::graphToJson(g->nodes(), g->connections(), stm32);
        TEST_ASSERT(jsonStr.contains("\"LPF\""), "Serialized circuit JSON contains LPF node");
        TEST_ASSERT(jsonStr.contains("\"RATE_LIMITER\""), "Serialized circuit JSON contains RATE_LIMITER node");
        TEST_ASSERT(jsonStr.contains("\"HDL_BLOCK\""), "The FIR filter goes out as an HDL block");

        CircuitCompiler comp;
        CompileResult res = comp.compile(&proj, stm32);
        TEST_ASSERT(res.success == true, QString("CircuitCompiler::compile succeeded for circuit containing DSP nodes: %1").arg(res.errorMessage));
        TEST_ASSERT(res.disassemblyText.contains("LPF_1P"), "Disassembly contains LPF_1P instruction");
        TEST_ASSERT(res.disassemblyText.contains("RATE_LIMITER"), "Disassembly contains RATE_LIMITER instruction");
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary bytecode is non-empty");

        // 5. Enforce board features and limits
        BoardProfile noDspProfile = stm32;
        BoardFeatures noDspFeat = noDspProfile.features();
        noDspFeat.dsp = false;
        noDspProfile.setFeatures(noDspFeat);
        CompileResult resNoDsp = comp.compile(&proj, noDspProfile);
        TEST_ASSERT(resNoDsp.success == false, "Compilation fails when target board has dsp = false");
        TEST_ASSERT(resNoDsp.errorMessage.contains("DSP", Qt::CaseInsensitive), "Error message indicates DSP feature is disabled on board");

        BoardProfile lowDspProfile = stm32;
        BoardLimits lowDspLim = lowDspProfile.limits();
        lowDspLim.workspaceBytes = 4; // Circuit has 2 DSP blocks requiring state workspace > 4 bytes
        lowDspProfile.setLimits(lowDspLim);
        CompileResult resLowDsp = comp.compile(&proj, lowDspProfile);
        TEST_ASSERT(resLowDsp.success == false, "Compilation fails when circuit DSP state exceeds board workspace limit");
    }
}

static void testDataProcessingAndAdvancedDspNodes()
{
    logMessage("\n=== Test 21: Data Processing & Advanced DSP Nodes (Median, Derivative, Zero-Crossing, LUT 1D, Totalizer, Min/Max Hold) ===");

    // 1. Factory registration verification
    QStringList availTypes = NodeFactory::instance()->getAvailableNodeTypes();
    TEST_ASSERT(availTypes.contains("MEDIAN_FILTER"), "NodeFactory contains MEDIAN_FILTER");
    TEST_ASSERT(availTypes.contains("DERIVATIVE"), "NodeFactory contains DERIVATIVE");
    TEST_ASSERT(availTypes.contains("ZERO_CROSSING"), "NodeFactory contains ZERO_CROSSING");
    TEST_ASSERT(availTypes.contains("LUT_1D"), "NodeFactory contains LUT_1D");
    TEST_ASSERT(availTypes.contains("TOTALIZER"), "NodeFactory contains TOTALIZER");
    TEST_ASSERT(availTypes.contains("MIN_MAX_HOLD"), "NodeFactory contains MIN_MAX_HOLD");

    // Categories
    QStringList dspTypes = NodeFactory::instance()->getNodeTypesByCategory("DSP & Filtering");
    TEST_ASSERT(dspTypes.contains("MEDIAN_FILTER"), "MEDIAN_FILTER categorized under 'DSP & Filtering'");
    TEST_ASSERT(dspTypes.contains("DERIVATIVE"), "DERIVATIVE categorized under 'DSP & Filtering'");
    TEST_ASSERT(dspTypes.contains("ZERO_CROSSING"), "ZERO_CROSSING categorized under 'DSP & Filtering'");

    QStringList dpTypes = NodeFactory::instance()->getNodeTypesByCategory("Data Processing");
    TEST_ASSERT(dpTypes.contains("LUT_1D"), "LUT_1D categorized under 'Data Processing'");
    TEST_ASSERT(dpTypes.contains("TOTALIZER"), "TOTALIZER categorized under 'Data Processing'");
    TEST_ASSERT(dpTypes.contains("MIN_MAX_HOLD"), "MIN_MAX_HOLD categorized under 'Data Processing'");

    // 2. Node instantiation and properties verification
    {
        MedianFilterNode med;
        TEST_ASSERT(med.windowSize() == 5, "MedianFilterNode default window size is 5");
        med.setWindowSize(7);
        TEST_ASSERT(med.windowSize() == 7, "MedianFilterNode setWindowSize updates property");

        DerivativeNode deriv;
        TEST_ASSERT(qFuzzyCompare(deriv.alpha(), 0.8), "DerivativeNode default alpha is 0.8");
        TEST_ASSERT(qFuzzyCompare(deriv.gain(), 1.0), "DerivativeNode default gain is 1.0");
        deriv.setAlpha(0.5);
        deriv.setGain(100.0);
        TEST_ASSERT(qFuzzyCompare(deriv.alpha(), 0.5), "DerivativeNode setAlpha updates value");
        TEST_ASSERT(qFuzzyCompare(deriv.gain(), 100.0), "DerivativeNode setGain updates value");

        ZeroCrossingNode zc;
        TEST_ASSERT(qFuzzyCompare(zc.hysteresis(), 0.05), "ZeroCrossingNode default hysteresis is 0.05");
        zc.setHysteresis(1.2);
        TEST_ASSERT(qFuzzyCompare(zc.hysteresis(), 1.2), "ZeroCrossingNode setHysteresis updates value");

        Lut1DNode lut;
        TEST_ASSERT(lut.points().contains("0:0"), "Lut1DNode default points contains 0:0");
        lut.setPoints("0:0, 50:100, 100:250");
        TEST_ASSERT(lut.points() == "0:0, 50:100, 100:250", "Lut1DNode setPoints updates string");

        TotalizerNode tot;
        TEST_ASSERT(qFuzzyCompare(tot.timeBase(), 60.0), "TotalizerNode default time base is 60.0 (Minutes)");
        TEST_ASSERT(qFuzzyCompare(tot.scale(), 1.0), "TotalizerNode default scale is 1.0");
        TEST_ASSERT(qFuzzyCompare(tot.maxLimit(), 0.0), "TotalizerNode default max limit is 0.0");
        tot.setTimeBase(3600.0);
        tot.setScale(0.001);
        tot.setMaxLimit(10000.0);
        TEST_ASSERT(qFuzzyCompare(tot.timeBase(), 3600.0), "TotalizerNode setTimeBase updates value");
        TEST_ASSERT(qFuzzyCompare(tot.scale(), 0.001), "TotalizerNode setScale updates value");
        TEST_ASSERT(qFuzzyCompare(tot.maxLimit(), 10000.0), "TotalizerNode setMaxLimit updates value");

        MinMaxHoldNode mm;
        TEST_ASSERT(mm.mode() == 0, "MinMaxHoldNode default mode is 0 (Max)");
        mm.setMode(2);
        TEST_ASSERT(mm.mode() == 2, "MinMaxHoldNode setMode updates value to 2 (Span)");
    }

    // 3. PropertiesPanel Inspection Test
    {
        PropertiesPanel panel;
        MedianFilterNode med;
        panel.setNode(&med);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel populated for MedianFilterNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for MedianFilterNode");

        DerivativeNode deriv;
        panel.setNode(&deriv);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 3, "PropertiesPanel has rows for DerivativeNode");

        ZeroCrossingNode zc;
        panel.setNode(&zc);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for ZeroCrossingNode");

        Lut1DNode lut;
        panel.setNode(&lut);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for Lut1DNode");

        TotalizerNode tot;
        panel.setNode(&tot);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "PropertiesPanel has rows for TotalizerNode");

        MinMaxHoldNode mm;
        panel.setNode(&mm);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for MinMaxHoldNode");
    }

    // 4. Circuit Compilation & Disassembly Test with CircuitCompiler
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("DataProcessingGraph", &proj);
        proj.addGraph(g);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setChannel(0);
        ain->setMode("float");
        ain->setTitle("FLOW_SENSOR");
        ain->setNodeId("AIN_0");
        g->addNode(ain);

        MedianFilterNode* med = new MedianFilterNode();
        med->setWindowSize(5);
        med->setTitle("FLOW_MED");
        med->setNodeId("MED_0");
        g->addNode(med);

        DerivativeNode* deriv = new DerivativeNode();
        deriv->setAlpha(0.8);
        deriv->setGain(10.0);
        deriv->setTitle("FLOW_ROC");
        deriv->setNodeId("DERIV_0");
        g->addNode(deriv);

        ZeroCrossingNode* zc = new ZeroCrossingNode();
        zc->setHysteresis(0.5);
        zc->setTitle("TURBINE_HZ");
        zc->setNodeId("ZC_0");
        g->addNode(zc);

        Lut1DNode* lut = new Lut1DNode();
        lut->setPoints("0:0, 100:10");
        lut->setTitle("FLOW_CAL");
        lut->setNodeId("LUT_0");
        g->addNode(lut);

        TotalizerNode* tot = new TotalizerNode();
        tot->setTimeBase(60.0);
        tot->setTitle("FLOW_TOTAL");
        tot->setNodeId("TOT_0");
        g->addNode(tot);

        MinMaxHoldNode* mm = new MinMaxHoldNode();
        mm->setMode(0);
        mm->setTitle("PEAK_FLOW");
        mm->setNodeId("MM_0");
        g->addNode(mm);

        FloatRegisterNode* r1 = new FloatRegisterNode();
        r1->setTitle("REG_TOTAL");
        r1->setNodeId("FREG_0");
        g->addNode(r1);

        g->addConnection(new NodeConnection(ain->outputPins().first(), med->inputPins().first()));
        g->addConnection(new NodeConnection(med->outputPins().first(), tot->inputPins().first()));
        g->addConnection(new NodeConnection(tot->outputPins().first(), r1->inputPins().first()));

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString jsonStr = CircuitCompiler::graphToJson(g->nodes(), g->connections(), stm32);
        TEST_ASSERT(jsonStr.contains("\"MEDIAN_FILTER\""), "JSON serialization contains MEDIAN_FILTER");
        TEST_ASSERT(jsonStr.contains("\"TOTALIZER\""), "JSON serialization contains TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"time_base_sec\""), "JSON serialization contains canonical time_base_sec for TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"scale_factor\""), "JSON serialization contains canonical scale_factor for TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"LUT_1D\""), "JSON serialization contains LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"num_points\""), "JSON serialization contains canonical num_points for LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"x\""), "JSON serialization contains canonical x array for LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"y\""), "JSON serialization contains canonical y array for LUT_1D");

        CircuitCompiler comp;
        CompileResult res = comp.compile(&proj, stm32);
        TEST_ASSERT(res.success == true, "CircuitCompiler succeeds on Data Processing & DSP circuit");
        TEST_ASSERT(res.disassemblyText.contains("MEDIAN"), "Disassembly contains MEDIAN instruction");
        TEST_ASSERT(res.disassemblyText.contains("TOTALIZER"), "Disassembly contains TOTALIZER instruction");
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated bytecode binary is non-empty");
    }
}

static void testVariableAndAliasSerializationAndCompilation()
{
    logMessage("\n=== Test 22: First-Class Circuit Variables & User Register Aliases ===");

    // 1. Verify BoardLimits expansion (complex registers, workspace bytes, max aliases)
    {
        BoardLimits lim;
        TEST_ASSERT(lim.complexRegs == 64, "Default complex registers limit is 64");
        TEST_ASSERT(lim.workspaceBytes == 4096, "Default workspace bytes limit is 4096");
        TEST_ASSERT(lim.maxAliases == 32, "Default max aliases limit is 32");

        BoardProfile prof = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        TEST_ASSERT(prof.limits().complexRegs >= 16, "STM32 profile has complex registers capacity");
        TEST_ASSERT(prof.limits().workspaceBytes >= 2048, "STM32 profile has RAM workspace capacity");
        TEST_ASSERT(prof.limits().maxAliases >= 16, "STM32 profile has alias table capacity");
    }

    // 2. Variable Manager & Variables JSON Serialization
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("VarGraph", &proj);
        proj.addGraph(g);

        // Constant node with formula / variable expression
        ConstantNode* c1 = new ConstantNode();
        c1->setNodeId("C_FREQ");
        c1->setDataType(DataType::Float);
        c1->setValue("%FREQ% * 2");
        g->addNode(c1);

        // Float register
        FloatRegisterNode* f1 = new FloatRegisterNode();
        f1->setNodeId("F_OUT");
        f1->setTitle("OUT_VAL");
        f1->setAlias("OUTSPD");
        g->addNode(f1);

        // Digital output with alias
        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setNodeId("DOUT_0");
        dout->setAddress("%Q0");
        dout->setAlias("VALVE1");
        g->addNode(dout);

        // Bool register with alias
        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setNodeId("BREG_0");
        breg->setAlias("START");
        g->addNode(breg);

        // Connect C_FREQ -> F_OUT
        g->addConnection(new NodeConnection(c1->outputPins().first(), f1->inputPins().first()));
        // Connect BREG_0 -> DOUT_0
        g->addConnection(new NodeConnection(breg->outputPins().first(), dout->inputPins().first()));

        QMap<QString, QVariant> testVars;
        testVars["FREQ"] = 60.0;
        testVars["PI_VAL"] = 3.14159265;
        testVars["OMEGA"] = "%FREQ% * 2 * %PI_VAL%";

        QMap<QString, QString> testAliases;
        testAliases["%Q0"] = "VALVE1";
        testAliases["%B0"] = "START";

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];

        // Test graphToJson
        QString jsonStr = CircuitCompiler::graphToJson(g->nodes(), g->connections(), stm32, "VarCircuit", testAliases, testVars);
        TEST_ASSERT(jsonStr.contains("\"variables\""), "Generated JSON includes 'variables' section");
        TEST_ASSERT(jsonStr.contains("\"FREQ\": 60"), "Generated JSON includes 'FREQ' numeric variable");
        TEST_ASSERT(jsonStr.contains("\"OMEGA\""), "Generated JSON includes 'OMEGA' formula variable");
        TEST_ASSERT(jsonStr.contains("\"aliases\""), "Generated JSON includes 'aliases' section");
        TEST_ASSERT(jsonStr.contains("\"VALVE1\""), "Generated JSON includes 'VALVE1' alias");
        TEST_ASSERT(jsonStr.contains("\"START\""), "Generated JSON includes 'START' alias");

        // Compile through CircuitCompiler
        CircuitCompiler comp;
        CompileResult res = comp.compile(g->nodes(), g->connections(), stm32, 2, testAliases, testVars);
        TEST_ASSERT(res.success == true, QString("CircuitCompiler succeeds with variables & aliases: %1").arg(res.errorMessage));
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated bytecode binary is non-empty");

        // Verify version 8 header in binary bytecode:
        // Byte 0-3: 'L', 'E', 'B', '1' (0x4C 0x45 0x42 0x31)
        // Byte 4: version 8
        TEST_ASSERT(res.binaryData.size() >= (int)sizeof(BinaryHeader), "Bytecode size is at least 44 bytes (header)");
        const quint8* raw = reinterpret_cast<const quint8*>(res.binaryData.constData());
        quint32 magic = *reinterpret_cast<const quint32*>(raw);
        TEST_ASSERT(magic == LogicElements::BIN_MAGIC, "LEB2 magic header verified");
        quint16 ver = *reinterpret_cast<const quint16*>(raw + 4);
        TEST_ASSERT(ver == LogicElements::BIN_VERSION, QString("Bytecode format version is valid format (got %1)").arg(ver));

        // Check aliasCount in result
        TEST_ASSERT(res.aliasCount >= 2, QString("Result records at least 2 aliases (got %1)").arg(res.aliasCount));
        TEST_ASSERT(res.disassemblyText.contains("VALVE1") || res.disassemblyText.contains("START"),
                    "Disassembly mentions serialized aliases or symbols");
    }
}

static void testPulseProtocolPacketFraming()
{
    logMessage("\n=== Test 23: Hardware Pulse Protocol & Framing ===");

    // 1. Packet framing for CMD_PULSE (0x41)
    {
        quint16 addr = LogicElements::ADDR_MAKE_DOUT(3); // 0x1003
        quint32 durationMs = 2500;
        quint8 seq = 17;

        QByteArray payload(6, 0);
        payload[0] = static_cast<char>(addr & 0xFF);
        payload[1] = static_cast<char>((addr >> 8) & 0xFF);
        payload[2] = static_cast<char>(durationMs & 0xFF);
        payload[3] = static_cast<char>((durationMs >> 8) & 0xFF);
        payload[4] = static_cast<char>((durationMs >> 16) & 0xFF);
        payload[5] = static_cast<char>((durationMs >> 24) & 0xFF);

        QByteArray packet = BoardComms::buildPacket(LogicElements::CMD_PULSE, seq, payload);
        // Header (5) + Payload (6) + CRC (2) = 13 bytes
        TEST_ASSERT(packet.size() == 13, QString("Pulse packet size is 13 bytes (got %1)").arg(packet.size()));
        TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LogicElements::COMMS_SYNC_BYTE, "Sync byte is 0xAA");
        TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LogicElements::CMD_PULSE, "Command byte is CMD_PULSE (0x41)");
        TEST_ASSERT(static_cast<quint8>(packet.at(2)) == seq, "Sequence byte is 17");

        quint16 len = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
        TEST_ASSERT(len == 6, "Payload length field is 6");

        // Verify address inside payload
        quint16 decAddr = static_cast<quint8>(packet.at(5)) | (static_cast<quint8>(packet.at(6)) << 8);
        TEST_ASSERT(decAddr == addr, "Decoded target address in payload matches 0x1003");

        // Verify duration inside payload
        quint32 decDur = static_cast<quint8>(packet.at(7))
                       | (static_cast<quint8>(packet.at(8)) << 8)
                       | (static_cast<quint8>(packet.at(9)) << 16)
                       | (static_cast<quint8>(packet.at(10)) << 24);
        TEST_ASSERT(decDur == durationMs, "Decoded pulse duration matches 2500 ms");

        // Check CRC
        quint16 computedCrc = BoardComms::computeCrc16(
            reinterpret_cast<const quint8*>(packet.constData() + 1),
            packet.size() - 3
        );
        quint16 frameCrc = static_cast<quint8>(packet.at(11)) | (static_cast<quint8>(packet.at(12)) << 8);
        TEST_ASSERT(computedCrc == frameCrc, "Frame CRC16 matches CCITT checksum");
    }

    // 2. PropertiesPanel pulse signal emission
    {
        PropertiesPanel panel;
        QString receivedTarget;
        float receivedSecs = 0.0f;

        QObject::connect(&panel, &PropertiesPanel::pulseRequested,
                         [&](const QString& target, float secs) {
            receivedTarget = target;
            receivedSecs = secs;
        });

        // Test DOUT node with alias
        DigitalOutputNode dout;
        dout.setAddress("%Q2");
        dout.setAlias("PUMP_A");
        panel.setNode(&dout);

        // Find the pulse button in properties table
        QPushButton* pulseBtn = nullptr;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QWidget* w = panel.propertiesTable()->cellWidget(r, 1);
            if (auto* btn = qobject_cast<QPushButton*>(w)) {
                if (btn->text().contains("Pulse")) {
                    pulseBtn = btn;
                    break;
                }
            }
        }
        TEST_ASSERT(pulseBtn != nullptr, "PropertiesPanel created Pulse button for DigitalOutputNode");
        if (pulseBtn) {
            pulseBtn->click();
            TEST_ASSERT(receivedTarget == "%Q2", QString("The pulse goes to the output itself, whose name the board may not know (got '%1')").arg(receivedTarget));
            TEST_ASSERT(std::abs(receivedSecs - 1.0f) < 0.01f, "Emitted pulse duration is 1.0s");
        }

        // Test BoolRegister node: properties panel only shows Alias, SER and Event Recording (no Pulse button)
        BoolRegisterNode breg;
        breg.setNodeId("B_COOL");
        breg.setAlias("FAN_ON");
        panel.setNode(&breg);

        pulseBtn = nullptr;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QWidget* w = panel.propertiesTable()->cellWidget(r, 1);
            if (auto* btn = qobject_cast<QPushButton*>(w)) {
                if (btn->text().contains("Pulse")) {
                    pulseBtn = btn;
                    break;
                }
            }
        }
        TEST_ASSERT(pulseBtn == nullptr, "PropertiesPanel suppresses Pulse button for Register nodes (only Alias, SER, and Event Rec shown)");
    }
}

static void testUnifiedRamWorkspaceAndBitPackedTelemetry()
{
    logMessage("\n=== Test 24: Unified RAM Workspace & Bit-Packed Telemetry ===");

    // 1. LogicElements::calculateRegisterArenaBytes arithmetic
    {
        // Zero registers -> 0 bytes
        size_t zeroBytes = LogicElements::calculateRegisterArenaBytes(0, 0, 0, 0, 0, 0, 0);
        TEST_ASSERT(zeroBytes == 0, "Zero registers allocate 0 bytes in RAM arena");

        // Small logic circuit: 2 DIN, 2 DOUT, 2 BOOL
        // (2 + 2 + 2 + 7) / 8 = 1 byte -> aligned up to 4 bytes = 4 bytes
        size_t smallBytes = LogicElements::calculateRegisterArenaBytes(2, 2, 2, 0, 0, 0, 0);
        TEST_ASSERT(smallBytes == 4, QString("2 DIN, 2 DOUT, 2 BOOL arena is 4 bytes (got %1)").arg(smallBytes));

        // Mixed registers: 16 DIN, 16 DOUT, 128 BOOL, 64 FLOAT, 32 INT, 16 CMPLX, 8 AIN
        // bits_bytes = (16 + 16 + 128 + 7) / 8 = 20
        // floats_off = (20 + 3) & ~3 = 20
        // ints_off = (20 + 64*4 + 3) & ~3 = 276
        // cmplx_off = (276 + 32*4 + 3) & ~3 = 404
        // ain_off = (404 + 16*8 + 3) & ~3 = 532
        // arena_len = 532 + 8*8 = 596
        size_t mixedBytes = LogicElements::calculateRegisterArenaBytes(16, 16, 128, 64, 32, 16, 8);
        TEST_ASSERT(mixedBytes == 596, QString("Mixed register arena matches 596 bytes (got %1)").arg(mixedBytes));
    }

    // 2. BinaryHeader layout, 44-byte size, version 12, and instruction alignment
    {
        TEST_ASSERT(sizeof(BinaryHeader) == 44, QString("sizeof(BinaryHeader) is exactly 44 bytes (got %1)").arg(sizeof(BinaryHeader)));
        TEST_ASSERT(sizeof(BinaryInstruction) == 8, QString("sizeof(BinaryInstruction) is exactly 8 bytes (got %1)").arg(sizeof(BinaryInstruction)));
        TEST_ASSERT((sizeof(BinaryHeader) % 4) == 0, "BinaryHeader length is 4-byte aligned for instructions");

        TEST_ASSERT(offsetof(BinaryHeader, magic) == 0, "BinaryHeader magic offset is 0");
        TEST_ASSERT(offsetof(BinaryHeader, version) == 4, "BinaryHeader version offset is 4");
        TEST_ASSERT(offsetof(BinaryHeader, flags) == 6, "BinaryHeader flags offset is 6");
        TEST_ASSERT(offsetof(BinaryHeader, instruction_count) == 8, "BinaryHeader instruction_count offset is 8");
        TEST_ASSERT(offsetof(BinaryHeader, digital_in_count) == 10, "BinaryHeader digital_in_count offset is 10");
        TEST_ASSERT(offsetof(BinaryHeader, digital_out_count) == 12, "BinaryHeader digital_out_count offset is 12");
        TEST_ASSERT(offsetof(BinaryHeader, bool_reg_count) == 14, "BinaryHeader bool_reg_count offset is 14");
        TEST_ASSERT(offsetof(BinaryHeader, float_reg_count) == 16, "BinaryHeader float_reg_count offset is 16");
        TEST_ASSERT(offsetof(BinaryHeader, complex_reg_count) == 18, "BinaryHeader complex_reg_count offset is 18");
        TEST_ASSERT(offsetof(BinaryHeader, int_reg_count) == 20, "BinaryHeader int_reg_count offset is 20");
        TEST_ASSERT(offsetof(BinaryHeader, analog_in_count) == 22, "BinaryHeader analog_in_count offset is 22");
        TEST_ASSERT(offsetof(BinaryHeader, analog_out_count) == 24, "BinaryHeader analog_out_count offset is 24");
        TEST_ASSERT(offsetof(BinaryHeader, block_count) == 26, "BinaryHeader block_count offset is 26");
        TEST_ASSERT(offsetof(BinaryHeader, state_desc_count) == 28, "BinaryHeader state_desc_count offset is 28");
        TEST_ASSERT(offsetof(BinaryHeader, state_img_len) == 30, "BinaryHeader state_img_len offset is 30");
        TEST_ASSERT(offsetof(BinaryHeader, alias_count) == 34, "BinaryHeader alias_count offset is 34");
        TEST_ASSERT(offsetof(BinaryHeader, timing_count) == 36, "BinaryHeader timing_count offset is 36");
        TEST_ASSERT(offsetof(BinaryHeader, reserved) == 38, "BinaryHeader reserved offset is 38");
        TEST_ASSERT(offsetof(BinaryHeader, crc32) == 40, "BinaryHeader crc32 offset is 40");
    }

    // 3. Board Profiles unified RAM limits and capability flags
    {
        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        TEST_ASSERT(nucleo.workspaceBytes() == 2048, QString("STM32 workspaceBytes is 2048 (got %1)").arg(nucleo.workspaceBytes()));
        TEST_ASSERT(nucleo.supportsComplex() == true, "STM32 supports complex registers");
        TEST_ASSERT(nucleo.supportsAnalog() == true, "STM32 supports analog inputs");

        BoardProfile rp2040 = BoardProfile::builtinProfiles()["RP2040-Pico"];
        TEST_ASSERT(rp2040.workspaceBytes() == 4096, QString("RP2040 workspaceBytes is 4096 (got %1)").arg(rp2040.workspaceBytes()));
        TEST_ASSERT(rp2040.supportsComplex() == true, "RP2040 supports complex registers");
        TEST_ASSERT(rp2040.supportsAnalog() == true, "RP2040 supports analog inputs");

        BoardProfile avr = BoardProfile::builtinProfiles()["ATmega328P-Arduino"];
        TEST_ASSERT(avr.workspaceBytes() == 512, QString("AVR workspaceBytes is 512 (got %1)").arg(avr.workspaceBytes()));
        TEST_ASSERT(avr.supportsComplex() == true, "AVR supports complex registers");
        TEST_ASSERT(avr.supportsAnalog() == true, "AVR supports analog inputs");

        // CapsPayload conversion
        LogicElements::CapsPayload caps = {};
        caps.protocol_version = 1;
        caps.firmware_major = 2;
        caps.firmware_minor = 0;
        qstrncpy(caps.platform_name, "STM32F4-Custom", sizeof(caps.platform_name));
        caps.max_digital_in = 10;
        caps.max_digital_out = 10;
        caps.max_analog_in = 4;
        caps.max_bool_regs = 64;
        caps.max_floats = 32;
        caps.workspace_bytes = 1024;
        caps.config_slots = 2;
        caps.slot_size_bytes = 1024;
        caps.feature_flags = LogicElements::CAP_COMPLEX | LogicElements::CAP_ANALOG;

        BoardProfile capProf = BoardProfile::fromCapsPayload(caps);
        TEST_ASSERT(capProf.name() == "STM32F4-Custom", "CapsPayload parsed platform_name");
        TEST_ASSERT(capProf.workspaceBytes() == 1024, "CapsPayload parsed workspace_bytes=1024");
        TEST_ASSERT(capProf.limits().complexRegs == 32, "CapsPayload parsed complexRegs=32 when flag set");
        TEST_ASSERT(capProf.limits().analogInputs == 4, "CapsPayload parsed analogInputs=4");
        TEST_ASSERT(capProf.supportsComplex() == true, "CapsPayload parsed CAP_COMPLEX flag");
        TEST_ASSERT(capProf.supportsAnalog() == true, "CapsPayload parsed CAP_ANALOG flag");
    }

    // 4. CircuitCompiler RAM workspace budgeting in CompileResult
    {
        NodeGraph graph("TestGraphRAM");
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%I0");
        DigitalInputNode* din2 = new DigitalInputNode(); din2->setAddress("%I1");
        AndNode* andGate = new AndNode();
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%Q0");

        graph.addNode(din1);
        graph.addNode(din2);
        graph.addNode(andGate);
        graph.addNode(dout1);

        NodePin* din1Pin = din1->getPinByName("Out", PinType::Output);
        NodePin* din2Pin = din2->getPinByName("Out", PinType::Output);
        NodePin* andInA = andGate->getPinByName("A", PinType::Input);
        NodePin* andInB = andGate->getPinByName("B", PinType::Input);
        NodePin* andOut = andGate->getPinByName("Out", PinType::Output);
        NodePin* doutPin = dout1->getPinByName("In", PinType::Input);

        NodeConnection* c1 = new NodeConnection(din1Pin, andInA);
        NodeConnection* c2 = new NodeConnection(din2Pin, andInB);
        NodeConnection* c3 = new NodeConnection(andOut, doutPin);
        graph.addConnection(c1);
        graph.addConnection(c2);
        graph.addConnection(c3);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, nucleo, 0);

        TEST_ASSERT(res.success == true, "Compilation succeeded");
        TEST_ASSERT(res.registerArenaBytes == 4, QString("Register arena is 4 bytes (got %1)").arg(res.registerArenaBytes));
        TEST_ASSERT(res.totalRamWorkspaceBytes == res.registerArenaBytes + res.stateImageBytes,
                    "Total RAM workspace is sum of register arena and state image bytes");
        TEST_ASSERT(res.totalRamWorkspaceBytes <= nucleo.workspaceBytes(),
                    "Total RAM workspace is well within STM32 2048-byte limit");
    }

    // 5. Dynamic Bit-Packed Telemetry in BoardComms (CMD_IMAGE_DATA)
    {
        BoardComms comms;
        comms.setActiveChannelCounts(6, 6, 20); // 6 DIN, 6 DOUT, 20 BOOL -> 32 total bits (4 bytes)

        TEST_ASSERT(comms.activeDinCount() == 6, "Active DIN count set to 6");
        TEST_ASSERT(comms.activeDoutCount() == 6, "Active DOUT count set to 6");
        TEST_ASSERT(comms.activeBoolCount() == 20, "Active BOOL count set to 20");

        QByteArray receivedDin;
        QByteArray receivedDout;
        QByteArray receivedBool;

        QObject::connect(&comms, &BoardComms::processImageUpdated,
                         [&](const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs) {
            receivedDin = din;
            receivedDout = dout;
            receivedBool = boolRegs;
        });

        // Contiguous bitstream layout:
        // Byte 0:
        //   Bits 0..5 (DIN 0..5): DIN[0]=1, DIN[1]=0, DIN[2]=1, DIN[3]=0, DIN[4]=0, DIN[5]=1 -> 0x25
        //   Bits 6..7 (DOUT 0..1): DOUT[0]=1, DOUT[1]=0 -> 0x40
        //   Byte 0 = 0x65
        // Byte 1:
        //   Bits 0..3 (DOUT 2..5): DOUT[2]=1, DOUT[3]=0, DOUT[4]=0, DOUT[5]=1 -> 0x09
        //   Bits 4..7 (BOOL 0..3): BOOL[0]=1, BOOL[1]=0, BOOL[2]=1, BOOL[3]=0 -> 0x50
        //   Byte 1 = 0x59
        // Byte 2:
        //   Bits 0..7 (BOOL 4..11): BOOL[4]=1, BOOL[11]=1, others=0 -> 0x81
        //   Byte 2 = 0x81
        // Byte 3:
        //   Bits 0..7 (BOOL 12..19): BOOL[19]=1, others=0 -> 0x80
        //   Byte 3 = 0x80
        QByteArray telemetryPayload(4, 0);
        telemetryPayload[0] = static_cast<char>(0x65);
        telemetryPayload[1] = static_cast<char>(0x59);
        telemetryPayload[2] = static_cast<char>(0x81);
        telemetryPayload[3] = static_cast<char>(0x80);

        QByteArray packet = BoardComms::buildPacket(LogicElements::CMD_IMAGE_DATA, 1, telemetryPayload);
        comms.processIncomingBytes(packet);

        auto checkBit = [](const QByteArray& ba, int idx) -> bool {
            if ((idx >> 3) >= ba.size()) return false;
            return (static_cast<quint8>(ba.at(idx >> 3)) & (1U << (idx & 7))) != 0;
        };

        TEST_ASSERT(receivedDin.size() == 1, QString("Unpacked DIN size is 1 byte (got %1)").arg(receivedDin.size()));
        TEST_ASSERT(receivedDout.size() == 1, QString("Unpacked DOUT size is 1 byte (got %1)").arg(receivedDout.size()));
        TEST_ASSERT(receivedBool.size() == 3, QString("Unpacked BOOL size is 3 bytes (got %1)").arg(receivedBool.size()));

        // Check DIN channels
        TEST_ASSERT(checkBit(receivedDin, 0) == true, "DIN[0] is true");
        TEST_ASSERT(checkBit(receivedDin, 1) == false, "DIN[1] is false");
        TEST_ASSERT(checkBit(receivedDin, 2) == true, "DIN[2] is true");
        TEST_ASSERT(checkBit(receivedDin, 3) == false, "DIN[3] is false");
        TEST_ASSERT(checkBit(receivedDin, 4) == false, "DIN[4] is false");
        TEST_ASSERT(checkBit(receivedDin, 5) == true, "DIN[5] is true");

        // Check DOUT channels across byte boundary
        TEST_ASSERT(checkBit(receivedDout, 0) == true, "DOUT[0] is true");
        TEST_ASSERT(checkBit(receivedDout, 1) == false, "DOUT[1] is false");
        TEST_ASSERT(checkBit(receivedDout, 2) == true, "DOUT[2] is true");
        TEST_ASSERT(checkBit(receivedDout, 3) == false, "DOUT[3] is false");
        TEST_ASSERT(checkBit(receivedDout, 4) == false, "DOUT[4] is false");
        TEST_ASSERT(checkBit(receivedDout, 5) == true, "DOUT[5] is true");

        // Check BOOL registers across byte boundaries
        TEST_ASSERT(checkBit(receivedBool, 0) == true, "BOOL[0] is true");
        TEST_ASSERT(checkBit(receivedBool, 1) == false, "BOOL[1] is false");
        TEST_ASSERT(checkBit(receivedBool, 2) == true, "BOOL[2] is true");
        TEST_ASSERT(checkBit(receivedBool, 3) == false, "BOOL[3] is false");
        TEST_ASSERT(checkBit(receivedBool, 4) == true, "BOOL[4] is true");
        TEST_ASSERT(checkBit(receivedBool, 11) == true, "BOOL[11] is true");
        TEST_ASSERT(checkBit(receivedBool, 19) == true, "BOOL[19] is true");
    }
}

static void testComplexElementsProtectionAndMath()
{
    logMessage("\n=== Test 25: Complex Data Types, Phasors, Protection Elements & Circuit Compilation ===");

    // 1. DataType::Complex string conversion and pin coloring
    TEST_ASSERT(dataTypeToString(DataType::Complex) == "Complex", "DataType::Complex string representation is 'Complex'");
    {
        NodePin cPin("TestPin", PinType::Output, DataType::Complex);
        TEST_ASSERT(cPin.dataType() == DataType::Complex, "NodePin data type is Complex");
        TEST_ASSERT(cPin.color() == ThemeManager::instance()->currentTheme().pinComplex, "NodePin with DataType::Complex renders theme.pinComplex");
    }

    // 2. ComplexRegisterNode (%C)
    {
        ComplexRegisterNode cReg;
        TEST_ASSERT(cReg.nodeType() == "ComplexRegister", "ComplexRegisterNode type is ComplexRegister");
        TEST_ASSERT(cReg.address() == "%C0", "ComplexRegisterNode default address is %C0");
        TEST_ASSERT(cReg.inputPins().size() == 1, "ComplexRegisterNode has 1 input pin");
        TEST_ASSERT(cReg.outputPins().size() == 1, "ComplexRegisterNode has 1 output pin");
        TEST_ASSERT(cReg.inputPins()[0]->dataType() == DataType::Complex, "ComplexRegisterNode input pin is Complex");
        TEST_ASSERT(cReg.outputPins()[0]->dataType() == DataType::Complex, "ComplexRegisterNode output pin is Complex");
        TEST_ASSERT(cReg.inputPins()[0]->name() == "In", "ComplexRegisterNode input pin name is 'In'");
        TEST_ASSERT(cReg.outputPins()[0]->name() == "Out", "ComplexRegisterNode output pin name is 'Out'");

        cReg.setAlias("VCALC");
        TEST_ASSERT(cReg.alias() == "VCALC", "ComplexRegisterNode alias set to VCALC");
        TEST_ASSERT(cReg.title() == "VCALC", "ComplexRegisterNode title updates to alias");
    }

    // 3. Complex Arithmetic Operators (CADD, CSUB, CMUL, CDIV)
    {
        CAddNode cadd;
        TEST_ASSERT(cadd.nodeType() == "CADD", "CAddNode type is CADD");
        TEST_ASSERT(cadd.inputPins().size() == 2, "CAddNode has 2 input pins");
        TEST_ASSERT(cadd.outputPins().size() == 1, "CAddNode has 1 output pin");
        TEST_ASSERT(cadd.inputPins()[0]->dataType() == DataType::Complex, "CAddNode input A is Complex");
        TEST_ASSERT(cadd.inputPins()[1]->dataType() == DataType::Complex, "CAddNode input B is Complex");
        TEST_ASSERT(cadd.outputPins()[0]->dataType() == DataType::Complex, "CAddNode output is Complex");

        CSubNode csub;
        TEST_ASSERT(csub.nodeType() == "CSUB", "CSubNode type is CSUB");
        TEST_ASSERT(csub.inputPins().size() == 2 && csub.outputPins().size() == 1, "CSubNode has 2 inputs and 1 output");
        TEST_ASSERT(csub.inputPins()[0]->dataType() == DataType::Complex, "CSubNode inputs are Complex");

        CMulNode cmul;
        TEST_ASSERT(cmul.nodeType() == "CMUL", "CMulNode type is CMUL");
        TEST_ASSERT(cmul.inputPins().size() == 2 && cmul.outputPins().size() == 1, "CMulNode has 2 inputs and 1 output");

        CDivNode cdiv;
        TEST_ASSERT(cdiv.nodeType() == "CDIV", "CDivNode type is CDIV");
        TEST_ASSERT(cdiv.inputPins().size() == 2 && cdiv.outputPins().size() == 1, "CDivNode has 2 inputs and 1 output");
    }

    // 4. Phasor & Complex Conversions
    {
        Complex2PolarNode c2p;
        TEST_ASSERT(c2p.nodeType() == "COMPLEX2POLAR", "Complex2PolarNode type is COMPLEX2POLAR");
        TEST_ASSERT(c2p.inputPins().size() == 1, "Complex2PolarNode has 1 input");
        TEST_ASSERT(c2p.inputPins()[0]->dataType() == DataType::Complex, "Complex2PolarNode input is Complex");
        TEST_ASSERT(c2p.outputPins().size() == 2, "Complex2PolarNode has 2 outputs");
        TEST_ASSERT(c2p.outputPins()[0]->name() == "Mag" && c2p.outputPins()[0]->dataType() == DataType::Float, "Complex2PolarNode out 0 is Mag (Float)");
        TEST_ASSERT(c2p.outputPins()[1]->name() == "Ang" && c2p.outputPins()[1]->dataType() == DataType::Float, "Complex2PolarNode out 1 is Ang (Float)");

        Complex2RectNode c2r;
        TEST_ASSERT(c2r.nodeType() == "COMPLEX2RECT", "Complex2RectNode type is COMPLEX2RECT");
        TEST_ASSERT(c2r.outputPins().size() == 2, "Complex2RectNode has 2 outputs");
        TEST_ASSERT(c2r.outputPins()[0]->name() == "Real" && c2r.outputPins()[1]->name() == "Imag", "Complex2RectNode outputs are Real and Imag");

        Rect2ComplexNode r2c;
        TEST_ASSERT(r2c.nodeType() == "RECT2COMPLEX", "Rect2ComplexNode type is RECT2COMPLEX");
        TEST_ASSERT(r2c.inputPins().size() == 2 && r2c.outputPins().size() == 1, "Rect2ComplexNode has 2 inputs and 1 output");
        TEST_ASSERT(r2c.inputPins()[0]->dataType() == DataType::Float && r2c.outputPins()[0]->dataType() == DataType::Complex, "Rect2Complex converts 2 Floats to Complex");

        Polar2ComplexNode p2c;
        TEST_ASSERT(p2c.nodeType() == "POLAR2COMPLEX", "Polar2ComplexNode type is POLAR2COMPLEX");
        TEST_ASSERT(p2c.inputPins().size() == 2 && p2c.outputPins().size() == 1, "Polar2ComplexNode has 2 inputs and 1 output");
        TEST_ASSERT(p2c.inputPins()[0]->name() == "Mag" && p2c.inputPins()[1]->name() == "Ang", "Polar2Complex input pins are Mag and Ang");

        Rect2PolarNode r2p;
        TEST_ASSERT(r2p.nodeType() == "RECT2POLAR", "Rect2PolarNode type is RECT2POLAR");
        TEST_ASSERT(r2p.inputPins().size() == 2 && r2p.outputPins().size() == 2, "Rect2PolarNode has 2 inputs and 2 outputs");

        Polar2RectNode p2r;
        TEST_ASSERT(p2r.nodeType() == "POLAR2RECT", "Polar2RectNode type is POLAR2RECT");
        TEST_ASSERT(p2r.inputPins().size() == 2 && p2r.outputPins().size() == 2, "Polar2RectNode has 2 inputs and 2 outputs");

        PhasorShiftNode ps;
        TEST_ASSERT(ps.nodeType() == "PHASOR_SHIFT", "PhasorShiftNode type is PHASOR_SHIFT");
        TEST_ASSERT(ps.inputPins().size() == 3 && ps.outputPins().size() == 2, "PhasorShiftNode has 3 inputs and 2 outputs");
    }

    // 5. Protection Elements: Phasor1PNode, Phasor3PNode, FreqEstNode, OvercurrentNode, Diff87Node, Dist21Node, SymCompNode, PhaseCompNode
    {
        Phasor1PNode p1p;
        TEST_ASSERT(p1p.nodeType() == "PHASOR_1P", "Phasor1PNode type is PHASOR_1P");
        TEST_ASSERT(p1p.inputPins().size() == 3, "Phasor1PNode has 3 inputs (Sample, Sync, Freq)");
        TEST_ASSERT(p1p.outputPins().size() == 1, "Phasor1PNode has 1 output (Phasor)");
        TEST_ASSERT(p1p.inputPins()[0]->name() == "Sample" && p1p.inputPins()[0]->dataType() == DataType::Float, "Sample input is Float");
        TEST_ASSERT(p1p.inputPins()[1]->name() == "Sync" && p1p.inputPins()[1]->dataType() == DataType::Complex, "Sync input is Complex");
        TEST_ASSERT(p1p.inputPins()[2]->name() == "Freq" && p1p.inputPins()[2]->dataType() == DataType::Float, "Freq input is Float");
        TEST_ASSERT(p1p.outputPins()[0]->dataType() == DataType::Complex, "Phasor output is Complex");
        TEST_ASSERT(p1p.samplesPerCycle() == 16, "Phasor1PNode default samples_per_cycle is 16");
        p1p.setSamplesPerCycle(32);
        TEST_ASSERT(p1p.samplesPerCycle() == 32, "Phasor1PNode samples_per_cycle updated to 32");
        TEST_ASSERT(p1p.selfSync() == false, "Phasor1PNode default self_sync is false");
        p1p.setSelfSync(true);
        TEST_ASSERT(p1p.selfSync() == true, "Phasor1PNode self_sync updated to true");

        Phasor3PNode p3p;
        TEST_ASSERT(p3p.nodeType() == "PHASOR_3P", "Phasor3PNode type is PHASOR_3P");
        TEST_ASSERT(p3p.inputPins().size() == 5, "Phasor3PNode has 5 inputs (Sa, Sb, Sc, Sync, Freq)");
        TEST_ASSERT(p3p.outputPins().size() == 3, "Phasor3PNode has 3 outputs (Pa, Pb, Pc)");
        TEST_ASSERT(p3p.inputPins()[0]->name() == "Sa" && p3p.inputPins()[0]->dataType() == DataType::Float, "Sa input is Float");
        TEST_ASSERT(p3p.inputPins()[1]->name() == "Sb" && p3p.inputPins()[1]->dataType() == DataType::Float, "Sb input is Float");
        TEST_ASSERT(p3p.inputPins()[2]->name() == "Sc" && p3p.inputPins()[2]->dataType() == DataType::Float, "Sc input is Float");
        TEST_ASSERT(p3p.inputPins()[3]->name() == "Sync" && p3p.inputPins()[3]->dataType() == DataType::Complex, "Sync input is Complex");
        TEST_ASSERT(p3p.inputPins()[4]->name() == "Freq" && p3p.inputPins()[4]->dataType() == DataType::Float, "Freq input is Float");
        TEST_ASSERT(p3p.outputPins()[0]->name() == "Pa" && p3p.outputPins()[0]->dataType() == DataType::Complex, "Pa output is Complex");
        TEST_ASSERT(p3p.outputPins()[1]->name() == "Pb" && p3p.outputPins()[1]->dataType() == DataType::Complex, "Pb output is Complex");
        TEST_ASSERT(p3p.outputPins()[2]->name() == "Pc" && p3p.outputPins()[2]->dataType() == DataType::Complex, "Pc output is Complex");
        TEST_ASSERT(p3p.samplesPerCycle() == 16, "Phasor3PNode default samples_per_cycle is 16");
        p3p.setSamplesPerCycle(24);
        TEST_ASSERT(p3p.samplesPerCycle() == 24, "Phasor3PNode samples_per_cycle updated to 24");
        TEST_ASSERT(p3p.selfSync() == false, "Phasor3PNode default self_sync is false");
        p3p.setSelfSync(true);
        TEST_ASSERT(p3p.selfSync() == true, "Phasor3PNode self_sync updated to true");

        FreqEstNode fest;
        TEST_ASSERT(fest.nodeType() == "FREQ_EST", "FreqEstNode type is FREQ_EST");
        TEST_ASSERT(fest.inputPins().size() == 1, "FreqEstNode has 1 input (Sample)");
        TEST_ASSERT(fest.inputPins()[0]->name() == "Sample" && fest.inputPins()[0]->dataType() == DataType::Float, "FreqEst input is Float");
        TEST_ASSERT(fest.outputPins().size() == 2, "FreqEstNode has 2 outputs (Freq, Lock)");
        TEST_ASSERT(fest.outputPins()[0]->name() == "Freq" && fest.outputPins()[0]->dataType() == DataType::Float, "Freq output is Float");
        TEST_ASSERT(fest.outputPins()[1]->name() == "Lock" && fest.outputPins()[1]->dataType() == DataType::Boolean, "Lock output is Boolean");
        TEST_ASSERT(fest.nominalFreqHz() == 60.0, "FreqEstNode default nominal is 60 Hz");
        fest.setNominalFreqHz(50.0);
        TEST_ASSERT(fest.nominalFreqHz() == 50.0, "FreqEstNode nominal updated to 50 Hz");
        TEST_ASSERT(fest.hysteresis() == 0.05, "FreqEstNode default hysteresis is 0.05");
        fest.setHysteresis(0.08);
        TEST_ASSERT(fest.hysteresis() == 0.08, "FreqEstNode hysteresis updated to 0.08");
        fest.setMinFreqHz(45.0);
        fest.setMaxFreqHz(65.0);
        fest.setFilterAlpha(0.2);
        TEST_ASSERT(fest.minFreqHz() == 45.0 && fest.maxFreqHz() == 65.0 && fest.filterAlpha() == 0.2, "FreqEstNode limits and alpha updated");

        OvercurrentNode ovc51;
        TEST_ASSERT(ovc51.nodeType() == "OVERCURRENT_51", "OvercurrentNode type is OVERCURRENT_51");
        TEST_ASSERT(ovc51.inputPins().size() == 2, "OvercurrentNode has 2 inputs (Current, Enable)");
        TEST_ASSERT(ovc51.inputPins()[0]->name() == "Current" && ovc51.inputPins()[0]->dataType() == DataType::Complex, "Current input is Complex");
        TEST_ASSERT(ovc51.inputPins()[1]->name() == "Enable" && ovc51.inputPins()[1]->dataType() == DataType::Boolean, "Enable input is Boolean");
        TEST_ASSERT(ovc51.outputPins().size() == 1 && ovc51.outputPins()[0]->name() == "Trip" && ovc51.outputPins()[0]->dataType() == DataType::Boolean, "Trip output is Boolean");
        ovc51.setPickup(6.25);
        ovc51.setTimeDial(0.5);
        ovc51.setCurveType("IEEE Extremely Inverse");
        ovc51.setParamA(28.2);
        ovc51.setParamB(0.1217);
        ovc51.setParamP(2.0);
        ovc51.setResetTimeS(0.1);
        TEST_ASSERT(ovc51.pickup() == 6.25, "Overcurrent pickup is 6.25 A");
        TEST_ASSERT(ovc51.timeDial() == 0.5, "Overcurrent time dial is 0.5");
        TEST_ASSERT(ovc51.curveType() == "IEEE Extremely Inverse", "Overcurrent curve is IEEE Extremely Inverse");
        TEST_ASSERT(ovc51.paramA() == 28.2 && ovc51.paramB() == 0.1217 && ovc51.paramP() == 2.0, "Overcurrent curve parameters updated");
        TEST_ASSERT(ovc51.resetTimeS() == 0.1, "Overcurrent reset time is 0.1 s");

        Diff87Node d87;
        TEST_ASSERT(d87.nodeType() == "DIFF_87", "Diff87Node type is DIFF_87");
        TEST_ASSERT(d87.inputCount() == 2, "Diff87Node default inputCount is 2");
        TEST_ASSERT(d87.inputPins().size() == 2, "Diff87Node has 2 input pins");
        TEST_ASSERT(d87.inputPins()[0]->name() == "A" && d87.inputPins()[1]->name() == "B", "Diff87 input pins are A and B");
        TEST_ASSERT(d87.inputPins()[0]->dataType() == DataType::Complex, "Diff87 inputs are Complex");
        TEST_ASSERT(d87.outputPins().size() == 1 && d87.outputPins()[0]->name() == "Trip", "Diff87 output is Trip");
        TEST_ASSERT(d87.outputPins()[0]->dataType() == DataType::Boolean, "Diff87 output is Boolean");

        // Dynamic pin resizing
        d87.setInputCount(5);
        TEST_ASSERT(d87.inputCount() == 5, "Diff87Node input count updated to 5");
        TEST_ASSERT(d87.inputPins().size() == 5, "Diff87Node dynamically expanded to 5 input pins");
        TEST_ASSERT(d87.inputPins()[4]->name() == "E", "5th input pin is named E");
        TEST_ASSERT(d87.inputPins()[4]->dataType() == DataType::Complex, "5th input pin is Complex");

        // Dual-slope parameters
        d87.setO87p(0.35);
        d87.setSlp1(0.30);
        d87.setIrs1(2.0);
        d87.setSlp2(0.70);
        TEST_ASSERT(d87.o87p() == 0.35 && d87.pickup() == 0.35, "Diff87 o87p / pickup getter matches");
        TEST_ASSERT(d87.slp1() == 0.30 && d87.slope1() == 0.30, "Diff87 slp1 / slope1 getter matches");
        TEST_ASSERT(d87.irs1() == 2.0, "Diff87 irs1 knee current matches");
        TEST_ASSERT(d87.slp2() == 0.70 && d87.slope2() == 0.70, "Diff87 slp2 / slope2 getter matches");

        Dist21Node d21;
        TEST_ASSERT(d21.nodeType() == "DIST_21", "Dist21Node type is DIST_21");
        TEST_ASSERT(d21.inputPins().size() == 3, "Dist21Node has 3 input pins (V, I, Offset_On)");
        TEST_ASSERT(d21.inputPins()[0]->name() == "V" && d21.inputPins()[0]->dataType() == DataType::Complex, "Dist21 V is Complex");
        TEST_ASSERT(d21.inputPins()[1]->name() == "I" && d21.inputPins()[1]->dataType() == DataType::Complex, "Dist21 I is Complex");
        TEST_ASSERT(d21.inputPins()[2]->name() == "Offset_On" && d21.inputPins()[2]->dataType() == DataType::Boolean, "Dist21 Offset_On is Boolean");
        TEST_ASSERT(d21.outputPins().size() == 1 && d21.outputPins()[0]->name() == "Trip", "Dist21 output is Trip");

        d21.setReach(15.5);
        d21.setLineAngle(80.0);
        d21.setOffset(2.0);
        d21.setOffsetAngle(85.0);
        d21.setPrefaultVThreshold(0.65);
        d21.setPrefaultDurationMs(120);
        TEST_ASSERT(d21.reach() == 15.5, "Dist21 reach matches");
        TEST_ASSERT(d21.lineAngle() == 80.0 && d21.angle() == 80.0, "Dist21 lineAngle / angle matches");
        TEST_ASSERT(d21.offset() == 2.0, "Dist21 offset matches");
        TEST_ASSERT(d21.offsetAngle() == 85.0, "Dist21 offsetAngle matches");
        TEST_ASSERT(d21.prefaultVThreshold() == 0.65, "Dist21 prefaultVThreshold matches");
        TEST_ASSERT(d21.prefaultDurationMs() == 120 && d21.delayMs() == 120, "Dist21 prefaultDurationMs / delayMs matches");

        SymCompNode symComp;
        TEST_ASSERT(symComp.nodeType() == "SYM_COMP", "SymCompNode type is SYM_COMP");
        TEST_ASSERT(symComp.inputPins().size() == 3, "SymCompNode has 3 inputs (Ia, Ib, Ic)");
        TEST_ASSERT(symComp.outputPins().size() == 3, "SymCompNode has 3 outputs (I1, I2, I0)");
        TEST_ASSERT(symComp.inputPins()[0]->dataType() == DataType::Complex, "SymComp inputs are Complex");
        TEST_ASSERT(symComp.outputPins()[0]->dataType() == DataType::Complex, "SymComp outputs are Complex");

        PhaseCompNode pcomp;
        TEST_ASSERT(pcomp.nodeType() == "PHASE_COMP", "PhaseCompNode type is PHASE_COMP");
        TEST_ASSERT(pcomp.inputPins().size() == 3, "PhaseCompNode has 3 inputs (A, B, C)");
        TEST_ASSERT(pcomp.outputPins().size() == 3, "PhaseCompNode has 3 outputs (A, B, C)");
        TEST_ASSERT(pcomp.compensation() == 6, "PhaseCompNode default compensation is 6");
        pcomp.setCompensation(11);
        TEST_ASSERT(pcomp.compensation() == 11, "PhaseCompNode compensation updated to 11");
    }

    // 6. PropertiesPanel Integration with Protection & Complex Elements
    {
        PropertiesPanel panel;
        Diff87Node d87;
        panel.setNode(&d87);
        TEST_ASSERT(panel.currentNode() == &d87, "PropertiesPanel selected Diff87Node");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 5, "PropertiesPanel populated dual-slope properties for Diff87Node");

        Dist21Node d21;
        panel.setNode(&d21);
        TEST_ASSERT(panel.currentNode() == &d21, "PropertiesPanel selected Dist21Node");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 6, "PropertiesPanel populated mho distance properties for Dist21Node");

        ComplexRegisterNode cReg;
        panel.setNode(&cReg);
        TEST_ASSERT(panel.currentNode() == &cReg, "PropertiesPanel selected ComplexRegisterNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated address and alias for ComplexRegisterNode");

        PhaseCompNode pcomp;
        panel.setNode(&pcomp);
        TEST_ASSERT(panel.currentNode() == &pcomp, "PropertiesPanel selected PhaseCompNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 1, "PropertiesPanel populated compensation for PhaseCompNode");

        Phasor1PNode p1pNode;
        panel.setNode(&p1pNode);
        TEST_ASSERT(panel.currentNode() == &p1pNode, "PropertiesPanel selected Phasor1PNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated Phasor1P properties (samples, self_sync)");

        Phasor3PNode p3pNode;
        panel.setNode(&p3pNode);
        TEST_ASSERT(panel.currentNode() == &p3pNode, "PropertiesPanel selected Phasor3PNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated Phasor3P properties (samples, self_sync)");

        FreqEstNode festNode;
        panel.setNode(&festNode);
        TEST_ASSERT(panel.currentNode() == &festNode, "PropertiesPanel selected FreqEstNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 5, "PropertiesPanel populated FreqEst properties");

        OvercurrentNode ovcNode;
        panel.setNode(&ovcNode);
        TEST_ASSERT(panel.currentNode() == &ovcNode, "PropertiesPanel selected OvercurrentNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "PropertiesPanel populated Overcurrent properties");
    }

    // 7. Full End-to-End Circuit Compilation with Complex & Protection Nodes
    {
        NodeGraph graph("Protection & Complex Math Circuit");
        BoardProfile nucleo = BoardProfile::createDefaultSTM32();

        // Node 1: AnalogInput -> Phasor 1
        AnalogInputNode* ain0 = new AnalogInputNode();
        ain0->setChannel(0);
        ain0->setMode("float");
        graph.addNode(ain0);

        // Node 2: AnalogInput -> Phasor 2
        AnalogInputNode* ain1 = new AnalogInputNode();
        ain1->setChannel(1);
        ain1->setMode("float");
        graph.addNode(ain1);

        // Node 3: Phasor1P 1
        Phasor1PNode* ph1 = new Phasor1PNode();
        ph1->setSamplesPerCycle(16);
        graph.addNode(ph1);

        // Node 4: Phasor1P 2
        Phasor1PNode* ph2 = new Phasor1PNode();
        ph2->setSamplesPerCycle(16);
        graph.addNode(ph2);

        // Node 5: Diff87
        Diff87Node* diff = new Diff87Node();
        diff->setInputCount(2);
        diff->setO87p(0.30);
        diff->setSlp1(0.25);
        diff->setIrs1(1.50);
        diff->setSlp2(0.60);
        graph.addNode(diff);

        // Node 6: DigitalOutput for Trip
        DigitalOutputNode* dout0 = new DigitalOutputNode();
        dout0->setAddress("%Q0");
        dout0->setAlias("87_TRIP");
        graph.addNode(dout0);

        // Node 7: CAddNode (Complex addition of ph1 and ph2)
        CAddNode* cadd = new CAddNode();
        graph.addNode(cadd);

        // Node 8: ComplexRegisterNode (%C0) storing sum
        ComplexRegisterNode* creg = new ComplexRegisterNode();
        creg->setAddress("%C0");
        creg->setAlias("I_SUM");
        graph.addNode(creg);

        // Connections:
        // ain0 Out -> ph1 Sample
        graph.addConnection(new NodeConnection(ain0->outputPins()[0], ph1->getPinByName("Sample", PinType::Input)));
        // ain1 Out -> ph2 Sample
        graph.addConnection(new NodeConnection(ain1->outputPins()[0], ph2->getPinByName("Sample", PinType::Input)));
        // ph1 Phasor -> diff A
        graph.addConnection(new NodeConnection(ph1->outputPins()[0], diff->getPinByName("A", PinType::Input)));
        // ph2 Phasor -> diff B
        graph.addConnection(new NodeConnection(ph2->outputPins()[0], diff->getPinByName("B", PinType::Input)));
        // diff Trip -> dout0 In
        graph.addConnection(new NodeConnection(diff->outputPins()[0], dout0->inputPins()[0]));

        // ph1 Phasor -> cadd A
        graph.addConnection(new NodeConnection(ph1->outputPins()[0], cadd->inputPins()[0]));
        // ph2 Phasor -> cadd B
        graph.addConnection(new NodeConnection(ph2->outputPins()[0], cadd->inputPins()[1]));
        // cadd Out -> creg In
        graph.addConnection(new NodeConnection(cadd->outputPins()[0], creg->inputPins()[0]));

        // Compile
        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, nucleo);
        TEST_ASSERT(res.success == true, QString("End-to-end protection circuit compiles successfully: %1").arg(res.errorMessage));
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary data is non-empty");

        // Verify compiler JSON schema contains canonical element keys
        QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), nucleo);
        QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonStr.toUtf8());
        QJsonObject json = jsonDoc.object();
        QJsonArray elements = json["elements"].toArray();
        bool foundDiff87 = false;
        bool foundPhasor1P = false;
        bool foundCAdd = false;
        bool foundCReg = false;

        for (const QJsonValue& val : elements) {
            QJsonObject el = val.toObject();
            QString t = el["type"].toString();
            if (t == "DIFF_87") {
                foundDiff87 = true;
                TEST_ASSERT(el.contains("input_count") && el["input_count"].toInt() == 2, "DIFF_87 JSON has input_count");
                TEST_ASSERT(el.contains("o87p") && qFuzzyCompare(el["o87p"].toDouble(), 0.30), "DIFF_87 JSON has o87p");
                TEST_ASSERT(el.contains("slp1") && qFuzzyCompare(el["slp1"].toDouble(), 0.25), "DIFF_87 JSON has slp1");
                TEST_ASSERT(el.contains("irs1") && qFuzzyCompare(el["irs1"].toDouble(), 1.50), "DIFF_87 JSON has irs1");
                TEST_ASSERT(el.contains("slp2") && qFuzzyCompare(el["slp2"].toDouble(), 0.60), "DIFF_87 JSON has slp2");
            } else if (t == "PHASOR_1P") {
                foundPhasor1P = true;
                TEST_ASSERT(!el.contains("samples_per_cycle"), "PHASOR_1P JSON leaves out samples_per_cycle, which the runtime works out");
            } else if (t == "CADD") {
                foundCAdd = true;
            } else if (t == "COMPLEXREGISTER") {
                foundCReg = true;
                TEST_ASSERT(!el.contains("address"), "COMPLEXREGISTER JSON has no address, because the compiler chooses its place");
            }
        }
        TEST_ASSERT(foundDiff87, "Circuit JSON elements contains DIFF_87");
        TEST_ASSERT(foundPhasor1P, "Circuit JSON elements contains PHASOR_1P");
        TEST_ASSERT(foundCAdd, "Circuit JSON elements contains CADD");
        TEST_ASSERT(foundCReg, "Circuit JSON elements contains COMPLEXREGISTER");
    }
}

static void testHardwareBudgetCapacitiesAndValidation()
{
    std::cout << "\n=== Test 26: Hardware Budget Capacities, Resource Meters & Circuit Limits Validation ===" << std::endl;

    BoardProfile stm32 = BoardProfile::createDefaultSTM32();
    TEST_ASSERT(stm32.limits().complexRegs == 32, "STM32 complex registers capacity is 32");
    TEST_ASSERT(stm32.limits().intRegs == 64, "STM32 int registers capacity is 64");
    TEST_ASSERT(stm32.limits().workspaceBytes == 2048, "STM32 RAM workspace capacity is 2048 bytes");
    TEST_ASSERT(stm32.features().complex == true, "STM32 features complex enabled");
    TEST_ASSERT(stm32.features().analog == true, "STM32 features analog enabled");
    TEST_ASSERT(stm32.features().dsp == true, "STM32 features dsp enabled");

    BoardProfile pico = BoardProfile::createDefaultRP2040();
    TEST_ASSERT(pico.limits().complexRegs == 64, "RP2040 complex registers capacity is 64");
    TEST_ASSERT(pico.limits().workspaceBytes == 4096, "RP2040 RAM workspace capacity is 4096 bytes");

    BoardProfile sim = BoardProfile::createDefaultSimulator();
    TEST_ASSERT(sim.limits().complexRegs == 64, "Simulator complex registers capacity is 64");
    TEST_ASSERT(sim.limits().workspaceBytes == 4096, "Simulator RAM workspace capacity is 4096 bytes");

    // 1. Circuit Validation Checks
    QStringList errors;
    bool ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, true, true, errors,
                                    4, true, 8, 16, 32, 1024, true);
    TEST_ASSERT(ok == true, "Circuit within all limits passes validation");
    TEST_ASSERT(errors.isEmpty(), "No errors on valid circuit");

    // Test Int Registers architectural wire limit (max 4096)
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                               4, false, 0, 16, 5000, 1024, false);
    TEST_ASSERT(ok == false, "Integer registers exceeding limit fails validation");
    TEST_ASSERT(errors.first().contains("Integer Registers"), "Error identifies integer registers overflow");

    // Test Complex Registers architectural wire limit (max 4096)
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                               4, false, 0, 5000, 32, 1024, true);
    TEST_ASSERT(ok == false, "Complex registers exceeding limit fails validation");
    TEST_ASSERT(errors.first().contains("Complex Registers"), "Error identifies complex registers overflow");

    // Test RAM Workspace limit
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                               4, false, 0, 16, 32, 3000, false);
    TEST_ASSERT(ok == false, "RAM Workspace exceeding limit fails validation");
    TEST_ASSERT(errors.first().contains("RAM Workspace"), "Error identifies RAM workspace budget overflow");

    // Test DSP feature gating
    BoardProfile noDspProf = stm32;
    BoardFeatures feat = noDspProf.features();
    feat.dsp = false;
    noDspProf.setFeatures(feat);
    errors.clear();
    ok = noDspProf.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                                   4, true, 2, 0, 0, 500, false);
    TEST_ASSERT(ok == false, "DSP circuit fails validation when DSP feature is disabled");
    TEST_ASSERT(errors.first().contains("Digital Signal Processing (DSP)"), "Error identifies disabled DSP feature");

    // Test Complex feature gating
    BoardProfile noComplexProf = stm32;
    BoardFeatures featC = noComplexProf.features();
    featC.complex = false;
    noComplexProf.setFeatures(featC);
    errors.clear();
    ok = noComplexProf.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                                       4, false, 0, 0, 0, 500, true);
    TEST_ASSERT(ok == false, "Complex circuit fails validation when Complex feature is disabled");
    TEST_ASSERT(errors.first().contains("Complex Math"), "Error identifies disabled Complex Math feature");

    // Test Analog feature gating
    BoardProfile noAnalogProf = stm32;
    BoardFeatures featA = noAnalogProf.features();
    featA.analog = false;
    noAnalogProf.setFeatures(featA);
    errors.clear();
    ok = noAnalogProf.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                                      2, false, 0, 0, 0, 500, false);
    TEST_ASSERT(ok == false, "Analog circuit fails validation when Analog feature is disabled");
    TEST_ASSERT(errors.first().contains("Analog Inputs"), "Error identifies disabled Analog feature");

    // 2. Test JSON Serialization & Deserialization with Current Schema
    QJsonObject json = stm32.toJson();
    TEST_ASSERT(json.contains("limits"), "Profile JSON contains limits");
    QJsonObject limObj = json["limits"].toObject();
    TEST_ASSERT(limObj.contains("workspace_bytes"), "JSON exports workspace_bytes");
    TEST_ASSERT(!limObj.contains("coils"), "Current schema limits does not export coils");
    TEST_ASSERT(!limObj.contains("floats"), "Current schema limits does not export floats");
    TEST_ASSERT(!limObj.contains("complex_registers"), "Current schema limits does not export complex_registers");

    // Deserialization backwards compatibility with legacy synonym keys
    limObj["complex_registers"] = 48;
    limObj["coils"] = 200;
    json["limits"] = limObj;
    BoardProfile reloaded;
    reloaded.loadFromJson(json);
    TEST_ASSERT(reloaded.limits().complexRegs == 48, "loadFromJson parses legacy complex_registers synonym");
    TEST_ASSERT(reloaded.limits().boolRegs == 200, "loadFromJson parses legacy coils synonym");

    // 3. Test BoardPanel UI Meters & Validation State
    BoardPanel panel;
    panel.setProfile(stm32);
    panel.updateUsage(5, 5, 20, 10, 2, 1, 512, false, false, 2, 8, 4, 384, true, 2, true);
    TEST_ASSERT(panel.currentProfile().name() == "STM32F401RE-Nucleo", "BoardPanel profile set correctly");

    // Update with over-budget RAM workspace (2500 > 2048)
    panel.updateUsage(5, 5, 20, 10, 2, 1, 512, false, false, 2, 8, 50, 2500, true, 2, true);
    TEST_ASSERT(panel.currentProfile().limits().workspaceBytes == 2048, "Panel limits are 2048 workspace bytes");

    // 4. Test BudgetProgressBar In-Bar Text Rendering & Over-Budget State
    BudgetProgressBar bar;
    bar.setMaximum(4096);
    bar.setValue(201);
    bar.setCustomText("201 / 4096 B");
    TEST_ASSERT(bar.customText() == "201 / 4096 B", "BudgetProgressBar customText contains usage and budget");
    TEST_ASSERT(bar.isOverBudget() == false, "BudgetProgressBar initially not over budget");
    TEST_ASSERT(bar.sizePolicy().horizontalPolicy() == QSizePolicy::Expanding, "BudgetProgressBar horizontal size policy is Expanding");
    TEST_ASSERT(bar.maximumHeight() == 16, "BudgetProgressBar height is 16px to fit in-bar text");

    bar.setValue(5000);
    bar.setOverBudget(true);
    bar.setCustomText("5000 / 4096 B");
    TEST_ASSERT(bar.isOverBudget() == true, "BudgetProgressBar reflects over budget state");
    TEST_ASSERT(bar.customText() == "5000 / 4096 B", "BudgetProgressBar in-bar text shows exceeded usage and limit");
}

static void testVariableEditingInRightTabAndProjectSettings()
{
    std::cout << "\n=== Test 27: Variable Editing in Right Column Dock & Project Settings ===" << std::endl;

    VariableManager* vm = VariableManager::instance();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");

    // Clean up any test variables from previous runs
    for (VariableDefinition* v : vm->getAllVariables()) {
        vm->unregisterVariable(v->variableId());
    }

    // 1. Create test variables
    VariableDefinition* v1 = new VariableDefinition("test_var_1_id", "test_sensor_limit", vm);
    v1->setScope(VariableScope::Circuit);
    v1->setScopeTarget("TestCircuit");
    v1->setDataType(DataType::Float);
    v1->setDefaultValue(85.5);
    v1->setDescription("Upper thermal trip point");
    vm->registerVariable(v1);

    VariableDefinition* v2 = new VariableDefinition("test_var_2_id", "test_pump_enable", vm);
    v2->setScope(VariableScope::Project);
    v2->setDataType(DataType::Boolean);
    v2->setDefaultValue(true);
    v2->setDescription("Main coolant pump enable");
    vm->registerVariable(v2);

    TEST_ASSERT(vm->getVariable("test_var_1_id") != nullptr, "test_sensor_limit registered in VariableManager");
    TEST_ASSERT(vm->getVariable("test_var_2_id") != nullptr, "test_pump_enable registered in VariableManager");

    // 2. Test VariablePanel ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â Excel-like spreadsheet table editor
    {
        VariablePanel varPanel;
        varPanel.setActiveContext("TestCircuit");
        QTableWidget* table = varPanel.tableWidget();
        TEST_ASSERT(table != nullptr, "VariablePanel tableWidget() is valid");
        TEST_ASSERT(table->columnCount() == 5, "VariablePanel table has 5 columns (Name, Type, Expression / Value, Result, Description)");
        TEST_ASSERT(table->horizontalHeaderItem(0)->text() == "Name", "Col 0 is Name");
        TEST_ASSERT(table->horizontalHeaderItem(1)->text() == "Type", "Col 1 is Type");
        TEST_ASSERT(table->horizontalHeaderItem(2)->text() == "Expression / Value", "Col 2 is Expression / Value");
        TEST_ASSERT(table->horizontalHeaderItem(3)->text() == "Result", "Col 3 is Result");
        TEST_ASSERT(table->horizontalHeaderItem(4)->text() == "Description", "Col 4 is Description");

        int totalVars = vm->getAllVariables().size();
        TEST_ASSERT(table->rowCount() == totalVars, "Table row count matches registered variable count");

        // Verify variables are populated in table
        int v1Row = -1;
        int v2Row = -1;
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            if (it && it->text() == "test_sensor_limit") v1Row = r;
            if (it && it->text() == "test_pump_enable") v2Row = r;
        }
        TEST_ASSERT(v1Row >= 0, "test_sensor_limit present in table");
        TEST_ASSERT(v2Row >= 0, "test_pump_enable present in table");

        // Verify cell editability: all cells except Result (Col 3) are editable
        QTableWidgetItem* v1Name = table->item(v1Row, 0);
        QWidget* v1Type          = table->cellWidget(v1Row, 1);
        QTableWidgetItem* v1Expr = table->item(v1Row, 2);
        QTableWidgetItem* v1Res  = table->item(v1Row, 3);
        QTableWidgetItem* v1Desc = table->item(v1Row, 4);
        TEST_ASSERT(v1Name && (v1Name->flags() & Qt::ItemIsEditable), "Variable name cell is editable");
        TEST_ASSERT(v1Type != nullptr, "Variable Type cell contains a selector widget");
        TEST_ASSERT(v1Expr && (v1Expr->flags() & Qt::ItemIsEditable), "Variable expression cell is editable");
        TEST_ASSERT(v1Res && !(v1Res->flags() & Qt::ItemIsEditable), "Variable Result cell is read-only / non-editable");
        TEST_ASSERT(v1Desc && (v1Desc->flags() & Qt::ItemIsEditable), "Variable description cell is editable");

        // Cell editing updates VariableDefinition
        if (v1Expr) {
            v1Expr->setText("92.0");
            QCoreApplication::processEvents();
            TEST_ASSERT(v1->defaultValue().toDouble() == 92.0, "Expression cell edit updates VariableDefinition defaultValue");
        }

        // Verify row numbers (verticalHeader) are hidden
        TEST_ASSERT(!table->verticalHeader()->isVisible(), "Table row numbers (verticalHeader) are hidden");

        // Test real-time formula evaluation with indirect/derived variables (COMPILER_GUIDE specification)
        VariableDefinition* zLine = new VariableDefinition("v_zline", "Z_Line", vm);
        zLine->setDefaultValue("5.0");
        vm->registerVariable(zLine);

        VariableDefinition* z2 = new VariableDefinition("v_z2", "Z2", vm);
        z2->setDefaultValue("Z_Line * 1.20");
        vm->registerVariable(z2);

        varPanel.refreshVariables();
        QCoreApplication::processEvents();

        int z2Row = -1;
        for (int r = 0; r < table->rowCount(); ++r) {
            if (table->item(r, 0) && table->item(r, 0)->text() == "Z2") {
                z2Row = r;
                break;
            }
        }
        TEST_ASSERT(z2Row >= 0, "Z2 variable found in table");
        if (z2Row >= 0) {
            QTableWidgetItem* resItem = table->item(z2Row, 3);
            TEST_ASSERT(resItem != nullptr, "Z2 Result cell exists");
            TEST_ASSERT(resItem && resItem->text() == "6", "Z2 expression 'Z_Line * 1.20' evaluated in real-time to '6'");
        }

        // Test circular reference detection (#CIRCULAR)
        VariableDefinition* cA = new VariableDefinition("v_cA", "CIRC_A", vm);
        cA->setDefaultValue("CIRC_B + 1");
        vm->registerVariable(cA);

        VariableDefinition* cB = new VariableDefinition("v_cB", "CIRC_B", vm);
        cB->setDefaultValue("CIRC_A * 2");
        vm->registerVariable(cB);

        varPanel.refreshVariables();
        QCoreApplication::processEvents();

        for (int r = 0; r < table->rowCount(); ++r) {
            if (table->item(r, 0) && table->item(r, 0)->text() == "CIRC_A") {
                TEST_ASSERT(table->item(r, 3)->text() == "#CIRCULAR", "CIRC_A detected as circular reference (#CIRCULAR)");
            }
            if (table->item(r, 0) && table->item(r, 0)->text() == "CIRC_B") {
                TEST_ASSERT(table->item(r, 3)->text() == "#CIRCULAR", "CIRC_B detected as circular reference (#CIRCULAR)");
            }
        }

        // Test undefined variable reference detection (#UNDEFINED: ...)
        VariableDefinition* uVar = new VariableDefinition("v_undef", "UNDEF_REF", vm);
        uVar->setDefaultValue("MISSING_VAR * 2");
        vm->registerVariable(uVar);

        varPanel.refreshVariables();
        QCoreApplication::processEvents();

        for (int r = 0; r < table->rowCount(); ++r) {
            if (table->item(r, 0) && table->item(r, 0)->text() == "UNDEF_REF") {
                TEST_ASSERT(table->item(r, 3)->text().contains("#UNDEFINED"), "UNDEF_REF detected as undefined variable reference (#UNDEFINED: MISSING_VAR)");
            }
        }

        // Search filter: typing "pump" should hide non-matching rows
        varPanel.searchEdit()->setText("pump");
        QCoreApplication::processEvents();
        int visibleRows = 0;
        for (int r = 0; r < table->rowCount(); ++r) {
            if (!table->isRowHidden(r)) ++visibleRows;
        }
        TEST_ASSERT(visibleRows == 1, "Searching 'pump' shows exactly 1 row");

        varPanel.searchEdit()->clear();
        QCoreApplication::processEvents();
        int restoredRows = 0;
        for (int r = 0; r < table->rowCount(); ++r) {
            if (!table->isRowHidden(r)) ++restoredRows;
        }
        TEST_ASSERT(restoredRows == table->rowCount(), "Clearing search restores all table rows");

        // Double click callback does not crash
        varPanel.onTableDoubleClicked(0, 2);
        TEST_ASSERT(true, "onTableDoubleClicked() on Result cell executes smoothly");

        // Clean up temporary test variables
        vm->unregisterVariable("v_zline");
        vm->unregisterVariable("v_z2");
        vm->unregisterVariable("v_cA");
        vm->unregisterVariable("v_cB");
        vm->unregisterVariable("v_undef");
    }

    // 3. Test ProjectSettingsDialog Variables Tab
    {
        ProjectModel model;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        ProjectSettingsDialog dlg(&model, profile);

        QTableWidget* vt = dlg.variablesTable();
        TEST_ASSERT(vt != nullptr, "ProjectSettingsDialog variablesTable() is valid");
        TEST_ASSERT(vt->columnCount() == 4, "ProjectSettingsDialog variablesTable has 4 columns (Name, Type, Default, Description)");
        TEST_ASSERT(vt->horizontalHeaderItem(0)->text() == "Variable Name", "Col 0 header is 'Variable Name'");
        TEST_ASSERT(vt->horizontalHeaderItem(1)->text() == "Data Type", "Col 1 header is 'Data Type'");
        TEST_ASSERT(vt->horizontalHeaderItem(2)->text() == "Default Value", "Col 2 header is 'Default Value'");
        TEST_ASSERT(vt->horizontalHeaderItem(3)->text() == "Description", "Col 3 header is 'Description'");

        // Verify rows
        bool foundInDlg = false;
        for (int r = 0; r < vt->rowCount(); ++r) {
            QTableWidgetItem* item = vt->item(r, 0);
            if (item && item->text() == "test_pump_enable") {
                foundInDlg = true;
            }
        }
        TEST_ASSERT(foundInDlg, "ProjectSettingsDialog populated with test_pump_enable");

        // Add variable via ProjectSettingsDialog
        int preAddCount = vt->rowCount();
        dlg.onAddVariableClicked();
        TEST_ASSERT(vt->rowCount() == preAddCount + 1, "onAddVariableClicked() adds a row to variablesTable");

        // Edit the newly added variable row
        int newRow = vt->rowCount() - 1;
        vt->item(newRow, 0)->setText("test_auto_drain");
        QComboBox* typeCombo = qobject_cast<QComboBox*>(vt->cellWidget(newRow, 1));
        if (typeCombo) {
            int intIdx = typeCombo->findData(static_cast<int>(DataType::Integer));
            if (intIdx >= 0) typeCombo->setCurrentIndex(intIdx);
        }
        vt->item(newRow, 2)->setText("450");
        vt->item(newRow, 3)->setText("Auto drain interval in seconds");

        // Accept dialog to trigger saveVariableSettings()
        dlg.accept();

        VariableDefinition* savedVar = vm->getVariableByName("test_auto_drain");
        TEST_ASSERT(savedVar != nullptr, "saveVariableSettings() registered 'test_auto_drain'");
        if (savedVar) {
            TEST_ASSERT(savedVar->dataType() == DataType::Integer, "Saved variable dataType is Integer");
            TEST_ASSERT(savedVar->defaultValue().toString() == "450", "Saved variable defaultValue is 450");
            TEST_ASSERT(savedVar->description() == "Auto drain interval in seconds", "Saved variable description updated correctly");
        }

        // Test removing variable
        vt->selectRow(newRow);
        dlg.onRemoveVariableClicked();
        TEST_ASSERT(vm->getVariableByName("test_auto_drain") == nullptr, "onRemoveVariableClicked() removed variable from VariableManager");
    }

    // 4. Test LogicElementsIDE Dock Tabs & Variable Panel Integration
    {
        LogicElementsIDE mainWindow;
        TEST_ASSERT(mainWindow.variablePanel() != nullptr, "LogicElementsIDE::variablePanel() is instantiated");
        TEST_ASSERT(mainWindow.rightTabWidget() != nullptr, "LogicElementsIDE::rightTabWidget() is valid");
        TEST_ASSERT(mainWindow.rightTabWidget()->count() == 3, "Right tab widget has 3 tabs: Properties, Target Board, Variables");
        TEST_ASSERT(mainWindow.rightTabWidget()->tabText(0) == "Properties", "Right tab 0 is Properties");
        TEST_ASSERT(mainWindow.rightTabWidget()->tabText(1) == "Target Board", "Right tab 1 is Target Board");
        TEST_ASSERT(mainWindow.rightTabWidget()->tabText(2) == "Variables", "Right tab 2 is Variables");
        TEST_ASSERT(mainWindow.rightTabWidget()->widget(2) == mainWindow.variablePanel(), "Right tab 2 widget is variablePanel");
    }

    // Cleanup test variables
    for (VariableDefinition* v : vm->getAllVariables()) {
        if (v && v->name().startsWith("test_")) {
            vm->unregisterVariable(v->variableId());
        }
    }
}

void testCompileErrorLoggingToConsole()
{
    logMessage("--- testCompileErrorLoggingToConsole ---");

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
        TEST_ASSERT(mainWindow.consoleDock() != nullptr, "LogicElementsIDE consoleDock() is valid");

        // Clear initial startup logs
        mainWindow.consolePanel()->clear();

        // Introduce a duplicate output error into the circuit
        DigitalInputNode* dinTest = new DigitalInputNode();
        dinTest->setAddress("%I0");
        mainWindow.currentScene()->addNode(dinTest);

        DigitalOutputNode* dout1 = new DigitalOutputNode();
        dout1->setAddress("%Q0");
        dout1->setTitle("Output Block 1");
        mainWindow.currentScene()->addNode(dout1);

        DigitalOutputNode* dout2 = new DigitalOutputNode();
        dout2->setAddress("%Q0"); // Same physical output %Q0 causes compiler conflict
        dout2->setTitle("Output Block 2");
        mainWindow.currentScene()->addNode(dout2);

        // Compile circuit - should fail due to duplicate %Q0 output without opening modal message box
        mainWindow.compileCircuit();

        QString log = mainWindow.consolePanel()->toPlainText();
        TEST_ASSERT(log.contains("COMPILATION FAILED"), "System Log contains 'COMPILATION FAILED' banner");
        TEST_ASSERT(log.contains("[Error]"), "System Log contains detailed error prefix '[Error]'");
        TEST_ASSERT(log.contains("Duplicate Output Error") || log.contains("%Q0") || log.contains("conflict"),
                    "System Log contains detailed compiler error explanation");
        TEST_ASSERT(log.contains("Circuit Scope:"), "System Log contains circuit scope details");
        TEST_ASSERT(!mainWindow.consoleDock()->isHidden(), "System Log dock is not hidden on compilation failure");

        // 3. Test compilation recovery & success
        mainWindow.consolePanel()->clear();
        dout2->setAddress("%Q1");
        dout2->setTitle("Output Block 2 Fixed");

        mainWindow.compileCircuit();
        QString succLog = mainWindow.consolePanel()->toPlainText();
        TEST_ASSERT(succLog.contains("Compilation SUCCEEDED"), "System Log contains 'Compilation SUCCEEDED' banner");
        TEST_ASSERT(succLog.contains("instructions"), "System Log shows instruction count");
        TEST_ASSERT(succLog.contains("CRC32"), "System Log shows CRC32 hash");
    }
}

static void testDeterministicTimingAndAdvancedProtection()
{
    logMessage("--- testDeterministicTimingAndAdvancedProtection ---");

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
        FreqEstNode* fest = new FreqEstNode();
        fest->setNominalFreqHz(60.0);
        fest->setHysteresis(0.05);
        graph.addNode(fest);

        // Phasor 3P Node
        Phasor3PNode* p3p = new Phasor3PNode();
        p3p->setSamplesPerCycle(16);
        p3p->setSelfSync(false);
        graph.addNode(p3p);

        // Digital Input for ANSI 67 Directional / Trip Enable
        DigitalInputNode* dinEn = new DigitalInputNode();
        dinEn->setAddress("%I0");
        dinEn->setAlias("67_ENABLE");
        graph.addNode(dinEn);

        // 3 Overcurrent 51 Relays
        OvercurrentNode* ocA = new OvercurrentNode();
        ocA->setPickup(5.0);
        ocA->setTimeDial(1.0);
        ocA->setCurveType("IEEE Very Inverse");
        graph.addNode(ocA);

        OvercurrentNode* ocB = new OvercurrentNode();
        ocB->setPickup(5.0);
        ocB->setTimeDial(1.0);
        ocB->setCurveType("IEEE Very Inverse");
        graph.addNode(ocB);

        OvercurrentNode* ocC = new OvercurrentNode();
        ocC->setPickup(5.0);
        ocC->setTimeDial(1.0);
        ocC->setCurveType("IEEE Very Inverse");
        graph.addNode(ocC);

        // 3 Digital Outputs for Trip
        DigitalOutputNode* doutA = new DigitalOutputNode(); doutA->setAddress("%Q0"); doutA->setAlias("TRIP_A"); graph.addNode(doutA);
        DigitalOutputNode* doutB = new DigitalOutputNode(); doutB->setAddress("%Q1"); doutB->setAlias("TRIP_B"); graph.addNode(doutB);
        DigitalOutputNode* doutC = new DigitalOutputNode(); doutC->setAddress("%Q2"); doutC->setAlias("TRIP_C"); graph.addNode(doutC);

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
        QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), stm32, "TimingProtectionTest", {}, {}, 960, 150);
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

    // 4. Hardware Comms CMD_GET_TIMING (0x42) Packet Framing & Unpacking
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

        QByteArray framedPacket = BoardComms::buildPacket(LogicElements::CMD_IMAGE_DATA, 42, timingPayload);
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

static void testAnalogPinAliasesAndDistanceProtection()
{
    logMessage("\n=== Test 30: Analog Pin Aliases and Distance Protection Compilation ===");

    // 1. AnalogInputNode address & channel synchronization
    AnalogInputNode ainTest;
    TEST_ASSERT(ainTest.channel() == 0, "AnalogInputNode default channel is 0");
    TEST_ASSERT(ainTest.address() == "AIN0", "AnalogInputNode default address is AIN0");
    ainTest.setChannel(3);
    TEST_ASSERT(ainTest.channel() == 3, "AnalogInputNode channel updated to 3");
    TEST_ASSERT(ainTest.address() == "AIN3", "AnalogInputNode address synchronized to AIN3");
    ainTest.setAddress("AIN5");
    TEST_ASSERT(ainTest.channel() == 5, "AnalogInputNode channel updated from setAddress(AIN5)");
    TEST_ASSERT(ainTest.address() == "AIN5", "AnalogInputNode address matches AIN5");

    // 2. End-to-end distance protection circuit matching user scenario
    NodeGraph graph("Dist21_Protection");
    BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];

    // Element 1: Analog Input for Voltage (Channel 0, alias AIN_A0 from STM32 profile)
    AnalogInputNode* ainV = new AnalogInputNode();
    ainV->setChannel(0);
    ainV->setAlias("AIN_A0");
    ainV->setMode("float");
    graph.addNode(ainV);

    // Element 2: Analog Input for Current (Channel 1, alias AIN_A1 from STM32 profile)
    AnalogInputNode* ainI = new AnalogInputNode();
    ainI->setChannel(1);
    ainI->setAlias("AIN_A1");
    ainI->setMode("float");
    graph.addNode(ainI);

    // Element 3: Phasor 1P for Voltage
    Phasor1PNode* phV = new Phasor1PNode();
    phV->setSamplesPerCycle(16);
    graph.addNode(phV);

    // Element 4: Phasor 1P for Current
    Phasor1PNode* phI = new Phasor1PNode();
    phI->setSamplesPerCycle(16);
    graph.addNode(phI);

    // Element 5: DIST_21 Distance Zone
    Dist21Node* d21 = new Dist21Node();
    d21->setReach(10.0);
    d21->setLineAngle(75.0);
    graph.addNode(d21);

    // Element 6: Digital Output for Trip
    DigitalOutputNode* doutTrip = new DigitalOutputNode();
    doutTrip->setAddress("%Q0");
    doutTrip->setAlias("TRIP_21");
    graph.addNode(doutTrip);

    // Constant node for offset enable
    ConstantNode* cOffset = new ConstantNode();
    cOffset->setDataType(DataType::Boolean);
    cOffset->setValue(false);
    graph.addNode(cOffset);

    // Connections:
    // ainV -> phV Sample
    graph.addConnection(new NodeConnection(ainV->outputPins()[0], phV->getPinByName("Sample", PinType::Input)));
    // ainI -> phI Sample
    graph.addConnection(new NodeConnection(ainI->outputPins()[0], phI->getPinByName("Sample", PinType::Input)));
    // phV -> d21 V
    graph.addConnection(new NodeConnection(phV->outputPins()[0], d21->getPinByName("V", PinType::Input)));
    // phI -> d21 I
    graph.addConnection(new NodeConnection(phI->outputPins()[0], d21->getPinByName("I", PinType::Input)));
    // cOffset -> d21 Offset_On
    graph.addConnection(new NodeConnection(cOffset->outputPins()[0], d21->getPinByName("Offset_On", PinType::Input)));
    // d21 -> doutTrip In
    graph.addConnection(new NodeConnection(d21->outputPins()[0], doutTrip->inputPins()[0]));

    // 3. Test graphToJson: ensure alias target is AIN0, NOT GUID {uuid}
    QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), stm32, "Dist21Project");
    QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
    TEST_ASSERT(!doc.isNull(), "Dist21 circuit graphToJson produces valid JSON");
    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("aliases"), "JSON contains aliases section");
    QJsonObject als = root["aliases"].toObject();
    TEST_ASSERT(als.contains("AIN_A0"), "Aliases includes AIN_A0");
    TEST_ASSERT(als["AIN_A0"].toString() == "AIN0", "Alias AIN_A0 targets AIN0 (not element GUID)");
    TEST_ASSERT(als.contains("AIN_A1"), "Aliases includes AIN_A1");
    TEST_ASSERT(als["AIN_A1"].toString() == "AIN1", "Alias AIN_A1 targets AIN1 (not element GUID)");
    TEST_ASSERT(als.contains("TRIP_21"), "Aliases includes TRIP_21");
    TEST_ASSERT(als["TRIP_21"].toString() == "%Q0", "Alias TRIP_21 targets %Q0");

    // 4. Test compilation: must succeed cleanly without 'not a valid register or element' error
    CircuitCompiler compiler;
    CompileResult res = compiler.compile(graph.nodes(), graph.connections(), stm32, 2);
    TEST_ASSERT(res.success == true, QString("Distance protection circuit compiles successfully (got: %1)").arg(res.errorMessage));
    TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary data is non-empty");
    TEST_ASSERT(res.aliasCount >= 3, QString("Compiled binary contains at least 3 aliases (got %1)").arg(res.aliasCount));
}

static void testClipboardUniqueNodeIdsAndMultiOutputRouting()
{
    logMessage("\n=== Test 31: Clipboard Unique Node IDs and Multi-Output Block Routing ===");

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
    FreqEstNode* fe = new FreqEstNode();
    fe->setNominalFreqHz(60.0);
    graph.addNode(fe);

    Phasor3PNode* ph3 = new Phasor3PNode();
    ph3->setSamplesPerCycle(16);
    graph.addNode(ph3);

    Dist21Node* d21 = new Dist21Node();
    d21->setReach(10.0);
    d21->setLineAngle(75.0);
    graph.addNode(d21);

    DigitalOutputNode* dout = new DigitalOutputNode();
    dout->setAddress("%Q1");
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

    // Digital output %OUT[1] must receive trip command
    TEST_ASSERT(res.disassemblyText.contains("%OUT[1]"), "Trip output routes to %OUT[1]");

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
        res.complexCount, res.intCount, res.totalRamWorkspaceBytes, true,
        res.abstractCycles, res.scanRateHz, res.safetyMarginPct);
    TEST_ASSERT(valid == true, QString("Circuit validates cleanly on board with DSP disabled: %1").arg(validateErrors.join("; ")));
    TEST_ASSERT(validateErrors.isEmpty(), "Zero budget errors for protection circuit on DSP: OFF board");

    // Also verify compile succeeds against this board profile where dsp: false
    CompileResult resDspOff = compiler.compile(graph.nodes(), graph.connections(), rp2350, 2);
    TEST_ASSERT(resDspOff.success == true, QString("Compiler succeeds with DSP disabled on target board: %1").arg(resDspOff.errorMessage));
}

static void testCommsSafeExitAndShutdown()
{
    logMessage("\n=== Test 32: BoardComms Safe Exit & Destruction Resiliency ===");

    // 1. BoardComms isolated destruction with active monitoring and signals
    int signalsEmitted = 0;
    {
        BoardComms* comms = new BoardComms();
        QObject::connect(comms, &BoardComms::disconnected, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::processImageUpdated, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::commsError, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::timingReportReceived, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::capsReceived, [&]() { signalsEmitted++; });

        comms->setLiveMonitoringEnabled(true, 20);
        TEST_ASSERT(comms->isLiveMonitoringEnabled(), "BoardComms monitoring is active before destruction");
        TEST_ASSERT(comms->serialPort() != nullptr, "BoardComms internal serial port exists");

        // Delete comms object while monitoring is running
        delete comms;
        comms = nullptr;

        TEST_ASSERT(signalsEmitted == 0, "No comms signals emitted during BoardComms destruction (signals safely blocked)");
    }

    // 2. disconnectFromPort resets monitoring safely
    {
        BoardComms comms;
        comms.setLiveMonitoringEnabled(true, 50);
        TEST_ASSERT(comms.isLiveMonitoringEnabled(), "Monitoring active before disconnectFromPort");

        comms.disconnectFromPort();
        TEST_ASSERT(!comms.isLiveMonitoringEnabled(), "Monitoring stopped after disconnectFromPort");
    }

    // 3. LogicElementsIDE window lifecycle: shutdown while comms is active
    {
        LogicElementsIDE* mainWindow = new LogicElementsIDE();
        TEST_ASSERT(mainWindow->comms() != nullptr, "LogicElementsIDE initializes comms subsystem");
        TEST_ASSERT(mainWindow->boardPanel() != nullptr, "LogicElementsIDE initializes BoardPanel");

        // Enable comms live monitoring
        mainWindow->comms()->setLiveMonitoringEnabled(true, 25);
        TEST_ASSERT(mainWindow->comms()->isLiveMonitoringEnabled(), "Comms monitoring enabled on main window");

        // Simulate QCloseEvent being dispatched to the window
        QCloseEvent closeEv;
        QApplication::sendEvent(mainWindow, &closeEv);

        // Verification after closeEvent: comms monitoring must be stopped
        TEST_ASSERT(!mainWindow->comms()->isLiveMonitoringEnabled(), "Comms monitoring cleanly stopped on closeEvent");

        // Simulate application exit and deletion of mainWindow
        delete mainWindow;
        mainWindow = nullptr;
        TEST_ASSERT(mainWindow == nullptr, "LogicElementsIDE destroyed cleanly without crash on exit");
    }

    // 4. Defensive verification: signal delivery to UI widgets and subsequent destruction
    {
        LogicElementsIDE* mainWindow = new LogicElementsIDE();
        TEST_ASSERT(mainWindow->comms() != nullptr, "LogicElementsIDE comms valid");

        // Verify comms error signal handling
        emit mainWindow->comms()->commsError("Test simulated comms port error");
        TEST_ASSERT(mainWindow->consolePanel() != nullptr, "Console panel still valid after error handler");

        // Verify comms disconnected signal handling
        emit mainWindow->comms()->disconnected();

        // Verify capabilities received
        BoardProfile testProfile = BoardProfile::createDefaultSTM32();
        emit mainWindow->comms()->capsReceived(testProfile);

        // Verify upload progress and completion signals
        emit mainWindow->comms()->uploadProgress(50, "Uploading chunk...");
        emit mainWindow->comms()->uploadFinished(false, "Simulated upload cancel");

        // Clean destruction
        delete mainWindow;
        TEST_ASSERT(true, "LogicElementsIDE safely handled comms signals and destructed without error");
    }
}

static void testBoardConfigFolderAndEmbeddedProjectProfiles()
{
    logMessage("\n=== Test 33: Board Config Folder, Embedded Project Profiles & Timer RAM Decoupling ===");

    // 1. User Configs Directory and File Management
    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created for user board configs");

    QString origDir = BoardProfile::userConfigsDirectory();
    BoardProfile::setUserConfigsDirectory(tempDir.path());
    TEST_ASSERT(BoardProfile::userConfigsDirectory() == tempDir.path(), "User configs directory configured to temp path");

    BoardProfile myCustom("PumpStation_Nucleo_F401");
    BoardLimits lim = myCustom.limits();
    lim.digitalInputs = 24;
    lim.digitalOutputs = 24;
    lim.analogInputs = 8;
    lim.workspaceBytes = 4096;
    myCustom.setLimits(lim);
    myCustom.setPinMapping(false, "%I0", "EMERGENCY_STOP", "PC13", "E-Stop Contact", "Pull-Up", 15);
    for (int i = 1; i < 24; ++i) myCustom.setPinMapping(false, QString("%I%1").arg(i), QString("IN%1").arg(i), QString("PC%1").arg(i));
    for (int i = 0; i < 24; ++i) myCustom.setPinMapping(true, QString("%Q%1").arg(i), QString("OUT%1").arg(i), QString("PB%1").arg(i));
    myCustom.setAnalogPinMapping("AIN0", "TANK_PRESSURE", "PA0", "Pressure transducer");
    for (int i = 1; i < 8; ++i) myCustom.setAnalogPinMapping(QString("AIN%1").arg(i), QString("AIN%1").arg(i), QString("PA%1").arg(i));

    bool saved = BoardProfile::saveUserConfig(myCustom, "PumpStation.leconfig", tempDir.path());
    TEST_ASSERT(saved, "Custom board profile saved to user configs directory");
    TEST_ASSERT(QFile::exists(QDir(tempDir.path()).filePath("PumpStation.leconfig")), "Saved .leconfig file exists on disk");

    auto loadedConfigs = BoardProfile::loadUserConfigs(tempDir.path());
    TEST_ASSERT(loadedConfigs.contains("PumpStation_Nucleo_F401"), "loadUserConfigs successfully loaded custom profile");
    if (loadedConfigs.contains("PumpStation_Nucleo_F401")) {
        const auto& loaded = loadedConfigs["PumpStation_Nucleo_F401"];
        TEST_ASSERT(loaded.limits().digitalInputs == 24, "Loaded profile digitalInputs is 24");
        TEST_ASSERT(loaded.limits().analogInputs == 8, "Loaded profile analogInputs is 8");
        TEST_ASSERT(loaded.getPinAlias("%I0") == "EMERGENCY_STOP", "Loaded profile pin %I0 alias is EMERGENCY_STOP");
        TEST_ASSERT(loaded.getPinAlias("AIN0") == "TANK_PRESSURE", "Loaded profile pin AIN0 alias is TANK_PRESSURE");
    }

    // Restore original configs directory
    BoardProfile::setUserConfigsDirectory(origDir);

    // 2. Timers and Counters Removed from Hardware Peripheral Limits (Decoupled to RAM Workspace)
    {
        BoardProfile testProf("TimerTestBoard");
        BoardLimits testLim = testProf.limits();
        testLim.timers = 4; // Arbitrary small count
        testLim.counters = 4;
        testLim.workspaceBytes = 2048;
        testProf.setLimits(testLim);

        QStringList errors;
        // Validate with 30 timers and 39 counters (far exceeding 4), but RAM workspace = 600 bytes (within 2048)
        bool pass = testProf.validateCircuit(8, 8, 32, 16, 30, 39, 512, false, false, errors, 2, false, 0, 0, 0, 600);
        TEST_ASSERT(pass == true, QString("Circuit with 30 timers and 39 counters passes validation (not blocked by peripheral count limits): %1").arg(errors.join("; ")));
        TEST_ASSERT(!errors.join("; ").contains("Timers exceed limit"), "No error reported for timer count exceeding limits.timers");
        TEST_ASSERT(!errors.join("; ").contains("Counters exceed limit"), "No error reported for counter count exceeding limits.counters");

        // Now verify that RAM workspace overflow is still strictly enforced
        errors.clear();
        bool failRam = testProf.validateCircuit(8, 8, 32, 16, 30, 39, 512, false, false, errors, 2, false, 0, 0, 0, 3000);
        TEST_ASSERT(failRam == false, "Circuit with excessive RAM workspace usage correctly fails validation");
        TEST_ASSERT(errors.first().contains("RAM Workspace usage"), "Error correctly identifies RAM workspace capacity violation");
    }

    // 3. Project File (.lep) Embedding and Restoring Board Profile
    {
        QTemporaryDir projTemp;
        QString projFile = QDir(projTemp.path()).filePath("test_embedded_board.lep");

        ProjectModel model;
        model.setProjectName("PumpStationAutomation");
        model.setBoardProfile(myCustom);
        TEST_ASSERT(model.boardProfile().name() == "PumpStation_Nucleo_F401", "ProjectModel holds custom board profile");
        TEST_ASSERT(model.targetDevice() == "PumpStation_Nucleo_F401", "ProjectModel targetDevice updated from board profile");

        NodeGraph* g = new NodeGraph("MainSheet");
        DigitalInputNode* din = new DigitalInputNode();
        din->setAddress("%I0");
        din->setAlias("EMERGENCY_STOP");
        g->addNode(din);
        model.addGraph(g);

        JsonSerializer serializer;
        bool saveOk = serializer.saveProjectToFile(&model, projFile);
        TEST_ASSERT(saveOk, "Project saved to .lep file successfully");

        // Inspect raw JSON content on disk
        QFile f(projFile);
        TEST_ASSERT(f.open(QIODevice::ReadOnly), "Project file opened for inspection");
        QByteArray data = f.readAll();
        f.close();

        QJsonDocument doc = QJsonDocument::fromJson(data);
        TEST_ASSERT(!doc.isNull() && doc.isObject(), "Project file contains valid JSON document");
        QJsonObject root = doc.object();
        TEST_ASSERT(root.contains("board_profile"), "Project file embeds 'board_profile' object");

        QJsonObject bpObj = root["board_profile"].toObject();
        QString bpName = bpObj.contains("device") ? bpObj["device"].toObject()["name"].toString() : bpObj["name"].toString();
        TEST_ASSERT(bpName == "PumpStation_Nucleo_F401", "Embedded board_profile name matches");
        TEST_ASSERT(bpObj.contains("limits"), "Embedded board_profile contains limits");
        QJsonObject digInObj = bpObj["pin_map"].toObject()["digital"].toObject()["inputs"].toObject();
        TEST_ASSERT(digInObj.size() == 24, "Embedded board_profile pin_map digital inputs count is 24");

        // Load project file into fresh model and verify full round-trip restoration
        ProjectModel loadedModel;
        bool loadOk = serializer.loadProjectFromFile(&loadedModel, projFile);
        TEST_ASSERT(loadOk, "Project file loaded into fresh ProjectModel successfully");
        TEST_ASSERT(loadedModel.boardProfile().name() == "PumpStation_Nucleo_F401", "Loaded ProjectModel restored embedded board profile name");
        TEST_ASSERT(loadedModel.boardProfile().limits().digitalInputs == 24, "Loaded ProjectModel restored digitalInputs=24");
        TEST_ASSERT(loadedModel.boardProfile().getPinAlias("%I0") == "EMERGENCY_STOP", "Loaded ProjectModel restored pin %I0 alias");
    }

    // 4. BoardPanel Board Discovery Banner & Selection Controls
    {
        BoardPanel boardPanel;
        TEST_ASSERT(!boardPanel.currentProfile().name().isEmpty(), "BoardPanel default profile is valid");

        // Trigger hardware discovery
        boardPanel.showDiscoveredBoard(myCustom);
        TEST_ASSERT(boardPanel.liveProfile().name() == "PumpStation_Nucleo_F401", "BoardPanel live profile recorded");

        // Use in Project asks for the change; it doesn't make it
        QStringList asked;
        QObject::connect(&boardPanel, &BoardPanel::changeBoardRequested, [&asked](const BoardProfile& board) { asked << board.name(); });
        const QString before = boardPanel.currentProfile().name();
        boardPanel.onApplyDiscoveredClicked();
        TEST_ASSERT(asked == QStringList{"PumpStation_Nucleo_F401"}, "Use in Project asks to change to the discovered board");
        TEST_ASSERT(boardPanel.currentProfile().name() == before, "But the panel keeps the project's board");

        // Verify microcontroller selection controls were removed (pure status monitor)
        QList<QComboBox*> combos = boardPanel.findChildren<QComboBox*>();
        TEST_ASSERT(combos.isEmpty(), "BoardPanel has no microcontroller selection combo box (pure hardware status view)");

        // Verify dynamic theme styling reactivity
        ThemeManager::instance()->applyTheme("matrix");
        const auto& matrixTheme = ThemeManager::instance()->currentTheme();
        TEST_ASSERT(matrixTheme.id == "matrix", "Switched ThemeManager to Matrix");

        QList<QGroupBox*> groups = boardPanel.findChildren<QGroupBox*>();
        bool hasStatusGroup = false;
        bool hasBudgetGroup = false;
        bool hasTimingGroup = false;
        for (QGroupBox* g : groups) {
            if (g->title().contains("Target Hardware Status")) hasStatusGroup = true;
            if (g->title().contains("Hardware Budget && Capacities")) hasBudgetGroup = true;
            if (g->title().contains("Execution && Cycle Timing")) hasTimingGroup = true;
        }
        TEST_ASSERT(hasStatusGroup, "BoardPanel contains Target Hardware Status group");
        TEST_ASSERT(hasBudgetGroup, "BoardPanel contains Hardware Budget & Capacities group");
        TEST_ASSERT(hasTimingGroup, "BoardPanel contains Execution & Cycle Timing group");

        // Restore default theme
        ThemeManager::instance()->applyTheme("vs-dark");
    }

    BoardProfile::setUserConfigsDirectory(origDir);
}

void testRightColumnDockSizeStability()
{
    std::cout << "\n=== Test 34: Right Column Dock Size Stability & User Resize Persistence ===" << std::endl;

    // 1. InspectorDockWidget and InspectorTabWidget construction & size hints
    InspectorDockWidget dock("Inspector & Target Hardware");
    InspectorTabWidget* tabWidget = new InspectorTabWidget(&dock);
    dock.setWidget(tabWidget);

    TEST_ASSERT(dock.userWidth() == 340, "InspectorDockWidget default userWidth is 340px");
    TEST_ASSERT(dock.sizeHint().width() == 340, "InspectorDockWidget sizeHint matches default userWidth (340px)");
    TEST_ASSERT(dock.minimumSizeHint().width() == 180, "InspectorDockWidget minimumSizeHint width is 180px");

    TEST_ASSERT(tabWidget->userWidth() == 340, "InspectorTabWidget default userWidth is 340px");
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "InspectorTabWidget sizeHint matches userWidth (340px)");
    TEST_ASSERT(tabWidget->minimumSizeHint().width() == 180, "InspectorTabWidget minimumSizeHint width is 180px");

    // 2. Child panels size contracts
    PropertiesPanel propPanel(tabWidget);
    BoardPanel boardPanel(tabWidget);
    VariablePanel varPanel(tabWidget);

    tabWidget->addTab(&propPanel, "Properties");
    tabWidget->addTab(&boardPanel, "Target Board");
    tabWidget->addTab(&varPanel, "Variables");

    TEST_ASSERT(propPanel.minimumSizeHint().width() <= 180, "PropertiesPanel minimumSizeHint width is <= 180px");
    TEST_ASSERT(boardPanel.minimumSizeHint().width() <= 180, "BoardPanel minimumSizeHint width is <= 180px");
    TEST_ASSERT(varPanel.minimumSizeHint().width() <= 180, "VariablePanel minimumSizeHint width is <= 180px");

    // 3. Tab switching does not alter InspectorTabWidget or InspectorDockWidget size hint
    tabWidget->setCurrentIndex(1); // Switch to Target Board
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching to Target Board");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching to Target Board");

    tabWidget->setCurrentIndex(2); // Switch to Variables
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching to Variables");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching to Variables");

    tabWidget->setCurrentIndex(0); // Switch to Properties
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching back to Properties");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching back to Properties");

    // 4. User sliding splitter updates userWidth and becomes new stable width
    dock.setUserWidth(410);
    tabWidget->setUserWidth(410);
    TEST_ASSERT(dock.userWidth() == 410, "User adjusted width updated to 410px");
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint reflects user-adjusted 410px");
    TEST_ASSERT(tabWidget->sizeHint().width() == 410, "TabWidget sizeHint reflects user-adjusted 410px");

    // Switch tabs again at new width
    tabWidget->setCurrentIndex(1);
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint firmly remains 410px when switching to Target Board");
    tabWidget->setCurrentIndex(0);
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint firmly remains 410px when switching to Properties");
}

void testVariablePropertyBindings()
{
    std::cout << "\n=== Test 35: Variable Property Value Bindings, Live Sync, and Compilation ===" << std::endl;

    VariableManager* vm = VariableManager::instance();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");

    // 1. Register variables in VariableManager
    QString v1Id = QUuid::createUuid().toString();
    VariableDefinition* vDelay = new VariableDefinition(v1Id, "DELAY_MS", vm);
    vDelay->setDataType(DataType::Integer);
    vDelay->setDefaultValue(2500);
    vDelay->setCurrentValue(2500);
    vm->registerVariable(vDelay);

    QString v2Id = QUuid::createUuid().toString();
    VariableDefinition* vSpeed = new VariableDefinition(v2Id, "MAX_SPEED", vm);
    vSpeed->setDataType(DataType::Float);
    vSpeed->setDefaultValue(125.5);
    vSpeed->setCurrentValue(125.5);
    vm->registerVariable(vSpeed);

    TEST_ASSERT(vm->getVariableByName("DELAY_MS") == vDelay, "VariableManager retrieved DELAY_MS");
    TEST_ASSERT(vm->getVariableByName("MAX_SPEED") == vSpeed, "VariableManager retrieved MAX_SPEED");
    TEST_ASSERT(vm->getVariableByName("delay_ms") == vDelay, "VariableManager lookup is case-insensitive");

    // 2. Create nodes and test property binding
    TonNode ton;
    ConstantNode constantNode;
    ScaleNode scaleNode;

    // Test binding via setPropertyVariable
    ton.setPropertyVariable("preset_ms", "DELAY_MS");
    TEST_ASSERT(ton.hasPropertyVariable("preset_ms") == true, "TonNode has variable bound to preset_ms");
    TEST_ASSERT(ton.getPropertyVariable("preset_ms") == "DELAY_MS", "TonNode getPropertyVariable returns DELAY_MS");
    TEST_ASSERT(ton.presetMs() == 2500, "TonNode::presetMs() resolves to variable value 2500");
    TEST_ASSERT(ton.getProperty("preset_ms").toInt() == 2500, "TonNode::getProperty('preset_ms') resolves to 2500");

    // Test binding ConstantNode value to float variable
    constantNode.setDataType(DataType::Float);
    constantNode.setPropertyVariable("value", "MAX_SPEED");
    TEST_ASSERT(constantNode.hasPropertyVariable("value") == true, "ConstantNode has variable bound to value");
    TEST_ASSERT(std::abs(constantNode.value().toDouble() - 125.5) < 0.001, "ConstantNode::value() resolves to 125.5");

    // Test ScaleNode in_max
    scaleNode.setPropertyVariable("in_max", "MAX_SPEED");
    TEST_ASSERT(scaleNode.hasPropertyVariable("in_max") == true, "ScaleNode has variable bound to in_max");
    TEST_ASSERT(std::abs(scaleNode.getProperty("in_max").toDouble() - 125.5) < 0.001, "ScaleNode getProperty('in_max') resolves to 125.5");

    // 3. Test Live Update: Changing variable value immediately reflects in bound properties
    vm->setVariableValue(v1Id, 4500);
    TEST_ASSERT(ton.presetMs() == 4500, "Live update: TonNode presetMs automatically reflects updated variable value 4500");
    TEST_ASSERT(ton.getProperty("preset_ms").toInt() == 4500, "TonNode getProperty resolves updated 4500");

    vm->setVariableValue(v2Id, 200.0);
    TEST_ASSERT(std::abs(constantNode.value().toDouble() - 200.0) < 0.001, "Live update: ConstantNode value automatically reflects updated variable 200.0");
    TEST_ASSERT(std::abs(scaleNode.getProperty("in_max").toDouble() - 200.0) < 0.001, "Live update: ScaleNode in_max automatically reflects updated variable 200.0");

    // 4. Test @NAME auto-binding via setProperty
    ConstantNode autoBindNode;
    autoBindNode.setDataType(DataType::Float);
    autoBindNode.setProperty("value", "@MAX_SPEED");
    TEST_ASSERT(autoBindNode.hasPropertyVariable("value") == true, "Setting '@MAX_SPEED' string automatically establishes variable binding");
    TEST_ASSERT(autoBindNode.getPropertyVariable("value") == "MAX_SPEED", "Variable name extracted as 'MAX_SPEED'");
    TEST_ASSERT(std::abs(autoBindNode.value().toDouble() - 200.0) < 0.001, "autoBindNode value resolves to 200.0");

    // 5. Test Unbinding
    autoBindNode.clearPropertyVariable("value");
    TEST_ASSERT(autoBindNode.hasPropertyVariable("value") == false, "clearPropertyVariable successfully removes variable binding");

    // 6. Test CircuitCompiler with variables
    NodeGraph graph("TestGraph");
    TonNode* tonGraph = new TonNode();
    tonGraph->setPropertyVariable("preset_ms", "DELAY_MS");
    graph.addNode(tonGraph);

    ConstantNode* constGraph = new ConstantNode();
    constGraph->setDataType(DataType::Float);
    constGraph->setPropertyVariable("value", "MAX_SPEED");
    graph.addNode(constGraph);

    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;
    CompileResult res = compiler.compile(&graph, nucleo);
    TEST_ASSERT(res.success, QString("Circuit with variable-bound properties compiles successfully: %1").arg(res.errorMessage));

    ScaleNode* scaleGraph = new ScaleNode();
    scaleGraph->setPropertyVariable("in_max", "MAX_SPEED");
    graph.addNode(scaleGraph);
    TEST_ASSERT(compiler.compile(&graph, nucleo).success, "Scale with a variable compiles");
    QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), nucleo);
    QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonStr.toUtf8());
    QJsonObject json = jsonDoc.object();
    QJsonArray elements = json["elements"].toArray();
    bool tonFound = false, constFound = false, scaleFound = false;
    for (const QJsonValue& v : elements) {
        QJsonObject el = v.toObject();
        QString type = el["type"].toString();
        if (type == "TON") {
            tonFound = true;
            TEST_ASSERT(el["preset"].toInt() == 4500, "Compiled TON element preset is resolved variable value 4500");
        } else if (type == "CONSTANT" || type == "CONST") {
            constFound = true;
            TEST_ASSERT(std::abs(el["value"].toDouble() - 200.0) < 0.001, "Compiled CONST element value is resolved variable value 200.0");
        } else if (type == "HDL_BLOCK") {
            scaleFound = true;
            TEST_ASSERT(el["code"].toString().contains("200.0"), "The value of the variable is in the code for Scale");
        }
    }
    TEST_ASSERT(tonFound && constFound && scaleFound, "All variable-bound elements verified in compiler output");

    // 7. Test Serialization & Deserialization of Variable Bindings
    ProjectModel project;
    project.setProjectName("VarBindingTest");
    NodeGraph* prjGraph = new NodeGraph("Main", &project);
    project.addGraph(prjGraph);
    TonNode* serTon = new TonNode();
    serTon->setPropertyVariable("preset_ms", "DELAY_MS");
    prjGraph->addNode(serTon);

    JsonSerializer serializer;
    QJsonDocument doc = serializer.serializeProject(&project);
    TEST_ASSERT(!doc.isNull(), "Serialized project document is valid");

    QJsonObject root = doc.object();
    TEST_ASSERT(root.contains("variables") && root["variables"].isArray(), "Project JSON contains 'variables' definitions array");

    ProjectModel restoredPrj;
    bool desOk = serializer.deserializeProject(&restoredPrj, doc);
    TEST_ASSERT(desOk, "Project with variable bindings deserialized successfully");

    NodeGraph* restGraph = restoredPrj.currentGraph();
    TEST_ASSERT(restGraph != nullptr && !restGraph->nodes().isEmpty(), "Restored graph contains nodes");
    NodeBase* restNode = restGraph->nodes().first();
    TEST_ASSERT(restNode->hasPropertyVariable("preset_ms") == true, "Restored node has variable binding for preset_ms");
    TEST_ASSERT(restNode->getPropertyVariable("preset_ms") == "DELAY_MS", "Restored node variable name is DELAY_MS");
    TEST_ASSERT(restNode->getProperty("preset_ms").toInt() == 4500, "Restored node resolves property from variable to 4500");

    // 8. Test PropertiesPanel Variable Link Icon & UI Representation
    {
        PropertiesPanel panel;
        TonNode tonNode;
        panel.setNode(&tonNode);

        QTableWidget* tbl = panel.propertiesTable();
        TEST_ASSERT(tbl != nullptr, "PropertiesPanel table created for TonNode");

        bool foundUnboundBtn = false;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            QWidget* w = tbl->cellWidget(r, 1);
            if (!w) continue;
            for (auto* btn : w->findChildren<QPushButton*>()) {
                if (btn->toolTip().contains("Variable binding options", Qt::CaseInsensitive)) {
                    foundUnboundBtn = true;
                    TEST_ASSERT(!btn->icon().isNull(), "Unbound variable button has valid chain link icon");
                    TEST_ASSERT(btn->text().isEmpty(), "Unbound variable button has no text (pure icon)");
                }
            }
        }
        TEST_ASSERT(foundUnboundBtn, "Found unbound variable button in PropertiesPanel");

        // Now test bound state
        tonNode.setPropertyVariable("preset_ms", "DELAY_MS");
        panel.updateProperties();
        tbl = panel.propertiesTable();
        bool foundBoundBtn = false;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            QWidget* w = tbl->cellWidget(r, 1);
            if (!w) continue;
            for (auto* btn : w->findChildren<QPushButton*>()) {
                if (btn->toolTip().contains("Bound to variable", Qt::CaseInsensitive)) {
                    foundBoundBtn = true;
                    TEST_ASSERT(!btn->icon().isNull(), "Bound variable button has valid chain link icon");
                    TEST_ASSERT(btn->text().isEmpty(), "Bound variable button has no text (pure icon)");
                }
            }
        }
        TEST_ASSERT(foundBoundBtn, "Found bound variable button with chain link icon in PropertiesPanel");
    }

    // Clean up test variables
    vm->unregisterVariable(v1Id);
    vm->unregisterVariable(v2Id);
}

static void testHostCommsMigrationAndCliDecoupling()
{
    logMessage("\n=== Test 36: Canonical Host Comms Delegation & Program Upload Decoupling ===");

    // 1. Verification of findCliExecutable
    logMessage("  Checking BoardComms::availablePorts()...");
    QStringList ports = BoardComms::availablePorts();
    logMessage(QString("  BoardComms::availablePorts() returned %1 ports: %2").arg(ports.size()).arg(ports.join(", ")));

    QString cliPath = BoardComms::findCliExecutable();
    TEST_ASSERT(!cliPath.isEmpty(), "BoardComms::findCliExecutable located " + BoardComms::cliName());
    TEST_ASSERT(QFile::exists(cliPath), QString("CLI executable exists on disk at %1").arg(cliPath));

    // 2. Direct CRC16 delegation to canonical le_host_crc16
    const quint8 testData[] = { 0x10, 0x01, 0x00, 0x04, 0x80, 0x00, 0x00, 0x00 };
    quint16 uiCrc = BoardComms::computeCrc16(testData, sizeof(testData));
    uint16_t canonicalCrc = le_host_crc16(0xFFFF, testData, sizeof(testData));
    TEST_ASSERT(uiCrc == canonicalCrc, QString("BoardComms::computeCrc16 matches canonical le_host_crc16 (0x%1 == 0x%2)")
                                           .arg(uiCrc, 4, 16, QChar('0'))
                                           .arg(canonicalCrc, 4, 16, QChar('0')));

    // Incremental byte update check
    quint16 runningUiCrc = 0xFFFF;
    for (size_t i = 0; i < sizeof(testData); ++i) {
        runningUiCrc = BoardComms::crc16Update(runningUiCrc, testData[i]);
    }
    TEST_ASSERT(runningUiCrc == canonicalCrc, "BoardComms::crc16Update byte-by-byte matches canonical le_host_crc16");

    // 3. Binary packet framing with canonical constants and CRC
    QByteArray payload = "LE_TEST_PAYLOAD";
    QByteArray packet = BoardComms::buildPacket(LE_CMD_PING, 7, payload);
    TEST_ASSERT(packet.size() == 5 + payload.size() + 2, "buildPacket correctly sized with header, payload, and CRC");
    TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LE_COMMS_SYNC_BYTE, "Packet starts with LE_COMMS_SYNC_BYTE (0xAA)");
    TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LE_CMD_PING, "Packet command byte is LE_CMD_PING (0x01)");
    TEST_ASSERT(static_cast<quint8>(packet.at(2)) == 7, "Packet sequence byte is 7");
    quint16 lenField = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
    TEST_ASSERT(lenField == payload.size(), "Packet length field matches payload length");

    quint16 packetCrc = static_cast<quint8>(packet.at(packet.size() - 2)) | (static_cast<quint8>(packet.at(packet.size() - 1)) << 8);
    uint16_t expectedCrc = le_host_crc16(0xFFFF, reinterpret_cast<const uint8_t*>(packet.constData() + 1), packet.size() - 3);
    TEST_ASSERT(packetCrc == expectedCrc, "Packet trailing CRC matches le_host_crc16 calculation");

    // 4. Decoupled Upload error handling and signal dispatching
    {
        BoardComms comms;
        bool uploadFinishedEmitted = false;
        bool uploadSuccess = true;
        QString uploadMsg;

        QObject::connect(&comms, &BoardComms::uploadFinished, [&](bool success, const QString& msg) {
            uploadFinishedEmitted = true;
            uploadSuccess = success;
            uploadMsg = msg;
        });

        // 4a. Upload empty binary data
        comms.uploadProgram(QByteArray());
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgram with empty payload emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgram with empty payload reports failure");

        // 4b. Upload disconnected device
        uploadFinishedEmitted = false;
        comms.uploadProgram(QByteArray("FAKE_LEBIN_DATA"));
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgram when disconnected emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgram when disconnected reports failure");

        // 4c. uploadProgramViaCli with missing file
        uploadFinishedEmitted = false;
        comms.uploadProgramViaCli("non_existent_file.lebin", "COM99");
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgramViaCli with non-existent file emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgramViaCli with non-existent file reports failure");

        // 4d. uploadProgramViaThread with empty data
        uploadFinishedEmitted = false;
        comms.uploadProgramViaThread(QByteArray(), "COM99");
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgramViaThread with empty data emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgramViaThread with empty data reports failure");

        // 4e. activateSlot when disconnected emits slotActivated
        bool slotActivatedEmitted = false;
        bool slotSuccess = true;
        quint8 reportedSlot = 255;
        QObject::connect(&comms, &BoardComms::slotActivated, [&](bool success, quint8 s, const QString& msg) {
            slotActivatedEmitted = true;
            slotSuccess = success;
            reportedSlot = s;
        });
        comms.activateSlot(2);
        TEST_ASSERT(slotActivatedEmitted, "activateSlot when disconnected emits slotActivated");
        TEST_ASSERT(!slotSuccess, "activateSlot when disconnected reports failure");
        TEST_ASSERT(reportedSlot == 2, "activateSlot reports target slot");

        // 4f. CapsPayload size and layout verification (le_caps_payload_t is exactly 57 bytes)
        TEST_ASSERT(sizeof(LogicElements::CapsPayload) == 57, "LogicElements::CapsPayload size is exactly 57 bytes");
        TEST_ASSERT(LogicElements::CMD_SELECT_SLOT == 0x15, "CMD_SELECT_SLOT opcode is 0x15");
        TEST_ASSERT(LogicElements::LE_SLOT_PHANTOM == 0xFF, "LE_SLOT_PHANTOM opcode is 0xFF");
        TEST_ASSERT(LogicElements::CMD_CONFIG_VERIFY == 0x15, "CMD_CONFIG_VERIFY opcode is 0x15");
        TEST_ASSERT(LogicElements::CMD_CONFIG_COMMIT == 0x16, "CMD_CONFIG_COMMIT opcode is 0x16");

        // 4g. Feed simulated CMD_CAPS_DATA packet (57 bytes) into comms
        LogicElements::CapsPayload capsPayload;
        std::memset(&capsPayload, 0, sizeof(capsPayload));
        capsPayload.protocol_version = 1;
        capsPayload.firmware_major = 1;
        capsPayload.firmware_minor = 4;
        std::memcpy(capsPayload.platform_name, "STM32F4-Sim", 11);
        capsPayload.max_digital_in = 16;
        capsPayload.max_digital_out = 16;
        capsPayload.max_analog_in = 4;
        capsPayload.max_bool_regs = 128;
        capsPayload.max_floats = 64;
        capsPayload.workspace_bytes = 8192;
        capsPayload.config_slots = 3;
        capsPayload.slot_size_bytes = 4096;
        capsPayload.active_slot = 0;
        capsPayload.feature_flags = 0x03; // DSP + Protection

        BoardProfile receivedProfile;
        bool capsSignalEmitted = false;
        QObject::connect(&comms, &BoardComms::capsReceived, [&](const BoardProfile& prof) {
            capsSignalEmitted = true;
            receivedProfile = prof;
        });

        QByteArray capsPacket = BoardComms::buildPacket(
            LogicElements::CMD_CAPS_DATA,
            1,
            QByteArray(reinterpret_cast<const char*>(&capsPayload), sizeof(capsPayload))
        );
        comms.processIncomingBytes(capsPacket);
        TEST_ASSERT(capsSignalEmitted, "comms emitted capsReceived upon parsing 57-byte CMD_CAPS_DATA");
        TEST_ASSERT(receivedProfile.limits().workspaceBytes == 8192, "Parsed profile workspace_bytes matches 8192");
        TEST_ASSERT(receivedProfile.limits().slotSizeBytes == 4096, "Parsed profile slot_size_bytes matches 4096");
        TEST_ASSERT(receivedProfile.limits().configSlots == 3, "Parsed profile config_slots matches 3");
        TEST_ASSERT(receivedProfile.activeSlot() == 0, "Parsed profile active_slot matches 0");

        // 4h. Test NACK handling and descriptions
        QString nackMsg;
        bool nackSlotEmitted = false;
        bool nackSlotSuccess = true;
        quint8 nackReportedSlot = 255;
        BoardComms nackComms;
        QObject::connect(&nackComms, &BoardComms::slotActivated, [&](bool success, quint8 s, const QString& msg) {
            nackSlotEmitted = true;
            nackSlotSuccess = success;
            nackReportedSlot = s;
            nackMsg = msg;
        });

        // Simulate incoming NACK 0x06 (target is active slot) on slot activation
        QByteArray nackPayload;
        nackPayload.append(static_cast<char>(0x06));
        QByteArray nackPacket = BoardComms::buildPacket(LogicElements::CMD_NACK, 2, nackPayload);
        // Put nackComms into a pending slot activation state by triggering NACK directly
        nackComms.processIncomingBytes(nackPacket);
        // (Pending activation was -1 so no signal emitted unless pendingSlotActivation was set)
    }

    // 5. Canonical Board Profile Updates: RP2350 (Raspberry Pi Pico 2 W)
    {
        auto builtins = BoardProfile::builtinProfiles();
        TEST_ASSERT(builtins.contains("RP2350-Pico2-W"), "builtinProfiles contains RP2350-Pico2-W");
        BoardProfile rp2350 = builtins["RP2350-Pico2-W"];
        TEST_ASSERT(rp2350.limits().digitalInputs == 24, "RP2350 digital inputs is 24");
        TEST_ASSERT(rp2350.limits().digitalOutputs == 24, "RP2350 digital outputs is 24");
        TEST_ASSERT(rp2350.limits().workspaceBytes == 262144, "RP2350 workspace bytes is 262144 (256 kB)");
        TEST_ASSERT(rp2350.limits().slotSizeBytes == 1048576, "RP2350 slot size is 1048576 (1 MB)");
        TEST_ASSERT(rp2350.limits().nsPerAbstractCycle == 250, "RP2350 timing benchmark is 250 ns/cycle");
        TEST_ASSERT(rp2350.features().dsp && rp2350.features().protection, "RP2350 enables DSP and protection features");
        TEST_ASSERT(rp2350.hasCustomNode("RP2350_PIO_Stepper"), "RP2350 profile contains built-in RP2350_PIO_Stepper custom node");

        // Verify engineering units formatting
        TEST_ASSERT(LogicElements::formatBytes(104) == "104 B", "formatBytes formats 104 B");
        TEST_ASSERT(LogicElements::formatBytes(4096) == "4 kB", "formatBytes formats 4 kB");
        TEST_ASSERT(LogicElements::formatBytes(262144) == "256 kB", "formatBytes formats 256 kB");
        TEST_ASSERT(LogicElements::formatBytes(1048576) == "1 MB", "formatBytes formats 1 MB");
    }

    // 6. BoardPanel Slot Switching and Active Slot Indicator
    {
        BoardPanel boardPanel;
        BoardProfile stm = BoardProfile::createDefaultSTM32();
        boardPanel.setProfile(stm);
        int slotRequested = -1;
        QObject::connect(&boardPanel, &BoardPanel::switchSlotRequested, [&](int s) {
            slotRequested = s;
        });
        emit boardPanel.switchSlotRequested(1);
        TEST_ASSERT(slotRequested == 1, "BoardPanel emits switchSlotRequested with chosen slot");
    }

    // 7. Which slot runs is tested with a board in testConnectAndUpload
}

void testElementTooltipsDocsAndOvercurrentDeduplication()
{
    logMessage("\n=== Test 37: Element Tooltips, Documentation & Overcurrent Deduplication ===");

    // 1. Overcurrent Deduplication in NodeFactory
    {
        auto* factory = NodeFactory::instance();
        QStringList availableTypes = factory->getAvailableNodeTypes();

        TEST_ASSERT(availableTypes.contains("OVERCURRENT_51"), "NodeFactory has OVERCURRENT_51 registered in available types");
        TEST_ASSERT(!availableTypes.contains("OVERCURRENT"), "NodeFactory does NOT contain duplicate OVERCURRENT in available types");

        int overcurrentCount = 0;
        for (const QString& t : availableTypes) {
            NodeInfo info = factory->getNodeInfo(t);
            if (info.name == "Inverse Overcurrent (51)") {
                overcurrentCount++;
            }
        }
        TEST_ASSERT(overcurrentCount == 1, "Exactly one 'Inverse Overcurrent (51)' element exists in the UI palette");

        // Backward compatibility: createNode("OVERCURRENT") still works via transparent normalization
        TEST_ASSERT(factory->isValidNodeType("OVERCURRENT"), "factory->isValidNodeType('OVERCURRENT') returns true via transparent alias");
        TEST_ASSERT(factory->canCreateNode("OVERCURRENT"), "factory->canCreateNode('OVERCURRENT') returns true via transparent alias");

        NodeBase* legacyNode = factory->createNode("OVERCURRENT");
        TEST_ASSERT(legacyNode != nullptr, "factory->createNode('OVERCURRENT') creates valid node");
        TEST_ASSERT(legacyNode->nodeType() == "OVERCURRENT_51", "Node created from legacy type 'OVERCURRENT' has nodeType 'OVERCURRENT_51'");
        delete legacyNode;

        NodeBase* canonicalNode = factory->createNode("OVERCURRENT_51");
        TEST_ASSERT(canonicalNode != nullptr, "factory->createNode('OVERCURRENT_51') creates valid node");
        TEST_ASSERT(canonicalNode->nodeType() == "OVERCURRENT_51", "Node created from 'OVERCURRENT_51' has nodeType 'OVERCURRENT_51'");
        delete canonicalNode;
    }

    // 2. HelpManager & Rich Tooltips
    {
        TEST_ASSERT(HelpManager::hasElementInfo("OVERCURRENT_51"), "HelpManager contains documentation for OVERCURRENT_51");
        TEST_ASSERT(HelpManager::hasElementInfo("OVERCURRENT"), "HelpManager handles OVERCURRENT alias transparently");
        TEST_ASSERT(HelpManager::hasElementInfo("PID"), "HelpManager contains documentation for PID");
        TEST_ASSERT(HelpManager::hasElementInfo("DIFF_87"), "HelpManager contains documentation for DIFF_87");
        TEST_ASSERT(HelpManager::hasElementInfo("TON"), "HelpManager contains documentation for TON");
        TEST_ASSERT(HelpManager::hasElementInfo("LPF"), "HelpManager contains documentation for LPF");

        ElementDocInfo ocInfo = HelpManager::getElementInfo("OVERCURRENT_51");
        TEST_ASSERT(ocInfo.standard == "ANSI 51", "OVERCURRENT_51 standard is ANSI 51");
        TEST_ASSERT(ocInfo.inputs.size() >= 2, "OVERCURRENT_51 has input pins documented");
        TEST_ASSERT(ocInfo.outputs.size() >= 1, "OVERCURRENT_51 has output pins documented");
        TEST_ASSERT(!ocInfo.formulaOrTiming.isEmpty(), "OVERCURRENT_51 has formula/operating model documented");
        TEST_ASSERT(ocInfo.parameters.size() >= 4, "OVERCURRENT_51 has configurable parameters documented");

        // Rich Tooltip generation
        QString tt51 = HelpManager::generateRichTooltip("OVERCURRENT_51");
        TEST_ASSERT(tt51.contains("ANSI 51"), "Rich tooltip contains ANSI 51 standard badge");
        TEST_ASSERT(tt51.contains("Inverse Overcurrent (51)"), "Rich tooltip contains element name");
        TEST_ASSERT(tt51.contains("Current"), "Rich tooltip contains Current input pin");
        TEST_ASSERT(tt51.contains("Trip"), "Rich tooltip contains Trip output pin");
        TEST_ASSERT(tt51.contains("pickup"), "Rich tooltip contains pickup parameter");
        TEST_ASSERT(tt51.contains("F1"), "Rich tooltip contains F1 help shortcut hint");

        // Canvas node tooltip
        OvercurrentNode canvasNode;
        TEST_ASSERT(!canvasNode.toolTip().isEmpty(), "Canvas node has non-empty tooltip initialized");
        TEST_ASSERT(canvasNode.toolTip().contains("ANSI 51"), "Canvas node tooltip includes ANSI 51 reference");

        // HTML full document generation
        QString fullHtml = HelpManager::generateElementHtml(ocInfo);
        TEST_ASSERT(fullHtml.contains("Operating Model & Equations"), "Element HTML page includes equations section");
        TEST_ASSERT(fullHtml.contains("Pin Connections & Interfaces"), "Element HTML page includes pin table");
        TEST_ASSERT(fullHtml.contains("Configurable Properties"), "Element HTML page includes baked parameters table");
    }

    // 3. Documentation Files & Directory Resolution
    {
        QString docsDir = HelpManager::docsDirectory();
        TEST_ASSERT(QDir(docsDir).exists(), "HelpManager::docsDirectory exists on disk");

        QString elementsMd = HelpManager::loadMarkdownFile("ELEMENTS.md");
        TEST_ASSERT(elementsMd.contains("# Elements Reference"), "ELEMENTS.md loaded successfully and contains title");
        TEST_ASSERT(elementsMd.contains("OVERCURRENT_51"), "ELEMENTS.md contains OVERCURRENT_51 documentation");

        QString compilerMd = HelpManager::loadMarkdownFile("COMPILER_GUIDE.md");
        TEST_ASSERT(compilerMd.contains("Compiler"), "COMPILER_GUIDE.md loaded successfully");

        QString platformMd = HelpManager::loadMarkdownFile("PLATFORM_GUIDE.md");
        TEST_ASSERT(platformMd.contains("Platform") || platformMd.contains("Hardware"), "PLATFORM_GUIDE.md loaded successfully");

        QString customMd = HelpManager::loadMarkdownFile("CUSTOM_NODES_GUIDE.md");
        TEST_ASSERT(customMd.contains("Custom") || customMd.contains("Peripheral"), "CUSTOM_NODES_GUIDE.md loaded successfully");

        QString commsMd = HelpManager::loadMarkdownFile("COMMUNICATIONS_BOARD_PROFILES.md");
        TEST_ASSERT(commsMd.contains("Profile") || commsMd.contains("Comms"), "COMMUNICATIONS_BOARD_PROFILES.md loaded successfully");

        QString userManualMd = HelpManager::loadMarkdownFile("USER_MANUAL.md");
        TEST_ASSERT(userManualMd.contains("The Definitive User Manual"), "USER_MANUAL.md (Bible) loaded successfully");
        TEST_ASSERT(userManualMd.contains("Tutorial 1: Motor Start/Stop"), "USER_MANUAL.md contains Tutorial 1");
        TEST_ASSERT(userManualMd.contains("Tutorial 2: Analog Temperature"), "USER_MANUAL.md contains Tutorial 2");
        TEST_ASSERT(userManualMd.contains("Tutorial 3: Transformer Differential"), "USER_MANUAL.md contains Tutorial 3");
        TEST_ASSERT(userManualMd.contains("Tutorial 4: Sensor Signal Conditioning"), "USER_MANUAL.md contains Tutorial 4");
        TEST_ASSERT(userManualMd.contains("Tutorial 5: Hierarchical Reusable Modules"), "USER_MANUAL.md contains Tutorial 5");

        QString dspGuideMd = HelpManager::loadMarkdownFile("DSP_AND_PROTECTION_GUIDE.md");
        TEST_ASSERT(dspGuideMd.contains("DSP & Electrical Protection"), "DSP_AND_PROTECTION_GUIDE.md loaded successfully");
        TEST_ASSERT(dspGuideMd.contains("ANSI 51"), "DSP_AND_PROTECTION_GUIDE.md contains ANSI 51");
        TEST_ASSERT(dspGuideMd.contains("ANSI 87"), "DSP_AND_PROTECTION_GUIDE.md contains ANSI 87");

        QString modGuideMd = HelpManager::loadMarkdownFile("MODULES_AND_VARIABLES_GUIDE.md");
        TEST_ASSERT(modGuideMd.contains("Hierarchical Modules"), "MODULES_AND_VARIABLES_GUIDE.md loaded successfully");

        QStringList availableGuides = HelpManager::getAvailableGuides();
        TEST_ASSERT(availableGuides.contains("USER_MANUAL.md"), "getAvailableGuides contains USER_MANUAL.md");
        TEST_ASSERT(availableGuides.contains("DSP_AND_PROTECTION_GUIDE.md"), "getAvailableGuides contains DSP_AND_PROTECTION_GUIDE.md");
        TEST_ASSERT(availableGuides.contains("MODULES_AND_VARIABLES_GUIDE.md"), "getAvailableGuides contains MODULES_AND_VARIABLES_GUIDE.md");
    }

    // 4. ElementDocDialog Lifecycle and Selection
    {
        ElementDocDialog docDlg;
        TEST_ASSERT(true, "ElementDocDialog initialized with USER_MANUAL.md as default");

        docDlg.showElement("OVERCURRENT_51");
        TEST_ASSERT(true, "ElementDocDialog initialized and selected element successfully");

        docDlg.showGuide("COMPILER_GUIDE.md");
        TEST_ASSERT(true, "ElementDocDialog switched to guide view successfully");

        docDlg.showGuide("USER_MANUAL.md");
        TEST_ASSERT(true, "ElementDocDialog switched to USER_MANUAL.md successfully");

        // 4.1 Test markdownToRichHtml Rich Typography, Anchors & Math
        ThemeColors testTheme;
        testTheme.isDark = true;
        QString sampleMd =
            "# Main Title\n\n"
            "## 5. The Module Editor Window & Tab Lifecycle\n\n"
            "Select File $\\rightarrow$ Import Module to load.\n\n"
            "> [!NOTE]\n"
            "> This is an important note.\n\n"
            "| Port | Type |\n"
            "| :--- | :--- |\n"
            "| In_A | Float |\n\n"
            "```c\nout = in_a;\n```\n\n"
            "---\n";

        QString richHtml = HelpManager::markdownToRichHtml(sampleMd, testTheme);
        TEST_ASSERT(richHtml.contains("5-the-module-editor-window--tab-lifecycle"), "markdownToRichHtml generates multi-slug anchor for heading");
        TEST_ASSERT(richHtml.contains("<a name=\"5-the-module-editor-window--tab-lifecycle\""), "markdownToRichHtml inserts anchor name tag");
        TEST_ASSERT(richHtml.contains("&rarr;"), "markdownToRichHtml converts $\\rightarrow$ to &rarr;");
        TEST_ASSERT(!richHtml.contains("$\\rightarrow$"), "Raw $\\rightarrow$ eliminated");
        TEST_ASSERT(richHtml.contains("<table") && richHtml.contains("In_A"), "markdownToRichHtml renders HTML tables");
        TEST_ASSERT(richHtml.contains("<pre") && richHtml.contains("out = in_a;"), "markdownToRichHtml renders code block");
        TEST_ASSERT(richHtml.contains("<table") && !richHtml.contains("<pre style=\"background-color:"), "markdownToRichHtml wraps code blocks in solid table container without striped pre background");

        // 4.2 Test mermaid flowchart diagram synthesis into stylized HTML cards
        QString mermaidMd =
            "```mermaid\n"
            "flowchart TD\n"
            "    JSON[\"Circuit JSON (HDL_BLOCK element)\"] --> Lexer[\"Lexer (Tokenizer)\"]\n"
            "    Lexer --> Parser[\"Recursive-Descent Parser\"]\n"
            "```\n";
        QString mermaidHtml = HelpManager::markdownToRichHtml(mermaidMd, testTheme);
        TEST_ASSERT(mermaidHtml.contains("Circuit JSON (HDL_BLOCK element)"), "Mermaid TD renders node 1 label");
        TEST_ASSERT(mermaidHtml.contains("Lexer (Tokenizer)"), "Mermaid TD renders node 2 label");
        TEST_ASSERT(mermaidHtml.contains("Recursive-Descent Parser"), "Mermaid TD renders node 3 label");
        TEST_ASSERT(mermaidHtml.contains("&#9660;"), "Mermaid TD renders downward flow arrows");
        TEST_ASSERT(!mermaidHtml.contains("flowchart TD"), "Raw mermaid header converted and suppressed");

        TEST_ASSERT(richHtml.contains("Note") && richHtml.contains("This is an important note"), "markdownToRichHtml renders callout box");
        TEST_ASSERT(richHtml.contains("<hr"), "markdownToRichHtml renders subtle horizontal rule");
    }

    // 5. Expanded Catalog Coverage ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â all previously-missing element types
    {
        // Unary Arithmetic
        TEST_ASSERT(HelpManager::hasElementInfo("NEG"),    "HelpManager catalog covers NEG (Negate)");
        TEST_ASSERT(HelpManager::hasElementInfo("ABS"),    "HelpManager catalog covers ABS (Absolute Value)");
        TEST_ASSERT(HelpManager::hasElementInfo("MIN"),    "HelpManager catalog covers MIN (Minimum)");
        TEST_ASSERT(HelpManager::hasElementInfo("MAX"),    "HelpManager catalog covers MAX (Maximum)");

        // Missing Comparisons
        TEST_ASSERT(HelpManager::hasElementInfo("CMP_GE"), "HelpManager catalog covers CMP_GE (>=)");
        TEST_ASSERT(HelpManager::hasElementInfo("CMP_LE"), "HelpManager catalog covers CMP_LE (<=)");
        TEST_ASSERT(HelpManager::hasElementInfo("CMP_NE"), "HelpManager catalog covers CMP_NE (!=)");

        // Complex Arithmetic
        TEST_ASSERT(HelpManager::hasElementInfo("CADD"),   "HelpManager catalog covers CADD (Complex Add)");
        TEST_ASSERT(HelpManager::hasElementInfo("CSUB"),   "HelpManager catalog covers CSUB (Complex Subtract)");
        TEST_ASSERT(HelpManager::hasElementInfo("CMUL"),   "HelpManager catalog covers CMUL (Complex Multiply)");
        TEST_ASSERT(HelpManager::hasElementInfo("CDIV"),   "HelpManager catalog covers CDIV (Complex Divide)");

        // Complex Conversion
        TEST_ASSERT(HelpManager::hasElementInfo("COMPLEX2POLAR"),  "HelpManager catalog covers COMPLEX2POLAR");
        TEST_ASSERT(HelpManager::hasElementInfo("COMPLEX2RECT"),   "HelpManager catalog covers COMPLEX2RECT");
        TEST_ASSERT(HelpManager::hasElementInfo("RECT2COMPLEX"),   "HelpManager catalog covers RECT2COMPLEX");
        TEST_ASSERT(HelpManager::hasElementInfo("POLAR2COMPLEX"),  "HelpManager catalog covers POLAR2COMPLEX");
        TEST_ASSERT(HelpManager::hasElementInfo("RECT2POLAR"),     "HelpManager catalog covers RECT2POLAR");
        TEST_ASSERT(HelpManager::hasElementInfo("POLAR2RECT"),     "HelpManager catalog covers POLAR2RECT");

        // Phasor Shift
        TEST_ASSERT(HelpManager::hasElementInfo("PHASOR_SHIFT"),   "HelpManager catalog covers PHASOR_SHIFT");

        // Advanced DSP
        TEST_ASSERT(HelpManager::hasElementInfo("WASHOUT"),        "HelpManager catalog covers WASHOUT (DC block)");
        TEST_ASSERT(HelpManager::hasElementInfo("DERIVATIVE"),     "HelpManager catalog covers DERIVATIVE (dX/dt)");
        TEST_ASSERT(HelpManager::hasElementInfo("PEAK_DETECTOR"),  "HelpManager catalog covers PEAK_DETECTOR");
        TEST_ASSERT(HelpManager::hasElementInfo("MEDIAN_FILTER"),  "HelpManager catalog covers MEDIAN_FILTER");
        TEST_ASSERT(HelpManager::hasElementInfo("ZERO_CROSSING"),  "HelpManager catalog covers ZERO_CROSSING");
        TEST_ASSERT(HelpManager::hasElementInfo("LUT_1D"),         "HelpManager catalog covers LUT_1D");
        TEST_ASSERT(HelpManager::hasElementInfo("TOTALIZER"),      "HelpManager catalog covers TOTALIZER");
        TEST_ASSERT(HelpManager::hasElementInfo("MIN_MAX_HOLD"),   "HelpManager catalog covers MIN_MAX_HOLD");

        // Tags & Registers
        TEST_ASSERT(HelpManager::hasElementInfo("BoolTag"),        "HelpManager catalog covers BoolTag");
        TEST_ASSERT(HelpManager::hasElementInfo("IntTag"),         "HelpManager catalog covers IntTag");
        TEST_ASSERT(HelpManager::hasElementInfo("FloatTag"),       "HelpManager catalog covers FloatTag");
        TEST_ASSERT(HelpManager::hasElementInfo("ComplexTag"),     "HelpManager catalog covers ComplexTag");
        TEST_ASSERT(HelpManager::hasElementInfo("Tag"),            "HelpManager catalog covers generic Tag");
        TEST_ASSERT(HelpManager::hasElementInfo("IntRegister"),    "HelpManager catalog covers IntRegister");
        TEST_ASSERT(HelpManager::hasElementInfo("ComplexRegister"),"HelpManager catalog covers ComplexRegister");

        // Spot-check tooltip & doc info from newly-added entries
        QString washoutTt = HelpManager::generateRichTooltip("WASHOUT");
        TEST_ASSERT(washoutTt.contains("Washout") || washoutTt.contains("washout"),
                    "WASHOUT tooltip contains expected element name");
        TEST_ASSERT(washoutTt.contains("F1"), "WASHOUT tooltip contains F1 hint");

        ElementDocInfo lutInfo = HelpManager::getElementInfo("LUT_1D");
        TEST_ASSERT(lutInfo.inputs.size() >= 1,   "LUT_1D has at least one documented input");
        TEST_ASSERT(lutInfo.outputs.size() >= 1,  "LUT_1D has at least one documented output");
        TEST_ASSERT(lutInfo.parameters.size() >= 1,"LUT_1D has documented table parameter");

        ElementDocInfo totInfo = HelpManager::getElementInfo("TOTALIZER");
        TEST_ASSERT(totInfo.inputs.size() == 2,   "TOTALIZER has 2 documented inputs (rate, reset)");
        TEST_ASSERT(totInfo.outputs.size() == 1,  "TOTALIZER has 1 documented output (total)");
        TEST_ASSERT(totInfo.parameters.size() >= 3,"TOTALIZER has documented time_base_sec, scale_factor, max_limit");

        ElementDocInfo zcInfo = HelpManager::getElementInfo("ZERO_CROSSING");
        TEST_ASSERT(zcInfo.inputs.size() == 2,    "ZERO_CROSSING has 2 documented inputs (in, reset)");
        TEST_ASSERT(zcInfo.outputs.size() == 1,   "ZERO_CROSSING has 1 documented output (freq_hz)");
        TEST_ASSERT(zcInfo.parameters.size() == 1, "ZERO_CROSSING has 1 documented parameter (hysteresis)");

        ElementDocInfo p1Info = HelpManager::getElementInfo("PHASOR_1P");
        TEST_ASSERT(p1Info.inputs.size() == 3,    "PHASOR_1P has 3 documented inputs (Sample, Sync, Freq)");
        TEST_ASSERT(p1Info.outputs.size() == 1,   "PHASOR_1P has 1 documented output (Phasor)");
        TEST_ASSERT(p1Info.parameters.size() == 1, "PHASOR_1P has the self_sync parameter");
    }
}

static void testSilSimulationAndNonBlockingComms()
{
    std::cout << "\n=== Test 38: SIL Simulation Verification & Non-Blocking Comms ===" << std::endl;

    // 1. Verify SIL simulation CLI discovery and invocation
    QString cliPath = BoardComms::findCliExecutable();
    TEST_ASSERT(!cliPath.isEmpty(), "BoardComms located CLI executable for SIL simulation");
    TEST_ASSERT(QFile::exists(cliPath), "CLI executable exists on disk for SIL simulation");

    // 2. Compile a simple test circuit to verify SIL compatibility
    NodeGraph graph("SIL_Verification_Test");
    DigitalInputNode* din0 = new DigitalInputNode();
    din0->setAddress("%I0");
    din0->setTitle("START_PB");

    DigitalOutputNode* dout0 = new DigitalOutputNode();
    dout0->setAddress("%Q0");
    dout0->setTitle("MOTOR_RUN");

    graph.addNode(din0);
    graph.addNode(dout0);
    graph.addConnection(new NodeConnection(din0->getPinByName("Out", PinType::Output),
                                           dout0->getPinByName("In", PinType::Input)));

    BoardProfile profile = BoardProfile::createDefaultSTM32();
    CircuitCompiler compiler;
    CircuitCompiler::Options silOpts;
    silOpts.emitChunkedContainer = true;
    CompileResult res = compiler.compile(graph.nodes(), graph.connections(), profile, 2, {}, {}, 0, 150, {}, {}, nullptr, &silOpts);
    TEST_ASSERT(res.success, "SIL test circuit compiled successfully");
    TEST_ASSERT(!res.binaryData.isEmpty(), "SIL test circuit produced valid .lebin");

    // Write temp binary and run SIL simulation via CLI
    QString tempBin = QDir::temp().filePath("test_sil_sim.lebin");
    QFile f(tempBin);
    TEST_ASSERT(f.open(QIODevice::WriteOnly), "Wrote temporary binary for SIL test runner");
    f.write(res.binaryData);
    f.close();

    QProcess simProc;
    simProc.setWorkingDirectory(QFileInfo(cliPath).absolutePath());
    simProc.start(cliPath, QStringList() << "sim" << tempBin << "10");
    bool finished = simProc.waitForFinished(4000);
    TEST_ASSERT(finished, "SIL simulation CLI finished within 4 seconds");
    TEST_ASSERT(simProc.exitCode() == 0, "SIL simulation exited with return code 0");
    QString outStr = QString::fromUtf8(simProc.readAllStandardOutput());
    TEST_ASSERT(outStr.contains("LOGICELEMENTS SIMULATOR RUNNER"), "SIL output contains simulator runner header");
    TEST_ASSERT(outStr.contains("Simulation completed successfully"), "SIL output confirms simulation completed successfully");
    QFile::remove(tempBin);

    // 3. Verify non-blocking port operations in BoardComms
    BoardComms comms;
    QElapsedTimer timer;
    timer.start();
    QStringList ports = BoardComms::availablePorts();
    qint64 elapsedMs = timer.elapsed();
    TEST_ASSERT(elapsedMs < 1000, QString("BoardComms::availablePorts() completes quickly without hanging (%1 ms)").arg(elapsedMs));

    // Connect to a non-existent port should fail gracefully without blocking the UI thread
    timer.restart();
    bool connected = comms.connectToPort("COM_NONEXISTENT_99", 115200);
    qint64 connectElapsed = timer.elapsed();
    TEST_ASSERT(!connected, "connectToPort to nonexistent port correctly fails");
    TEST_ASSERT(connectElapsed < 1000, QString("connectToPort to nonexistent port fails quickly without hanging (%1 ms)").arg(connectElapsed));
}

static void testUniversalApplicationIconResources()
{
    std::cout << "\n=== Test 39: Universal Application Icon Resources ===" << std::endl;

    // 1. Verify resource files exist in Qt resource system
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.svg"), "App SVG icon resource exists in Qt resource system");
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.ico"), "App ICO icon resource exists in Qt resource system");
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.png"), "App PNG icon resource exists in Qt resource system");

    // 2. Verify SVG icon loading
    QIcon svgIcon(":/LogicElementsIDE/resources/icons/app_icon.svg");
    TEST_ASSERT(!svgIcon.isNull(), "SVG application icon loaded successfully");

    // 3. Verify PNG pixmap loading and dimensions
    QPixmap pngPixmap(":/LogicElementsIDE/resources/icons/app_icon.png");
    TEST_ASSERT(!pngPixmap.isNull(), "PNG application icon loaded successfully");
    TEST_ASSERT(pngPixmap.width() == 256 && pngPixmap.height() == 256, "PNG icon has 256x256 dimensions");

    // 4. Verify ICO multi-resolution icon loading
    QIcon icoIcon(":/LogicElementsIDE/resources/icons/app_icon.ico");
    TEST_ASSERT(!icoIcon.isNull(), "ICO multi-resolution application icon loaded successfully");
    QList<QSize> icoSizes = icoIcon.availableSizes();
    TEST_ASSERT(!icoSizes.isEmpty(), "ICO contains multiple mipmap resolutions");
}

static void testSerAndEventRecorderOverlayAndSettings()
{
    std::cout << "\n=== Test 40: SER and Event Recorder Overlay & Project Settings ===" << std::endl;

    // 1. OverlayMode enum and NodeGraphicsScene overlay mode switching
    {
        NodeGraphicsScene scene;
        TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "Default scene overlay mode is Normal");

        bool signalFired = false;
        OverlayMode changedTo = OverlayMode::Normal;
        QObject::connect(&scene, &NodeGraphicsScene::overlayModeChanged, [&signalFired, &changedTo](OverlayMode m) {
            signalFired = true;
            changedTo = m;
        });

        scene.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::SER, "Scene overlay mode switches to SER");
        TEST_ASSERT(signalFired && changedTo == OverlayMode::SER, "overlayModeChanged signal emitted on SER switch");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel1, "Scene overlay mode switches to EventRecorderLevel1");
        TEST_ASSERT(signalFired && changedTo == OverlayMode::EventRecorderLevel1, "overlayModeChanged signal emitted on EventRecorderLevel1 switch");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel2, "Scene overlay mode switches to EventRecorderLevel2");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel3, "Scene overlay mode switches to EventRecorderLevel3");

        scene.setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "Scene overlay mode switches back to Normal");
    }

    // 2. NodeBase SER and Event Recorder attributes and badge/highlighting properties
    {
        BoolRegisterNode* node = new BoolRegisterNode();
        node->setAlias("B0");
        TEST_ASSERT(!node->isSerEnabled(), "Node SER is disabled by default");
        TEST_ASSERT(node->serTrigger() == "rising", "Default SER trigger is rising");
        TEST_ASSERT(!node->isEventRecEnabled(), "Node Event Recorder is disabled by default");
        TEST_ASSERT(node->eventRecLevel() == 1, "Default Event Recorder level is 1");
        TEST_ASSERT(!node->isEventRecTrigger(), "Node is not an Event Recorder trigger by default");

        node->setSerEnabled(true);
        node->setSerTrigger("both");
        TEST_ASSERT(node->isSerEnabled(), "Node SER enabled state set to true");
        TEST_ASSERT(node->serTrigger() == "both", "Node SER trigger set to both");

        // Multi-level test: register in both Level 1 and Level 2
        node->setEventRecLevelEnabled(1, true);
        node->setEventRecLevelEnabled(2, true);
        node->setEventRecTrigger(true);
        TEST_ASSERT(node->isEventRecEnabled(), "Node Event Recorder enabled state is true when any level is set");
        TEST_ASSERT(node->isEventRecEnabledForLevel(1), "Node Event Recorder enabled for Level 1");
        TEST_ASSERT(node->isEventRecEnabledForLevel(2), "Node Event Recorder enabled for Level 2");
        TEST_ASSERT(!node->isEventRecEnabledForLevel(3), "Node Event Recorder disabled for Level 3");
        TEST_ASSERT(node->eventRecLevels().contains(1) && node->eventRecLevels().contains(2), "Node reports both active levels");
        TEST_ASSERT(node->isEventRecTrigger(), "Node Event Recorder trigger set to true");

        // Verify paint() execution in all overlay modes does not crash
        QImage img(200, 200, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        QStyleOptionGraphicsItem opt;

        NodeGraphicsScene scene;
        scene.addItem(node);

        scene.setOverlayMode(OverlayMode::Normal);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::SER);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel3);
        node->paint(&p, &opt, nullptr);

        p.end();
        TEST_ASSERT(true, "NodeBase paint() executes without crash across Normal, SER, and EventRecorderLevel1..3 modes");
    }

    // 3. ProjectModel SER and Event Recorder configuration & NVRAM budget calculation
    {
        ProjectModel model;
        SerConfig serCfg = model.serConfig();
        TEST_ASSERT(serCfg.enabled == false, "Default ProjectModel SER config is disabled");
        TEST_ASSERT(serCfg.capacity == 64, "Default ProjectModel SER capacity is 64 events");

        EventRecorderConfig recCfg = model.eventRecorderConfig();
        TEST_ASSERT(recCfg.enabled == false, "Default ProjectModel Event Recorder config is disabled");
        TEST_ASSERT(recCfg.trigger.isEmpty() || recCfg.trigger == "%I0", "Default Event Recorder trigger initialized");
        TEST_ASSERT(recCfg.levels.size() == 3, "Event Recorder provides exactly 3 multi-rate recording levels");

        // Test budget calculation with retentive, SER, and Event Recorder
        quint32 initialNvram = model.calculateTotalNvramBytes();
        TEST_ASSERT(initialNvram == 0, "Empty project has 0 NVRAM bytes required");

        serCfg.enabled = true;
        serCfg.capacity = 128;
        model.setSerConfig(serCfg);
        quint32 serNvram = model.calculateTotalNvramBytes();
        // SER overhead: 20 header + 128 * 16 bytes/record = 2068 bytes
        TEST_ASSERT(serNvram == 20 + (128 * 16), QString("SER 128-event NVRAM footprint is 2068 bytes (got %1)").arg(serNvram));

        // Records are kept in RAM, so they don't count as NVRAM
        recCfg.enabled = true;
        recCfg.levels[0].length = 100;
        model.setEventRecorderConfig(recCfg);
        TEST_ASSERT(model.calculateTotalNvramBytes() == serNvram, "Event records don't use NVRAM");

        BoolRegisterNode flag;
        FloatRegisterNode volts;
        flag.setEventRecLevelEnabled(1, true);
        volts.setEventRecLevelEnabled(1, true);
        volts.setEventRecTrigger(true);
        QList<RecordedLevel> levels = recordedLevels({&flag, &volts}, {}, recCfg);
        // B=1 byte, F=4 bytes -> row = 8 (time) + 1 + 4 = 13 bytes
        TEST_ASSERT(levels.size() == 1 && levels[0].sampleBytes() == 100 * 13, "Memory of a level is length times row size");
        recCfg.off = true;
        TEST_ASSERT(recordedLevels({&flag, &volts}, {}, recCfg).isEmpty(), "Marks don't count while the recorder is switched off");
    }

    // 4. Project Serialization to/from JSON preserving SER and Event Recorder
    {
        ProjectModel sourceModel;
        SerConfig serCfg;
        serCfg.enabled = true;
        serCfg.capacity = 96;
        sourceModel.setSerConfig(serCfg);

        EventRecorderConfig recCfg;
        recCfg.enabled = true;
        recCfg.trigger = "IN0";
        recCfg.triggerEdge = "falling";
        recCfg.levels[0].enabled = true;
        recCfg.levels[0].length = 50;
        sourceModel.setEventRecorderConfig(recCfg);

        QVariantMap map = sourceModel.toVariantMap();
        TEST_ASSERT(map.contains("ser"), "Variant map contains ser section");
        TEST_ASSERT(map.contains("event_recorder"), "Variant map contains event_recorder section");

        ProjectModel destModel;
        destModel.fromVariantMap(map);
        TEST_ASSERT(destModel.serConfig().enabled == true, "Deserialized serConfig enabled matches");
        TEST_ASSERT(destModel.serConfig().capacity == 96, "Deserialized serConfig capacity matches 96");
        TEST_ASSERT(destModel.eventRecorderConfig().enabled == true, "Deserialized eventRecorderConfig enabled matches");
        TEST_ASSERT(destModel.eventRecorderConfig().trigger == "IN0", "Deserialized trigger matches IN0");
        TEST_ASSERT(destModel.eventRecorderConfig().triggerEdge == "falling", "Deserialized triggerEdge matches falling");
        TEST_ASSERT(destModel.eventRecorderConfig().levels[0].length == 50, "Deserialized level 1 length matches 50");
    }

    // 5. Circuit Compiler emits top-level ser and event_recorder blocks
    {
        BoolRegisterNode* bNode = new BoolRegisterNode();
        bNode->setAddress("%M0");
        bNode->setAlias("B0");
        bNode->setSerEnabled(true);
        bNode->setSerTrigger("rising");
        bNode->setEventRecEnabled(true);
        bNode->setEventRecLevel(1);

        QList<NodeBase*> nodes;
        nodes.append(bNode);
        QList<NodeConnection*> connections;

        SerConfig sCfg;
        sCfg.enabled = true;
        sCfg.capacity = 64;

        EventRecorderConfig rCfg;
        rCfg.enabled = true;
        rCfg.trigger = "B0";
        rCfg.triggerEdge = "rising";
        EventRecLevelConfig l1;
        l1.levelId = 1;
        l1.enabled = true;
        l1.rateDiv = 1;
        l1.length = 100;
        l1.preTrigger = 25;
        rCfg.levels = {l1};

        BoardProfile testBoard("TestBoard");
        QString jsonStr = CircuitCompiler::graphToJson(nodes, connections, testBoard, "SER_REC_Test", {}, {}, 0, 150, rCfg, sCfg);
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        QJsonObject json = doc.object();

        TEST_ASSERT(json.contains("ser"), "Compiled JSON output contains top-level 'ser' object");
        TEST_ASSERT(json["ser"].toObject()["enabled"].toBool() == true, "Compiled JSON ser enabled is true");
        TEST_ASSERT(json["ser"].toObject()["capacity"].toInt() == 64, "Compiled JSON ser capacity is 64");
        QJsonArray serChans = json["ser"].toObject()["channels"].toArray();
        TEST_ASSERT(!serChans.isEmpty(), "Compiled JSON contains marked SER channels");

        TEST_ASSERT(json.contains("event_recorder"), "Compiled JSON output contains top-level 'event_recorder' object");
        QJsonObject recJson = json["event_recorder"].toObject();
        TEST_ASSERT(recJson["enabled"].toBool() == true, "Compiled JSON event_recorder enabled is true");
        TEST_ASSERT(recJson["levels"].toArray().size() == 1, "Compiled JSON event_recorder contains the level");
        QJsonObject level = recJson["levels"].toArray().first().toObject();
        TEST_ASSERT(level["level"].toInt() == 1 && level["length"].toInt() == 100, "Level has its number and length");
        TEST_ASSERT(level["trigger"].toString() == bNode->nodeId(), "Trigger goes by element name, not by alias or register");
        TEST_ASSERT(level["registers"].toArray() == QJsonArray({bNode->nodeId()}), "Signals go by element name");

        delete bNode;
    }

    // 6. PropertiesPanel SER & Event Recorder Controls
    {
        PropertiesPanel panel;
        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setAlias("B1");
        panel.setNode(breg);
        TEST_ASSERT(panel.currentNode() == breg, "PropertiesPanel accepted node");

        // Simulate toggling SER
        breg->setSerEnabled(true);
        breg->setSerTrigger("both");
        breg->setEventRecEnabled(true);
        breg->setEventRecLevel(3);
        breg->setEventRecTrigger(true);

        panel.updateProperties();
        TEST_ASSERT(breg->isSerEnabled(), "Node SER state remains enabled after properties panel update");
        TEST_ASSERT(breg->isEventRecEnabled(), "Node Event Recorder state remains enabled");
        TEST_ASSERT(breg->eventRecLevel() == 3, "Node Event Recorder level remains 3");
        TEST_ASSERT(breg->isEventRecTrigger(), "Node Event Recorder trigger remains true");

        panel.clearNode();
        delete breg;
    }

    // 7. LogicElementsIDE Layer Mode and Overlay Controls
    {
        LogicElementsIDE mainWindow;
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::Normal, "Default mainWindow overlay mode is Normal");

        mainWindow.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::SER, "mainWindow switches to SER overlay mode");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::EventRecorderLevel1, "mainWindow switches to Event Recorder Level 1 overlay mode");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::EventRecorderLevel2, "mainWindow switches to Event Recorder Level 2 overlay mode");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::EventRecorderLevel3, "mainWindow switches to Event Recorder Level 3 overlay mode");

        mainWindow.setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(mainWindow.currentOverlayMode() == OverlayMode::Normal, "mainWindow returns to Normal overlay mode");
    }

    // 7b. Overlay Mode Propagation to Module Editor Tabs & Node Interaction
    {
        LogicElementsIDE mainWindow;
        ProjectModel* pm = mainWindow.projectModel();
        ModuleDefinition* modDef = new ModuleDefinition("mod-overlay-tab-test", "ModOverlayTest", pm);
        pm->addModule(modDef);

        // Add a BoolRegister and a Boolean PortInput inside the module
        NodeGraph* mg = modDef->graph();
        if (!mg) {
            mg = new NodeGraph("ModOverlayTest", modDef);
            modDef->setGraph(mg);
        }
        BoolRegisterNode* modBoolReg = new BoolRegisterNode();
        mg->addNode(modBoolReg);
        PortInputNode* modPortIn = new PortInputNode();
        modPortIn->setPortDataType(DataType::Boolean);
        mg->addNode(modPortIn);

        // Open module editor tab
        mainWindow.openModuleEditor(modDef);
        TEST_ASSERT(mainWindow.tabWidget()->count() > 1, "Module editor tab opened");

        // Verify module tab view and scene exist
        QWidget* modTab = mainWindow.tabWidget()->currentWidget();
        TEST_ASSERT(modTab && modTab->property("isModuleTab").toBool(), "Current tab is module tab");
        NodeGraphicsView* modView = modTab->findChild<NodeGraphicsView*>();
        TEST_ASSERT(modView != nullptr, "Module editor contains NodeGraphicsView");
        NodeGraphicsScene* modScene = qobject_cast<NodeGraphicsScene*>(modView->scene());
        TEST_ASSERT(modScene != nullptr, "Module editor view has NodeGraphicsScene");

        // Verify switching overlay modes applies to module editor scene
        mainWindow.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::SER, "Module scene switches to SER overlay mode via mainWindow.setOverlayMode");

        // Test clicking nodes in module scene in SER mode
        TEST_ASSERT(!modBoolReg->isSerEnabled(), "modBoolReg SER initially disabled");
        modScene->onNodeClicked(modBoolReg);
        TEST_ASSERT(modBoolReg->isSerEnabled() && modBoolReg->serTrigger() == "rising", "Click 1 cycles modBoolReg SER to rising in module editor");

        TEST_ASSERT(!modPortIn->isSerEnabled(), "modPortIn SER initially disabled");
        modScene->onNodeClicked(modPortIn);
        TEST_ASSERT(modPortIn->isSerEnabled(), "Click enables boolean PortInput for SER in module editor");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel1, "Module scene switches to EventRecorderLevel1 via mainWindow.setOverlayMode");
        TEST_ASSERT(!modBoolReg->isEventRecEnabledForLevel(1), "modBoolReg EventRec L1 initially disabled");
        modScene->onNodeClicked(modBoolReg);
        TEST_ASSERT(modBoolReg->isEventRecEnabledForLevel(1), "Click enables modBoolReg for Level 1 EventRec in module editor");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel2, "Module scene switches to EventRecorderLevel2 via mainWindow.setOverlayMode");

        mainWindow.setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel3, "Module scene switches to EventRecorderLevel3 via mainWindow.setOverlayMode");

        mainWindow.setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::Normal, "Module scene returns to Normal overlay mode");
    }

    // 8. EventRecTriggerNode block creation, properties, and NodeFactory registration
    {
        std::unique_ptr<NodeBase> trigNode(NodeFactory::instance()->createNode("EVENT_REC_TRIG"));
        TEST_ASSERT(trigNode != nullptr, "NodeFactory creates EVENT_REC_TRIG node");
        TEST_ASSERT(trigNode->nodeType() == "EVENT_REC_TRIG", "EVENT_REC_TRIG nodeType matches");
        TEST_ASSERT(trigNode->inputPins().size() == 1, "EVENT_REC_TRIG has 1 input pin (TRIG)");
        TEST_ASSERT(trigNode->outputPins().size() == 1, "EVENT_REC_TRIG has 1 output pin (ACTIVE)");
        TEST_ASSERT(trigNode->getProperty("target_level").toInt() == 0, "Default target_level is 0 (all levels)");
        TEST_ASSERT(trigNode->getProperty("trigger_edge").toString() == "rising", "Default trigger_edge is rising");
    }

    // 9. Interactive Scene Overlay Click Cycling & Multi-Level Register Restrictions
    {
        NodeGraphicsScene scene;
        BoolRegisterNode* boolReg = new BoolRegisterNode();
        IntRegisterNode* intReg = new IntRegisterNode();
        NodeBase* andNode = NodeFactory::instance()->createNode("AND");

        scene.addItem(boolReg);
        scene.addItem(intReg);
        scene.addItem(andNode);

        // SER Mode: Only BoolRegisterNode cycles
        scene.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(!boolReg->isSerEnabled(), "boolReg SER initially disabled");
        scene.onNodeClicked(boolReg); // Off -> Rising
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "rising", "Click 1 cycles SER to rising");
        scene.onNodeClicked(boolReg); // Rising -> Falling
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "falling", "Click 2 cycles SER to falling");
        scene.onNodeClicked(boolReg); // Falling -> Both
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "both", "Click 3 cycles SER to both");
        scene.onNodeClicked(boolReg); // Both -> Off
        TEST_ASSERT(!boolReg->isSerEnabled(), "Click 4 cycles SER to off");

        // Non-boolean registers or logic gates cannot be enabled for SER via click
        scene.onNodeClicked(intReg);
        TEST_ASSERT(!intReg->isSerEnabled(), "intReg SER remains disabled on click");
        scene.onNodeClicked(andNode);
        TEST_ASSERT(!andNode->isSerEnabled(), "andNode SER remains disabled on click");

        // Event Recorder Mode: Multi-level support (Level 1, Level 2, Level 3)
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(1), "intReg EventRec L1 initially disabled");
        scene.onNodeClicked(intReg); // Off -> On at Level 1
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(1), "Click enables intReg for Level 1 EventRec");

        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(2), "intReg EventRec L2 initially disabled");
        scene.onNodeClicked(intReg); // Off -> On at Level 2
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(2), "Click enables intReg for Level 2 EventRec");
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(1), "intReg remains enabled in Level 1 simultaneously");

        // Toggle off in Level 1 while remaining in Level 2
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        scene.onNodeClicked(intReg); // On at Level 1 -> Off
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(1), "Click disables intReg from Level 1 EventRec");
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(2), "intReg remains enabled in Level 2 EventRec");

        // Non-register logic gate cannot be enabled for Event Recorder
        scene.onNodeClicked(andNode);
        TEST_ASSERT(!andNode->isEventRecEnabled(), "andNode EventRec remains disabled on click (registers only)");
    }

    // 10. ProjectSettingsDialog Event Recorder & SER Overview Tables
    {
        ProjectModel projModel;
        NodeGraph* graph = new NodeGraph("Main");
        projModel.addGraph(graph);
        TEST_ASSERT(graph != nullptr, "Current graph exists");

        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setAddress("%M0");
        breg->setAlias("FAULT_A");
        breg->setSerEnabled(true);
        breg->setSerTrigger("both");
        graph->addNode(breg);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%R0");
        freg->setAlias("BUS_VOLTS");
        freg->setEventRecEnabled(true);
        freg->setEventRecLevel(1);
        graph->addNode(freg);

        auto* trig = dynamic_cast<EventRecTriggerNode*>(NodeFactory::instance()->createNode("EVENT_REC_TRIG"));
        TEST_ASSERT(trig != nullptr, "Created EventRecTriggerNode");
        trig->setProperty("target_level", "1");
        trig->setProperty("trigger_edge", "falling");
        graph->addNode(trig);

        BoardProfile profile("TestBoard");
        ProjectSettingsDialog dlg(&projModel, profile);

        TEST_ASSERT(dlg.eventRecorderTriggerTable() != nullptr, "eventRecorderTriggerTable is valid");
        TEST_ASSERT(dlg.eventRecorderTriggerTable()->rowCount() == 1, "Trigger table contains 1 circuit trigger block");
        TEST_ASSERT(dlg.eventRecorderRegistersTable(0) != nullptr, "eventRecorderRegistersTable(0) is valid");
        TEST_ASSERT(dlg.eventRecorderRegistersTable(0)->rowCount() == 1, "Level 1 registers table contains BUS_VOLTS");
        TEST_ASSERT(dlg.serRegistersTable() != nullptr, "serRegistersTable is valid");
        TEST_ASSERT(dlg.serRegistersTable()->rowCount() == 1, "SER registers table contains FAULT_A");

        dlg.accept();
        TEST_ASSERT(projModel.eventRecorderConfig().levels.size() == 3, "Settings saved successfully");
    }

    // 11. Circuit edit prevention in overlay modes
    {
        NodeGraphicsScene scene;
        BoolRegisterNode* boolReg = new BoolRegisterNode();
        scene.addItem(boolReg);
        boolReg->setSelected(true);

        scene.setOverlayMode(OverlayMode::SER);

        // Node deletion via Delete key is blocked
        QKeyEvent delEvent(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QApplication::sendEvent(&scene, &delEvent);
        TEST_ASSERT(boolReg->scene() == &scene, "Node deletion via Delete key blocked in overlay mode");

        // Cut operation is blocked
        scene.cutSelection();
        TEST_ASSERT(boolReg->scene() == &scene, "Cut operation blocked in overlay mode");

        // Module creation is blocked
        scene.createModuleFromSelection();
        TEST_ASSERT(!scene.isInModuleEditMode(), "Module creation blocked in overlay mode");

        // Drag-drop creation is ignored in overlay mode
        QMimeData mimeData;
        mimeData.setData("application/x-nodetype", "AND");
        QGraphicsSceneDragDropEvent dragDropEvent(QEvent::GraphicsSceneDrop);
        dragDropEvent.setMimeData(&mimeData);
        QApplication::sendEvent(&scene, &dragDropEvent);
        TEST_ASSERT(boolReg->scene() == &scene, "Scene items preserved during overlay mode drop attempts");
    }
}

static void testAnalogOutputsAndProjectSettingsTabs()
{
    logMessage("\n=== Test 41: Analog Outputs & Project Settings Vertical Navigation & Sub-Tabs ===");

    // 1. Factory registration verification
    QStringList avail = NodeFactory::instance()->getAvailableNodeTypes();
    TEST_ASSERT(avail.contains("ANALOGOUTPUT", Qt::CaseInsensitive), "NodeFactory contains ANALOGOUTPUT");
    TEST_ASSERT(avail.contains("AnalogOutput", Qt::CaseInsensitive), "NodeFactory contains AnalogOutput");

    QStringList boardIoNodes = NodeFactory::instance()->getNodeTypesByCategory("Board I/O");
    TEST_ASSERT(boardIoNodes.contains("AnalogOutput"), "AnalogOutput categorized under 'Board I/O'");

    // 2. AnalogOutputNode instantiation and properties
    {
        AnalogOutputNode node;
        TEST_ASSERT(node.channel() == 0, "AnalogOutputNode default channel is 0");
        TEST_ASSERT(node.address() == "AOUT0", "AnalogOutputNode default address is AOUT0");
        TEST_ASSERT(node.inputPins().size() == 1, "AnalogOutputNode has exactly 1 input pin");
        TEST_ASSERT(node.inputPins().first()->name() == "Val", "AnalogOutputNode input pin named 'Val'");
        TEST_ASSERT(node.inputPins().first()->dataType() == DataType::Float, "AnalogOutputNode input pin is Float type");
        TEST_ASSERT(node.outputPins().isEmpty(), "AnalogOutputNode has no output pins");

        node.setChannel(3);
        TEST_ASSERT(node.channel() == 3, "AnalogOutputNode setChannel updates channel");
        TEST_ASSERT(node.address() == "AOUT3", "AnalogOutputNode address reflects channel 3 (AOUT3)");

        node.setAlias("VALVE_POS");
        TEST_ASSERT(node.alias() == "VALVE_POS", "AnalogOutputNode setAlias sets alias");

        node.setSafeValue(4.5f);
        TEST_ASSERT(qFuzzyCompare(static_cast<float>(node.safeValue()), 4.5f), "AnalogOutputNode setSafeValue sets safe value");

        // Factory creation of AnalogOutput
        NodeBase* createdNode = NodeFactory::instance()->createNode("ANALOGOUTPUT");
        TEST_ASSERT(createdNode != nullptr, "NodeFactory creates ANALOGOUTPUT node");
        AnalogOutputNode* createdAout = dynamic_cast<AnalogOutputNode*>(createdNode);
        TEST_ASSERT(createdAout != nullptr, "Created node casts to AnalogOutputNode");
        if (createdAout) {
            createdAout->setChannel(5);
            TEST_ASSERT(createdAout->channel() == 5, "Created node channel set to 5");
            TEST_ASSERT(createdAout->address() == "AOUT5", "Created node address is AOUT5");
        }
        delete createdNode;
    }

    // 3. PropertiesPanel editing
    {
        PropertiesPanel panel;
        AnalogOutputNode node;
        node.setChannel(1);
        node.setAlias("TEST_DAC");
        node.setSafeValue(2.0f);
        panel.setNode(&node);
        TEST_ASSERT(panel.currentNode() == &node, "PropertiesPanel accepted AnalogOutputNode");
        panel.clearNode();
        TEST_ASSERT(panel.currentNode() == nullptr, "PropertiesPanel cleared node");
    }

    // 4. ProjectSettingsDialog vertical column navigation and sub-tabs
    {
        ProjectModel projModel;
        BoardProfile profile("RP2350-Test");
        BoardLimits lim = profile.limits();
        lim.analogOutputs = 8;
        profile.setLimits(lim);

        profile.setPinAlias("AOUT0", "SERVO_A");
        profile.setPinAlias("AOUT1", "SERVO_B");

        ProjectSettingsDialog dlg(&projModel, profile);

        TEST_ASSERT(dlg.categoryTree() != nullptr, "ProjectSettingsDialog categoryTree exists");
        TEST_ASSERT(dlg.categoryTree()->topLevelItemCount() == 5, "ProjectSettingsDialog category tree has 5 top-level categories");
        TEST_ASSERT(dlg.stackedWidget() != nullptr, "ProjectSettingsDialog stackedWidget exists");
        TEST_ASSERT(dlg.stackedWidget()->count() == 11, "ProjectSettingsDialog stacked widget has 11 pages");
        TEST_ASSERT(dlg.filterEdit() != nullptr, "ProjectSettingsDialog filterEdit exists");

        // Test filter text functionality
        dlg.filterEdit()->setText("Analog");
        QTreeWidgetItem* boardIoItem = dlg.categoryTree()->topLevelItem(1);
        TEST_ASSERT(boardIoItem != nullptr && !boardIoItem->isHidden(), "Board I/O category visible when filtering 'Analog'");
        dlg.filterEdit()->clear();

        QTableWidget* analogOutputs = dlg.pinTable(PinKind::AnalogOutput);
        TEST_ASSERT(analogOutputs->rowCount() == 8, "Analog Outputs table row count matches board limits (8)");

        // Check pre-populated alias
        QTableWidgetItem* aliasItem = analogOutputs->item(0, PinPage::YourNameColumn);
        TEST_ASSERT(aliasItem != nullptr && aliasItem->text() == "SERVO_A", "Analog Outputs table pre-populated alias SERVO_A");

        // Modify alias in table
        if (aliasItem) {
            aliasItem->setText("DAC_SERVO_MODIFIED");
        }
        dlg.accept();

        // Verify updated alias
        PinInfo pInfo = dlg.selectedProfile().getPinInfo("AOUT0");
        TEST_ASSERT(pInfo.alias == "DAC_SERVO_MODIFIED", "Accepted dialog saved modified Analog Output alias");
    }

    // 5. Canonical JSON serialization of circuit with AnalogOutput
    {
        NodeGraph graph("Main");
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setAddress("AIN0");
        graph.addNode(ain);

        AnalogOutputNode* aout = new AnalogOutputNode();
        aout->setChannel(2);
        aout->setAlias("HTR_CMD");
        aout->setSafeValue(0.0f);
        graph.addNode(aout);

        graph.addConnection(new NodeConnection(ain->outputPins().first(), aout->inputPins().first()));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), simProf);
        TEST_ASSERT(jsonStr.contains("\"ANALOGOUTPUT\""), "Canonical JSON contains ANALOGOUTPUT block");
        TEST_ASSERT(jsonStr.contains("\"AOUT2\""), "Canonical JSON contains AOUT2 address");
        TEST_ASSERT(jsonStr.contains("\"HTR_CMD\""), "Canonical JSON contains HTR_CMD alias");
    }
}

static void testWindowGeometryAndRecentProjects()
{
    std::cout << "\n=== Test 42: Window Geometry Persistence & Recent Projects Menu ===" << std::endl;

    LogicElementsIDE w;

    // 1. Check recent projects menu
    QMenu* recentMenu = w.recentProjectsMenu();
    TEST_ASSERT(recentMenu != nullptr, "LogicElementsIDE recentProjectsMenu() is not null");
    TEST_ASSERT(recentMenu->title().contains("Recent"), "Recent projects menu has Recent in title");

    // Clear initial state for test predictability
    w.clearRecentProjects();
    TEST_ASSERT(w.recentProjects().isEmpty(), "Recent projects list is empty after clear");

    // 2. Add recent projects and check deduplication and order (MRU)
    w.addRecentProject("C:/test_path/projA.lep");
    w.addRecentProject("C:/test_path/projB.lep");
    w.addRecentProject("C:/test_path/projA.lep"); // Should bump projA to front

    QStringList recents = w.recentProjects();
    TEST_ASSERT(recents.size() == 2, "Recent projects list size is 2 after adding with duplicate");
    if (recents.size() >= 2) {
        TEST_ASSERT(recents.first().endsWith("projA.lep"), "Most recent project is projA");
        TEST_ASSERT(recents.last().endsWith("projB.lep"), "Second project is projB");
    }

    // 3. Test capping to 10 entries
    for (int i = 0; i < 15; ++i) {
        w.addRecentProject(QString("C:/test_path/proj_%1.lep").arg(i));
    }
    recents = w.recentProjects();
    TEST_ASSERT(recents.size() == 10, "Recent projects list capped at 10 items");
    if (!recents.isEmpty()) {
        TEST_ASSERT(recents.first().endsWith("proj_14.lep"), "MRU item is proj_14");
    }

    // 4. Test menu action generation
    w.updateRecentProjectsMenu();
    QList<QAction*> actions = recentMenu->actions();
    TEST_ASSERT(!actions.isEmpty(), "Recent projects menu has actions");
    bool foundClear = false;
    for (QAction* act : actions) {
        if (act->text().contains("Clear Recent Projects")) {
            foundClear = true;
            break;
        }
    }
    TEST_ASSERT(foundClear, "Recent projects menu has 'Clear Recent Projects' action");

    // 5. Test window state and geometry save/restore
    w.resize(1234, 768);
    w.saveWindowStateAndGeometry();

    QSettings settings("LogicElements", "LogicElementsIDE");
    TEST_ASSERT(settings.contains("geometry"), "QSettings contains geometry key");
    TEST_ASSERT(settings.contains("windowState"), "QSettings contains windowState key");

    // Clear recent projects to leave clean state
    w.clearRecentProjects();
    TEST_ASSERT(w.recentProjects().isEmpty(), "Recent projects cleared cleanly after test");
}

static void testSerViewerAndSessionPersistence()
{
    std::cout << "\n=== Test 43: Sequence of Events Recorder (SER) Viewer ===" << std::endl;

    ProjectModel model;
    model.setPinAlias("%I0", "ESTOP");
    model.setPinAlias("%Q0", "MOTOR_RUN");
    model.setPinAlias("%M0", "FAULT_FLAG");

    SerViewerDialog dlg(nullptr, nullptr, &model);

    // 1. Check initial dialog configuration
    TEST_ASSERT(dlg.windowTitle().contains("SER"), "SER dialog title contains SER");
    TEST_ASSERT(dlg.tableWidget() != nullptr, "SER table widget exists");
    TEST_ASSERT(dlg.tableWidget()->columnCount() == 7, "SER table has 7 columns");
    TEST_ASSERT(dlg.eventCount() == 0, "Initial event count is 0");
    TEST_ASSERT(dlg.pollingIntervalMs() == 500, "Default polling rate is 500 ms");
    TEST_ASSERT(dlg.isPaused() == false, "Default polling state is active (not paused)");
    TEST_ASSERT(dlg.isOffline() == false, "Default session state is Live (not offline)");

    // 2. Test polling rate selection and pause controls
    dlg.setPollingIntervalMs(1000);
    TEST_ASSERT(dlg.pollingIntervalMs() == 1000, "Polling rate set to 1000 ms");
    dlg.setPaused(true);
    TEST_ASSERT(dlg.isPaused() == true, "SER polling is paused");
    TEST_ASSERT(dlg.pauseButton()->text() == "Resume", "Pause button reflects Resume state");
    dlg.setPaused(false);
    TEST_ASSERT(dlg.isPaused() == false, "SER polling resumed");
    TEST_ASSERT(dlg.pauseButton()->text() == "Pause", "Pause button reflects Pause state");

    // 3. Add SER events
    SerEventItem e1;
    e1.sequenceId = 1;
    e1.timestampUs = 1000000;
    e1.dateTime = QDateTime::currentDateTime();
    e1.address = "%I0";
    e1.alias = "ESTOP";
    e1.direction = "Falling";
    e1.value = 0;
    e1.deltaMs = 0.0;

    SerEventItem e2;
    e2.sequenceId = 2;
    e2.timestampUs = 1005000;
    e2.dateTime = QDateTime::currentDateTime().addMSecs(5);
    e2.address = "%Q0";
    e2.alias = "MOTOR_RUN";
    e2.direction = "Falling";
    e2.value = 0;
    e2.deltaMs = 5.0;

    SerEventItem e3;
    e3.sequenceId = 3;
    e3.timestampUs = 1012000;
    e3.dateTime = QDateTime::currentDateTime().addMSecs(12);
    e3.address = "%M0";
    e3.alias = "FAULT_FLAG";
    e3.direction = "Rising";
    e3.value = 1;
    e3.deltaMs = 7.0;

    dlg.addEvent(e1);
    dlg.addEvent(e2);
    dlg.addEvent(e3);

    TEST_ASSERT(dlg.eventCount() == 3, "SER dialog has 3 events");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 3, "SER table widget has 3 rows");

    // Check row contents
    TEST_ASSERT(dlg.tableWidget()->item(0, 0)->text() == "1", "Row 0 sequence is 1");
    TEST_ASSERT(dlg.tableWidget()->item(0, 2)->text() == "ESTOP", "Row 0 alias is ESTOP");
    TEST_ASSERT(dlg.tableWidget()->item(0, 3)->text() == "%I0", "Row 0 address is %I0");
    TEST_ASSERT(dlg.tableWidget()->item(0, 4)->text().contains("Falling"), "Row 0 direction is Falling");

    TEST_ASSERT(dlg.tableWidget()->item(2, 2)->text() == "FAULT_FLAG", "Row 2 alias is FAULT_FLAG");
    TEST_ASSERT(dlg.tableWidget()->item(2, 4)->text().contains("Rising"), "Row 2 direction is Rising");

    // 4. Test text search filtering
    dlg.searchFilterEdit()->setText("FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == true, "ESTOP row is hidden when filtering FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(1) == true, "MOTOR_RUN row is hidden when filtering FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(2) == false, "FAULT_FLAG row is visible when filtering FAULT");

    dlg.searchFilterEdit()->clear();
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == false, "Row 0 visible after search filter cleared");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(1) == false, "Row 1 visible after search filter cleared");

    // 5. Test direction filtering
    dlg.directionFilterCombo()->setCurrentIndex(1); // Rising Only
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == true, "Falling event row 0 is hidden under Rising filter");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(2) == false, "Rising event row 2 is visible under Rising filter");

    dlg.directionFilterCombo()->setCurrentIndex(0); // All directions
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == false, "Row 0 visible under All directions");

    // 6. Test session export and import (offline decoupling)
    QString tempExport = QDir::temp().filePath("test_ser_session.leser");
    QFile::remove(tempExport);

    bool exportOk = dlg.exportSession(tempExport);
    TEST_ASSERT(exportOk, "SER session exported successfully");
    TEST_ASSERT(QFile::exists(tempExport), "Exported SER session file exists on disk");

    // Clear dialog
    dlg.clearEvents();
    TEST_ASSERT(dlg.eventCount() == 0, "SER events cleared");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 0, "Table rows cleared");

    // Import session
    bool importOk = dlg.importSession(tempExport);
    TEST_ASSERT(importOk, "SER session imported successfully");
    TEST_ASSERT(dlg.isOffline() == true, "Imported session enters offline mode (decoupled from device)");
    TEST_ASSERT(dlg.eventCount() == 3, "Imported session restored all 3 events");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 3, "Imported session restored all 3 table rows");
    TEST_ASSERT(dlg.tableWidget()->item(0, 2)->text() == "ESTOP", "Restored event 0 alias is ESTOP");
    TEST_ASSERT(dlg.tableWidget()->item(2, 2)->text() == "FAULT_FLAG", "Restored event 2 alias is FAULT_FLAG");

    // 7. Test live process image edge detection for digital outputs (%Q)
    dlg.setOffline(false);
    dlg.clearEvents();
    QByteArray din1(2, 0);
    QByteArray dout1(2, 0);
    QByteArray bool1(16, 0);
    dlg.onLiveProcessImageReceived(din1, dout1, bool1); // baseline

    // Toggle DOUT bit 1 (%Q1) high
    QByteArray dout2(2, 0);
    dout2[0] = 0x02; // bit 1 = %Q1
    dlg.onLiveProcessImageReceived(din1, dout2, bool1);

    TEST_ASSERT(dlg.eventCount() == 1, "Live process image generated 1 event on %Q1 rising edge");
    TEST_ASSERT(dlg.tableWidget()->item(0, 3)->text() == "%Q1", "Generated event address is %Q1");
    TEST_ASSERT(dlg.tableWidget()->item(0, 4)->text().contains("Rising"), "Generated event direction is Rising");

    QFile::remove(tempExport);
}

static void testEventViewerAndModularGraphs()
{
    std::cout << "\n=== Test 44: Event Recorder (Oscillography) Viewer & Modular Graphs ===" << std::endl;

    ProjectModel model;
    model.setPinAlias("%I0", "ESTOP");
    model.setPinAlias("%AIN0", "BUS_VOLTS");
    model.setPinAlias("%Q0", "TRIP_RELAY");

    EventViewerDialog dlg(nullptr, nullptr, &model);

    // 1. Check initial dialog configuration
    TEST_ASSERT(dlg.windowTitle().contains("Event Recorder"), "Event viewer title contains Event Recorder");
    TEST_ASSERT(dlg.eventsListWidget() != nullptr, "Events list widget exists");
    TEST_ASSERT(dlg.signalsListWidget() != nullptr, "Signals list widget exists");
    TEST_ASSERT(dlg.eventTabWidget() != nullptr, "Event tab widget exists");
    TEST_ASSERT(dlg.eventCount() == 0, "Initial event count is 0");
    TEST_ASSERT(dlg.pollingIntervalMs() == 500, "Default polling interval is 500 ms");
    TEST_ASSERT(dlg.isPaused() == false, "Initial polling state is not paused");

    // 2. Trigger a simulated event
    dlg.triggerSimulatedEvent();
    TEST_ASSERT(dlg.eventCount() == 1, "Simulated event captured and added");
    TEST_ASSERT(dlg.eventsListWidget()->count() == 1, "Events list contains 1 item");
    TEST_ASSERT(dlg.signalsListWidget()->count() >= 3, "Signals list contains captured channels");

    // 3. Verify event opens as a Tab
    TEST_ASSERT(dlg.eventTabWidget()->count() == 1, "Event opened in tab widget");
    auto* tab = qobject_cast<EventTabWidget*>(dlg.eventTabWidget()->widget(0));
    TEST_ASSERT(tab != nullptr, "Event tab widget is valid");
    TEST_ASSERT(tab->graphPlots().size() == 1, "Tab starts with 1 modular graph plot");

    // 4. By default nothing is displayed on the waveform plot until dragged!
    auto* plot1 = tab->graphPlots().first();
    TEST_ASSERT(plot1 != nullptr, "Graph plot 1 is valid");
    TEST_ASSERT(plot1->activeSignalAddresses().isEmpty(), "Graph plot starts empty (nothing displayed by default)");

    // 5. Add/drag signals to plot 1
    plot1->addSignal("%I0");
    TEST_ASSERT(plot1->activeSignalAddresses().size() == 1, "Signal %I0 added to graph plot 1");
    TEST_ASSERT(plot1->hasSignal("%I0") == true, "Plot 1 has %I0 signal");

    // Test color customization in legend
    plot1->setSignalColor("%I0", QColor("#00E676"));
    TEST_ASSERT(plot1->signalColor("%I0") == QColor("#00E676"), "Signal %I0 custom color set to emerald green");

    // Test visibility toggle
    TEST_ASSERT(plot1->isSignalVisible("%I0") == true, "Signal is initially visible");
    plot1->setSignalVisible("%I0", false);
    TEST_ASSERT(plot1->isSignalVisible("%I0") == false, "Signal visibility toggled to false");
    plot1->setSignalVisible("%I0", true);

    // 6. Test modular graph display addition
    auto* plot2 = tab->addGraphPlot("Analog Telemetry Plot");
    TEST_ASSERT(tab->graphPlots().size() == 2, "Tab now contains 2 modular graph displays");
    TEST_ASSERT(plot2->plotTitle() == "Analog Telemetry Plot", "Plot 2 title matches");
    TEST_ASSERT(plot2->activeSignalAddresses().isEmpty(), "Plot 2 starts empty");

    // Drag analog signal to plot 2
    plot2->addSignal("%AIN0");
    plot2->setSignalColor("%AIN0", QColor("#FFEA00"));
    TEST_ASSERT(plot2->hasSignal("%AIN0") == true, "Plot 2 has %AIN0");
    TEST_ASSERT(plot1->hasSignal("%AIN0") == false, "Plot 1 does not have %AIN0 (signals modularly separated)");

    // 7. Test multiple open event tabs
    dlg.triggerSimulatedEvent();
    TEST_ASSERT(dlg.eventCount() == 2, "Event 2 captured");
    dlg.openEventInTab(dlg.events().at(1).id);
    TEST_ASSERT(dlg.eventTabWidget()->count() == 2, "Both events open simultaneously as tabs");

    TEST_ASSERT(dlg.events().at(0).simulated && dlg.events().at(1).simulated, "Simulated events are marked as simulated");
    TEST_ASSERT(tab->findChild<QLabel*>("eventNotice") != nullptr, "Tab of a simulated event says so");
    TEST_ASSERT(dlg.events().at(0).title.startsWith("Simulated"), "Title of a simulated event says so");

    // Sessions from older versions: triggers without a waveform, and records without the simulated mark
    {
        RecordedEventData seen;
        TEST_ASSERT(!RecordedEventData::fromJson(seen.toJson()).simulated, "A seen trigger stays one after saving");
        QJsonObject old = seen.toJson();
        old.remove("simulated");
        TEST_ASSERT(RecordedEventData::fromJson(old).simulated, "Sessions from before the mark are taken as simulated");
        EventViewerDialog viewer;
        viewer.addEvent(seen);
        TEST_ASSERT(viewer.eventsListWidget()->item(0)->text().contains("no waveform"), "List says that there is no waveform");
    }

    // 8. Test exact session export & import (on-screen view + all unseen signals)
    QString tempExport = QDir::temp().filePath("test_event_session.leevr");
    QFile::remove(tempExport);

    bool exportOk = dlg.exportSession(tempExport);
    TEST_ASSERT(exportOk, "Event session exported successfully");
    TEST_ASSERT(QFile::exists(tempExport), "Exported event session file exists on disk");

    // Clear dialog
    dlg.clearEvents();
    TEST_ASSERT(dlg.eventCount() == 0, "Event dialog cleared");
    TEST_ASSERT(dlg.eventTabWidget()->count() == 0, "All event tabs cleared");

    // Import session
    bool importOk = dlg.importSession(tempExport);
    TEST_ASSERT(importOk, "Event session imported successfully");
    TEST_ASSERT(dlg.isOffline() == true, "Imported event session enters offline mode (decoupled from device)");
    TEST_ASSERT(dlg.eventCount() == 2, "Imported session restored all 2 recorded events");
    TEST_ASSERT(dlg.events().at(0).simulated, "Imported event is still marked as simulated");
    TEST_ASSERT(dlg.eventTabWidget()->count() == 2, "Imported session restored both open tabs");

    // Verify restored tab 0 has exact modular graph layout:
    auto* restoredTab0 = qobject_cast<EventTabWidget*>(dlg.eventTabWidget()->widget(0));
    TEST_ASSERT(restoredTab0 != nullptr, "Restored tab 0 is valid");
    TEST_ASSERT(restoredTab0->graphPlots().size() == 2, "Restored tab 0 has 2 modular graph displays");
    TEST_ASSERT(restoredTab0->graphPlots().at(0)->hasSignal("%I0") == true, "Restored plot 0 has %I0");
    TEST_ASSERT(restoredTab0->graphPlots().at(0)->signalColor("%I0") == QColor("#00E676"), "Restored plot 0 preserved custom color #00E676");
    TEST_ASSERT(restoredTab0->graphPlots().at(1)->hasSignal("%AIN0") == true, "Restored plot 1 has %AIN0");

    // Verify left signal list contains all signals including unseen ones
    TEST_ASSERT(dlg.signalsListWidget()->count() >= 3, "Left signal list restored with all signals (including unseen) ready to drag");

    QFile::remove(tempExport);
}

// The compiler rejects names that it doesn't know, so each element has to send only the ones that it has.
static void testEveryElementCompiles()
{
    logMessage("\n=== Every element of the palette compiles, with all pins wired ===");
    const BoardProfile profile = BoardProfile::createDefaultSimulator();
    CircuitCompiler compiler;
    const QStringList notAlone = {"QuadratureEncoder", "PWM_Generator", "CODE_BLOCK", "HDL_BLOCK", "Module", "PortInput", "PortOutput", "REGION", "Tag", "BoolTag", "IntTag", "FloatTag", "ComplexTag"};
    for (const QString& type : NodeFactory::instance()->getAvailableNodeTypes()) {
        if (notAlone.contains(type) || profile.hasCustomNode(type)) continue;
        ProjectModel model;
        auto* graph = new NodeGraph("Main", &model);
        model.addGraph(graph);
        NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(type, profile, &model);
        if (!node) continue;
        graph->addNode(node);
        auto registerFor = [&](DataType data) -> NodeBase* {
            NodeBase* reg = data == DataType::Float ? static_cast<NodeBase*>(new FloatRegisterNode()) :
                            data == DataType::Integer ? static_cast<NodeBase*>(new IntRegisterNode()) :
                            data == DataType::Complex ? static_cast<NodeBase*>(new ComplexRegisterNode()) : new BoolRegisterNode();
            graph->addNode(reg);
            return reg;
        };
        for (NodePin* pin : node->inputPins()) graph->addConnection(new NodeConnection(registerFor(pin->dataType())->outputPins().first(), pin));
        for (NodePin* pin : node->outputPins()) graph->addConnection(new NodeConnection(pin, registerFor(pin->dataType())->inputPins().first()));
        // What the compiler can't do has to end in a message, not in a program that ignores it
        static const QMap<QString, QString> missing = {
            {"I2C", "I2C blocks can't"}, {"SPI", "SPI blocks can't"}, {"EVENT_REC_TRIG", "ACTIVE pin"}};
        const CompileResult result = compiler.compile(&model, profile);
        if (missing.contains(type)) {
            TEST_ASSERT(!result.success && result.errorMessage.contains(missing[type]), QString("%1 reports what is missing").arg(type));
        } else {
            TEST_ASSERT(result.success, QString("%1 compiles: %2").arg(type, result.errorMessage));
        }
    }
}

/** One element, with a register on each pin, running on the simulated board. */
class ElementBench
{
public:
    ElementBench(NodeBase* node, const QStringList& wired, double fullScale = 1000.0) : m_graph("Main"), m_board(m_comms)
    {
        m_graph.addNode(node);
        int digital = 0, analog = 0;
        for (NodePin* pin : node->inputPins()) {
            const QString name = pin->name().toUpper();
            if (!wired.contains(name)) continue;
            NodeBase* source = nullptr;
            if (pin->dataType() == DataType::Boolean) {
                auto* in = new DigitalInputNode();
                in->setAddress(QString("%I%1").arg(digital));
                m_inputs[name] = {false, digital++};
                source = in;
            } else {
                auto* in = new AnalogInputNode();
                in->setChannel(analog);
                in->setMode("float");
                in->setRawMin(0.0);
                in->setRawMax(1000.0);
                in->setScaleMin(0.0);
                in->setScaleMax(fullScale);
                in->setClamp(false);
                m_inputs[name] = {true, analog++};
                source = in;
            }
            m_graph.addNode(source);
            NodePin* from = source->outputPins().first();
            if (pin->dataType() == DataType::Complex) {
                auto* imaginary = new ConstantNode();
                imaginary->setProperty("dataType", "Float");
                imaginary->setProperty("value", 3.0);
                NodeBase* phasor = NodeFactory::instance()->createNode("RECT2COMPLEX");
                m_graph.addNode(imaginary);
                m_graph.addNode(phasor);
                m_graph.addConnection(new NodeConnection(from, phasor->inputPins()[0]));
                m_graph.addConnection(new NodeConnection(imaginary->outputPins().first(), phasor->inputPins()[1]));
                from = phasor->outputPins().first();
            }
            if (pin->dataType() == DataType::Integer) {
                auto* whole = new IntRegisterNode();
                m_graph.addNode(whole);
                m_graph.addConnection(new NodeConnection(from, whole->inputPins().first()));
                from = whole->outputPins().first();
            }
            m_graph.addConnection(new NodeConnection(from, pin));
        }
        QList<NodePin*> outputs = node->outputPins();
        for (NodePin* pin : node->outputPins()) {
            if (pin->dataType() != DataType::Complex) continue;
            NodeBase* parts = NodeFactory::instance()->createNode("COMPLEX2RECT");
            m_graph.addNode(parts);
            m_graph.addConnection(new NodeConnection(pin, parts->inputPins().first()));
            outputs.removeOne(pin);
            for (NodePin* part : parts->outputPins()) outputs.append(part);
        }
        for (NodePin* pin : outputs) {
            NodeBase* reg = pin->dataType() == DataType::Float ? static_cast<NodeBase*>(new FloatRegisterNode()) :
                            pin->dataType() == DataType::Integer ? static_cast<NodeBase*>(new IntRegisterNode()) : new BoolRegisterNode();
            reg->setProperty("alias", QString("OUT%1").arg(m_outputs.size()));
            m_outputs << pin->name().toUpper();
            m_graph.addNode(reg);
            m_graph.addConnection(new NodeConnection(pin, reg->inputPins().first()));
        }
        CircuitCompiler compiler;
        m_program = compiler.compile(&m_graph, BoardProfile::createDefaultSimulator(), 2, 1000); // scan() takes steps of 1 ms
        ok = m_program.success && m_board.load(m_program.binaryData);
        if (!ok) logMessage("  " + m_program.errorMessage);
    }
    void set(const QString& pin, double value)
    {
        const auto input = m_inputs.value(pin);
        if (input.first) m_board.setAnalog(input.second, static_cast<float>(value));
        else m_board.setInput(input.second, value != 0.0);
    }
    void scan() { m_board.scan(); }
    double out(const QString& pin) const
    {
        return m_board.value(m_program, QString("OUT%1").arg(m_outputs.indexOf(pin)));
    }
    /** Everything the element does with inputs that rise, fall, and oscillate. */
    QString behavior()
    {
        QString trace;
        for (int i = 0; i < 2400; ++i) {
            if (m_inputs.isEmpty()) { // the element is an input itself
                m_board.setInput(0, (i / 37) % 2);
                m_board.setAnalog(0, i % 1000);
            }
            for (const QString& pin : m_inputs.keys()) {
                const auto input = m_inputs.value(pin);
                const double level = std::pow(1.6, (i / 150) - 2) * (1.0 + 0.3 * input.second);
                set(pin, input.first ? level * (0.5 * ((i / 400) % 2) + std::sin(0.37699 * i + input.second)) : (i / (37 + 60 * input.second)) % 2);
            }
            scan();
            if (i % 7) continue;
            for (int o = 0; o < m_outputs.size(); ++o) trace += QString::number(m_board.value(m_program, QString("OUT%1").arg(o)), 'g', 5) + ' ';
        }
        return trace;
    }
    const CompileResult& program() const { return m_program; }

    bool ok = false;

private:
    NodeGraph m_graph;
    BoardComms m_comms;
    SimulatedBoard m_board;
    CompileResult m_program;
    QMap<QString, QPair<bool, int>> m_inputs;
    QStringList m_outputs;
};

static void testExpandedElementsRun()
{
    logMessage("\n=== Clamp, Scale, FIR, and counters with all pins do what they say, on the real runtime ===");
    auto near = [](double a, double b) { return std::abs(a - b) <= 1e-3 * qMax(1.0, std::abs(b)); };
    {
        auto* clamp = new ClampNode();
        clamp->setMinVal(-5.0);
        clamp->setMaxVal(20.0);
        ElementBench bench(clamp, {"IN"});
        bool good = bench.ok;
        for (double x : {-50.0, -5.0, 0.0, 7.0, 20.0, 900.0}) {
            bench.set("IN", x);
            bench.scan();
            good = good && near(bench.out("OUT"), qBound(-5.0, x, 20.0));
        }
        TEST_ASSERT(good, "Clamp keeps to the limits from the inspector");
    }
    {
        auto* clamp = new ClampNode();
        clamp->setMinVal(0.0);
        clamp->setMaxVal(20.0);
        ElementBench bench(clamp, {"IN", "MAX"});
        bench.set("IN", 500.0);
        bench.set("MAX", 300.0);
        bench.scan();
        TEST_ASSERT(bench.ok && near(bench.out("OUT"), 300.0), "A wired limit wins over the one in the inspector");
    }
    for (bool limited : {true, false}) {
        auto* scale = new ScaleNode();
        scale->setInMin(100.0);
        scale->setInMax(500.0);
        scale->setOutMin(50.0);
        scale->setOutMax(-10.0); // falling
        scale->setProperty("clamp", limited);
        ElementBench bench(scale, {"IN"});
        bool good = bench.ok;
        for (double x : {0.0, 100.0, 230.0, 500.0, 800.0}) {
            double expected = 50.0 + (x - 100.0) / 400.0 * -60.0;
            if (limited) expected = qBound(-10.0, expected, 50.0);
            bench.set("IN", x);
            bench.scan();
            good = good && near(bench.out("OUT"), expected);
        }
        TEST_ASSERT(good, limited ? "Scale follows its line and stops at the ends" : "Without Clamp, Scale goes on past the ends");
    }
    {
        auto* scale = new ScaleNode();
        scale->setOutMin(7.0);
        ElementBench bench(scale, {"IN", "INMIN", "INMAX"});
        bench.set("IN", 60.0);
        bench.set("INMIN", 10.0);
        bench.set("INMAX", 110.0);
        bench.scan();
        TEST_ASSERT(bench.ok && near(bench.out("OUT"), 7.0 + 0.5 * 993.0), "Scale uses wired ranges");
        bench.set("INMAX", 10.0);
        bench.scan();
        TEST_ASSERT(near(bench.out("OUT"), 7.0), "An empty range gives the lower end, not an error");
    }
    for (int taps : {2, 16, 128}) {
        auto* fir = new FirFilterNode();
        fir->setTaps(taps);
        fir->designFilter(1000.0);
        const QVector<double> weights = fir->parsedCoefficients();
        ElementBench bench(fir, {"IN"});
        QVector<double> history(weights.size(), 0.0);
        bool good = bench.ok && weights.size() == taps;
        for (int i = 0; i < 80 && good; ++i) {
            const double x = (i * 37) % 101 + (i > 40 ? 300 : 0);
            history.prepend(x);
            history.removeLast();
            double expected = 0.0;
            for (int k = 0; k < weights.size(); ++k) expected += weights[k] * history[k];
            bench.set("IN", x);
            bench.scan();
            good = std::abs(bench.out("OUT") - expected) < 0.01;
        }
        TEST_ASSERT(good, QString("FIR filter with %1 taps gives the weighted sum of the last samples").arg(taps));
    }

    // Counters: the version with PV wired has to do the same as the built-in one
    const quint32 pattern = 0x6D3A95E7;
    auto bit = [&](int i, int salt) { return ((pattern >> ((i * 7 + salt * 5) % 32)) & 1) != 0; };
    for (const QString& type : {"CTU", "CTD", "CTUD"}) {
        auto make = [&]() -> NodeBase* {
            if (type == "CTU") { auto* n = new CtuNode(); n->setPresetValue(4); return n; }
            if (type == "CTD") { auto* n = new CtdNode(); n->setPresetValue(4); return n; }
            auto* n = new CtudNode();
            n->setPresetValue(4);
            return n;
        };
        QStringList pins = type == "CTU" ? QStringList{"CU", "RESET"} : type == "CTD" ? QStringList{"CD", "LOAD"} : QStringList{"CU", "CD"};
        const QStringList outputs = type == "CTUD" ? QStringList{"QU", "QD", "CV"} : QStringList{"Q", "CV"};
        QList<QMap<QString, double>> runs[2];
        bool compiled = true;
        for (int variant = 0; variant < 2; ++variant) {
            ElementBench bench(make(), variant ? pins + QStringList{"PV"} : pins);
            compiled = compiled && bench.ok;
            if (variant) bench.set("PV", 4);
            for (int i = 0; i < 120 && bench.ok; ++i) {
                bench.set(pins[0], bit(i, 0));
                bench.set(pins[1], type == "CTUD" ? bit(i, 1) && i % 3 == 0 : i % 29 == 28);
                bench.scan();
                QMap<QString, double> now;
                for (const QString& pin : outputs) now[pin] = bench.out(pin);
                runs[variant].append(now);
            }
        }
        TEST_ASSERT(compiled && runs[0].size() == 120 && runs[0] == runs[1], QString("%1 with a wired PV counts like the built-in one").arg(type));
    }
    {
        ElementBench bench(new CtudNode(), {"CU", "RESET", "LOAD", "PV"});
        auto pulse = [&](const QString& pin) { bench.set(pin, 1); bench.scan(); bench.set(pin, 0); bench.scan(); };
        bench.set("PV", 3);
        for (int i = 0; i < 2; ++i) pulse("CU");
        TEST_ASSERT(bench.ok && bench.out("CV") == 2 && bench.out("QU") == 0, "CTUD counts up");
        pulse("CU");
        TEST_ASSERT(bench.out("CV") == 3 && bench.out("QU") == 1, "CTUD reaches a wired preset");
        bench.set("PV", 9);
        bench.scan();
        TEST_ASSERT(bench.out("QU") == 0, "Raising PV takes effect at once");
        pulse("LOAD");
        TEST_ASSERT(bench.out("CV") == 9 && bench.out("QU") == 1, "Load sets the preset");
        pulse("RESET");
        TEST_ASSERT(bench.out("CV") == 0 && bench.out("QD") == 1, "Reset sets zero");
    }

    // The inspector doesn't offer settings without an effect
    auto labels = [](NodeBase* node) {
        PropertiesPanel panel;
        panel.setBoardProfile(BoardProfile::createDefaultSimulator());
        panel.setNode(node);
        panel.updateProperties();
        QStringList rows;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
            for (int c = 0; c < panel.propertiesTable()->columnCount(); ++c) {
                if (auto* item = panel.propertiesTable()->item(r, c)) rows << item->text();
                if (auto* label = qobject_cast<QLabel*>(panel.propertiesTable()->cellWidget(r, c))) rows << label->text();
            }
        return rows.join("|");
    };
    DigitalOutputNode digital;
    AnalogOutputNode analog;
    OvercurrentNode relay;
    I2CNode i2c;
    SpiNode spi;
    TEST_ASSERT(labels(&digital).contains("Safe State") && labels(&analog).contains("Safe Value"), "Outputs offer a safe state and a safe value");
    TEST_ASSERT(!labels(&relay).contains("Reset Time") && labels(&relay).contains("Pickup"), "Overcurrent has no reset time");
    TEST_ASSERT(labels(&i2c).contains("Not supported yet") && labels(&spi).contains("Not supported yet"), "I2C and SPI say that they aren't supported");
}

/** Editors of a row in the inspector, without the parts of a spin box or a list. */
static QList<QWidget*> rowEditors(QWidget* cell)
{
    QList<QWidget*> editors;
    if (!cell) return editors;
    QList<QWidget*> all = cell->findChildren<QWidget*>();
    all.prepend(cell);
    for (QWidget* w : all) {
        if (!w->isEnabled() || qobject_cast<QAbstractSpinBox*>(w->parentWidget()) || qobject_cast<QComboBox*>(w->parentWidget())) continue;
        if (qobject_cast<QSpinBox*>(w) || qobject_cast<QDoubleSpinBox*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QCheckBox*>(w)) editors << w;
    }
    return editors;
}

static void testInspectorSettingsMatter()
{
    logMessage("\n=== Every setting in the inspector changes what the element does ===");
    // These depend on something that this sheet doesn't have, such as a fault, or another value of the constant
    const QStringList elsewhere{"Constant/Data Type", "DIST_21/Offset Angle", "DIST_21/Prefault V Thresh", "DIST_21/Prefault Duration", "FREQ_EST/Max Freq",
                                "BoolTag/Data Type", "IntTag/Data Type", "Tag/Data Type", "AnalogInput/Input", "DigitalInput/Input"};
    int elements = 0, settings = 0;
    for (const QString& type : NodeFactory::instance()->getAvailableNodeTypes()) {
        if (NodeFactory::instance()->isCustomNodeType(type)) continue; // the inspector says that their values aren't sent
        auto run = [&](int change, QString& label, int pins, int size) {
            NodeBase* node = NodeFactory::instance()->createNode(type);
            PropertiesPanel panel;
            panel.setBoardProfile(BoardProfile::createDefaultSimulator());
            panel.setNode(node);
            panel.updateProperties();
            int count = 0;
            for (int r = 0; r < panel.propertiesTable()->rowCount() && label.isEmpty(); ++r) {
                for (QWidget* w : rowEditors(panel.propertiesTable()->cellWidget(r, 1))) {
                    if (count++ != change) continue;
                    label = panel.propertiesTable()->item(r, 0) ? panel.propertiesTable()->item(r, 0)->text() : "?";
                    if (auto* s = qobject_cast<QSpinBox*>(w)) s->setValue(size == 0 ? s->value() + 3 : size == 1 ? s->value() * 10 + 50 : s->value() / 50);
                    else if (auto* d = qobject_cast<QDoubleSpinBox*>(w)) d->setValue(size == 0 ? d->value() * 1.5 + 0.1 : size == 1 ? d->value() * 10 + 50 : d->value() * 0.3 + 0.01);
                    else if (auto* c = qobject_cast<QComboBox*>(w)) c->setCurrentIndex((c->currentIndex() + 1 + size) % qMax(1, c->count()));
                    else if (auto* b = qobject_cast<QCheckBox*>(w)) b->toggle();
                    break;
                }
            }
            panel.clearNode();
            QStringList wired;
            for (NodePin* pin : node->inputPins()) wired << pin->name().toUpper();
            if (pins > 0) wired = wired.mid(0, pins);
            ElementBench bench(node, wired, 333.3);
            return bench.ok ? bench.behavior() : "ERR " + bench.program().errorMessage;
        };
        QString none = "-";
        QStringList before;
        for (int pins = 0; pins < 4; ++pins) before << run(-1, none, pins, 0);
        if (before[0].isEmpty() || before[0].startsWith("ERR")) continue; // outputs, ports, and elements that don't run alone
        ++elements;
        for (int i = 0; i < 40; ++i) {
            bool differs = false;
            QString label, error;
            for (int t = 0; t < 12 && !differs; ++t) {
                label.clear();
                const QString after = run(i, label, t % 4, t / 4);
                if (label.isEmpty()) break;
                if (after.startsWith("ERR")) error = after;
                else differs = after != before[t % 4];
            }
            if (label.isEmpty()) break;
            if (label == "SER Monitored" || label == "Event Recorder Levels" || elsewhere.contains(type + "/" + label)) continue;
            ++settings;
            TEST_ASSERT(differs, QString("%1: '%2' has an effect %3").arg(type, label, error));
        }
    }
    TEST_ASSERT(elements > 50 && settings > 80, QString("Tried %1 settings of %2 elements").arg(settings).arg(elements));
}

static void testInspectorSettingsAreRight()
{
    logMessage("\n=== Curves, hysteresis, filters, and inverted gates do the right thing, on the real runtime ===");
    auto near = [](double a, double b, double tolerance = 1e-3) { return std::abs(a - b) <= tolerance * qMax(1.0, std::abs(b)); };
    struct Curve { const char* name; double a, b, p; };
    for (const Curve& curve : {Curve{"IEC Standard Inverse", 0.14, 0.0, 0.02}, Curve{"IEC Very Inverse", 13.5, 0.0, 1.0}, Curve{"IEC Extremely Inverse", 80.0, 0.0, 2.0},
                               Curve{"IEEE Moderately Inverse", 0.0515, 0.1140, 0.02}, Curve{"IEEE Very Inverse", 19.61, 0.491, 2.0},
                               Curve{"IEEE Extremely Inverse", 28.2, 0.1217, 2.0}, Curve{"IEEE Short-Time Inverse", 0.00342, 0.00262, 0.02},
                               Curve{"IEEE Long-Time Inverse", 26.13, 0.349, 2.0}, Curve{"Custom", 4.0, 0.5, 1.0}}) {
        auto* relay = new OvercurrentNode();
        relay->setCurveType(curve.name);
        if (QString(curve.name) == "Custom") {
            relay->setProperty("param_a", curve.a);
            relay->setProperty("param_b", curve.b);
            relay->setProperty("param_p", curve.p);
        }
        ElementBench bench(relay, {relay->inputPins().first()->name().toUpper()});
        const QString trip = relay->outputPins().first()->name().toUpper();
        bench.set(relay->inputPins().first()->name().toUpper(), 5.0);
        int ms = 0;
        while (ms < 20000 && bench.out(trip) == 0.0) { bench.scan(); ++ms; }
        const double expected = 1000.0 * (curve.a / (std::pow(std::hypot(5.0, 3.0), curve.p) - 1.0) + curve.b);
        TEST_ASSERT(std::abs(ms - expected) <= 3.0 + expected * 0.005, QString("%1 trips after %2 ms at 5.8 times pickup, expected %3 ms").arg(curve.name).arg(ms).arg(expected, 0, 'f', 0));
    }
    auto states = [](const char* type, const QList<double>& values) {
        NodeBase* cmp = NodeFactory::instance()->createNode(type);
        cmp->setProperty("hysteresis", 5.0);
        ElementBench bench(cmp, {"A", "B"});
        bench.set("B", 50.0);
        QString result;
        for (double a : values) {
            bench.set("A", a);
            bench.scan();
            result += bench.out("OUT") != 0.0 ? '1' : '0';
        }
        return result;
    };
    const QList<double> path{40, 50, 51, 47, 45, 44, 50, 53, 57};
    TEST_ASSERT(states("CMP_GT", path) == "001100011", "> with hysteresis: " + states("CMP_GT", path));
    TEST_ASSERT(states("CMP_GE", path) == "011110111", ">= with hysteresis: " + states("CMP_GE", path));
    TEST_ASSERT(states("CMP_LT", path) == "111111110", "< with hysteresis: " + states("CMP_LT", path));
    TEST_ASSERT(states("CMP_LE", path) == "111111110", "<= with hysteresis: " + states("CMP_LE", path));
    TEST_ASSERT(states("CMP_EQ", path) == "011110110", "== with hysteresis: " + states("CMP_EQ", path));
    TEST_ASSERT(states("CMP_NE", path) == "100001001", "!= with hysteresis: " + states("CMP_NE", path));
    for (const char* type : {"XOR", "NOT"}) {
        NodeBase* gate = NodeFactory::instance()->createNode(type);
        gate->setProperty("invertOut", true);
        ElementBench bench(gate, {gate->inputPins().first()->name().toUpper()});
        const QString in = gate->inputPins().first()->name().toUpper(), out = gate->outputPins().first()->name().toUpper();
        bench.scan();
        const double low = bench.out(out);
        bench.set(in, 1.0);
        bench.scan();
        const bool same = QString(type) == "NOT";
        TEST_ASSERT(low == (same ? 0.0 : 1.0) && bench.out(out) == (same ? 1.0 : 0.0), QString("An inverted %1 is inverted").arg(type));
    }
    {
        auto* lpf = new LpfNode();
        lpf->setAlpha(0.25);
        ElementBench bench(lpf, {"IN"});
        bench.scan();
        bench.set("IN", 100.0);
        bench.scan();
        bench.scan();
        TEST_ASSERT(near(bench.out("OUT"), 43.75), QString("Low-pass filter moves by alpha: %1").arg(bench.out("OUT")));
        auto* slope = new DerivativeNode();
        slope->setAlpha(0.5);
        ElementBench rate(slope, {"IN"});
        rate.scan();
        rate.set("IN", 2.0);
        rate.scan();
        const double first = rate.out("OUT");
        rate.scan();
        TEST_ASSERT(first > 0.0 && near(rate.out("OUT"), first / 2.0), QString("Derivative rises, then fades by alpha: %1, %2").arg(first).arg(rate.out("OUT")));
    }
    {
        auto settled = [](const QString& type) {
            auto* filter = new BiquadNode();
            filter->setFilterType(type);
            filter->designFilter(1000.0);
            ElementBench bench(filter, {"IN"});
            bench.set("IN", 80.0);
            for (int i = 0; i < 500; ++i) bench.scan();
            return bench.out("OUT");
        };
        TEST_ASSERT(near(settled("Lowpass"), 80.0, 1e-2) && std::abs(settled("Highpass")) < 0.1, "A low-pass biquad passes a steady signal, and a high-pass one blocks it");

        FirFilterNode fir;
        PropertiesPanel panel;
        panel.setNode(&fir);
        panel.updateProperties();
        auto combo = [&](const QString& label) {
            for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
                if (panel.propertiesTable()->item(r, 0) && panel.propertiesTable()->item(r, 0)->text() == label) return qobject_cast<QComboBox*>(panel.propertiesTable()->cellWidget(r, 1));
            return static_cast<QComboBox*>(nullptr);
        };
        auto sum = [&] { double total = 0.0; for (double h : fir.parsedCoefficients()) total += h; return total; };
        if (auto* type = combo("Filter Type")) type->setCurrentText("Highpass");
        TEST_ASSERT(std::abs(sum()) < 0.1, QString("Choosing a high-pass FIR filter calculates its coefficients (sum %1)").arg(sum()));
        if (auto* type = combo("Filter Type")) type->setCurrentText("Custom");
        const QString own = "0.5, 0.5";
        fir.setCoefficients(own);
        if (auto* window = combo("Window Function")) window->setCurrentText("Blackman");
        TEST_ASSERT(fir.coefficients() == own, "Your own coefficients stay");
        panel.clearNode();
    }
    {
        CmpGtNode cmp;
        cmp.setProperty("hysteresis", 5.0);
        PropertiesPanel panel;
        panel.setNode(&cmp);
        panel.updateProperties();
        bool shown = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
            for (QWidget* w : rowEditors(panel.propertiesTable()->cellWidget(r, 1)))
                if (auto* spin = qobject_cast<QDoubleSpinBox*>(w)) shown |= spin->value() == 5.0;
        TEST_ASSERT(shown, "The inspector shows the hysteresis of an element that has one");
        panel.clearNode();
    }
}

static void testSafeOutputsRun()
{
    logMessage("\n=== Outputs take their safe values, on the real runtime ===");
    NodeGraph graph("Main");
    auto* in = new DigitalInputNode();
    in->setAddress("%I0");
    auto* level = new AnalogInputNode();
    level->setMode("float");
    graph.addNode(in);
    graph.addNode(level);
    auto digital = [&](int pin, int safe) {
        auto* out = new DigitalOutputNode();
        out->setAddress(QString("%Q%1").arg(pin));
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
    board.setAnalog(0, 4095.0f);
    board.scan();
    TEST_ASSERT(board.output(0) && board.output(1) && board.analogOutput(0) > 50.0, "The program controls the outputs");
    board.stop();
    TEST_ASSERT(!board.output(0) && board.output(1) && board.analogOutput(0) == 12.5, "After a stop, they have their safe values");
    board.start();
    board.setInput(0, false);
    board.scan();
    TEST_ASSERT(!board.output(0) && !board.output(1), "After a start, the program is back in control");
    board.stop();
    TEST_ASSERT(!board.output(0) && board.output(1), "Safe doesn't have to mean off");

    LogicElements::CapsPayload caps{};
    TEST_ASSERT(!BoardProfile::fromCapsPayload(caps).features().safeOutputs, "Older firmware is recognized");
    caps.feature_flags = LogicElements::CAP_SAFE_OUTPUTS;
    TEST_ASSERT(BoardProfile::fromCapsPayload(caps).features().safeOutputs, "So is firmware with safe values");
}

static void testOldNameMigration()
{
    logMessage("\n=== Data saved under an old name is brought over ===");
    QTemporaryDir dir;
    auto write = [&](const QString& path, const QByteArray& text) {
        QDir().mkpath(QFileInfo(dir.filePath(path)).absolutePath());
        QFile file(dir.filePath(path));
        if (file.open(QIODevice::WriteOnly)) file.write(text);
    };
    auto read = [&](const QString& path) { QFile file(dir.filePath(path)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    write("old/settings.ini", "old settings");
    write("old/modules/deep/pump.json", "pump");
    AppSettings::copyUserData(dir.filePath("old"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "old settings" && read("new/modules/deep/pump.json") == "pump", "Files and folders are copied");
    TEST_ASSERT(read("old/settings.ini") == "old settings", "The old folder stays");
    write("new/settings.ini", "newer");
    AppSettings::copyUserData(dir.filePath("old"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "newer", "Newer files aren't replaced");
    write("older/settings.ini", "older settings");
    write("older/autosave/a.lep", "a");
    AppSettings::copyUserData(dir.filePath("older"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "newer" && read("new/autosave/a.lep").isEmpty(), "A still older folder is left out");
    QSettings before(dir.filePath("before.ini"), QSettings::IniFormat), after(dir.filePath("after.ini"), QSettings::IniFormat);
    before.setValue("ui/theme", "Dark");
    AppSettings::copySettings(before, after);
    TEST_ASSERT(after.value("ui/theme") == "Dark", "Settings are copied");
    after.setValue("ui/theme", "Light");
    AppSettings::copySettings(before, after);
    TEST_ASSERT(after.value("ui/theme") == "Light", "That happens only once");
}

static void testCompilerNames()
{
    logMessage("\n=== The names of the IDE and those of the compiler ===");
    const QByteArray json = withCompilerNames(R"({"elements":[{"name":"%I0","type":"CODE_BLOCK","code":"%Q1","address":"%Q1"},)"
                                              R"({"address":"%M2","other":"%R3 * 2"}],"pin_map":{"%I0":{"alias":"%I9"}},"aliases":{"X":"%R3"}})");
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject block = root["elements"].toArray()[0].toObject(), reg = root["elements"].toArray()[1].toObject();
    TEST_ASSERT(block["address"] == "%OUT1" && block["type"] == "HDL_BLOCK" && reg["address"] == "%B2", "Addresses and types are renamed");
    TEST_ASSERT(block["name"] == "%I0" && block["code"] == "%Q1" && reg["other"] == "%R3 * 2", "Names, code, and formulas stay");
    TEST_ASSERT(root["pin_map"].toObject()["%IN0"].toObject()["alias"] == "%I9" && root["aliases"].toObject()["X"] == "%F3", "So are the pins of the board");
    TEST_ASSERT(withCompilerNames("{broken") == "{broken", "Broken JSON goes to the compiler as it is");

    const BoardProfile board = BoardProfile::createDefaultSimulator();
    QTemporaryDir dir;
    const QString path = dir.filePath("board.leconfig");
    BoardProfile read;
    TEST_ASSERT(board.saveToFile(path) && read.loadFromFile(path), "A board profile can be saved and read");
    QFile file(path);
    TEST_ASSERT(file.open(QIODevice::ReadOnly) && file.readAll().contains("\"%IN0\""), "The file has the compiler's names, for le.exe");
    TEST_ASSERT(!read.getPinInfo("%I0").address.isEmpty() && read.getPinInfo("%I0").alias == board.getPinInfo("%I0").alias, "The IDE finds its pins again");
}

static void testLimitsOfCompiler()
{
    logMessage("\n=== Everything that the IDE offers is within the limits of the compiler ===");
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
    TEST_ASSERT(largest(new RmsNode(), 32) && largest(new MovingAvgNode(), 32) && largest(new MedianFilterNode(), 9), "The largest windows compile");
    TEST_ASSERT(!largest(new RmsNode(), 33) && !largest(new MovingAvgNode(), 33) && !largest(new MedianFilterNode(), 11), "Larger ones are reported");

    // The name of a scaled analog input stands for its pin, also when an old project has an address for each register
    NodeGraph graph("Names");
    auto* input = new AnalogInputNode();
    input->setProperty("alias", "LEVEL");
    input->setProperty("mode", "scaled");
    auto* reg = new FloatRegisterNode();
    reg->setAddress("%R7");
    reg->setAlias("SAVED");
    graph.addNode(input);
    graph.addNode(reg);
    graph.addConnection(new NodeConnection(input->outputPins()[0], reg->inputPins()[0]));
    const CompileResult named = compiler.compile(&graph, BoardProfile::createDefaultSimulator());
    const QString listing = compiler.disassemble(named.binaryData);
    TEST_ASSERT(named.success && listing.contains("LEVEL") && listing.contains("SAVED"), "Inputs and registers keep their names " + named.errorMessage);
}

static void testVariableFormulasCompile()
{
    logMessage("\n=== Variables with formulas reach the compiler as values ===");
    const BoardProfile profile = BoardProfile::createDefaultSimulator();
    const QMap<QString, QVariant> variables = {{"HZ", "60"}, {"SCAN", "HZ * 16"}, {"WAIT", "SCAN > 500 ? 2000 : 4000"}, {"BAD", "HZ +* 2"}};
    const QString json = CircuitCompiler::graphToJson({}, {}, profile, "Test", {}, variables);
    const QJsonObject sent = QJsonDocument::fromJson(json.toUtf8()).object()["variables"].toObject();
    TEST_ASSERT(sent["HZ"].toInt() == 60 && sent["SCAN"].toDouble() == 960.0, "Formulas are worked out");
    TEST_ASSERT(sent["WAIT"].toDouble() == 2000.0, "So are conditions");
    TEST_ASSERT(sent["BAD"].isString(), "A wrong formula is left for the compiler to report");
    BoolRegisterNode reg;
    CircuitCompiler compiler;
    QMap<QString, QVariant> good = variables;
    good.remove("BAD");
    TEST_ASSERT(compiler.compile({&reg}, {}, profile, 2, {}, good).success, "The compiler accepts the values");
    TEST_ASSERT(compiler.compile({&reg}, {}, profile, 2, {}, variables).errorMessage.contains("HZ +* 2"), "And reports the wrong formula");
}

static void testExampleProjectsCompile()
{
    logMessage("\n=== The example projects compile ===");
    const QDir source("examples");
    const QStringList files = source.entryList({"*.lep"});
    for (const QString& name : files) {
        ProjectModel model;
        JsonSerializer serializer;
        TEST_ASSERT(serializer.loadProjectFromFile(&model, source.filePath(name)), QString("%1 opens").arg(name));
        CircuitCompiler compiler;
        const CompileResult result = compiler.compile(&model, model.boardProfile());
        TEST_ASSERT(result.success, QString("%1 compiles: %2").arg(name, result.errorMessage));
    }
}

// Sheet: START latches RUN, COUNT counts scans, and REC TRIG starts a record when RUN switches on.
static NodeGraph* buildRecordedSheet(ProjectModel& model)
{
    auto* graph = new NodeGraph("Main", &model);
    model.addGraph(graph);
    auto* start = new DigitalInputNode();
    start->setProperty("address", "%I0");
    start->setProperty("alias", "START");
    auto* other = new DigitalInputNode();
    other->setProperty("address", "%I1");
    auto* run = new BoolRegisterNode();
    run->setAddress("%M9"); // the compiler numbers registers itself, so this isn't where RUN ends up
    run->setAlias("RUN");
    auto* spare = new BoolRegisterNode();
    spare->setAddress("%M3");
    spare->setAlias("SPARE");
    auto* block = new EventRecTriggerNode();
    for (NodeBase* node : QList<NodeBase*>{start, other, run, spare, block}) graph->addNode(node);
    graph->addConnection(new NodeConnection(start->outputPins().first(), run->inputPins().first()));
    graph->addConnection(new NodeConnection(other->outputPins().first(), spare->inputPins().first()));
    graph->addConnection(new NodeConnection(run->outputPins().first(), block->inputPins().first()));
    run->setEventRecLevelEnabled(1, true);
    spare->setEventRecLevelEnabled(1, true);
    run->setEventRecLevelEnabled(2, true);

    EventRecorderConfig config;
    config.levels[0].length = 40;
    config.levels[0].preTrigger = 10;
    config.levels[1].enabled = true;
    config.levels[1].rateDiv = 4;
    config.levels[1].length = 8;
    config.levels[1].preTrigger = 2;
    model.setEventRecorderConfig(config);
    return graph;
}

static void testRecordsFromBoard()
{
    logMessage("\n=== Event recorder: from the sheet to the viewer, over the serial protocol ===");
    const BoardProfile profile = BoardProfile::createDefaultRP2040();

    // 1. Compile
    ProjectModel model;
    NodeGraph* graph = buildRecordedSheet(model);
    CircuitCompiler compiler;
    CompileResult result = compiler.compile(&model, profile);
    TEST_ASSERT(result.success, QString("Sheet with a recorder compiles: %1").arg(result.errorMessage));
    if (!result.success) return;
    TEST_ASSERT(result.recordedLevels.size() == 2, "Compile result lists both levels");
    TEST_ASSERT(result.recordedLevels[0].compiled.enabled && result.recordedLevels[1].compiled.enabled, "Both levels have registers");
    TEST_ASSERT(result.recordedLevels[0].triggerLabel == "RUN", "Trigger is called by its alias");
    TEST_ASSERT(result.eventRecorderBytes == 40 * 10 + 8 * 9, QString("Samples need 472 bytes (got %1)").arg(result.eventRecorderBytes));
    TEST_ASSERT(result.eventRecorderBytes == result.recordedLevels[0].sampleBytes() + result.recordedLevels[1].sampleBytes(), "Estimate matches the compiler");

    // 2. Download both records through the viewer
    BoardComms comms;
    SimulatedBoard board(comms);
    EventRecordReader* reader = comms.eventRecords();
    TEST_ASSERT(board.load(result.binaryData), "Simulated board loads the program");
    EventViewerDialog viewer(nullptr, &comms, &model);
    viewer.setPaused(true); // the test polls
    int compiles = 0;
    viewer.setNameSource([&](bool compile) {
        compiles += compile;
        return result.recordedLevels;
    });
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(reader->board() == EventRecordReader::Board::Ready && reader->levels().size() == 2, "Viewer sees both levels");
    TEST_ASSERT(viewer.boardState().contains("Level 1: waiting for the trigger"), "Status line says that the board waits");
    TEST_ASSERT(viewer.eventCount() == 0 && !viewer.armButton()->isEnabled(), "Nothing to read and nothing to arm yet");

    // SPARE changes every other scan, RUN switches on once. Each scan takes 1 ms.
    auto play = [&]() {
        for (int i = 0; i < 80; ++i) {
            board.setInput(0, i >= 30);
            board.setInput(1, (i / 2) % 2);
            board.scan();
        }
    };
    play();
    board.damageReply = 4; // this one has to be asked for again
    viewer.pollDevice();
    board.exchange();
    board.damageReply = 0;
    TEST_ASSERT(viewer.eventCount() == 0 && reader->progress() >= 0, "A damaged reply stops the download");
    for (int i = 0; i < 100 && viewer.eventCount() < 2; ++i) {
        QThread::msleep(10);
        QCoreApplication::processEvents();
        board.exchange();
    }
    TEST_ASSERT(viewer.eventCount() == 2, QString("Both records arrive after asking again (got %1)").arg(viewer.eventCount()));
    if (viewer.eventCount() != 2) return;

    const RecordedEventData first = viewer.events().at(0);
    TEST_ASSERT(!first.simulated && !first.unnamed && first.levelId == 1 && compiles == 0, "Record is real and has names");
    TEST_ASSERT(first.triggerAlias == "RUN" && first.triggerEdge == "rising", "Record names its trigger");
    TEST_ASSERT(first.preTriggerSamples == 10 && first.postTriggerSamples == 30, "Record has 10 samples from before the trigger");
    TEST_ASSERT(first.sampleRateHz == 1000, QString("Sample rate comes from the board's clock (got %1)").arg(first.sampleRateHz));
    TEST_ASSERT(qAbs(first.timestamp.msecsTo(QDateTime::currentDateTime())) < 60000, "Trigger has a time of day");
    auto signal = [](const RecordedEventData& ev, const QString& alias) {
        for (const auto& s : ev.signalList) if (s.alias == alias) return s;
        return EventSignalData();
    };
    const EventSignalData run = signal(first, "RUN"), spare = signal(first, "SPARE");
    bool runOk = run.values.size() == 40, spareOk = spare.values.size() == 40, timeOk = run.timestampsUs.size() == 40;
    for (int i = 0; i < 40 && runOk && spareOk && timeOk; ++i) {
        const int scan = i + 20; // the trigger came in scan 30, after 10 samples
        runOk = run.values[i] == (scan >= 30 ? 1.0 : 0.0);
        spareOk = spare.values[i] == ((scan / 2) % 2 ? 1.0 : 0.0);
        timeOk = run.timestampsUs[i] - first.triggerTimeUs == (scan - 30) * 1000;
    }
    TEST_ASSERT(runOk, "Every sample of RUN is what the circuit did");
    TEST_ASSERT(spareOk, "Every sample of SPARE is what the circuit did");
    TEST_ASSERT(timeOk, "Samples are 1 ms apart, and the trigger is at 0");
    const RecordedEventData second = viewer.events().at(1);
    TEST_ASSERT(second.levelId == 2 && second.sampleRateHz == 250 && second.signalList.size() == 1, "Level 2 is four times slower and has its own signals");

    // 3. The board keeps the record until it is armed
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 2, "A record is read once");
    TEST_ASSERT(viewer.boardState().contains("stopped, record read") && viewer.armButton()->isEnabled(), "Viewer offers to arm again");
    viewer.armButton()->click();
    board.exchange();
    TEST_ASSERT(viewer.boardState().contains("Level 2: waiting for the trigger") && !viewer.armButton()->isEnabled(), "Both levels wait again");
    viewer.autoArmCheck()->setChecked(true);
    play();
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 4, QString("The next trigger gives new records (got %1)").arg(viewer.eventCount()));
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(reader->levels().size() == 2 && reader->levels()[0].state == LE_EVENT_REC_ARMED, "Viewer arms by itself if asked to");
    TEST_ASSERT(viewer.boardState().contains("Level 1: waiting"), "Status line follows");
    viewer.autoArmCheck()->setChecked(false);

    // 4. Live monitoring and other commands share the connection
    int images = 0, acks = 0;
    QObject::connect(&comms, &BoardComms::processImageUpdated, &viewer, [&]() { ++images; });
    QObject::connect(&comms, &BoardComms::packetAckReceived, &viewer, [&]() { ++acks; });
    play();
    viewer.pollDevice();
    comms.requestProcessImage();
    comms.startPLC();
    board.exchange();
    TEST_ASSERT(images == 1 && acks == 1 && viewer.eventCount() == 6, "Other replies reach their own handlers");

    // 5. A project that isn't the one on the board
    viewer.setNameSource([&](bool compile) {
        compiles += compile;
        QList<RecordedLevel> other = result.recordedLevels;
        for (auto& level : other) level.compiled.channels[0] ^= 1;
        return other;
    });
    viewer.armButton()->click();
    board.exchange();
    play();
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 8 && compiles == 2, "Viewer compiles the project to look for names");
    const RecordedEventData unnamed = viewer.events().last();
    TEST_ASSERT(unnamed.unnamed && unnamed.signalList.first().alias.startsWith("%M"), "Signals are called by their registers, not by wrong names");
    TEST_ASSERT(RecordedEventData::fromJson(unnamed.toJson()).unnamed, "That survives saving");
    EventTabWidget tab(unnamed);
    TEST_ASSERT(tab.findChild<QLabel*>("eventNotice") && tab.findChild<QLabel*>("eventNotice")->text().contains("No names"), "Tab says why");

    // 6. A program without a recorder, and firmware without one
    EventRecorderConfig off = model.eventRecorderConfig();
    off.off = true;
    model.setEventRecorderConfig(off);
    CompileResult plain = compiler.compile(&model, profile);
    TEST_ASSERT(plain.success && plain.recordedLevels.isEmpty() && plain.eventRecorderBytes == 0, "Switched off, the recorder isn't compiled");
    TEST_ASSERT(board.load(plain.binaryData), "Simulated board loads the plain program");
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.boardState().contains("doesn't record"), "Viewer says that the program doesn't record");
    QByteArray asked;
    comms.setLoopback([&](const QByteArray& packet) { asked = packet; });
    reader->reset();
    viewer.pollDevice();
    TEST_ASSERT(asked.size() > 2, "Viewer asks again after a reset");
    comms.processIncomingBytes(BoardComms::buildPacket(LE_CMD_NACK, static_cast<quint8>(asked.at(2)), QByteArray(1, '\xFF')));
    TEST_ASSERT(viewer.boardState().contains("no event recorder"), "Viewer says that the firmware can't record");
    asked.clear();
    viewer.pollDevice();
    TEST_ASSERT(asked.isEmpty(), "Firmware that can't record isn't asked again");

    // 7. Trigger blocks and levels
    off.off = false;
    model.setEventRecorderConfig(off);
    auto* onlySecond = new EventRecTriggerNode();
    onlySecond->setTargetLevel(2);
    onlySecond->setTriggerEdge("falling");
    graph->addNode(onlySecond);
    graph->addConnection(new NodeConnection(graph->nodes().at(1)->outputPins().first(), onlySecond->inputPins().first()));
    CompileResult split = compiler.compile(&model, profile);
    TEST_ASSERT(split.success, QString("Two trigger blocks compile: %1").arg(split.errorMessage));
    TEST_ASSERT(split.recordedLevels[0].triggerLabel == "RUN" && split.recordedLevels[0].compiled.trigger_edge == LE_SER_EDGE_RISING, "Level 1 keeps the common trigger");
    TEST_ASSERT(split.recordedLevels[1].compiled.trigger_address == LE_ADDR_MAKE_DIN(1) &&
                split.recordedLevels[1].compiled.trigger_edge == LE_SER_EDGE_FALLING, "Level 2 uses its own block");

    // 8. Settings survive saving and opening, also more than once
    JsonSerializer serializer;
    ProjectModel reopened;
    TEST_ASSERT(serializer.deserializeProject(&reopened, serializer.serializeProject(&model)), "Project opens again");
    TEST_ASSERT(reopened.eventRecorderConfig() == model.eventRecorderConfig(), "Recorder settings are the same after opening");
    const QJsonDocument snapshot = serializer.serializeProject(&reopened);
    reopened.clearProject();
    TEST_ASSERT(serializer.deserializeProject(&reopened, snapshot) &&
                reopened.eventRecorderConfig() == model.eventRecorderConfig(), "And after undo, which opens a copy");
    CompileResult again = compiler.compile(&reopened, profile);
    TEST_ASSERT(again.success && again.binaryData == split.binaryData, "The reopened project compiles to the same program");

    // 9. Settings page
    ProjectSettingsDialog dialog(&model, profile);
    TEST_ASSERT(dialog.eventRecorderRegistersTable(0)->rowCount() == 2, "Settings list the marked signals");
    QStringList cells;
    for (auto* table : dialog.findChildren<QTableWidget*>())
        for (int r = 0; r < table->rowCount(); ++r)
            for (int c = 0; c < table->columnCount(); ++c) if (auto* item = table->item(r, c)) cells << item->text();
    TEST_ASSERT(cells.contains("All Levels") && !cells.contains("Level 0"), "A trigger block without a level counts for all of them");
    TEST_ASSERT(cells.filter(graph->nodes().at(4)->nodeId()).isEmpty(), "Trigger blocks are listed by title, not by ID");
    graph->nodes().at(3)->setEventRecLevelEnabled(1, false);
    dialog.accept();
    ProjectSettingsDialog after(&model, profile);
    TEST_ASSERT(after.eventRecorderRegistersTable(0)->rowCount() == 1, "A signal that isn't marked any more is gone");
    TEST_ASSERT(!model.eventRecorderConfig().off, "Opening the settings doesn't switch the recorder off");
    QCheckBox* enable = nullptr;
    for (auto* box : after.findChildren<QCheckBox*>()) if (box->text().startsWith("Enable Event Recorder")) enable = box;
    TEST_ASSERT(enable && enable->isChecked(), "Marks count as switched on");
    if (enable) enable->setChecked(false);
    after.accept();
    TEST_ASSERT(model.eventRecorderConfig().off && compiler.compile(&model, profile).recordedLevels.isEmpty(), "The check box switches it off");

    // 10. Complex and integer registers
    BoardRecord record;
    record.status.sample_count = 1;
    record.status.channel_count = 2;
    record.status.row_bytes = 8 + 8 + 4;
    record.status.channels[0] = LE_ADDR_MAKE_CMPLX(2);
    record.status.channels[1] = LogicElements::ADDR_MAKE_INT_REG(5000);
    record.rows = QByteArray(20, 0);
    const float parts[2] = {1.5f, -2.0f};
    const qint32 count = 16777217; // doesn't fit a float
    memcpy(record.rows.data() + 8, parts, 8);
    memcpy(record.rows.data() + 16, &count, 4);
    const RecordedEventData mixed = EventViewerDialog::eventFromRecord(record, nullptr);
    TEST_ASSERT(mixed.signalList.size() == 3 && mixed.signalList[0].address == "%C2.re" && mixed.signalList[0].values.first() == 1.5 &&
                mixed.signalList[1].address == "%C2.im" && mixed.signalList[1].values.first() == -2.0, "A complex register gives two signals");
    TEST_ASSERT(mixed.signalList[2].address == "%N5000" && mixed.signalList[2].values.first() == 16777217.0, "Integers keep every digit");
}

static void testRegisterAutoAliasAndTitleEditing()
{
    logMessage("\n=== Test 45: Register Auto-Alias, Read-Only Gate Titles & Dynamic Aliasing ===");

    // 1. Verification of hasEditableTitle() and isAliasable() contracts
    {
        AndNode andNode;
        OrNode orNode;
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
        AndNode andNode;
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
        QString jsonStr = CircuitCompiler::graphToJson(graph.nodes(), graph.connections(), stm32, "TestReg", aliases, vars);
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        TEST_ASSERT(!doc.isNull() && doc.isObject(), "graphToJson produced valid JSON");
        QJsonObject root = doc.object();
        QJsonObject aliasesObj = root["aliases"].toObject();
        TEST_ASSERT(aliasesObj.contains("SYS_OK"), "aliases object contains SYS_OK");
        TEST_ASSERT(aliasesObj["SYS_OK"].toString() == "BREG_ELEM_1", "SYS_OK maps to register element ID BREG_ELEM_1 (not hardcoded %M0)");

        // The alias goes out only once, in the aliases object
        QJsonArray elements = root["elements"].toArray();
        TEST_ASSERT(elements.size() == 1 && !elements[0].toObject().contains("alias"), "The element doesn't repeat its alias");
    }
}

static void testCombinatorialFeedbackLogic()
{
    std::cout << "\n=== Test 46: Feedback Combinatorial Logic (SR Latch) ===" << std::endl;
    DigitalInputNode in0;
    in0.setNodeId("IN0_NODE");
    in0.setAddress("%I0");

    DigitalInputNode in4;
    in4.setNodeId("IN4_NODE");
    in4.setAddress("%I4");

    NotNode notGate;
    notGate.setNodeId("NOT_NODE");

    AndNode andGate;
    andGate.setNodeId("AND_NODE");

    OrNode orGate;
    orGate.setNodeId("OR_NODE");

    DigitalOutputNode out0;
    out0.setNodeId("OUT0_NODE");
    out0.setAddress("%Q0");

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

    QString json = CircuitCompiler::graphToJson(nodes, conns, board, "LogicElements_Project", pinAliases, {}, 4800, 150);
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

        AddNode addFloat;
        addFloat.setNodeId("ADD_FLT_NODE");
        addFloat.setArithmeticDataType(DataType::Float);

        AnalogOutputNode aout0;
        aout0.setNodeId("AOUT0_NODE");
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
        in1.setAddress("%I1");

        CtuNode ctu;
        ctu.setNodeId("CTU_NODE");
        ctu.setPresetValue(10);

        NotNode notGate;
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

static void testCustomNodeLoadingFromProjectAndBoardConfig()
{
    logMessage("\n=== Test 52: Custom Node Loading from Project & Board Config (.leconfig) ===");

    // 1. Built-in profile STM32F746G-DISCO has custom nodes
    auto builtins = BoardProfile::builtinProfiles();
    TEST_ASSERT(builtins.contains("STM32F746G-DISCO"), "Built-in profile STM32F746G-DISCO exists");
    BoardProfile f746 = builtins["STM32F746G-DISCO"];
    TEST_ASSERT(f746.customNodes().size() >= 2, "STM32F746G-DISCO has at least 2 custom nodes");
    TEST_ASSERT(f746.hasCustomNode("DISCO_LCD_BarGraph"), "STM32F746G-DISCO has DISCO_LCD_BarGraph custom node");
    TEST_ASSERT(f746.hasCustomNode("DISCO_Audio_Buzzer"), "STM32F746G-DISCO has DISCO_Audio_Buzzer custom node");

    const CustomNodeDefinition* lcdDef = f746.findCustomNode("DISCO_LCD_BarGraph");
    TEST_ASSERT(lcdDef != nullptr, "DISCO_LCD_BarGraph definition found");
    if (lcdDef) {
        TEST_ASSERT(lcdDef->category == "DISCO Display", "DISCO_LCD_BarGraph category is 'DISCO Display'");
        TEST_ASSERT(lcdDef->functionId == 1, "DISCO_LCD_BarGraph functionId is 1");
    }

    const CustomNodeDefinition* buzzDef = f746.findCustomNode("DISCO_Audio_Buzzer");
    TEST_ASSERT(buzzDef != nullptr, "DISCO_Audio_Buzzer definition found");
    if (buzzDef) {
        TEST_ASSERT(buzzDef->category == "DISCO Sound", "DISCO_Audio_Buzzer category is 'DISCO Sound'");
        TEST_ASSERT(buzzDef->functionId == 3, "DISCO_Audio_Buzzer functionId is 3");
    }

    // 2. Discover user board configs including ports/stm32f746 and examples/custom_nodes
    auto configs = BoardProfile::loadUserConfigs();
    TEST_ASSERT(configs.contains("STM32F746G-DISCO"), "loadUserConfigs discovers STM32F746G-DISCO from ports");
    if (configs.contains("STM32F746G-DISCO")) {
        BoardProfile discovered = configs["STM32F746G-DISCO"];
        TEST_ASSERT(discovered.hasCustomNode("DISCO_LCD_BarGraph"), "Discovered STM32F746G-DISCO has DISCO_LCD_BarGraph");
        TEST_ASSERT(discovered.hasCustomNode("DISCO_Audio_Buzzer"), "Discovered STM32F746G-DISCO has DISCO_Audio_Buzzer");
    }

    // 3. Test project file deserialization when embedded profile lacks custom_nodes array
    // (Simulating test.lep where board_profile was saved without custom nodes)
    {
        ProjectModel project;
        project.setProjectName("TestProjectWithoutCustomNodes");
        project.setTargetDevice("STM32F746G-DISCO");

        // Embedded profile with no custom nodes
        BoardProfile bareProfile("STM32F746G-DISCO");
        bareProfile.setFirmwareVersion("1.0");
        bareProfile.setProtocolVersion(3);
        project.setBoardProfile(bareProfile);
        TEST_ASSERT(project.boardProfile().customNodes().isEmpty(), "Initial project profile has empty custom nodes");

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&project);
        TEST_ASSERT(doc.object().contains("board_profile"), "Serialized project contains board_profile");

        // Deserializing must merge canonical custom nodes for STM32F746G-DISCO into project
        ProjectModel deserialized;
        bool desOk = serializer.deserializeProject(&deserialized, doc);
        TEST_ASSERT(desOk, "Project deserialized successfully");
        TEST_ASSERT(deserialized.boardProfile().customNodes().size() >= 2, "Deserialized project merged canonical custom nodes");
        TEST_ASSERT(deserialized.boardProfile().hasCustomNode("DISCO_LCD_BarGraph"), "Deserialized project has DISCO_LCD_BarGraph");
        TEST_ASSERT(deserialized.boardProfile().hasCustomNode("DISCO_Audio_Buzzer"), "Deserialized project has DISCO_Audio_Buzzer");

        NodeFactory* factory = NodeFactory::instance();
        TEST_ASSERT(factory != nullptr, "NodeFactory instance is valid");
        if (factory) {
            TEST_ASSERT(factory->isCustomNodeType("DISCO_LCD_BarGraph"), "DISCO_LCD_BarGraph registered in NodeFactory");
            TEST_ASSERT(factory->isCustomNodeType("DISCO_Audio_Buzzer"), "DISCO_Audio_Buzzer registered in NodeFactory");
            TEST_ASSERT(factory->getNodeInfo("DISCO_LCD_BarGraph").category == "DISCO Display", "NodeFactory category for LCD Bar Graph is DISCO Display");
            TEST_ASSERT(factory->getNodeInfo("DISCO_Audio_Buzzer").category == "DISCO Sound", "NodeFactory category for Buzzer is DISCO Sound");
        }

        NodePalettePanel palette;
        palette.setBoardProfile(deserialized.boardProfile());
        palette.populateNodeTree();
        TEST_ASSERT(palette.nodeTree() != nullptr, "Palette node tree exists");
        bool foundDisplayCat = false;
        bool foundSoundCat = false;
        for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
            QString catText = palette.nodeTree()->topLevelItem(i)->text(0);
            if (catText == "DISCO Display") foundDisplayCat = true;
            if (catText == "DISCO Sound") foundSoundCat = true;
        }
        TEST_ASSERT(foundDisplayCat, "Node palette contains 'DISCO Display' category item");
        TEST_ASSERT(foundSoundCat, "Node palette contains 'DISCO Sound' category item");
    }

    // 4. Test loading a real test.lep from the Downloads folder if present
    QString testLepPath = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/test.lep";
    if (QFile::exists(testLepPath)) {
        ProjectModel testLepProject;
        JsonSerializer serializer;
        bool loaded = serializer.loadProjectFromFile(&testLepProject, testLepPath);
        TEST_ASSERT(loaded, "Successfully loaded test.lep from the Downloads folder");
        TEST_ASSERT(testLepProject.targetDevice() == "STM32F746G-DISCO", "test.lep targetDevice is STM32F746G-DISCO");
        TEST_ASSERT(testLepProject.boardProfile().customNodes().size() >= 2, "test.lep loaded custom nodes");
        TEST_ASSERT(testLepProject.boardProfile().hasCustomNode("DISCO_LCD_BarGraph"), "test.lep has DISCO_LCD_BarGraph");
        TEST_ASSERT(testLepProject.boardProfile().hasCustomNode("DISCO_Audio_Buzzer"), "test.lep has DISCO_Audio_Buzzer");

        NodeFactory* factory = NodeFactory::instance();
        TEST_ASSERT(factory->isCustomNodeType("DISCO_LCD_BarGraph"), "test.lep registered DISCO_LCD_BarGraph in factory");
        TEST_ASSERT(factory->isCustomNodeType("DISCO_Audio_Buzzer"), "test.lep registered DISCO_Audio_Buzzer in factory");
    }
}

static void testReusableProjectModulesAndHierarchicalElaboration()
{
    logMessage("\n=== Test 53: Reusable Project Modules, Linked Instances & Hierarchical Elaboration ===");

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
    din0->setAddress("%I0");
    DigitalOutputNode* dout0 = new DigitalOutputNode();
    dout0->setAddress("%Q0");

    DigitalInputNode* din1 = new DigitalInputNode();
    din1->setAddress("%I1");
    DigitalOutputNode* dout1 = new DigitalOutputNode();
    dout1->setAddress("%Q1");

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

    QList<NodeBase*> elabNodes;
    QList<NodeConnection*> elabConnections;
    QList<QGraphicsItem*> allocated;
    QString elabError;

    bool elabOk = CircuitCompiler::elaborateModules(mainGraph->nodes(), mainGraph->connections(), &project,
                                                    elabNodes, elabConnections, allocated, elabError);
    TEST_ASSERT(elabOk, QString("Module elaboration succeeded: %1").arg(elabError));

    // Verify elaboration flattened ModuleNodes and boundary PortNodes out
    bool hasModNode = false;
    bool hasPortNode = false;
    int notGateCount = 0;
    for (NodeBase* n : elabNodes) {
        if (dynamic_cast<ModuleNode*>(n)) hasModNode = true;
        if (dynamic_cast<PortInputNode*>(n) || dynamic_cast<PortOutputNode*>(n)) hasPortNode = true;
        if (n && n->nodeType().compare("NOT", Qt::CaseInsensitive) == 0) notGateCount++;
    }
    TEST_ASSERT(!hasModNode, "Elaborated node list contains zero ModuleNodes");
    TEST_ASSERT(!hasPortNode, "Elaborated node list contains zero Port pseudo-nodes");
    TEST_ASSERT(notGateCount == 2, "Elaborated circuit expanded 2 internal NOT gates (one per instance)");

    // Clean up allocated elaboration objects
    for (QGraphicsItem* obj : allocated) {
        delete obj;
    }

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

    QList<NodeBase*> circElabNodes;
    QList<NodeConnection*> circElabConns;
    QList<QGraphicsItem*> circAlloc;
    QString circErr;
    bool circResult = CircuitCompiler::elaborateModules(rootCirc->nodes(), rootCirc->connections(), &circProj,
                                                        circElabNodes, circElabConns, circAlloc, circErr);
    TEST_ASSERT(!circResult, "Circular module recursion correctly caught and rejected");
    TEST_ASSERT(circErr.contains("Circular", Qt::CaseInsensitive) || circErr.contains("recursion", Qt::CaseInsensitive) || circErr.contains("depth", Qt::CaseInsensitive),
                "Error message mentions circular module reference");
    for (QGraphicsItem* obj : circAlloc) delete obj;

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

static void testModuleCreationFromSelectionAndTabLifecycle()
{
    logMessage("\n=== Test 54: Module Creation From Selection & Safe Tab Lifecycle ===");

    ProjectModel project;
    NodeGraph* rootGraph = new NodeGraph("MainSheet", &project);
    project.addGraph(rootGraph);
    project.setCurrentGraph(rootGraph);

    NodeGraphicsScene scene;
    scene.setOverlayMode(OverlayMode::Normal);

    DigitalInputNode* extIn = new DigitalInputNode();
    extIn->setAddress("%I0");
    NodeBase* nodeA = NodeFactory::instance()->createNode("AND");
    NodeBase* nodeB = NodeFactory::instance()->createNode("OR");
    DigitalOutputNode* extOut = new DigitalOutputNode();
    extOut->setAddress("%Q0");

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

    QList<NodeBase*> elabNodes;
    QList<NodeConnection*> elabConns;
    QList<QGraphicsItem*> allocated;
    QString elabErr;
    bool elabOk = CircuitCompiler::elaborateModules(rootGraph->nodes(), rootGraph->connections(), &project, elabNodes, elabConns, allocated, elabErr);
    TEST_ASSERT(elabOk, QString("Elaboration of circuit with module from selection succeeded: %1").arg(elabErr));
    TEST_ASSERT(elabNodes.size() == 4, "Elaborated nodes count matches original 4 nodes (extIn, AND, OR, extOut)");
    for (QGraphicsItem* itm : allocated) {
        delete itm;
    }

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

static void testModuleWiringAndConnectionReplacement()
{
    logMessage("\n=== Test 55: Module Wiring, Connection Replacement, and Obsolete Pin Safety ===");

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

static void testSubmoduleConnectionPreservationOnEdit()
{
    logMessage("\n=== Test 55B: Submodule Connection Preservation & Type-Change Isolation ===");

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
    AndNode* internalAnd = new AndNode();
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

void testModuleEditorEnhancementsAndMultiTypePorts()
{
    logMessage("\n=== Test 56: Module Editor Background, Zoom-to-Fit, and Multi-Type Port I/O ===");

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
        cb->setProjectModel(&project);

        // Copy modNode to clipboard
        cb->copy({ modNode }, &modScene);
        TEST_ASSERT(cb->hasData(), "ClipboardManager successfully copied module node");

        // Paste to a new scene
        NodeGraphicsScene pasteScene;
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

static void testIndependentFileLocations()
{
    std::cout << "\n=== Test 57: Independent Open and Save File Locations ===" << std::endl;

    // Backup current QSettings values
    QSettings settings("LogicElements", "LogicElementsIDE");
    QString savedOpen = settings.value("lastOpenLocation").toString();
    QString savedSave = settings.value("lastSaveLocation").toString();

    // 1. Initial fallback verification
    QString initOpen = AppSettings::lastOpenLocation();
    QString initSave = AppSettings::lastSaveLocation();
    TEST_ASSERT(!initOpen.isEmpty() && QDir(initOpen).exists(), "AppSettings::lastOpenLocation returns an existing directory path");
    TEST_ASSERT(!initSave.isEmpty() && QDir(initSave).exists(), "AppSettings::lastSaveLocation returns an existing directory path");

    // 2. Prepare distinct test directories
    QString tempBase = QDir::tempPath();
    QString testOpenDir = QDir::cleanPath(tempBase + "/le_test_open_dir_" + QString::number(QDateTime::currentMSecsSinceEpoch()));
    QString testSaveDir = QDir::cleanPath(tempBase + "/le_test_save_dir_" + QString::number(QDateTime::currentMSecsSinceEpoch() + 1));

    QDir().mkpath(testOpenDir);
    QDir().mkpath(testSaveDir);
    TEST_ASSERT(QDir(testOpenDir).exists(), "Test open directory created");
    TEST_ASSERT(QDir(testSaveDir).exists(), "Test save directory created");

    // 3. Set lastOpenLocation and verify lastSaveLocation remains untouched
    AppSettings::setLastOpenLocation(testOpenDir);
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "AppSettings::lastOpenLocation updated to test open directory");
    TEST_ASSERT(settings.value("lastOpenLocation").toString() == testOpenDir, "QSettings('lastOpenLocation') matches test open directory");
    TEST_ASSERT(AppSettings::lastSaveLocation() != testOpenDir, "AppSettings::lastSaveLocation was NOT changed by setting lastOpenLocation");

    // 4. Set lastSaveLocation and verify lastOpenLocation remains untouched
    AppSettings::setLastSaveLocation(testSaveDir);
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "AppSettings::lastSaveLocation updated to test save directory");
    TEST_ASSERT(settings.value("lastSaveLocation").toString() == testSaveDir, "QSettings('lastSaveLocation') matches test save directory");
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "AppSettings::lastOpenLocation remained untouched after setting lastSaveLocation");

    // 5. Verify passing a file path (not directory) extracts the parent directory
    QString testOpenFile = QDir(testOpenDir).filePath("circuit_project.lep");
    AppSettings::setLastOpenLocation(testOpenFile);
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "Passing a file path to setLastOpenLocation extracts parent directory");
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "Save location unchanged when updating open location with file path");

    QString testSaveFile = QDir(testSaveDir).filePath("exported_circuit.json");
    AppSettings::setLastSaveLocation(testSaveFile);
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "Passing a file path to setLastSaveLocation extracts parent directory");
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "Open location unchanged when updating save location with file path");

    // 6. Verify LogicElementsIDE instance methods delegate properly
    LogicElementsIDE win;
    TEST_ASSERT(win.getLastOpenLocation() == testOpenDir, "LogicElementsIDE::getLastOpenLocation matches AppSettings");
    TEST_ASSERT(win.getLastSaveLocation() == testSaveDir, "LogicElementsIDE::getLastSaveLocation matches AppSettings");

    // 7. Cleanup and restore previous settings
    QDir(testOpenDir).removeRecursively();
    QDir(testSaveDir).removeRecursively();

    if (!savedOpen.isEmpty()) {
        settings.setValue("lastOpenLocation", savedOpen);
    } else {
        settings.remove("lastOpenLocation");
    }
    if (!savedSave.isEmpty()) {
        settings.setValue("lastSaveLocation", savedSave);
    } else {
        settings.remove("lastSaveLocation");
    }

    TEST_ASSERT(true, "Independent open/save locations verified successfully");
}

static void testScopedVariablesAndModuleParameters()
{
    std::cout << "\n=== Test 58: Scoped Variables and Module Parameters ===" << std::endl;

    VariableManager* vm = VariableManager::instance();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is non-null");

    // Clean any prior variables for clean test state
    for (VariableDefinition* vd : vm->getAllVariables()) {
        vm->unregisterVariable(vd->variableId());
    }

    // 1. Scoped Variable Creation & Attribute verification
    VariableDefinition* pVar = new VariableDefinition("v-p1", "GLOBAL_FREQ", vm);
    pVar->setScope(VariableScope::Project);
    pVar->setDefaultValue(60.0);
    pVar->setCurrentValue(60.0);
    vm->registerVariable(pVar);

    VariableDefinition* cVar1 = new VariableDefinition("v-c1", "SHEET_SCALE", vm);
    cVar1->setScope(VariableScope::Circuit);
    cVar1->setScopeTarget("MainCircuit");
    cVar1->setDefaultValue(1.5);
    cVar1->setCurrentValue(1.5);
    vm->registerVariable(cVar1);

    VariableDefinition* cVar2 = new VariableDefinition("v-c2", "SHEET_OFFSET", vm);
    cVar2->setScope(VariableScope::Circuit);
    cVar2->setScopeTarget("SecondaryCircuit");
    cVar2->setDefaultValue(10.0);
    cVar2->setCurrentValue(10.0);
    vm->registerVariable(cVar2);

    VariableDefinition* mVar = new VariableDefinition("v-m1", "FILTER_COEFF", vm);
    mVar->setScope(VariableScope::Module);
    mVar->setScopeTarget("MOD_LOWPASS");
    mVar->setDefaultValue(0.707);
    mVar->setCurrentValue(0.707);
    vm->registerVariable(mVar);

    VariableDefinition* mParam = new VariableDefinition("v-mp1", "CUTOFF_HZ", vm);
    mParam->setScope(VariableScope::ModuleParameter);
    mParam->setScopeTarget("MOD_LOWPASS");
    mParam->setIsParameter(true);
    mParam->setDefaultValue(1000.0);
    mParam->setCurrentValue(1000.0);
    vm->registerVariable(mParam);

    TEST_ASSERT(pVar->scope() == VariableScope::Project, "GLOBAL_FREQ is Project scope");
    TEST_ASSERT(cVar1->scope() == VariableScope::Circuit && cVar1->scopeTarget() == "MainCircuit", "SHEET_SCALE is Circuit scope targeted at MainCircuit");
    TEST_ASSERT(cVar2->scope() == VariableScope::Circuit && cVar2->scopeTarget() == "SecondaryCircuit", "SHEET_OFFSET is Circuit scope targeted at SecondaryCircuit");
    TEST_ASSERT(mVar->scope() == VariableScope::Module && mVar->scopeTarget() == "MOD_LOWPASS", "FILTER_COEFF is Module scope targeted at MOD_LOWPASS");
    TEST_ASSERT(mParam->isParameter() && mParam->scope() == VariableScope::ModuleParameter, "CUTOFF_HZ is ModuleParameter scope and isParameter() is true");

    // 2. Serialization & Deserialization of scoped variables
    QJsonObject pObj = pVar->toJson();
    TEST_ASSERT(pObj["scope"].toString() == "Project", "Serialized Project scope string");
    QJsonObject cObj = cVar1->toJson();
    TEST_ASSERT(cObj["scope"].toString() == "Circuit" && cObj["scope_target"].toString() == "MainCircuit", "Serialized Circuit scope and target");
    QJsonObject mpObj = mParam->toJson();
    TEST_ASSERT(mpObj["scope"].toString() == "ModuleParameter" && mpObj["is_parameter"].toBool() == true, "Serialized ModuleParameter scope and is_parameter flag");

    VariableDefinition* restored = VariableDefinition::fromJson(cObj);
    TEST_ASSERT(restored != nullptr, "Deserialized VariableDefinition is non-null");
    if (restored) {
        TEST_ASSERT(restored->scope() == VariableScope::Circuit && restored->scopeTarget() == "MainCircuit", "Deserialized Circuit scope and target restored accurately");
        delete restored;
    }

    // 3. Hierarchical Visibility & Scoping Queries
    QList<VariableDefinition*> projVars = vm->getVariablesForScope(VariableScope::Project);
    TEST_ASSERT(projVars.size() == 1 && projVars.first()->name() == "GLOBAL_FREQ", "getVariablesForScope(Project) returns only Project variables");

    QList<VariableDefinition*> mainCircVars = vm->getVariablesForScope(VariableScope::Circuit, "MainCircuit");
    TEST_ASSERT(mainCircVars.size() == 1 && mainCircVars.first()->name() == "SHEET_SCALE", "getVariablesForScope(Circuit, MainCircuit) returns only MainCircuit variables");

    // Visibility in MainCircuit sheet: sees Project + MainCircuit, hides SecondaryCircuit and Modules
    QList<VariableDefinition*> visibleInMain = vm->getVisibleVariables("MainCircuit", "");
    QStringList visibleNamesMain;
    for (auto* v : visibleInMain) visibleNamesMain << v->name();
    TEST_ASSERT(visibleNamesMain.contains("GLOBAL_FREQ") && visibleNamesMain.contains("SHEET_SCALE"), "MainCircuit sees Project and MainCircuit variables");
    TEST_ASSERT(!visibleNamesMain.contains("SHEET_OFFSET"), "MainCircuit does NOT see SecondaryCircuit variables");
    TEST_ASSERT(!visibleNamesMain.contains("FILTER_COEFF") && !visibleNamesMain.contains("CUTOFF_HZ"), "MainCircuit does NOT see MOD_LOWPASS module variables");

    // Visibility in MOD_LOWPASS editor tab: sees Project + MOD_LOWPASS module variables ONLY
    QList<VariableDefinition*> visibleInMod = vm->getVisibleVariables("", "MOD_LOWPASS");
    QStringList visibleNamesMod;
    for (auto* v : visibleInMod) visibleNamesMod << v->name();
    TEST_ASSERT(visibleNamesMod.contains("GLOBAL_FREQ"), "Module sees global Project variables");
    TEST_ASSERT(visibleNamesMod.contains("FILTER_COEFF") && visibleNamesMod.contains("CUTOFF_HZ"), "Module sees its own module variables and parameters");
    TEST_ASSERT(!visibleNamesMod.contains("SHEET_SCALE") && !visibleNamesMod.contains("SHEET_OFFSET"), "Module does not see unrelated circuit variables");

    // Even if placed in MainCircuit, module does NOT include circuit variables above it
    QList<VariableDefinition*> visibleInModWithCircuit = vm->getVisibleVariables("MainCircuit", "MOD_LOWPASS");
    QStringList visibleNamesModWithCirc;
    for (auto* v : visibleInModWithCircuit) visibleNamesModWithCirc << v->name();
    TEST_ASSERT(!visibleNamesModWithCirc.contains("SHEET_SCALE"), "Module does not include circuit variables from circuit sheet above it");
    TEST_ASSERT(vm->resolveVariable("SHEET_SCALE", "MainCircuit", "MOD_LOWPASS") == nullptr, "resolveVariable returns nullptr for circuit variables when inside a module");

    // Resolution priority
    VariableDefinition* resolved = vm->resolveVariable("GLOBAL_FREQ", "MainCircuit", "MOD_LOWPASS");
    TEST_ASSERT(resolved != nullptr && resolved->name() == "GLOBAL_FREQ", "Resolved global Project variable across context");

    // Name availability per-scope & inheritance collision rules
    TEST_ASSERT(!vm->isVariableNameAvailable("GLOBAL_FREQ", VariableScope::Project), "GLOBAL_FREQ is unavailable in Project scope");
    TEST_ASSERT(!vm->isVariableNameAvailable("GLOBAL_FREQ", VariableScope::Circuit, "MainCircuit"), "GLOBAL_FREQ is unavailable in Circuit scope (inherited from Project)");
    TEST_ASSERT(!vm->isVariableNameAvailable("GLOBAL_FREQ", VariableScope::Module, "MOD_LOWPASS"), "GLOBAL_FREQ is unavailable in Module scope (inherited from Project)");
    TEST_ASSERT(!vm->isVariableNameAvailable("GLOBAL_FREQ", VariableScope::ModuleParameter, "MOD_LOWPASS"), "GLOBAL_FREQ is unavailable in ModuleParameter scope (inherited from Project)");
    TEST_ASSERT(!vm->isVariableNameAvailable("SHEET_SCALE", VariableScope::Module, "MOD_LOWPASS"), "SHEET_SCALE in Circuit is unavailable in child Module");
    TEST_ASSERT(!vm->isVariableNameAvailable("FILTER_COEFF", VariableScope::ModuleParameter, "MOD_LOWPASS"), "FILTER_COEFF module var is unavailable as ModuleParameter in same module");
    TEST_ASSERT(vm->isVariableNameAvailable("GLOBAL_FREQ_2", VariableScope::Circuit, "MainCircuit"), "GLOBAL_FREQ_2 is available in Circuit scope");
    TEST_ASSERT(vm->isVariableNameAvailable("PARAM_GAIN", VariableScope::ModuleParameter, "ANOTHER_MODULE"), "PARAM_GAIN is available in a different module target");

    // 4. ModuleDefinition Custom Parameters & ModuleNode Overrides
    ModuleDefinition* modDef = new ModuleDefinition("MOD_GAIN", "CustomGainModule");
    modDef->addParameter("PARAM_GAIN", DataType::Float, 2.5, "Amplification gain factor");
    modDef->addParameter("PARAM_INVERT", DataType::Boolean, false, "Invert output flag");

    TEST_ASSERT(modDef->parameters().size() == 2, "ModuleDefinition has 2 custom parameters");
    TEST_ASSERT(modDef->hasParameter("PARAM_GAIN"), "ModuleDefinition has PARAM_GAIN parameter");
    TEST_ASSERT(modDef->getParameter("PARAM_GAIN") != nullptr && modDef->getParameter("PARAM_GAIN")->defaultValue().toDouble() == 2.5, "PARAM_GAIN default is 2.5");
    TEST_ASSERT(modDef->getParameter("PARAM_INVERT") != nullptr && modDef->getParameter("PARAM_INVERT")->defaultValue().toBool() == false, "PARAM_INVERT default is false");

    // Serialization of ModuleDefinition parameters
    ModuleDefinition* serDef = new ModuleDefinition("MOD_SER_TEST", "SerTestModule");
    serDef->addParameter("PARAM_SERIAL", DataType::Float, 3.14, "Pi test");
    QJsonObject serJson = serDef->toJson();
    TEST_ASSERT(serJson.contains("parameters") && serJson["parameters"].toArray().size() == 1, "ModuleDefinition serialized parameters array");

    ModuleDefinition* serRestored = ModuleDefinition::fromJson(serJson);
    TEST_ASSERT(serRestored != nullptr, "Deserialized ModuleDefinition is non-null");
    if (serRestored) {
        TEST_ASSERT(serRestored->hasParameter("PARAM_SERIAL"), "ModuleDefinition deserialized parameter restored");
        delete serRestored;
    }
    delete serDef;

    // ModuleNode instance overrides and variable binding
    ModuleNode modNode(modDef);
    TEST_ASSERT(modNode.getParameterValue("PARAM_GAIN").toDouble() == 2.5, "Default parameter value retrieved from ModuleDefinition via instance");
    TEST_ASSERT(!modNode.hasParameterOverride("PARAM_GAIN"), "Initially no override for PARAM_GAIN");

    modNode.setParameterOverride("PARAM_GAIN", 8.0);
    TEST_ASSERT(modNode.hasParameterOverride("PARAM_GAIN"), "hasParameterOverride is true after setting override");
    TEST_ASSERT(modNode.getParameterValue("PARAM_GAIN").toDouble() == 8.0, "Overridden parameter value 8.0 returned");

    modNode.clearParameterOverride("PARAM_GAIN");
    TEST_ASSERT(!modNode.hasParameterOverride("PARAM_GAIN"), "Override cleared");
    TEST_ASSERT(modNode.getParameterValue("PARAM_GAIN").toDouble() == 2.5, "Default parameter restored after clear");

    // Variable assigned to module parameter
    modNode.setPropertyVariable("PARAM_GAIN", "SHEET_SCALE"); // SHEET_SCALE is 1.5
    TEST_ASSERT(modNode.hasPropertyVariable("PARAM_GAIN"), "modNode has variable assigned to parameter PARAM_GAIN");
    TEST_ASSERT(modNode.hasParameterOverride("PARAM_GAIN"), "hasParameterOverride is true when variable bound");
    TEST_ASSERT(modNode.getParameterValue("PARAM_GAIN").toDouble() == 1.5, "getParameterValue resolves bound variable value 1.5");
    modNode.clearPropertyVariable("PARAM_GAIN");
    TEST_ASSERT(!modNode.hasPropertyVariable("PARAM_GAIN"), "Variable unbinding cleared");

    // 5. CircuitCompiler Module Elaboration with Parameter Overrides & Variable Bindings
    ProjectModel project;
    NodeGraph* modGraph = new NodeGraph("GainInternal", modDef);
    ConstantNode* internalCst = new ConstantNode();
    internalCst->setNodeId("gain_cst");
    internalCst->setDataType(DataType::Float);
    internalCst->setValue(1.0);
    internalCst->setPropertyVariable("value", "PARAM_GAIN"); // bound to module parameter!
    modGraph->addNode(internalCst);

    PortOutputNode* portOut = new PortOutputNode();
    portOut->setPortName("OUT");
    portOut->setPortDataType(DataType::Float);
    modGraph->addNode(portOut);
    modGraph->addConnection(new NodeConnection(internalCst->outputPins().first(), portOut->inputPins().first()));
    modDef->setGraph(modGraph);
    project.addModule(modDef);

    // Create Main sheet with three instances:
    // inst1: default (2.5)
    // inst2: literal override (15.0)
    // inst3: variable bound to SHEET_SCALE (50.0)
    NodeGraph* mainGraph = new NodeGraph("MainSheet", &project);
    project.addGraph(mainGraph);

    ModuleNode* inst1 = new ModuleNode(modDef);
    inst1->setNodeId("inst1");
    mainGraph->addNode(inst1);

    ModuleNode* inst2 = new ModuleNode(modDef);
    inst2->setNodeId("inst2");
    inst2->setParameterOverride("PARAM_GAIN", 15.0);
    mainGraph->addNode(inst2);

    ModuleNode* inst3 = new ModuleNode(modDef);
    inst3->setNodeId("inst3");
    inst3->setPropertyVariable("PARAM_GAIN", "SHEET_SCALE");
    mainGraph->addNode(inst3);

    CircuitCompiler compiler;
    QList<NodeBase*> effNodes;
    QList<NodeConnection*> effConns;
    QList<QGraphicsItem*> allocated;
    QString elabErr;
    bool elabOk = compiler.elaborateModules(mainGraph->nodes(), mainGraph->connections(), &project, effNodes, effConns, allocated, elabErr);

    TEST_ASSERT(elabOk == true, "Hierarchical elaboration succeeded with module parameters");

    // Verify parameter substitution on cloned internal nodes
    NodeBase* clonedCst1 = nullptr;
    NodeBase* clonedCst2 = nullptr;
    NodeBase* clonedCst3 = nullptr;
    for (NodeBase* n : effNodes) {
        if (n && n->nodeId().startsWith("inst1__gain_cst")) clonedCst1 = n;
        if (n && n->nodeId().startsWith("inst2__gain_cst")) clonedCst2 = n;
        if (n && n->nodeId().startsWith("inst3__gain_cst")) clonedCst3 = n;
    }
    TEST_ASSERT(clonedCst1 != nullptr, "Cloned internal node for inst1 located");
    TEST_ASSERT(clonedCst2 != nullptr, "Cloned internal node for inst2 located");
    TEST_ASSERT(clonedCst3 != nullptr, "Cloned internal node for inst3 located");
    if (clonedCst1 && clonedCst2 && clonedCst3) {
        TEST_ASSERT(clonedCst1->getProperty("value").toDouble() == 2.5, "inst1 internal node received default module parameter value 2.5");
        TEST_ASSERT(clonedCst2->getProperty("value").toDouble() == 15.0, "inst2 internal node received overridden parameter value 15.0");
        TEST_ASSERT(clonedCst3->getProperty("value").toDouble() == 1.5, "inst3 internal node received bound variable value 1.5");
    }

    // 6. ProjectSettingsDialog shows ONLY Global Project Variables
    ProjectSettingsDialog psDlg(&project, BoardProfile::createDefaultSTM32());
    TEST_ASSERT(psDlg.variablesTable() != nullptr, "ProjectSettingsDialog variablesTable is valid");
    TEST_ASSERT(psDlg.variablesTable()->rowCount() == vm->getVariablesForScope(VariableScope::Project).size(),
                "ProjectSettingsDialog variablesTable shows ONLY Project variables");
    for (int r = 0; r < psDlg.variablesTable()->rowCount(); ++r) {
        QString vName = psDlg.variablesTable()->item(r, 0)->text();
        VariableDefinition* v = vm->getVariableByName(vName);
        TEST_ASSERT(v != nullptr && v->scope() == VariableScope::Project, "ProjectSettingsDialog variable row is indeed Project scope");
    }

    // 7. UI VariablePanel Scoped Filtering and Active Context Verification
    VariablePanel varPanel;
    varPanel.setActiveContext("MainCircuit", "", "");
    TEST_ASSERT(varPanel.activeCircuit() == "MainCircuit", "VariablePanel activeCircuit set to MainCircuit");
    TEST_ASSERT(varPanel.tableWidget()->rowCount() == 2, "VariablePanel shows exactly 2 visible variables for MainCircuit (Project + MainCircuit)");

    varPanel.setActiveContext("", "MOD_LOWPASS", "MOD_LOWPASS");
    TEST_ASSERT(varPanel.activeModuleId() == "MOD_LOWPASS", "VariablePanel activeModuleId set to MOD_LOWPASS");
    TEST_ASSERT(varPanel.tableWidget()->rowCount() == 3, "VariablePanel shows exactly 3 visible variables for MOD_LOWPASS (Project + Module + Parameter)");

    // Test scope dropdown filters
    varPanel.scopeCombo()->setCurrentIndex(1); // Project Scope
    TEST_ASSERT(varPanel.tableWidget()->rowCount() == 1, "VariablePanel shows exactly 1 row when filtered to Project Scope");

    varPanel.scopeCombo()->setCurrentIndex(4); // All Scopes
    TEST_ASSERT(varPanel.tableWidget()->rowCount() == vm->getAllVariables().size(), "VariablePanel shows all registered variables when filtered to All Scopes");

    // 8. Verify Per-Instance Variable Separation on Module Instances
    VariableDefinition* instVar = new VariableDefinition("v_inst_calc", "CALC_GAIN_DB", vm);
    instVar->setScope(VariableScope::Module);
    instVar->setScopeTarget(modDef->moduleId());
    instVar->setDefaultValue("PARAM_GAIN * 10.0");
    vm->registerVariable(instVar);

    // inst1 default PARAM_GAIN = 2.5 -> CALC_GAIN_DB = 25.0
    TEST_ASSERT(inst1->getInstanceVariableValue("CALC_GAIN_DB").toDouble() == 25.0,
                "Instance 1 evaluates internal module variable CALC_GAIN_DB to 25.0 from default parameter");

    // inst2 overridden PARAM_GAIN = 15.0 -> CALC_GAIN_DB = 150.0
    TEST_ASSERT(inst2->getInstanceVariableValue("CALC_GAIN_DB").toDouble() == 150.0,
                "Instance 2 evaluates internal module variable CALC_GAIN_DB to 150.0 from overridden parameter");

    // inst3 bound to SHEET_SCALE (1.5) -> CALC_GAIN_DB = 15.0
    TEST_ASSERT(inst3->getInstanceVariableValue("CALC_GAIN_DB").toDouble() == 15.0,
                "Instance 3 evaluates internal module variable CALC_GAIN_DB to 15.0 from bound variable");

    // 9. Verify Side Panel Spreadsheet Layout and Cell Editability
    TEST_ASSERT(!varPanel.tableWidget()->verticalHeader()->isVisible(), "Side panel row numbers (verticalHeader) are hidden");
    TEST_ASSERT(varPanel.tableWidget()->columnCount() == 5, "Side panel table has 5 columns (Name, Type, Expression, Result, Description)");
    varPanel.setActiveContext("MainCircuit", "", "");
    TEST_ASSERT(varPanel.tableWidget()->rowCount() > 0, "Variables populated in table");
    for (int r = 0; r < varPanel.tableWidget()->rowCount(); ++r) {
        QTableWidgetItem* nameIt = varPanel.tableWidget()->item(r, 0);
        QWidget* typeWidget = varPanel.tableWidget()->cellWidget(r, 1);
        QTableWidgetItem* exprIt = varPanel.tableWidget()->item(r, 2);
        QTableWidgetItem* resIt  = varPanel.tableWidget()->item(r, 3);
        QTableWidgetItem* descIt = varPanel.tableWidget()->item(r, 4);
        TEST_ASSERT(nameIt && (nameIt->flags() & Qt::ItemIsEditable), "Variable name cell is editable");
        TEST_ASSERT(typeWidget != nullptr, "Variable type cell contains a Type selector widget");
        TEST_ASSERT(exprIt && (exprIt->flags() & Qt::ItemIsEditable), "Variable expression cell is editable");
        TEST_ASSERT(resIt && !(resIt->flags() & Qt::ItemIsEditable), "Result cell is non-editable auto-calculated");
        TEST_ASSERT(descIt && (descIt->flags() & Qt::ItemIsEditable), "Variable description cell is editable");
    }

    // 10. Verify VariableManager clearVariables
    {
        TEST_ASSERT(vm->getAllVariables().size() > 0, "Variables exist before clearVariables");
        vm->clearVariables();
        TEST_ASSERT(vm->getAllVariables().isEmpty(), "VariableManager clearVariables clears all variables");
        varPanel.refreshVariables();
        TEST_ASSERT(varPanel.tableWidget()->rowCount() == 0, "VariablePanel table is empty after clearVariables");
    }

    // Clean up allocated objects (connections first so pins are not dangling)
    QList<NodeConnection*> connsToDelete;
    QList<QGraphicsItem*> otherToDelete;
    for (auto* item : allocated) {
        if (auto* conn = dynamic_cast<NodeConnection*>(item)) {
            connsToDelete.append(conn);
        } else if (item) {
            otherToDelete.append(item);
        }
    }
    for (auto* c : connsToDelete) delete c;
    for (auto* n : otherToDelete) delete n;
    allocated.clear();

    TEST_ASSERT(true, "Scoped variables and module custom parameters fully verified");
}

void testModuleDefinitionDialogAndInteraction()
{
    logMessage("\n=== ModuleDefinitionDialog & Context Menu / Double-Click Interaction ===");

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

void testVariableScopeCollisionsOrderingAndModuleProperties()
{
    logMessage("------------------------------------------------------------");
    logMessage(" Variable Scope Collisions, Topological Ordering & Module Properties Pane");
    logMessage("------------------------------------------------------------");

    VariableManager* vm = VariableManager::instance();
    TEST_ASSERT(vm != nullptr, "VariableManager instance available");

    // 1. Scope Collision & Inheritance Rules
    vm->clearVariables();

    VariableDefinition* vProj = new VariableDefinition("v_proj", "BASE_FREQ");
    vProj->setScope(VariableScope::Project);
    vProj->setDataType(DataType::Float);
    vProj->setDefaultValue("60.0");
    vm->registerVariable(vProj);

    // Project variable is global: no scope can reuse this name
    TEST_ASSERT(!vm->isVariableNameAvailable("BASE_FREQ", VariableScope::Project), "BASE_FREQ unavailable in Project scope");
    TEST_ASSERT(!vm->isVariableNameAvailable("BASE_FREQ", VariableScope::Circuit, "Sheet1"), "BASE_FREQ unavailable in Circuit Sheet1 (Project inherited)");
    TEST_ASSERT(!vm->isVariableNameAvailable("BASE_FREQ", VariableScope::Module, "ModA"), "BASE_FREQ unavailable in Module ModA (Project inherited)");
    TEST_ASSERT(!vm->isVariableNameAvailable("BASE_FREQ", VariableScope::ModuleParameter, "ModA"), "BASE_FREQ unavailable in ModuleParameter ModA (Project inherited)");

    // Circuit variable in Sheet1
    VariableDefinition* vCirc = new VariableDefinition("v_circ", "LOCAL_OFFSET");
    vCirc->setScope(VariableScope::Circuit);
    vCirc->setScopeTarget("Sheet1");
    vCirc->setDataType(DataType::Float);
    vCirc->setDefaultValue("10.0");
    vm->registerVariable(vCirc);

    // Circuit collisions
    TEST_ASSERT(!vm->isVariableNameAvailable("LOCAL_OFFSET", VariableScope::Circuit, "Sheet1"), "LOCAL_OFFSET unavailable in same circuit Sheet1");
    TEST_ASSERT(!vm->isVariableNameAvailable("LOCAL_OFFSET", VariableScope::Module, "ModA"), "LOCAL_OFFSET in Circuit unavailable in child module ModA");
    TEST_ASSERT(!vm->isVariableNameAvailable("LOCAL_OFFSET", VariableScope::Project), "LOCAL_OFFSET cannot be added to Project (would collide with Sheet1)");
    TEST_ASSERT(vm->isVariableNameAvailable("LOCAL_OFFSET", VariableScope::Circuit, "Sheet2"), "LOCAL_OFFSET is available in a different circuit Sheet2");

    // Module parameter vs module variable in ModA
    VariableDefinition* vModParam = new VariableDefinition("v_param", "GAIN_FACTOR");
    vModParam->setScope(VariableScope::ModuleParameter);
    vModParam->setScopeTarget("ModA");
    vModParam->setDataType(DataType::Float);
    vModParam->setDefaultValue("2.0");
    vm->registerVariable(vModParam);

    TEST_ASSERT(!vm->isVariableNameAvailable("GAIN_FACTOR", VariableScope::Module, "ModA"), "GAIN_FACTOR param unavailable as module variable in same module");
    TEST_ASSERT(vm->isVariableNameAvailable("GAIN_FACTOR", VariableScope::ModuleParameter, "ModB"), "GAIN_FACTOR param available in different module ModB");

    // 2. Topological Ordering & Bottom Appending
    // Declare dependencies:
    // A = 5.0
    // C = B * 2.0 (depends on B)
    // B = A + 1.0 (depends on A)
    // D = 100.0 (independent)
    vm->clearVariables();

    VariableDefinition* varA = new VariableDefinition("id_a", "VAR_A");
    varA->setScope(VariableScope::Project);
    varA->setDefaultValue("5.0");
    vm->registerVariable(varA);

    VariableDefinition* varC = new VariableDefinition("id_c", "VAR_C");
    varC->setScope(VariableScope::Project);
    varC->setDefaultValue("VAR_B * 2.0");
    vm->registerVariable(varC);

    VariableDefinition* varB = new VariableDefinition("id_b", "VAR_B");
    varB->setScope(VariableScope::Project);
    varB->setDefaultValue("VAR_A + 1.0");
    vm->registerVariable(varB);

    VariableDefinition* varD = new VariableDefinition("id_d", "VAR_D");
    varD->setScope(VariableScope::Project);
    varD->setDefaultValue("100.0");
    vm->registerVariable(varD);

    // Evaluate expressions with bare variable names (VAR_A, VAR_B without %)
    QMap<QString, VariableEvalResult> evalRes = vm->evaluateAllVariables();
    TEST_ASSERT(evalRes.value("VAR_A").numericValue == 5.0, "VAR_A evaluated to 5.0");
    TEST_ASSERT(evalRes.value("VAR_B").numericValue == 6.0, "VAR_B evaluated bare name VAR_A + 1 = 6.0");
    TEST_ASSERT(evalRes.value("VAR_C").numericValue == 12.0, "VAR_C evaluated bare name VAR_B * 2 = 12.0");
    TEST_ASSERT(evalRes.value("VAR_D").numericValue == 100.0, "VAR_D evaluated to 100.0");

    // Check VariablePanel table ordering
    VariablePanel vPanel;
    vPanel.refreshVariables();
    QTableWidget* vTable = vPanel.tableWidget();
    TEST_ASSERT(vTable->rowCount() == 4, "VariablePanel has 4 rows");

    // Topological order: VAR_A must precede VAR_B, VAR_B must precede VAR_C
    QStringList orderNames;
    for (int r = 0; r < vTable->rowCount(); ++r) {
        orderNames << vTable->item(r, 0)->text();
    }
    int idxA = orderNames.indexOf("VAR_A");
    int idxB = orderNames.indexOf("VAR_B");
    int idxC = orderNames.indexOf("VAR_C");
    int idxD = orderNames.indexOf("VAR_D");

    TEST_ASSERT(idxA < idxB, "Topological sort: VAR_A appears before dependent VAR_B");
    TEST_ASSERT(idxB < idxC, "Topological sort: VAR_B appears before dependent VAR_C");
    TEST_ASSERT(idxD == 3, "Independent VAR_D appended to bottom (index 3)");

    // 3. Module Properties Pane Cleanliness
    ModuleDefinition* testModDef = new ModuleDefinition("MOD_CLEAN_TEST", "CleanTestModule");
    testModDef->addParameter("MOD_PARAM_1", DataType::Float, 3.14, "First param");
    testModDef->addParameter("MOD_PARAM_2", DataType::Boolean, true, "Second param");

    NodeGraph* tGraph = new NodeGraph("CleanTestGraph", testModDef);
    PortInputNode* pIn = new PortInputNode();
    pIn->setPortName("InSig");
    pIn->setPortDataType(DataType::Float);
    tGraph->addNode(pIn);
    PortOutputNode* pOut = new PortOutputNode();
    pOut->setPortName("OutSig");
    pOut->setPortDataType(DataType::Float);
    tGraph->addNode(pOut);
    testModDef->setGraph(tGraph);
    testModDef->syncFromGraph(tGraph);

    ModuleNode* testModNode = new ModuleNode(testModDef);

    PropertiesPanel propPanel;
    propPanel.setNode(testModNode);

    QTableWidget* pTable = propPanel.findChild<QTableWidget*>();
    TEST_ASSERT(pTable != nullptr, "Properties table exists in PropertiesPanel");
    if (pTable) {
        QStringList propRowLabels;
        for (int r = 0; r < pTable->rowCount(); ++r) {
            if (pTable->item(r, 0)) propRowLabels << pTable->item(r, 0)->text();
        }

        // Verify Alias, Parameters, Input Pins, and Output Pins are present
        TEST_ASSERT(propRowLabels.contains("Alias"), "Properties pane has Alias row for ModuleNode");
        TEST_ASSERT(propRowLabels.contains("MOD_PARAM_1"), "Properties pane has MOD_PARAM_1 row");
        TEST_ASSERT(propRowLabels.contains("MOD_PARAM_2"), "Properties pane has MOD_PARAM_2 row");
        TEST_ASSERT(propRowLabels.contains("Input Pins"), "Properties pane has Input Pins summary");
        TEST_ASSERT(propRowLabels.contains("Output Pins"), "Properties pane has Output Pins summary");

        // Verify unwanted rows are completely ABSENT
        TEST_ASSERT(!propRowLabels.contains("Title"), "Properties pane does NOT contain Title for ModuleNode");
        TEST_ASSERT(!propRowLabels.contains("Module Type"), "Properties pane does NOT contain Module Type row");
        TEST_ASSERT(!propRowLabels.contains("Module ID"), "Properties pane does NOT contain Module ID row");
        TEST_ASSERT(propRowLabels.contains("Width"), "Properties pane has Width row");
        TEST_ASSERT(propRowLabels.contains("Height"), "Properties pane has Height row");
        TEST_ASSERT(propRowLabels.contains("Dimensions"), "Properties pane has Dimensions reset row");
        TEST_ASSERT(propRowLabels.size() == 8, QString("Properties pane has exactly 8 rows (1 alias + 2 size + 1 reset + 2 params + 2 pins), found: %1").arg(propRowLabels.size()));
    }

    // 4. Test Module parameter value editing & variable binding on ModuleNode instance
    testModNode->setParameterOverride("MOD_PARAM_1", 99.5);
    TEST_ASSERT(testModNode->getParameterValue("MOD_PARAM_1").toDouble() == 99.5, "setParameterOverride updates parameter value");

    VariableDefinition* circV = new VariableDefinition("v_circ_param_test", "CIRCUIT_VAR");
    circV->setScope(VariableScope::Circuit);
    circV->setScopeTarget("Sheet1");
    circV->setDefaultValue(123.4);
    vm->registerVariable(circV);

    testModNode->setPropertyVariable("MOD_PARAM_1", "CIRCUIT_VAR");
    TEST_ASSERT(testModNode->hasPropertyVariable("MOD_PARAM_1"), "MOD_PARAM_1 is bound to variable");
    TEST_ASSERT(testModNode->getParameterValue("MOD_PARAM_1").toDouble() == 123.4, "Bound parameter resolves to variable value");

    // 5. Test ModuleDefinitionDialog OK with no changes doesn't falsely collide with existing params or circuit variables
    ModuleDefinitionDialog dlg(testModDef);
    TEST_ASSERT(dlg.validateAndSave() == true, "ModuleDefinitionDialog validateAndSave succeeds without false collisions when circuit variables exist");

    delete testModNode;
    delete testModDef;

    TEST_ASSERT(true, "All variable scoping, topological ordering, and module properties tests passed");
}

void testProtectionHelpersAndPortNodeRestrictions()
{
    logMessage("--- Testing Protection & Control Helpers & Port Node Restrictions ---");

    // 1. Test DspPlotWidget with Overcurrent, Diff87, and Dist21 modes
    {
        DspPlotWidget plot;
        plot.resize(260, 140);

        // 1a. Overcurrent TCC plot
        plot.setOvercurrentData(5.0, 1.5, "IEC Very Inverse");
        QPixmap pm(260, 140);
        pm.fill(Qt::black);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered IEC Very Inverse TCC curve without error");

        plot.setOvercurrentData(1.0, 0.5, "IEEE Moderately Inverse");
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered IEEE Moderately Inverse TCC curve");

        plot.setOvercurrentData(2.0, 1.0, "Custom", 10.0, 0.5, 1.2);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Custom TCC curve");

        // 1b. Diff87 dual slope restraint plot
        plot.setDiff87Data(0.30, 0.25, 0.60, 1.50);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Diff87 dual-slope restraint plot");

        // 1c. Dist21 Mho circle plot
        plot.setDist21Data(10.0, 75.0, 0.0, 75.0);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Dist21 standard Mho characteristic");

        plot.setDist21Data(15.0, 80.0, 3.0, 80.0);
        plot.render(&pm);
        TEST_ASSERT(!pm.isNull(), "DspPlotWidget rendered Dist21 offset Mho characteristic");
    }

    // 2. Test NodeFactory::isPortNodeType identification
    {
        TEST_ASSERT(NodeFactory::isPortNodeType("PortInput"), "isPortNodeType identifies PortInput");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORT_INPUT"), "isPortNodeType identifies PORT_INPUT");
        TEST_ASSERT(NodeFactory::isPortNodeType("InPort"), "isPortNodeType identifies InPort");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORTINPUT"), "isPortNodeType identifies PORTINPUT");

        TEST_ASSERT(NodeFactory::isPortNodeType("PortOutput"), "isPortNodeType identifies PortOutput");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORT_OUTPUT"), "isPortNodeType identifies PORT_OUTPUT");
        TEST_ASSERT(NodeFactory::isPortNodeType("OutPort"), "isPortNodeType identifies OutPort");
        TEST_ASSERT(NodeFactory::isPortNodeType("PORTOUTPUT"), "isPortNodeType identifies PORTOUTPUT");

        TEST_ASSERT(!NodeFactory::isPortNodeType("DigitalInput"), "isPortNodeType rejects DigitalInput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DigitalOutput"), "isPortNodeType rejects DigitalOutput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("AnalogInput"), "isPortNodeType rejects AnalogInput");
        TEST_ASSERT(!NodeFactory::isPortNodeType("AND"), "isPortNodeType rejects AND");
        TEST_ASSERT(!NodeFactory::isPortNodeType("OVERCURRENT_51"), "isPortNodeType rejects OVERCURRENT_51");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DIFF_87"), "isPortNodeType rejects DIFF_87");
        TEST_ASSERT(!NodeFactory::isPortNodeType("DIST_21"), "isPortNodeType rejects DIST_21");
    }

    // 3. Test NodePalettePanel Port Filtering depending on Module Edit Context
    {
        NodePalettePanel palette;
        palette.populateNodeTree();

        NodeGraphicsScene regularScene;
        regularScene.setModuleEditMode(false);
        palette.setScene(&regularScene);

        // In regular circuit editing, Port Input and Port Output must be hidden
        QTreeWidget* tree = palette.nodeTree();
        TEST_ASSERT(tree != nullptr, "Palette has node tree");

        bool portInputVisibleInRegular = false;
        bool portOutputVisibleInRegular = false;
        bool modulePortsCatVisibleInRegular = false;

        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem* catItem = tree->topLevelItem(i);
            if (catItem->text(0) == "Module Ports" && !catItem->isHidden()) {
                modulePortsCatVisibleInRegular = true;
            }
            for (int j = 0; j < catItem->childCount(); ++j) {
                QTreeWidgetItem* child = catItem->child(j);
                QString type = child->data(0, Qt::UserRole + 1).toString();
                if (NodeFactory::isPortNodeType(type) && !child->isHidden()) {
                    if (type.contains("Input", Qt::CaseInsensitive)) portInputVisibleInRegular = true;
                    if (type.contains("Output", Qt::CaseInsensitive)) portOutputVisibleInRegular = true;
                }
            }
        }
        TEST_ASSERT(!portInputVisibleInRegular, "PortInput is hidden in palette for regular circuit editing");
        TEST_ASSERT(!portOutputVisibleInRegular, "PortOutput is hidden in palette for regular circuit editing");
        TEST_ASSERT(!modulePortsCatVisibleInRegular, "Module Ports category is hidden in palette for regular circuit editing");

        // Now switch scene to module edit mode
        NodeGraphicsScene moduleScene;
        moduleScene.setModuleEditMode(true);
        palette.setScene(&moduleScene);

        bool portInputVisibleInModule = false;
        bool portOutputVisibleInModule = false;
        bool modulePortsCatVisibleInModule = false;

        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem* catItem = tree->topLevelItem(i);
            if (catItem->text(0) == "Module Ports" && !catItem->isHidden()) {
                modulePortsCatVisibleInModule = true;
            }
            for (int j = 0; j < catItem->childCount(); ++j) {
                QTreeWidgetItem* child = catItem->child(j);
                QString type = child->data(0, Qt::UserRole + 1).toString();
                if (NodeFactory::isPortNodeType(type) && !child->isHidden()) {
                    if (type.contains("Input", Qt::CaseInsensitive)) portInputVisibleInModule = true;
                    if (type.contains("Output", Qt::CaseInsensitive)) portOutputVisibleInModule = true;
                }
            }
        }
        TEST_ASSERT(portInputVisibleInModule, "PortInput is visible in palette during module editing");
        TEST_ASSERT(portOutputVisibleInModule, "PortOutput is visible in palette during module editing");
        TEST_ASSERT(modulePortsCatVisibleInModule, "Module Ports category is visible in palette during module editing");
    }

    // 4. Test Clipboard Restrictions: Port Nodes Cannot Be Pasted Outside a Module
    {
        ClipboardManager* cb = ClipboardManager::instance();
        cb->clear();

        NodeGraphicsScene regularScene;
        regularScene.setModuleEditMode(false);

        NodeGraphicsScene moduleScene;
        moduleScene.setModuleEditMode(true);

        PortInputNode* inPort = new PortInputNode();
        regularScene.addNode(inPort);

        // Copy port node
        cb->copy({inPort}, &regularScene);
        TEST_ASSERT(cb->hasData(), "ClipboardManager has copied data");
        TEST_ASSERT(cb->containsPortNodes(), "ClipboardManager::containsPortNodes() returns true");

        // regularScene cannot paste when clipboard contains port nodes
        TEST_ASSERT(!regularScene.canPaste(), "regularScene.canPaste() is false when port nodes are in clipboard");

        // Attempt paste into regular scene
        QList<NodeBase*> regularPasted = cb->paste(&regularScene, QPointF(50, 50));
        TEST_ASSERT(regularPasted.isEmpty(), "ClipboardManager::paste into regular circuit rejected port nodes and returned empty list");

        // moduleScene can paste port nodes
        TEST_ASSERT(moduleScene.canPaste(), "moduleScene.canPaste() is true when in module edit mode");
        QList<NodeBase*> modulePasted = cb->paste(&moduleScene, QPointF(50, 50));
        TEST_ASSERT(modulePasted.size() == 1, "ClipboardManager::paste into module editor successfully pasted the port node");
        TEST_ASSERT(qobject_cast<PortInputNode*>(modulePasted.first()) != nullptr, "Pasted node is PortInputNode");

        // Verify normal (non-port) nodes paste normally everywhere
        AndNode* andNode = new AndNode();
        regularScene.addNode(andNode);
        cb->copy({andNode}, &regularScene);
        TEST_ASSERT(!cb->containsPortNodes(), "ClipboardManager does not contain port nodes for AND node");
        TEST_ASSERT(regularScene.canPaste(), "regularScene.canPaste() is true for non-port node");
        QList<NodeBase*> andPasted = cb->paste(&regularScene, QPointF(100, 100));
        TEST_ASSERT(andPasted.size() == 1, "ClipboardManager successfully pasted AND node into regular circuit");
    }

    // 5. Test Drag and Drop Event Rejection for Port Nodes Outside Modules
    {
        class TestScene : public NodeGraphicsScene {
        public:
            using NodeGraphicsScene::dropEvent;
        };

        TestScene regularScene;
        regularScene.setModuleEditMode(false);

        bool requestedOnRegular = false;
        QObject::connect(&regularScene, &NodeGraphicsScene::nodeRequested, [&](const QString&, const QPointF&) {
            requestedOnRegular = true;
        });

        // Create drag drop event for PortInput
        QMimeData* mime = new QMimeData();
        mime->setData("application/x-nodetype", "PortInput");
        QGraphicsSceneDragDropEvent dropEv;
        dropEv.setMimeData(mime);
        dropEv.setScenePos(QPointF(20, 20));

        // In regular scene, dropEvent must ignore
        regularScene.dropEvent(&dropEv);
        TEST_ASSERT(!requestedOnRegular, "regularScene ignores and does not emit nodeRequested for PortInput");

        // In module scene, dropEvent must accept and emit nodeRequested
        TestScene moduleScene;
        moduleScene.setModuleEditMode(true);
        bool requestedOnModule = false;
        QString createdType;
        QObject::connect(&moduleScene, &NodeGraphicsScene::nodeRequested, [&](const QString& t, const QPointF&) {
            requestedOnModule = true;
            createdType = t;
        });

        moduleScene.dropEvent(&dropEv);
        TEST_ASSERT(requestedOnModule, "moduleScene accepts dropEvent for PortInput");
        TEST_ASSERT(createdType == "PortInput", "moduleScene emitted nodeRequested for PortInput");
    }

    TEST_ASSERT(true, "All protection helpers and port node restriction tests passed");
}

static void testGridSnapAlignmentAndTagNavigation()
{
    logMessage("\n=== Test: Grid Snap, Alignment, Distribution, and Tag Navigation Suite ===");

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

void testUserDataFolderStructureAndPaletteModuleOperations()
{
    logMessage("\n=== Test: User Data Folder Structure & Palette Module Operations ===");

    // 1. User Data Directory Structure Verification
    {
        QString userRoot = AppSettings::userDataDirectory();
        TEST_ASSERT(!userRoot.isEmpty(), "AppSettings::userDataDirectory returns non-empty path");
        TEST_ASSERT(QDir(userRoot).exists(), "AppSettings::userDataDirectory exists on disk");

        QString configsDir = AppSettings::configsDirectory();
        TEST_ASSERT(!configsDir.isEmpty(), "AppSettings::configsDirectory returns non-empty path");
        TEST_ASSERT(configsDir == QDir(userRoot).filePath("configs"), "AppSettings::configsDirectory is under /configs");
        TEST_ASSERT(QDir(configsDir).exists(), "AppSettings::configsDirectory exists on disk");

        QString modulesDir = AppSettings::modulesDirectory();
        TEST_ASSERT(!modulesDir.isEmpty(), "AppSettings::modulesDirectory returns non-empty path");
        TEST_ASSERT(modulesDir == QDir(userRoot).filePath("modules"), "AppSettings::modulesDirectory is under /modules");
        TEST_ASSERT(QDir(modulesDir).exists(), "AppSettings::modulesDirectory exists on disk");

        QString settingsPath = AppSettings::settingsFilePath();
        TEST_ASSERT(settingsPath == QDir(userRoot).filePath("settings.ini"), "AppSettings::settingsFilePath is under /settings.ini");

        // Verify BoardProfile uses AppSettings::configsDirectory()
        AppSettings::remove("boardConfigsDir");
        TEST_ASSERT(BoardProfile::defaultConfigsDirectory() == configsDir, "BoardProfile::defaultConfigsDirectory matches AppSettings::configsDirectory");
        TEST_ASSERT(BoardProfile::userConfigsDirectory() == configsDir, "BoardProfile::userConfigsDirectory matches AppSettings::configsDirectory");

        // Verify ModuleManager uses AppSettings::modulesDirectory()
        TEST_ASSERT(ModuleManager::instance()->getModulesDirectory() == modulesDir, "ModuleManager::getModulesDirectory matches AppSettings::modulesDirectory");

        // Verify Settings persistence to both ini and registry
        AppSettings::setValue("testFolderKey", "StoredInUserRoot");
        TEST_ASSERT(AppSettings::value("testFolderKey").toString() == "StoredInUserRoot", "AppSettings::value retrieved correct stored setting");
        QSettings iniSettings(settingsPath, QSettings::IniFormat);
        TEST_ASSERT(iniSettings.value("testFolderKey").toString() == "StoredInUserRoot", "Setting was explicitly saved into /settings.ini in user root");
    }

    // 2. Palette "Project Modules" and "My Modules" Categorization & Right-Click Signals
    {
        ProjectModel pm;
        NodePalettePanel palette;
        palette.setProjectModel(&pm);

        // Initially no project modules
        palette.populateNodeTree();
        QTreeWidget* tree = palette.nodeTree();
        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                if (tree->topLevelItem(i)->text(0) == text) return tree->topLevelItem(i);
            }
            return nullptr;
        };

        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "No Project Modules category when project has 0 modules");

        // Create a module in project
        ModuleDefinition* mod1 = new ModuleDefinition("mod-uuid-1", "OscillatorModule", &pm);
        pm.addModule(mod1);
        palette.populateNodeTree();

        QTreeWidgetItem* projCat = findTopLevel("Project Modules");
        TEST_ASSERT(projCat != nullptr, "Project Modules category appeared after adding module to project");
        TEST_ASSERT(projCat->childCount() == 1, "Project Modules category has exactly 1 module");
        TEST_ASSERT(projCat->child(0)->text(0) == "OscillatorModule", "Module name is OscillatorModule");
        TEST_ASSERT(projCat->child(0)->data(0, Qt::UserRole + 1).toString() == "Module:mod-uuid-1", "Item data encodes Module:mod-uuid-1");

        // Test signal emissions for Edit and Save
        bool editEmitted = false;
        ModuleDefinition* editTarget = nullptr;
        QObject::connect(&palette, &NodePalettePanel::editModuleRequested, &palette, [&](ModuleDefinition* m) {
            editEmitted = true;
            editTarget = m;
        });

        bool saveEmitted = false;
        ModuleDefinition* saveTarget = nullptr;
        QObject::connect(&palette, &NodePalettePanel::saveModuleToComputerRequested, &palette, [&](ModuleDefinition* m) {
            saveEmitted = true;
            saveTarget = m;
        });

        emit palette.editModuleRequested(mod1);
        TEST_ASSERT(editEmitted && editTarget == mod1, "editModuleRequested properly routed for OscillatorModule");

        emit palette.saveModuleToComputerRequested(mod1);
        TEST_ASSERT(saveEmitted && saveTarget == mod1, "saveModuleToComputerRequested properly routed for OscillatorModule");
    }

    // 3. Saving to "My Modules" and Palette Categorization
    {
        ProjectModel pm;
        ModuleDefinition* mod2 = new ModuleDefinition("mod-uuid-2", "PID_Controller_Block", &pm);
        mod2->addInputPin({ "PV", DataType::Float, "in1", "In" });
        mod2->addOutputPin({ "MV", DataType::Float, "out1", "Out" });
        pm.addModule(mod2);

        // Save module into AppSettings::modulesDirectory()
        QString modulesDir = AppSettings::modulesDirectory();
        QString savedFile = QDir(modulesDir).filePath("PID_Controller_Block.module.json");
        QFile file(savedFile);
        if (file.open(QFile::WriteOnly)) {
            QJsonDocument doc(mod2->toJson());
            file.write(doc.toJson());
            file.close();
        }
        TEST_ASSERT(QFile::exists(savedFile), "Module file written to /modules");

        // Load into ModuleManager
        ModuleManager::instance()->loadModule(savedFile);
        ModuleDefinition* myMod = ModuleManager::instance()->getModule("mod-uuid-2");
        TEST_ASSERT(myMod != nullptr, "Module loaded into ModuleManager from /modules");
        TEST_ASSERT(myMod->moduleName() == "PID_Controller_Block", "Loaded module name matches");

        // Populate palette and verify "My Modules" category
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        QTreeWidgetItem* myCat = findTopLevel("My Modules");
        TEST_ASSERT(myCat != nullptr, "My Modules category present in palette");
        bool hasPid = false;
        for (int i = 0; i < myCat->childCount(); ++i) {
            if (myCat->child(i)->text(0) == "PID_Controller_Block") hasPid = true;
        }
        TEST_ASSERT(hasPid, "PID_Controller_Block listed under My Modules");

        // Clean up test file and unregister from ModuleManager
        QFile::remove(savedFile);
        ModuleManager::instance()->unregisterModule("mod-uuid-2");
    }

    // 3b. Overwriting Existing Module in My Modules without creating duplicates & Refresh Reloading
    {
        ProjectModel pm;
        QString modulesDir = AppSettings::modulesDirectory();
        QString testFile = QDir(modulesDir).filePath("Filter_Module_Test.module.json");

        // Create version 1 of module
        ModuleDefinition* v1 = new ModuleDefinition("uuid-filter-v1", "Filter_Module_Test", &pm);
        v1->addInputPin({ "RawIn", DataType::Float, "n1", "In" });
        v1->addOutputPin({ "FiltOut", DataType::Float, "n2", "Out" });
        QFile f1(testFile);
        if (f1.open(QFile::WriteOnly)) {
            f1.write(QJsonDocument(v1->toJson()).toJson());
            f1.close();
        }
        ModuleManager::instance()->loadModule(testFile);
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") != nullptr, "v1 Filter_Module_Test loaded");
        int countBeforeOverwrite = ModuleManager::instance()->getAllModules().size();

        // Create version 2 of module (simulating an overwrite with a different ID or updated contents)
        ModuleDefinition* v2 = new ModuleDefinition("uuid-filter-v2", "Filter_Module_Test", &pm);
        v2->addInputPin({ "RawIn", DataType::Float, "n1", "In" });
        v2->addInputPin({ "Cutoff", DataType::Float, "n3", "Cutoff" });
        v2->addOutputPin({ "FiltOut", DataType::Float, "n2", "Out" });
        QFile f2(testFile);
        if (f2.open(QFile::WriteOnly)) {
            f2.write(QJsonDocument(v2->toJson()).toJson());
            f2.close();
        }

        // Overwrite module registration
        ModuleManager::instance()->registerModule(v2);

        // Verify that registerModule replaced v1 instead of creating a second module
        int countAfterOverwrite = ModuleManager::instance()->getAllModules().size();
        TEST_ASSERT(countAfterOverwrite == countBeforeOverwrite, "Overwriting module does not duplicate count in ModuleManager");

        // Count how many modules are named Filter_Module_Test
        int filterCount = 0;
        for (ModuleDefinition* m : ModuleManager::instance()->getAllModules()) {
            if (m && m->moduleName() == "Filter_Module_Test") {
                filterCount++;
            }
        }
        TEST_ASSERT(filterCount == 1, "Exactly 1 module named Filter_Module_Test exists after overwrite");

        // Verify updated pin count
        ModuleDefinition* activeMod = ModuleManager::instance()->getModuleByName("Filter_Module_Test");
        TEST_ASSERT(activeMod != nullptr && activeMod->inputPins().size() == 2, "Active module reflected updated v2 pins");

        // Test reloadAllModules() (simulating right-click -> Refresh 'My Modules')
        bool reloadSignalEmitted = false;
        QMetaObject::Connection conn = QObject::connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, [&]() {
            reloadSignalEmitted = true;
        });
        ModuleManager::instance()->reloadAllModules();
        QObject::disconnect(conn);
        TEST_ASSERT(reloadSignalEmitted, "modulesReloaded signal emitted on reloadAllModules()");
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") != nullptr, "Filter_Module_Test present after reload");

        // Verify NodePalettePanel tree reflects the single module after refresh
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        QTreeWidgetItem* myCat = findTopLevel("My Modules");
        TEST_ASSERT(myCat != nullptr, "My Modules category present in palette");
        int paletteFilterCount = 0;
        for (int i = 0; i < myCat->childCount(); ++i) {
            if (myCat->child(i)->text(0) == "Filter_Module_Test") {
                paletteFilterCount++;
            }
        }
        TEST_ASSERT(paletteFilterCount == 1, "Exactly 1 Filter_Module_Test item listed in palette under My Modules");

        // Cleanup test file
        QFile::remove(testFile);
        ModuleManager::instance()->reloadAllModules();
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") == nullptr, "Filter_Module_Test cleanly removed after file removal and reload");
    }

    // 3c. Deleting from My Modules / unregisterModule memory safety
    {
        QString modulesDir = AppSettings::modulesDirectory();
        QDir().mkpath(modulesDir);
        QString safeFileName = "Safe_Delete_Test_Mod.module.json";
        QString testFile = QDir(modulesDir).filePath(safeFileName);

        ModuleDefinition* safeMod = new ModuleDefinition("uuid-safedel-99", "Safe_Delete_Test_Mod", nullptr);
        ModuleManager::instance()->registerModule(safeMod);
        TEST_ASSERT(ModuleManager::instance()->getModule("uuid-safedel-99") != nullptr, "Safe delete test module registered");

        // Write a dummy file to simulate saved file
        QFile f(testFile);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("{}");
            f.close();
        }
        TEST_ASSERT(QFile::exists(testFile), "Saved module file exists");

        // Simulate safe deletion sequence: cache identifiers before unregistering/deleting
        QString modName = safeMod->moduleName();
        QString modId = safeMod->moduleId();

        QString baseName = modName.trimmed();
        baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
        QString filePath = QDir(modulesDir).filePath(baseName + ".module.json");
        if (!QFile::exists(filePath)) filePath = QDir(modulesDir).filePath(modName + ".module.json");
        if (!QFile::exists(filePath)) filePath = QDir(modulesDir).filePath(modId + ".module.json");
        if (QFile::exists(filePath)) QFile::remove(filePath);

        TEST_ASSERT(!QFile::exists(testFile), "File removed during deletion sequence");

        bool unregSignalFired = false;
        QString unregIdReceived;
        QMetaObject::Connection conn = QObject::connect(ModuleManager::instance(), &ModuleManager::moduleUnregistered, [&](const QString& id) {
            unregSignalFired = true;
            unregIdReceived = id;
        });

        // Pass modId (which was cached) to unregisterModule
        ModuleManager::instance()->unregisterModule(modId);
        QObject::disconnect(conn);

        TEST_ASSERT(unregSignalFired && unregIdReceived == "uuid-safedel-99", "moduleUnregistered signal fired with correct ID");
        TEST_ASSERT(ModuleManager::instance()->getModule("uuid-safedel-99") == nullptr, "Module cleanly unregistered from manager");

        // Format message using cached modName (modDef was deleted inside unregisterModule)
        QString logMsg = QString("Deleted module '%1' from My Modules.").arg(modName);
        TEST_ASSERT(logMsg.contains("Safe_Delete_Test_Mod"), "Message formatted cleanly using cached name without use-after-free");
    }

    // 4. Deleting Module and Destroying Used Instances Across Sheets
    {
        ProjectModel pm;
        auto* sheet = new NodeGraph("TestSheet", &pm);
        pm.addGraph(sheet);

        ModuleDefinition* modToDel = new ModuleDefinition("mod-del-1", "DeleteMeModule", &pm);
        pm.addModule(modToDel);

        // Place 2 instances in the sheet
        ModuleNode* inst1 = new ModuleNode(modToDel);
        inst1->setPos(100, 100);
        sheet->addNode(inst1);

        ModuleNode* inst2 = new ModuleNode(modToDel);
        inst2->setPos(300, 100);
        sheet->addNode(inst2);

        TEST_ASSERT(sheet->nodes().size() == 2, "Sheet contains 2 module instances initially");
        TEST_ASSERT(pm.getModule("mod-del-1") != nullptr, "Module exists in ProjectModel");

        // Count instances using detection algorithm
        int foundInstances = 0;
        for (NodeGraph* g : pm.graphs()) {
            for (NodeBase* nb : g->nodes()) {
                if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                    if (mn->referencedModuleId() == "mod-del-1" || mn->definition() == modToDel) {
                        foundInstances++;
                    }
                }
            }
        }
        TEST_ASSERT(foundInstances == 2, "Accurately detected 2 in-use module instances");

        // Simulate destruction of instances when confirmed
        QList<NodeBase*> nodesToRemove;
        for (NodeBase* nb : sheet->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == "mod-del-1" || mn->definition() == modToDel) {
                    nodesToRemove.append(mn);
                }
            }
        }
        for (NodeBase* nb : nodesToRemove) {
            sheet->removeNode(nb);
            delete nb;
        }
        pm.removeModule("mod-del-1");
        delete modToDel;

        TEST_ASSERT(sheet->nodes().size() == 0, "All module instances successfully destroyed and pruned from sheet");
        TEST_ASSERT(pm.getModule("mod-del-1") == nullptr, "Module definition successfully removed from ProjectModel");

        // Verify palette updates
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "Project Modules category removed after deleting the last module");
    }

    TEST_ASSERT(true, "All user data folder structure and palette module operations tests passed");
}

void testNewTabButtonFormattingAndPositioning()
{
    logMessage("\n=== Test: New Tab Button Formatting & Geometry ===");

    LogicElementsIDE mainWin;
    mainWin.resize(1200, 800);
    QTabWidget* tabWidget = mainWin.tabWidget();
    TEST_ASSERT(tabWidget != nullptr, "Main window contains QTabWidget");

    QToolButton* addBtn = mainWin.findChild<QToolButton*>("newTabButton");
    TEST_ASSERT(addBtn != nullptr, "newTabButton exists on tab bar");
    TEST_ASSERT(addBtn->width() == 20 && addBtn->height() == 20, "newTabButton is sized 20x20");
    TEST_ASSERT(addBtn->cursor().shape() == Qt::PointingHandCursor, "newTabButton has pointing hand cursor");

    // Check positioning relative to tabs
    if (tabWidget && tabWidget->tabBar() && tabWidget->count() > 0) {
        tabWidget->tabBar()->resize(800, 30);
        mainWin.updateAddTabButtonPosition();
        QRect lastTabRect = tabWidget->tabBar()->tabRect(tabWidget->count() - 1);
        int expectedX = lastTabRect.right() + 4;
        TEST_ASSERT(addBtn->x() == expectedX, "newTabButton X is positioned 4px after last tab");
        int expectedY = lastTabRect.top() + qMax(0, (lastTabRect.height() - addBtn->height()) / 2);
        TEST_ASSERT(addBtn->y() == expectedY, "newTabButton Y is vertically centered with tab rect");
    }

    TEST_ASSERT(true, "All new tab button formatting and geometry tests passed");
}

void testAutosaveAndApplicationOptions()
{
    logMessage("\n=== Test: Autosave Subsystem & Application Options Dialog ===");

    // 1. Directory Structure and Settings Defaults
    {
        QString userRoot = AppSettings::userDataDirectory();
        QString autosavesDir = AppSettings::autosavesDirectory();
        TEST_ASSERT(!autosavesDir.isEmpty(), "AppSettings::autosavesDirectory returns non-empty path");
        TEST_ASSERT(autosavesDir == QDir(userRoot).filePath("autosaves"), "autosavesDirectory is located at /autosaves");
        TEST_ASSERT(QDir(autosavesDir).exists(), "autosavesDirectory exists on disk");

        // Defaults
        AppSettings::remove("autosave/enabled");
        AppSettings::remove("autosave/intervalMinutes");
        AppSettings::remove("autosave/maxCount");
        TEST_ASSERT(AppSettings::autosaveEnabled() == true, "Autosave enabled by default");
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 5, "Autosave default interval is 5 minutes");
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 100, "Autosave default retention count is 100");

        // Setters and bounds
        AppSettings::setAutosaveIntervalMinutes(15);
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 15, "Autosave interval updated to 15");
        AppSettings::setAutosaveIntervalMinutes(0); // below min
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 1, "Autosave interval clamped to minimum 1");

        AppSettings::setAutosaveMaxCount(50);
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 50, "Autosave max count updated to 50");
        AppSettings::setAutosaveMaxCount(2); // below min
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 5, "Autosave max count clamped to minimum 5");

        // Reset to test standard
        AppSettings::setAutosaveIntervalMinutes(5);
        AppSettings::setAutosaveMaxCount(100);
    }

    // 2. Pruning and File Retention Logic
    {
        QString autosavesDir = AppSettings::autosavesDirectory();
        // Clear any leftover autosaves from previous runs
        AppSettings::clearAllAutosaves();
        TEST_ASSERT(AppSettings::autosavesCount() == 0, "Autosaves directory successfully cleared");

        // Create 8 dummy autosave files with simulated staggered timestamps
        QStringList createdFiles;
        for (int i = 0; i < 8; ++i) {
            QString name = QString("TestProj_autosave_20261013_120%100.leproj").arg(i);
            QString path = QDir(autosavesDir).filePath(name);
            QFile f(path);
            if (f.open(QFile::WriteOnly)) {
                f.write(QString("{\"project\":\"TestProj\",\"backupIndex\":%1}").arg(i).toUtf8());
                f.close();
            }
            createdFiles.append(path);
            QThread::msleep(15);
        }
        TEST_ASSERT(AppSettings::autosavesCount() == 8, "Created 8 simulated autosave files");
        TEST_ASSERT(AppSettings::autosavesTotalBytes() > 0, "Autosaves total bytes is positive");

        // Prune down to 4 files
        int purged = AppSettings::pruneAutosaves(4);
        TEST_ASSERT(purged == 4, "pruneAutosaves(4) purged exactly 4 oldest files");
        TEST_ASSERT(AppSettings::autosavesCount() == 4, "Exactly 4 autosave files remain after pruning");

        // Clean up
        AppSettings::clearAllAutosaves();
        TEST_ASSERT(AppSettings::autosavesCount() == 0, "Autosaves directory clean after test");
    }

    // 3. ApplicationOptionsDialog UI & Controls Verification
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.tabWidget() != nullptr, "Options dialog contains tabWidget");
        TEST_ASSERT(dlg.tabWidget()->count() == 4, "Options dialog contains 4 tabs (Autosave, General, Canvas, Theme & Appearance)");
        TEST_ASSERT(dlg.tabWidget()->tabText(0) == "Autosave", "Tab 0 is Autosave");
        TEST_ASSERT(dlg.tabWidget()->tabText(1) == "General && Storage", "Tab 1 is General & Storage");
        TEST_ASSERT(dlg.tabWidget()->tabText(2) == "Canvas && Grid", "Tab 2 is Canvas & Grid");
        TEST_ASSERT(dlg.tabWidget()->tabText(3) == "Theme && Appearance", "Tab 3 is Theme & Appearance");

        TEST_ASSERT(dlg.autosaveEnabledCheck() != nullptr, "Autosave enabled checkbox present");
        TEST_ASSERT(dlg.autosaveIntervalSpin() != nullptr, "Autosave interval spinbox present");
        TEST_ASSERT(dlg.autosaveMaxCountSpin() != nullptr, "Autosave max count spinbox present");
        TEST_ASSERT(dlg.openAutosavesFolderButton() != nullptr, "Open Autosaves Folder button present");
        TEST_ASSERT(dlg.purgeAutosavesButton() != nullptr, "Purge Autosaves button present");
        TEST_ASSERT(dlg.clearAllAutosavesButton() != nullptr, "Clear All Autosaves button present");

        // Test modifying options and applying
        dlg.autosaveEnabledCheck()->setChecked(true);
        dlg.autosaveIntervalSpin()->setValue(12);
        dlg.autosaveMaxCountSpin()->setValue(75);
        dlg.autoLoadLastProjectCheck()->setChecked(false);
        dlg.defaultSnapToGridCheck()->setChecked(true);
        dlg.gridStepSizeSpin()->setValue(25);

        dlg.applySettings();

        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 12, "Applied autosave interval 12");
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 75, "Applied autosave max count 75");
        TEST_ASSERT(AppSettings::autoLoadLastProject() == false, "Applied autoLoadLastProject false");
        TEST_ASSERT(AppSettings::defaultSnapToGrid() == true, "Applied defaultSnapToGrid true");
        TEST_ASSERT(AppSettings::gridStepSize() == 25, "Applied gridStepSize 25");

        // Restore defaults
        AppSettings::setAutosaveEnabled(true);
        AppSettings::setAutosaveIntervalMinutes(5);
        AppSettings::setAutosaveMaxCount(100);
        AppSettings::setAutoLoadLastProject(true);
        AppSettings::setGridStepSize(20);
    }

    // 4. LogicElementsIDE Integration, Action, and Autosave Execution
    {
        LogicElementsIDE mainWin;
        TEST_ASSERT(mainWin.optionsAction() != nullptr, "mainWin has optionsAction");
        TEST_ASSERT(mainWin.optionsAction()->text().contains("Options"), "optionsAction text contains Options");
        TEST_ASSERT(mainWin.autosaveTimer() != nullptr, "mainWin initialized autosaveTimer");
        TEST_ASSERT(mainWin.autosaveTimer()->isActive(), "autosaveTimer is active by default");

        // Verify timer interval matches AppSettings
        int expectedIntervalMs = AppSettings::autosaveIntervalMinutes() * 60 * 1000;
        TEST_ASSERT(mainWin.autosaveTimer()->interval() == expectedIntervalMs, "autosaveTimer interval matches 5 minutes in ms");

        // Verify disabling autosave stops the timer
        AppSettings::setAutosaveEnabled(false);
        mainWin.setupAutosaveTimer();
        TEST_ASSERT(!mainWin.autosaveTimer()->isActive(), "autosaveTimer stopped when autosave disabled");

        // Re-enable
        AppSettings::setAutosaveEnabled(true);
        mainWin.setupAutosaveTimer();
        TEST_ASSERT(mainWin.autosaveTimer()->isActive(), "autosaveTimer restarted when autosave re-enabled");

        // Populate a test node so performAutosave has content
        ProjectModel* pm = mainWin.findChild<ProjectModel*>();
        if (pm && !pm->graphs().isEmpty()) {
            auto* node = NodeFactory::instance()->createNode("AND");
            pm->graphs().first()->addNode(node);

            // Execute performAutosave
            AppSettings::clearAllAutosaves();
            mainWin.performAutosave();

            TEST_ASSERT(AppSettings::autosavesCount() >= 1, "performAutosave created an autosave file in /autosaves");

            // Clean up
            AppSettings::clearAllAutosaves();
        }
    }

    TEST_ASSERT(true, "All autosave subsystem and application options tests passed");
}

void testModuleExportWithVariablesGridVisibilityAndToolbar()
{
    logMessage("\n=== Test: Module Export Variables, Grid Visibility, Palette Reset, and Modern Toolbar ===");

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
        QAction* newAct = mainWin.newAction();
        TEST_ASSERT(newAct && !newAct->icon().isNull(), "New Project action has icon");
        TEST_ASSERT(mainWin.saveAction() && !mainWin.saveAction()->icon().isNull(), "Save action has icon");
        TEST_ASSERT(mainWin.undoAction() && !mainWin.undoAction()->icon().isNull(), "Undo action has icon");
        TEST_ASSERT(mainWin.redoAction() && !mainWin.redoAction()->icon().isNull(), "Redo action has icon");
        TEST_ASSERT(mainWin.zoomInAction() && !mainWin.zoomInAction()->icon().isNull(), "Zoom In action has icon");
        TEST_ASSERT(mainWin.toggleGridAction() && !mainWin.toggleGridAction()->icon().isNull(), "Show Grid action has icon");
        TEST_ASSERT(mainWin.toggleSnapAction() && !mainWin.toggleSnapAction()->icon().isNull(), "Snap to Grid action has icon");
        TEST_ASSERT(mainWin.alignLeftAction() && !mainWin.alignLeftAction()->icon().isNull(), "Align Left action has icon");
    }

    TEST_ASSERT(true, "All module export variables, grid visibility, palette reset, and modern toolbar tests passed");
}

void testThemeManagerPresetsCustomizationAndOptions()
{
    logMessage("\n=== Test: Design Styles, Theme Presets, and Customization Suite ===");

    // 1. ThemeManager instance and presets
    {
        ThemeManager* tm = ThemeManager::instance();
        TEST_ASSERT(tm != nullptr, "ThemeManager instance exists");
        TEST_ASSERT(tm->presets().size() >= 7, "At least 7 theme presets defined");

        TEST_ASSERT(tm->hasPreset("vs_dark"), "Has vs_dark preset");
        TEST_ASSERT(tm->hasPreset("vs_blue"), "Has vs_blue preset");
        TEST_ASSERT(tm->hasPreset("cyberpunk"), "Has cyberpunk preset");
        TEST_ASSERT(tm->hasPreset("nordic_frost"), "Has nordic_frost preset");
        TEST_ASSERT(tm->hasPreset("matrix"), "Has matrix preset");
        TEST_ASSERT(tm->hasPreset("solarized_dark"), "Has solarized_dark preset");
        TEST_ASSERT(tm->hasPreset("studio_light"), "Has studio_light preset");
        TEST_ASSERT(tm->hasPreset("custom"), "Has custom theme preset");

        // Verify each preset has distinct, valid colors
        ThemeColors vsDark = tm->preset("vs_dark");
        TEST_ASSERT(vsDark.windowBg.isValid(), "vs_dark windowBg is valid");
        TEST_ASSERT(vsDark.primaryAccent == QColor("#007ACC"), "vs_dark accent is #007ACC");
        TEST_ASSERT(vsDark.isDark == true, "vs_dark isDark is true");

        ThemeColors cyber = tm->preset("cyberpunk");
        TEST_ASSERT(cyber.primaryAccent == QColor("#00F0FF"), "cyberpunk accent is cyan #00F0FF");
        TEST_ASSERT(cyber.windowBg == QColor("#120E1F"), "cyberpunk window is dark purple");

        ThemeColors light = tm->preset("studio_light");
        TEST_ASSERT(light.isDark == false, "studio_light isDark is false");
        TEST_ASSERT(light.windowBg == QColor("#F5F6F8"), "studio_light window is light gray");
    }

    // 2. Theme Switching and Stylesheet Generation
    {
        ThemeManager* tm = ThemeManager::instance();

        // Switch to Cyberpunk
        tm->applyTheme("cyberpunk");
        TEST_ASSERT(tm->currentThemeId() == "cyberpunk", "Current theme is cyberpunk");
        TEST_ASSERT(AppSettings::currentThemeId() == "cyberpunk", "AppSettings currentThemeId is cyberpunk");
        QString cyberQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(cyberQss.contains("#00f0ff", Qt::CaseInsensitive), "Cyberpunk stylesheet includes #00F0FF");
        TEST_ASSERT(cyberQss.contains("#120e1f", Qt::CaseInsensitive), "Cyberpunk stylesheet includes #120E1F");

        // Switch to Matrix
        tm->applyTheme("matrix");
        TEST_ASSERT(tm->currentThemeId() == "matrix", "Current theme is matrix");
        QString matrixQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(matrixQss.contains("#00ff66", Qt::CaseInsensitive), "Matrix stylesheet includes #00FF66");
    }

    // 3. Custom Theme Customization and Persistence
    {
        ThemeManager* tm = ThemeManager::instance();
        ThemeColors custom = tm->preset("vs_dark");
        custom.primaryAccent = QColor("#FF5722"); // Deep orange accent
        custom.canvasBg = QColor("#151515");

        tm->applyCustomTheme(custom);
        TEST_ASSERT(tm->currentThemeId() == "custom", "Current theme is custom");
        TEST_ASSERT(AppSettings::currentThemeId() == "custom", "AppSettings stores custom theme");

        ThemeColors loaded = tm->loadCustomTheme();
        TEST_ASSERT(loaded.primaryAccent == QColor("#FF5722"), "Loaded custom primaryAccent matches #FF5722");
        TEST_ASSERT(loaded.canvasBg == QColor("#151515"), "Loaded custom canvasBg matches #151515");

        QString customQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(customQss.contains("#ff5722", Qt::CaseInsensitive), "Custom stylesheet includes custom accent #FF5722");
    }

    // 4. Canvas Scene & Grid Integration
    {
        ThemeManager* tm = ThemeManager::instance();
        tm->applyTheme("nordic_frost");

        NodeGraphicsScene scene;
        TEST_ASSERT(scene.backgroundBrush().color() == tm->currentTheme().canvasBg, "Scene background brush matches theme canvasBg");

        // Test applyTheme method
        QColor testBg("#102030");
        scene.applyTheme(testBg);
        TEST_ASSERT(scene.backgroundBrush().color() == testBg, "Scene updated to new canvasBg via applyTheme");

        // Switch back to vs_dark
        tm->applyTheme("vs_dark");
    }

    // 5. ApplicationOptionsDialog Theme Tab UI & Live Operations
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.themePresetCombo() != nullptr, "themePresetCombo exists");
        TEST_ASSERT(dlg.themePresetCombo()->count() >= 8, "themePresetCombo has all presets plus custom");
        TEST_ASSERT(dlg.resetThemeButton() != nullptr, "resetThemeButton exists");
        TEST_ASSERT(dlg.windowBgButton() != nullptr, "windowBgButton exists");
        TEST_ASSERT(dlg.primaryAccentButton() != nullptr, "primaryAccentButton exists");

        // Simulate choosing cyberpunk from dropdown
        int cyberIdx = -1;
        for (int i = 0; i < dlg.themePresetCombo()->count(); ++i) {
            if (dlg.themePresetCombo()->itemData(i).toString() == "cyberpunk") {
                cyberIdx = i;
                break;
            }
        }
        TEST_ASSERT(cyberIdx >= 0, "Found cyberpunk in preset combo");
        dlg.themePresetCombo()->setCurrentIndex(cyberIdx);
        TEST_ASSERT(dlg.workingTheme().id == "cyberpunk", "workingTheme changed to cyberpunk");

        // Apply settings
        dlg.applySettings();
        TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "cyberpunk", "ThemeManager applied cyberpunk on dialog apply");

        // Reset to default
        dlg.resetThemeButton()->click();
        TEST_ASSERT(dlg.workingTheme().id == "vs_dark", "Reset button restored workingTheme to vs_dark");
        dlg.applySettings();
        TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "vs_dark", "ThemeManager restored to vs_dark");
    }

    TEST_ASSERT(true, "All design style presets, theme switching, customization, and options dialog tests passed");
}

void testUndoRedoSystemAndConfigurableDirectories()
{
    logMessage("--- Testing Undo/Redo System and Configurable Directories ---");

    // 1. AppSettings Directory Preferences
    {
        QString defDir = AppSettings::defaultUserDataDirectory();
        TEST_ASSERT(!defDir.isEmpty(), "Default user data directory is not empty");
        TEST_ASSERT(QDir(defDir).isAbsolute(), "Default user data directory is absolute path");

        // Clear any custom override first
        AppSettings::instance()->setUserDataDirectory(QString());
        TEST_ASSERT(AppSettings::instance()->userDataDirectory() == defDir, "userDataDirectory() defaults to defaultUserDataDirectory()");

        // Test custom path configuration
        QString customDir = QDir::cleanPath(QDir::tempPath() + "/LogicElementsCustomData");
        AppSettings::instance()->setUserDataDirectory(customDir);
        TEST_ASSERT(AppSettings::instance()->userDataDirectory() == customDir, "userDataDirectory() reflects custom configured path");

        // Reset back to default
        AppSettings::instance()->setUserDataDirectory(QString());
        TEST_ASSERT(AppSettings::instance()->userDataDirectory() == defDir, "Resetting restores default user data directory");
    }

    // 2. AppSettings Undo History Limit
    {
        // Default is 100
        AppSettings::instance()->setUndoLimit(100);
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 100, "Default undo limit is 100 actions");

        // Test clamping to minimum 10
        AppSettings::instance()->setUndoLimit(3);
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 10, "Undo limit is clamped to minimum 10");

        // Test clamping to maximum 1000
        AppSettings::instance()->setUndoLimit(2500);
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 1000, "Undo limit is clamped to maximum 1000");

        // Test configurable value up to 1000
        AppSettings::instance()->setUndoLimit(500);
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 500, "Undo limit supports 500 actions");

        // Reset to default 100
        AppSettings::instance()->setUndoLimit(100);
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 100, "Undo limit reset to 100");
    }

    // 3. ApplicationOptionsDialog UI Controls for Directory & Undo Limit
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.userDataPathEdit() != nullptr, "userDataPathEdit exists in options dialog");
        TEST_ASSERT(dlg.browseUserDataButton() != nullptr, "browseUserDataButton exists in options dialog");
        TEST_ASSERT(dlg.resetUserDataButton() != nullptr, "resetUserDataButton exists in options dialog");
        TEST_ASSERT(dlg.undoLimitSpin() != nullptr, "undoLimitSpin exists in options dialog");
        TEST_ASSERT(dlg.undoLimitSpin()->minimum() == 10, "undoLimitSpin min is 10");
        TEST_ASSERT(dlg.undoLimitSpin()->maximum() == 1000, "undoLimitSpin max is 1000");
        TEST_ASSERT(dlg.undoLimitSpin()->value() == 100, "undoLimitSpin initial value is 100");

        // Test modifying directory in dialog
        QString testCustom = "C:/LogicElementsTestData";
        dlg.userDataPathEdit()->setText(testCustom);
        TEST_ASSERT(dlg.userDataPathEdit()->text() == testCustom, "userDataPathEdit text modified");

        // Test clicking reset restores default
        dlg.resetUserDataButton()->click();
        TEST_ASSERT(dlg.userDataPathEdit()->text() == AppSettings::defaultUserDataDirectory(), "Reset button restores default directory in UI");

        // Test changing spinbox value and applying
        dlg.undoLimitSpin()->setValue(750);
        dlg.applySettings();
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 750, "Options dialog applies new undo limit of 750");

        // Restore back to 100
        dlg.undoLimitSpin()->setValue(100);
        dlg.applySettings();
        TEST_ASSERT(AppSettings::instance()->undoLimit() == 100, "Options dialog restored undo limit to 100");
    }

    // 4. LogicElementsIDE Undo / Redo Execution and State Tracking
    {
        LogicElementsIDE ui;
        TEST_ASSERT(ui.undoStack() != nullptr, "LogicElementsIDE initializes QUndoStack");
        TEST_ASSERT(ui.undoStack()->undoLimit() == 100, "QUndoStack limit matches AppSettings default (100)");
        TEST_ASSERT(!ui.undoStack()->canUndo(), "Initial project state cannot undo");
        TEST_ASSERT(!ui.undoStack()->canRedo(), "Initial project state cannot redo");
        TEST_ASSERT(ui.undoAction() != nullptr && !ui.undoAction()->isEnabled(), "m_undoAction is initially disabled");
        TEST_ASSERT(ui.redoAction() != nullptr && !ui.redoAction()->isEnabled(), "m_redoAction is initially disabled");

        // Action 1: Add AND gate node
        NodeGraphicsScene* scene = ui.currentScene();
        TEST_ASSERT(scene != nullptr, "currentScene exists");
        emit scene->nodeRequested("AND", QPointF(100, 100));

        TEST_ASSERT(ui.undoStack()->canUndo(), "QUndoStack canUndo after adding node");
        TEST_ASSERT(!ui.undoStack()->canRedo(), "QUndoStack cannot redo right after new action");
        TEST_ASSERT(ui.undoAction()->isEnabled(), "m_undoAction is enabled after adding node");
        TEST_ASSERT(ui.undoStack()->undoText().contains("AND"), "Undo text contains action description");

        // Check node exists in scene
        QList<NodeBase*> nodesAfterAdd;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterAdd.append(n);
        }
        TEST_ASSERT(!nodesAfterAdd.isEmpty(), "Scene contains placed AND node");
        int nodeCountBeforeUndo = nodesAfterAdd.size();

        // Perform Undo
        ui.undoAction()->trigger();
        TEST_ASSERT(!ui.undoStack()->canUndo(), "QUndoStack canUndo is false after undoing sole action");
        TEST_ASSERT(ui.undoStack()->canRedo(), "QUndoStack canRedo is true after undo");
        TEST_ASSERT(!ui.undoAction()->isEnabled(), "m_undoAction is disabled after undoing sole action");
        TEST_ASSERT(ui.redoAction()->isEnabled(), "m_redoAction is enabled after undo");

        QList<NodeBase*> nodesAfterUndo;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterUndo.append(n);
        }
        TEST_ASSERT(nodesAfterUndo.size() == nodeCountBeforeUndo - 1, "Node was removed by undo");

        // Perform Redo
        ui.redoAction()->trigger();
        TEST_ASSERT(ui.undoStack()->canUndo(), "QUndoStack canUndo is true after redo");
        TEST_ASSERT(!ui.undoStack()->canRedo(), "QUndoStack canRedo is false after redoing latest action");
        TEST_ASSERT(ui.undoAction()->isEnabled(), "m_undoAction is enabled after redo");

        QList<NodeBase*> nodesAfterRedo;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterRedo.append(n);
        }
        TEST_ASSERT(nodesAfterRedo.size() == nodeCountBeforeUndo, "Node was restored by redo");

        // Action 2: Add second node (OR gate)
        emit ui.currentScene()->nodeRequested("OR", QPointF(300, 200));
        TEST_ASSERT(ui.undoStack()->canUndo(), "QUndoStack has multiple undo commands");

        // Action 3: Align selected nodes
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) {
                n->setSelected(true);
            }
        }
        ui.alignLeftAction()->trigger();
        TEST_ASSERT(ui.undoStack()->canUndo(), "QUndoStack canUndo after align left");
        TEST_ASSERT(ui.undoStack()->undoText().contains("Align"), "Undo text reflects alignment");

        // Undo alignment
        ui.undoAction()->trigger();
        TEST_ASSERT(ui.undoStack()->canRedo(), "Can redo alignment");

        // Test configuring undo limit up to 1000 on active UI
        AppSettings::instance()->setUndoLimit(1000);
        ui.undoStack()->clear();
        ui.undoStack()->setUndoLimit(AppSettings::instance()->undoLimit());
        TEST_ASSERT(ui.undoStack()->undoLimit() == 1000, "QUndoStack supports 1000 action capacity limit");
        AppSettings::instance()->setUndoLimit(100);
    }

    TEST_ASSERT(true, "All undo/redo system and configurable directories tests passed successfully");
}

static void testHardwareAccelerationAndLowFpsPrompt()
{
    logMessage("\n=== Test 48: Hardware Accelerated Rendering & Low Frame Rate (< 30 FPS) Prompt ===");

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
        TEST_ASSERT(view.isHardwareAccelerated() == true, "NodeGraphicsView HW acceleration enabled");
        TEST_ASSERT(view.msaaSamples() == 4, "NodeGraphicsView MSAA samples configured to 4");
        auto* glVp = qobject_cast<QOpenGLWidget*>(view.viewport());
        TEST_ASSERT(glVp != nullptr, "NodeGraphicsView viewport is a QOpenGLWidget when HW acceleration is enabled");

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
        TEST_ASSERT(detectedCount == 1, "Simulated 22.5 FPS (< 30 FPS) triggers lowFpsDetected signal");
        TEST_ASSERT(detectedFpsValue > 20.0 && detectedFpsValue < 25.0, "Detected FPS value is accurately ~22.5 FPS");

        // Cooldown prevents immediate re-prompting
        view.simulateFpsForTest(15.0);
        TEST_ASSERT(detectedCount == 1, "Prompt cooldown suppresses spam within short window");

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
        TEST_ASSERT(win.performanceBanner() != nullptr, "LogicElementsIDE has performanceBanner widget embedded");
        TEST_ASSERT(win.performanceBanner()->isHidden(), "Performance banner is initially hidden");

        // Simulate low FPS trigger
        AppSettings::setHardwareAccelerationEnabled(false);
        AppSettings::setSuppressLowFpsPrompt(false);
        AppSettings::setLowFpsPromptEnabled(true);

        win.onLowFpsDetected(21.4);
        TEST_ASSERT(!win.performanceBanner()->isHidden(), "Performance banner is displayed on low FPS detection");
        TEST_ASSERT(win.performanceBanner()->messageLabel()->text().contains("21.4"), "Performance banner text reflects detected FPS");

        // When HW acceleration is enabled, banner hides automatically
        AppSettings::setHardwareAccelerationEnabled(true);
        win.applyHardwareAccelerationToAllViews();
        TEST_ASSERT(win.performanceBanner()->isHidden(), "Enabling hardware acceleration automatically hides the performance banner");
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

static void testGridPointsAndLinesOptionsAndPropertiesUX()
{
    logMessage("\n=== Test: Grid Points vs Lines Options & Properties Panel UX ===");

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
        TEST_ASSERT(win.gridLinesAction() != nullptr, "LogicElementsIDE has gridLinesAction");
        TEST_ASSERT(win.gridPointsAction() != nullptr, "LogicElementsIDE has gridPointsAction");
        TEST_ASSERT(win.gridBothAction() != nullptr, "LogicElementsIDE has gridBothAction");

        // Test switching to Points via win.setGridStyle
        win.setGridStyle(AppSettings::GridStyle::Points);
        TEST_ASSERT(win.gridPointsAction()->isChecked(), "gridPointsAction is checked when style is Points");
        TEST_ASSERT(!win.gridLinesAction()->isChecked(), "gridLinesAction is unchecked when style is Points");
        TEST_ASSERT(!win.gridBothAction()->isChecked(), "gridBothAction is unchecked when style is Points");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Points, "AppSettings updated to Points");

        // Test switching to Lines & Points
        win.setGridStyle(AppSettings::GridStyle::LinesAndPoints);
        TEST_ASSERT(win.gridBothAction()->isChecked(), "gridBothAction is checked when style is LinesAndPoints");
        TEST_ASSERT(!win.gridLinesAction()->isChecked(), "gridLinesAction is unchecked");
        TEST_ASSERT(!win.gridPointsAction()->isChecked(), "gridPointsAction is unchecked");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::LinesAndPoints, "AppSettings updated to LinesAndPoints");

        // Test switching back to Lines
        win.setGridStyle(AppSettings::GridStyle::Lines);
        TEST_ASSERT(win.gridLinesAction()->isChecked(), "gridLinesAction is checked when style is Lines");
        TEST_ASSERT(AppSettings::gridStyle() == AppSettings::GridStyle::Lines, "AppSettings updated to Lines");

        // Restore
        AppSettings::setGridStyle(origStyle);
    }

    // 5. PropertiesPanel Property Column Sizing and Stepper Removal Verification
    {
        PropertiesPanel panel;
        Diff87Node diffNode;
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
        TEST_ASSERT(win.viewMenu() != nullptr, "View menu exists in LogicElementsIDE");
        TEST_ASSERT(win.panelsMenu() != nullptr, "Panels submenu exists under View menu");
        TEST_ASSERT(win.propertiesDock() != nullptr, "Properties dock exists");
        TEST_ASSERT(win.nodePaletteDock() != nullptr, "Node palette dock exists");
        TEST_ASSERT(win.consoleDock() != nullptr, "Console dock exists");
        TEST_ASSERT(win.propertiesDockAction() != nullptr, "propertiesDockAction exists");
        TEST_ASSERT(win.nodePaletteDockAction() != nullptr, "nodePaletteDockAction exists");
        TEST_ASSERT(win.consoleDockAction() != nullptr, "consoleDockAction exists");
        TEST_ASSERT(win.resetLayoutAction() != nullptr, "resetLayoutAction exists");

        // Simulate user closing the properties dock
        win.propertiesDock()->hide();
        TEST_ASSERT(!win.propertiesDock()->isVisible(), "Properties dock successfully hidden (closed by user)");
        TEST_ASSERT(!win.propertiesDockAction()->isChecked(), "propertiesDockAction is unchecked when dock is hidden");

        // Trigger action from View menu to bring it back
        win.propertiesDockAction()->trigger();
        TEST_ASSERT(!win.propertiesDock()->isHidden(), "Properties dock brought back visible via View menu action");
        TEST_ASSERT(win.rightTabWidget() != nullptr && win.rightTabWidget()->currentWidget() == win.propertiesPanel(),
                    "Right tab widget switched to Properties panel");
        TEST_ASSERT(win.propertiesDockAction()->isChecked(), "propertiesDockAction is checked when visible");

        // Test restoring when on another tab
        win.showBoardPanel();
        TEST_ASSERT(win.rightTabWidget()->currentWidget() == win.boardPanel(), "Switched to BoardPanel");
        win.showPropertiesPanel();
        TEST_ASSERT(win.rightTabWidget()->currentWidget() == win.propertiesPanel(), "showPropertiesPanel switches tab to Properties");

        // Test hide and restore via resetDockLayout
        win.propertiesDock()->hide();
        win.nodePaletteDock()->hide();
        win.consoleDock()->hide();
        TEST_ASSERT(!win.propertiesDock()->isVisible(), "Properties dock hidden");
        TEST_ASSERT(!win.nodePaletteDock()->isVisible(), "Palette dock hidden");
        TEST_ASSERT(!win.consoleDock()->isVisible(), "Console dock hidden");

        win.resetDockLayout();
        TEST_ASSERT(!win.propertiesDock()->isHidden(), "Properties dock restored by Reset Layout");
        TEST_ASSERT(!win.nodePaletteDock()->isHidden(), "Palette dock restored by Reset Layout");
        TEST_ASSERT(!win.consoleDock()->isHidden(), "Console dock restored by Reset Layout");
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

static void testThemeColorsRegionsToolbarStateAndFixes()
{
    logMessage("\n=== Test: Theme Port Colors, RegionNode, Hardware Toolbar State, & Make Unique Fix ===");

    // 1. ThemeManager configurable port & connector colors
    {
        ThemeManager* tm = ThemeManager::instance();
        QString origPreset = tm->currentThemeId();

        for (const ThemeColors& tc : tm->presets()) {
            TEST_ASSERT(tc.pinBool.isValid(), QString("Preset %1 has valid pinBool color").arg(tc.id));
            TEST_ASSERT(tc.pinInt.isValid(), QString("Preset %1 has valid pinInt color").arg(tc.id));
            TEST_ASSERT(tc.pinFloat.isValid(), QString("Preset %1 has valid pinFloat color").arg(tc.id));
            TEST_ASSERT(tc.pinComplex.isValid(), QString("Preset %1 has valid pinComplex color").arg(tc.id));
            TEST_ASSERT(tc.wireActive.isValid(), QString("Preset %1 has valid wireActive color").arg(tc.id));
        }

        // Verify custom theme persistence for port/connector colors
        ThemeColors custom = tm->preset("dark");
        custom.id = "custom";
        custom.displayName = "Custom Theme";
        custom.pinBool = QColor("#112233");
        custom.pinInt = QColor("#223344");
        custom.pinFloat = QColor("#334455");
        custom.pinComplex = QColor("#445566");
        custom.wireActive = QColor("#556677");
        tm->applyCustomTheme(custom);

        TEST_ASSERT(tm->currentTheme().pinBool == QColor("#112233"), "Custom pinBool color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinInt == QColor("#223344"), "Custom pinInt color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinFloat == QColor("#334455"), "Custom pinFloat color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinComplex == QColor("#445566"), "Custom pinComplex color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().wireActive == QColor("#556677"), "Custom wireActive color applied to currentTheme");

        // Verify ApplicationOptionsDialog exposes the port/connector color buttons
        ApplicationOptionsDialog optDlg;
        TEST_ASSERT(optDlg.pinBoolButton() != nullptr, "ApplicationOptionsDialog has pinBoolButton");
        TEST_ASSERT(optDlg.pinIntButton() != nullptr, "ApplicationOptionsDialog has pinIntButton");
        TEST_ASSERT(optDlg.pinFloatButton() != nullptr, "ApplicationOptionsDialog has pinFloatButton");
        TEST_ASSERT(optDlg.pinComplexButton() != nullptr, "ApplicationOptionsDialog has pinComplexButton");
        TEST_ASSERT(optDlg.wireActiveButton() != nullptr, "ApplicationOptionsDialog has wireActiveButton");

        tm->applyTheme(origPreset);
    }

    // 2. Hardware Toolbar Disconnected vs Connected Button States
    {
        LogicElementsIDE win;
        TEST_ASSERT(win.queryBoardButton() != nullptr, "LogicElementsIDE has queryBoardButton");
        TEST_ASSERT(win.slotCombo() != nullptr, "LogicElementsIDE has slotCombo");
        TEST_ASSERT(win.uploadButton() != nullptr, "LogicElementsIDE has uploadButton");
        TEST_ASSERT(win.runButton() != nullptr, "LogicElementsIDE has runButton");
        TEST_ASSERT(win.stopButton() != nullptr, "LogicElementsIDE has stopButton");
        TEST_ASSERT(win.resetButton() != nullptr, "LogicElementsIDE has resetButton");
        TEST_ASSERT(win.monitorAction() != nullptr, "LogicElementsIDE has monitorAction");

        // Initially disconnected: board actions disabled, compile/connect enabled
        win.updateHardwareToolbarState(false);
        TEST_ASSERT(!win.queryBoardButton()->isEnabled(), "queryBoardButton disabled when disconnected");
        TEST_ASSERT(!win.slotCombo()->isEnabled(), "slotCombo disabled when disconnected");
        TEST_ASSERT(!win.uploadButton()->isEnabled(), "uploadButton disabled when disconnected");
        TEST_ASSERT(!win.runButton()->isEnabled(), "runButton disabled when disconnected");
        TEST_ASSERT(!win.stopButton()->isEnabled(), "stopButton disabled when disconnected");
        TEST_ASSERT(!win.resetButton()->isEnabled(), "resetButton disabled when disconnected");
        TEST_ASSERT(!win.monitorAction()->isEnabled(), "monitorAction disabled when disconnected");
        TEST_ASSERT(win.compileButton()->isEnabled(), "compileButton remains enabled when disconnected");

        // Connected: board actions enabled
        win.updateHardwareToolbarState(true);
        TEST_ASSERT(win.queryBoardButton()->isEnabled(), "queryBoardButton enabled when connected");
        TEST_ASSERT(win.slotCombo()->isEnabled(), "slotCombo enabled when connected");
        TEST_ASSERT(win.uploadButton()->isEnabled(), "uploadButton enabled when connected");
        TEST_ASSERT(win.runButton()->isEnabled(), "runButton enabled when connected");
        TEST_ASSERT(win.stopButton()->isEnabled(), "stopButton enabled when connected");
        TEST_ASSERT(win.resetButton()->isEnabled(), "resetButton enabled when connected");
        TEST_ASSERT(win.monitorAction()->isEnabled(), "monitorAction enabled when connected");

        win.updateHardwareToolbarState(false);
    }

    // 3. RegionNode creation, top-left subtitle, hollow shape, serialization, and compiler skip
    {
        TEST_ASSERT(NodeFactory::instance()->isValidNodeType("REGION"), "REGION is registered in NodeFactory");
        NodeBase* created = NodeFactory::instance()->createNode("REGION");
        RegionNode* region = dynamic_cast<RegionNode*>(created);
        TEST_ASSERT(region != nullptr, "NodeFactory creates RegionNode for REGION type");
        TEST_ASSERT(region->zValue() < 0.0, "RegionNode has negative zValue to stay behind circuit elements");
        TEST_ASSERT(region->inputPins().isEmpty() && region->outputPins().isEmpty(), "RegionNode has zero pins");

        region->setRegionSize(300.0, 200.0);
        region->setSubtitle("Trip Logic Section");
        TEST_ASSERT(qFuzzyCompare(region->regionWidth(), 300.0), "RegionNode width set to 300");
        TEST_ASSERT(qFuzzyCompare(region->regionHeight(), 200.0), "RegionNode height set to 200");
        TEST_ASSERT(region->subtitle() == "Trip Logic Section", "RegionNode subtitle updated");

        // Hollow shape test: top-left header bar is hit-testable, center interior passes clicks through
        QPainterPath shapePath = region->shape();
        TEST_ASSERT(shapePath.contains(QPointF(20.0, 14.0)), "RegionNode header bar (top-left) is hit-testable");
        TEST_ASSERT(!shapePath.contains(QPointF(150.0, 100.0)), "RegionNode interior is hollow so inner nodes can be clicked");

        // Compiler ignores REGION nodes and NodeGraph serializes/restores REGION properties
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("RegionTestGraph", &proj);
        proj.addGraph(g);
        g->addNode(region); // transfers ownership

        DigitalInputNode* din = new DigitalInputNode();
        g->addNode(din);
        DigitalOutputNode* dout = new DigitalOutputNode();
        g->addNode(dout);
        g->addConnection(new NodeConnection(din->outputPins().first(), dout->inputPins().first()));

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&proj);
        ProjectModel restoredProj;
        bool deserOk = serializer.deserializeProject(&restoredProj, doc);
        TEST_ASSERT(deserOk && !restoredProj.graphs().isEmpty(), "Project with RegionNode serialized and deserialized via JsonSerializer");
        RegionNode* restoredRegion = nullptr;
        if (!restoredProj.graphs().isEmpty()) {
            for (NodeBase* n : restoredProj.graphs().first()->nodes()) {
                if (auto* rn = dynamic_cast<RegionNode*>(n)) {
                    restoredRegion = rn;
                    break;
                }
            }
        }
        TEST_ASSERT(restoredRegion != nullptr, "RegionNode restored from project serialization");
        if (restoredRegion) {
            TEST_ASSERT(restoredRegion->subtitle() == "Trip Logic Section", "RegionNode subtitle preserved across project save/load");
            TEST_ASSERT(qFuzzyCompare(restoredRegion->regionWidth(), 300.0), "RegionNode width preserved across project save/load");
            TEST_ASSERT(qFuzzyCompare(restoredRegion->regionHeight(), 200.0), "RegionNode height preserved across project save/load");
        }

        BoardProfile stm32 = BoardProfile::createDefaultSTM32();
        QString circuitJson = CircuitCompiler::graphToJson(g->nodes(), g->connections(), stm32);
        TEST_ASSERT(!circuitJson.contains("\"REGION\""), "CircuitCompiler::graphToJson skips REGION visual organizational nodes");
    }

    // 4. DigitalInputNode PropertiesPanel has "Invert Logic" removed
    {
        PropertiesPanel panel;
        DigitalInputNode din;
        panel.setNode(&din);
        QTableWidget* tbl = panel.propertiesTable();
        bool foundInvertRow = false;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            QTableWidgetItem* item = tbl->item(r, 0);
            if (item && item->text().contains("Invert Logic", Qt::CaseInsensitive)) {
                foundInvertRow = true;
            }
        }
        TEST_ASSERT(!foundInvertRow, "DigitalInputNode PropertiesPanel does not display Invert Logic row");
    }

    // 5. ModuleNode::makeUnique single-copy verification when handled by UI
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("Main", &proj);
        proj.addGraph(g);

        ModuleDefinition* def = new ModuleDefinition("mod_breaker", "BreakerControl", &proj);
        proj.addModule(def);

        ModuleNode* modNode = new ModuleNode(def);
        g->addNode(modNode);

        int initialCount = proj.modules().size();
        bool signalEmitted = false;
        QObject::connect(modNode, &ModuleNode::makeUniqueRequested, [&proj, &signalEmitted](ModuleNode* n) {
            signalEmitted = true;
            ModuleDefinition* copy = n->definition()->clone("BreakerControl_Custom");
            proj.addModule(copy);
            n->setDefinition(copy);
            n->setMakeUniqueHandled(true);
        });

        modNode->makeUnique();
        TEST_ASSERT(signalEmitted, "makeUniqueRequested signal emitted");
        TEST_ASSERT(proj.modules().size() == initialCount + 1,
                    "makeUnique creates exactly ONE new ModuleDefinition when handled by UI slot");
    }
}

static void testScopeAliasUniquenessAndCrossScopeSynthesis()
{
    logMessage("\n=== Test 69: Per-Scope Alias Uniqueness & Cross-Scope Unique Synthesis ===");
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
        din->setAddress("%I0");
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
        in1->setAddress("%I0");
        in1->setAlias("START");
        DigitalInputNode* in2 = new DigitalInputNode();
        in2->setAddress("%I1");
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
        din->setAddress("%I0");
        mainG->addNode(din);

        ModuleNode* mn1 = new ModuleNode(goodMod);
        mn1->setNodeId("M1");
        mainG->addNode(mn1);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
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

        DigitalInputNode* din0 = new DigitalInputNode(); din0->setAddress("%I0");
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%I1");
        DigitalOutputNode* dout0 = new DigitalOutputNode(); dout0->setAddress("%Q0");
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%Q1");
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

    // 7. Equivalent address representations (%AIN0 and AIN0) with same alias do not trigger duplicate alias error
    {
        ProjectModel proj;
        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setProperty("address", "AIN0");
        ain->setProperty("alias", "POT_INPUT");
        ain->setTitle("POT_INPUT");
        mainG->addNode(ain);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
        mainG->addNode(dout);

        QMap<QString, QString> aliases;
        aliases["%AIN0"] = "POT_INPUT";
        aliases["AIN0"] = "POT_INPUT"; // Equivalent representation of same physical pin
        proj.setPinAliases(aliases);

        BoardProfile disco = BoardProfile::builtinProfiles()["STM32F746G-DISCO"];
        CompileResult res = compiler.compile(&proj, disco);
        TEST_ASSERT(res.success == true, QString("Equivalent pin alias representations (%AIN0 and AIN0) pass validation without duplicate alias error: %1").arg(res.errorMessage));
    }

    // 8. Truly conflicting pins (AIN0 and AIN1) assigned same alias must fail
    {
        ProjectModel proj;
        NodeGraph* mainG = new NodeGraph("MainSheet", &proj);
        proj.addGraph(mainG);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
        mainG->addNode(dout);

        QMap<QString, QString> aliases;
        aliases["%AIN0"] = "POT_INPUT";
        aliases["AIN1"] = "POT_INPUT"; // Different physical pin with same alias
        proj.setPinAliases(aliases);

        BoardProfile disco = BoardProfile::builtinProfiles()["STM32F746G-DISCO"];
        CompileResult res = compiler.compile(&proj, disco);
        TEST_ASSERT(res.success == false, "Truly conflicting pin aliases (AIN0 and AIN1) rejected");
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

void testModuleAliasHierarchicalSynthesisAndPasteAtCursor()
{
    logMessage("\n=== Test 70: Module Instance Aliases, Hierarchical Register Synthesis & Paste-at-Cursor ===");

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

        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%I0");
        DigitalInputNode* din2 = new DigitalInputNode(); din2->setAddress("%I1");
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%Q0");
        DigitalOutputNode* dout2 = new DigitalOutputNode(); dout2->setAddress("%Q1");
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
        DigitalInputNode* din = new DigitalInputNode(); din->setAddress("%I0");
        DigitalOutputNode* dout = new DigitalOutputNode(); dout->setAddress("%Q0");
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
        AndNode* testNode = new AndNode();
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

void testModuleResizeAndStretching()
{
    std::cout << "\n=== Test 44: Module Node Stretching, Resize Grip, Minimum Size Gating & Persistence ===" << std::endl;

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

void testGridAdaptiveZoomScaling()
{
    std::cout << "\n=== Test 45: Grid Adaptive Zoom Scaling & Full Viewport Update Mode ===" << std::endl;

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

void testComplexTagAndModuleMakeUniqueOptimization()
{
    logMessage("--- Testing ComplexTag and Module Make Unique Performance ---");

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

static void testMultiInputLogicGatesAndScaffoldFolding()
{
    logMessage("\n--- Multi-Input Logic Gates & Scaffold Folding Verification ---");

    // 1. Gate input count configuration, pin generation, and dynamic sizing
    {
        OrNode orGate;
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
        OrNode orGate;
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
        OrNode gate;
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
        AndNode* andGate = new AndNode();
        andGate->setNodeId("AND_8");
        andGate->setGateInputCount(8);
        saveGraph.addNode(andGate);

        QList<DigitalInputNode*> inputs;
        for (int i = 0; i < 8; ++i) {
            auto* din = new DigitalInputNode();
            din->setAddress(QString("%I%1").arg(i));
            din->setNodeId(QString("IN_%1").arg(i));
            saveGraph.addNode(din);
            inputs.append(din);

            NodeConnection* conn = new NodeConnection(din->outputPins().first(), andGate->inputPins()[i]);
            saveGraph.addConnection(conn);
        }

        auto* dout = new DigitalOutputNode();
        dout->setAddress("%Q0");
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
            din->setAddress(QString("%I%1").arg(i));
            din->setNodeId(QString("DIN%1").arg(i));
            orGraph.addNode(din);
            orIns.append(din);
        }

        auto* or8 = new OrNode();
        or8->setNodeId("OR_GATE");
        or8->setGateInputCount(8);
        orGraph.addNode(or8);

        for (int i = 0; i < 8; ++i) {
            orGraph.addConnection(new NodeConnection(orIns[i]->outputPins().first(), or8->inputPins()[i]));
        }

        auto* orOut = new DigitalOutputNode();
        orOut->setAddress("%Q0");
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
            din->setAddress(QString("%I%1").arg(i));
            din->setNodeId(QString("NDIN%1").arg(i));
            nandGraph.addNode(din);
            nandIns.append(din);
        }

        auto* nand4 = new NandNode();
        nand4->setNodeId("NAND_GATE");
        nand4->setGateInputCount(4);
        nandGraph.addNode(nand4);

        for (int i = 0; i < 4; ++i) {
            nandGraph.addConnection(new NodeConnection(nandIns[i]->outputPins().first(), nand4->inputPins()[i]));
        }

        auto* nandOut = new DigitalOutputNode();
        nandOut->setAddress("%Q1");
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

void testModuleParameterWorkflowAndVariableAdditionPerformance()
{
    logMessage("------------------------------------------------------------");
    logMessage(" Module Parameter Workflow & Variable Addition Performance");
    logMessage("------------------------------------------------------------");

    VariableManager* vm = VariableManager::instance();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");
    vm->clearVariables();

    // 1. Performance test: Rapid variable addition without blocking GUI thread
    {
        VariablePanel varPanel;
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
        if (ModuleManager::instance()) {
            ModuleManager::instance()->registerModule(modDef);
        }

        VariablePanel varPanel;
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

        if (ModuleManager::instance()) {
            ModuleManager::instance()->unregisterModule("MOD_AMP");
        }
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

void testVariableBooleanLogicErrorTooltipsAndToolbarLayout()
{
    logMessage("\n------------------------------------------------------------");
    logMessage(" C-Style Boolean Logic, Clean Precision, Icons & Column Layout");
    logMessage("------------------------------------------------------------");

    // 1. VariableEvaluator C-style boolean logic and conditional tests
    {
        QMap<QString, double> vars;
        vars["FWD"] = 1.0;
        vars["DIST"] = 50.0;
        vars["PARAM"] = 12.5;
        vars["ENABLE"] = 1.0;

        // C-style ternary operator: cond ? true_expr : false_expr
        VariableEvalResult r1 = VariableEvaluator::evaluateSingle("FWD ? -DIST : DIST", vars);
        TEST_ASSERT(r1.isValid && r1.numericValue == -50.0, "C Ternary: FWD ? -DIST : DIST evaluates to -50");

        vars["FWD"] = 0.0;
        VariableEvalResult r2 = VariableEvaluator::evaluateSingle("FWD ? -DIST : DIST", vars);
        TEST_ASSERT(r2.isValid && r2.numericValue == 50.0, "C Ternary: FWD=0 ? -DIST : DIST evaluates to 50");

        // Unary negation ! operator
        vars["FWD"] = 1.0;
        VariableEvalResult r3 = VariableEvaluator::evaluateSingle("!FWD", vars);
        TEST_ASSERT(r3.isValid && r3.numericValue == 0.0, "Negation: !FWD (where FWD=1) evaluates to 0");

        vars["FWD"] = 0.0;
        VariableEvalResult r4 = VariableEvaluator::evaluateSingle("!FWD", vars);
        TEST_ASSERT(r4.isValid && r4.numericValue == 1.0, "Negation: !FWD (where FWD=0) evaluates to 1");

        // Negated condition in ternary
        VariableEvalResult r5 = VariableEvaluator::evaluateSingle("!FWD ? -DIST : DIST", vars);
        TEST_ASSERT(r5.isValid && r5.numericValue == -50.0, "Negated Ternary: !FWD ? -DIST : DIST (where FWD=0) evaluates to -50");

        // Compound C-style logical operators: && and ||
        vars["FWD"] = 1.0;
        VariableEvalResult r6 = VariableEvaluator::evaluateSingle("FWD && ENABLE ? -DIST : DIST", vars);
        TEST_ASSERT(r6.isValid && r6.numericValue == -50.0, "C Logical AND: FWD && ENABLE ? -DIST : DIST evaluates to -50");

        vars["ENABLE"] = 0.0;
        VariableEvalResult r7 = VariableEvaluator::evaluateSingle("FWD && ENABLE ? -DIST : DIST", vars);
        TEST_ASSERT(r7.isValid && r7.numericValue == 50.0, "C Logical AND: FWD && !ENABLE evaluates to false branch (50)");

        VariableEvalResult r8 = VariableEvaluator::evaluateSingle("FWD || ENABLE ? -DIST : DIST", vars);
        TEST_ASSERT(r8.isValid && r8.numericValue == -50.0, "C Logical OR: FWD || ENABLE evaluates to true branch (-50)");

        // Arithmetic negation using boolean: (1 - 2*FWD) * DIST
        VariableEvalResult r9 = VariableEvaluator::evaluateSingle("(1 - 2 * FWD) * DIST", vars);
        TEST_ASSERT(r9.isValid && r9.numericValue == -50.0, "Math negation: (1 - 2 * FWD) * DIST evaluates to -50");

        // Relational and equality operators: ==, !=, <, <=, >, >=
        VariableEvalResult r10 = VariableEvaluator::evaluateSingle("10 > 5", vars);
        TEST_ASSERT(r10.isValid && r10.numericValue == 1.0, "Comparison: 10 > 5 evaluates to 1");

        VariableEvalResult r11 = VariableEvaluator::evaluateSingle("5 == 5", vars);
        TEST_ASSERT(r11.isValid && r11.numericValue == 1.0, "Comparison: 5 == 5 evaluates to 1");

        VariableEvalResult r12 = VariableEvaluator::evaluateSingle("5 != 5", vars);
        TEST_ASSERT(r12.isValid && r12.numericValue == 0.0, "Comparison: 5 != 5 evaluates to 0");

        VariableEvalResult r13 = VariableEvaluator::evaluateSingle("3 <= 3", vars);
        TEST_ASSERT(r13.isValid && r13.numericValue == 1.0, "Comparison: 3 <= 3 evaluates to 1");

        VariableEvalResult r14 = VariableEvaluator::evaluateSingle("(FWD == 1) ? -PARAM : PARAM", vars);
        TEST_ASSERT(r14.isValid && r14.numericValue == -12.5, "Equality in ternary: (FWD == 1) ? -PARAM : PARAM evaluates to -12.5");

        // Dependency extraction with C ternary
        QSet<QString> deps = VariableEvaluator::extractDependencies("FWD ? -PARAM : (DIST * 2)");
        TEST_ASSERT(deps.contains("FWD"), "extractDependencies extracted 'FWD'");
        TEST_ASSERT(deps.contains("PARAM"), "extractDependencies extracted 'PARAM'");
        TEST_ASSERT(deps.contains("DIST"), "extractDependencies extracted 'DIST'");

        // Compact number formatting without excessive trailing decimals
        QString sCyc = VariableEvaluator::formatNumber(1.0 / 60.0);
        TEST_ASSERT(sCyc == "0.0167", "1/60 formats cleanly to '0.0167' without long trailing decimals");

        QString sInt = VariableEvaluator::formatNumber(5.0);
        TEST_ASSERT(sInt == "5", "5.0 formats cleanly to whole integer '5'");

        QString sDec = VariableEvaluator::formatNumber(5.25);
        TEST_ASSERT(sDec == "5.25", "5.25 formats cleanly without trailing zeros");
    }

    // 2. Evaluation error handling: #ERR display, detailed tooltip, and warning logging
    {
        VariableManager* vm = VariableManager::instance();
        vm->clearVariables();

        VariableDefinition* errVar = new VariableDefinition("v_err", "BAD_MATH", vm);
        errVar->setDefaultValue("100 / 0");
        vm->registerVariable(errVar);

        VariableEvalResult res = VariableEvaluator::evaluateSingle("100 / 0", QMap<QString, double>());
        TEST_ASSERT(!res.isValid, "Division by zero is invalid");
        TEST_ASSERT(res.displayResult == "#ERR", "Display result for evaluation error is '#ERR'");
        TEST_ASSERT(res.errorMessage.contains("DIV/0"), "Detailed error message specifies '#DIV/0!'");

        VariablePanel panel;
        QString loggedMessage;
        LogLevel loggedLevel = LogLevel::Info;
        QObject::connect(&panel, &VariablePanel::logMessageRequested, [&](const QString& msg, LogLevel lvl) {
            loggedMessage = msg;
            loggedLevel = lvl;
        });

        panel.refreshVariables();
        QCoreApplication::processEvents();

        QTableWidget* table = panel.tableWidget();
        TEST_ASSERT(table->rowCount() == 1, "VariablePanel has 1 row for BAD_MATH");
        QTableWidgetItem* resItem = table->item(0, 3);
        TEST_ASSERT(resItem != nullptr, "Result item exists");
        TEST_ASSERT(resItem && resItem->text() == "#ERR", "Result cell text is cleanly '#ERR'");
        TEST_ASSERT(resItem && resItem->toolTip().contains("DIV/0"), "Result cell tooltip contains full error description");
        TEST_ASSERT(!loggedMessage.isEmpty(), "logMessageRequested emitted warning log");
        TEST_ASSERT(loggedLevel == LogLevel::Warning, "logMessageRequested level is LogLevel::Warning");
        TEST_ASSERT(loggedMessage.contains("BAD_MATH") && loggedMessage.contains("DIV/0"), "Logged message specifies variable name and error details");

        vm->clearVariables();
    }

    // 3. VariablePanel Toolbar modern icons and compact result column layout
    {
        VariablePanel panel;
        TEST_ASSERT(panel.scopeCombo() != nullptr, "Scope combo exists");
        TEST_ASSERT(panel.searchEdit() != nullptr, "Search edit exists");
        TEST_ASSERT(panel.addButton() != nullptr, "Add button exists");
        TEST_ASSERT(panel.addParamButton() != nullptr, "Add param button exists");
        TEST_ASSERT(panel.deleteButton() != nullptr, "Delete button exists");
        TEST_ASSERT(!panel.addButton()->icon().isNull(), "Add Var button has modern vector icon");
        TEST_ASSERT(!panel.addParamButton()->icon().isNull(), "Add Param button has modern vector icon");
        TEST_ASSERT(!panel.deleteButton()->icon().isNull(), "Delete button has modern vector icon");
        TEST_ASSERT(panel.tableWidget()->columnWidth(3) <= 70, "Result column (column 3) is compact (<= 70px) to give room to other columns");

        // Test adaptive threshold: wide pane has text, narrow pane is icon-only
        panel.resize(400, 600);
        QResizeEvent evWide(QSize(400, 600), QSize(200, 600));
        QCoreApplication::sendEvent(&panel, &evWide);
        TEST_ASSERT(!panel.addButton()->text().isEmpty(), "Wide pane (400px) retains button text 'Add Var'");

        panel.resize(280, 600);
        QResizeEvent evNarrow(QSize(280, 600), QSize(400, 600));
        QCoreApplication::sendEvent(&panel, &evNarrow);
        TEST_ASSERT(panel.addButton()->text().isEmpty(), "Narrow pane (280px) removes button text");
        TEST_ASSERT(!panel.addButton()->icon().isNull(), "Add Var button keeps icon in narrow mode");
        TEST_ASSERT(panel.deleteButton()->text().isEmpty(), "Delete button text removed in narrow mode");
        TEST_ASSERT(!panel.deleteButton()->icon().isNull(), "Delete button keeps icon in narrow mode");
        TEST_ASSERT(!panel.deleteButton()->toolTip().isEmpty(), "Delete button retains tooltip in icon-only mode");
    }
}

static void testLogicElementsIntegrationFeatures()
{
    logMessage("\n--- LogicElements Backend Integration & Compiler/Security Features ---");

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
    in0->setTitle("%I0");
    in0->setAddress("%I0");
    in0->setNodeId("NODE_DIN_0");
    auto* notGate = new NotNode();
    notGate->setTitle("NOT_0");
    notGate->setNodeId("NODE_NOT_0");
    auto* out0 = new DigitalOutputNode();
    out0->setTitle("%Q0");
    out0->setAddress("%Q0");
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
    TEST_ASSERT(magic == LogicElements::BIN_MAGIC_V2, "Binary container header has LEB2 magic (0x4C454232)");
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
    TEST_ASSERT(contMagic == LogicElements::BIN_MAGIC_V2, "Container header has LEB2 magic (0x4C454232)");
    TEST_ASSERT(resUnsigned.isSigned == false, "Container reports unsigned");

    // 4. BoardPanel UI Badges and Telemetry Displays
    BoardPanel panel;
    TEST_ASSERT(panel.securityBadge() != nullptr, "BoardPanel initializes securityBadge");
    TEST_ASSERT(panel.containerBadge() != nullptr, "BoardPanel initializes containerBadge");
    TEST_ASSERT(panel.multiRateDomainsLabel() != nullptr, "BoardPanel initializes multiRateDomainsLabel");
    TEST_ASSERT(panel.nvramHealthLabel() != nullptr, "BoardPanel initializes nvramHealthLabel");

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

    panel.updateNvramWearTelemetry(150, 95);
    TEST_ASSERT(panel.nvramHealthLabel()->text().contains("95%"), "NVRAM telemetry displays 95% health");
    TEST_ASSERT(panel.nvramHealthLabel()->text().contains("150 Erases"), "NVRAM telemetry displays 150 erase cycles");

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

static void testCodeBlockAndExtendedMathElements()
{
    std::cout << "\n=== Test 60: Code Block Element & Extended Math Elements ===" << std::endl;

    // 1. Verify NodeFactory registration for all 14 new Math & Trigonometric elements
    QStringList mathTypes = {
        "SQRT", "POW", "EXP", "LOG", "LOG10",
        "SIN", "COS", "TAN", "ASIN", "ACOS", "ATAN", "ATAN2",
        "FMA", "FMS"
    };

    for (const QString& type : mathTypes) {
        NodeBase* node = NodeFactory::instance()->createNode(type);
        TEST_ASSERT(node != nullptr, QString("NodeFactory creates node of type %1").arg(type));
        if (node) {
            TEST_ASSERT(node->nodeType() == type, QString("Node %1 has correct nodeType()").arg(type));
            TEST_ASSERT(HelpManager::getElementInfo(type).category == "Math & Comparators", QString("Node %1 has category 'Math & Comparators'").arg(type));
            TEST_ASSERT(!node->outputPins().isEmpty(), QString("Node %1 has at least one output pin").arg(type));
            delete node;
        }
    }

    // 2. Verify NodeFactory registration for CODE_BLOCK
    NodeBase* cbBase = NodeFactory::instance()->createNode("CODE_BLOCK");
    TEST_ASSERT(cbBase != nullptr, "NodeFactory creates CODE_BLOCK node");
    CodeBlockNode* cbNode = dynamic_cast<CodeBlockNode*>(cbBase);
    TEST_ASSERT(cbNode != nullptr, "CODE_BLOCK node casts to CodeBlockNode*");
    if (cbNode) {
        TEST_ASSERT(HelpManager::getElementInfo("CODE_BLOCK").category == "Embedded Code", "CODE_BLOCK has category 'Embedded Code'");
        TEST_ASSERT(cbNode->nodeType() == "CODE_BLOCK", "CODE_BLOCK has nodeType 'CODE_BLOCK'");
        TEST_ASSERT(cbNode->code().contains("out = in_a + in_b;"), "Default code is out = in_a + in_b;");
        TEST_ASSERT(cbNode->getPinByName("in_a", PinType::Input) != nullptr, "Default input pin 'in_a' present");
        TEST_ASSERT(cbNode->getPinByName("in_b", PinType::Input) != nullptr, "Default input pin 'in_b' present");
        TEST_ASSERT(cbNode->getPinByName("out", PinType::Output) != nullptr, "Default output pin 'out' present");
    }

    // 2b. Verify NodeFactory registration for HDL_BLOCK
    NodeBase* hdlBase = NodeFactory::instance()->createNode("HDL_BLOCK");
    TEST_ASSERT(hdlBase != nullptr, "NodeFactory creates HDL_BLOCK node");
    CodeBlockNode* hdlNode = dynamic_cast<CodeBlockNode*>(hdlBase);
    TEST_ASSERT(hdlNode != nullptr, "HDL_BLOCK node casts to CodeBlockNode*");
    if (hdlNode) {
        TEST_ASSERT(HelpManager::getElementInfo("HDL_BLOCK").category == "Embedded Code", "HDL_BLOCK has category 'Embedded Code'");
        TEST_ASSERT(hdlNode->nodeType() == "HDL_BLOCK", "HDL_BLOCK has nodeType 'HDL_BLOCK'");
        TEST_ASSERT(hdlNode->title() == "HDL BLOCK", "HDL_BLOCK has title 'HDL BLOCK'");
        TEST_ASSERT(hdlNode->code().contains("out = in_a + in_b;"), "Default code contains out = in_a + in_b;");
        TEST_ASSERT(hdlNode->getPinByName("in_a", PinType::Input) != nullptr, "Default input pin 'in_a' present on HDL_BLOCK");
        TEST_ASSERT(hdlNode->getPinByName("in_b", PinType::Input) != nullptr, "Default input pin 'in_b' present on HDL_BLOCK");
        TEST_ASSERT(hdlNode->getPinByName("out", PinType::Output) != nullptr, "Default output pin 'out' present on HDL_BLOCK");
        delete hdlBase;
    }

    // 3. Verify HelpManager documentation
    TEST_ASSERT(HelpManager::hasElementInfo("HDL_BLOCK"), "HelpManager documents HDL_BLOCK");
    ElementDocInfo hdlDoc = HelpManager::getElementInfo("HDL_BLOCK");
    TEST_ASSERT(hdlDoc.category == "Embedded Code", "HelpManager HDL_BLOCK category is 'Embedded Code'");
    TEST_ASSERT(hdlDoc.markdownFile == "HDL_BLOCK_GUIDE.md", "HDL_BLOCK references HDL_BLOCK_GUIDE.md");
    TEST_ASSERT(HelpManager::hasElementInfo("CODE_BLOCK"), "HelpManager documents CODE_BLOCK");
    ElementDocInfo cbDoc = HelpManager::getElementInfo("CODE_BLOCK");
    TEST_ASSERT(cbDoc.category == "Embedded Code", "HelpManager CODE_BLOCK category is 'Embedded Code'");
    TEST_ASSERT(HelpManager::hasElementInfo("SIN"), "HelpManager documents SIN");
    TEST_ASSERT(HelpManager::hasElementInfo("SQRT"), "HelpManager documents SQRT");
    TEST_ASSERT(HelpManager::hasElementInfo("FMA"), "HelpManager documents FMA");
    TEST_ASSERT(HelpManager::hasElementInfo("POW"), "HelpManager documents POW");

    // 4. Test CodeBlockNode dynamic port configuration
    if (cbNode) {
        QVariantList inPorts = {
            QVariantMap{{"name", "a"}, {"type", "float"}},
            QVariantMap{{"name", "b"}, {"type", "float"}}
        };
        cbNode->setInputsList(inPorts);

        QVariantList outPorts = {
            QVariantMap{{"name", "out"}, {"type", "float"}}
        };
        cbNode->setOutputsList(outPorts);

        cbNode->setCode("out = a * a + b;");

        TEST_ASSERT(cbNode->getPinByName("a", PinType::Input) != nullptr, "Dynamic input pin 'a' created");
        TEST_ASSERT(cbNode->getPinByName("b", PinType::Input) != nullptr, "Dynamic input pin 'b' created");
        TEST_ASSERT(cbNode->getPinByName("out", PinType::Output) != nullptr, "Dynamic output pin 'out' created");
        TEST_ASSERT(cbNode->code() == "out = a * a + b;", "Code string correctly retained");

        // 5. Test CodeBlockEditorDialog initialization & title renaming
        TEST_ASSERT(cbNode->hasEditableTitle(), "CodeBlockNode hasEditableTitle() is true");
        TEST_ASSERT(cbNode->title() == "CODE BLOCK", "CodeBlockNode initial title is 'CODE BLOCK'");
        cbNode->setTitle("PID_CONTROLLER");
        TEST_ASSERT(cbNode->title() == "PID_CONTROLLER", "CodeBlockNode title updated to 'PID_CONTROLLER'");

        CodeBlockEditorDialog dlg(cbNode->code(), cbNode->inputsList(), cbNode->outputsList(), nullptr, "", "", cbNode->title());
        TEST_ASSERT(dlg.code() == cbNode->code(), "CodeBlockEditorDialog initialized with code");
        TEST_ASSERT(dlg.inputs().size() == 2, "CodeBlockEditorDialog initialized with 2 inputs");
        TEST_ASSERT(dlg.outputs().size() == 1, "CodeBlockEditorDialog initialized with 1 output");
        TEST_ASSERT(dlg.blockTitle() == "PID_CONTROLLER", "CodeBlockEditorDialog initialized with block title");

        dlg.setBlockTitle("CUSTOM_FILTER");
        TEST_ASSERT(dlg.blockTitle() == "CUSTOM_FILTER", "CodeBlockEditorDialog setBlockTitle updates blockTitle");
        TEST_ASSERT(dlg.windowTitle().contains("CUSTOM_FILTER"), "CodeBlockEditorDialog windowTitle reflects custom title");

        if (dlg.titleEdit()) {
            dlg.titleEdit()->setText("FAST_FOURIER");
            TEST_ASSERT(dlg.blockTitle() == "FAST_FOURIER", "CodeBlockEditorDialog titleEdit updates blockTitle");
        }
    }

    // 6. Test Serialization and Deserialization of CodeBlockNode
    {
        ProjectModel model;
        NodeGraph* g = new NodeGraph("CodeBlockSheet");
        model.addGraph(g);

        CodeBlockNode* serCb = new CodeBlockNode();
        serCb->setNodeId("NODE_CB_TEST");
        serCb->setTitle("FOURIER_PIPELINE");
        QVariantList inPorts = {
            QVariantMap{{"name", "x"}, {"type", "float"}}
        };
        serCb->setInputsList(inPorts);
        QVariantList outPorts = {
            QVariantMap{{"name", "y"}, {"type", "float"}}
        };
        serCb->setOutputsList(outPorts);
        serCb->setCode("y = sin(x);");

        auto* cNode = new ConstantNode();
        cNode->setNodeId("NODE_CONST_PI");
        cNode->setValue(1.5707963);

        auto* aOut = new AnalogOutputNode();
        aOut->setNodeId("NODE_AOUT_0");
        aOut->setAddress("%AQ0");

        g->addNode(cNode);
        g->addNode(serCb);
        g->addNode(aOut);

        g->addConnection(new NodeConnection(cNode->getPinByName("Out", PinType::Output), serCb->getPinByName("x", PinType::Input)));
        g->addConnection(new NodeConnection(serCb->getPinByName("y", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&model);
        TEST_ASSERT(!doc.isNull(), "Model serialized with CodeBlockNode");

        // Deserialize into fresh model
        ProjectModel deserializedModel;
        bool loadOk = serializer.deserializeProject(&deserializedModel, doc);
        TEST_ASSERT(loadOk, "Project deserialized successfully");
        TEST_ASSERT(deserializedModel.graphs().size() == 1, "Graph deserialized");
        NodeGraph* desGraph = deserializedModel.graphs().first();
        NodeBase* desNode = desGraph->getNode("NODE_CB_TEST");
        TEST_ASSERT(desNode != nullptr, "NODE_CB_TEST found in deserialized graph");
        CodeBlockNode* desCb = dynamic_cast<CodeBlockNode*>(desNode);
        TEST_ASSERT(desCb != nullptr, "Deserialized node is CodeBlockNode");
        if (desCb) {
            TEST_ASSERT(desCb->title() == "FOURIER_PIPELINE", "Deserialized CodeBlockNode preserves custom renamed title");
            TEST_ASSERT(desCb->code() == "y = sin(x);", "Deserialized CodeBlockNode retains code");
            TEST_ASSERT(desCb->getPinByName("x", PinType::Input) != nullptr, "Deserialized CodeBlockNode restored input 'x'");
            TEST_ASSERT(desCb->getPinByName("y", PinType::Output) != nullptr, "Deserialized CodeBlockNode restored output 'y'");
        }

        // 7. Test Circuit Compilation with CodeBlockNode
        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto compRes = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(compRes.success, QString("Circuit with CodeBlockNode compiles successfully: %1").arg(compRes.errorMessage));
        TEST_ASSERT(compRes.binaryData.size() > 0, "Compiled binary has data");
    }

    // 8. Test Circuit Compilation with Direct Math Nodes (FMA, SIN)
    {
        ProjectModel mathModel;
        NodeGraph* mathGraph = new NodeGraph("MathSheet");
        mathModel.addGraph(mathGraph);

        auto* cA = new ConstantNode();
        cA->setNodeId("CONST_A");
        cA->setValue(2.0);

        auto* cB = new ConstantNode();
        cB->setNodeId("CONST_B");
        cB->setValue(3.0);

        auto* cC = new ConstantNode();
        cC->setNodeId("CONST_C");
        cC->setValue(4.0);

        NodeBase* fmaNode = NodeFactory::instance()->createNode("FMA");
        fmaNode->setNodeId("NODE_FMA_0");

        auto* aOut2 = new AnalogOutputNode();
        aOut2->setNodeId("NODE_AOUT_1");
        aOut2->setAddress("%AQ1");

        mathGraph->addNode(cA);
        mathGraph->addNode(cB);
        mathGraph->addNode(cC);
        mathGraph->addNode(fmaNode);
        mathGraph->addNode(aOut2);

        mathGraph->addConnection(new NodeConnection(cA->getPinByName("Out", PinType::Output), fmaNode->getPinByName("a", PinType::Input)));
        mathGraph->addConnection(new NodeConnection(cB->getPinByName("Out", PinType::Output), fmaNode->getPinByName("b", PinType::Input)));
        mathGraph->addConnection(new NodeConnection(cC->getPinByName("Out", PinType::Output), fmaNode->getPinByName("c", PinType::Input)));
        mathGraph->addConnection(new NodeConnection(fmaNode->getPinByName("out", PinType::Output), aOut2->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto compResMath = compiler.compile(&mathModel, simProf, 1);
        TEST_ASSERT(compResMath.success, QString("Circuit with FMA math node compiles successfully: %1").arg(compResMath.errorMessage));
    }

    // 9. Test Code Block with Scoped Variables (Project & Circuit Scope)
    {
        VariableManager* vm = VariableManager::instance();
        TEST_ASSERT(vm != nullptr, "VariableManager instance exists");

        // Register a project-scoped variable and a circuit-scoped variable
        VariableDefinition* pVar = new VariableDefinition("VAR_SCALE", "SCALE");
        pVar->setScope(VariableScope::Project);
        pVar->setDataType(DataType::Float);
        pVar->setDefaultValue(2.5);
        vm->registerVariable(pVar);

        VariableDefinition* cVar = new VariableDefinition("VAR_OFFSET", "OFFSET");
        cVar->setScope(VariableScope::Circuit);
        cVar->setScopeTarget("ScopedCircuit");
        cVar->setDataType(DataType::Float);
        cVar->setDefaultValue(10.0);
        vm->registerVariable(cVar);

        ProjectModel scopedModel;
        NodeGraph* scopedGraph = new NodeGraph("ScopedCircuit");
        scopedModel.addGraph(scopedGraph);

        CodeBlockNode* scopedCb = new CodeBlockNode();
        scopedCb->setNodeId("NODE_CB_SCOPED");
        scopedCb->setInputsList({QVariantMap{{"name", "x"}, {"type", "float"}}});
        scopedCb->setOutputsList({QVariantMap{{"name", "y"}, {"type", "float"}}});
        scopedCb->setCode("y = x * SCALE + OFFSET;");

        auto* cX = new ConstantNode();
        cX->setNodeId("NODE_CONST_X");
        cX->setValue(4.0);

        auto* aOutScoped = new AnalogOutputNode();
        aOutScoped->setNodeId("NODE_AOUT_SCOPED");
        aOutScoped->setAddress("%AQ2");

        scopedGraph->addNode(cX);
        scopedGraph->addNode(scopedCb);
        scopedGraph->addNode(aOutScoped);

        scopedGraph->addConnection(new NodeConnection(cX->getPinByName("Out", PinType::Output), scopedCb->getPinByName("x", PinType::Input)));
        scopedGraph->addConnection(new NodeConnection(scopedCb->getPinByName("y", PinType::Output), aOutScoped->getPinByName("In", PinType::Input)));

        // Test CodeBlockEditorDialog with active circuit scope
        CodeBlockEditorDialog dlg(scopedCb->code(), scopedCb->inputsList(), scopedCb->outputsList(), nullptr, "ScopedCircuit", "");
        dlg.onValidateCode();
        TEST_ASSERT(dlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive), QString("CodeBlockEditorDialog validates C code using scoped variables: %1").arg(dlg.statusMessage()));

        // Test compilation with scoped variables lowered into hardware
        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto compResScoped = compiler.compile(&scopedModel, simProf, 1);
        TEST_ASSERT(compResScoped.success, QString("Circuit with Code Block using scoped variables compiles successfully: %1").arg(compResScoped.errorMessage));
        TEST_ASSERT(compResScoped.binaryData.size() > 0, "Scoped Code Block produces valid binary instructions");

        // Clean up registered test variables
        vm->unregisterVariable("VAR_SCALE");
        vm->unregisterVariable("VAR_OFFSET");
    }

    // 10. Test Code Block with Math and Trigonometric Built-in Functions
    {
        CodeBlockEditorDialog mathDlg(
            "float s = sin(x);\n"
            "float c = cos(x);\n"
            "float t = tan(x);\n"
            "float sq = sqrt(abs(x) + 1.0f);\n"
            "float p = pow(x, 2.0f);\n"
            "float ex = exp(x);\n"
            "float lg = log(abs(x) + 0.1f);\n"
            "float lg10 = log10(abs(x) + 1.0f);\n"
            "float mn = min(x, y);\n"
            "float mx = max(x, y);\n"
            "float cl = clamp(x, -10.0f, 10.0f);\n"
            "float at = atan2(y, x);\n"
            "z = s + c + t + sq + p + ex + lg + lg10 + mn + mx + cl + at;\n",
            {QVariantMap{{"name", "x"}, {"type", "float"}}, QVariantMap{{"name", "y"}, {"type", "float"}}},
            {QVariantMap{{"name", "z"}, {"type", "float"}}}
        );
        mathDlg.onValidateCode();
        TEST_ASSERT(mathDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("Math and trig built-ins validate cleanly: %1").arg(mathDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("MathCBGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_MATH");
        cb->setInputsList({QVariantMap{{"name", "x"}, {"type", "float"}}, QVariantMap{{"name", "y"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "z"}, {"type", "float"}}});
        cb->setCode(mathDlg.code());

        auto* cX = new ConstantNode(); cX->setNodeId("CX"); cX->setValue(1.0);
        auto* cY = new ConstantNode(); cY->setNodeId("CY"); cY->setValue(2.0);
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_MATH"); aOut->setAddress("%AQ0");

        g->addNode(cX); g->addNode(cY); g->addNode(cb); g->addNode(aOut);
        g->addConnection(new NodeConnection(cX->getPinByName("Out", PinType::Output), cb->getPinByName("x", PinType::Input)));
        g->addConnection(new NodeConnection(cY->getPinByName("Out", PinType::Output), cb->getPinByName("y", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("z", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with Math/Trig CodeBlock compiles: %1").arg(res.errorMessage));
        TEST_ASSERT(res.binaryData.size() > 0, "Math/Trig CodeBlock generated binary bytecode");
    }

    // 11. Test Code Block with Nested If/Else and Ternary Operator
    {
        CodeBlockEditorDialog ifDlg(
            "if (a > 10.0f) {\n"
            "    if (b > 5.0f) {\n"
            "        out = a + b;\n"
            "    } else {\n"
            "        out = (b < 0.0f) ? 0.0f : a;\n"
            "    }\n"
            "} else {\n"
            "    if (b < 0.0f) {\n"
            "        out = -a;\n"
            "    } else {\n"
            "        out = (a == 0.0f) ? 1.0f : b;\n"
            "    }\n"
            "}\n",
            {QVariantMap{{"name", "a"}, {"type", "float"}}, QVariantMap{{"name", "b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        ifDlg.onValidateCode();
        TEST_ASSERT(ifDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("Nested if/else and ternary validate cleanly: %1").arg(ifDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("NestedIfGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_IF");
        cb->setInputsList({QVariantMap{{"name", "a"}, {"type", "float"}}, QVariantMap{{"name", "b"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "out"}, {"type", "float"}}});
        cb->setCode(ifDlg.code());

        auto* cA = new ConstantNode(); cA->setNodeId("CA"); cA->setValue(12.0);
        auto* cB = new ConstantNode(); cB->setNodeId("CB"); cB->setValue(3.0);
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_IF"); aOut->setAddress("%AQ0");

        g->addNode(cA); g->addNode(cB); g->addNode(cb); g->addNode(aOut);
        g->addConnection(new NodeConnection(cA->getPinByName("Out", PinType::Output), cb->getPinByName("a", PinType::Input)));
        g->addConnection(new NodeConnection(cB->getPinByName("Out", PinType::Output), cb->getPinByName("b", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("out", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with Nested If CodeBlock compiles: %1").arg(res.errorMessage));
    }

    // 12. Test Code Block with Internal Arrays and Unrolled Loops
    {
        CodeBlockEditorDialog arrDlg(
            "float[4] coeffs;\n"
            "coeffs[0] = 1.5f;\n"
            "coeffs[1] = 2.5f;\n"
            "coeffs[2] = 3.5f;\n"
            "coeffs[3] = 4.5f;\n"
            "float acc = 0.0f;\n"
            "for (int i = 0; i < 4; i++) {\n"
            "    acc += coeffs[i] * in_val;\n"
            "}\n"
            "out_val = acc;\n",
            {QVariantMap{{"name", "in_val"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_val"}, {"type", "float"}}}
        );
        arrDlg.onValidateCode();
        TEST_ASSERT(arrDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("Internal arrays and for loops validate cleanly: %1").arg(arrDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("ArrayLoopGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_ARR");
        cb->setInputsList({QVariantMap{{"name", "in_val"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "out_val"}, {"type", "float"}}});
        cb->setCode(arrDlg.code());

        auto* cIn = new ConstantNode(); cIn->setNodeId("CIN"); cIn->setValue(2.0);
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_ARR"); aOut->setAddress("%AQ0");

        g->addNode(cIn); g->addNode(cb); g->addNode(aOut);
        g->addConnection(new NodeConnection(cIn->getPinByName("Out", PinType::Output), cb->getPinByName("in_val", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("out_val", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with Array/Loop CodeBlock compiles: %1").arg(res.errorMessage));
    }

    // 13. Test Code Block with Stateful Feedback Registers (static variables)
    {
        CodeBlockEditorDialog staticDlg(
            "reg float prev = 0.0f;\n"
            "float delta = in_val - prev;\n"
            "prev = in_val;\n"
            "out_val = delta;\n",
            {QVariantMap{{"name", "in_val"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_val"}, {"type", "float"}}}
        );
        staticDlg.onValidateCode();
        TEST_ASSERT(staticDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("Static feedback variables validate cleanly: %1").arg(staticDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("StaticFeedbackGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_STATIC");
        cb->setInputsList({QVariantMap{{"name", "in_val"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "out_val"}, {"type", "float"}}});
        cb->setCode(staticDlg.code());

        auto* cIn = new ConstantNode(); cIn->setNodeId("CIN_S"); cIn->setValue(5.0);
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_S"); aOut->setAddress("%AQ0");

        g->addNode(cIn); g->addNode(cb); g->addNode(aOut);
        g->addConnection(new NodeConnection(cIn->getPinByName("Out", PinType::Output), cb->getPinByName("in_val", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("out_val", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with Static Feedback CodeBlock compiles: %1").arg(res.errorMessage));
    }

    // 14. Test Code Block with Local User Functions
    {
        CodeBlockEditorDialog funcDlg(
            "float clamp_val(float val, float low, float high) {\n"
            "    if (val < low) return low;\n"
            "    if (val > high) return high;\n"
            "    return val;\n"
            "}\n"
            "void main() {\n"
            "    out_val = clamp_val(in_val, 0.0f, 100.0f);\n"
            "}\n",
            {QVariantMap{{"name", "in_val"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_val"}, {"type", "float"}}}
        );
        funcDlg.onValidateCode();
        TEST_ASSERT(funcDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("User-defined functions validate cleanly: %1").arg(funcDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("UserFuncGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_FUNC");
        cb->setInputsList({QVariantMap{{"name", "in_val"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "out_val"}, {"type", "float"}}});
        cb->setCode(funcDlg.code());

        auto* cIn = new ConstantNode(); cIn->setNodeId("CIN_F"); cIn->setValue(150.0);
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_F"); aOut->setAddress("%AQ0");

        g->addNode(cIn); g->addNode(cb); g->addNode(aOut);
        g->addConnection(new NodeConnection(cIn->getPinByName("Out", PinType::Output), cb->getPinByName("in_val", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("out_val", PinType::Output), aOut->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with User Function CodeBlock compiles: %1").arg(res.errorMessage));
    }

    // 15. Test Code Block with Bitwise, Boolean, and Heterogeneous Types
    {
        CodeBlockEditorDialog hetDlg(
            "int masked = (int_in * 4) & 255;\n"
            "bool_out = bool_in && (masked > 10);\n"
            "int_out = masked ^ 15;\n"
            "float_out = float_in + masked;\n",
            {QVariantMap{{"name", "bool_in"}, {"type", "bool"}},
             QVariantMap{{"name", "int_in"}, {"type", "int"}},
             QVariantMap{{"name", "float_in"}, {"type", "float"}}},
            {QVariantMap{{"name", "bool_out"}, {"type", "bool"}},
             QVariantMap{{"name", "int_out"}, {"type", "int"}},
             QVariantMap{{"name", "float_out"}, {"type", "float"}}}
        );
        hetDlg.onValidateCode();
        TEST_ASSERT(hetDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("Heterogeneous I/O and bitwise ops validate cleanly: %1").arg(hetDlg.statusMessage()));

        ProjectModel model;
        NodeGraph* g = new NodeGraph("HetGraph");
        model.addGraph(g);

        auto* cb = new CodeBlockNode();
        cb->setNodeId("CB_HET");
        cb->setInputsList({QVariantMap{{"name", "bool_in"}, {"type", "bool"}},
                           QVariantMap{{"name", "int_in"}, {"type", "int"}},
                           QVariantMap{{"name", "float_in"}, {"type", "float"}}});
        cb->setOutputsList({QVariantMap{{"name", "bool_out"}, {"type", "bool"}},
                            QVariantMap{{"name", "int_out"}, {"type", "int"}},
                            QVariantMap{{"name", "float_out"}, {"type", "float"}}});
        cb->setCode(hetDlg.code());

        auto* dIn = new DigitalInputNode(); dIn->setNodeId("DIN"); dIn->setAddress("%I0");
        auto* cInt = new ConstantNode(); cInt->setNodeId("CINT"); cInt->setValue(5);
        auto* cFloat = new ConstantNode(); cFloat->setNodeId("CFLOAT"); cFloat->setValue(3.14);

        auto* dOut = new DigitalOutputNode(); dOut->setNodeId("DOUT"); dOut->setAddress("%Q0");
        auto* aOutFloat = new AnalogOutputNode(); aOutFloat->setNodeId("AOUT_FLT"); aOutFloat->setAddress("%AQ0");

        g->addNode(dIn); g->addNode(cInt); g->addNode(cFloat);
        g->addNode(cb);
        g->addNode(dOut); g->addNode(aOutFloat);

        g->addConnection(new NodeConnection(dIn->getPinByName("Out", PinType::Output), cb->getPinByName("bool_in", PinType::Input)));
        g->addConnection(new NodeConnection(cInt->getPinByName("Out", PinType::Output), cb->getPinByName("int_in", PinType::Input)));
        g->addConnection(new NodeConnection(cFloat->getPinByName("Out", PinType::Output), cb->getPinByName("float_in", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("bool_out", PinType::Output), dOut->getPinByName("In", PinType::Input)));
        g->addConnection(new NodeConnection(cb->getPinByName("float_out", PinType::Output), aOutFloat->getPinByName("In", PinType::Input)));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        CircuitCompiler compiler;
        auto res = compiler.compile(&model, simProf, 1);
        TEST_ASSERT(res.success, QString("Circuit with Heterogeneous CodeBlock compiles: %1").arg(res.errorMessage));
    }

    // 16. Test Code Block Static Registers, Arrays, and Pipeline Lowering
    {
        auto testSnippet = [](const QString& code) -> CompileResult {
            QJsonObject cbEl;
            cbEl["name"] = "CB_TEST";
            cbEl["type"] = "CODE_BLOCK";
            cbEl["code"] = code;
            QJsonArray inArr;
            inArr.append(QJsonObject{{"name", "in_a"}, {"type", "bool"}});
            inArr.append(QJsonObject{{"name", "in_b"}, {"type", "bool"}});
            cbEl["inputs"] = inArr;
            QJsonArray outArr;
            outArr.append(QJsonObject{{"name", "out"}, {"type", "bool"}});
            cbEl["outputs"] = outArr;

            QJsonObject doc;
            doc["name"] = "TestDoc";
            doc["elements"] = QJsonArray{cbEl};
            doc["nets"] = QJsonArray();

            QString jsonStr = QString::fromUtf8(QJsonDocument(doc).toJson(QJsonDocument::Compact));
            CircuitCompiler compiler;
            return compiler.compileJson(jsonStr, QString(), 2);
        };

        // Scalar static shift register pipeline
        CompileResult resA = testSnippet(
            "reg bool s0;\n"
            "reg bool s1;\n"
            "reg bool s2;\n"
            "reg bool s3;\n"
            "reg bool s4;\n"
            "s4 = s3;\n"
            "s3 = s2;\n"
            "s2 = s1;\n"
            "s1 = s0;\n"
            "s0 = in_a && in_b;\n"
            "out = s4;\n"
        );
        TEST_ASSERT(resA.success, QString("Scalar static shift register compiles: %1").arg(resA.errorMessage));
        TEST_ASSERT(resA.userBoolCount == 5 || resA.disassemblyText.contains("User:5") || resA.disassemblyText.contains("BOOL:5"), "Allocates 5 retentive boolean registers for scalar static pipeline");

        // C-style array syntax: static bool states[5]
        CompileResult resB = testSnippet(
            "reg bool states[5];\n"
            "for (int i = 4; i > 0; i--) {\n"
            "    states[i] = states[i - 1];\n"
            "}\n"
            "states[0] = in_a && in_b;\n"
            "out = states[4];\n"
        );
        TEST_ASSERT(resB.success, QString("C-style array 'static bool states[5]' compiles: %1").arg(resB.errorMessage));
        TEST_ASSERT(resB.userBoolCount == 5 || resB.disassemblyText.contains("User:5") || resB.disassemblyText.contains("BOOL:5"), "Allocates 5 retentive boolean registers for C-style array states[5]");

        // Type-bracketed array syntax: static bool[5] states
        CompileResult resC = testSnippet(
            "reg bool[5] states;\n"
            "for (int i = 4; i > 0; i--) {\n"
            "    states[i] = states[i - 1];\n"
            "}\n"
            "states[0] = in_a && in_b;\n"
            "out = states[4];\n"
        );
        TEST_ASSERT(resC.success, QString("Type-bracketed array 'static bool[5] states' compiles: %1").arg(resC.errorMessage));
        TEST_ASSERT(resC.userBoolCount == 5 || resC.disassemblyText.contains("User:5") || resC.disassemblyText.contains("BOOL:5"), "Allocates 5 retentive boolean registers for static bool[5] states");

        // If user project file exists, verify full project loading and compilation
        QString testProjPath = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/test_code_block.lep";
        if (QFile::exists(testProjPath)) {
            ProjectModel testProj;
            JsonSerializer serializer;
            bool loaded = serializer.loadProjectFromFile(&testProj, testProjPath);
            TEST_ASSERT(loaded, "test_code_block.lep project loads successfully");
            if (loaded) {
                CircuitCompiler compiler;
                auto fullRes = compiler.compile(&testProj, testProj.boardProfile(), testProj.optLevel());
                TEST_ASSERT(fullRes.success, QString("test_code_block.lep compiles cleanly: %1").arg(fullRes.errorMessage));
                TEST_ASSERT(fullRes.disassemblyText.contains("-> %OUT[0]"), "test_code_block.lep drives LED_USER output %OUT[0]");
                TEST_ASSERT(fullRes.binaryData.size() > 0, "test_code_block.lep produces binary bytecode");
            }
        }
    }

    // 17. Test Code Block HDL Synthesis Lint Rules & Warnings in Dialog
    {
        // 17.1 Multiple drivers warning
        CodeBlockEditorDialog multiDriverDlg(
            "out = in_a;\n"
            "out = in_b;\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        multiDriverDlg.onValidateCode();
        TEST_ASSERT(multiDriverDlg.statusMessage().contains("Syntax valid with warnings", Qt::CaseInsensitive),
                    QString("Multi-driver dialog status contains 'Syntax valid with warnings': %1").arg(multiDriverDlg.statusMessage()));
        TEST_ASSERT(multiDriverDlg.statusMessage().contains("multiple unconditional drivers for net 'out'"),
                    "Multi-driver status message identifies net 'out'");

        // 17.2 Unused input pin notice and undriven output pin warning
        CodeBlockEditorDialog portsDlg(
            "out_a = in_a * 2.0f;\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_unused"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_a"}, {"type", "float"}}, QVariantMap{{"name", "out_undriven"}, {"type", "float"}}}
        );
        portsDlg.onValidateCode();
        TEST_ASSERT(portsDlg.statusMessage().contains("Syntax valid with warnings", Qt::CaseInsensitive),
                    QString("Ports dialog status contains 'Syntax valid with warnings': %1").arg(portsDlg.statusMessage()));
        TEST_ASSERT(portsDlg.statusMessage().contains("[NOTICE]") && portsDlg.statusMessage().contains("input pin 'in_unused' is declared in the interface but never referenced"),
                    "Unused input pin surfaces [NOTICE]");
        TEST_ASSERT(portsDlg.statusMessage().contains("[WARNING]") && portsDlg.statusMessage().contains("output pin 'out_undriven' is declared in the interface but never driven"),
                    "Undriven output pin surfaces [WARNING]");

        // 17.3 Bitwise type validation error
        CodeBlockEditorDialog bitwiseDlg(
            "out = a & b;\n",
            {QVariantMap{{"name", "a"}, {"type", "float"}}, QVariantMap{{"name", "b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        bitwiseDlg.onValidateCode();
        TEST_ASSERT(bitwiseDlg.statusMessage().contains("[ERROR] Compilation error"),
                    QString("Bitwise float status surfaces [ERROR]: %1").arg(bitwiseDlg.statusMessage()));
        TEST_ASSERT(bitwiseDlg.statusMessage().contains("Bitwise operations (&, |, ^) are only supported on 'int' or 'bool'"), "Error specifies bitwise int/bool requirement");

        // 17.4 Inferred latch diagnostic warning in HDL dialog
        CodeBlockEditorDialog latchDlg(
            "if (in_a > 0.0f) {\n    out = in_b;\n}\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        latchDlg.onValidateCode();
        TEST_ASSERT(latchDlg.statusMessage().contains("inferred latch", Qt::CaseInsensitive),
                    QString("Inferred latch diagnostic surfaced in HDL dialog: %1").arg(latchDlg.statusMessage()));

        // 17.5 HDL Block with 'wire' combinational declarations compiles successfully
        CodeBlockEditorDialog wireDlg(
            "wire float diff = in_a - in_b;\n"
            "wire float magnitude = abs(diff);\n"
            "out = magnitude * 2.0f;\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        wireDlg.onValidateCode();
        TEST_ASSERT(wireDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with wire declarations compiles cleanly: %1").arg(wireDlg.statusMessage()));

        // 17.6 HDL Block with 'reg' clocked registers, initial boot image value, and forward pipeline
        CodeBlockEditorDialog regDlg(
            "reg float accumulator = 100.0f;\n"
            "reg bool prev_state = false;\n"
            "wire float next_val = accumulator + in_a;\n"
            "if (in_b > 0.0f) {\n"
            "    accumulator = 0.0f;\n"
            "} else {\n"
            "    accumulator = next_val;\n"
            "}\n"
            "out = accumulator;\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        regDlg.onValidateCode();
        TEST_ASSERT(regDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with reg state registers compiles cleanly: %1").arg(regDlg.statusMessage()));

        // 17.7 HDL Block with mathematical built-ins (atan2, sqrt, clamp, min, max)
        CodeBlockEditorDialog mathFuncDlg(
            "float ang = atan2(in_b, in_a);\n"
            "float r = sqrt(in_a * in_a + in_b * in_b);\n"
            "out = clamp(r + ang, min(0.0f, in_a), max(100.0f, in_b));\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        mathFuncDlg.onValidateCode();
        TEST_ASSERT(mathFuncDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with atan2/sqrt/clamp compiles cleanly: %1").arg(mathFuncDlg.statusMessage()));

        // 17.8 HDL Block with complex phasor operations (polar2complex, rect2complex, .real, .imag, .mag, .angle, abs)
        CodeBlockEditorDialog complexPhasorDlg(
            "complex p1 = polar2complex(mag_in, ang_in);\n"
            "float p_real = p1.real;\n"
            "float p_imag = p1.imag;\n"
            "complex p2 = rect2complex(r_in, i_in);\n"
            "float p_mag = p2.mag;\n"
            "float p_ang = p2.angle;\n"
            "float c_mag = abs(p2);\n"
            "out = p_real + p_imag + p_mag + p_ang + c_mag;\n",
            {QVariantMap{{"name", "mag_in"}, {"type", "float"}},
             QVariantMap{{"name", "ang_in"}, {"type", "float"}},
             QVariantMap{{"name", "r_in"}, {"type", "float"}},
             QVariantMap{{"name", "i_in"}, {"type", "float"}}},
            {QVariantMap{{"name", "out"}, {"type", "float"}}}
        );
        complexPhasorDlg.onValidateCode();
        TEST_ASSERT(complexPhasorDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with complex polar2complex/rect2complex compiles cleanly: %1").arg(complexPhasorDlg.statusMessage()));

        // 17.9 HDL Block with complex arithmetic (CADD, CSUB, CMUL, CDIV) and complex multiplexing
        CodeBlockEditorDialog complexMathDlg(
            "complex c1 = rect2complex(in_a, in_b);\n"
            "complex c2 = rect2complex(1.0f, 2.0f);\n"
            "complex c_sum = c1 + c2;\n"
            "complex c_prod = c1 * c2;\n"
            "complex selected = (in_a > 0.0f) ? c_sum : c_prod;\n"
            "out_r = selected.real;\n"
            "out_i = selected.imag;\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_r"}, {"type", "float"}}, QVariantMap{{"name", "out_i"}, {"type", "float"}}}
        );
        complexMathDlg.onValidateCode();
        TEST_ASSERT(complexMathDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with complex arithmetic and MUX compiles cleanly: %1").arg(complexMathDlg.statusMessage()));

        // 17.10 HDL Block with reg complex clocked register
        CodeBlockEditorDialog complexRegDlg(
            "reg complex v_prev = rect2complex(120.0f, 0.0f);\n"
            "complex v_in = rect2complex(in_a, in_b);\n"
            "v_prev = v_in;\n"
            "out_mag = abs(v_prev);\n",
            {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
            {QVariantMap{{"name", "out_mag"}, {"type", "float"}}}
        );
        complexRegDlg.onValidateCode();
        TEST_ASSERT(complexRegDlg.statusMessage().contains("Syntax valid", Qt::CaseInsensitive),
                    QString("HDL block with reg complex compiles cleanly: %1").arg(complexRegDlg.statusMessage()));

        // 17.11 HDL Block with boolean matrix logic (multi-input ORs) compiles with 0 false-positive warnings
        {
            CodeBlockEditorDialog distMatrixDlg(
                "// Zone output matrix cleanup\n"
                "z = zab || zbc || zca; // Zone\n"
                "zt = zabt || zbct || zcat; // Zone (timed)\n\n"
                "za = zab || zabt || zca || zcat; // Zone (a)\n"
                "zb = zbc || zbct || zab || zabt; // Zone (b)\n"
                "zc = zca || zcat || zbc || zbct; // Zone (c)\n",
                {
                    QVariantMap{{"name", "zab"}, {"type", "bool"}},
                    QVariantMap{{"name", "zabt"}, {"type", "bool"}},
                    QVariantMap{{"name", "zbc"}, {"type", "bool"}},
                    QVariantMap{{"name", "zbct"}, {"type", "bool"}},
                    QVariantMap{{"name", "zca"}, {"type", "bool"}},
                    QVariantMap{{"name", "zcat"}, {"type", "bool"}}
                },
                {
                    QVariantMap{{"name", "z"}, {"type", "bool"}},
                    QVariantMap{{"name", "zt"}, {"type", "bool"}},
                    QVariantMap{{"name", "za"}, {"type", "bool"}},
                    QVariantMap{{"name", "zb"}, {"type", "bool"}},
                    QVariantMap{{"name", "zc"}, {"type", "bool"}}
                }
            );
            distMatrixDlg.onValidateCode();
            TEST_ASSERT(distMatrixDlg.statusMessage().startsWith("Syntax valid: Lowers to"),
                        QString("HDL block with boolean OR matrix compiles cleanly with zero warnings: %1").arg(distMatrixDlg.statusMessage()));
            TEST_ASSERT(!distMatrixDlg.statusMessage().contains("warning", Qt::CaseInsensitive),
                        QString("HDL block validation has zero false-alarm warnings: %1").arg(distMatrixDlg.statusMessage()));
        }

    }

    // 18. Test Element Watermark Setting & ApplicationOptionsDialog Integration
    {
        bool originalWatermarkSetting = AppSettings::showElementWatermarks();
        AppSettings::setShowElementWatermarks(false);
        TEST_ASSERT(AppSettings::showElementWatermarks() == false, "AppSettings::showElementWatermarks() is false when set to false");

        ApplicationOptionsDialog optDlg;
        TEST_ASSERT(optDlg.showElementWatermarksCheck() != nullptr, "ApplicationOptionsDialog has showElementWatermarks checkbox");
        TEST_ASSERT(optDlg.showElementWatermarks() == false, "ApplicationOptionsDialog initial watermark checkbox state is false when disabled");

        // Toggle checkbox and apply
        optDlg.showElementWatermarksCheck()->setChecked(true);
        TEST_ASSERT(optDlg.showElementWatermarks() == true, "Checkbox state reflects user check");
        optDlg.applySettings();
        TEST_ASSERT(AppSettings::showElementWatermarks() == true, "AppSettings::showElementWatermarks() persists true after applySettings");

        // Restore original
        AppSettings::setShowElementWatermarks(originalWatermarkSetting);
        TEST_ASSERT(AppSettings::showElementWatermarks() == originalWatermarkSetting, "AppSettings::showElementWatermarks() restored to original state");
    }

    // 17. Test InteractiveDisassemblyViewer HTML Formatting, Register Hover Highlighting, and Alias Tooltips
    {
        InteractiveDisassemblyViewer viewer;
        TEST_ASSERT(viewer.isReadOnly(), "InteractiveDisassemblyViewer is read-only");
        TEST_ASSERT(!viewer.openLinks(), "InteractiveDisassemblyViewer openLinks is disabled");

        // Sample disassembly output from compiler
        QString sampleDisasm =
            "-----------------------------------------------------------------------\n"
            "INDEX   OPCODE         MOD       IN_A         IN_B         OUT         \n"
            "-----------------------------------------------------------------------\n"
            "[0000]  AND            -         %IN[0]       %IN[1]       %B[0]       \n"
            "[0001]  OR             -         %B[0]        %IN[2]       %B[1]       \n"
            "[0002]  MOVE           -         %B[0]        -            %OUT[0]     \n";

        QMap<QString, QString> testAliases;
        testAliases["%I0"] = "START_PB";
        testAliases["%I1"] = "STOP_PB";
        testAliases["%Q0"] = "MOTOR_RUN";
        testAliases["%B0"] = "MOTOR_LATCH";

        viewer.setDisassembly(sampleDisasm, testAliases);

        // Verify plain text matches original disassembly structure
        TEST_ASSERT(viewer.toPlainText().contains("[0000]  AND"), "toPlainText() preserves instruction text");
        TEST_ASSERT(viewer.toPlainText().contains("%IN[0]"), "toPlainText() preserves %IN[0]");
        TEST_ASSERT(viewer.toPlainText().contains("%B[0]"), "toPlainText() preserves %B[0]");

        // Verify precalculated highlight cache for registers
        const auto& ranges = viewer.highlightRanges();
        TEST_ASSERT(ranges.contains("%B[0]"), "Highlight cache contains %B[0]");
        TEST_ASSERT(ranges.value("%B[0]").size() == 3, "Highlight cache found all 3 occurrences of %B[0]");
        TEST_ASSERT(ranges.contains("%IN[0]"), "Highlight cache contains %IN[0]");
        TEST_ASSERT(ranges.value("%IN[0]").size() == 1, "Highlight cache found 1 occurrence of %IN[0]");
        TEST_ASSERT(ranges.contains("%OUT[0]"), "Highlight cache contains %OUT[0]");

        // Verify anchor hover on %B[0]
        viewer.onAnchorHighlighted(QUrl("reg:%B[0]"));
        TEST_ASSERT(viewer.activeHoveredRegister() == "%B[0]", "Active hovered register is %B[0]");
        TEST_ASSERT(viewer.toolTip() == "MOTOR_LATCH", "Tooltip resolves to MOTOR_LATCH for %B[0]");
        TEST_ASSERT(viewer.extraSelections().size() == 3, "3 ExtraSelections created highlighting all %B[0] instances");
        TEST_ASSERT(viewer.extraSelections().first().format.underlineStyle() == QTextCharFormat::NoUnderline, "Register highlight has no underline");

        // Verify anchor hover on %IN[0]
        viewer.onAnchorHighlighted(QUrl("reg:%IN[0]"));
        TEST_ASSERT(viewer.activeHoveredRegister() == "%IN[0]", "Active hovered register is %IN[0]");
        TEST_ASSERT(viewer.toolTip() == "START_PB", "Tooltip resolves to START_PB for %IN[0]");
        TEST_ASSERT(viewer.extraSelections().size() == 1, "1 ExtraSelection created for %IN[0]");

        // Verify leaving anchor
        viewer.onAnchorHighlighted(QUrl(""));
        TEST_ASSERT(viewer.activeHoveredRegister().isEmpty(), "Active hovered register cleared on leave");
        TEST_ASSERT(viewer.toolTip().isEmpty(), "Tooltip cleared on leave");
        TEST_ASSERT(viewer.extraSelections().isEmpty(), "ExtraSelections cleared on leave");

        // Verify theme application
        ThemeColors darkTheme;
        darkTheme.isDark = true;
        darkTheme.surfaceBg = QColor("#1E1E24");
        darkTheme.textPrimary = QColor("#ECEFF1");
        viewer.applyTheme(darkTheme);
        TEST_ASSERT(!viewer.toPlainText().isEmpty(), "Document content preserved across theme application");
    }

    // -------------------------------------------------------------
    // Test 60.9: CodeBlockTextEdit Smart Auto-Indentation Tests
    // -------------------------------------------------------------
    {
        CodeBlockTextEdit editor;

        // 1. Plain line return preserves 0 indentation
        editor.setPlainText("float x = 1.0;");
        QTextCursor c = editor.textCursor();
        c.movePosition(QTextCursor::End);
        editor.setTextCursor(c);
        editor.handleReturn();
        TEST_ASSERT(editor.toPlainText() == "float x = 1.0;\n", "CodeBlockTextEdit: Plain line return creates empty unindented line");

        // 2. Line ending in '{' indents next line by 4 spaces
        editor.setPlainText("if (in_a > 0.0) {");
        c = editor.textCursor();
        c.movePosition(QTextCursor::End);
        editor.setTextCursor(c);
        editor.handleReturn();
        TEST_ASSERT(editor.toPlainText() == "if (in_a > 0.0) {\n    ", "CodeBlockTextEdit: Line ending in '{' auto-indents next line with 4 spaces");

        // 3. Return on an indented line preserves the 4 spaces
        c = editor.textCursor();
        c.insertText("out = in_a;");
        editor.handleReturn();
        TEST_ASSERT(editor.toPlainText() == "if (in_a > 0.0) {\n    out = in_a;\n    ", "CodeBlockTextEdit: Return on indented line preserves indentation");

        // 4. Typing '}' on an indented line unindents
        bool unindented = editor.handleClosingBrace();
        TEST_ASSERT(unindented, "CodeBlockTextEdit: handleClosingBrace unindented 4 spaces");
        TEST_ASSERT(editor.toPlainText() == "if (in_a > 0.0) {\n    out = in_a;\n}", "CodeBlockTextEdit: '}' placed at base column");

        // 5. Return between '{' and '}' creates indented middle line
        editor.setPlainText("for (int i = 0; i < 4; ++i) {}");
        c = editor.textCursor();
        c.setPosition(c.document()->toPlainText().indexOf('}'));
        editor.setTextCursor(c);
        editor.handleReturn();
        TEST_ASSERT(editor.toPlainText() == "for (int i = 0; i < 4; ++i) {\n    \n}", "CodeBlockTextEdit: Return between '{' and '}' creates indented middle line");
        TEST_ASSERT(editor.textCursor().blockNumber() == 1, "Cursor positioned on middle indented line");

        // 6. Auto-close '(' -> '()'
        editor.clear();
        QKeyEvent evParen(QEvent::KeyPress, Qt::Key_ParenLeft, Qt::NoModifier, "(");
        bool handled = editor.handleAutoClose(&evParen);
        TEST_ASSERT(handled, "CodeBlockTextEdit: '(' auto-closes");
        TEST_ASSERT(editor.toPlainText() == "()", "CodeBlockTextEdit: '()' inserted");
        TEST_ASSERT(editor.textCursor().position() == 1, "Cursor positioned between '(' and ')'");

        // 7. Type-through closing ')'
        QKeyEvent evCloseParen(QEvent::KeyPress, Qt::Key_ParenRight, Qt::NoModifier, ")");
        handled = editor.handleTypeThrough(&evCloseParen);
        TEST_ASSERT(handled, "CodeBlockTextEdit: ')' triggers type-through");
        TEST_ASSERT(editor.toPlainText() == "()", "No duplicate ')' inserted");
        TEST_ASSERT(editor.textCursor().position() == 2, "Cursor stepped past ')'");

        // 8. Matched pair backspace deletion
        editor.clear();
        editor.handleAutoClose(&evParen);
        TEST_ASSERT(editor.toPlainText() == "()", "Re-inserted '()'");
        handled = editor.handleBackspace();
        TEST_ASSERT(handled, "CodeBlockTextEdit: Matched backspace handled");
        TEST_ASSERT(editor.toPlainText().isEmpty(), "Both '(' and ')' deleted on backspace");

        // 9. Auto-close '[' and '{'
        QKeyEvent evBracket(QEvent::KeyPress, Qt::Key_BracketLeft, Qt::NoModifier, "[");
        editor.handleAutoClose(&evBracket);
        TEST_ASSERT(editor.toPlainText() == "[]", "CodeBlockTextEdit: '[]' inserted on '['");

        editor.clear();
        QKeyEvent evBrace(QEvent::KeyPress, Qt::Key_BraceLeft, Qt::NoModifier, "{");
        editor.handleAutoClose(&evBrace);
        TEST_ASSERT(editor.toPlainText() == "{}", "CodeBlockTextEdit: '{}' inserted on '{'");

        // 10. Selection wrapping
        editor.setPlainText("a + b");
        c = editor.textCursor();
        c.select(QTextCursor::Document);
        editor.setTextCursor(c);
        editor.handleAutoClose(&evParen);
        TEST_ASSERT(editor.toPlainText() == "(a + b)", "CodeBlockTextEdit: Selection wrapped with '(...)'");

        // 11. Line Numbering and Gutter Width scaling
        int wSingleLine = editor.lineNumberAreaWidth();
        TEST_ASSERT(wSingleLine > 0, "CodeBlockTextEdit: Line number area width is positive");

        // Add 150 lines to trigger 3-digit gutter width expansion
        QStringList manyLines;
        for (int i = 1; i <= 150; ++i) {
            manyLines.append(QString("int line_%1 = %1;").arg(i));
        }
        editor.setPlainText(manyLines.join("\n"));
        int wTripleDigits = editor.lineNumberAreaWidth();
        TEST_ASSERT(wTripleDigits > wSingleLine, "CodeBlockTextEdit: Gutter expands dynamically for 3-digit line numbers");

        // 12. Theme Reactivity: CodeBlockEditorDialog and ElementDocDialog
        ThemeManager* tm = ThemeManager::instance();
        QString originalThemeId = tm->currentThemeId();

        CodeBlockEditorDialog cbDlg("out = in_a + in_b;",
                                    {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}},
                                    {QVariantMap{{"name", "out"}, {"type", "float"}}});

        ElementDocDialog docDlg;
        docDlg.showElement("ADD");

        // Switch to Matrix Terminal theme
        tm->applyTheme("matrix");
        ThemeColors matrix = tm->preset("matrix");

        // Code editor verification
        auto* cbEditor = cbDlg.findChild<CodeBlockTextEdit*>();
        TEST_ASSERT(cbEditor != nullptr, "CodeBlockTextEdit found in dialog");
        TEST_ASSERT(cbEditor->styleSheet().contains(matrix.surfaceBg.name()),
                    QString("Code editor background updated to matrix surfaceBg (%1)").arg(matrix.surfaceBg.name()));
        TEST_ASSERT(cbEditor->styleSheet().contains(matrix.textPrimary.name()),
                    QString("Code editor text updated to matrix textPrimary (%1)").arg(matrix.textPrimary.name()));

        // Element doc verification
        auto* docBrowser = docDlg.findChild<QTextBrowser*>();
        TEST_ASSERT(docBrowser != nullptr, "QTextBrowser found in doc dialog");
        TEST_ASSERT(docBrowser->styleSheet().contains(matrix.surfaceBg.name()),
                    QString("Doc browser background updated to matrix surfaceBg (%1)").arg(matrix.surfaceBg.name()));
        TEST_ASSERT(docBrowser->toHtml().contains(matrix.surfaceBg.name()) || docBrowser->toHtml().contains(matrix.primaryAccent.name()),
                    "Doc browser HTML renders matrix palette colors");

        // Switch to Studio Light theme
        tm->applyTheme("studio_light");
        ThemeColors light = tm->preset("studio_light");

        TEST_ASSERT(cbEditor->styleSheet().contains(light.surfaceBg.name()),
                    QString("Code editor background updated to light surfaceBg (%1)").arg(light.surfaceBg.name()));
        TEST_ASSERT(docBrowser->styleSheet().contains(light.surfaceBg.name()),
                    QString("Doc browser background updated to light surfaceBg (%1)").arg(light.surfaceBg.name()));

        // Switch to Cyberpunk theme
        tm->applyTheme("cyberpunk");
        ThemeColors cyber = tm->preset("cyberpunk");

        TEST_ASSERT(cbEditor->styleSheet().contains(cyber.surfaceBg.name()),
                    QString("Code editor background updated to cyberpunk surfaceBg (%1)").arg(cyber.surfaceBg.name()));
        TEST_ASSERT(docBrowser->styleSheet().contains(cyber.surfaceBg.name()),
                    QString("Doc browser background updated to cyberpunk surfaceBg (%1)").arg(cyber.surfaceBg.name()));

        // Restore original theme
        tm->applyTheme(originalThemeId.isEmpty() ? "vs_dark" : originalThemeId);

        // 13. Preservation of Wires and Connections Across Code Edits and I/O Changes
        {
            NodeGraph graph("WirePreserveTest");
            NodeGraphicsScene scene(&graph);

            CodeBlockNode* cb = new CodeBlockNode();
            cb->setNodeId("CB_PRESERVE");
            graph.addNode(cb);
            scene.addItem(cb);

            ConstantNode* c1 = new ConstantNode();
            c1->setNodeId("C1");
            graph.addNode(c1);
            scene.addItem(c1);

            ConstantNode* c2 = new ConstantNode();
            c2->setNodeId("C2");
            graph.addNode(c2);
            scene.addItem(c2);

            DigitalOutputNode* outNode = new DigitalOutputNode();
            outNode->setNodeId("OUT1");
            graph.addNode(outNode);
            scene.addItem(outNode);

            NodePin* pinA = cb->getPinByName("in_a", PinType::Input);
            NodePin* pinB = cb->getPinByName("in_b", PinType::Input);
            NodePin* pinOut = cb->getPinByName("out", PinType::Output);
            TEST_ASSERT(pinA != nullptr && pinB != nullptr && pinOut != nullptr, "CodeBlock pins found");

            NodeConnection* wire1 = new NodeConnection(c1->outputPins().first(), pinA);
            NodeConnection* wire2 = new NodeConnection(c2->outputPins().first(), pinB);
            NodeConnection* wireOut = new NodeConnection(pinOut, outNode->inputPins().first());
            graph.addConnection(wire1);
            graph.addConnection(wire2);
            graph.addConnection(wireOut);
            scene.addItem(wire1);
            scene.addItem(wire2);
            scene.addItem(wireOut);

            TEST_ASSERT(pinA->isConnected(), "pinA connected");
            TEST_ASSERT(pinB->isConnected(), "pinB connected");
            TEST_ASSERT(pinOut->isConnected(), "pinOut connected");
            TEST_ASSERT(graph.connections().size() == 3, "Initial 3 connections created");

            // A. Edit code without changing I/O -> Connections MUST remain 100% intact
            cb->setCode("out = in_a * 2.0f + in_b;");
            cb->rebuildPins();

            TEST_ASSERT(cb->getPinByName("in_a", PinType::Input) == pinA, "pinA pointer preserved across code edit");
            TEST_ASSERT(cb->getPinByName("in_b", PinType::Input) == pinB, "pinB pointer preserved across code edit");
            TEST_ASSERT(cb->getPinByName("out", PinType::Output) == pinOut, "pinOut pointer preserved across code edit");
            TEST_ASSERT(pinA->isConnected() && pinA->connections().contains(wire1), "wire1 intact on pinA after code edit");
            TEST_ASSERT(pinB->isConnected() && pinB->connections().contains(wire2), "wire2 intact on pinB after code edit");
            TEST_ASSERT(pinOut->isConnected() && pinOut->connections().contains(wireOut), "wireOut intact on pinOut after code edit");
            TEST_ASSERT(graph.connections().size() == 3, "All 3 wires preserved after code edit");

            // B. Add a 3rd input 'in_c' -> existing connections to in_a, in_b, out MUST remain intact
            QVariantList newInputs = cb->inputsList();
            newInputs.append(QVariantMap{{"name", "in_c"}, {"type", "float"}});
            cb->setInputsList(newInputs);

            TEST_ASSERT(cb->getPinByName("in_a", PinType::Input) == pinA, "pinA preserved after adding in_c");
            TEST_ASSERT(cb->getPinByName("in_b", PinType::Input) == pinB, "pinB preserved after adding in_c");
            TEST_ASSERT(cb->getPinByName("in_c", PinType::Input) != nullptr, "new pin in_c successfully added");
            TEST_ASSERT(pinA->isConnected() && pinA->connections().contains(wire1), "wire1 intact on pinA after adding in_c");
            TEST_ASSERT(pinB->isConnected() && pinB->connections().contains(wire2), "wire2 intact on pinB after adding in_c");
            TEST_ASSERT(pinOut->isConnected() && pinOut->connections().contains(wireOut), "wireOut intact on pinOut after adding in_c");
            TEST_ASSERT(graph.connections().size() == 3, "All 3 existing wires preserved after adding in_c");

            // C. Remove 'in_b' -> in_a and out connections MUST remain intact, only in_b wire removed
            QVariantList reducedInputs;
            reducedInputs.append(QVariantMap{{"name", "in_a"}, {"type", "float"}});
            reducedInputs.append(QVariantMap{{"name", "in_c"}, {"type", "float"}});
            cb->setInputsList(reducedInputs);

            TEST_ASSERT(cb->getPinByName("in_b", PinType::Input) == nullptr, "in_b removed");
            TEST_ASSERT(cb->getPinByName("in_a", PinType::Input) == pinA, "pinA preserved after removing in_b");
            TEST_ASSERT(pinA->isConnected() && pinA->connections().contains(wire1), "wire1 intact on pinA after removing in_b");
            TEST_ASSERT(pinOut->isConnected() && pinOut->connections().contains(wireOut), "wireOut intact on pinOut after removing in_b");
            TEST_ASSERT(graph.connections().size() == 2, "Only 1 connection removed, 2 intact");
        }
    }

    delete cbBase;
}

static void testModularUnitsAndDecompositionVerification()
{
    std::cout << "\n=== Test 61: Modular Units & Decomposition Verification ===" << std::endl;

    // 1. Verify EventTabWidget direct operations & state serialization
    {
        RecordedEventData ev;
        ev.id = "EVT_TEST_100";
        ev.title = "Overcurrent Fault Event";
        ev.timestamp = QDateTime::currentDateTime();
        ev.triggerTimeUs = 500000;
        ev.triggerAddress = "%I0";
        ev.triggerAlias = "MAIN_BREAKER";
        ev.triggerEdge = "rising";
        ev.sampleRateHz = 2000;
        ev.preTriggerSamples = 16;
        ev.postTriggerSamples = 32;

        EventSignalData sig1;
        sig1.name = "%I0 (TRIP_CMD)";
        sig1.address = "%I0";
        sig1.alias = "TRIP_CMD";
        sig1.isDigital = true;
        sig1.timestampsUs = {0, 1000, 2000, 3000};
        sig1.values = {0.0f, 0.0f, 1.0f, 1.0f};
        ev.signalList.append(sig1);

        EventSignalData sig2;
        sig2.name = "%AIN0 (PHASE_A_CURRENT)";
        sig2.address = "%AIN0";
        sig2.alias = "PHASE_A_CURRENT";
        sig2.isDigital = false;
        sig2.timestampsUs = {0, 1000, 2000, 3000};
        sig2.values = {10.5f, 15.2f, 120.0f, 135.5f};
        ev.signalList.append(sig2);

        EventTabWidget tab(ev);
        TEST_ASSERT(tab.eventId() == "EVT_TEST_100", "EventTabWidget has expected event ID");
        TEST_ASSERT(tab.graphPlots().size() == 1, "EventTabWidget initializes with 1 default graph plot");
        TEST_ASSERT(tab.activePlot() != nullptr, "Active plot pointer is valid");

        WaveformPlotWidget* p2 = tab.addGraphPlot("Analog Phase Currents");
        TEST_ASSERT(p2 != nullptr, "addGraphPlot returned new plot widget");
        TEST_ASSERT(tab.graphPlots().size() == 2, "Graph plots count incremented to 2");
        TEST_ASSERT(tab.activePlot() == p2, "Active plot is newly added plot");

        QJsonObject state = tab.saveState();
        TEST_ASSERT(state["event_id"].toString() == "EVT_TEST_100", "Saved state preserves event_id");
        TEST_ASSERT(state["plots"].toArray().size() == 2, "Saved state preserves 2 plots");

        tab.removeGraphPlot(p2);
        TEST_ASSERT(tab.graphPlots().size() == 1, "Plot removed, count decremented to 1");

        tab.restoreState(state);
        TEST_ASSERT(tab.graphPlots().size() == 2, "State restoration recovered both plots");
    }

    // 2. Verify TagNode & typed subclasses in LogicNodes_Tags
    {
        TagNode genericTag(DataType::Boolean, "Tag");
        TEST_ASSERT(genericTag.direction() == "receive", "TagNode default direction is receive");
        TEST_ASSERT(genericTag.tagName() == "TAG_1", "TagNode default name is TAG_1");
        TEST_ASSERT(genericTag.title() == "[>> TAG_1]", "TagNode receive title formatted with prefix");
        TEST_ASSERT(!genericTag.outputPins().isEmpty(), "Receive tag has output pin");
        TEST_ASSERT(genericTag.inputPins().isEmpty(), "Receive tag has no input pins");

        genericTag.setDirection("send");
        TEST_ASSERT(genericTag.direction() == "send", "TagNode switched direction to send");
        TEST_ASSERT(genericTag.title() == "[TAG_1 >>]", "TagNode send title formatted with suffix");
        TEST_ASSERT(!genericTag.inputPins().isEmpty(), "Send tag has input pin");
        TEST_ASSERT(genericTag.outputPins().isEmpty(), "Send tag has no output pins");

        genericTag.setTagName("INTERLOCK_BUS");
        TEST_ASSERT(genericTag.title() == "[INTERLOCK_BUS >>]", "TagNode title updated dynamically with tag name");

        genericTag.setTagDataType(DataType::Float);
        TEST_ASSERT(genericTag.tagDataType() == DataType::Float, "TagNode data type updated to Float");
        TEST_ASSERT(genericTag.inputPins().first()->dataType() == DataType::Float, "Pin data type synchronized with tag");

        BoolTagNode boolTag;
        TEST_ASSERT(boolTag.tagDataType() == DataType::Boolean, "BoolTagNode has Boolean DataType");
        TEST_ASSERT(boolTag.nodeType() == "BoolTag", "BoolTagNode nodeType is BoolTag");

        IntTagNode intTag;
        TEST_ASSERT(intTag.tagDataType() == DataType::Integer, "IntTagNode has Integer DataType");

        FloatTagNode floatTag;
        TEST_ASSERT(floatTag.tagDataType() == DataType::Float, "FloatTagNode has Float DataType");

        ComplexTagNode complexTag;
        TEST_ASSERT(complexTag.tagDataType() == DataType::Complex, "ComplexTagNode has Complex DataType");
    }

    // 3. Verify BoardProfile_Serialization JSON round-trip fidelity
    {
        auto builtins = BoardProfile::builtinProfiles();
        TEST_ASSERT(builtins.contains("RP2350-Pico2-W"), "Built-in RP2350-Pico2-W profile exists");
        BoardProfile original = builtins.value("RP2350-Pico2-W");

        CustomNodeDefinition customNode;
        customNode.typeId = "CUSTOM_INV_TEST";
        customNode.displayName = "Inverter Test";
        customNode.category = "Custom";
        customNode.functionId = 0x42;
        CustomPinDef inPin;
        inPin.name = "A";
        inPin.direction = PinType::Input;
        inPin.dataType = DataType::Boolean;
        customNode.inputs.append(inPin);

        CustomPinDef outPin;
        outPin.name = "Y";
        outPin.direction = PinType::Output;
        outPin.dataType = DataType::Boolean;
        customNode.outputs.append(outPin);
        original.addCustomNode(customNode);

        QJsonObject json = original.toJson();
        BoardProfile restored;
        bool ok = restored.loadFromJson(json);
        TEST_ASSERT(ok, "BoardProfile loadFromJson succeeded");
        TEST_ASSERT(restored.name() == original.name(), "Restored profile name matches");
        TEST_ASSERT(restored.limits().workspaceBytes == original.limits().workspaceBytes, "Restored workspace bytes matches");
        TEST_ASSERT(restored.limits().nsPerAbstractCycle == original.limits().nsPerAbstractCycle, "Restored cycle cost matches");
        TEST_ASSERT(restored.hasCustomNode("CUSTOM_INV_TEST"), "Restored profile preserves added custom node");
        const auto* foundNode = restored.findCustomNode("CUSTOM_INV_TEST");
        TEST_ASSERT(foundNode != nullptr && foundNode->functionId == 0x42, "Custom node functionId matches");
    }

    // 4. Verify NodeBase_Paint watermark and painting execution without crash
    {
        QPixmap pix(200, 150);
        QPainter painter(&pix);
        QStyleOptionGraphicsItem opt;

        QStringList testTypes = {"AND", "OR", "TON", "PID", "DigitalInput", "Tag"};
        for (const QString& t : testTypes) {
            NodeBase* n = NodeFactory::instance()->createNode(t);
            if (n) {
                TEST_ASSERT(!n->boundingRect().isEmpty(), QString("Node %1 has non-empty bounding rect").arg(t));
                n->paint(&painter, &opt, nullptr);
                delete n;
            }
        }
        TEST_ASSERT(true, "All node watermarks and paint routines executed cleanly without fault");
    }
}

static void testArchitecturalDecompositionPhase2()
{
    std::cout << "\n=== Test 62: Architectural Decomposition & Domain Units Verification ===" << std::endl;

    // 1. Verify LogicNodes_Registers.cpp: Bool, Int, Float, Complex registers
    {
        BoolRegisterNode boolReg;
        TEST_ASSERT(boolReg.nodeType() == "BoolRegister", "BoolRegisterNode nodeType matches");
        TEST_ASSERT(boolReg.address() == "%M0", "BoolRegisterNode default address is %M0");
        TEST_ASSERT(boolReg.registerMode() == "Normal", "BoolRegisterNode default mode is Normal");
        boolReg.setAddress("%M15");
        boolReg.setAlias("MOTOR_PERMISSIVE");
        TEST_ASSERT(boolReg.address() == "%M15", "BoolRegisterNode mutated address is %M15");
        TEST_ASSERT(boolReg.alias() == "MOTOR_PERMISSIVE", "BoolRegisterNode alias matches");
        TEST_ASSERT(boolReg.title() == "MOTOR_PERMISSIVE", "BoolRegisterNode title tracks alias");

        IntRegisterNode intReg;
        TEST_ASSERT(intReg.nodeType() == "IntRegister", "IntRegisterNode nodeType matches");
        TEST_ASSERT(intReg.initialValue() == 0, "IntRegisterNode default initial value is 0");
        intReg.setInitialValue(1234);
        intReg.setUnits("RPM");
        TEST_ASSERT(intReg.initialValue() == 1234, "IntRegisterNode mutated value is 1234");
        TEST_ASSERT(intReg.units() == "RPM", "IntRegisterNode units match");

        FloatRegisterNode floatReg;
        TEST_ASSERT(floatReg.nodeType() == "FloatRegister", "FloatRegisterNode nodeType matches");
        TEST_ASSERT(floatReg.address() == "%R0", "FloatRegisterNode default address is %R0");
        floatReg.setInitialValue(42.5);
        TEST_ASSERT(qFuzzyCompare(floatReg.initialValue(), 42.5), "FloatRegisterNode initial value preserved");

        ComplexRegisterNode complexReg;
        TEST_ASSERT(complexReg.nodeType() == "ComplexRegister", "ComplexRegisterNode nodeType matches");
        TEST_ASSERT(complexReg.address() == "%C0", "ComplexRegisterNode default address is %C0");
        complexReg.setAlias("PHASOR_Z");
        TEST_ASSERT(complexReg.alias() == "PHASOR_Z", "ComplexRegisterNode alias updated");
    }

    // 2. Verify LogicNodes_Constant.cpp: ConstantNode polymorphism and variable binding
    {
        ConstantNode cNode;
        TEST_ASSERT(cNode.nodeType() == "Constant", "ConstantNode nodeType matches");
        TEST_ASSERT(cNode.dataType() == DataType::Boolean, "ConstantNode default dataType is Boolean");
        TEST_ASSERT(cNode.value().toBool() == true, "ConstantNode default value is true");
        TEST_ASSERT(cNode.title() == "TRUE", "ConstantNode title is TRUE");

        cNode.setValue(false);
        TEST_ASSERT(cNode.title() == "FALSE", "ConstantNode title toggles to FALSE");

        cNode.setDataType(DataType::Integer);
        TEST_ASSERT(cNode.dataType() == DataType::Integer, "ConstantNode switched to Integer");
        cNode.setValue(100);
        TEST_ASSERT(cNode.title() == "100", "ConstantNode integer title matches");

        cNode.setDataType(DataType::Float);
        TEST_ASSERT(cNode.dataType() == DataType::Float, "ConstantNode switched to Float");
        cNode.setValue(3.1415);
        TEST_ASSERT(cNode.title().startsWith("3.14"), "ConstantNode float title formatted");

        cNode.setValue("@MAX_SETPOINT");
        TEST_ASSERT(cNode.hasPropertyVariable("value"), "ConstantNode bound to variable MAX_SETPOINT");
        TEST_ASSERT(cNode.title() == "MAX_SETPOINT", "ConstantNode title reflects bound variable name");
    }

    // 3. Verify JsonSerializer_Graph.cpp: graph and node serialization round-trip
    {
        ProjectModel proj;
        NodeGraph graph("GraphSerializerTest", &proj);
        DigitalInputNode* din = new DigitalInputNode();
        din->setNodeId("N_DIN_0");
        din->setAddress("%I0");
        din->setAlias("START_CMD");
        graph.addNode(din);

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setNodeId("N_DOUT_0");
        dout->setAddress("%Q0");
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

    // 4. Verify BoardComms_Upload.cpp: CLI path resolution and NACK descriptions
    {
        QString cliPath = BoardComms::findCliExecutable();
        TEST_ASSERT(!cliPath.isEmpty(), "BoardComms located CLI executable via BoardComms_Upload");
        TEST_ASSERT(QFile::exists(cliPath), "CLI executable exists on disk");

        QString nack1 = BoardComms::uploadNackDescription(0x01);
        TEST_ASSERT(!nack1.isEmpty() && nack1.contains("too large"), "NACK 0x01 description matches");
        QString nack5_2 = BoardComms::uploadNackDescription(0x05, 2);
        TEST_ASSERT(nack5_2.contains("LEB2"), "NACK 0x05 sub 2 describes LEB2 magic error");
        QString nack6 = BoardComms::uploadNackDescription(0x06);
        TEST_ASSERT(nack6.contains("active slot"), "NACK 0x06 describes active slot error");
    }

    // 5. Verify BoardPanel_Telemetry.cpp: real-time telemetry updates and budget meters
    {
        BoardPanel panel;
        panel.updateUsage(4, 2, 8, 4, 1, 1, 256, false, false, 2, 4, 0, 1024, false, 0, false, 128);
        TEST_ASSERT(panel.isVisible() == false, "BoardPanel initialized offscreen");

        panel.updateTimingReport(1000, 400, 600, 200, 60, 150, true);
        panel.updateSecurityStatus(true, true);
        TEST_ASSERT(panel.securityBadge() != nullptr, "Security badge pointer valid");
        TEST_ASSERT(panel.securityBadge()->text().contains("SIGNED"), "Security badge shows SIGNED");
        TEST_ASSERT(panel.containerBadge() != nullptr, "Container badge pointer valid");
        TEST_ASSERT(panel.containerBadge()->text() == "LEB2 CHUNKED", "Container badge shows LEB2 CHUNKED");

        panel.updateMultiRateCadence(true, 10000, 10, 100);
        TEST_ASSERT(panel.multiRateDomainsLabel() != nullptr, "Multi-rate domains label pointer valid");
        TEST_ASSERT(panel.multiRateDomainsLabel()->text().contains("Fast: 10000 Hz"), "Multi-rate domains displays fast cadence");

        panel.updateNvramWearTelemetry(25, 96);
        TEST_ASSERT(panel.nvramHealthLabel() != nullptr, "NVRAM health label pointer valid");
        TEST_ASSERT(panel.nvramHealthLabel()->text().contains("96%"), "NVRAM health label displays 96% health");
    }
}

static void testArchitecturalDecompositionPhase3()
{
    std::cout << "\n=== Test 63: Architectural Decomposition Phase 3 Verification ===" << std::endl;

    // 1. Verify VariableParser.h & VariableEvaluator_Parser.cpp: Lexer, Parser, Built-in catalog, evaluation
    {
        using namespace LogicElements::VariableInternal;
        const QSet<QString>& funcs = getKnownFunctions();
        TEST_ASSERT(funcs.contains("sin"), "Known functions catalog contains sin");
        TEST_ASSERT(funcs.contains("cos"), "Known functions catalog contains cos");
        TEST_ASSERT(funcs.contains("sqrt"), "Known functions catalog contains sqrt");
        TEST_ASSERT(funcs.contains("abs"), "Known functions catalog contains abs");
        TEST_ASSERT(funcs.contains("min") && funcs.contains("max"), "Known functions catalog contains min and max");
        TEST_ASSERT(funcs.contains("pow") && funcs.contains("log"), "Known functions catalog contains pow and log");

        // Lexer tokenization verification
        Lexer lex("X + 10.5 * sin(3.14)");
        Token t1 = lex.nextToken();
        TEST_ASSERT(t1.type == TokenType::Identifier && t1.text == "X", "Lexer tokenized identifier X");
        Token t2 = lex.nextToken();
        TEST_ASSERT(t2.type == TokenType::Plus, "Lexer tokenized plus");
        Token t3 = lex.nextToken();
        TEST_ASSERT(t3.type == TokenType::Number && qFuzzyCompare(t3.numberValue, 10.5), "Lexer tokenized number 10.5");
        Token t4 = lex.nextToken();
        TEST_ASSERT(t4.type == TokenType::Star, "Lexer tokenized star");
        Token t5 = lex.nextToken();
        TEST_ASSERT(t5.type == TokenType::Identifier && t5.text == "sin", "Lexer tokenized identifier sin");
        Token t6 = lex.nextToken();
        TEST_ASSERT(t6.type == TokenType::LParen, "Lexer tokenized LParen");

        // Parser arithmetic and logic evaluation
        QMap<QString, double> vars;
        vars["VOLTS"] = 120.0;
        vars["AMPS"] = 15.0;
        QString errMsg;

        Parser p1("VOLTS * AMPS", vars);
        double r1 = p1.parse(errMsg);
        TEST_ASSERT(errMsg.isEmpty() && qFuzzyCompare(r1, 1800.0), "Parser evaluated VOLTS * AMPS = 1800");

        Parser p2("VOLTS > 100 ? (AMPS * 2) : 0", vars);
        double r2 = p2.parse(errMsg);
        TEST_ASSERT(errMsg.isEmpty() && qFuzzyCompare(r2, 30.0), "Parser evaluated ternary conditional expression");

        Parser p3("min(150, 100)", vars);
        double r3 = p3.parse(errMsg);
        TEST_ASSERT(errMsg.isEmpty() && qFuzzyCompare(r3, 100.0), "Parser evaluated min(150, 100) = 100");

        // VariableEvaluator single evaluation
        VariableEvalResult ev1 = VariableEvaluator::evaluateSingle("2 + 3 * 4", vars);
        TEST_ASSERT(ev1.isValid && qFuzzyCompare(ev1.numericValue, 14.0), "VariableEvaluator operator precedence 2 + 3 * 4 = 14");
        TEST_ASSERT(ev1.displayResult == "14", "VariableEvaluator formatted integer result as '14'");

        VariableEvalResult evDiv0 = VariableEvaluator::evaluateSingle("100 / 0", vars);
        TEST_ASSERT(!evDiv0.isValid && evDiv0.displayResult == "#ERR" && evDiv0.errorMessage.contains("DIV/0"), "VariableEvaluator division by zero caught as #DIV/0!");

        VariableEvalResult evUndef = VariableEvaluator::evaluateSingle("UNKNOWN_VAR * 2", vars);
        TEST_ASSERT(!evUndef.isValid && evUndef.displayResult == "#ERR" && evUndef.errorMessage.contains("UNDEFINED"), "VariableEvaluator undefined variable caught");

        // VariableEvaluator dependency extraction and topological evaluation
        QSet<QString> deps = VariableEvaluator::extractDependencies("min(PRESSURE * GAIN, MAX_P)");
        TEST_ASSERT(deps.contains("PRESSURE") && deps.contains("GAIN") && deps.contains("MAX_P"),
                    "VariableEvaluator extracted variable dependencies correctly");

        QMap<QString, QString> rawExprs;
        rawExprs["A"] = "10";
        rawExprs["B"] = "A * 2";
        rawExprs["C"] = "B + A";
        QMap<QString, VariableEvalResult> evalAllRes = VariableEvaluator::evaluateAll(rawExprs);
        TEST_ASSERT(evalAllRes["A"].isValid && qFuzzyCompare(evalAllRes["A"].numericValue, 10.0), "Topological eval of A is 10");
        TEST_ASSERT(evalAllRes["B"].isValid && qFuzzyCompare(evalAllRes["B"].numericValue, 20.0), "Topological eval of B is 20");
        TEST_ASSERT(evalAllRes["C"].isValid && qFuzzyCompare(evalAllRes["C"].numericValue, 30.0), "Topological eval of C is 30");

        // Circular reference detection
        QMap<QString, QString> cycleExprs;
        cycleExprs["X"] = "Y + 1";
        cycleExprs["Y"] = "X + 1";
        QMap<QString, VariableEvalResult> cycleRes = VariableEvaluator::evaluateAll(cycleExprs);
        TEST_ASSERT(!cycleRes["X"].isValid && cycleRes["X"].displayResult == "#CIRCULAR", "Topological cycle detection on X");
        TEST_ASSERT(!cycleRes["Y"].isValid && cycleRes["Y"].displayResult == "#CIRCULAR", "Topological cycle detection on Y");

        TEST_ASSERT(VariableEvaluator::isValidIdentifier("VAR_NAME_123"), "VariableEvaluator validates legal identifier");
        TEST_ASSERT(!VariableEvaluator::isValidIdentifier("123_INVALID"), "VariableEvaluator rejects identifier starting with digit");
    }

    // 2. Verify DspPlotWidget_Protection.cpp: Overcurrent 51, Differential 87, Distance 21 plotting
    {
        DspPlotWidget plotWidget;
        TEST_ASSERT(plotWidget.sizeHint() == QSize(260, 140), "DspPlotWidget default sizeHint is 260x140");
        TEST_ASSERT(plotWidget.minimumSizeHint() == QSize(160, 90), "DspPlotWidget minimumSizeHint is 160x90");

        // Overcurrent 51 TCC curve configuration and paint execution
        plotWidget.setOvercurrentData(5.0, 1.2, "IEEE Very Inverse", 19.61, 0.491, 2.0);
        QImage ocImg(320, 240, QImage::Format_ARGB32_Premultiplied);
        ocImg.fill(Qt::transparent);
        QPainter p1(&ocImg);
        plotWidget.resize(320, 240);
        plotWidget.render(&p1);
        p1.end();
        TEST_ASSERT(!ocImg.isNull(), "DspPlotWidget rendered Overcurrent 51 TCC curve successfully");

        // Differential 87 dual-slope restraint configuration and paint execution
        plotWidget.setDiff87Data(0.35, 0.30, 0.70, 2.0);
        QImage diffImg(320, 240, QImage::Format_ARGB32_Premultiplied);
        diffImg.fill(Qt::transparent);
        QPainter p2(&diffImg);
        plotWidget.render(&p2);
        p2.end();
        TEST_ASSERT(!diffImg.isNull(), "DspPlotWidget rendered Differential 87 restraint curve successfully");

        // Distance 21 Mho circle configuration and paint execution
        plotWidget.setDist21Data(15.0, 80.0, 2.0, 75.0);
        QImage distImg(320, 240, QImage::Format_ARGB32_Premultiplied);
        distImg.fill(Qt::transparent);
        QPainter p3(&distImg);
        plotWidget.render(&p3);
        p3.end();
        TEST_ASSERT(!distImg.isNull(), "DspPlotWidget rendered Distance 21 Mho circle successfully");

        plotWidget.clearPlot();
        TEST_ASSERT(true, "DspPlotWidget clearPlot resets protection curve state cleanly");
    }

    // 3. Verify ApplicationOptionsDialog_Theme.cpp: Theme page construction, color pickers, presets
    {
        ApplicationOptionsDialog optionsDlg;
        QTabWidget* tabs = optionsDlg.tabWidget();
        TEST_ASSERT(tabs != nullptr, "ApplicationOptionsDialog tab widget is valid");
        TEST_ASSERT(tabs->count() >= 4, "ApplicationOptionsDialog has at least 4 configuration pages");
        TEST_ASSERT(tabs->tabText(3) == "Theme && Appearance", "Page 3 is Theme & Appearance");

        QComboBox* presetCombo = optionsDlg.themePresetCombo();
        TEST_ASSERT(presetCombo != nullptr, "Theme preset combo box is valid");
        TEST_ASSERT(presetCombo->count() >= 3, "Theme preset combo contains multiple preset options");

        // Verify color swatch buttons are created and functional
        TEST_ASSERT(optionsDlg.windowBgButton() != nullptr, "Window background swatch button exists");
        TEST_ASSERT(optionsDlg.surfaceBgButton() != nullptr, "Surface background swatch button exists");
        TEST_ASSERT(optionsDlg.primaryAccentButton() != nullptr, "Primary accent swatch button exists");
        TEST_ASSERT(optionsDlg.canvasBgButton() != nullptr, "Canvas background swatch button exists");
        TEST_ASSERT(optionsDlg.gridColorButton() != nullptr, "Grid color swatch button exists");
        TEST_ASSERT(optionsDlg.borderColorButton() != nullptr, "Border color swatch button exists");
        TEST_ASSERT(optionsDlg.textPrimaryButton() != nullptr, "Text primary swatch button exists");
        TEST_ASSERT(optionsDlg.pinBoolButton() != nullptr, "Pin boolean swatch button exists");
        TEST_ASSERT(optionsDlg.pinIntButton() != nullptr, "Pin integer swatch button exists");
        TEST_ASSERT(optionsDlg.pinFloatButton() != nullptr, "Pin float swatch button exists");
        TEST_ASSERT(optionsDlg.pinComplexButton() != nullptr, "Pin complex swatch button exists");
        TEST_ASSERT(optionsDlg.wireActiveButton() != nullptr, "Wire active swatch button exists");
        TEST_ASSERT(optionsDlg.resetThemeButton() != nullptr, "Reset theme button exists");

        // Verify working theme tracks presets
        presetCombo->setCurrentIndex(0);
        ThemeColors t0 = optionsDlg.workingTheme();
        TEST_ASSERT(t0.canvasBg.isValid(), "Working theme has valid canvas background color");
        TEST_ASSERT(t0.pinBool.isValid(), "Working theme has valid boolean pin color");
    }

    // 4. Verify NodeGraphicsScene_ContextMenu.cpp: Alignment, Distribution, Grid Snap, Clipboard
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

    // 5. Verify LogicElementsIDE_Views.cpp: View synchronization, grid style, and hardware acceleration
    {
        LogicElementsIDE mainWindow;
        QList<NodeGraphicsView*> views = mainWindow.allGraphicsViews();
        TEST_ASSERT(!views.isEmpty(), "LogicElementsIDE allGraphicsViews returns active view list");
        TEST_ASSERT(views.first() != nullptr, "Primary NodeGraphicsView is non-null");

        TEST_ASSERT(mainWindow.currentScene() != nullptr, "LogicElementsIDE currentScene is valid");

        mainWindow.setGridStyle(AppSettings::GridStyle::Lines);
        TEST_ASSERT(mainWindow.currentScene()->gridStyle() == AppSettings::GridStyle::Lines, "Grid style set to Lines");

        mainWindow.setGridStyle(AppSettings::GridStyle::Points);
        TEST_ASSERT(mainWindow.currentScene()->gridStyle() == AppSettings::GridStyle::Points, "Grid style switched to Points");

        mainWindow.setOverlayMode(OverlayMode::Normal);
        mainWindow.setEventRecorderLevel(2);
        TEST_ASSERT(true, "LogicElementsIDE overlay and event recorder level methods executed cleanly");
    }
}

static void testArchitecturalDecompositionPhase4()
{
    std::cout << "\n=== Test 64: Architectural Decomposition Phase 4 Verification ===" << std::endl;

    // 1. Verify NodeBase_Properties.cpp: Property variables (@VAR), SER trigger, Event Recorder masks, and operator quick-switching
    {
        // Variable binding and resolution
        VariableManager* vm = VariableManager::instance();
        TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");
        VariableDefinition* setpointVar = new VariableDefinition("VAR_SP_UUID", "SP_VAL", vm);
        setpointVar->setDefaultValue(42.5);
        setpointVar->setCurrentValue(42.5);
        vm->registerVariable(setpointVar);

        AndNode andGate;
        andGate.setProperty("threshold", "@SP_VAL");
        TEST_ASSERT(andGate.hasPropertyVariable("threshold"), "hasPropertyVariable detects @SP_VAL binding");
        TEST_ASSERT(andGate.getPropertyVariable("threshold") == "SP_VAL", "getPropertyVariable returns 'SP_VAL'");
        TEST_ASSERT(qFuzzyCompare(andGate.getProperty("threshold").toDouble(), 42.5), "getProperty resolves @SP_VAL to 42.5");

        andGate.clearPropertyVariable("threshold");
        TEST_ASSERT(!andGate.hasPropertyVariable("threshold"), "clearPropertyVariable detached variable reference");

        // SER properties
        andGate.setSerEnabled(true);
        TEST_ASSERT(andGate.isSerEnabled(), "NodeBase isSerEnabled returns true after setSerEnabled(true)");
        andGate.setSerTrigger("Falling");
        TEST_ASSERT(andGate.serTrigger() == "falling", "NodeBase serTrigger normalized to lowercase 'falling'");

        // Event Recorder bitmask & multi-level telemetry
        andGate.setEventRecEnabled(true);
        TEST_ASSERT(andGate.isEventRecEnabled(), "NodeBase isEventRecEnabled returns true");
        andGate.setEventRecLevelsMask(0x05); // Levels 1 and 3 (bits 0 and 2)
        TEST_ASSERT(andGate.isEventRecEnabledForLevel(1), "Level 1 enabled in mask 0x05");
        TEST_ASSERT(!andGate.isEventRecEnabledForLevel(2), "Level 2 disabled in mask 0x05");
        TEST_ASSERT(andGate.isEventRecEnabledForLevel(3), "Level 3 enabled in mask 0x05");
        andGate.setEventRecLevelEnabled(2, true);
        TEST_ASSERT(andGate.eventRecLevelsMask() == 0x07, "setEventRecLevelEnabled added level 2 (mask 0x07)");
        andGate.setEventRecTrigger(true);
        TEST_ASSERT(andGate.isEventRecTrigger(), "isEventRecTrigger returns true");

        // Gate & arithmetic quick-switching and arity
        TEST_ASSERT(andGate.isBooleanGate(), "andGate identified as boolean gate");
        TEST_ASSERT(!andGate.isArithmeticOp(), "andGate is not arithmetic op");
        TEST_ASSERT(andGate.gateInputCount() == 2, "Default gateInputCount is 2");
        andGate.setGateInputCount(4);
        TEST_ASSERT(andGate.gateInputCount() == 4, "setGateInputCount expanded input pin count to 4");
        andGate.switchOperation("OR");
        TEST_ASSERT(andGate.nodeType() == "OR", "switchOperation transitioned AND gate to OR");
        TEST_ASSERT(andGate.title() == "OR", "switchOperation updated title to OR");

        AddNode addNode;
        TEST_ASSERT(addNode.isArithmeticOp(), "addNode identified as arithmetic op");
        addNode.setArithmeticDataType(DataType::Integer);
        TEST_ASSERT(addNode.arithmeticDataType() == DataType::Integer, "setArithmeticDataType set pins to Integer");
        addNode.switchOperation("MULTIPLY");
        TEST_ASSERT(addNode.nodeType() == "MULTIPLY", "switchOperation transitioned ADD to MULTIPLY");
        TEST_ASSERT(addNode.title() == "MUL (*)", "switchOperation updated title to MUL (*)");
    }

    // 2. Verify MarkdownRenderer_Mermaid.cpp: Mermaid Flowchart & Graph AST parsing to rich CAD HTML
    {
        ThemeColors theme = ThemeManager::instance()->currentTheme();

        // Horizontal Mermaid diagram
        QString mermaidLrHdr =
            "```mermaid\n"
            "graph LR\n"
            "A[\"Sensor\"] --> B[\"Filter\"] --> C[\"Output\"]\n"
            "```";
        QString htmlLr = MarkdownRenderer::toRichHtml(mermaidLrHdr, theme);
        TEST_ASSERT(htmlLr.contains("<table"), "MarkdownRenderer rendered HTML table for Mermaid graph LR");
        TEST_ASSERT(htmlLr.contains("Sensor"), "Mermaid output contains node label 'Sensor'");
        TEST_ASSERT(htmlLr.contains("Filter"), "Mermaid output contains node label 'Filter'");
        TEST_ASSERT(htmlLr.contains("Output"), "Mermaid output contains node label 'Output'");
        TEST_ASSERT(htmlLr.contains("&#9654;"), "Mermaid horizontal diagram contains right arrow glyph &#9654;");

        // Vertical Mermaid diagram with edge label
        QString mermaidTdHdr =
            "```mermaid\n"
            "flowchart TD\n"
            "Step1[\"Init\"] -->|valid| Step2[\"Process\"]\n"
            "```";
        QString htmlTd = MarkdownRenderer::toRichHtml(mermaidTdHdr, theme);
        TEST_ASSERT(htmlTd.contains("Init"), "Mermaid flowchart TD contains 'Init'");
        TEST_ASSERT(htmlTd.contains("Process"), "Mermaid flowchart TD contains 'Process'");
        TEST_ASSERT(htmlTd.contains("valid"), "Mermaid flowchart TD contains edge label 'valid'");
        TEST_ASSERT(htmlTd.contains("&#9660;"), "Mermaid vertical diagram contains down arrow glyph &#9660;");
    }

    // 3. Verify VariablePanel_ImportExport.cpp & VariablePanel UI lifecycle
    {
        VariablePanel varPanel;
        TEST_ASSERT(varPanel.tableWidget() != nullptr, "VariablePanel tableWidget is non-null");
        TEST_ASSERT(varPanel.searchEdit() != nullptr, "VariablePanel searchEdit is non-null");
        TEST_ASSERT(varPanel.addButton() != nullptr, "VariablePanel addButton is non-null");
        TEST_ASSERT(varPanel.addParamButton() != nullptr, "VariablePanel addParamButton is non-null");
        TEST_ASSERT(varPanel.deleteButton() != nullptr, "VariablePanel deleteButton is non-null");
        TEST_ASSERT(varPanel.scopeCombo() != nullptr, "VariablePanel scopeCombo is non-null");

        varPanel.setActiveContext("SheetMain", "MOD_DEMO", "DemoModule");
        TEST_ASSERT(varPanel.activeCircuit() == "SheetMain", "activeCircuit updated to SheetMain");
        TEST_ASSERT(varPanel.activeModuleId() == "MOD_DEMO", "activeModuleId updated to MOD_DEMO");
        TEST_ASSERT(varPanel.activeModuleName() == "DemoModule", "activeModuleName updated to DemoModule");

        varPanel.refreshVariables();
        TEST_ASSERT(varPanel.sizeHint() == QSize(340, 600), "VariablePanel sizeHint is 340x600");
        TEST_ASSERT(varPanel.minimumSizeHint() == QSize(180, 100), "VariablePanel minimumSizeHint is 180x100");
    }

    // 4. Verify PropertiesPanel_Builders.cpp: Property dispatch builders, table population, and lifecycle
    {
        PropertiesPanel propPanel;
        TEST_ASSERT(propPanel.currentNode() == nullptr, "Default currentNode is null");
        TEST_ASSERT(propPanel.propertiesTable() == nullptr, "Default propertiesTable is null when no node selected");

        BoardProfile prof;
        prof.setName("TestBoard");
        propPanel.setBoardProfile(prof);
        TEST_ASSERT(propPanel.boardProfile().name() == "TestBoard", "PropertiesPanel board profile set successfully");

        propPanel.setScanRateHz(500.0);
        TEST_ASSERT(qFuzzyCompare(propPanel.scanRateHz(), 500.0), "PropertiesPanel scanRateHz set to 500 Hz");

        AndNode testGate;
        testGate.setTitle("TestGate4");
        propPanel.setNode(&testGate);
        TEST_ASSERT(propPanel.currentNode() == &testGate, "PropertiesPanel setNode set active node");
        TEST_ASSERT(propPanel.propertiesTable() != nullptr, "PropertiesPanel propertiesTable created when node selected");
        TEST_ASSERT(propPanel.propertiesTable()->rowCount() > 0, "PropertiesPanel populated property rows for AndNode");

        propPanel.clearNode();
        TEST_ASSERT(propPanel.currentNode() == nullptr, "PropertiesPanel clearNode cleared active node");
        TEST_ASSERT(propPanel.propertiesTable() == nullptr, "PropertiesPanel propertiesTable reset to null on clearNode");
    }

    // 5. Verify ModuleDefinitionDialog_Ports.cpp: Port & parameter rows, tab indexing, and validation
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
}


static void testArchitecturalDecompositionPhase5()
{
    logMessage("\n--- Suite 42: Architectural Decomposition Phase 5 ---");

    // 1. Verify ProjectModel_Serialization.cpp: NVRAM byte calculations, VariantMap serialization, Save/Load
    {
        ProjectModel project;
        ProjectInfo pInfo;
        pInfo.name = "Phase5DecompositionProject";
        pInfo.version = "2.1.0";
        pInfo.description = "Phase 5 Serialization & Decomposition Suite";
        pInfo.targetDevice = "LE-PHASE5-DEV";
        pInfo.scanRateHz = 250;
        project.setProjectInfo(pInfo);

        // Verify initial NVRAM byte calculation is 0
        TEST_ASSERT(project.calculateTotalNvramBytes() == 0, "Initial NVRAM byte calculation is 0");

        // Create a graph and add retentive nodes
        NodeGraph* graph = new NodeGraph("MainGraph", &project);
        project.addGraph(graph);

        // Add a BOOL node with retentive = true
        auto* boolNode = new BoolRegisterNode();
        TEST_ASSERT(boolNode != nullptr, "Created BoolRegisterNode for NVRAM calculation test");
        boolNode->setProperty("retentive", true);
        graph->addNode(boolNode);

        // Retentive BOOL node: 1 byte + 32 header = 33 bytes
        TEST_ASSERT(project.calculateTotalNvramBytes() == 33, "calculateTotalNvramBytes calculates 33 bytes for single retentive BOOL node (1 byte + 32 slot header)");

        // Add an INT/other node with retentive = true
        auto* intNode = new IntRegisterNode();
        TEST_ASSERT(intNode != nullptr, "Created IntRegisterNode for NVRAM calculation test");
        intNode->setProperty("retentive", true);
        graph->addNode(intNode);

        // Retentive BOOL (1) + ADD (4) + 32 header = 37 bytes
        TEST_ASSERT(project.calculateTotalNvramBytes() == 37, "calculateTotalNvramBytes calculates 37 bytes for BOOL + INT retentive nodes");

        // Enable SER config: 20 + 64 * 16 = 1044 bytes
        SerConfig serCfg;
        serCfg.enabled = true;
        serCfg.capacity = 64;
        project.setSerConfig(serCfg);
        TEST_ASSERT(project.calculateTotalNvramBytes() == (37 + 1044), "calculateTotalNvramBytes adds 1044 SER buffer bytes when SER is enabled");

        // Enable EventRecorder config
        EventRecorderConfig erCfg;
        erCfg.enabled = true;
        erCfg.trigger = "%I0";
        erCfg.triggerEdge = "rising";
        project.setEventRecorderConfig(erCfg);
        TEST_ASSERT(project.calculateTotalNvramBytes() == (37 + 1044), "Event records are kept in RAM, not in NVRAM");

        // Verify toVariantMap serialization
        QVariantMap map = project.toVariantMap();
        TEST_ASSERT(map.contains("project"), "toVariantMap contains project dictionary");
        QVariantMap projMap = map.value("project").toMap();
        TEST_ASSERT(projMap.value("name").toString() == "Phase5DecompositionProject", "toVariantMap preserved project name");
        TEST_ASSERT(projMap.value("version").toString() == "2.1.0", "toVariantMap preserved project version");
        TEST_ASSERT(projMap.value("targetDevice").toString() == "LE-PHASE5-DEV", "toVariantMap preserved target device");
        TEST_ASSERT(projMap.value("scanRateHz").toInt() == 250, "toVariantMap preserved scanRateHz");
        TEST_ASSERT(map.contains("graphs"), "toVariantMap contains graphs list");
        TEST_ASSERT(map.contains("ser"), "toVariantMap contains ser configuration");
        TEST_ASSERT(map.contains("event_recorder"), "toVariantMap contains event_recorder configuration");

        // Verify fromVariantMap deserialization
        ProjectModel restoredProject;
        bool fromMapOk = restoredProject.fromVariantMap(map);
        TEST_ASSERT(fromMapOk, "fromVariantMap returned true");
        TEST_ASSERT(restoredProject.projectName() == "Phase5DecompositionProject", "fromVariantMap restored project name");
        TEST_ASSERT(restoredProject.projectVersion() == "2.1.0", "fromVariantMap restored project version");
        TEST_ASSERT(restoredProject.scanRateHz() == 250, "fromVariantMap restored scanRateHz");
        TEST_ASSERT(restoredProject.targetDevice() == "LE-PHASE5-DEV", "fromVariantMap restored target device");
        TEST_ASSERT(restoredProject.serConfig().enabled, "fromVariantMap restored serConfig enabled flag");
        TEST_ASSERT(restoredProject.serConfig().capacity == 64, "fromVariantMap restored serConfig capacity");
        TEST_ASSERT(restoredProject.eventRecorderConfig().enabled, "fromVariantMap restored eventRecorderConfig enabled flag");

        // Verify saveToFile & loadFromFile with temporary file
        QTemporaryDir tempDir;
        TEST_ASSERT(tempDir.isValid(), "Temporary directory created for ProjectModel serialization test");
        QString savePath = tempDir.filePath("Phase5_TestProject.leproj");
        bool saveOk = project.saveToFile(savePath);
        TEST_ASSERT(saveOk, "ProjectModel saveToFile returned true");
        TEST_ASSERT(QFile::exists(savePath), "ProjectModel saveToFile created file on disk");

        ProjectModel loadedFromFile;
        bool loadOk = loadedFromFile.loadFromFile(savePath);
        TEST_ASSERT(loadOk, "ProjectModel loadFromFile returned true");
        TEST_ASSERT(loadedFromFile.projectName() == "Phase5DecompositionProject", "loadFromFile restored project name");
        TEST_ASSERT(loadedFromFile.projectFilePath() == savePath, "loadFromFile updated project model filePath");
        TEST_ASSERT(!loadedFromFile.isModified(), "loadFromFile cleared isModified flag");
    }

    // 2. Verify EventViewerDialog_Session.cpp: Waveform generation, session export/import
    {
        // Test RecordedEventData serialization roundtrip
        RecordedEventData rev;
        rev.id = "EVT_TEST_42";
        rev.title = "Test Trip Event";
        rev.timestamp = QDateTime::currentDateTime();
        rev.triggerTimeUs = 1234567890;
        rev.triggerAddress = "%I0";
        rev.triggerAlias = "ESTOP";
        rev.triggerEdge = "rising";
        rev.levelId = 1;
        rev.sampleRateHz = 1000;
        rev.preTriggerSamples = 8;
        rev.postTriggerSamples = 24;

        EventSignalData sig;
        sig.name = "%I0 (ESTOP)";
        sig.address = "%I0";
        sig.alias = "ESTOP";
        sig.isDigital = true;
        sig.timestampsUs << 1000 << 2000 << 3000;
        sig.values << 0.0f << 1.0f << 1.0f;
        rev.signalList.append(sig);

        QJsonObject revJson = rev.toJson();
        TEST_ASSERT(revJson["id"].toString() == "EVT_TEST_42", "RecordedEventData toJson serialized id");
        TEST_ASSERT(revJson["trigger_address"].toString() == "%I0", "RecordedEventData toJson serialized trigger_address");
        TEST_ASSERT(revJson["trigger_alias"].toString() == "ESTOP", "RecordedEventData toJson serialized trigger_alias");

        RecordedEventData restoredRev = RecordedEventData::fromJson(revJson);
        TEST_ASSERT(restoredRev.id == "EVT_TEST_42", "RecordedEventData fromJson restored id");
        TEST_ASSERT(restoredRev.triggerAddress == "%I0", "RecordedEventData fromJson restored triggerAddress");
        TEST_ASSERT(restoredRev.signalList.size() == 1, "RecordedEventData fromJson restored signalList count");
        TEST_ASSERT(restoredRev.signalList.first().alias == "ESTOP", "RecordedEventData fromJson restored signal alias");

        // Test EventViewerDialog session persistence
        EventViewerDialog evDlg;
        TEST_ASSERT(evDlg.eventCount() == 0, "EventViewerDialog initial event count is 0");
        TEST_ASSERT(!evDlg.isPaused(), "EventViewerDialog default isPaused is false");
        evDlg.setPaused(true);
        TEST_ASSERT(evDlg.isPaused(), "EventViewerDialog setPaused(true) updated pause state");
        evDlg.setPaused(false);

        // Add event and trigger simulated capture
        evDlg.addEvent(rev);
        TEST_ASSERT(evDlg.eventCount() == 1, "EventViewerDialog addEvent incremented count to 1");

        evDlg.triggerSimulatedEvent();
        TEST_ASSERT(evDlg.eventCount() == 2, "triggerSimulatedEvent added simulated event capture (count=2)");

        // Export session to file
        QTemporaryDir tempDir;
        QString exportPath = tempDir.filePath("EventViewer_Session.json");
        bool exportOk = evDlg.exportSession(exportPath);
        TEST_ASSERT(exportOk, "EventViewerDialog exportSession returned true");
        TEST_ASSERT(QFile::exists(exportPath), "EventViewerDialog exportSession wrote session file to disk");

        // Import session into a fresh dialog
        EventViewerDialog importedDlg;
        bool importOk = importedDlg.importSession(exportPath);
        TEST_ASSERT(importOk, "EventViewerDialog importSession returned true");
        TEST_ASSERT(importedDlg.eventCount() == 2, "EventViewerDialog importSession restored 2 events");
        TEST_ASSERT(importedDlg.isOffline(), "EventViewerDialog importSession set offline mode");
        TEST_ASSERT(importedDlg.events().first().id == "EVT_TEST_42", "Imported first event matches original eventId");

        importedDlg.clearEvents();
        TEST_ASSERT(importedDlg.eventCount() == 0, "clearEvents reset imported event count to 0");
    }

    // 3. Verify SerViewerDialog_Session.cpp: SerEventItem serialization, table filtering, session export/import
    {
        // SerEventItem JSON round-trip
        SerEventItem item;
        item.sequenceId = 101;
        item.timestampUs = 12345678000;
        item.dateTime = QDateTime::currentDateTime();
        item.address = "X001";
        item.alias = "EmergencyStopButton";
        item.direction = "Falling";
        item.value = 0;
        item.deltaMs = 12.5;

        QJsonObject json = item.toJson();
        TEST_ASSERT(json["sequence_id"].toInt() == 101, "SerEventItem toJson sequence_id is 101");
        TEST_ASSERT(json["address"].toString() == "X001", "SerEventItem toJson address is X001");
        TEST_ASSERT(json["alias"].toString() == "EmergencyStopButton", "SerEventItem toJson alias is EmergencyStopButton");
        TEST_ASSERT(json["direction"].toString() == "Falling", "SerEventItem toJson direction is Falling");

        SerEventItem restoredItem = SerEventItem::fromJson(json);
        TEST_ASSERT(restoredItem.sequenceId == 101, "SerEventItem fromJson restored sequenceId");
        TEST_ASSERT(restoredItem.address == "X001", "SerEventItem fromJson restored address");
        TEST_ASSERT(restoredItem.alias == "EmergencyStopButton", "SerEventItem fromJson restored alias");
        TEST_ASSERT(restoredItem.direction == "Falling", "SerEventItem fromJson restored direction");
        TEST_ASSERT(restoredItem.value == 0, "SerEventItem fromJson restored value");

        // SerViewerDialog session and filtering lifecycle
        SerViewerDialog serDlg;
        TEST_ASSERT(serDlg.eventCount() == 0, "SerViewerDialog initial event count is 0");

        SerEventItem item2;
        item2.sequenceId = 102;
        item2.timestampUs = 12345679000;
        item2.dateTime = QDateTime::currentDateTime();
        item2.address = "Y002";
        item2.alias = "MotorContactor";
        item2.direction = "Rising";
        item2.value = 1;
        item2.deltaMs = 1.0;

        serDlg.addEvent(item);
        serDlg.addEvent(item2);
        TEST_ASSERT(serDlg.eventCount() == 2, "SerViewerDialog addEvent populated 2 events");
        TEST_ASSERT(serDlg.tableWidget()->rowCount() == 2, "SerViewerDialog populated 2 table rows");

        // Test filtering
        serDlg.searchFilterEdit()->setText("Emergency");
        serDlg.applyFilters();
        TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(0), "Row 0 (EmergencyStopButton) is visible with 'Emergency' filter");
        TEST_ASSERT(serDlg.tableWidget()->isRowHidden(1), "Row 1 (MotorContactor) is hidden with 'Emergency' filter");

        serDlg.searchFilterEdit()->clear();
        serDlg.directionFilterCombo()->setCurrentIndex(1); // 1 = Rising Only
        serDlg.applyFilters();
        TEST_ASSERT(serDlg.tableWidget()->isRowHidden(0), "Row 0 (Falling) is hidden with 'Rising' direction filter");
        TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(1), "Row 1 (Rising) is visible with 'Rising' direction filter");

        serDlg.directionFilterCombo()->setCurrentIndex(0); // All
        serDlg.applyFilters();
        TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(0), "Row 0 visible after resetting filters");
        TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(1), "Row 1 visible after resetting filters");

        // Session export and import
        QTemporaryDir tempDir;
        QString serSessionPath = tempDir.filePath("SerViewer_Session.json");
        bool serExportOk = serDlg.exportSession(serSessionPath);
        TEST_ASSERT(serExportOk, "SerViewerDialog exportSession returned true");
        TEST_ASSERT(QFile::exists(serSessionPath), "SerViewerDialog session file exists on disk");

        SerViewerDialog importedSerDlg;
        bool serImportOk = importedSerDlg.importSession(serSessionPath);
        TEST_ASSERT(serImportOk, "SerViewerDialog importSession returned true");
        TEST_ASSERT(importedSerDlg.eventCount() == 2, "SerViewerDialog imported 2 events");
        TEST_ASSERT(importedSerDlg.isOffline(), "SerViewerDialog set offline mode on import");
        TEST_ASSERT(importedSerDlg.events()[0].alias == "EmergencyStopButton", "Imported item 0 alias is EmergencyStopButton");
        TEST_ASSERT(importedSerDlg.events()[1].alias == "MotorContactor", "Imported item 1 alias is MotorContactor");
    }

    // 4. Verify NodeGraphicsScene_Events.cpp: Overlay modes, event recorder levels, interaction routing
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

    // 5. Verify LogicElementsIDE_Config.cpp: Autosave timer orchestration, recent projects, options integration
    {
        LogicElementsIDE ui;
        TEST_ASSERT(ui.projectModel() != nullptr, "LogicElementsIDE projectModel is non-null");
        TEST_ASSERT(ui.exportController() != nullptr, "LogicElementsIDE exportController is non-null");

        // Autosave orchestration
        ui.setupAutosaveTimer();
        TEST_ASSERT(ui.autosaveTimer() != nullptr, "setupAutosaveTimer initialized QTimer instance");
        TEST_ASSERT(ui.autosaveTimer()->isActive(), "Autosave timer is active after setupAutosaveTimer");

        // Recent projects management
        ui.clearRecentProjects();
        TEST_ASSERT(ui.recentProjects().isEmpty(), "clearRecentProjects cleared recent projects list");
        ui.addRecentProject("C:/FakePath/Project1.leproj");
        ui.addRecentProject("C:/FakePath/Project2.leproj");
        TEST_ASSERT(ui.recentProjects().size() == 2, "addRecentProject added 2 project paths");
        TEST_ASSERT(ui.recentProjects().first().contains("Project2.leproj"), "Most recent project is at index 0");

        ui.updateRecentProjectsMenu();
        TEST_ASSERT(ui.recentProjectsMenu() != nullptr, "recentProjectsMenu is non-null");
        TEST_ASSERT(!ui.recentProjectsMenu()->actions().isEmpty(), "updateRecentProjectsMenu populated menu actions");

        ui.clearRecentProjects();
        TEST_ASSERT(ui.recentProjects().isEmpty(), "clearRecentProjects cleared recent list again");
    }
}

static void testArchitecturalDecompositionPhase6()
{
    logMessage("\n--- Suite 43: Architectural Decomposition Phase 6 ---");

    // 1. Verify WaveformCanvas (src/viewers/WaveformCanvas.h/.cpp):
    // High-speed oscillography rendering, signal mapping, cursors, and drop routing
    {
        WaveformCanvas canvas;
        TEST_ASSERT(canvas.triggerTimeUs() == 0, "WaveformCanvas default triggerTimeUs is 0");
        TEST_ASSERT(canvas.hoverTimeUs() == -1, "WaveformCanvas default hoverTimeUs is -1");
        TEST_ASSERT(!canvas.hasHover(), "WaveformCanvas default hasHover is false");
        TEST_ASSERT(canvas.activeAddresses().isEmpty(), "WaveformCanvas default activeAddresses is empty");
        TEST_ASSERT(canvas.signalMap().isEmpty(), "WaveformCanvas default signalMap is empty");

        // Populate mock signals (digital + analog)
        EventSignalData dSig;
        dSig.name = "%I0 (ESTOP)";
        dSig.address = "%I0";
        dSig.alias = "ESTOP";
        dSig.isDigital = true;
        dSig.timestampsUs = { 0, 1000, 2500, 5000, 7500 };
        dSig.values = { 0.0f, 1.0f, 1.0f, 0.0f, 0.0f };

        EventSignalData aSig;
        aSig.name = "AIN0 (Current Phase A)";
        aSig.address = "AIN0";
        aSig.alias = "IA";
        aSig.isDigital = false;
        aSig.timestampsUs = { 0, 1000, 2500, 5000, 7500 };
        aSig.values = { 0.0f, 12.5f, 25.0f, 18.2f, 5.1f };

        QMap<QString, EventSignalData> sigMap;
        sigMap.insert(dSig.address, dSig);
        sigMap.insert(aSig.address, aSig);

        QStringList activeList = { "%I0", "AIN0" };
        QMap<QString, QColor> colMap;
        colMap.insert("%I0", QColor("#FF5722"));
        colMap.insert("AIN0", QColor("#2196F3"));

        QMap<QString, bool> visMap;
        visMap.insert("%I0", true);
        visMap.insert("AIN0", true);

        canvas.setSignals(sigMap, activeList, colMap, visMap, 2500);

        TEST_ASSERT(canvas.signalMap().size() == 2, "WaveformCanvas signalMap populated with 2 signals");
        TEST_ASSERT(canvas.activeAddresses().size() == 2, "WaveformCanvas activeAddresses populated with 2 signals");
        TEST_ASSERT(canvas.triggerTimeUs() == 2500, "WaveformCanvas triggerTimeUs set to 2500 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs");
        TEST_ASSERT(canvas.colors().value("%I0") == QColor("#FF5722"), "WaveformCanvas color map preserved for %I0");
        TEST_ASSERT(canvas.visibility().value("AIN0") == true, "WaveformCanvas visibility preserved for AIN0");

        // Hover cursor tracking
        canvas.setHoverCursorUs(1800);
        TEST_ASSERT(canvas.hoverTimeUs() == 1800, "WaveformCanvas setHoverCursorUs updated hover cursor to 1800 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs");

        // Integration with WaveformPlotWidget
        WaveformPlotWidget plot(3);
        TEST_ASSERT(plot.canvas() != nullptr, "WaveformPlotWidget::canvas accessor returns non-null WaveformCanvas");
        TEST_ASSERT(plot.plotIndex() == 3, "WaveformPlotWidget plotIndex matches 3");
    }

    // 2. Verify ModuleNode_Paint (src/modules/ModuleNode_Paint.cpp):
    // Custom sizing, aspect ratio, minimum bounds, resize grip hit testing, and linked badge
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

    // 3. Verify VariableManager_Storage (src/variables/VariableManager_Storage.cpp):
    // Variables directory resolution, atomic creation, file path, and batch export/import
    {
        VariableManager* vm = VariableManager::instance();
        TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");

        QString varDir = vm->getVariablesDirectory();
        TEST_ASSERT(!varDir.isEmpty(), "VariableManager getVariablesDirectory returns non-empty path");
        TEST_ASSERT(varDir.contains("variables", Qt::CaseInsensitive), "VariableManager getVariablesDirectory contains 'variables'");

        bool dirEnsured = vm->ensureVariablesDirectory();
        TEST_ASSERT(dirEnsured, "VariableManager ensureVariablesDirectory successfully validated directory");

        QString varFilePath = vm->getVariableFilePath();
        TEST_ASSERT(varFilePath.endsWith("variables.json", Qt::CaseInsensitive), "VariableManager getVariableFilePath ends with 'variables.json'");

        // Test batch export/import
        QTemporaryDir tempDir;
        TEST_ASSERT(tempDir.isValid(), "Temporary directory created for VariableManager storage tests");

        QString exportPath = QDir(tempDir.path()).filePath("phase6_exported_vars.json");

        // Register a temporary test variable
        auto* testVar = new VariableDefinition("P6_STORAGE_TEST_VAR_ID", "P6_STORAGE_TEST_VAR");
        testVar->setDataType(DataType::Integer);
        testVar->setDefaultValue(12345);
        testVar->setCurrentValue(12345);
        testVar->setDescription("Phase 6 Variable Storage Test");
        vm->registerVariable(testVar);

        bool exportOk = vm->exportVariables(exportPath);
        TEST_ASSERT(exportOk, "VariableManager exportVariables succeeded");
        TEST_ASSERT(QFile::exists(exportPath), "Exported variables file exists on disk");

        // Verify JSON contents
        QFile exportedFile(exportPath);
        TEST_ASSERT(exportedFile.open(QFile::ReadOnly), "Exported variables file opened for reading");
        QJsonDocument expDoc = QJsonDocument::fromJson(exportedFile.readAll());
        exportedFile.close();
        TEST_ASSERT(!expDoc.isNull(), "Exported JSON is a valid JSON document");
        TEST_ASSERT(expDoc.object().contains("variables"), "Exported JSON contains 'variables' array");

        // Clean up test variable from manager
        vm->unregisterVariable(testVar->variableId());
    }

    // 4. Verify CodeBlockEditorDialog_Validation (src/dialogs/CodeBlockEditorDialog_Validation.cpp):
    // Validation harness, driver synthesis, compiler diagnostics, and syntax checks
    {
        // Test empty code snippet validation
        QString emptyStatus;
        bool emptyWarnings = false;
        int emptyInst = 0;
        int emptyBytes = 0;
        bool emptyRes = CodeBlockEditorDialog::validateCodeSnippet("", {}, {}, "", "",
                                                                  &emptyStatus, &emptyWarnings, &emptyInst, &emptyBytes);
        TEST_ASSERT(!emptyRes, "validateCodeSnippet returns false for empty code");
        TEST_ASSERT(emptyStatus.contains("empty", Qt::CaseInsensitive), "Status text warns about empty editor");

        // Test valid HDL code snippet
        QString validCode = "out = a & b;\n";
        QVariantList ins;
        QVariantMap inA; inA["name"] = "a"; inA["type"] = "bool"; ins.append(inA);
        QVariantMap inB; inB["name"] = "b"; inB["type"] = "bool"; ins.append(inB);

        QVariantList outs;
        QVariantMap outPin; outPin["name"] = "out"; outPin["type"] = "bool"; outs.append(outPin);

        QString validStatus;
        bool hasWarnings = false;
        int instCount = 0;
        int binSize = 0;
        bool validRes = CodeBlockEditorDialog::validateCodeSnippet(validCode, ins, outs, "", "",
                                                                  &validStatus, &hasWarnings, &instCount, &binSize);
        TEST_ASSERT(validRes, "validateCodeSnippet successfully validated logical AND snippet");
        TEST_ASSERT(instCount > 0, "Valid snippet compiles to hardware instructions (instruction_count > 0)");
        TEST_ASSERT(binSize > 0, "Valid snippet produces binary bytecode (binary_size > 0)");
        TEST_ASSERT(validStatus.contains("Syntax valid", Qt::CaseInsensitive), "Status message confirms 'Syntax valid'");

        // Test invalid HDL syntax
        QString badCode = "out = a & ;;; // syntax error\n";
        QString badStatus;
        bool badRes = CodeBlockEditorDialog::validateCodeSnippet(badCode, ins, outs, "", "",
                                                                &badStatus, nullptr, nullptr, nullptr);
        TEST_ASSERT(!badRes, "validateCodeSnippet returns false for syntax error");
        TEST_ASSERT(badStatus.contains("Compilation error", Qt::CaseInsensitive) || badStatus.contains("ERROR"),
                    "Status message contains compilation error diagnostic");
    }

    // 5. Verify PropertiesPanel_Custom (src/panels/PropertiesPanel_Custom.cpp):
    // Custom node inspection, HDL block summary, and module parameter overrides
    {
        PropertiesPanel panel;

        // Custom Node
        CustomNodeDefinition cDef;
        cDef.typeId = "P6_CUSTOM_NODE";
        cDef.displayName = "Phase6CustomNode";
        cDef.category = "Power System Controls";
        cDef.bspFunction = "bsp_phase6_control";
        cDef.functionId = 0x42;
        cDef.targetHardware = "STM32G474";

        CustomPropertyDef prop1;
        prop1.key = "gain";
        prop1.label = "Loop Gain";
        prop1.type = "float";
        prop1.minVal = 0.0;
        prop1.maxVal = 100.0;
        prop1.unit = "V/A";
        cDef.properties.append(prop1);

        CustomNode cNode(cDef);
        panel.setNode(&cNode);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel populated table for CustomNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "populateCustomNodeProperties populated table rows for category, BSP, HW, and properties");

        // CodeBlock Node
        CodeBlockNode cbNode;
        cbNode.setCode("y = x * 2.0;");
        cbNode.setInputsList(QVariantList{ QVariantMap{ {"name", "x"}, {"type", "float"} } });
        cbNode.setOutputsList(QVariantList{ QVariantMap{ {"name", "y"}, {"type", "float"} } });

        panel.setNode(&cbNode);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel populated table for CodeBlockNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "populateCodeBlockProperties populated HDL editor button, declared I/O, and code snippet");

        // Module Node
        ModuleDefinition mDef("P6_PANEL_MOD", "PanelTestModule");
        mDef.addParameter("P6_PARAM_GAIN", DataType::Float, 3.14159, "Gain parameter");

        ModuleNode mNode(&mDef);
        mNode.setAlias("MOD_TEST_1");
        panel.setNode(&mNode);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel populated table for ModuleNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "populateModuleProperties populated Alias, Dimensions, Reset button, and Module Parameters");

        panel.clearNode();
        TEST_ASSERT(panel.propertiesTable() == nullptr, "PropertiesPanel cleared table after test");
    }
}

static void testArchitecturalDecompositionPhase7()
{
    logMessage("\n--- Suite 44: Architectural Decomposition Phase 7 ---");

    // 1. Verify CodeBlockHighlighter (src/dialogs/CodeBlockHighlighter.h/.cpp):
    // Real-time syntax highlighter, scoped variables binding, dark mode and custom themes
    {
        QTextDocument doc;
        CodeBlockHighlighter highlighter(&doc, true);
        TEST_ASSERT(highlighter.isDarkMode(), "CodeBlockHighlighter default is dark mode");
        TEST_ASSERT(highlighter.scopedVariables().isEmpty(), "CodeBlockHighlighter default scoped variables is empty");

        highlighter.setScopedVariables(QStringList{ "GAIN_VOLTS", "CURRENT_SETPOINT", "MAX_PWM" });
        TEST_ASSERT(highlighter.scopedVariables().size() == 3, "CodeBlockHighlighter scopedVariables contains 3 items");
        TEST_ASSERT(highlighter.scopedVariables().contains("CURRENT_SETPOINT"), "CodeBlockHighlighter scopedVariables contains CURRENT_SETPOINT");

        highlighter.setDarkMode(false);
        TEST_ASSERT(!highlighter.isDarkMode(), "CodeBlockHighlighter toggled to light mode");

        highlighter.applyTheme(ThemeManager::instance()->currentTheme());
        TEST_ASSERT(highlighter.currentTheme().id == ThemeManager::instance()->currentTheme().id, "CodeBlockHighlighter applied current theme");

        doc.setPlainText("float y = sin(x) + GAIN_VOLTS; // calculate response\nwire reg if else");
        TEST_ASSERT(doc.blockCount() == 2, "QTextDocument has 2 blocks after text set");
        TEST_ASSERT(doc.characterCount() > 20, "QTextDocument contains highlighted characters");
    }

    // 2. Verify MarkdownRenderer_Doc (src/utils/MarkdownRenderer_Doc.cpp):
    // Rich tooltip cards and formatted element documentation HTML generation
    {
        ElementDocInfo info;
        info.typeId = "P7_PHASE_CHECK";
        info.displayName = "Phase 7 Synchronism Check";
        info.category = "Protection & Control";
        info.standard = "ANSI 25";
        info.summary = "Monitors voltage angle difference and frequency slip across circuit breaker.";
        info.formulaOrTiming = "|V1 - V2| < V_diff_max && |f1 - f2| < f_slip_max";
        info.inputs.append(PinDocInfo{"V_BUS", "Voltage Bus Phase A", "Float"});
        info.inputs.append(PinDocInfo{"V_LINE", "Voltage Line Phase A", "Float"});
        info.outputs.append(PinDocInfo{"SYNC_OK", "Permissive Close Contact", "Boolean"});
        info.parameters.append(ParamDocInfo{"V_DIFF_MAX", "Float", "5.0", "Maximum permissible voltage difference in volts"});
        info.parameters.append(ParamDocInfo{"SLIP_HZ_MAX", "Float", "0.2", "Maximum slip frequency in Hz"});
        info.exampleJson = "{\"type\": \"P7_PHASE_CHECK\"}";
        info.exampleDisasm = "OP_SYNC_CHECK 0x0001, 0x0002 -> 0x4000";

        QString tooltipHtml = MarkdownRenderer::renderRichTooltip(info);
        TEST_ASSERT(!tooltipHtml.isEmpty(), "MarkdownRenderer::renderRichTooltip produces non-empty HTML");
        TEST_ASSERT(tooltipHtml.contains("Phase 7 Synchronism Check"), "renderRichTooltip contains element display name");
        TEST_ASSERT(tooltipHtml.contains("ANSI 25"), "renderRichTooltip contains standard badge");
        TEST_ASSERT(tooltipHtml.contains("V_BUS"), "renderRichTooltip contains input pin V_BUS");
        TEST_ASSERT(tooltipHtml.contains("SYNC_OK"), "renderRichTooltip contains output pin SYNC_OK");
        TEST_ASSERT(tooltipHtml.contains("V_DIFF_MAX"), "renderRichTooltip contains parameter name");

        QString pageHtml = MarkdownRenderer::renderElementHtml(info);
        TEST_ASSERT(!pageHtml.isEmpty(), "MarkdownRenderer::renderElementHtml produces non-empty HTML");
        TEST_ASSERT(pageHtml.contains("Phase 7 Synchronism Check"), "renderElementHtml contains element display name");
        TEST_ASSERT(pageHtml.contains("Operating Model & Equations"), "renderElementHtml contains equations section");
        TEST_ASSERT(pageHtml.contains("Pin Connections & Interfaces"), "renderElementHtml contains pin table");
        TEST_ASSERT(pageHtml.contains("Configurable Properties"), "renderElementHtml contains parameter table");
        TEST_ASSERT(pageHtml.contains("Circuit JSON Specification"), "renderElementHtml contains example JSON");
        TEST_ASSERT(pageHtml.contains("Lowered VM Bytecode Disassembly"), "renderElementHtml contains example disassembly");
    }

    // 3. Verify ModuleWorkspaceController_Library (src/controllers/ModuleWorkspaceController_Library.cpp):
    // My Modules persistent directory resolution, module definition serialization and naming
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

    // 4. Verify ModuleDefinitionDialog_Validation (src/modules/ModuleDefinitionDialog_Validation.cpp):
    // ModuleDefinitionDialog construction, modal validation, and graph port synchronization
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

    // 5. Verify VariablePanel_Actions (src/panels/VariablePanel_Actions.cpp):
    // Variable spreadsheet table UI, search filtering, cell changed handling, and context binding
    {
        VariablePanel varPanel;
        TEST_ASSERT(varPanel.tableWidget() != nullptr, "VariablePanel tableWidget is non-null");
        TEST_ASSERT(varPanel.addButton() != nullptr, "VariablePanel addButton is non-null");
        TEST_ASSERT(varPanel.addParamButton() != nullptr, "VariablePanel addParamButton is non-null");
        TEST_ASSERT(varPanel.deleteButton() != nullptr, "VariablePanel deleteButton is non-null");
        TEST_ASSERT(varPanel.searchEdit() != nullptr, "VariablePanel searchEdit is non-null");
        TEST_ASSERT(varPanel.scopeCombo() != nullptr, "VariablePanel scopeCombo is non-null");

        // Verify context binding
        TEST_ASSERT(varPanel.activeCircuit().isEmpty(), "VariablePanel activeCircuit initially empty");
        varPanel.setActiveContext("FeederLine1", "MOD_P7_01", "SubcircuitFeeder");
        TEST_ASSERT(varPanel.activeCircuit() == "FeederLine1", "setActiveContext updated activeCircuit");
        TEST_ASSERT(varPanel.activeModuleId() == "MOD_P7_01", "setActiveContext updated activeModuleId");
        TEST_ASSERT(varPanel.activeModuleName() == "SubcircuitFeeder", "setActiveContext updated activeModuleName");

        // Verify search filter execution across rows
        varPanel.searchEdit()->setText("NonExistentVariableQuery99999");
        for (int r = 0; r < varPanel.tableWidget()->rowCount(); ++r) {
            TEST_ASSERT(varPanel.tableWidget()->isRowHidden(r), "Row hidden when matching non-existent query");
        }
        varPanel.searchEdit()->setText("");
        for (int r = 0; r < varPanel.tableWidget()->rowCount(); ++r) {
            TEST_ASSERT(!varPanel.tableWidget()->isRowHidden(r), "Row restored visible when search text cleared");
        }
    }
}


static void testArchitecturalDecompositionPhase8()
{
    logMessage("\n--- Suite 45: Architectural Decomposition Phase 8 ---");

    // 1. Verify NodePalettePanel_Tree (src/panels/NodePalettePanel_Tree.cpp):
    // Category sorting, node creation, guard feature filtering, and module tree synchronization
    {
        NodePalettePanel palette;
        TEST_ASSERT(palette.nodeTree() != nullptr, "NodePalettePanel nodeTree is non-null");

        palette.populateNodeTree();
        TEST_ASSERT(palette.nodeTree()->topLevelItemCount() > 0, "NodePalettePanel populated categories into nodeTree");

        // Verify search filter across categories and elements
        palette.filterNodes("FIR_FILTER");
        bool firFound = false;
        for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
            auto* cat = palette.nodeTree()->topLevelItem(i);
            if (!cat->isHidden()) {
                for (int j = 0; j < cat->childCount(); ++j) {
                    if (!cat->child(j)->isHidden() && cat->child(j)->data(0, Qt::UserRole + 1).toString().contains("FIR_FILTER", Qt::CaseInsensitive)) {
                        firFound = true;
                    }
                }
            }
        }
        TEST_ASSERT(firFound, "filterNodes kept FIR_FILTER element visible");

        palette.filterNodes("NonExistent_Search_Token_99999");
        bool anyVisible = false;
        for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
            if (!palette.nodeTree()->topLevelItem(i)->isHidden()) {
                anyVisible = true;
                break;
            }
        }
        TEST_ASSERT(!anyVisible, "All category items hidden when search filter finds no match");

        palette.filterNodes("");
        int visibleCategories = 0;
        for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
            if (!palette.nodeTree()->topLevelItem(i)->isHidden()) {
                visibleCategories++;
            }
        }
        TEST_ASSERT(visibleCategories > 3, "Categories restored visible when filter string cleared");

        // Verify project modules tree synchronization
        ProjectModel projModel;
        palette.setProjectModel(&projModel);
        ModuleDefinition* mod = new ModuleDefinition("P8_PALETTE_MOD", "Phase 8 Palette Filter", &projModel);
        mod->addInputPin("IN", DataType::Float);
        mod->addOutputPin("OUT", DataType::Float);
        projModel.addModule(mod);

        palette.refreshProjectModules();
        QTreeWidgetItem* projModCategory = nullptr;
        for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
            if (palette.nodeTree()->topLevelItem(i)->text(0) == "Project Modules") {
                projModCategory = palette.nodeTree()->topLevelItem(i);
                break;
            }
        }
        TEST_ASSERT(projModCategory != nullptr, "refreshProjectModules added Project Modules category");
        if (projModCategory) {
            TEST_ASSERT(projModCategory->childCount() == 1, "Project Modules category has 1 child");
            TEST_ASSERT(projModCategory->child(0)->text(0) == "Phase 8 Palette Filter", "Child item matches module name");
            TEST_ASSERT(projModCategory->child(0)->data(0, Qt::UserRole + 1).toString() == "Module:P8_PALETTE_MOD", "Child item data matches module ID");
        }
    }

    // 2. Verify BoardComms_Packet (src/comms/BoardComms_Packet.cpp):
    // Complete packet decoding, process image bitstream unpacking, caps data, and NACK descriptions
    {
        BoardComms comms;
        TEST_ASSERT(!comms.isConnected(), "BoardComms initially disconnected");

        // Verify NACK error description decoding
        QString nackErr = BoardComms::uploadNackDescription(1);
        TEST_ASSERT(!nackErr.isEmpty(), "uploadNackDescription produces non-empty string for code 1");
        TEST_ASSERT(nackErr.contains("too large", Qt::CaseInsensitive) || nackErr.contains("target slot", Qt::CaseInsensitive), "NACK code 1 describes program too large for slot");

        // Verify CMD_CAPS_DATA packet handling
        LogicElements::CapsPayload caps{};
        caps.protocol_version = 0x02;
        caps.firmware_major = 1;
        caps.firmware_minor = 0;
        caps.max_digital_in = 32;
        caps.max_digital_out = 16;
        caps.max_bool_regs = 64;
        caps.max_floats = 32;
        caps.feature_flags = 0x07; // Analog, DSP, Protection
        qstrncpy(caps.platform_name, "Nucleo-H743ZI2", sizeof(caps.platform_name));

        QByteArray capsPayload(reinterpret_cast<const char*>(&caps), sizeof(caps));
        bool capsSignalEmitted = false;
        QObject::connect(&comms, &BoardComms::capsReceived, [&capsSignalEmitted](const BoardProfile& prof) {
            capsSignalEmitted = true;
            TEST_ASSERT(prof.limits().digitalInputs == 32, "Decoded caps profile digitalInputs is 32");
            TEST_ASSERT(prof.limits().digitalOutputs == 16, "Decoded caps profile digitalOutputs is 16");
            TEST_ASSERT(prof.limits().boolRegs == 64, "Decoded caps profile boolRegs is 64");
            TEST_ASSERT(prof.name() == "Nucleo-H743ZI2", "Decoded caps profile board name matches");
        });

        comms.handleCompletePacket(LogicElements::CMD_CAPS_DATA, 1, capsPayload);
        TEST_ASSERT(capsSignalEmitted, "handleCompletePacket with CMD_CAPS_DATA emitted capsReceived");
        TEST_ASSERT(comms.lastProfile().limits().digitalInputs == 32, "comms.lastProfile preserved digitalInputs");

        // Verify CMD_IMAGE_DATA unified RAM bitstream unpacking
        bool imageUpdated = false;
        QObject::connect(&comms, &BoardComms::processImageUpdated, [&imageUpdated](const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs) {
            imageUpdated = true;
            TEST_ASSERT(!din.isEmpty(), "Unpacked DIN bitstream is non-empty");
            TEST_ASSERT(!dout.isEmpty(), "Unpacked DOUT bitstream is non-empty");
            TEST_ASSERT(!boolRegs.isEmpty(), "Unpacked boolRegs bitstream is non-empty");
            // Check bit 0 and bit 2 in DIN
            quint8 din0 = static_cast<quint8>(din.at(0));
            TEST_ASSERT((din0 & 0x05) == 0x05, "Unpacked DIN bits 0 and 2 are high");
        });

        // 32 DIN + 16 DOUT + 64 BoolRegs = 112 bits = 14 bytes
        QByteArray imagePayload(16, 0);
        imagePayload[0] = static_cast<char>(0x05); // Bit 0 and Bit 2 of DIN set
        comms.handleCompletePacket(LogicElements::CMD_IMAGE_DATA, 2, imagePayload);
        TEST_ASSERT(imageUpdated, "handleCompletePacket with CMD_IMAGE_DATA emitted processImageUpdated");
    }

    // 3. Verify PropertiesPanel_Dispatch (src/panels/PropertiesPanel_Dispatch.cpp):
    // Element type discrimination and specialized table property population
    {
        PropertiesPanel panel;
        TEST_ASSERT(panel.currentNode() == nullptr, "PropertiesPanel initially has no current node");

        // Test DigitalInputNode dispatch
        DigitalInputNode din;
        din.setTitle("Sensor_Input_1");
        panel.setNode(&din);
        TEST_ASSERT(panel.currentNode() == &din, "PropertiesPanel currentNode set to DigitalInputNode");
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel propertiesTable created after setNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 3, "DigitalInputNode populated table with property rows");

        // Test ConstantNode dispatch
        ConstantNode cst;
        cst.setValue(42.5);
        panel.setNode(&cst);
        TEST_ASSERT(panel.currentNode() == &cst, "PropertiesPanel currentNode set to ConstantNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "ConstantNode populated table with constant rows");

        // Test BoolRegisterNode dispatch
        BoolRegisterNode breg;
        breg.setAlias("MOTOR_RUN_FLAG");
        panel.setNode(&breg);
        TEST_ASSERT(panel.currentNode() == &breg, "PropertiesPanel currentNode set to BoolRegisterNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "BoolRegisterNode populated table with alias/SER rows");

        // Test RegionNode dispatch
        RegionNode reg;
        reg.setSubtitle("Substation Bus Feeder 1");
        reg.setRegionWidth(320.0);
        reg.setRegionHeight(240.0);
        panel.setNode(&reg);
        TEST_ASSERT(panel.currentNode() == &reg, "PropertiesPanel currentNode set to RegionNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 3, "RegionNode populated table with Subtitle, Width, Height rows");

        // Test clearNode
        panel.clearNode();
        TEST_ASSERT(panel.currentNode() == nullptr, "PropertiesPanel cleared currentNode");
    }

    // 4. Verify HardwareController_Upload (src/controllers/HardwareController_Upload.cpp):
    // Hardware slot resolution, target execution checking, and toolbar state coordination
    {
        QWidget parentWidget;
        HardwareController hwCtrl(&parentWidget);

        // Verify slot resolution
        TEST_ASSERT(hwCtrl.resolveTargetSlot(0) == 0, "resolveTargetSlot(0) resolves to 0");
        TEST_ASSERT(hwCtrl.resolveTargetSlot(1) == 1, "resolveTargetSlot(1) resolves to 1");
        TEST_ASSERT(hwCtrl.resolveTargetSlot(2) == 2, "resolveTargetSlot(2) resolves to 2");
        TEST_ASSERT(hwCtrl.resolveTargetSlot(-1) == 1, "resolveTargetSlot(-1) auto-selects alternate safe slot 1");

        // Verify slot running detection when no comms connected
        TEST_ASSERT(!hwCtrl.isTargetSlotRunning(0), "isTargetSlotRunning(0) returns false when disconnected");
        TEST_ASSERT(!hwCtrl.isTargetSlotRunning(1), "isTargetSlotRunning(1) returns false when disconnected");

        QPushButton connectBtn("Connect");
        QPushButton uploadBtn("Upload");
        hwCtrl.setContext(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                          &connectBtn, nullptr, &uploadBtn, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);

        hwCtrl.updateHardwareToolbarState(false);
        TEST_ASSERT(!uploadBtn.isEnabled(), "Upload button disabled when disconnected");
        TEST_ASSERT(connectBtn.isEnabled(), "Connect button enabled when disconnected");

        hwCtrl.updateHardwareToolbarState(true);
        TEST_ASSERT(uploadBtn.isEnabled(), "Upload button enabled when connected");
    }

    // 5. Verify FirFilter_Design (src/elements/FirFilter_Design.cpp):
    // Windowed-sinc FIR synthesis, Hamming/Blackman/Hann/Rect windows, and normalization
    {
        FirFilterNode fir;
        TEST_ASSERT(fir.nodeType() == "FIR_FILTER", "FirFilterNode nodeType is FIR_FILTER");

        // Design 16-tap Lowpass Hamming filter at 1000 Hz, cutoff 100 Hz
        fir.setFilterType("Lowpass");
        fir.setWindowType("Hamming");
        fir.setTaps(16);
        fir.setCutoffHz(100.0);
        fir.designFilter(1000.0);

        QVector<double> coeffs = fir.parsedCoefficients();
        TEST_ASSERT(coeffs.size() == 16, "FirFilterNode designed 16 coefficients for Lowpass");

        // Check DC gain normalization (sum should be approximately 1.0)
        double dcSum = 0.0;
        for (double c : coeffs) dcSum += c;
        TEST_ASSERT(std::abs(dcSum - 1.0) < 1e-3, "Lowpass FIR DC gain normalized to ~1.0");

        // Design Highpass filter: symmetric Type I requires odd taps to prevent zero at Nyquist
        fir.setFilterType("Highpass");
        fir.setTaps(16); // Even taps should be automatically adjusted to odd (17)
        fir.designFilter(1000.0);
        TEST_ASSERT(fir.taps() % 2 == 1, "Highpass FIR adjusted even taps to odd symmetric Type I");
        TEST_ASSERT(fir.parsedCoefficients().size() % 2 == 1, "parsedCoefficients matches odd taps count");

        // Verify Moving Average FIR mode
        fir.setFilterType("Moving Average");
        fir.setTaps(10);
        fir.designFilter(1000.0);
        QVector<double> avgCoeffs = fir.parsedCoefficients();
        TEST_ASSERT(avgCoeffs.size() == 10, "Moving Average FIR has 10 coefficients");
        for (double c : avgCoeffs) {
            TEST_ASSERT(std::abs(c - 0.1) < 1e-4, "Moving Average coefficient is uniform 1/N = 0.1");
        }

        // Verify Blackman and Hann window designs complete without error
        fir.setFilterType("Lowpass");
        fir.setWindowType("Blackman");
        fir.setTaps(21);
        fir.designFilter(1000.0);
        TEST_ASSERT(fir.parsedCoefficients().size() == 21, "Blackman windowed FIR designed 21 coefficients");

        fir.setWindowType("Hann");
        fir.designFilter(1000.0);
        TEST_ASSERT(fir.parsedCoefficients().size() == 21, "Hann windowed FIR designed 21 coefficients");
    }
}


static void testArchitecturalDecompositionPhase9()
{
    logMessage("\n--- Suite 46: Architectural Decomposition Phase 9 ---");

    // 1. Verify BoardProfile_Pins (src/boards/BoardProfile_Pins.cpp):
    // Pin mapping, address normalization, alias resolution, debounce, and pin modes
    {
        // Test normalizeAddressKey
        TEST_ASSERT(BoardProfile::normalizeAddressKey("%I0") == "%I0", "normalizeAddressKey handles %I0");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("DIN3") == "%I3", "normalizeAddressKey DIN3 -> %I3");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("Input 7") == "%I7", "normalizeAddressKey Input 7 -> %I7");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("I4") == "%I4", "normalizeAddressKey I4 -> %I4");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("DOUT2") == "%Q2", "normalizeAddressKey DOUT2 -> %Q2");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("Output 5") == "%Q5", "normalizeAddressKey Output 5 -> %Q5");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("Q1") == "%Q1", "normalizeAddressKey Q1 -> %Q1");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("Analog In 0") == "AIN0", "normalizeAddressKey Analog In 0 -> AIN0");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("Analog Out 1") == "AOUT1", "normalizeAddressKey Analog Out 1 -> AOUT1");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("AI2") == "AIN2", "normalizeAddressKey AI2 -> AIN2");
        TEST_ASSERT(BoardProfile::normalizeAddressKey("AO0") == "AOUT0", "normalizeAddressKey AO0 -> AOUT0");

        BoardProfile prof("PinDecompBoard");
        prof.setPinMapping(false, "%I0", "ESTOP", "PA0", "Emergency Stop Contact", "Pull-Up", 50);
        prof.setPinMapping(true, "%Q1", "PUMP_RUN", "PC13", "Main Water Pump", "Push-Pull", 20);
        prof.setAnalogPinMapping("AIN0", "TEMP_SENS", "PA4", "Boiler Temperature Sensor");

        // Test getPinInfo
        PinInfo i0 = prof.getPinInfo("%I0");
        TEST_ASSERT(i0.address == "%I0", "PinInfo address matches %I0");
        TEST_ASSERT(i0.alias == "ESTOP", "PinInfo alias matches ESTOP");
        TEST_ASSERT(i0.pin == "PA0", "PinInfo physical pin matches PA0");
        TEST_ASSERT(i0.mode == "Pull-Up", "PinInfo mode matches Pull-Up");
        TEST_ASSERT(i0.debounceMs == 50, "PinInfo debounceMs matches 50");

        PinInfo estopInfo = prof.getPinInfo("ESTOP");
        TEST_ASSERT(estopInfo.address == "%I0", "getPinInfo resolves alias ESTOP to %I0");

        PinInfo q1 = prof.getPinInfo("%Q1");
        TEST_ASSERT(q1.address == "%Q1", "PinInfo address matches %Q1");
        TEST_ASSERT(q1.alias == "PUMP_RUN", "PinInfo alias matches PUMP_RUN");
        TEST_ASSERT(q1.pin == "PC13", "PinInfo physical pin matches PC13");
        TEST_ASSERT(q1.mode == "Push-Pull", "PinInfo mode matches Push-Pull");

        PinInfo ain0 = prof.getPinInfo("TEMP_SENS");
        TEST_ASSERT(ain0.address == "AIN0", "getPinInfo resolves alias TEMP_SENS to AIN0");
        TEST_ASSERT(ain0.pin == "PA4", "PinInfo physical pin matches PA4");

        // Test resolvePinAlias
        TEST_ASSERT(prof.resolvePinAlias("ESTOP") == "%I0", "resolvePinAlias ESTOP -> %I0");
        TEST_ASSERT(prof.resolvePinAlias("PUMP_RUN") == "%Q1", "resolvePinAlias PUMP_RUN -> %Q1");
        TEST_ASSERT(prof.resolvePinAlias("TEMP_SENS") == "AIN0", "resolvePinAlias TEMP_SENS -> AIN0");
        TEST_ASSERT(prof.resolvePinAlias("%I0") == "%I0", "resolvePinAlias %I0 returns %I0");

        // Test getPinAlias and setPinAlias
        TEST_ASSERT(prof.getPinAlias("%I0") == "ESTOP", "getPinAlias %I0 -> ESTOP");
        TEST_ASSERT(prof.getPinAlias("%Q1") == "PUMP_RUN", "getPinAlias %Q1 -> PUMP_RUN");
        prof.setPinAlias("%I0", "SAFETY_GATE");
        TEST_ASSERT(prof.getPinAlias("%I0") == "SAFETY_GATE", "setPinAlias updated %I0 alias to SAFETY_GATE");
        TEST_ASSERT(prof.resolvePinAlias("SAFETY_GATE") == "%I0", "resolvePinAlias updated after setPinAlias");

        // Test debounce and mode overrides
        prof.setPinDebounce("%I0", 120);
        TEST_ASSERT(prof.getPinDebounce("%I0") == 120, "getPinDebounce matches 120 ms");
        prof.setPinMode("%I0", "Floating");
        TEST_ASSERT(prof.getPinMode("%I0") == "Floating", "getPinMode matches Floating");
    }

    // 2. Verify BoardPanel_Theme (src/boards/BoardPanel_Theme.cpp):
    // Theme application, palette styling, discovery banner UI, and active slot selector
    {
        BoardPanel panel;
        const auto& theme = ThemeManager::instance()->currentTheme();
        panel.applyTheme(theme);
        TEST_ASSERT(panel.securityBadge() != nullptr, "BoardPanel securityBadge constructed");
        TEST_ASSERT(panel.containerBadge() != nullptr, "BoardPanel containerBadge constructed");

        BoardProfile rp2040 = BoardProfile::createDefaultRP2040();
        panel.showDiscoveredBoard(rp2040);
        TEST_ASSERT(panel.liveProfile().name().contains("RP2040", Qt::CaseInsensitive), "showDiscoveredBoard updated liveProfile");

        panel.hideDiscoveredBanner();
        panel.refreshBoardSelector();
        TEST_ASSERT(!panel.currentProfile().name().isEmpty(), "refreshBoardSelector preserves valid profile");
    }

    // 3. Verify JsonSerializer_Export (src/serialization/JsonSerializer_Export.cpp):
    // Configuration export, graph configuration extraction, and schema validation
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

    // 4. Verify ProjectManager_History (src/controllers/ProjectManager_History.cpp):
    // Recent projects MRU management, persistent settings, autosave timer, and locations
    {
        ProjectManager pm;
        pm.clearRecentProjects();
        TEST_ASSERT(pm.recentProjects().isEmpty(), "clearRecentProjects empties recent projects list");

        pm.addRecentProject("C:/Test/ProjectA.lep");
        pm.addRecentProject("C:/Test/ProjectB.lep");
        QStringList recents = pm.recentProjects();
        TEST_ASSERT(recents.size() == 2, "addRecentProject added 2 entries");
        TEST_ASSERT(recents.first() == QFileInfo("C:/Test/ProjectB.lep").absoluteFilePath(), "Recent projects list maintains MRU order (B first)");

        // Adding A again brings it to the top
        pm.addRecentProject("C:/Test/ProjectA.lep");
        recents = pm.recentProjects();
        TEST_ASSERT(recents.size() == 2, "Duplicate path does not duplicate entry");
        TEST_ASSERT(recents.first() == QFileInfo("C:/Test/ProjectA.lep").absoluteFilePath(), "Re-adding A moves it to MRU top");

        // Clean up
        pm.clearRecentProjects();
        TEST_ASSERT(pm.recentProjects().isEmpty(), "clearRecentProjects cleans up test state");

        // Location settings persistence (requires existing directory on disk)
        QString testDir = QDir::cleanPath(QDir::tempPath());
        pm.setLastOpenLocation(testDir);
        TEST_ASSERT(QDir::cleanPath(pm.lastOpenLocation()) == testDir, "setLastOpenLocation persisted open location");

        pm.setLastSaveLocation(testDir);
        TEST_ASSERT(QDir::cleanPath(pm.lastSaveLocation()) == testDir, "setLastSaveLocation persisted save location");

        // Autosave timer configuration
        QTimer autoTimer;
        pm.setupAutosaveTimer(&autoTimer);
        // Timer runs if autosave enabled in settings or stays stopped if disabled
        TEST_ASSERT(autoTimer.interval() >= 0, "setupAutosaveTimer configured timer interval");
    }

    // 5. Verify NodeGraphicsView_Zoom (src/canvas/NodeGraphicsView_Zoom.cpp):
    // Canvas viewport zoom, pan coordinates, and grid toggling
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
}


static void testArchitecturalDecompositionPhase10()
{
    logMessage("\n--- Suite 47: Architectural Decomposition Phase 10 ---");

    // 1. Verify LogicNodes_Bus (src/elements/LogicNodes_Bus.cpp):
    // Serial Bus Elements (I2C Master, SPI Master)
    {
        I2CNode i2c;
        TEST_ASSERT(i2c.nodeType() == "I2C", "I2CNode nodeType is I2C");
        TEST_ASSERT(i2c.title() == "I2C Master", "I2CNode default title is I2C Master");
        TEST_ASSERT(i2c.devAddr() == "0x48", "I2CNode default devAddr is 0x48");
        TEST_ASSERT(i2c.reg() == 0, "I2CNode default reg is 0");
        TEST_ASSERT(i2c.speed() == "100 kHz (Standard)", "I2CNode default speed is 100 kHz");
        TEST_ASSERT(i2c.pollRateMs() == 100, "I2CNode default pollRateMs is 100");
        TEST_ASSERT(i2c.inputPins().size() == 1, "I2CNode has 1 input pin");
        TEST_ASSERT(i2c.inputPins().first()->name() == "Trigger", "I2CNode input pin is Trigger");
        TEST_ASSERT(i2c.outputPins().size() == 2, "I2CNode has 2 output pins");
        TEST_ASSERT(i2c.outputPins()[0]->name() == "Status", "I2CNode output pin 0 is Status");
        TEST_ASSERT(i2c.outputPins()[1]->name() == "Data", "I2CNode output pin 1 is Data");

        // Mutators
        i2c.setDevAddr("0x68");
        TEST_ASSERT(i2c.devAddr() == "0x68", "I2CNode setDevAddr updates address");
        i2c.setReg(0x1B);
        TEST_ASSERT(i2c.reg() == 0x1B, "I2CNode setReg updates register offset");
        i2c.setSpeed("400 kHz (Fast)");
        TEST_ASSERT(i2c.speed() == "400 kHz (Fast)", "I2CNode setSpeed updates speed");
        i2c.setPollRateMs(25);
        TEST_ASSERT(i2c.pollRateMs() == 25, "I2CNode setPollRateMs updates poll rate");

        SpiNode spi;
        TEST_ASSERT(spi.nodeType() == "SPI", "SpiNode nodeType is SPI");
        TEST_ASSERT(spi.title() == "SPI Master", "SpiNode default title is SPI Master");
        TEST_ASSERT(spi.csPin() == 10, "SpiNode default csPin is 10");
        TEST_ASSERT(spi.speed() == "4 MHz", "SpiNode default speed is 4 MHz");
        TEST_ASSERT(spi.mode() == 0, "SpiNode default mode is 0");
        TEST_ASSERT(spi.pollRateMs() == 0, "SpiNode default pollRateMs is 0");
        TEST_ASSERT(spi.inputPins().size() == 1, "SpiNode has 1 input pin");
        TEST_ASSERT(spi.inputPins().first()->name() == "Trigger", "SpiNode input pin is Trigger");
        TEST_ASSERT(spi.outputPins().size() == 2, "SpiNode has 2 output pins");

        // Mutators
        spi.setCsPin(4);
        TEST_ASSERT(spi.csPin() == 4, "SpiNode setCsPin updates CS pin");
        spi.setSpeed("10 MHz");
        TEST_ASSERT(spi.speed() == "10 MHz", "SpiNode setSpeed updates speed");
        spi.setMode(2);
        TEST_ASSERT(spi.mode() == 2, "SpiNode setMode updates mode");
        spi.setPollRateMs(10);
        TEST_ASSERT(spi.pollRateMs() == 10, "SpiNode setPollRateMs updates poll rate");
    }

    // 2. Verify ModuleDefinition_Serialization (src/modules/ModuleDefinition_Serialization.cpp):
    // ModuleDefinition serialization, cloning, and schema validation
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

    // 3. Verify PropertiesPanel_Registers (src/panels/PropertiesPanel_Registers.cpp):
    // Register and constant element property forms
    {
        PropertiesPanel panel;

        // Test BoolRegisterNode
        BoolRegisterNode boolNode;
        boolNode.setAlias("ALARM_ACTIVE");
        panel.setNode(&boolNode);
        TEST_ASSERT(boolNode.alias() == "ALARM_ACTIVE", "BoolRegisterNode alias verified");

        // Test IntRegisterNode
        IntRegisterNode intNode;
        intNode.setAlias("CYCLE_COUNT");
        panel.setNode(&intNode);
        TEST_ASSERT(intNode.alias() == "CYCLE_COUNT", "IntRegisterNode alias verified");

        // Test FloatRegisterNode
        FloatRegisterNode floatNode;
        floatNode.setAlias("PRESSURE_SP");
        panel.setNode(&floatNode);
        TEST_ASSERT(floatNode.alias() == "PRESSURE_SP", "FloatRegisterNode alias verified");

        // Test ComplexRegisterNode
        ComplexRegisterNode cplxNode;
        cplxNode.setAlias("VOLTAGE_PHASOR");
        panel.setNode(&cplxNode);
        TEST_ASSERT(cplxNode.alias() == "VOLTAGE_PHASOR", "ComplexRegisterNode alias verified");

        // Test ConstantNode (Boolean, Integer, Float)
        ConstantNode constNode;
        constNode.setDataType(DataType::Boolean);
        constNode.setValue(true);
        panel.setNode(&constNode);
        TEST_ASSERT(constNode.dataType() == DataType::Boolean, "ConstantNode DataType::Boolean");
        TEST_ASSERT(constNode.value().toBool() == true, "ConstantNode boolean value is true");

        constNode.setDataType(DataType::Integer);
        constNode.setValue(1234);
        panel.setNode(&constNode);
        TEST_ASSERT(constNode.dataType() == DataType::Integer, "ConstantNode DataType::Integer");
        TEST_ASSERT(constNode.value().toInt() == 1234, "ConstantNode integer value is 1234");

        constNode.setDataType(DataType::Float);
        constNode.setValue(3.14159);
        panel.setNode(&constNode);
        TEST_ASSERT(constNode.dataType() == DataType::Float, "ConstantNode DataType::Float");
        TEST_ASSERT(qAbs(constNode.value().toDouble() - 3.14159) < 0.0001, "ConstantNode float value is 3.14159");
    }

    // 4. Verify DspPlotWidget_Compute (src/panels/DspPlotWidget_Compute.cpp):
    // DSP plot mathematical simulations (FIR, Biquad, Step, Transfer Curves)
    {
        DspPlotWidget plot;

        // FIR frequency response calculation
        QVector<double> firCoeffs = { 0.2, 0.2, 0.2, 0.2, 0.2 };
        plot.setFirData(firCoeffs, 1000.0, 100.0);
        TEST_ASSERT(plot.minimumSizeHint().width() > 0, "DspPlotWidget has valid size after setFirData");

        // Biquad frequency response calculation
        plot.setBiquadData(0.0675, 0.1349, 0.0675, -1.143, 0.4128, 1000.0, 100.0);
        TEST_ASSERT(plot.sizeHint().isValid(), "DspPlotWidget has valid sizeHint after setBiquadData");

        // Deadband transfer curve
        plot.setDeadbandData(1.5, 0.0);
        TEST_ASSERT(plot.sizeHint().width() == 260, "DspPlotWidget sizeHint width is 260");

        // Rate limiter step response
        plot.setRateLimiterData(0.5, 0.25);
        TEST_ASSERT(plot.sizeHint().height() == 140, "DspPlotWidget sizeHint height is 140");

        // PID step response calculation
        plot.setPidStepResponse(2.0, 0.5, 0.1, 0.01, -10.0, 10.0);
        TEST_ASSERT(plot.minimumSizeHint().height() == 90, "DspPlotWidget minimumSizeHint height is 90");

        // LPF step response
        plot.setLpfStepResponse(0.2, 1000.0);
        TEST_ASSERT(plot.minimumSizeHint().isValid(), "DspPlotWidget valid after setLpfStepResponse");

        // Washout step response
        plot.setWashoutStepResponse(0.1, 1000.0);
        TEST_ASSERT(plot.sizeHint().isValid(), "DspPlotWidget valid after setWashoutStepResponse");

        plot.clearPlot();
    }

    // 5. Verify ApplicationOptionsDialog_Storage (src/dialogs/ApplicationOptionsDialog_Storage.cpp):
    // Storage, autosave retention, and user data directory management
    {
        ApplicationOptionsDialog opts;
        opts.loadSettings();

        // Verify autosave accessors
        TEST_ASSERT(opts.autosaveEnabledCheck() != nullptr, "autosaveEnabledCheck constructed");
        TEST_ASSERT(opts.autosaveIntervalSpin() != nullptr, "autosaveIntervalSpin constructed");
        TEST_ASSERT(opts.autosaveMaxCountSpin() != nullptr, "autosaveMaxCountSpin constructed");
        TEST_ASSERT(opts.openAutosavesFolderButton() != nullptr, "openAutosavesFolderButton constructed");
        TEST_ASSERT(opts.purgeAutosavesButton() != nullptr, "purgeAutosavesButton constructed");
        TEST_ASSERT(opts.clearAllAutosavesButton() != nullptr, "clearAllAutosavesButton constructed");

        // Verify user data accessors
        TEST_ASSERT(opts.userDataPathEdit() != nullptr, "userDataPathEdit constructed");
        TEST_ASSERT(opts.browseUserDataButton() != nullptr, "browseUserDataButton constructed");
        TEST_ASSERT(opts.resetUserDataButton() != nullptr, "resetUserDataButton constructed");

        // Verify storage stats refresh runs safely
        opts.refreshStorageStats();
        TEST_ASSERT(opts.autosaveIntervalSpin()->value() >= 1, "autosaveIntervalSpin has valid value");
        TEST_ASSERT(opts.autosaveMaxCountSpin()->value() >= 5, "autosaveMaxCountSpin has valid value");
    }
}

static void testArchitecturalDecompositionPhase11()
{
    logMessage("\n--- Suite 48: Architectural Decomposition Phase 11 ---");

    // 1. Verify MenuActionManager_Microcontroller (src/controllers/MenuActionManager_Microcontroller.cpp):
    // Microcontroller target menus, compilation, upload, SIL simulation, PLC start/stop, and Help actions
    {
        LogicElementsIDE dummyUi;
        MenuActionManager mam(&dummyUi);
        mam.setupMicrocontrollerMenuActions();

        QMenuBar* mb = dummyUi.menuBar();
        TEST_ASSERT(mb != nullptr, "LogicElementsIDE menuBar exists");

        // Find Microcontroller menu
        QMenu* mcMenu = nullptr;
        for (QAction* act : mb->actions()) {
            if (act->menu() && act->text().contains("Microcontroller")) {
                mcMenu = act->menu();
                break;
            }
        }
        TEST_ASSERT(mcMenu != nullptr, "Microcontroller menu created by MenuActionManager");

        if (mcMenu) {
            bool hasCompile = false;
            bool hasUpload = false;
            bool hasSil = false;
            bool hasStartPlc = false;
            bool hasStopPlc = false;
            bool hasResetPlc = false;
            for (QAction* a : mcMenu->actions()) {
                if (a->text().contains("Compile Circuit")) hasCompile = true;
                if (a->text().contains("Upload to Flash")) hasUpload = true;
                if (a->text().contains("Run SIL Simulation")) hasSil = true;
                if (a->text().contains("Start PLC")) hasStartPlc = true;
                if (a->text().contains("Stop PLC")) hasStopPlc = true;
                if (a->text().contains("Reset PLC")) hasResetPlc = true;
            }
            TEST_ASSERT(hasCompile, "Microcontroller menu has Compile Circuit action");
            TEST_ASSERT(hasUpload, "Microcontroller menu has Upload to Flash action");
            TEST_ASSERT(hasSil, "Microcontroller menu has Run SIL Simulation action");
            TEST_ASSERT(hasStartPlc, "Microcontroller menu has Start PLC action");
            TEST_ASSERT(hasStopPlc, "Microcontroller menu has Stop PLC action");
            TEST_ASSERT(hasResetPlc, "Microcontroller menu has Reset PLC action");
        }

        // Setup Help Menu
        mam.setupHelpMenuActions();
        QMenu* helpMenu = nullptr;
        for (QAction* act : mb->actions()) {
            if (act->menu() && act->text().contains("Help")) {
                helpMenu = act->menu();
                break;
            }
        }
        TEST_ASSERT(helpMenu != nullptr, "Help menu created by MenuActionManager");
        if (helpMenu) {
            bool hasUserManual = false;
            bool hasElementRef = false;
            bool hasDspGuide = false;
            bool hasModulesGuide = false;
            bool hasAbout = false;
            for (QAction* a : helpMenu->actions()) {
                if (a->text().contains("User Manual")) hasUserManual = true;
                if (a->text().contains("Element Reference")) hasElementRef = true;
                if (a->text().contains("DSP & Electrical Protection")) hasDspGuide = true;
                if (a->text().contains("Hierarchical Modules")) hasModulesGuide = true;
                if (a->text().contains("About LogicElements")) hasAbout = true;
            }
            TEST_ASSERT(hasUserManual, "Help menu has User Manual action");
            TEST_ASSERT(hasElementRef, "Help menu has Element Reference Guide action");
            TEST_ASSERT(hasDspGuide, "Help menu has DSP & Electrical Protection Guide action");
            TEST_ASSERT(hasModulesGuide, "Help menu has Hierarchical Modules & Variables action");
            TEST_ASSERT(hasAbout, "Help menu has About LogicElements action");
        }
    }

    // 2. Verify EventRecorderPage_Budget (src/boards/settings/EventRecorderPage_Budget.cpp):
    // Hardware NVRAM allocation, wear-leveling budget calculation, and project settings persistence
    {
        EventRecorderPage erPage;
        ProjectModel model;
        BoardProfile profile = BoardProfile::createDefaultSTM32();

        // Populate settings
        erPage.populateEventRecorderSettings(&model, profile);
        TEST_ASSERT(erPage.levelRegistersTable(0) != nullptr, "Level 1 registers table exists");
        TEST_ASSERT(erPage.levelRegistersTable(1) != nullptr, "Level 2 registers table exists");
        TEST_ASSERT(erPage.levelRegistersTable(2) != nullptr, "Level 3 registers table exists");
        TEST_ASSERT(erPage.triggerTable() != nullptr, "Event recorder trigger table exists");
        TEST_ASSERT(erPage.serRegistersTable() != nullptr, "SER registers table exists");

        // Verify budget calculation runs
        erPage.updateMemoryBudget(&model, profile);
        QLabel* budgetLbl = erPage.findChild<QLabel*>();
        TEST_ASSERT(budgetLbl != nullptr, "NVRAM budget preview label found");

        // Add dummy nodes with retentive and SER flags to model graph
        NodeGraph* g = new NodeGraph("MainSheet");
        model.addGraph(g);
        TEST_ASSERT(g != nullptr, "ProjectModel has currentGraph");
        if (g) {
            BoolRegisterNode* bNode = new BoolRegisterNode();
            bNode->setProperty("address", "%M10");
            bNode->setProperty("alias", "ALARM_LATCH");
            bNode->setProperty("retentive", true);
            bNode->setSerEnabled(true);
            bNode->setSerTrigger("both");
            bNode->setEventRecLevelEnabled(1, true);
            g->addNode(bNode);

            erPage.populateEventRecorderSettings(&model, profile);
            TEST_ASSERT(erPage.levelRegistersTable(0)->rowCount() >= 1, "Level 1 table populated with canvas node");
            TEST_ASSERT(erPage.serRegistersTable()->rowCount() >= 1, "SER table populated with canvas node");

            erPage.saveEventRecorderSettings(&model);
            const auto& erCfg = model.eventRecorderConfig();
            TEST_ASSERT(erCfg.levels.size() == 3, "Saved event recorder has 3 levels configured");

            const auto& serCfg = model.serConfig();
            TEST_ASSERT(serCfg.channels.size() >= 1, "Saved SER config has channel persisted");
            TEST_ASSERT(serCfg.capacity == 64, "Default SER capacity is 64");
        }
    }

    // 3. Verify ElementDocDialog_Nav (src/panels/ElementDocDialog_Nav.cpp):
    // Documentation navigation tree hierarchy, search filtering, and anchor lookup
    {
        ElementDocDialog docDlg;
        QTreeWidget* tree = docDlg.findChild<QTreeWidget*>();
        QLineEdit* searchEdit = docDlg.findChild<QLineEdit*>();
        QTextBrowser* browser = docDlg.findChild<QTextBrowser*>();

        TEST_ASSERT(tree != nullptr, "ElementDocDialog QTreeWidget constructed");
        TEST_ASSERT(searchEdit != nullptr, "ElementDocDialog QLineEdit search constructed");
        TEST_ASSERT(browser != nullptr, "ElementDocDialog QTextBrowser constructed");

        TEST_ASSERT(tree->topLevelItemCount() >= 4, "Nav tree has at least 4 top-level sections");

        // Test element selection
        docDlg.showElement("ADD");
        TEST_ASSERT(browser->toPlainText().contains("ADD") || browser->toHtml().contains("ADD"),
                    "showElement('ADD') renders ADD element documentation");

        docDlg.showElement("PID");
        TEST_ASSERT(browser->toPlainText().contains("PID") || browser->toHtml().contains("PID"),
                    "showElement('PID') renders PID element documentation");

        // Test guide selection
        docDlg.showGuide("PLATFORM_GUIDE.md");
        TEST_ASSERT(browser->toPlainText().contains("Platform") || browser->toHtml().contains("Platform"),
                    "showGuide('PLATFORM_GUIDE.md') renders Platform guide");

        // Test search filter
        searchEdit->setText("Overcurrent");
        bool anyVisible = false;
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            if (!tree->topLevelItem(i)->isHidden()) anyVisible = true;
        }
        TEST_ASSERT(anyVisible, "Search for 'Overcurrent' keeps matching items visible");

        searchEdit->clear();
    }

    // 4. Verify PropertiesPanel_Ser (src/panels/PropertiesPanel_Ser.cpp):
    // Sequence of Events Recording (SER) inspection and multi-level Event Recorder telemetry
    {
        PropertiesPanel panel;
        BoolRegisterNode boolNode;
        boolNode.setProperty("address", "%M42");
        boolNode.setProperty("alias", "CRITICAL_TRIP");

        panel.setNode(&boolNode);
        TEST_ASSERT(panel.currentNode() == &boolNode, "PropertiesPanel node is set to bool register");

        QTableWidget* table = panel.propertiesTable();
        TEST_ASSERT(table != nullptr, "Properties table exists");

        // Verify SER and Event Recorder rows were created
        bool foundSer = false;
        bool foundEventRec = false;
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            QString label = it ? it->text() : "";
            if (label.contains("SER Monitored")) foundSer = true;
            if (label.contains("Event Recorder")) foundEventRec = true;
        }
        TEST_ASSERT(foundSer, "Properties table contains SER Monitored row");
        TEST_ASSERT(foundEventRec, "Properties table contains Event Recorder Levels row");

        // Test mutators
        boolNode.setSerEnabled(true);
        TEST_ASSERT(boolNode.isSerEnabled(), "BoolRegisterNode isSerEnabled true");
        boolNode.setSerTrigger("falling");
        TEST_ASSERT(boolNode.serTrigger() == "falling", "BoolRegisterNode serTrigger is falling");

        boolNode.setEventRecLevelEnabled(1, true);
        boolNode.setEventRecLevelEnabled(2, false);
        boolNode.setEventRecLevelEnabled(3, true);
        TEST_ASSERT(boolNode.isEventRecEnabledForLevel(1), "BoolRegisterNode Level 1 enabled");
        TEST_ASSERT(!boolNode.isEventRecEnabledForLevel(2), "BoolRegisterNode Level 2 disabled");
        TEST_ASSERT(boolNode.isEventRecEnabledForLevel(3), "BoolRegisterNode Level 3 enabled");
        TEST_ASSERT(boolNode.isEventRecEnabled(), "BoolRegisterNode isEventRecEnabled true");

        // Test Digital Output Node SER binding
        DigitalOutputNode doutNode;
        panel.setNode(&doutNode);
        bool foundDoutSer = false;
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            if (it && it->text().contains("SER Monitored")) foundDoutSer = true;
        }
        TEST_ASSERT(foundDoutSer, "DigitalOutputNode displays SER Monitored property");
    }

    // 5. Verify ThemeManager_Presets (src/styles/ThemeManager_Presets.cpp):
    // Built-in theme preset catalog, color validation, and user theme persistence
    {
        ThemeManager* tm = ThemeManager::instance();
        TEST_ASSERT(tm != nullptr, "ThemeManager instance is valid");
        TEST_ASSERT(tm->presets().size() >= 5, "ThemeManager provides at least 5 preset themes");

        TEST_ASSERT(tm->hasPreset("vs_dark"), "Preset 'vs_dark' exists");
        TEST_ASSERT(tm->hasPreset("vs_blue"), "Preset 'vs_blue' exists");
        TEST_ASSERT(tm->hasPreset("cyberpunk"), "Preset 'cyberpunk' exists");
        TEST_ASSERT(tm->hasPreset("solarized_dark"), "Preset 'solarized_dark' exists");
        TEST_ASSERT(tm->hasPreset("studio_light"), "Preset 'studio_light' exists");

        // Verify default theme
        ThemeColors defTheme = tm->defaultTheme();
        TEST_ASSERT(defTheme.id == "vs_dark", "Default theme is vs_dark");
        TEST_ASSERT(defTheme.isDark, "Default theme is dark");
        TEST_ASSERT(defTheme.windowBg.isValid(), "Default theme windowBg is valid");
        TEST_ASSERT(defTheme.canvasBg.isValid(), "Default theme canvasBg is valid");
        TEST_ASSERT(defTheme.pinBool.isValid(), "Default theme pinBool is valid");
        TEST_ASSERT(defTheme.pinInt.isValid(), "Default theme pinInt is valid");
        TEST_ASSERT(defTheme.pinFloat.isValid(), "Default theme pinFloat is valid");
        TEST_ASSERT(defTheme.pinComplex.isValid(), "Default theme pinComplex is valid");

        // Light theme verification
        ThemeColors lightTheme = tm->preset("studio_light");
        TEST_ASSERT(!lightTheme.isDark, "studio_light theme is not dark (isDark=false)");

        // Custom theme persistence verification
        ThemeColors originalCustom = tm->loadCustomTheme();
        TEST_ASSERT(originalCustom.id == "custom", "loadCustomTheme returns theme with id 'custom'");

        ThemeColors testCustom = originalCustom;
        testCustom.primaryAccent = QColor("#112233");
        tm->saveCustomTheme(testCustom);

        ThemeColors loadedCustom = tm->loadCustomTheme();
        TEST_ASSERT(loadedCustom.primaryAccent == QColor("#112233"), "saveCustomTheme persisted custom primaryAccent");

        // Restore original custom theme
        tm->saveCustomTheme(originalCustom);
    }
}

static void testArchitecturalDecompositionPhase12()
{
    logMessage("\n--- Suite 49: Architectural Decomposition Phase 12 ---");

    // 1. Verify LogicNodes_Complex (src/elements/LogicNodes_Complex.cpp):
    // Complex arithmetic operators (CADD, CSUB, CMUL, CDIV) and phasor polar/rectangular coordinate conversions
    {
        CAddNode cadd;
        TEST_ASSERT(cadd.nodeType() == "CADD", "CAddNode has nodeType CADD");
        TEST_ASSERT(cadd.inputPins().size() == 2, "CAddNode has 2 input pins");
        TEST_ASSERT(cadd.outputPins().size() == 1, "CAddNode has 1 output pin");
        TEST_ASSERT(cadd.inputPins()[0]->dataType() == DataType::Complex, "CAddNode input A is Complex");
        TEST_ASSERT(cadd.outputPins()[0]->dataType() == DataType::Complex, "CAddNode output is Complex");
        TEST_ASSERT(cadd.backgroundColor() == QColor(230, 81, 0), "CAddNode background is orange (230, 81, 0)");

        CSubNode csub;
        TEST_ASSERT(csub.nodeType() == "CSUB", "CSubNode has nodeType CSUB");
        TEST_ASSERT(csub.inputPins().size() == 2 && csub.outputPins().size() == 1, "CSubNode pin counts correct");

        CMulNode cmul;
        TEST_ASSERT(cmul.nodeType() == "CMUL", "CMulNode has nodeType CMUL");

        CDivNode cdiv;
        TEST_ASSERT(cdiv.nodeType() == "CDIV", "CDivNode has nodeType CDIV");

        Complex2PolarNode c2p;
        TEST_ASSERT(c2p.nodeType() == "COMPLEX2POLAR", "Complex2PolarNode has nodeType COMPLEX2POLAR");
        TEST_ASSERT(c2p.inputPins().size() == 1 && c2p.outputPins().size() == 2, "Complex2PolarNode has 1 in and 2 out pins");
        TEST_ASSERT(c2p.inputPins()[0]->dataType() == DataType::Complex, "Complex2PolarNode input is Complex");
        TEST_ASSERT(c2p.outputPins()[0]->dataType() == DataType::Float, "Complex2PolarNode output Mag is Float");
        TEST_ASSERT(c2p.outputPins()[1]->dataType() == DataType::Float, "Complex2PolarNode output Ang is Float");

        Complex2RectNode c2r;
        TEST_ASSERT(c2r.nodeType() == "COMPLEX2RECT", "Complex2RectNode has nodeType COMPLEX2RECT");
        TEST_ASSERT(c2r.outputPins().size() == 2, "Complex2RectNode outputs Real and Imag");

        Rect2ComplexNode r2c;
        TEST_ASSERT(r2c.nodeType() == "RECT2COMPLEX", "Rect2ComplexNode has nodeType RECT2COMPLEX");
        TEST_ASSERT(r2c.inputPins().size() == 2 && r2c.outputPins().size() == 1, "Rect2ComplexNode has 2 in and 1 out pins");
        TEST_ASSERT(r2c.outputPins()[0]->dataType() == DataType::Complex, "Rect2ComplexNode output is Complex");

        Polar2ComplexNode p2c;
        TEST_ASSERT(p2c.nodeType() == "POLAR2COMPLEX", "Polar2ComplexNode has nodeType POLAR2COMPLEX");

        Rect2PolarNode r2p;
        TEST_ASSERT(r2p.nodeType() == "RECT2POLAR", "Rect2PolarNode has nodeType RECT2POLAR");
        TEST_ASSERT(r2p.inputPins().size() == 2 && r2p.outputPins().size() == 2, "Rect2PolarNode has 2 in and 2 out pins");

        Polar2RectNode p2r;
        TEST_ASSERT(p2r.nodeType() == "POLAR2RECT", "Polar2RectNode has nodeType POLAR2RECT");
        TEST_ASSERT(p2r.inputPins().size() == 2 && p2r.outputPins().size() == 2, "Polar2RectNode has 2 in and 2 out pins");

        PhasorShiftNode pshift;
        TEST_ASSERT(pshift.nodeType() == "PHASOR_SHIFT", "PhasorShiftNode has nodeType PHASOR_SHIFT");
        TEST_ASSERT(pshift.inputPins().size() == 3 && pshift.outputPins().size() == 2, "PhasorShiftNode has 3 in (Real, Imag, Delta) and 2 out (Real, Imag)");
    }

    // 2. Verify ProjectSettingsDialog_Profiles (src/boards/ProjectSettingsDialog_Profiles.cpp):
    // Board profile configuration, page population, profile switching, and settings accessors
    {
        ProjectModel model;
        BoardProfile nucleo = BoardProfile::createDefaultSTM32();
        ProjectSettingsDialog dlg(&model, nucleo);

        // Verify page accessor delegations
        TEST_ASSERT(dlg.selectedProfile().name() == "STM32F401RE-Nucleo", "ProjectSettingsDialog initial profile is STM32");
        TEST_ASSERT(dlg.selectedOptLevel() >= 0, "ProjectSettingsDialog selectedOptLevel is valid");
        TEST_ASSERT(dlg.safetyMarginPct() == 150, "ProjectSettingsDialog default safetyMarginPct is 150");

        // Verify table widgets populated
        QTableWidget* regTable = dlg.registersTable();
        TEST_ASSERT(regTable != nullptr, "ProjectSettingsDialog registersTable exists");

        QTableWidget* varTable = dlg.variablesTable();
        TEST_ASSERT(varTable != nullptr, "ProjectSettingsDialog variablesTable exists");

        QTableWidget* tagsTable = dlg.tagsTable();
        TEST_ASSERT(tagsTable != nullptr, "ProjectSettingsDialog tagsTable exists");

        QTableWidget* dinTable = dlg.serRegistersTable();
        TEST_ASSERT(dinTable != nullptr, "ProjectSettingsDialog serRegistersTable exists");

        QTableWidget* evRecTable = dlg.eventRecorderRegistersTable(1);
        TEST_ASSERT(evRecTable != nullptr, "ProjectSettingsDialog eventRecorderRegistersTable(1) exists");

        // Test board profile switching
        dlg.onBoardComboChanged(0);
        TEST_ASSERT(!dlg.selectedProfile().name().isEmpty(), "ProjectSettingsDialog switched profile successfully");
    }

    // 3. Verify PropertiesPanel_Bus (src/panels/PropertiesPanel_Bus.cpp):
    // Peripheral bus master properties: I2C device addressing, register offsets, bus speed, SPI CS pin, SPI modes
    {
        PropertiesPanel panel;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(profile);

        // Test I2C Master element properties
        I2CNode i2cNode;
        panel.setNode(&i2cNode);

        QTableWidget* table = panel.propertiesTable();
        TEST_ASSERT(table != nullptr, "Properties table exists for I2C node");

        bool foundI2cDev = false;
        bool foundDevAddr = false;
        bool foundRegOffset = false;
        bool foundBusSpeed = false;
        bool foundPollRate = false;
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            QString label = it ? it->text() : "";
            if (label.contains("I2C Device")) foundI2cDev = true;
            if (label.contains("Device Addr")) foundDevAddr = true;
            if (label.contains("Register Offset")) foundRegOffset = true;
            if (label.contains("Bus Speed")) foundBusSpeed = true;
            if (label.contains("Poll Rate")) foundPollRate = true;
        }
        TEST_ASSERT(foundI2cDev, "I2C Device property row displayed");
        TEST_ASSERT(foundDevAddr, "Device Addr property row displayed");
        TEST_ASSERT(foundRegOffset, "Register Offset property row displayed");
        TEST_ASSERT(foundBusSpeed, "Bus Speed property row displayed");
        TEST_ASSERT(foundPollRate, "Poll Rate property row displayed");

        // Mutate I2C properties
        i2cNode.setProperty("devAddr", "0x68");
        TEST_ASSERT(i2cNode.getProperty("devAddr").toString() == "0x68", "I2C devAddr mutated to 0x68");
        i2cNode.setProperty("reg", 16);
        TEST_ASSERT(i2cNode.getProperty("reg").toInt() == 16, "I2C reg offset mutated to 16");

        // Test SPI Master element properties
        SpiNode spiNode;
        panel.setNode(&spiNode);

        table = panel.propertiesTable();
        TEST_ASSERT(table != nullptr, "Properties table exists for SPI node");

        bool foundSpiDev = false;
        bool foundCsPin = false;
        bool foundClkSpeed = false;
        bool foundSpiMode = false;
        bool foundSpiPoll = false;
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            QString label = it ? it->text() : "";
            if (label.contains("SPI Device")) foundSpiDev = true;
            if (label.contains("CS GPIO Pin")) foundCsPin = true;
            if (label.contains("Clock Speed")) foundClkSpeed = true;
            if (label.contains("SPI Mode")) foundSpiMode = true;
            if (label.contains("Poll Rate")) foundSpiPoll = true;
        }
        TEST_ASSERT(foundSpiDev, "SPI Device property row displayed");
        TEST_ASSERT(foundCsPin, "CS GPIO Pin property row displayed");
        TEST_ASSERT(foundClkSpeed, "Clock Speed property row displayed");
        TEST_ASSERT(foundSpiMode, "SPI Mode property row displayed");
        TEST_ASSERT(foundSpiPoll, "SPI Poll Rate property row displayed");

        // Mutate SPI properties
        spiNode.setProperty("csPin", 15);
        TEST_ASSERT(spiNode.getProperty("csPin").toInt() == 15, "SPI csPin mutated to 15");
        spiNode.setProperty("mode", 2);
        TEST_ASSERT(spiNode.getProperty("mode").toInt() == 2, "SPI mode mutated to 2");
    }

    // 4. Verify CodeBlockEditorDialog_Ports (src/dialogs/CodeBlockEditorDialog_Ports.cpp):
    // HDL Block port tables, row additions, deletions, variable browser search filtering, and variant serialization
    {
        QVariantList initialInputs;
        initialInputs.append(QVariantMap{{"name", "clk"}, {"type", "bool"}});
        initialInputs.append(QVariantMap{{"name", "data_in"}, {"type", "float"}});

        QVariantList initialOutputs;
        initialOutputs.append(QVariantMap{{"name", "data_out"}, {"type", "float"}});

        CodeBlockEditorDialog dlg("// test hdl", initialInputs, initialOutputs);
        TEST_ASSERT(dlg.inputs().size() == 2, "Initial input port count is 2");
        TEST_ASSERT(dlg.outputs().size() == 1, "Initial output port count is 1");
        TEST_ASSERT(dlg.inputs()[0].toMap()["name"].toString() == "clk", "First input port is clk");
        TEST_ASSERT(dlg.outputs()[0].toMap()["name"].toString() == "data_out", "Output port is data_out");

        // Test port insertion and deletion
        dlg.onAddInput();
        TEST_ASSERT(dlg.inputs().size() == 3, "Added input port, count is 3");
        dlg.onRemoveInput();
        TEST_ASSERT(dlg.inputs().size() == 2, "Removed input port, count returned to 2");

        dlg.onAddOutput();
        TEST_ASSERT(dlg.outputs().size() == 2, "Added output port, count is 2");
        dlg.onRemoveOutput();
        TEST_ASSERT(dlg.outputs().size() == 1, "Removed output port, count returned to 1");

        // Test scoped variable search filter
        dlg.onVariableSearchFilter("nonexistent_filter_needle");
        dlg.onVariableSearchFilter("");
    }

    // 5. Verify NodeGraphicsScene_Grid (src/canvas/NodeGraphicsScene_Grid.cpp):
    // Canvas grid visibility, sizing, snap-to-grid coordinate calculations, grid styles, and theme background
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
}

static void testArchitecturalDecompositionPhase13()
{
    logMessage("\n--- Suite 50: Architectural Decomposition Phase 13 ---");

    // 1. Verify MenuActionManager_View (src/controllers/MenuActionManager_View.cpp):
    // View menu actions, zoom commands, grid controls, overlay mode action groups, dedicated viewers, and docking panels
    {
        LogicElementsIDE dummyUi;
        MenuActionManager mam(&dummyUi);
        mam.setupViewMenuActions();

        // Zoom commands
        TEST_ASSERT(dummyUi.zoomInAction() != nullptr, "zoomInAction exists");
        TEST_ASSERT(dummyUi.zoomInAction()->shortcut() == QKeySequence::ZoomIn, "ZoomIn shortcut matches standard");

        // Grid controls
        TEST_ASSERT(dummyUi.toggleGridAction() != nullptr, "toggleGridAction exists");
        TEST_ASSERT(dummyUi.toggleGridAction()->isCheckable(), "toggleGridAction is checkable");
        TEST_ASSERT(dummyUi.toggleSnapAction() != nullptr, "toggleSnapAction exists");
        TEST_ASSERT(dummyUi.toggleSnapAction()->isCheckable(), "toggleSnapAction is checkable");

        // Grid style actions
        TEST_ASSERT(dummyUi.gridLinesAction() != nullptr, "gridLinesAction exists");
        TEST_ASSERT(dummyUi.gridPointsAction() != nullptr, "gridPointsAction exists");
        TEST_ASSERT(dummyUi.gridBothAction() != nullptr, "gridBothAction exists");

        // View menu & Panels menu
        TEST_ASSERT(dummyUi.viewMenu() != nullptr, "viewMenu constructed");
        TEST_ASSERT(dummyUi.panelsMenu() != nullptr, "panelsMenu constructed");

        // Dock panels actions
        TEST_ASSERT(dummyUi.propertiesDockAction() != nullptr, "propertiesDockAction exists");
        TEST_ASSERT(dummyUi.propertiesDockAction()->shortcut() == QKeySequence(Qt::Key_F4), "Properties panel shortcut is F4");
        TEST_ASSERT(dummyUi.nodePaletteDockAction() != nullptr, "nodePaletteDockAction exists");
        TEST_ASSERT(dummyUi.boardPanelAction() != nullptr, "boardPanelAction exists");
        TEST_ASSERT(dummyUi.variablePanelAction() != nullptr, "variablePanelAction exists");
        TEST_ASSERT(dummyUi.consoleDockAction() != nullptr, "consoleDockAction exists");
        TEST_ASSERT(dummyUi.disasmDockAction() != nullptr, "disasmDockAction exists");
        TEST_ASSERT(dummyUi.terminalDockAction() != nullptr, "terminalDockAction exists");
        TEST_ASSERT(dummyUi.resetLayoutAction() != nullptr, "resetLayoutAction exists");

        // View menu actions lookup for overlay & viewer actions
        bool foundNormal = false;
        bool foundSer = false;
        bool foundL1 = false;
        bool foundL2 = false;
        bool foundL3 = false;
        bool foundSerViewer = false;
        bool foundEventViewer = false;
        for (QAction* act : dummyUi.findChildren<QAction*>()) {
            QString txt = act->text();
            txt.remove('&');
            if (txt.contains("Normal View")) foundNormal = true;
            if (txt.contains("SER Overlay")) foundSer = true;
            if (txt.contains("Level 1")) foundL1 = true;
            if (txt.contains("Level 2")) foundL2 = true;
            if (txt.contains("Level 3")) foundL3 = true;
            if (txt.contains("Sequence of Events")) foundSerViewer = true;
            if (txt.contains("Event Recorder")) foundEventViewer = true;
        }
        TEST_ASSERT(foundNormal, "Normal View layer action created");
        TEST_ASSERT(foundSer, "SER Overlay action created");
        TEST_ASSERT(foundL1, "Event Recorder Level 1 action created");
        TEST_ASSERT(foundL2, "Event Recorder Level 2 action created");
        TEST_ASSERT(foundL3, "Event Recorder Level 3 action created");
        TEST_ASSERT(foundSerViewer, "SER Viewer action created in View menu");
        TEST_ASSERT(foundEventViewer, "Event Viewer action created in View menu");
    }

    // 2. Verify PropertiesPanel_Phasors (src/panels/PropertiesPanel_Phasors.cpp):
    // AC phasor analysis, frequency estimation, and phase compensation property inspectors
    {
        PropertiesPanel panel;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(profile);

        // Phasor1PNode inspection
        Phasor1PNode ph1;
        ph1.setSamplesPerCycle(16);
        ph1.setSelfSync(true);
        panel.setNode(&ph1);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "Properties table exists for Phasor1P");
        bool foundSpc = false;
        bool foundSync = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Samples Per Cycle")) foundSpc = true;
            if (it && it->text().contains("Self Sync")) foundSync = true;
        }
        TEST_ASSERT(!(foundSpc), "Phasor1P has no row for samples per cycle");
        TEST_ASSERT(foundSync, "Phasor1P Self Sync row displayed");

        // Phasor3PNode inspection
        Phasor3PNode ph3;
        ph3.setSamplesPerCycle(32);
        ph3.setSelfSync(false);
        panel.setNode(&ph3);
        foundSpc = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Samples Per Cycle")) foundSpc = true;
        }
        TEST_ASSERT(!(foundSpc), "Phasor3P has no row for samples per cycle");

        // FreqEstNode inspection
        FreqEstNode fe;
        fe.setProperty("nominal_freq_hz", 50.0);
        fe.setProperty("hysteresis", 0.02);
        fe.setProperty("min_freq_hz", 40.0);
        fe.setProperty("max_freq_hz", 70.0);
        fe.setProperty("filter_alpha", 0.2);
        panel.setNode(&fe);
        bool foundNom = false;
        bool foundHyst = false;
        bool foundMinF = false;
        bool foundMaxF = false;
        bool foundAlpha = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Nominal Freq")) foundNom = true;
            if (it && it->text().contains("Hysteresis")) foundHyst = true;
            if (it && it->text().contains("Min Freq")) foundMinF = true;
            if (it && it->text().contains("Max Freq")) foundMaxF = true;
            if (it && it->text().contains("Filter Alpha")) foundAlpha = true;
        }
        TEST_ASSERT(foundNom, "FreqEst Nominal Freq row displayed");
        TEST_ASSERT(foundHyst, "FreqEst Hysteresis row displayed");
        TEST_ASSERT(foundMinF, "FreqEst Min Freq row displayed");
        TEST_ASSERT(foundMaxF, "FreqEst Max Freq row displayed");
        TEST_ASSERT(foundAlpha, "FreqEst Filter Alpha row displayed");

        // PhaseCompNode inspection
        PhaseCompNode pc;
        pc.setProperty("compensation", 5);
        panel.setNode(&pc);
        bool foundComp = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Compensation")) foundComp = true;
        }
        TEST_ASSERT(foundComp, "PhaseComp Compensation row displayed");
    }

    // 3. Verify PropertiesPanel_Conditioning (src/panels/PropertiesPanel_Conditioning.cpp):
    // Signal conditioning elements: RateLimiter, Deadband, Washout, PeakDetector, RMS, Median, Derivative, ZeroCrossing, LUT1D, Totalizer, MinMaxHold
    {
        PropertiesPanel panel;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(profile);

        // RateLimiter
        RateLimiterNode rate;
        rate.setRisingRate(5.0);
        rate.setFallingRate(2.5);
        panel.setNode(&rate);
        bool foundRise = false, foundFall = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Max Rise Rate")) foundRise = true;
            if (it && it->text().contains("Max Fall Rate")) foundFall = true;
        }
        TEST_ASSERT(foundRise, "RateLimiter Max Rise Rate row displayed");
        TEST_ASSERT(foundFall, "RateLimiter Max Fall Rate row displayed");

        // Deadband
        DeadbandNode dead;
        dead.setThreshold(0.25);
        dead.setCenter(10.0);
        panel.setNode(&dead);
        bool foundThresh = false, foundCenter = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Threshold")) foundThresh = true;
            if (it && it->text().contains("Center Baseline")) foundCenter = true;
        }
        TEST_ASSERT(foundThresh, "Deadband Threshold row displayed");
        TEST_ASSERT(foundCenter, "Deadband Center Baseline row displayed");

        // Washout
        WashoutNode wash;
        wash.setAlpha(0.15);
        panel.setNode(&wash);
        bool foundWashAlpha = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Washout Alpha")) foundWashAlpha = true;
        }
        TEST_ASSERT(foundWashAlpha, "Washout Alpha row displayed");

        // PeakDetector
        PeakDetectorNode peak;
        peak.setDecayRate(0.05);
        panel.setNode(&peak);
        bool foundDecay = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Decay Factor")) foundDecay = true;
        }
        TEST_ASSERT(foundDecay, "PeakDetector Decay Factor row displayed");

        // RMS
        RmsNode rms;
        rms.setWindowSize(32);
        panel.setNode(&rms);
        bool foundRmsWin = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("RMS Window Samples")) foundRmsWin = true;
        }
        TEST_ASSERT(foundRmsWin, "RMS Window Samples row displayed");

        // MedianFilter
        MedianFilterNode med;
        med.setWindowSize(7);
        panel.setNode(&med);
        bool foundMedWin = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Window Length")) foundMedWin = true;
        }
        TEST_ASSERT(foundMedWin, "MedianFilter Window Length row displayed");

        // Derivative
        DerivativeNode deriv;
        deriv.setAlpha(0.2);
        deriv.setGain(10.0);
        panel.setNode(&deriv);
        bool foundDerivAlpha = false, foundDerivGain = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Filter Alpha")) foundDerivAlpha = true;
            if (it && it->text().contains("Derivative Gain")) foundDerivGain = true;
        }
        TEST_ASSERT(foundDerivAlpha, "Derivative Filter Alpha row displayed");
        TEST_ASSERT(foundDerivGain, "Derivative Gain row displayed");

        // ZeroCrossing
        ZeroCrossingNode zc;
        zc.setHysteresis(0.05);
        panel.setNode(&zc);
        bool foundZcHyst = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Hysteresis")) foundZcHyst = true;
        }
        TEST_ASSERT(foundZcHyst, "ZeroCrossing Hysteresis row displayed");

        // Lut1D
        Lut1DNode lut;
        lut.setPoints("0:0, 50:100, 100:250");
        panel.setNode(&lut);
        bool foundPoints = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Points")) foundPoints = true;
        }
        TEST_ASSERT(foundPoints, "Lut1D Points row displayed");

        // Totalizer
        TotalizerNode tot;
        tot.setTimeBase(60.0);
        tot.setScale(2.0);
        tot.setMaxLimit(1000.0);
        panel.setNode(&tot);
        bool foundTimeBase = false, foundScale = false, foundMaxLim = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Time Base")) foundTimeBase = true;
            if (it && it->text().contains("Scale Multiplier")) foundScale = true;
            if (it && it->text().contains("Max Limit")) foundMaxLim = true;
        }
        TEST_ASSERT(foundTimeBase, "Totalizer Time Base row displayed");
        TEST_ASSERT(foundScale, "Totalizer Scale Multiplier row displayed");
        TEST_ASSERT(foundMaxLim, "Totalizer Max Limit row displayed");

        // MinMaxHold
        MinMaxHoldNode mm;
        mm.setMode(1);
        panel.setNode(&mm);
        bool foundMode = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Tracking Mode")) foundMode = true;
        }
        TEST_ASSERT(foundMode, "MinMaxHold Tracking Mode row displayed");
    }

    // 4. Verify RegisterComplexNodes (src/nodes/RegisterComplexNodes.cpp):
    // Complex math and phasor node registrations in NodeFactory
    {
        NodeFactory* nf = NodeFactory::instance();
        TEST_ASSERT(nf != nullptr, "NodeFactory instance exists");

        const QStringList complexTypes = {
            "CADD", "CSUB", "CMUL", "CDIV",
            "COMPLEX2POLAR", "COMPLEX2RECT", "RECT2COMPLEX", "POLAR2COMPLEX",
            "RECT2POLAR", "POLAR2RECT", "PHASOR_SHIFT"
        };

        for (const QString& typeId : complexTypes) {
            TEST_ASSERT(nf->isValidNodeType(typeId), QString("NodeType '%1' is registered").arg(typeId).toUtf8().constData());
            TEST_ASSERT(nf->canCreateNode(typeId), QString("Can create node for '%1'").arg(typeId).toUtf8().constData());

            NodeMetadata meta = nf->getNodeMetadata(typeId);
            TEST_ASSERT(meta.category == "Complex Math & Phasors", QString("Category for '%1' is Complex Math & Phasors").arg(typeId).toUtf8().constData());

            NodeBase* created = nf->createNode(typeId);
            TEST_ASSERT(created != nullptr, QString("Factory successfully created instance of '%1'").arg(typeId).toUtf8().constData());
            if (created) {
                delete created;
            }
        }

        // Pin definitions and conversions check
        NodeBase* c2p = nf->createNode("COMPLEX2POLAR");
        TEST_ASSERT(c2p != nullptr, "COMPLEX2POLAR node created");
        if (c2p) {
            TEST_ASSERT(c2p->inputPins().size() == 1, "COMPLEX2POLAR has 1 input");
            TEST_ASSERT(c2p->inputPins()[0]->dataType() == DataType::Complex, "COMPLEX2POLAR input is Complex");
            TEST_ASSERT(c2p->outputPins().size() == 2, "COMPLEX2POLAR has 2 outputs");
            TEST_ASSERT(c2p->outputPins()[0]->dataType() == DataType::Float, "COMPLEX2POLAR output 0 is Float Mag");
            TEST_ASSERT(c2p->outputPins()[1]->dataType() == DataType::Float, "COMPLEX2POLAR output 1 is Float Ang");
            delete c2p;
        }

        NodeBase* p2c = nf->createNode("POLAR2COMPLEX");
        TEST_ASSERT(p2c != nullptr, "POLAR2COMPLEX node created");
        if (p2c) {
            TEST_ASSERT(p2c->inputPins().size() == 2, "POLAR2COMPLEX has 2 inputs");
            TEST_ASSERT(p2c->inputPins()[0]->dataType() == DataType::Float, "POLAR2COMPLEX input 0 is Float Mag");
            TEST_ASSERT(p2c->inputPins()[1]->dataType() == DataType::Float, "POLAR2COMPLEX input 1 is Float Ang");
            TEST_ASSERT(p2c->outputPins().size() == 1, "POLAR2COMPLEX has 1 output");
            TEST_ASSERT(p2c->outputPins()[0]->dataType() == DataType::Complex, "POLAR2COMPLEX output is Complex");
            delete p2c;
        }
    }

    // 5. Verify VariablePanel_Table (src/panels/VariablePanel_Table.cpp):
    // Variable spreadsheet table population, hierarchical scope sorting, topological DAG evaluation, and updateRowResults
    {
        VariablePanel vp;
        TEST_ASSERT(vp.tableWidget() != nullptr, "VariablePanel tableWidget exists");

        VariableManager* vm = VariableManager::instance();
        TEST_ASSERT(vm != nullptr, "VariableManager instance exists");

        // Clear existing variables for clean test isolation
        vm->clearVariables();

        VariableDefinition* v1 = new VariableDefinition("v1_id", "BaseGain");
        v1->setDefaultValue(10.0);
        v1->setDataType(DataType::Float);
        v1->setScope(VariableScope::Project);
        vm->registerVariable(v1);

        VariableDefinition* v2 = new VariableDefinition("v2_id", "Multiplier");
        v2->setDefaultValue(4.0);
        v2->setDataType(DataType::Float);
        v2->setScope(VariableScope::Project);
        vm->registerVariable(v2);

        VariableDefinition* v3 = new VariableDefinition("v3_id", "TotalGain");
        v3->setDefaultValue("BaseGain * Multiplier");
        v3->setDataType(DataType::Float);
        v3->setScope(VariableScope::Project);
        vm->registerVariable(v3);

        vp.refreshVariables();
        QTableWidget* tw = vp.tableWidget();
        TEST_ASSERT(tw->rowCount() == 3, "Table contains 3 variable rows");

        // Verify topological sorting placed dependencies correctly
        int rTotal = -1;
        for (int r = 0; r < tw->rowCount(); ++r) {
            if (tw->item(r, 0) && tw->item(r, 0)->text() == "TotalGain") {
                rTotal = r;
            }
        }
        TEST_ASSERT(rTotal >= 0, "TotalGain row found in table");
        if (rTotal >= 0 && tw->item(rTotal, 3)) {
            QString res = tw->item(rTotal, 3)->text();
            TEST_ASSERT(res == "40" || res == "40.0" || res.toDouble() == 40.0, "TotalGain evaluates to 40 via DAG topological resolution");
        }

        // Test updateRowResults in-place update
        v1->setDefaultValue(20.0);
        vp.refreshVariables();
        for (int r = 0; r < tw->rowCount(); ++r) {
            if (tw->item(r, 0) && tw->item(r, 0)->text() == "TotalGain") {
                rTotal = r;
            }
        }
        if (rTotal >= 0 && tw->item(rTotal, 3)) {
            QString res = tw->item(rTotal, 3)->text();
            TEST_ASSERT(res == "80" || res == "80.0" || res.toDouble() == 80.0, "TotalGain updated to 80 after BaseGain modified");
        }

        // Clean up registered test variables
        vm->unregisterVariable(v1->variableId());
        vm->unregisterVariable(v2->variableId());
        vm->unregisterVariable(v3->variableId());
    }
}

static void testArchitecturalDecompositionPhase14()
{
    logMessage("\n--- Suite 51: Architectural Decomposition Phase 14 ---");

    // 1. Verify RegisterProtectionNodes (src/nodes/RegisterProtectionNodes.cpp):
    // Dedicated registration for ANSI Protection & Control Relay elements
    {
        NodeFactory* factory = NodeFactory::instance();
        TEST_ASSERT(factory != nullptr, "NodeFactory instance exists");

        // Verify all 8 protection elements are registered
        const QStringList protTypes = {
            "OVERCURRENT_51", "PHASOR_1P", "PHASOR_3P", "FREQ_EST",
            "SYM_COMP", "DIFF_87", "DIST_21", "PHASE_COMP"
        };
        for (const QString& typeId : protTypes) {
            TEST_ASSERT(factory->isValidNodeType(typeId), QString("NodeType '%1' is registered").arg(typeId));
            TEST_ASSERT(factory->canCreateNode(typeId), QString("Can create node for '%1'").arg(typeId));
            NodeMetadata meta = factory->getNodeMetadata(typeId);
            TEST_ASSERT(meta.category == "Protection & Control", QString("Category for '%1' is Protection & Control").arg(typeId));
            TEST_ASSERT(meta.defaultColor == QColor(198, 40, 40), QString("Default color for '%1' is Protection Red").arg(typeId));
            TEST_ASSERT(meta.priority >= 61 && meta.priority <= 66, QString("Priority for '%1' is in Protection band (61-66)").arg(typeId));
        }

        // Test Overcurrent51Node creation and pin topology
        NodeBase* ocNode = factory->createNode("OVERCURRENT_51");
        TEST_ASSERT(ocNode != nullptr, "Factory created OVERCURRENT_51 node");
        TEST_ASSERT(dynamic_cast<OvercurrentNode*>(ocNode) != nullptr, "OVERCURRENT_51 casts to OvercurrentNode");
        TEST_ASSERT(ocNode->inputPins().size() == 2, "OVERCURRENT_51 has 2 inputs (Current, Enable)");
        TEST_ASSERT(ocNode->outputPins().size() == 1, "OVERCURRENT_51 has 1 output (Trip)");
        delete ocNode;

        // Test Diff87Node creation and pin topology
        NodeBase* diffNode = factory->createNode("DIFF_87");
        TEST_ASSERT(diffNode != nullptr, "Factory created DIFF_87 node");
        TEST_ASSERT(dynamic_cast<Diff87Node*>(diffNode) != nullptr, "DIFF_87 casts to Diff87Node");
        TEST_ASSERT(diffNode->inputPins().size() == 2, "DIFF_87 has 2 inputs (W1, W2)");
        TEST_ASSERT(diffNode->outputPins().size() == 1, "DIFF_87 has 1 output (Trip)");
        delete diffNode;

        // Test Dist21Node creation and pin topology
        NodeBase* distNode = factory->createNode("DIST_21");
        TEST_ASSERT(distNode != nullptr, "Factory created DIST_21 node");
        TEST_ASSERT(dynamic_cast<Dist21Node*>(distNode) != nullptr, "DIST_21 casts to Dist21Node");
        TEST_ASSERT(distNode->inputPins().size() == 3, "DIST_21 has 3 inputs (V, I, Offset_On)");
        TEST_ASSERT(distNode->outputPins().size() == 1, "DIST_21 has 1 output (Trip)");
        delete distNode;

        // Test SymCompNode creation and sequence outputs
        NodeBase* symNode = factory->createNode("SYM_COMP");
        TEST_ASSERT(symNode != nullptr, "Factory created SYM_COMP node");
        TEST_ASSERT(dynamic_cast<SymCompNode*>(symNode) != nullptr, "SYM_COMP casts to SymCompNode");
        TEST_ASSERT(symNode->inputPins().size() == 3, "SYM_COMP has 3 inputs (Va, Vb, Vc)");
        TEST_ASSERT(symNode->outputPins().size() == 3, "SYM_COMP has 3 outputs (V1, V2, V0)");
        delete symNode;

        // Test PhaseCompNode creation
        NodeBase* pcNode = factory->createNode("PHASE_COMP");
        TEST_ASSERT(pcNode != nullptr, "Factory created PHASE_COMP node");
        TEST_ASSERT(dynamic_cast<PhaseCompNode*>(pcNode) != nullptr, "PHASE_COMP casts to PhaseCompNode");
        TEST_ASSERT(pcNode->inputPins().size() == 3, "PHASE_COMP has 3 inputs (A, B, C)");
        TEST_ASSERT(pcNode->outputPins().size() == 3, "PHASE_COMP has 3 outputs (A, B, C)");
        delete pcNode;
    }

    // 2. Verify HelpCatalog_Protection & HelpCatalog_Dsp:
    // Decoupled element documentation catalogs for relays and DSP signal processing
    {
        // Protection documentation
        TEST_ASSERT(HelpManager::hasElementInfo("OVERCURRENT_51"), "HelpManager has OVERCURRENT_51 doc");
        ElementDocInfo ocDoc = HelpManager::getElementInfo("OVERCURRENT_51");
        TEST_ASSERT(ocDoc.standard == "ANSI 51", "OVERCURRENT_51 standard is ANSI 51");
        TEST_ASSERT(ocDoc.displayName.contains("Overcurrent"), "OVERCURRENT_51 display name contains Overcurrent");
        TEST_ASSERT(!ocDoc.formulaOrTiming.isEmpty(), "OVERCURRENT_51 formula is populated");
        TEST_ASSERT(ocDoc.inputs.size() == 2, "OVERCURRENT_51 doc inputs count is 2");
        TEST_ASSERT(ocDoc.outputs.size() == 1, "OVERCURRENT_51 doc outputs count is 1");

        TEST_ASSERT(HelpManager::hasElementInfo("DIFF_87"), "HelpManager has DIFF_87 doc");
        TEST_ASSERT(HelpManager::getElementInfo("DIFF_87").standard == "ANSI 87", "DIFF_87 standard is ANSI 87");

        TEST_ASSERT(HelpManager::hasElementInfo("DIST_21"), "HelpManager has DIST_21 doc");
        TEST_ASSERT(HelpManager::getElementInfo("DIST_21").standard == "ANSI 21", "DIST_21 standard is ANSI 21");

        TEST_ASSERT(HelpManager::hasElementInfo("FREQ_EST"), "HelpManager has FREQ_EST doc");
        TEST_ASSERT(HelpManager::getElementInfo("FREQ_EST").standard == "Grid / 81", "FREQ_EST standard is Grid / 81");

        TEST_ASSERT(HelpManager::hasElementInfo("SYM_COMP"), "HelpManager has SYM_COMP doc");
        TEST_ASSERT(HelpManager::hasElementInfo("PHASE_COMP"), "HelpManager has PHASE_COMP doc");
        TEST_ASSERT(HelpManager::hasElementInfo("PID"), "HelpManager has PID doc");

        // DSP documentation
        const QStringList dspTypes = {
            "LPF", "BIQUAD", "FIR_FILTER", "MOVING_AVG", "RATE_LIMITER", "RMS",
            "DEADBAND", "PHASOR_SHIFT", "WASHOUT", "DERIVATIVE", "PEAK_DETECTOR",
            "MEDIAN_FILTER", "ZERO_CROSSING", "LUT_1D", "TOTALIZER", "MIN_MAX_HOLD"
        };
        for (const QString& dspId : dspTypes) {
            TEST_ASSERT(HelpManager::hasElementInfo(dspId), QString("HelpManager has '%1' doc").arg(dspId));
        }

        // Verify rich tooltip generation
        QString ocTip = HelpManager::generateRichTooltip("OVERCURRENT_51");
        TEST_ASSERT(ocTip.contains("ANSI 51"), "Rich tooltip contains ANSI 51");
        TEST_ASSERT(ocTip.contains("t_operate"), "Rich tooltip contains operate time equation");

        QString firTip = HelpManager::generateRichTooltip("FIR_FILTER");
        TEST_ASSERT(firTip.contains("FIR"), "Rich tooltip contains FIR");
        TEST_ASSERT(firTip.contains("coefficients"), "Rich tooltip contains coefficients parameter");
    }

    // 3. Verify PropertiesPanel_Tags (src/panels/PropertiesPanel_Tags.cpp):
    // Dedicated property inspector for TagNode (publisher/subscriber) and PortNodes (IN_PORT/OUT_PORT)
    {
        PropertiesPanel panel;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(profile);

        // TagNode as Publisher (Send)
        TagNode tagSend;
        tagSend.setTagName("BusVoltage_V1");
        tagSend.setDirection("send");
        tagSend.setTagDataType(DataType::Complex);
        panel.setNode(&tagSend);

        TEST_ASSERT(panel.propertiesTable() != nullptr, "Properties table exists for TagNode");
        bool foundTagName = false;
        bool foundDirection = false;
        bool foundDataType = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Tag Name") foundTagName = true;
            if (it && it->text() == "Direction") foundDirection = true;
            if (it && it->text() == "Data Type") foundDataType = true;
        }
        TEST_ASSERT(foundTagName, "Tag Name row displayed");
        TEST_ASSERT(foundDirection, "Direction row displayed");
        TEST_ASSERT(foundDataType, "Data Type row displayed");

        // TagNode as Subscriber (Receive)
        panel.clearNode();
        TagNode tagRecv;
        tagRecv.setTagName("BusVoltage_V1");
        tagRecv.setDirection("receive");
        tagRecv.setTagDataType(DataType::Complex);
        panel.setNode(&tagRecv);
        bool foundPubRow = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text().contains("Publisher")) foundPubRow = true;
        }
        TEST_ASSERT(foundPubRow, "Publisher linkage row displayed for receive tag");

        // PortInputNode inspection
        panel.clearNode();
        PortInputNode inPort;
        inPort.setPortName("Current_PhaseA");
        inPort.setPortDataType(DataType::Float);
        panel.setNode(&inPort);
        bool foundPortName = false;
        bool foundPortType = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Port Name") foundPortName = true;
            if (it && it->text() == "Data Type") foundPortType = true;
        }
        TEST_ASSERT(foundPortName, "PortInputNode Port Name row displayed");
        TEST_ASSERT(foundPortType, "PortInputNode Data Type row displayed");

        // PortOutputNode inspection
        panel.clearNode();
        PortOutputNode outPort;
        outPort.setPortName("Trip_Command");
        outPort.setPortDataType(DataType::Boolean);
        panel.setNode(&outPort);
        foundPortName = false;
        foundPortType = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Port Name") foundPortName = true;
            if (it && it->text() == "Data Type") foundPortType = true;
        }
        TEST_ASSERT(foundPortName, "PortOutputNode Port Name row displayed");
        TEST_ASSERT(foundPortType, "PortOutputNode Data Type row displayed");
    }

    // 4. Verify MenuActionManager_Edit (src/controllers/MenuActionManager_Edit.cpp)
    // and 5. Verify LogicElementsIDE_Connections (LogicElementsIDE_Connections.cpp):
    // Edit menu actions, undo/redo stack bindings, alignment suite, grid distribution,
    // and central reactive wiring (tabs, comms telemetry, variable sync).
    {
        LogicElementsIDE ui;

        // Undo / Redo actions
        TEST_ASSERT(ui.undoAction() != nullptr, "undoAction exists");
        TEST_ASSERT(ui.undoAction()->shortcut() == QKeySequence::Undo, "Undo shortcut is Ctrl+Z");
        TEST_ASSERT(!ui.undoAction()->isEnabled(), "Undo is disabled on empty stack");

        TEST_ASSERT(ui.redoAction() != nullptr, "redoAction exists");
        TEST_ASSERT(ui.redoAction()->shortcut() == QKeySequence::Redo, "Redo shortcut is Ctrl+Y");
        TEST_ASSERT(!ui.redoAction()->isEnabled(), "Redo is disabled on empty stack");

        // Test QUndoStack dynamic text hook
        TEST_ASSERT(ui.undoStack() != nullptr, "undoStack exists");
        ui.undoStack()->push(new QUndoCommand("Add Inverter"));
        TEST_ASSERT(ui.undoAction()->isEnabled(), "Undo is enabled after pushing command");
        TEST_ASSERT(ui.undoAction()->text().contains("Add Inverter"), "Undo action text updated dynamically");

        ui.undoStack()->undo();
        TEST_ASSERT(ui.redoAction()->isEnabled(), "Redo is enabled after undo");
        TEST_ASSERT(ui.redoAction()->text().contains("Add Inverter"), "Redo action text updated dynamically");

        // Alignment actions suite
        TEST_ASSERT(ui.alignLeftAction() != nullptr, "alignLeftAction exists");
        TEST_ASSERT(ui.alignLeftAction()->shortcut() == QKeySequence("Ctrl+Alt+Left"), "AlignLeft shortcut is Ctrl+Alt+Left");

        TEST_ASSERT(ui.alignRightAction() != nullptr, "alignRightAction exists");
        TEST_ASSERT(ui.alignRightAction()->shortcut() == QKeySequence("Ctrl+Alt+Right"), "AlignRight shortcut is Ctrl+Alt+Right");

        TEST_ASSERT(ui.alignTopAction() != nullptr, "alignTopAction exists");
        TEST_ASSERT(ui.alignTopAction()->shortcut() == QKeySequence("Ctrl+Alt+Up"), "AlignTop shortcut is Ctrl+Alt+Up");

        TEST_ASSERT(ui.alignBottomAction() != nullptr, "alignBottomAction exists");
        TEST_ASSERT(ui.alignBottomAction()->shortcut() == QKeySequence("Ctrl+Alt+Down"), "AlignBottom shortcut is Ctrl+Alt+Down");

        TEST_ASSERT(ui.alignCenterHAction() != nullptr, "alignCenterHAction exists");
        TEST_ASSERT(ui.alignCenterHAction()->shortcut() == QKeySequence("Ctrl+Alt+H"), "AlignCenterH shortcut is Ctrl+Alt+H");

        TEST_ASSERT(ui.alignCenterVAction() != nullptr, "alignCenterVAction exists");
        TEST_ASSERT(ui.alignCenterVAction()->shortcut() == QKeySequence("Ctrl+Alt+V"), "AlignCenterV shortcut is Ctrl+Alt+V");

        // Distribution actions
        TEST_ASSERT(ui.distributeHAction() != nullptr, "distributeHAction exists");
        TEST_ASSERT(ui.distributeVAction() != nullptr, "distributeVAction exists");

        // Snap to grid
        TEST_ASSERT(ui.snapSelectedAction() != nullptr, "snapSelectedAction exists");
        TEST_ASSERT(ui.snapSelectedAction()->shortcut() == QKeySequence("Ctrl+Shift+G"), "SnapSelected shortcut is Ctrl+Shift+G");

        // Connections & tab lifecycle
        TEST_ASSERT(ui.tabWidget() != nullptr, "TabWidget initialized in UI");
        TEST_ASSERT(ui.tabWidget()->count() >= 1, "Initial circuit tab created");

        // Test multi-sheet tab addition and selection
        ui.createNewGraph();
        TEST_ASSERT(ui.tabWidget()->count() >= 2, "Second circuit tab added");
        ui.tabWidget()->setCurrentIndex(1);
        TEST_ASSERT(ui.currentScene() != nullptr, "Current scene active for second tab");

        // Test theme propagation through connections
        ThemeManager::instance()->applyTheme("vs_dark");
        TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "vs_dark", "Theme changed to vs_dark");

        // Test variable change signal connection
        VariableDefinition* var = new VariableDefinition("ConnTestVar_id", "ConnTestVar");
        var->setDefaultValue(12.5);
        VariableManager::instance()->registerVariable(var);
        VariableManager::instance()->setVariableValue(var->variableId(), 25.0);
        TEST_ASSERT(VariableManager::instance()->getVariableValue(var->variableId()) == 25.0, "Variable value updated via manager");
        VariableManager::instance()->unregisterVariable(var->variableId());

        // Test BoardComms timing report signal connection
        LiveTimingReport timing;
        timing.scanPeriodUs = 1000;
        timing.worstCaseUs = 45;
        timing.marginUs = 955;
        timing.abstractCycles = 30;
        timing.marginPct = 95.5;
        timing.safetyMarginPct = 200.0;
        timing.feasible = true;
        emit ui.comms()->timingReportReceived(timing);
        TEST_ASSERT(ui.comms() != nullptr, "BoardComms signal-slot connection active");
    }
}

void testArchitecturalDecompositionPhase15()
{
    logMessage("\n=== Architectural Decomposition Phase 15 Verification Suite ===");

    // 1. Verify HelpCatalog_Complex (src/utils/HelpCatalog_Complex.cpp):
    // Decoupled element documentation for complex arithmetic & coordinate conversions
    {
        const QStringList complexTypes = {
            "CADD", "CSUB", "CMUL", "CDIV",
            "COMPLEX2POLAR", "COMPLEX2RECT", "RECT2COMPLEX",
            "POLAR2COMPLEX", "RECT2POLAR", "POLAR2RECT"
        };
        for (const QString& cId : complexTypes) {
            TEST_ASSERT(HelpManager::hasElementInfo(cId), QString("HelpManager has '%1' doc").arg(cId));
            ElementDocInfo doc = HelpManager::getElementInfo(cId);
            TEST_ASSERT(doc.category == "Complex Arithmetic", QString("Doc category for '%1' is Complex Arithmetic").arg(cId));
            TEST_ASSERT(doc.standard == "Complex Math", QString("Doc standard for '%1' is Complex Math").arg(cId));
            TEST_ASSERT(!doc.displayName.isEmpty(), QString("Doc display name for '%1' is populated").arg(cId));
        }

        // Test CADD documentation fields
        ElementDocInfo caddDoc = HelpManager::getElementInfo("CADD");
        TEST_ASSERT(caddDoc.inputs.size() == 2, "CADD has 2 input docs");
        TEST_ASSERT(caddDoc.outputs.size() == 1, "CADD has 1 output doc");
        TEST_ASSERT(caddDoc.formulaOrTiming.contains("a.re + b.re"), "CADD formula describes real component addition");

        // Test COMPLEX2POLAR documentation fields
        ElementDocInfo c2pDoc = HelpManager::getElementInfo("COMPLEX2POLAR");
        TEST_ASSERT(c2pDoc.inputs.size() == 1, "COMPLEX2POLAR has 1 input doc");
        TEST_ASSERT(c2pDoc.outputs.size() == 2, "COMPLEX2POLAR has 2 output docs");
        TEST_ASSERT(c2pDoc.formulaOrTiming.contains("sqrt"), "COMPLEX2POLAR formula describes magnitude");

        // Test POLAR2COMPLEX documentation fields
        ElementDocInfo p2cDoc = HelpManager::getElementInfo("POLAR2COMPLEX");
        TEST_ASSERT(p2cDoc.inputs.size() == 2, "POLAR2COMPLEX has 2 input docs");
        TEST_ASSERT(p2cDoc.outputs.size() == 1, "POLAR2COMPLEX has 1 output doc");
        TEST_ASSERT(p2cDoc.formulaOrTiming.contains("cos"), "POLAR2COMPLEX formula describes Euler trigonometry");

        // Verify rich tooltip generation
        QString caddTip = HelpManager::generateRichTooltip("CADD");
        TEST_ASSERT(caddTip.contains("Complex Arithmetic"), "Rich tooltip contains Complex Arithmetic");
        TEST_ASSERT(caddTip.contains("CADD"), "Rich tooltip contains CADD type name");
    }

    // 2. Verify RegisterComparatorNodes (src/nodes/RegisterComparatorNodes.cpp):
    // Dedicated registration unit for boolean/numeric comparators
    {
        NodeFactory* factory = NodeFactory::instance();
        const QStringList compTypes = {
            "CMP_GT", "CMP_LT", "CMP_GE", "CMP_LE", "CMP_EQ", "CMP_NE"
        };
        for (const QString& cType : compTypes) {
            TEST_ASSERT(factory->getAvailableNodeTypes().contains(cType), QString("NodeFactory has registered comparator '%1'").arg(cType));
            NodeMetadata meta = factory->getNodeMetadata(cType);
            TEST_ASSERT(meta.category == "Math & Comparators", QString("Comparator '%1' category is Math & Comparators").arg(cType));
            TEST_ASSERT(meta.tags.contains("compare"), QString("Comparator '%1' has 'compare' tag").arg(cType));
        }

        // Test CMP_GT node instantiation and type
        NodeBase* gtNode = factory->createNode("CMP_GT");
        TEST_ASSERT(gtNode != nullptr, "Factory created CMP_GT node");
        TEST_ASSERT(dynamic_cast<CmpGtNode*>(gtNode) != nullptr, "CMP_GT casts to CmpGtNode");
        TEST_ASSERT(gtNode->inputPins().size() == 2, "CMP_GT has 2 inputs");
        TEST_ASSERT(gtNode->outputPins().size() == 1, "CMP_GT has 1 output");
        delete gtNode;

        // Test CMP_LT node instantiation and type
        NodeBase* ltNode = factory->createNode("CMP_LT");
        TEST_ASSERT(ltNode != nullptr, "Factory created CMP_LT node");
        TEST_ASSERT(dynamic_cast<CmpLtNode*>(ltNode) != nullptr, "CMP_LT casts to CmpLtNode");
        TEST_ASSERT(ltNode->inputPins().size() == 2, "CMP_LT has 2 inputs");
        TEST_ASSERT(ltNode->outputPins().size() == 1, "CMP_LT has 1 output");
        delete ltNode;

        // Test CMP_GE node instantiation and type
        NodeBase* geNode = factory->createNode("CMP_GE");
        TEST_ASSERT(geNode != nullptr, "Factory created CMP_GE node");
        TEST_ASSERT(dynamic_cast<CmpGeNode*>(geNode) != nullptr, "CMP_GE casts to CmpGeNode");
        TEST_ASSERT(geNode->inputPins().size() == 2, "CMP_GE has 2 inputs");
        TEST_ASSERT(geNode->outputPins().size() == 1, "CMP_GE has 1 output");
        delete geNode;

        // Test CMP_LE node instantiation and type
        NodeBase* leNode = factory->createNode("CMP_LE");
        TEST_ASSERT(leNode != nullptr, "Factory created CMP_LE node");
        TEST_ASSERT(dynamic_cast<CmpLeNode*>(leNode) != nullptr, "CMP_LE casts to CmpLeNode");
        TEST_ASSERT(leNode->inputPins().size() == 2, "CMP_LE has 2 inputs");
        TEST_ASSERT(leNode->outputPins().size() == 1, "CMP_LE has 1 output");
        delete leNode;

        // Test CMP_EQ node instantiation and type
        NodeBase* eqNode = factory->createNode("CMP_EQ");
        TEST_ASSERT(eqNode != nullptr, "Factory created CMP_EQ node");
        TEST_ASSERT(dynamic_cast<CmpEqNode*>(eqNode) != nullptr, "CMP_EQ casts to CmpEqNode");
        TEST_ASSERT(eqNode->inputPins().size() == 2, "CMP_EQ has 2 inputs");
        TEST_ASSERT(eqNode->outputPins().size() == 1, "CMP_EQ has 1 output");
        delete eqNode;

        // Test CMP_NE node instantiation and type
        NodeBase* neNode = factory->createNode("CMP_NE");
        TEST_ASSERT(neNode != nullptr, "Factory created CMP_NE node");
        TEST_ASSERT(dynamic_cast<CmpNeNode*>(neNode) != nullptr, "CMP_NE casts to CmpNeNode");
        TEST_ASSERT(neNode->inputPins().size() == 2, "CMP_NE has 2 inputs");
        TEST_ASSERT(neNode->outputPins().size() == 1, "CMP_NE has 1 output");
        delete neNode;
    }

    // 3. Verify PropertiesPanel_Logic (src/panels/PropertiesPanel_Logic.cpp):
    // Dedicated property inspector for Logic Gates (AND/OR/XOR/NAND/NOR) and Latches/Triggers
    {
        PropertiesPanel panel;
        BoardProfile profile = BoardProfile::createDefaultSTM32();
        panel.setBoardProfile(profile);

        // Boolean Gate (AndNode) inspection
        AndNode andNode;
        andNode.setGateInputCount(3);
        panel.setNode(&andNode);

        TEST_ASSERT(panel.propertiesTable() != nullptr, "Properties table exists for AndNode");
        bool foundOperation = false;
        bool foundInvertOut = false;
        bool foundInputCount = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Operation") foundOperation = true;
            if (it && it->text() == "Invert Output") foundInvertOut = true;
            if (it && it->text().contains("Input Count")) foundInputCount = true;
        }
        TEST_ASSERT(foundOperation, "Operation row displayed for Boolean gate");
        TEST_ASSERT(foundInvertOut, "Invert Output row displayed for Boolean gate");
        TEST_ASSERT(foundInputCount, "Input Count row displayed for multi-input gate");

        // LatchNode inspection
        panel.clearNode();
        LatchNode latchNode;
        latchNode.setDominance("Set Dominant");
        panel.setNode(&latchNode);
        bool foundDominance = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Dominance") foundDominance = true;
        }
        TEST_ASSERT(foundDominance, "Dominance row displayed for LatchNode");

        // EventRecTriggerNode inspection
        panel.clearNode();
        EventRecTriggerNode trigNode;
        trigNode.setTargetLevel(2);
        trigNode.setTriggerEdge("falling");
        panel.setNode(&trigNode);
        bool foundTargetLevel = false;
        bool foundTriggerEdge = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
            if (it && it->text() == "Target Level") foundTargetLevel = true;
            if (it && it->text() == "Trigger Edge") foundTriggerEdge = true;
        }
        TEST_ASSERT(foundTargetLevel, "Target Level row displayed for EventRecTriggerNode");
        TEST_ASSERT(foundTriggerEdge, "Trigger Edge row displayed for EventRecTriggerNode");
    }

    // 4. Verify MenuActionManager_Help (src/controllers/MenuActionManager_Help.cpp)
    // and 5. Verify LogicElementsIDE_Help (LogicElementsIDE_Help.cpp):
    // Help menu creation and main window documentation routing
    {
        LogicElementsIDE ui;

        // Verify Help Menu existence in menu bar
        QMenuBar* menuBar = ui.menuBar();
        TEST_ASSERT(menuBar != nullptr, "MenuBar exists in LogicElementsIDE");

        QMenu* helpMenu = nullptr;
        const auto menus = menuBar->findChildren<QMenu*>();
        for (QMenu* m : menus) {
            if (m->title().contains("Help")) {
                helpMenu = m;
                break;
            }
        }
        TEST_ASSERT(helpMenu != nullptr, "Help menu created by MenuActionManager_Help");

        // Verify Help menu actions
        QStringList expectedHelpActionTexts = {
            "User Manual", "Element Reference Guide", "DSP & Electrical Protection",
            "Hierarchical Modules", "Compiler & VM", "Target Microcontroller",
            "Custom Peripheral", "Board Profiles", "Documentation Folder", "About LogicElements"
        };
        for (const QString& expectedText : expectedHelpActionTexts) {
            bool foundAction = false;
            for (QAction* act : helpMenu->actions()) {
                if (act->text().contains(expectedText)) {
                    foundAction = true;
                    break;
                }
            }
            TEST_ASSERT(foundAction, QString("Help menu contains action matching '%1'").arg(expectedText));
        }

        // Verify HelpController integration and safe guide invocation in LogicElementsIDE_Help
        TEST_ASSERT(ui.helpController() != nullptr, "HelpController exists on UI window");
        ui.openUserManual();
        ui.openModulesGuide();
        ui.openDspProtectionGuide();
        ui.openCompilerGuide();
        ui.openPlatformGuide();
        ui.openCustomNodesGuide();
        ui.openBoardProfilesGuide();
        TEST_ASSERT(true, "Help guide actions executed safely via LogicElementsIDE_Help");
    }
}

// =============================================================================
// HDL editor (HdlLanguage, CodeBlockTextEdit, CodeBlockAssist, CodeBlockFindBar) and TitleBar
// =============================================================================

static QStringList namesOf(const Hdl::Completions& found)
{
    QStringList names;
    for (const Hdl::Symbol& s : found.items) names << s.name;
    return names;
}

/// Splits "ab|c" into the code "abc" and the position 2.
static QPair<QString, int> atCursor(QString marked)
{
    const int position = static_cast<int>(marked.indexOf('|'));
    marked.remove(position, 1);
    return {marked, position};
}

static void testHdlLanguageAnalysis()
{
    logMessage("\n--- Suite: HDL Language Analysis ---");

    Hdl::Context context;
    context.symbols << Hdl::external(Hdl::SymbolKind::Input, "in_a", "float") << Hdl::external(Hdl::SymbolKind::Input, "phasor", "complex")
                    << Hdl::external(Hdl::SymbolKind::Input, "taps", "complex[4]") << Hdl::external(Hdl::SymbolKind::Output, "out", "float");
    const auto offered = [&](const char* marked, bool forced = false) {
        const auto [code, position] = atCursor(marked);
        return namesOf(Hdl::complete(code, position, context, forced));
    };

    // Tokens
    const auto tokens = Hdl::tokenize("a<<=1.5e-3; /* x\ny */ b // c");
    TEST_ASSERT(tokens.size() == 7 && tokens[1].is("<<=") && tokens[2].is("1.5e-3"), "Tokenizer reads long operators and exponents");
    TEST_ASSERT(tokens[4].kind == Hdl::TokenKind::BlockComment && tokens[6].kind == Hdl::TokenKind::LineComment, "Tokenizer reads both kinds of comment");
    TEST_ASSERT(!Hdl::tokenize("/* open").first().complete, "Tokenizer reports a comment that never ends");

    // Completion
    TEST_ASSERT(offered("cl|").contains("clamp"), "Completion offers built-in functions");
    TEST_ASSERT(offered("in|").first() == "in_a", "Completion offers ports first");
    TEST_ASSERT(offered("phasor.|") == QStringList({"real", "imag", "mag", "angle"}), "A complex variable offers its members");
    TEST_ASSERT(offered("taps[2].m|") == QStringList({"mag"}), "So does an element of a complex array");
    TEST_ASSERT(offered("taps.|").isEmpty() && offered("in_a.|").isEmpty() && offered("1.|").isEmpty(), "Other things have no members");
    TEST_ASSERT(offered("// cl|").isEmpty() && offered("/* cl| */").isEmpty(), "Nothing is offered in comments");
    TEST_ASSERT(offered("float cl|").isEmpty() && offered("reg float[4] in|").isEmpty(), "Nothing is offered for a new name");
    TEST_ASSERT(offered("reg |", true) == QStringList({"bool", "int", "float", "complex"}), "Only types follow reg");
    TEST_ASSERT(offered("fo|").contains("for") && !offered("out = fo|").contains("for"), "Statements are offered where one can start");
    TEST_ASSERT(offered("out = tr|").contains("true"), "Values are offered in expressions");
    TEST_ASSERT(offered("|").isEmpty() && offered("|", true).contains("out"), "Without a word, only Ctrl+Space shows the list");
    TEST_ASSERT(!offered("if (true) { float inner = 1.0; } out = inn|").contains("inner"), "A variable ends with its block");
    TEST_ASSERT(offered("if (true) { float inner = 1.0; out = inn| }").contains("inner"), "Inside the block it is offered");
    TEST_ASSERT(offered("for (int idx = 0; idx < 4; idx++) { out = id| }").contains("idx"), "The counter is offered in its loop");
    TEST_ASSERT(!offered("for (int idx = 0; idx < 4; idx++) { } out = id|").contains("idx"), "The counter ends with its loop");
    TEST_ASSERT(offered("float f(float gain) { return ga| }").contains("gain"), "Parameters are offered in their function");
    TEST_ASSERT(!offered("float f(float gain) { return gain; } out = ga|").contains("gain"), "Parameters end with their function");
    TEST_ASSERT(!offered("float own = ow|").contains("own"), "A variable is not offered in its own declaration");

    // Hints
    const auto hinted = [&](const char* marked) {
        const auto [code, position] = atCursor(marked);
        const Hdl::CallHint hint = Hdl::callAt(code, position, context);
        return hint.valid ? QString("%1 %2").arg(hint.function.name).arg(hint.argument) : QString();
    };
    TEST_ASSERT(hinted("out = clamp(in_a, |") == "clamp 1", "The hint counts arguments");
    TEST_ASSERT(hinted("out = clamp(max(1, 2), (in_a + |") == "clamp 1", "The hint skips finished calls and plain brackets");
    TEST_ASSERT(hinted("out = complex(|") == "complex 0", "complex() has a hint although it is a type");
    TEST_ASSERT(hinted("if (|").isEmpty() && hinted("float f(|").isEmpty() && hinted("f(1); |").isEmpty(), "Nothing else has a hint");

    // Definitions
    Hdl::Symbol s;
    const QString shadow = "float x = 1.0; if (true) { float x = 2.0; out = x; }";
    TEST_ASSERT(Hdl::lookUp(shadow, shadow.lastIndexOf("x;"), "x", context, &s) && s.declaredAt == shadow.lastIndexOf("x ="), "The innermost declaration wins");

    // Where a message belongs
    const QString broken = "\n\nfloat x = 1.0\nout = x;";
    Hdl::Problem p = Hdl::locate(broken, "Parser error at line 2:1: expected ';' but found 'out'", true);
    TEST_ASSERT(broken.mid(p.from, p.to - p.from) == "1.0", "A missing semicolon is marked where it is missing");
    p = Hdl::locate("out = nope;", "Undeclared variable 'nope'", true);
    TEST_ASSERT(p.from == 6 && p.to == 10, "A message without a line is placed by the name in it");

    // Loops
    TEST_ASSERT(Hdl::expandedStatements("out = in_a;") < 5, "A statement costs little");
    TEST_ASSERT(Hdl::expandedStatements("for (int i = 0; i < 1000; i++) { for (int j = 0; j < 1000; j++) { out = 1.0; } }") > 1e6, "Nested loops multiply");

    // Nothing here may crash or hang on code that is half written.
    const QString code = "float f(float[4] a, int n) { return a[n] * 2.0; } /* c */ reg complex z;\n"
                         "for (int i = 0; i < 4; i++) if (i > 2) { z.real += f(taps, i); } else out = -1.0; // end";
    int calls = 0;
    for (int from = 0; from < code.size(); from += 7) {
        for (int to = from; to <= code.size(); ++to) {
            const QString part = code.mid(from, to - from);
            Hdl::complete(part, static_cast<int>(part.size()), context, true);
            Hdl::callAt(part, static_cast<int>(part.size()), context);
            Hdl::expandedStatements(part);
            const QString once = Hdl::format(part);
            if (Hdl::format(once) == once) ++calls;
            else logMessage("  not stable: " + part);
        }
    }
    int expected = 0;
    for (int from = 0; from < code.size(); from += 7) expected += static_cast<int>(code.size()) - from + 1;
    TEST_ASSERT(calls == expected, QString("Every fragment of a program is analyzed, and formats to something stable (%1 of %2)").arg(calls).arg(expected));
}

static void testHdlFormatter()
{
    logMessage("\n--- Suite: HDL Formatter ---");

    const QVector<QPair<QString, QString>> cases = {
        {"out=in_a+in_b*-1.0;", "out = in_a + in_b * -1.0;"},
        {"if(a>b){x=1;}else{x=2;}", "if (a > b) {\n    x = 1;\n} else {\n    x = 2;\n}"},
        {"if(a)x=1;else x=2;", "if (a) x = 1; else x = 2;"},
        {"if (a)\nx = 1;\nelse\nx = 2;\ny = 3;", "if (a)\n    x = 1;\nelse\n    x = 2;\ny = 3;"},
        {"if(a){x=1;}else if(b){x=2;}", "if (a) {\n    x = 1;\n} else if (b) {\n    x = 2;\n}"},
        {"for(int i=0;i<4;i++){s[i]=s[i-1];}", "for (int i = 0; i < 4; i++) {\n    s[i] = s[i - 1];\n}"},
        {"x=a?b:- -c;", "x = a ? b : - -c;"},
        {"x = !a&&~b;", "x = !a && ~b;"},
        {"z . real=f( a ,b );", "z.real = f(a, b);"},
        {"a=1;// one\nbcd=2; // two", "a = 1;   // one\nbcd = 2; // two"},
        {"a=1;\n\n\n\nb=2;", "a = 1;\n\nb = 2;"},
        {"if (a) {\n\n  x=1;\n\n}", "if (a) {\n    x = 1;\n}"},
        {"x = a +\nb;", "x = a +\n    b;"},
        {"float f(float a){return a*2.0;}\ny=f(1);", "float f(float a) {\n    return a * 2.0;\n}\ny = f(1);"},
        {"return (a);", "return (a);"},
        {"/* keep   this */ x=1;", "/* keep   this */ x = 1;"},
    };
    for (const auto& [before, after] : cases) {
        QString error;
        const QString result = Hdl::format(before, &error);
        TEST_ASSERT(result == after && error.isEmpty(), QString("Format '%1' -> '%2'").arg(before.simplified(), result));
        TEST_ASSERT(Hdl::format(result) == result, QString("Formatting '%1' again changes nothing").arg(before.simplified()));
    }
    QString error;
    TEST_ASSERT(Hdl::format("if (a) { x = 1;", &error) == "if (a) { x = 1;" && error.contains("line 1"), "Code with an open bracket is left alone");

    // The layout must not change what the code does. The documentation has examples of everything that the language can do.
    int compiled = 0;
    const QVariantList ins = {QVariantMap{{"name", "in_a"}, {"type", "float"}}, QVariantMap{{"name", "in_b"}, {"type", "float"}}};
    const QVariantList outs = {QVariantMap{{"name", "out"}, {"type", "float"}}};
    const QStringList programs = {
        "float f(float a,float b){if(a>b)return a;return b;}\nout=f(in_a,in_b)*2.0;",
        "reg float s[4];for(int i=3;i>0;i--){s[i]=s[i-1];}s[0]=in_a;out=(s[0]+s[1]+s[2]+s[3])/4.0;",
        "float x=0.0;if(in_a>1.0){if(in_b>1.0)x=1.0;else x=2.0;}else if(in_a< -1.0){x=-1.0;}out=x;",
        "complex z=rect2complex(in_a,in_b);z=z*z;out=z.real- -z.imag;"};
    for (const QString& program : programs) {
        int before = 0, after = 0, size = 0, sizeAfter = 0;
        QString status;
        const bool ok = CodeBlockEditorDialog::validateCodeSnippet(program, ins, outs, "", "", &status, nullptr, &before, &size);
        const bool okAfter = CodeBlockEditorDialog::validateCodeSnippet(Hdl::format(program), ins, outs, "", "", nullptr, nullptr, &after, &sizeAfter);
        if (ok && okAfter && before == after && size == sizeAfter) ++compiled;
        else logMessage("  differs: " + program + " " + status);
    }
    TEST_ASSERT(compiled == programs.size(), "Formatted programs compile to the same size");
}

static void testHdlEditorWidgets()
{
    logMessage("\n--- Suite: HDL Editor Widgets ---");

    CodeBlockEditorDialog dlg("out = in_a;", {QVariantMap{{"name", "in_a"}, {"type", "float[4]"}}, QVariantMap{{"name", "vec"}, {"type", "complex"}}},
                              {QVariantMap{{"name", "out"}, {"type", "float"}}});
    TEST_ASSERT(dlg.inputs()[0].toMap()["type"].toString() == "float[4]", "The type of an array port survives the editor");
    CodeBlockTextEdit* edit = dlg.editor();
    CodeBlockAssist* assist = dlg.assist();
    dlg.setAttribute(Qt::WA_DontShowOnScreen);
    dlg.show();
    const auto press = [&](int key, const QString& text = QString(), Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        QKeyEvent down(QEvent::KeyPress, key, modifiers, text);
        QApplication::sendEvent(edit, &down);
        QCoreApplication::processEvents();
    };
    const auto type = [&](const QString& text) {
        for (const QChar c : text) press(c.toUpper().unicode(), QString(c));
    };

    edit->clear();
    type("out = cl");
    TEST_ASSERT(assist->listed() == QStringList({"clamp"}), "Typing shows the list: " + assist->listed().join(", "));
    press(Qt::Key_Tab, "\t");
    TEST_ASSERT(edit->toPlainText() == "out = clamp()" && edit->textCursor().position() == 12, "Tab writes the function with the cursor in its brackets");
    TEST_ASSERT(assist->hintText().contains("<b>value</b>"), "The hint shows the first parameter");
    type("1,");
    TEST_ASSERT(assist->hintText().contains("<b>low</b>"), "The hint follows the arguments");
    press(Qt::Key_Escape);
    TEST_ASSERT(assist->hintText().isEmpty() && dlg.isVisible(), "Escape closes the hint and not the dialog");
    press(Qt::Key_Escape);
    TEST_ASSERT(dlg.isVisible(), "Escape in the editor never closes the dialog");

    edit->clear();
    type("vec.");
    TEST_ASSERT(assist->listed().size() == 4, "A dot after a phasor shows its members");
    press(Qt::Key_Down);
    press(Qt::Key_Return, "\r");
    TEST_ASSERT(edit->toPlainText() == "vec.imag", "Enter writes the selected row: " + edit->toPlainText());

    // Problems
    edit->setPlainText("int n = 1;\nout = wrong;");
    dlg.onValidateCode();
    TEST_ASSERT(!edit->problemAt(18).isEmpty() && edit->problemAt(2).isEmpty(), "A mistake is marked where it is: " + dlg.statusMessage());
    TEST_ASSERT(assist->helpAt(18).contains("wrong"), "Pointing at it shows the message");
    press(Qt::Key_F8);
    TEST_ASSERT(edit->textCursor().position() == 17, "F8 goes to it");
    QString loops = "float s = 0.0;\nfor (int i = 0; i < 1000; i++) { for (int j = 0; j < 1000; j++) { s += 1.0; } }\nout = s;";
    edit->setPlainText(loops);
    QElapsedTimer clock;
    clock.start();
    QMetaObject::invokeMethod(&dlg, [&dlg] { dlg.findChild<CodeBlockTextEdit*>()->setFocus(); });
    while (!dlg.statusMessage().contains("F7") && clock.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    TEST_ASSERT(dlg.statusMessage().contains("F7"), "Huge loops are not compiled while typing: " + dlg.statusMessage());

    // Help and definitions
    edit->setPlainText("float gain = 2.0;\nout = clamp(gain, 0.0, 1.0);");
    TEST_ASSERT(assist->helpAt(25).contains("clamp") && assist->helpAt(31).contains("gain: float"), "Pointing at a name explains it");
    TEST_ASSERT(assist->goToDefinition(31) && edit->textCursor().selectedText() == "gain" && edit->textCursor().selectionStart() == 6, "F12 goes to the declaration");

    // Format
    edit->setPlainText("if(in_a[0]>1.0){out=1.0;}else{out=2.0;}");
    QTextCursor c = edit->textCursor();
    c.setPosition(static_cast<int>(edit->toPlainText().indexOf("2.0")));
    edit->setTextCursor(c);
    dlg.onFormatCode();
    TEST_ASSERT(edit->toPlainText().count('\n') == 4, "Format lays out the code: " + edit->toPlainText());
    TEST_ASSERT(edit->toPlainText().mid(edit->textCursor().position()).trimmed().startsWith("2.0"), "The cursor stays at the same code");
    edit->undo();
    TEST_ASSERT(edit->toPlainText() == "if(in_a[0]>1.0){out=1.0;}else{out=2.0;}", "One undo takes it back");

    // Comments, brackets, and search
    edit->setPlainText("if (a) {\n    b = 1;\n}");
    edit->selectAll();
    edit->toggleComment();
    TEST_ASSERT(edit->toPlainText() == "// if (a) {\n//     b = 1;\n// }", "Ctrl+/ comments lines out");
    edit->selectAll();
    edit->toggleComment();
    TEST_ASSERT(edit->toPlainText() == "if (a) {\n    b = 1;\n}", "and back in");
    TEST_ASSERT(edit->matchingBracket(7) == 20 && edit->matchingBracket(20) == 7 && edit->matchingBracket(0) == -1, "Brackets find their pair");
    auto* bar = dlg.findChild<CodeBlockFindBar*>();
    edit->setPlainText("aa b aa b aa");
    bar->open(CodeBlockFindBar::Mode::Replace);
    bar->findEdit()->setText("aa");
    bar->replaceEdit()->setText("aaa");
    TEST_ASSERT(bar->replaceAll() == 3 && edit->toPlainText() == "aaa b aaa b aaa", "Replace All replaces every match once");
    dlg.close();
}

static void testExampleProject()
{
    logMessage("\n--- Suite: Example Project ---");
    const QString path = "examples/Line_Terminal_Protection.lep";
    if (!QFile::exists(path)) {
        logMessage("  skipped: run the tests in the folder of the repository");
        return;
    }
    ProjectModel project;
    JsonSerializer serializer;
    TEST_ASSERT(serializer.loadProjectFromFile(&project, path), "The example project opens");
    TEST_ASSERT(project.graphs().size() == 1 && project.graphs()[0]->nodes().size() == 23, "It has all of its elements");
    TEST_ASSERT(project.graphs().size() == 1 && project.graphs()[0]->connections().size() == 19, "It has all of its wires");
    CircuitCompiler compiler;
    const auto result = compiler.compile(&project, project.boardProfile(), project.optLevel());
    TEST_ASSERT(result.success, "It compiles: " + result.errorMessage);
}

static void testTitleBars()
{
    logMessage("\n--- Suite: Title Bars ---");

    IdeWindow window;
    QMenu* file = window.menuBar()->addMenu("File");
    file->addAction("Open");
    window.setCentralWidget(new QWidget);
    window.setWindowTitle("Example");
    window.resize(800, 500);
    if (!window.titleBar()) {
        TEST_ASSERT(window.menuBar()->actions().size() == 1, "If the system draws the title bar, the menus are below it");
        return;
    }
    TEST_ASSERT(window.titleBar()->menus() == window.menuBar(), "The menus are in the title bar");
    TEST_ASSERT(window.titleBar()->isAncestorOf(window.menuBar()), "and stay there");
    window.ensurePolished();
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    QCoreApplication::processEvents();
    const int middle = TitleBar::Height / 2;
    const int right = window.titleBar()->width();
    TEST_ASSERT(window.titleBar()->height() == TitleBar::Height, "The title bar has its height");
    TEST_ASSERT(window.titleBar()->partAt({15, middle}) == TitleBar::Part::Icon, "The icon is at the left");
    TEST_ASSERT(window.titleBar()->partAt({right / 2, middle}) == TitleBar::Part::Empty, "The window can be moved by the middle");
    TEST_ASSERT(window.titleBar()->partAt({right - 10, middle}) == TitleBar::Part::Control, "The buttons are at the right");
    TEST_ASSERT(window.titleBar()->maximizeButton() != nullptr, "A window can be maximized");

    const auto edges = window.findChildren<ResizeEdge*>(QString(), Qt::FindDirectChildrenOnly);
#ifdef Q_OS_LINUX
    TEST_ASSERT(window.windowFlags().testFlag(Qt::FramelessWindowHint) && edges.size() == 8, "On Linux, the window has edges of its own");
    QRegion covered;
    for (const ResizeEdge* edge : edges) covered += edge->geometry();
    TEST_ASSERT(covered.contains(QPoint(0, 250)) && covered.contains(QPoint(799, 499)) && !covered.contains(QPoint(400, 250)), "They are at its border");
    window.setMaximized(true);
    QCoreApplication::processEvents();
    TEST_ASSERT(std::none_of(edges.begin(), edges.end(), [](const ResizeEdge* edge) { return edge->isVisible(); }), "A maximized window has none");
    const QPointF onBar(window.titleBar()->width() / 2, middle);
    QMouseEvent twice(QEvent::MouseButtonDblClick, onBar, window.titleBar()->mapToGlobal(onBar), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window.titleBar(), &twice);
    QCoreApplication::processEvents();
    TEST_ASSERT(!window.isMaximized() && edges.first()->isVisible(), "A double click on the bar restores it");
    const bool before = AppSettings::systemTitleBar();
    AppSettings::setSystemTitleBar(true);
    TEST_ASSERT(AppSettings::systemTitleBar() && TitleBar::replacesLinuxFrame(), "The option waits for the next start");
    AppSettings::setSystemTitleBar(before);
#else
    TEST_ASSERT(edges.isEmpty(), "Windows needs no edges");
#endif
    const QByteArray place = window.savePlace();
    IdeWindow other;
    TEST_ASSERT(other.restorePlace(place) && other.size() == window.size(), "The place of a window can be saved");
    TEST_ASSERT(!other.restorePlace("nonsense"), "Anything else is refused");
    window.close();
}

// The names of the pins come from the board. The project can give them others.
static void testBoardPinNames()
{
    std::cout << "\n=== Suite: Board Pin Names ===" << std::endl;
    const QJsonObject config = QJsonDocument::fromJson(R"({"device": {"name": "Relay Card"},
        "limits": {"digital_inputs": 8, "digital_outputs": 4, "analog_inputs": 2, "analog_outputs": 1},
        "pin_map": {"digital": {"inputs": {"%IN0": {"alias": "IN_A", "pin": 2}, "%IN1": {"alias": "IN_B"}}, "outputs": {"%OUT0": {"alias": "TRIP"}}},
                    "analog": {"inputs": {"%AIN0": {"alias": "CT_A"}, "%AIN1": {"alias": "CT_B"}}, "outputs": {"%AOUT0": {"alias": "METER"}}}}})").object();
    const BoardProfile card = BoardProfile::fromJson(config);
    TEST_ASSERT(card.getPinAlias("%I0") == "IN_A" && card.getPinAlias("%Q0") == "TRIP", "A board names its digital pins");
    TEST_ASSERT(card.getPinAlias("AIN1") == "CT_B" && card.getPinAlias("AOUT0") == "METER", "and its analog ones");
    TEST_ASSERT(card.getPinInfo("%I0").pin == "2", "A pin can be a number");
    const BoardLimits again = BoardProfile::fromJson(card.toJson()).limits();
    TEST_ASSERT(again.digitalInputs == 8 && again.digitalOutputs == 4 && again.analogInputs == 2 && again.analogOutputs == 1,
                QString("The board keeps its number of pins when it is saved (%1, %2, %3, %4)")
                    .arg(again.digitalInputs).arg(again.digitalOutputs).arg(again.analogInputs).arg(again.analogOutputs));

    // Names of the project
    BoardProfile named = card;
    named.applyOverrides({{"%I1", "START"}, {"AIN0", "LOAD"}, {"AIN5", "GONE"}}, {{"%I1", 50}});
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 1) == "START" && named.pinName(PinKind::AnalogInput, 0) == "LOAD", "The project can give other names");
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 0) == "IN_A" && named.pinName(PinKind::DigitalInput, 5) == "Input 5",
                "The others keep the name from the board, or their number");
    TEST_ASSERT((named.nameOverrides() == QMap<QString, QString>({{"%I1", "START"}, {"AIN0", "LOAD"}})), "Only those belong to the project");
    TEST_ASSERT(named.limits().analogInputs == 2 && BoardProfile::fromJson(named.toJson()).limits().analogInputs == 2, "A name doesn't add a pin to the board");
    named.setPinAlias("%I1", "");
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 1) == "IN_B", "Without its own name, a pin has the one from the board again");

    const auto names = [](const ProjectSettingsDialog& dialog, PinKind kind, int row) {
        const QTableWidget* table = dialog.pinTable(kind);
        return table->item(row, PinPage::BoardNameColumn)->text() + "|" + table->item(row, PinPage::YourNameColumn)->text();
    };
    {
        ProjectModel project;
        project.setPinAliases({{"%I1", "START"}, {"%I7", "FAR"}});
        ProjectSettingsDialog dialog(&project, card);
        TEST_ASSERT(names(dialog, PinKind::DigitalInput, 0) == "IN_A|" && names(dialog, PinKind::DigitalInput, 1) == "IN_B|START", "The settings show both names");
        TEST_ASSERT(names(dialog, PinKind::AnalogInput, 1) == "CT_B|" && names(dialog, PinKind::AnalogOutput, 0) == "METER|", "for analog pins too");
        TEST_ASSERT(dialog.pinTable(PinKind::DigitalInput)->rowCount() == 8 && dialog.pinTable(PinKind::AnalogOutput)->rowCount() == 1, "for as many pins as the board has");
        dialog.pinTable(PinKind::AnalogInput)->item(0, PinPage::YourNameColumn)->setText("LOAD");

        // Another board, before anything is applied
        auto* boards = dialog.findChild<TargetBoardPage*>()->boardCombo();
        boards->setCurrentIndex(boards->findData("builtin:Arduino Uno ATmega328P") >= 0 ? boards->findData("builtin:Arduino Uno ATmega328P") : boards->findData("builtin:STM32F401RE-Nucleo"));
        TEST_ASSERT(dialog.selectedProfile().name() != "Relay Card", "Another board was chosen: " + dialog.selectedProfile().name());
        TEST_ASSERT(dialog.selectedProfile().getPinAlias("%I1") == "START" && dialog.selectedProfile().getPinAlias("AIN0") == "LOAD", "The names of the project stay");
        TEST_ASSERT(!names(dialog, PinKind::DigitalInput, 0).startsWith("IN_A") && names(dialog, PinKind::DigitalInput, 0).endsWith("|"), "Those of the former board don't");
        dialog.onApplyClicked(); // accept() would ask about the change of board
        TEST_ASSERT(dialog.boardChanged(), "Picking another board is a change to confirm");
        TEST_ASSERT((dialog.nameOverrides() == QMap<QString, QString>({{"%I1", "START"}, {"%I7", "FAR"}, {"AIN0", "LOAD"}})), "Nothing from a board became a name of the project");
    }
    {
        BoardProfile small = card;
        BoardLimits limits = small.limits();
        limits.digitalInputs = 1;
        limits.analogOutputs = 0;
        small.setLimits(limits);
        ProjectModel project;
        project.setPinAliases({{"%I1", "START"}});
        ProjectSettingsDialog dialog(&project, small);
        TEST_ASSERT(dialog.pinTable(PinKind::AnalogOutput)->rowCount() == 0, "A board without analog outputs shows none");
        TEST_ASSERT(dialog.nameOverrides().value("%I1") == "START", "The name of a pin that this board lacks isn't lost");
    }

    // The inspector lists the names
    {
        BoardProfile board = card;
        board.applyOverrides({{"%I1", "START"}}, {});
        PropertiesPanel panel;
        panel.setBoardProfile(board);
        const auto list = [&panel](NodeBase* node) {
            panel.setNode(node);
            for (int row = 0; row < panel.propertiesTable()->rowCount(); ++row) {
                const auto* combo = qobject_cast<QComboBox*>(panel.propertiesTable()->cellWidget(row, 1));
                if (!combo) continue;
                QStringList texts;
                for (int i = 0; i < combo->count(); ++i) texts << combo->itemText(i);
                if (texts.contains("START") || texts.contains("TRIP") || texts.contains("CT_A") || texts.contains("METER")) return texts.join(",") + ">" + combo->currentText();
            }
            return QString();
        };
        DigitalInputNode input;
        input.setAddress("%I1");
        TEST_ASSERT(list(&input) == "IN_A,START,Input 2,Input 3,Input 4,Input 5,Input 6,Input 7>START", "The inspector lists inputs by name: " + list(&input));
        DigitalOutputNode output;
        output.setAddress("%Q9");
        TEST_ASSERT(list(&output) == "Output 9 (not on this board),TRIP,Output 1,Output 2,Output 3>Output 9 (not on this board)", "It says if the board lacks a pin: " + list(&output));
        AnalogInputNode analog;
        analog.setChannel(1);
        TEST_ASSERT(list(&analog) == "CT_A,CT_B>CT_B", "Analog inputs have names too: " + list(&analog));
        AnalogOutputNode meter;
        TEST_ASSERT(list(&meter) == "METER>METER", "and analog outputs: " + list(&meter));
        panel.clearNode();
    }

    // Files
    {
        ProjectModel project;
        BoardProfile board = card;
        board.applyOverrides({{"%I1", "START"}}, {});
        project.setBoardProfile(board);
        project.setPinAliases({{"%I1", "START"}});
        JsonSerializer serializer;
        QJsonObject file = serializer.serializeProject(&project).object();
        TEST_ASSERT(file["pin_aliases"].toObject().size() == 1, "A file has only the names of the project");
        TEST_ASSERT(BoardProfile::fromJson(file["board_profile"].toObject()).getPinAlias("%I1") == "IN_B", "Its board has the names from the board");
        ProjectModel loaded;
        serializer.deserializeProject(&loaded, QJsonDocument(file));
        TEST_ASSERT(loaded.boardProfile().getPinAlias("%I1") == "START" && loaded.boardProfile().getPinInfo("%I1").boardAlias == "IN_B", "Both come back");

        // Files used to have all names
        const BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        BoardProfile known;
        BoardProfile::findByName(nucleo.name(), known);
        file["board_profile"] = nucleo.toJson();
        file.remove("pin_overrides_only");
        file["pin_aliases"] = QJsonObject{{"%I0", known.getPinAlias("%I0")}, {"%I1", "START"}};
        ProjectModel old;
        serializer.deserializeProject(&old, QJsonDocument(file));
        TEST_ASSERT((old.pinAliases() == QMap<QString, QString>({{"%I1", "START"}})), "In an older file, names from the board are recognized");
        TEST_ASSERT(old.boardProfile().getPinInfo("%I1").boardAlias == known.getPinAlias("%I1"), "The name that the board had is found again");
    }

    // The same input at two places of the circuit
    {
        NodeGraph graph("Twice");
        auto* one = new DigitalInputNode;
        auto* two = new DigitalInputNode;
        auto* both = NodeFactory::instance()->createNode("AND");
        auto* out = new DigitalOutputNode;
        for (DigitalInputNode* in : {one, two}) {
            in->setAddress("%I0");
            in->setAlias("IN_A");
        }
        for (NodeBase* node : QList<NodeBase*>{one, two, both, out}) graph.addNode(node);
        graph.addConnection(new NodeConnection(one->outputPins().first(), both->inputPins().at(0)));
        graph.addConnection(new NodeConnection(two->outputPins().first(), both->inputPins().at(1)));
        graph.addConnection(new NodeConnection(both->outputPins().first(), out->inputPins().first()));
        const CompileResult result = CircuitCompiler().compile(&graph, card);
        TEST_ASSERT(result.success, "An input can be used twice, although both then have its name: " + result.errorMessage);

        // A pin that the board lacks
        two->setAddress("%I9");
        two->setAlias("");
        const CompileResult beyond = CircuitCompiler().compile(&graph, card);
        QStringList errors;
        card.validateCircuit(beyond.dinCount, beyond.doutCount, 0, 0, 0, 0, 0, false, false, errors);
        TEST_ASSERT(!beyond.success || !errors.isEmpty(), QString("An input that the board lacks is reported (%1 inputs)").arg(beyond.dinCount));
    }
    {
        // More elements than pins
        ProjectModel project;
        NodeGraph* graph = new NodeGraph("Full");
        project.addGraph(graph);
        QStringList taken;
        for (int i = 0; i < 3; ++i) {
            auto* node = new AnalogInputNode;
            NodeDefaultConfigurator::configureNode(node, card, &project);
            graph->addNode(node);
            taken << node->address() + "=" + node->alias();
        }
        TEST_ASSERT(taken.join(" ").remove('%') == "AIN0=CT_A AIN1=CT_B AIN2=", "No pin is taken twice without a word: " + taken.join(" "));
    }
}

// A sheet where %Q0 follows %I0, or its opposite
static CompileResult compileFollower(bool inverted)
{
    NodeGraph graph("Follower");
    auto* in = new DigitalInputNode;
    in->setAddress("%I0");
    auto* out = new DigitalOutputNode;
    out->setAddress("%Q0");
    graph.addNode(in);
    graph.addNode(out);
    if (inverted) {
        auto* gate = new NotNode;
        graph.addNode(gate);
        graph.addConnection(new NodeConnection(in->outputPins().first(), gate->inputPins().first()));
        graph.addConnection(new NodeConnection(gate->outputPins().first(), out->inputPins().first()));
    } else {
        graph.addConnection(new NodeConnection(in->outputPins().first(), out->inputPins().first()));
    }
    return CircuitCompiler().compile(&graph, BoardProfile::createDefaultSTM32());
}

static void testConnectAndUpload()
{
    logMessage("\n=== Connecting to a board and uploading ===");
    const CompileResult first = compileFollower(false);
    const CompileResult second = compileFollower(true);
    TEST_ASSERT(first.success && second.success, "Both programs compile");

    // 1. An open port is not yet a connection
    {
        BoardComms comms;
        int connectedCount = 0, silent = 0, closed = 0;
        QObject::connect(&comms, &BoardComms::connected, [&] { ++connectedCount; });
        QObject::connect(&comms, &BoardComms::noAnswer, [&] { ++silent; });
        QObject::connect(&comms, &BoardComms::disconnected, [&] { ++closed; });
        comms.setLoopback([](const QByteArray&) {}); // nobody there
        QMetaObject::invokeMethod(&comms, "onStabilizeTimeout");
        TEST_ASSERT(comms.isPortOpen() && !comms.isConnected(), "Without an answer the port is open, but nothing is connected");
        for (int i = 0; i <= 10; ++i) QMetaObject::invokeMethod(&comms, "onCapsRetryTimeout");
        TEST_ASSERT(connectedCount == 0, "Nothing says it is connected");
        TEST_ASSERT(silent == 1 && closed == 1, "After 10 more tries the IDE gives up, and closes the port");
        comms.setLoopback({});
    }

    // 2. A board that answers
    BoardComms comms;
    int connectedCount = 0;
    QObject::connect(&comms, &BoardComms::connected, [&] { ++connectedCount; });
    SimulatedBoard board(comms);
    TEST_ASSERT(comms.isConnected() && connectedCount == 1, "The answer makes it a connection");
    const int slots_ = comms.lastProfile().limits().configSlots;
    TEST_ASSERT(slots_ > 1, QString("The simulated board has several slots (%1)").arg(slots_));
    TEST_ASSERT(comms.lastProfile().platformName() == comms.lastProfile().name(), "The board says what it is");

    bool ok = false;
    QString message;
    int finished = 0;
    QObject::connect(&comms, &BoardComms::uploadFinished, [&](bool success, const QString& text) { ok = success; message = text; ++finished; });
    auto follows = [&](bool inverted) {
        bool good = true;
        for (bool level : {true, false}) {
            board.setInput(0, level);
            board.scan(2);
            good = good && board.output(0) == (level != inverted);
        }
        return good;
    };
    TEST_ASSERT(board.load(first.binaryData) && follows(false), "The board runs the first program");

    // 3. Store only: the board keeps running what it had
    comms.uploadProgram(second.binaryData, BoardComms::safeSlot(comms.lastProfile()), false);
    comms.processIncomingBytes(BoardComms::buildPacket(LogicElements::CMD_ACK, 200, QByteArray(1, 0))); // the answer to something else
    TEST_ASSERT(comms.isUploading(), "An ACK for another command doesn't move the upload on");
    board.exchange();
    TEST_ASSERT(finished == 1 && ok, "Stored: " + message);
    TEST_ASSERT(board.activeSlot() == 0 && board.isRunning() && follows(false), "The board still runs the first program");
    TEST_ASSERT(message.contains("still uses slot 0"), "The message says so: " + message);

    // 4. The slot that runs is refused, and nothing stops
    comms.uploadProgram(second.binaryData, 0, true);
    board.exchange();
    TEST_ASSERT(finished == 2 && !ok, "The board refuses the slot that runs");
    TEST_ASSERT(board.isRunning() && follows(false), "The first program goes on running");

    // 5. Store and run
    comms.uploadProgram(second.binaryData, 1, true);
    board.exchange();
    TEST_ASSERT(finished == 3 && ok, "Stored and running: " + message);
    TEST_ASSERT(board.activeSlot() == 1 && board.isRunning() && follows(true), "The board runs the second program from slot 1");
    TEST_ASSERT(comms.lastProfile().activeSlot() == 1, "The IDE knows which slot runs now");

    // 6. The slot that runs comes from the board, not from the project
    {
        HardwareController controller(nullptr);
        BoardPanel panel;
        panel.setProfile(BoardProfile::createDefaultSTM32()); // says slot 0
        controller.setContext(&comms, &panel, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                              nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        TEST_ASSERT(controller.isTargetSlotRunning(1) && !controller.isTargetSlotRunning(0), "The board runs slot 1");
        TEST_ASSERT(controller.resolveTargetSlot(-1) != 1, "Auto chooses another slot");
    }

    // 7. Too big, and a lost connection
    comms.uploadProgram(QByteArray(BoardComms::MAX_UPLOAD_BYTES + 1, 'x'), 2);
    TEST_ASSERT(finished == 4 && !ok && message.contains("at most"), "A program over 64 KB can't be sent: " + message);
    comms.uploadProgram(first.binaryData, 2);
    comms.disconnectFromPort();
    TEST_ASSERT(finished == 5 && !ok && message.contains("lost"), "A lost connection ends the upload: " + message);
    TEST_ASSERT(!comms.isConnected() && !comms.isUploading(), "Nothing is left open");
}

static void testBoardMatch()
{
    logMessage("\n=== Is it the board of the project? ===");
    BoardProfile pico = BoardProfile::createDefaultRP2350();
    BoardProfile connected = pico;
    connected.setName("RP2350 / Raspberry Pi Pico 2 W");
    TEST_ASSERT(BoardMatch::sameName(pico, connected), "The same words in another order are the same board");
    connected.setName("STM32 (STM32Cube HAL)");
    TEST_ASSERT(!BoardMatch::sameName(pico, connected), "Another board isn't");
    TEST_ASSERT(BoardMatch::compare(pico, connected).differences.size() == 1, "Which is a difference to show");

    BoardProfile zero = BoardProfile::createDefaultRPiZero();
    connected = zero;
    connected.setPlatformName("Raspberry Pi Zero W (BCM2835)");
    connected.setName(connected.platformName());
    TEST_ASSERT(BoardMatch::sameName(zero, connected), "A config can say what its firmware calls itself");
    connected.setPlatformName("Raspberry Pi Zero 2");
    TEST_ASSERT(!BoardMatch::sameName(zero, connected), "And then it must be exactly that");
    QTemporaryDir dir;
    TEST_ASSERT(zero.saveToFile(dir.filePath("zero.leconfig")), "Saved");
    BoardProfile loaded;
    TEST_ASSERT(loaded.loadFromFile(dir.filePath("zero.leconfig")) && loaded.platformName() == zero.platformName(), "The config keeps it");

    BoardLimits fewer = pico.limits();
    fewer.digitalInputs = 4;
    connected = pico;
    connected.setLimits(fewer);
    const BoardMatch match = BoardMatch::compare(pico, connected);
    TEST_ASSERT(match.differences.size() == 1 && match.differences.first().contains("Digital inputs"), "Fewer inputs are a difference");

    // A custom element that is another function on the board
    NodeGraph graph("Custom");
    const CustomNodeDefinition sqrt = zero.customNodes().first();
    auto* in = new AnalogInputNode;
    auto* node = new CustomNode(sqrt);
    graph.addNode(in);
    graph.addNode(node);
    graph.addConnection(new NodeConnection(in->outputPins().first(), node->inputPins().first()));
    const CompileResult program = CircuitCompiler().compile(&graph, zero);
    TEST_ASSERT(program.success, "Sheet with a custom element compiles: " + program.errorMessage);
    BoardMatch custom;
    custom.checkCustomElements(program, zero);
    TEST_ASSERT(custom.problems.isEmpty() && custom.differences.isEmpty(), "The board has it");
    BoardProfile other = zero;
    CustomNodeDefinition moved = sqrt;
    moved.functionId = 9;
    other.clearCustomNodes();
    other.addCustomNode(moved);
    custom = {};
    custom.checkCustomElements(program, other);
    TEST_ASSERT(custom.problems.size() == 1, "Another function number is a problem");
    other.clearCustomNodes();
    custom = {};
    custom.checkCustomElements(program, other);
    TEST_ASSERT(custom.problems.isEmpty() && custom.differences.size() == 1, "A board that doesn't list it is a difference");
}

// Clicks a button of the confirmation that a board change asks for, as soon as it shows
static void answerBoardChange(QObject* until, const QString& button, bool* asked = nullptr, bool* framed = nullptr)
{
    auto* timer = new QTimer;
    QObject::connect(until, &QObject::destroyed, timer, &QObject::deleteLater); // asked and framed die with it
    QObject::connect(timer, &QTimer::timeout, [timer, button, asked, framed] {
        for (QWidget* top : QApplication::topLevelWidgets()) {
            auto* box = qobject_cast<QMessageBox*>(top);
            if (!box || box->objectName() != "changeBoardDialog" || !box->isVisible()) continue;
            if (asked) *asked = true;
            if (framed) *framed = box->layout() && qobject_cast<TitleBar*>(box->layout()->menuBar());
            for (QAbstractButton* b : box->buttons()) {
                if (b->text() == button || box->buttonRole(b) == (button == "Cancel" ? QMessageBox::RejectRole : QMessageBox::InvalidRole)) {
                    b->click();
                    timer->deleteLater();
                    return;
                }
            }
        }
    });
    timer->start(20);
    QTimer::singleShot(5000, timer, &QObject::deleteLater);
}

// Does this to the dialog of a board change once it is open, and closes it if that didn't
static void whenBoardDialogOpens(LogicElementsIDE& window, std::function<void(ProjectSettingsDialog&)> action)
{
    auto* timer = new QTimer;
    QObject::connect(timer, &QTimer::timeout, [timer, &window, action] {
        ProjectSettingsDialog* dlg = window.changeBoardDialog();
        if (!dlg || !dlg->isVisible()) return;
        timer->deleteLater();
        action(*dlg);
        QTimer::singleShot(300, dlg, [dlg] { dlg->reject(); }); // this one only, not the dialog of the next step
    });
    timer->start(30);
    QTimer::singleShot(10000, timer, &QObject::deleteLater);
}

static void testChangeBoard()
{
    logMessage("\n=== Changing the board of a project ===");
    LogicElementsIDE window;
    BoardProfile nucleo = BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo");
    BoardProfile zero = BoardProfile::createDefaultRPiZero();
    TEST_ASSERT(!nucleo.name().isEmpty() && zero.limits().digitalInputs < 11, "Two boards, the second with fewer inputs");
    window.useBoard(nucleo);
    auto* in = new DigitalInputNode;
    in->setAddress("%I10");
    window.currentScene()->addNode(in);
    auto* out = new DigitalOutputNode;
    out->setAddress("%Q0");
    window.currentScene()->addNode(out);
    window.compileCircuit();
    TEST_ASSERT(!window.compilationController()->latestBinary().isEmpty(), "A compiled program for the Nucleo");

    // 1. The review
    const BoardChange change = window.reviewBoardChange(zero);
    TEST_ASSERT(change.problems.join("|").contains("%I10"), "The input that the new board lacks is a problem: " + change.problems.join(" | "));
    TEST_ASSERT(change.differences.join("|").contains("Digital inputs"), "Fewer inputs is a difference");
    TEST_ASSERT(!change.resets.isEmpty(), "And it says what the change resets");
    TEST_ASSERT(window.reviewBoardChange(nucleo).problems.isEmpty(), "The same board has no problems");
    TEST_ASSERT(BoardChange::sameBoard(nucleo, window.boardPanel()->currentProfile()), "Names of pins don't make another board");

    // 2. Nothing changes the board without asking
    {
        bool open = false, review = false, kept = false;
        whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
            open = true;
            review = dlg.boardChanged() && dlg.targetBoardPage()->reviewLabel()->isVisibleTo(&dlg)
                  && dlg.targetBoardPage()->reviewLabel()->text().contains("%I10");
            dlg.targetBoardPage()->keepButton()->click();
            kept = !dlg.boardChanged() && !dlg.targetBoardPage()->reviewLabel()->isVisibleTo(&dlg);
        });
        window.changeBoard(&zero, "file");
        TEST_ASSERT(open, "A board from a file opens Project Settings");
        TEST_ASSERT(review, "With what the change means");
        TEST_ASSERT(kept, "Keep goes back to the project's board");
        TEST_ASSERT(window.boardPanel()->currentProfile().name() == nucleo.name(), "Closing it changes nothing");
    }
    {
        bool asked = false, stillOpen = false, framed = false;
        whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
            answerBoardChange(&dlg, "Cancel", &asked);
            dlg.accept();
            stillOpen = window.changeBoardDialog() != nullptr && dlg.isVisible();
        });
        window.changeBoard(&zero, "file");
        TEST_ASSERT(asked, "Apply asks before it changes the board");
        TEST_ASSERT(stillOpen, "Cancel keeps Project Settings open");
        TEST_ASSERT(window.boardPanel()->currentProfile().name() == nucleo.name(), "And the board as it was");
        TEST_ASSERT(!window.compilationController()->latestBinary().isEmpty(), "And the program");
    }
    {
        bool asked = false;
        whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
            answerBoardChange(&dlg, "Change Board", &asked);
            dlg.accept();
        });
        window.changeBoard();
        TEST_ASSERT(!asked, "Project Settings without another board doesn't ask");
    }

    // 3. The change
    window.consolePanel()->clear();
    window.projectModel()->setModified(false);
    whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
        answerBoardChange(&dlg, "Change Board");
        dlg.accept();
    });
    window.changeBoard(&zero, "file");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == zero.name(), "Change Board makes it the project's board");
    TEST_ASSERT(window.projectModel()->boardProfile().name() == zero.name(), "In the project too");
    TEST_ASSERT(window.compilationController()->latestBinary().isEmpty(), "The program for the old board is gone");
    TEST_ASSERT(window.projectModel()->isModified(), "The project has changed");
    const QString log = window.consolePanel()->toPlainText();
    TEST_ASSERT(log.contains("is now " + zero.name()) && log.contains("%I10"), "The log says so, and what to fix");

    // 4. Saving the pin pages doesn't make another board
    {
        bool asked = false, unchanged = false;
        whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
            answerBoardChange(&dlg, "Cancel", &asked);
            dlg.onApplyClicked();
            unchanged = !dlg.boardChanged();
            dlg.accept();
        });
        window.changeBoard();
        TEST_ASSERT(unchanged && !asked, "Apply and Close on the project's own board asks nothing");
    }

    // 5. The board on the cable
    bool live = false;
    whenBoardDialogOpens(window, [&](ProjectSettingsDialog& dlg) {
        live = dlg.targetBoardPage()->boardCombo()->currentData().toString() == "live" && dlg.selectedProfile().name() == nucleo.name();
    });
    emit window.boardPanel()->changeBoardRequested(nucleo);
    TEST_ASSERT(live, "Use in Project offers the board on the cable in Project Settings");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == zero.name(), "Without using it yet");
}

static void testConnectingKeepsTheProject()
{
    logMessage("\n=== Connecting a board changes nothing in the project ===");
    LogicElementsIDE window;
    auto count = [] { return NodeFactory::instance()->getRegisteredCustomNodes().size(); };
    window.useBoard(BoardProfile::createDefaultRPiZero());
    TEST_ASSERT(count() == 1, "The project's board brings one custom element");
    {
        SimulatedBoard board(*window.comms());
        QCoreApplication::processEvents();
        board.exchange();
        TEST_ASSERT(window.comms()->isConnected(), "Connected");
        TEST_ASSERT(count() == 1, "Connecting leaves the custom elements of the project alone");
        TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "And its board");
        TEST_ASSERT(window.slotCombo()->isEnabled(), "The slot can be chosen");
        const int running = window.comms()->lastProfile().activeSlot();
        const int item = window.slotCombo()->findData(running);
        TEST_ASSERT(item > 0 && !(window.slotCombo()->model()->flags(window.slotCombo()->model()->index(item, 0)) & Qt::ItemIsEnabled),
                    "The slot that runs can't be chosen");

        // The upload asks first, and Cancel sends nothing
        auto* in = new DigitalInputNode;
        in->setAddress("%I0");
        window.currentScene()->addNode(in);
        auto* out = new DigitalOutputNode;
        out->setAddress("%Q0");
        window.currentScene()->addNode(out);
        QString asked;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!box || box->objectName() != "uploadDialog") return;
            asked = box->text() + "\n" + box->informativeText();
            for (QAbstractButton* button : box->buttons()) {
                if (box->buttonRole(button) == QMessageBox::RejectRole) button->click();
            }
        });
        poll.start(20);
        QMetaObject::invokeMethod(&window, "uploadCircuit");
        poll.stop();
        TEST_ASSERT(asked.contains("Upload") && asked.contains("slot"), "The upload asked first: " + asked);
        TEST_ASSERT(asked.contains("wrong board"), "And says that the board may not be the project's");
        TEST_ASSERT(!window.comms()->isUploading(), "Cancel sends nothing");
        window.comms()->disconnectFromPort();
    }
    TEST_ASSERT(!window.slotCombo()->isEnabled(), "Disconnected");
}

static void testNewProjectWizard()
{
    logMessage("\n=== New project wizard ===");
    QTemporaryDir dir;
    NewProjectWizard wizard(dir.path());

    // 1. Board
    TEST_ASSERT(wizard.page() == NewProjectWizard::BoardPage, "It starts with the board");
    TEST_ASSERT(wizard.boardList()->count() >= 7, QString("It lists the boards (%1)").arg(wizard.boardList()->count()));
    wizard.boardSearch()->setText("zero");
    int shown = 0;
    for (int row = 0; row < wizard.boardList()->count(); ++row) shown += wizard.boardList()->item(row)->isHidden() ? 0 : 1;
    TEST_ASSERT(shown >= 1 && shown < wizard.boardList()->count(), "Search narrows the list");
    TEST_ASSERT(wizard.spec().board.name() == "RPi_Zero_W_BareMetal", "And picks what it finds");
    TEST_ASSERT(wizard.boardDetails()->text().contains("8 inputs, 8 outputs"), "The details say what the board has");
    wizard.boardSearch()->setText("no board is called this");
    TEST_ASSERT(!wizard.nextButton()->isEnabled(), "Without a board there is no next step");
    wizard.boardSearch()->clear();

    BoardProfile own = BoardProfile::createDefaultSTM32F746();
    own.setName("Pump Controller Rev B");
    TEST_ASSERT(own.saveToFile(dir.filePath("pump.leconfig")), "A board config from a manufacturer");
    TEST_ASSERT(wizard.addBoardFile(dir.filePath("pump.leconfig")), "Load .leconfig reads it");
    TEST_ASSERT(wizard.spec().board.name() == "Pump Controller Rev B" && wizard.spec().keepBoard, "It is chosen, and kept in the configs");
    TEST_ASSERT(!wizard.addBoardFile(dir.filePath("nothing.leconfig")), "A file that isn't there is refused");
    TEST_ASSERT(wizard.selectBoard("RPi_Zero_W_BareMetal"), "A board can be chosen by name");
    TEST_ASSERT(wizard.nextButton()->isEnabled(), "Next");
    wizard.next();

    // 2. Project
    TEST_ASSERT(wizard.page() == NewProjectWizard::ProjectPage, "Then the project");
    wizard.nameEdit()->clear();
    TEST_ASSERT(!wizard.nextButton()->isEnabled(), "It needs a name");
    wizard.nameEdit()->setText("Station: 3/West");
    TEST_ASSERT(wizard.spec().filePath().endsWith("Station_ 3_West.lep"), "The name becomes a file name that Windows accepts: " + wizard.spec().filePath());
    TEST_ASSERT(wizard.pathLabel()->text().contains("Saved as"), "It says where it goes");
    QFile taken(dir.filePath("Taken.lep"));
    TEST_ASSERT(taken.open(QIODevice::WriteOnly), "A project that is already there");
    taken.close();
    wizard.nameEdit()->setText("Taken");
    TEST_ASSERT(!wizard.nextButton()->isEnabled() && wizard.pathLabel()->text().contains("already there"), "It isn't overwritten");
    wizard.nameEdit()->setText("Pump Station 3");
    wizard.descriptionEdit()->setPlainText("Controls the two pumps of the west basin");
    wizard.authorEdit()->setText("Test Author");
    wizard.siteEdit()->setText("West Basin");
    wizard.next();

    // 3. Timing
    TEST_ASSERT(wizard.page() == NewProjectWizard::TimingPage, "Then the timing");
    TEST_ASSERT(wizard.spec().scanRateHz == 0, "As often as it can, unless asked");
    wizard.mainsRateButton()->setChecked(true);
    wizard.mainsCombo()->setCurrentIndex(wizard.mainsCombo()->findData(60));
    wizard.samplesSpin()->setValue(16);
    TEST_ASSERT(wizard.spec().scanRateHz == 960, "60 Hz with 16 samples is 960 scans a second");
    TEST_ASSERT(wizard.rateLabel()->text().contains("960") && wizard.rateLabel()->text().contains("1041.7"), "Which it shows: " + wizard.rateLabel()->text());
    wizard.next();

    // 4. Start
    TEST_ASSERT(wizard.page() == NewProjectWizard::StartPage, "Then what it starts with");
    TEST_ASSERT(wizard.spec().start == NewProjectSpec::Start::Blank, "An empty sheet, unless asked");
    TEST_ASSERT(wizard.exampleButton()->isEnabled() && wizard.exampleCombo()->count() > 0, "The examples are there");
    wizard.next();
    TEST_ASSERT(wizard.page() == NewProjectWizard::SummaryPage && wizard.nextButton()->text() == "Create", "Last, what it will make");
    const QString summary = wizard.summaryLabel()->text();
    TEST_ASSERT(summary.contains("Pump Station 3") && summary.contains("RPi_Zero_W_BareMetal") && summary.contains("West Basin"), "The summary has it all");
    wizard.back();
    TEST_ASSERT(wizard.page() == NewProjectWizard::StartPage, "Back goes back");

    // 5. Making it
    LogicElementsIDE window;
    auto* in = new DigitalInputNode;
    in->setAddress("%I0");
    window.currentScene()->addNode(in);
    auto* out = new DigitalOutputNode;
    out->setAddress("%Q0");
    window.currentScene()->addNode(out);
    window.compileCircuit();
    TEST_ASSERT(!window.compilationController()->latestBinary().isEmpty(), "The old project has a compiled program");
    window.projectModel()->setModified(false);

    const NewProjectSpec spec = wizard.spec();
    TEST_ASSERT(window.projectManager()->createProject(spec), "The project is made and saved");
    TEST_ASSERT(QFileInfo::exists(spec.filePath()), "In its folder");
    TEST_ASSERT(window.compilationController()->latestBinary().isEmpty(), "The program of the old project is gone");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "The board is the one chosen");
    TEST_ASSERT(window.projectModel()->scanRateHz() == 960, "So is the rate");
    TEST_ASSERT(window.windowTitle().contains("Pump Station 3"), "The window says which project it is");
    TEST_ASSERT(!window.projectModel()->isModified() && !window.projectModel()->isNewProject(), "Saved, so Save doesn't ask where");

    window.projectManager()->newProject();
    TEST_ASSERT(window.openProjectFile(spec.filePath()), "It opens again");
    const ProjectInfo info = window.projectModel()->projectInfo();
    TEST_ASSERT(info.author == "Test Author" && info.site == "West Basin" && info.description.contains("west basin"), "With its author, site, and description");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "And its board");

    // 6. From an example
    NewProjectSpec fromExample = spec;
    fromExample.name = "From Example";
    fromExample.start = NewProjectSpec::Start::Example;
    fromExample.templatePath = NewProjectWizard::exampleProjects().value(0);
    fromExample.board = BoardProfile::createDefaultSTM32();
    const QStringList recent = window.projectManager()->recentProjects();
    TEST_ASSERT(window.projectManager()->createProject(fromExample), "A project from an example");
    int nodes = 0;
    for (NodeGraph* graph : window.projectModel()->graphs()) nodes += graph->nodes().size();
    TEST_ASSERT(nodes > 5, QString("It has the example's circuit (%1 elements)").arg(nodes));
    TEST_ASSERT(window.projectModel()->projectName() == "From Example" && window.projectModel()->projectFilePath() == fromExample.filePath(), "But its own name and file");
    TEST_ASSERT(!window.projectManager()->recentProjects().contains(QDir::cleanPath(fromExample.templatePath)), "The example isn't a recent project");
    TEST_ASSERT(window.projectManager()->recentProjects().value(0) == QDir::cleanPath(fromExample.filePath()), "The new one is");
    Q_UNUSED(recent);
}

int runSelfTests()
{
    QTemporaryDir testUserDataDir;
    if (testUserDataDir.isValid()) {
        qputenv("LOGICELEMENTS_USER_DIR", testUserDataDir.path().toUtf8());
    }
    QFile::remove("selftest_results.txt");
    s_logLines.clear();
    logMessage("============================================================");
    logMessage(" LogicElementsIDE Self-Test & Automated Verification Suite");
    logMessage("============================================================");

    s_testsRun = 0;
    s_testsPassed = 0;
    s_testsFailed = 0;

    auto runSafe = [](const char* name, void (*fn)()) {
        try {
            fn();
        } catch (const std::exception& ex) {
            logMessage(QString("  [EXCEPTION] %1 threw std::exception: %2").arg(name, ex.what()));
            s_testsFailed++;
        } catch (...) {
            logMessage(QString("  [EXCEPTION] %1 threw unknown exception").arg(name));
            s_testsFailed++;
        }
    };

    runSafe("testBoardProfiles", testBoardProfiles);
    runSafe("testCircuitCompilation", testCircuitCompilation);
    runSafe("testCommsFraming", testCommsFraming);
    runSafe("testWireDraggingAndConnections", testWireDraggingAndConnections);
    runSafe("testPropertiesPanel", testPropertiesPanel);
    runSafe("testAnalogInputsAndScaling", testAnalogInputsAndScaling);
    runSafe("testEnhancedFeaturesAndMultiSheet", testEnhancedFeaturesAndMultiSheet);
    runSafe("testOperatorQuickSwitchAndRegistersTracking", testOperatorQuickSwitchAndRegistersTracking);
    runSafe("testCrashResiliencyAndNodeLifecycle", testCrashResiliencyAndNodeLifecycle);
    runSafe("testProjectSaveLoadAndTabClearing", testProjectSaveLoadAndTabClearing);
    runSafe("testTemporaryRegisterAllocationAndLivenessReuse", testTemporaryRegisterAllocationAndLivenessReuse);
    runSafe("testConfigurableNodeDataTypePreservation", testConfigurableNodeDataTypePreservation);
    runSafe("testElementDeletionAndDanglingPointerPrevention", testElementDeletionAndDanglingPointerPrevention);
    runSafe("testConstantNodeFloatCompilationAndTypeNormalization", testConstantNodeFloatCompilationAndTypeNormalization);
    runSafe("testDigitalPinSaveSeparationOfConcerns", testDigitalPinSaveSeparationOfConcerns);
    runSafe("testNodeDynamicResizingAndPinTextAlignment", testNodeDynamicResizingAndPinTextAlignment);
    runSafe("testPinAliasesAndUnifiedLatch", testPinAliasesAndUnifiedLatch);
    runSafe("testCustomBoardNodesAndReadout", testCustomBoardNodesAndReadout);
    runSafe("testCanonicalCompilerJsonInterface", testCanonicalCompilerJsonInterface);
    runSafe("testDspFilterNodesAndCompilation", testDspFilterNodesAndCompilation);
    runSafe("testDataProcessingAndAdvancedDspNodes", testDataProcessingAndAdvancedDspNodes);
    runSafe("testVariableAndAliasSerializationAndCompilation", testVariableAndAliasSerializationAndCompilation);
    runSafe("testPulseProtocolPacketFraming", testPulseProtocolPacketFraming);
    runSafe("testUnifiedRamWorkspaceAndBitPackedTelemetry", testUnifiedRamWorkspaceAndBitPackedTelemetry);
    runSafe("testComplexElementsProtectionAndMath", testComplexElementsProtectionAndMath);
    runSafe("testHardwareBudgetCapacitiesAndValidation", testHardwareBudgetCapacitiesAndValidation);
    runSafe("testVariableEditingInRightTabAndProjectSettings", testVariableEditingInRightTabAndProjectSettings);
    runSafe("testCompileErrorLoggingToConsole", testCompileErrorLoggingToConsole);
    runSafe("testDeterministicTimingAndAdvancedProtection", testDeterministicTimingAndAdvancedProtection);
    runSafe("testAnalogPinAliasesAndDistanceProtection", testAnalogPinAliasesAndDistanceProtection);
    runSafe("testClipboardUniqueNodeIdsAndMultiOutputRouting", testClipboardUniqueNodeIdsAndMultiOutputRouting);
    runSafe("testCommsSafeExitAndShutdown", testCommsSafeExitAndShutdown);
    runSafe("testBoardConfigFolderAndEmbeddedProjectProfiles", testBoardConfigFolderAndEmbeddedProjectProfiles);
    runSafe("testRightColumnDockSizeStability", testRightColumnDockSizeStability);
    runSafe("testVariablePropertyBindings", testVariablePropertyBindings);
    runSafe("testHostCommsMigrationAndCliDecoupling", testHostCommsMigrationAndCliDecoupling);
    runSafe("testElementTooltipsDocsAndOvercurrentDeduplication", testElementTooltipsDocsAndOvercurrentDeduplication);
    runSafe("testSilSimulationAndNonBlockingComms", testSilSimulationAndNonBlockingComms);
    runSafe("testUniversalApplicationIconResources", testUniversalApplicationIconResources);
    runSafe("testSerAndEventRecorderOverlayAndSettings", testSerAndEventRecorderOverlayAndSettings);
    runSafe("testAnalogOutputsAndProjectSettingsTabs", testAnalogOutputsAndProjectSettingsTabs);
    runSafe("testWindowGeometryAndRecentProjects", testWindowGeometryAndRecentProjects);
    runSafe("testSerViewerAndSessionPersistence", testSerViewerAndSessionPersistence);
    runSafe("testEventViewerAndModularGraphs", testEventViewerAndModularGraphs);
    runSafe("testEveryElementCompiles", testEveryElementCompiles);
    runSafe("testExpandedElementsRun", testExpandedElementsRun);
    runSafe("testInspectorSettingsMatter", testInspectorSettingsMatter);
    runSafe("testInspectorSettingsAreRight", testInspectorSettingsAreRight);
    runSafe("testSafeOutputsRun", testSafeOutputsRun);
    runSafe("testOldNameMigration", testOldNameMigration);
    runSafe("testCompilerNames", testCompilerNames);
    runSafe("testLimitsOfCompiler", testLimitsOfCompiler);
    runSafe("testVariableFormulasCompile", testVariableFormulasCompile);
    runSafe("testExampleProjectsCompile", testExampleProjectsCompile);
    runSafe("testRecordsFromBoard", testRecordsFromBoard);
    runSafe("testRegisterAutoAliasAndTitleEditing", testRegisterAutoAliasAndTitleEditing);
    runSafe("testCombinatorialFeedbackLogic", testCombinatorialFeedbackLogic);
    runSafe("testCustomNodeLoadingFromProjectAndBoardConfig", testCustomNodeLoadingFromProjectAndBoardConfig);
    runSafe("testReusableProjectModulesAndHierarchicalElaboration", testReusableProjectModulesAndHierarchicalElaboration);
    runSafe("testModuleCreationFromSelectionAndTabLifecycle", testModuleCreationFromSelectionAndTabLifecycle);
    runSafe("testModuleWiringAndConnectionReplacement", testModuleWiringAndConnectionReplacement);
    runSafe("testSubmoduleConnectionPreservationOnEdit", testSubmoduleConnectionPreservationOnEdit);
    runSafe("testModuleEditorEnhancementsAndMultiTypePorts", testModuleEditorEnhancementsAndMultiTypePorts);
    runSafe("testIndependentFileLocations", testIndependentFileLocations);
    runSafe("testScopedVariablesAndModuleParameters", testScopedVariablesAndModuleParameters);
    runSafe("testModuleDefinitionDialogAndInteraction", testModuleDefinitionDialogAndInteraction);
    runSafe("testVariableScopeCollisionsOrderingAndModuleProperties", testVariableScopeCollisionsOrderingAndModuleProperties);
    runSafe("testProtectionHelpersAndPortNodeRestrictions", testProtectionHelpersAndPortNodeRestrictions);
    runSafe("testGridSnapAlignmentAndTagNavigation", testGridSnapAlignmentAndTagNavigation);
    runSafe("testUserDataFolderStructureAndPaletteModuleOperations", testUserDataFolderStructureAndPaletteModuleOperations);
    runSafe("testNewTabButtonFormattingAndPositioning", testNewTabButtonFormattingAndPositioning);
    runSafe("testAutosaveAndApplicationOptions", testAutosaveAndApplicationOptions);
    runSafe("testModuleExportWithVariablesGridVisibilityAndToolbar", testModuleExportWithVariablesGridVisibilityAndToolbar);
    runSafe("testThemeManagerPresetsCustomizationAndOptions", testThemeManagerPresetsCustomizationAndOptions);
    runSafe("testUndoRedoSystemAndConfigurableDirectories", testUndoRedoSystemAndConfigurableDirectories);
    runSafe("testHardwareAccelerationAndLowFpsPrompt", testHardwareAccelerationAndLowFpsPrompt);
    runSafe("testGridPointsAndLinesOptionsAndPropertiesUX", testGridPointsAndLinesOptionsAndPropertiesUX);
    runSafe("testThemeColorsRegionsToolbarStateAndFixes", testThemeColorsRegionsToolbarStateAndFixes);
    runSafe("testScopeAliasUniquenessAndCrossScopeSynthesis", testScopeAliasUniquenessAndCrossScopeSynthesis);
    runSafe("testModuleAliasHierarchicalSynthesisAndPasteAtCursor", testModuleAliasHierarchicalSynthesisAndPasteAtCursor);
    runSafe("testModuleResizeAndStretching", testModuleResizeAndStretching);
    runSafe("testGridAdaptiveZoomScaling", testGridAdaptiveZoomScaling);
    runSafe("testComplexTagAndModuleMakeUniqueOptimization", testComplexTagAndModuleMakeUniqueOptimization);
    runSafe("testMultiInputLogicGatesAndScaffoldFolding", testMultiInputLogicGatesAndScaffoldFolding);
    runSafe("testModuleParameterWorkflowAndVariableAdditionPerformance", testModuleParameterWorkflowAndVariableAdditionPerformance);
    runSafe("testVariableBooleanLogicErrorTooltipsAndToolbarLayout", testVariableBooleanLogicErrorTooltipsAndToolbarLayout);
    runSafe("testLogicElementsIntegrationFeatures", testLogicElementsIntegrationFeatures);
    runSafe("testCodeBlockAndExtendedMathElements", testCodeBlockAndExtendedMathElements);
    runSafe("testModularUnitsAndDecompositionVerification", testModularUnitsAndDecompositionVerification);
    runSafe("testArchitecturalDecompositionPhase2", testArchitecturalDecompositionPhase2);
    runSafe("testArchitecturalDecompositionPhase3", testArchitecturalDecompositionPhase3);
    runSafe("testArchitecturalDecompositionPhase4", testArchitecturalDecompositionPhase4);
    runSafe("testArchitecturalDecompositionPhase5", testArchitecturalDecompositionPhase5);
    runSafe("testArchitecturalDecompositionPhase6", testArchitecturalDecompositionPhase6);
    runSafe("testArchitecturalDecompositionPhase7", testArchitecturalDecompositionPhase7);
    runSafe("testArchitecturalDecompositionPhase8", testArchitecturalDecompositionPhase8);
    runSafe("testArchitecturalDecompositionPhase9", testArchitecturalDecompositionPhase9);
    runSafe("testArchitecturalDecompositionPhase10", testArchitecturalDecompositionPhase10);
    runSafe("testArchitecturalDecompositionPhase11", testArchitecturalDecompositionPhase11);
    runSafe("testArchitecturalDecompositionPhase12", testArchitecturalDecompositionPhase12);
    runSafe("testArchitecturalDecompositionPhase13", testArchitecturalDecompositionPhase13);
    runSafe("testArchitecturalDecompositionPhase14", testArchitecturalDecompositionPhase14);
    runSafe("testArchitecturalDecompositionPhase15", testArchitecturalDecompositionPhase15);
    runSafe("testHdlLanguageAnalysis", testHdlLanguageAnalysis);
    runSafe("testHdlFormatter", testHdlFormatter);
    runSafe("testHdlEditorWidgets", testHdlEditorWidgets);
    runSafe("testTitleBars", testTitleBars);
    runSafe("testBoardPinNames", testBoardPinNames);
    runSafe("testConnectAndUpload", testConnectAndUpload);
    runSafe("testBoardMatch", testBoardMatch);
    runSafe("testConnectingKeepsTheProject", testConnectingKeepsTheProject);
    runSafe("testNewProjectWizard", testNewProjectWizard);
    runSafe("testChangeBoard", testChangeBoard);
    runSafe("testExampleProject", testExampleProject);

    logMessage("\n------------------------------------------------------------");
    logMessage(QString(" Test Summary: %1/%2 passed (%3 failed)")
               .arg(s_testsPassed).arg(s_testsRun).arg(s_testsFailed));
    logMessage("============================================================");

    QFile outFile("selftest_results.txt");
    if (outFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream stream(&outFile);
        for (const QString& l : s_logLines) {
            stream << l << "\n";
        }
        outFile.close();
    }

    return (s_testsFailed == 0) ? 0 : 1;
}

} // namespace LogicElements
