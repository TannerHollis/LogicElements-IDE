// The boards: profiles, pins, limits, custom elements, and the settings of a board
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardMatch.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../boards/CustomNodeEditorDialog.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../boards/settings/IoPinPages.h"
#include "../boards/settings/TargetBoardPage.h"
#include "../circuit/CanvasCircuit.h"
#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "../controllers/CompilationController.h"
#include "../elements/CustomNode.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeDefaultConfigurator.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../styles/ThemeManager.h"
#include "../widgets/TitleBar.h"
#include "TestSupport.h"
#include "le_binary.h"
#include "le_loader.h"
#include "le_opcode_defs.h"
#include <cmath>
#include <cstring>
#include <functional>

namespace LogicElements {

/** Board Profiles & Config Serialization */
TEST(BoardProfiles)
{
    auto builtins = BoardProfile::builtinProfiles();
    TEST_ASSERT(builtins.contains("STM32F401RE-Nucleo"), "Built-in profile Nucleo exists");
    TEST_ASSERT(builtins.contains("RP2040-Pico"), "Built-in profile Pico exists");
    TEST_ASSERT(!builtins.contains("ATmega328P-Arduino"), "The Arduino Uno is no longer a built-in board");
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

    // Test le_caps_payload_t parsing
    le_caps_payload_t caps;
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
    TEST_ASSERT(fromCaps.name().contains("RP2040-Custom"), "le_caps_payload_t platform name parsed");
    TEST_ASSERT(fromCaps.limits().digitalInputs == 24, "le_caps_payload_t max inputs matches");
    TEST_ASSERT(fromCaps.limits().analogInputs == 8, "le_caps_payload_t max analog inputs matches");
    TEST_ASSERT(fromCaps.limits().boolRegs == 64, "le_caps_payload_t max bool registers matches");
    TEST_ASSERT(fromCaps.limits().workspaceBytes == 4096, "le_caps_payload_t workspace bytes matches");
    TEST_ASSERT(fromCaps.limits().slotSizeBytes == 8192, "le_caps_payload_t slot size matches");
    TEST_ASSERT(fromCaps.features().protection == true, "le_caps_payload_t P&C feature flag parsed");
    TEST_ASSERT(fromCaps.features().serialBus == true, "le_caps_payload_t Serial Bus flag parsed");
}

/** Digital Pin Save Separation of Concerns (Board vs Circuit) */
TEST(DigitalPinSaveSeparationOfConcerns)
{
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
        in0->setAddress("%DIN0");
        in0->setAlias("START_BUTTON");
        // Intentionally inject legacy properties to verify defense-in-depth serialization filtering
        in0->setProperty("mode", "Pull-Up");
        in0->setProperty("debounceMs", 20);
        graph->addNode(in0);

        DigitalOutputNode* out0 = new DigitalOutputNode();
        out0->setNodeId("DOUT_0");
        out0->setAddress("%DOUT0");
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
        TEST_ASSERT(jsonText.contains("%DIN0"), "Serialized JSON contains input address '%DIN0'");
        TEST_ASSERT(jsonText.contains("START_BUTTON"), "Serialized JSON contains input alias 'START_BUTTON'");
        TEST_ASSERT(jsonText.contains("%DOUT0"), "Serialized JSON contains output address '%DOUT0'");
        TEST_ASSERT(jsonText.contains("MOTOR_RUN"), "Serialized JSON contains output alias 'MOTOR_RUN'");
    }
}

/** Custom Board Nodes, JSON Import/Export & Comms Readout */
TEST(CustomBoardNodesAndReadout)
{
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

    QByteArray packet = comms.buildPacket(LE_CMD_CUSTOM_NODES_DATA, 5, payloadBytes);
    comms.processIncomingBytes(packet);

    TEST_ASSERT(commsNodesReceived.size() == 1, "Comms received 1 custom node definition via LE_CMD_CUSTOM_NODES_DATA");
    if (!commsNodesReceived.isEmpty()) {
        TEST_ASSERT(commsNodesReceived.first().typeId == "CUSTOM_TEST_PWM", "Comms received custom node typeId matches");
        TEST_ASSERT(commsNodesReceived.first().functionId == 0x55, "Comms received custom node functionId matches");
    }

    // 6. Circuit Compiler & LE_OP_EXT_CALL Bytecode Generation
    {
        // Register custom node in factory for compiler graph instantiation
        factory->registerCustomNode(def);

        NodeGraph graph("CustomNodeCompileTest");

        DigitalInputNode* din = new DigitalInputNode();
        din->setTitle("RUN_SW");
        din->setAddress("%DIN0");
        din->setNodeId("DIN_RUN");

        CustomNode* cnodeComp = new CustomNode(def);
        cnodeComp->setNodeId("CNODE_1");

        DigitalOutputNode* dout = new DigitalOutputNode();
        dout->setTitle("RUN_INDICATOR");
        dout->setAddress("%DOUT0");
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
                if (viewCust.inst[i].opcode == LE_OP_BLOCK || viewCust.inst[i].opcode == LE_OP_EXT_CALL) {
                    foundExtCall = true;
                    extModifier = viewCust.inst[i].modifier;
                    break;
                }
            }
        }

        TEST_ASSERT(foundExtCall, "Compiled bytecode contains LE_OP_BLOCK (0xA0) or LE_OP_EXT_CALL (0x80) instruction");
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
        customBoardProf.setPinMapping(false, "%DIN0", "START_PB", "P_IN0");
        customBoardProf.setPinMapping(false, "%DIN1", "STOP_PB", "P_IN1");
        customBoardProf.setPinMapping(true, "%DOUT0", "MOTOR_RUN", "P_OUT0");
        customBoardProf.setAnalogPinMapping("%AIN0", "TACH_INPUT", "P_AIN0");
        customBoardProf.setAnalogPinMapping("%AOUT0", "SPEED_REF", "P_AOUT0");

        CustomNodeDefinition boardDef;
        boardDef.typeId = "BOARD_ENCODER";
        boardDef.displayName = "Quadrature Encoder Counter";
        boardDef.category = "Motion";
        boardDef.functionId = 2;
        customBoardProf.addCustomNode(boardDef);
        proj.setBoardProfile(customBoardProf);

        // Add project overrides: override %DIN0, leave %DIN1 to board default
        QMap<QString, QString> projOverrides;
        projOverrides["%DIN0"] = "CUSTOM_OVERRIDE_START";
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
        DigitalInputNode* din0 = new DigitalInputNode(); din0->setAddress("%DIN0"); graph->addNode(din0);
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%DIN1"); graph->addNode(din1);
        DigitalOutputNode* dout0 = new DigitalOutputNode(); dout0->setAddress("%DOUT0"); graph->addNode(dout0);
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

        TEST_ASSERT(getEff("%DIN0") == "CUSTOM_OVERRIDE_START", "Effective alias for %DIN0 uses project override");
        TEST_ASSERT(getEff("%DIN1") == "STOP_PB", "Effective alias for %DIN1 uses new config board default");
        TEST_ASSERT(getEff("%DOUT0") == "MOTOR_RUN", "Effective alias for %DOUT0 uses new config board default");
        TEST_ASSERT(getEff("%AIN0") == "TACH_INPUT", "Effective alias for %AIN0 uses new config board default");
        TEST_ASSERT(getEff("%AOUT0") == "SPEED_REF", "Effective alias for %AOUT0 uses new config board default");

        din0->setAlias(getEff("%DIN0"));
        din1->setAlias(getEff("%DIN1"));
        dout0->setAlias(getEff("%DOUT0"));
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

/** Hardware Budget Capacities, Resource Meters & Circuit Limits Validation */
TEST(HardwareBudgetCapacitiesAndValidation)
{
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

    // Test Int Registers architectural wire limit
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                               4, false, 0, 16, LE_ARCH_MAX_INT_REGS + 1, 1024, false);
    TEST_ASSERT(ok == false, "Integer registers exceeding limit fails validation");
    TEST_ASSERT(errors.first().contains("Integer Registers"), "Error identifies integer registers overflow");

    // As many registers as an address can name are fine, and one more is not
    errors.clear();
    ok = stm32.validateCircuit(10, 10, LE_ARCH_MAX_BOOL_REGS, LE_ARCH_MAX_FLOATS, 8, 4, 1024, false, false, errors,
                               4, false, 0, LE_ARCH_MAX_COMPLEX, LE_ARCH_MAX_INT_REGS, 1024, true);
    TEST_ASSERT(ok == true, "As many registers as the library allows pass validation");
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, LE_ARCH_MAX_FLOATS + 1, 8, 4, 1024, false, false, errors,
                               4, false, 0, 16, 32, 1024, false);
    TEST_ASSERT(ok == false && errors.value(0).contains("Float Registers"), "One float register more than the library allows fails validation");

    // Test Complex Registers architectural wire limit
    errors.clear();
    ok = stm32.validateCircuit(10, 10, 50, 30, 8, 4, 1024, false, false, errors,
                               4, false, 0, LE_ARCH_MAX_COMPLEX + 1, 32, 1024, true);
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

/** Board Config Folder, Embedded Project Profiles & Timer RAM Decoupling */
TEST(BoardConfigFolderAndEmbeddedProjectProfiles)
{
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
    myCustom.setPinMapping(false, "%DIN0", "EMERGENCY_STOP", "PC13", "E-Stop Contact", "Pull-Up", 15);
    for (int i = 1; i < 24; ++i) myCustom.setPinMapping(false, QString("%DIN%1").arg(i), QString("IN%1").arg(i), QString("PC%1").arg(i));
    for (int i = 0; i < 24; ++i) myCustom.setPinMapping(true, QString("%DOUT%1").arg(i), QString("OUT%1").arg(i), QString("PB%1").arg(i));
    myCustom.setAnalogPinMapping("%AIN0", "TANK_PRESSURE", "PA0", "Pressure transducer");
    for (int i = 1; i < 8; ++i) myCustom.setAnalogPinMapping(QString("%AIN%1").arg(i), QString("%AIN%1").arg(i), QString("PA%1").arg(i));

    bool saved = BoardProfile::saveUserConfig(myCustom, "PumpStation.leconfig", tempDir.path());
    TEST_ASSERT(saved, "Custom board profile saved to user configs directory");
    TEST_ASSERT(QFile::exists(QDir(tempDir.path()).filePath("PumpStation.leconfig")), "Saved .leconfig file exists on disk");

    auto loadedConfigs = BoardProfile::loadUserConfigs(tempDir.path());
    TEST_ASSERT(loadedConfigs.contains("PumpStation_Nucleo_F401"), "loadUserConfigs successfully loaded custom profile");
    if (loadedConfigs.contains("PumpStation_Nucleo_F401")) {
        const auto& loaded = loadedConfigs["PumpStation_Nucleo_F401"];
        TEST_ASSERT(loaded.limits().digitalInputs == 24, "Loaded profile digitalInputs is 24");
        TEST_ASSERT(loaded.limits().analogInputs == 8, "Loaded profile analogInputs is 8");
        TEST_ASSERT(loaded.getPinAlias("%DIN0") == "EMERGENCY_STOP", "Loaded profile pin %DIN0 alias is EMERGENCY_STOP");
        TEST_ASSERT(loaded.getPinAlias("%AIN0") == "TANK_PRESSURE", "Loaded profile pin %AIN0 alias is TANK_PRESSURE");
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
        din->setAddress("%DIN0");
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
        TEST_ASSERT(loadedModel.boardProfile().getPinAlias("%DIN0") == "EMERGENCY_STOP", "Loaded ProjectModel restored pin %DIN0 alias");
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

/** Analog Outputs & Project Settings Vertical Navigation & Sub-Tabs */
TEST(AnalogOutputsAndProjectSettingsTabs)
{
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
        TEST_ASSERT(node.address() == "%AOUT0", "AnalogOutputNode default address is %AOUT0");
        TEST_ASSERT(node.inputPins().size() == 1, "AnalogOutputNode has exactly 1 input pin");
        TEST_ASSERT(node.inputPins().first()->name() == "Val", "AnalogOutputNode input pin named 'Val'");
        TEST_ASSERT(node.inputPins().first()->dataType() == DataType::Float, "AnalogOutputNode input pin is Float type");
        TEST_ASSERT(node.outputPins().isEmpty(), "AnalogOutputNode has no output pins");

        node.setChannel(3);
        TEST_ASSERT(node.channel() == 3, "AnalogOutputNode setChannel updates channel");
        TEST_ASSERT(node.address() == "%AOUT3", "AnalogOutputNode address reflects channel 3 (%AOUT3)");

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
            TEST_ASSERT(createdAout->address() == "%AOUT5", "Created node address is %AOUT5");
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

        profile.setPinAlias("%AOUT0", "SERVO_A");
        profile.setPinAlias("%AOUT1", "SERVO_B");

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
        PinInfo pInfo = dlg.selectedProfile().getPinInfo("%AOUT0");
        TEST_ASSERT(pInfo.alias == "DAC_SERVO_MODIFIED", "Accepted dialog saved modified Analog Output alias");
    }

    // 5. Canonical JSON serialization of circuit with AnalogOutput
    {
        NodeGraph graph("Main");
        AnalogInputNode* ain = new AnalogInputNode();
        ain->setAddress("%AIN0");
        graph.addNode(ain);

        AnalogOutputNode* aout = new AnalogOutputNode();
        aout->setChannel(2);
        aout->setAlias("HTR_CMD");
        aout->setSafeValue(0.0f);
        graph.addNode(aout);

        graph.addConnection(new NodeConnection(ain->outputPins().first(), aout->inputPins().first()));

        BoardProfile simProf = BoardProfile::createDefaultSimulator();
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), simProf);
        TEST_ASSERT(jsonStr.contains("\"ANALOGOUTPUT\""), "Canonical JSON contains ANALOGOUTPUT block");
        TEST_ASSERT(jsonStr.contains("\"%AOUT2\""), "Canonical JSON contains %AOUT2 address");
        TEST_ASSERT(jsonStr.contains("\"HTR_CMD\""), "Canonical JSON contains HTR_CMD alias");
    }
}

/** The generic relay board has 32 analog inputs */
TEST(RelayWith32AnalogInputs)
{
    const BoardProfile relay = BoardProfile::builtinProfiles().value("Generic-Relay-32AI");
    TEST_ASSERT(relay.name() == "Generic-Relay-32AI" && relay.limits().analogInputs == 32, "The board exists");
    TEST_ASSERT(relay.hasPin("%AIN31") && !relay.hasPin("%AIN32"), "Its last analog input is number 31");
    TEST_ASSERT(relay.getPinInfo("%AIN31").desc.contains("31"), "Each input has a description");
    const BoardProfile read = BoardProfile::fromJson(relay.toJson());
    TEST_ASSERT(read.limits().analogInputs == 32 && read.limits().digitalInputs == 32 && read.limits().digitalOutputs == 32
                    && read.limits().workspaceBytes == relay.limits().workspaceBytes, "A project keeps its pins and memory");

    // Each input is as large as its number. Those above 30.5 switch on output 0, those above 31.5 output 1.
    const auto compile = [](const BoardProfile& board, int inputs) {
        NodeGraph graph("Inputs");
        for (int i = 0; i < inputs; ++i) {
            auto* input = new AnalogInputNode();
            input->setChannel(i);
            input->setMode("float");
            input->setRawMin(0.0);
            input->setRawMax(3.3);
            input->setScaleMin(i);
            input->setScaleMax(100.0);
            graph.addNode(input);
            if (i != inputs - 1) continue;
            for (int k = 0; k < 2; ++k) {
                auto* limit = new ConstantNode();
                limit->setDataType(DataType::Float); // Boolean at first
                limit->setValue(inputs - 1.5 + k);
                auto* above = NodeFactory::instance()->createNode("CMP_GT");
                auto* output = new DigitalOutputNode();
                output->setAddress(QString("%DOUT%1").arg(k));
                graph.addNode(limit);
                graph.addNode(above);
                graph.addNode(output);
                graph.addConnection(new NodeConnection(input->outputPins()[0], above->inputPins()[0]));
                graph.addConnection(new NodeConnection(limit->outputPins()[0], above->inputPins()[1]));
                graph.addConnection(new NodeConnection(above->outputPins()[0], output->inputPins()[0]));
            }
        }
        return CircuitCompiler().compile(&graph, board);
    };
    const CompileResult all = compile(relay, 32);
    TEST_ASSERT(all.success, "A program with all 32 compiles " + all.errorMessage);
    TEST_ASSERT(!compile(relay, 33).success, "One with 33 doesn't");
    TEST_ASSERT(!compile(BoardProfile::createDefaultSimulator(), 32).success, "A board with 16 refuses the 32");

    QTemporaryDir dir;
    QFile program(dir.filePath("relay.lebin"));
    TEST_ASSERT(program.open(QIODevice::WriteOnly) && program.write(all.binaryData) == all.binaryData.size(), "The program is written");
    program.close();
    QProcess simulator;
    simulator.start(BoardComms::findCliExecutable(), {"sim", program.fileName(), "5"});
    simulator.waitForFinished(10000);
    const QString output = QString::fromUtf8(simulator.readAllStandardOutput());
    TEST_ASSERT(simulator.exitCode() == 0 && output.contains("%DOUT[0]=1, %DOUT[1]=0"), "The simulator runs it, input 31 included: " + output.right(200));
}

/** Custom Node Loading from Project & Board Config (.leconfig) */
TEST(CustomNodeLoadingFromProjectAndBoardConfig)
{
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

    // Its pins are the ones of the Arduino header (UM1907, table 6)
    const auto checkPins = [&](const BoardProfile& board, const QString& what) {
        const char* const analog[] = {"PA0", "PF10", "PF9", "PF8", "PF7", "PF6"};
        for (int i = 0; i < 6; ++i) {
            const PinInfo pin = board.getPinInfo(BoardProfile::pinAddress(PinKind::AnalogInput, i));
            TEST_ASSERT(pin.pin == analog[i], QString("%1: analog input %2 is on %3").arg(what).arg(i).arg(analog[i]));
        }
        const char* const digital[] = {"PI11", "PG6", "PG7", "PI3"};
        for (int i = 0; i < 4; ++i) {
            const PinInfo pin = board.getPinInfo(BoardProfile::pinAddress(PinKind::DigitalInput, i));
            TEST_ASSERT(pin.pin == digital[i], QString("%1: digital input %2 is on %3").arg(what).arg(i).arg(digital[i]));
        }
        TEST_ASSERT(board.limits().analogInputs == 6, QString("%1 has 6 analog inputs").arg(what));
    };
    checkPins(f746, "Built-in STM32F746G-DISCO");
    TEST_ASSERT(f746.getPinInfo(BoardProfile::pinAddress(PinKind::AnalogOutput, 0)).pin.isEmpty(),
                "Analog outputs of the STM32F746G-DISCO have no pin");

    // 2. Discover the board config of the repository for this board, if that is next to this one. A release runs without it.
    auto configs = BoardProfile::loadUserConfigs();
    const QDir appDir(QCoreApplication::applicationDirPath());
    if (appDir.exists("../../LogicElements-STM32F746G-DISCO/profiles") || appDir.exists("../../../LogicElements-STM32F746G-DISCO/profiles")) {
        TEST_ASSERT(configs.contains("STM32F746G-DISCO"), "loadUserConfigs discovers STM32F746G-DISCO from its repository");
    } else {
        logMessage("  skipped: the repository LogicElements-STM32F746G-DISCO isn't next to this one");
    }
    if (configs.contains("STM32F746G-DISCO")) {
        BoardProfile discovered = configs["STM32F746G-DISCO"];
        TEST_ASSERT(discovered.hasCustomNode("DISCO_LCD_BarGraph"), "Discovered STM32F746G-DISCO has DISCO_LCD_BarGraph");
        TEST_ASSERT(discovered.hasCustomNode("DISCO_Audio_Buzzer"), "Discovered STM32F746G-DISCO has DISCO_Audio_Buzzer");
        checkPins(discovered, "Discovered STM32F746G-DISCO");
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

/** JSON round-trip fidelity */
TEST(BoardProfileSerialization)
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

/** Real-time telemetry updates and budget meters */
TEST(BoardPanelTelemetry)
{
    BoardPanel panel;
    panel.updateUsage(4, 2, 8, 4, 1, 1, 256, false, false, 2, 4, 0, 1024, false, 0, false);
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

    TEST_ASSERT(panel.keptValuesBar() != nullptr, "Kept values meter pointer valid");
}

/** Pin mapping, address normalization, alias resolution, debounce, and pin modes */
TEST(BoardProfilePins)
{
    // Test normalizeAddressKey
    TEST_ASSERT(BoardProfile::normalizeAddressKey("%DIN0") == "%DIN0", "normalizeAddressKey handles %DIN0");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("DIN3") == "%DIN3", "normalizeAddressKey DIN3 -> %DIN3");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("Input 7") == "%DIN7", "normalizeAddressKey Input 7 -> %DIN7");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("I4") == "%DIN4", "normalizeAddressKey I4 -> %DIN4");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("DOUT2") == "%DOUT2", "normalizeAddressKey DOUT2 -> %DOUT2");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("Output 5") == "%DOUT5", "normalizeAddressKey Output 5 -> %DOUT5");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("Q1") == "%DOUT1", "normalizeAddressKey Q1 -> %DOUT1");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("Analog In 0") == "%AIN0", "normalizeAddressKey Analog In 0 -> %AIN0");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("Analog Out 1") == "%AOUT1", "normalizeAddressKey Analog Out 1 -> %AOUT1");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("AI2") == "%AIN2", "normalizeAddressKey AI2 -> %AIN2");
    TEST_ASSERT(BoardProfile::normalizeAddressKey("AO0") == "%AOUT0", "normalizeAddressKey AO0 -> %AOUT0");

    BoardProfile prof("PinDecompBoard");
    prof.setPinMapping(false, "%DIN0", "ESTOP", "PA0", "Emergency Stop Contact", "Pull-Up", 50);
    prof.setPinMapping(true, "%DOUT1", "PUMP_RUN", "PC13", "Main Water Pump", "Push-Pull", 20);
    prof.setAnalogPinMapping("%AIN0", "TEMP_SENS", "PA4", "Boiler Temperature Sensor");

    // Test getPinInfo
    PinInfo i0 = prof.getPinInfo("%DIN0");
    TEST_ASSERT(i0.address == "%DIN0", "PinInfo address matches %DIN0");
    TEST_ASSERT(i0.alias == "ESTOP", "PinInfo alias matches ESTOP");
    TEST_ASSERT(i0.pin == "PA0", "PinInfo physical pin matches PA0");
    TEST_ASSERT(i0.mode == "Pull-Up", "PinInfo mode matches Pull-Up");
    TEST_ASSERT(i0.debounceMs == 50, "PinInfo debounceMs matches 50");

    PinInfo estopInfo = prof.getPinInfo("ESTOP");
    TEST_ASSERT(estopInfo.address == "%DIN0", "getPinInfo resolves alias ESTOP to %DIN0");

    PinInfo q1 = prof.getPinInfo("%DOUT1");
    TEST_ASSERT(q1.address == "%DOUT1", "PinInfo address matches %DOUT1");
    TEST_ASSERT(q1.alias == "PUMP_RUN", "PinInfo alias matches PUMP_RUN");
    TEST_ASSERT(q1.pin == "PC13", "PinInfo physical pin matches PC13");
    TEST_ASSERT(q1.mode == "Push-Pull", "PinInfo mode matches Push-Pull");

    PinInfo ain0 = prof.getPinInfo("TEMP_SENS");
    TEST_ASSERT(ain0.address == "%AIN0", "getPinInfo resolves alias TEMP_SENS to %AIN0");
    TEST_ASSERT(ain0.pin == "PA4", "PinInfo physical pin matches PA4");

    // Test resolvePinAlias
    TEST_ASSERT(prof.resolvePinAlias("ESTOP") == "%DIN0", "resolvePinAlias ESTOP -> %DIN0");
    TEST_ASSERT(prof.resolvePinAlias("PUMP_RUN") == "%DOUT1", "resolvePinAlias PUMP_RUN -> %DOUT1");
    TEST_ASSERT(prof.resolvePinAlias("TEMP_SENS") == "%AIN0", "resolvePinAlias TEMP_SENS -> %AIN0");
    TEST_ASSERT(prof.resolvePinAlias("%DIN0") == "%DIN0", "resolvePinAlias %DIN0 returns %DIN0");

    // Test getPinAlias and setPinAlias
    TEST_ASSERT(prof.getPinAlias("%DIN0") == "ESTOP", "getPinAlias %DIN0 -> ESTOP");
    TEST_ASSERT(prof.getPinAlias("%DOUT1") == "PUMP_RUN", "getPinAlias %DOUT1 -> PUMP_RUN");
    prof.setPinAlias("%DIN0", "SAFETY_GATE");
    TEST_ASSERT(prof.getPinAlias("%DIN0") == "SAFETY_GATE", "setPinAlias updated %DIN0 alias to SAFETY_GATE");
    TEST_ASSERT(prof.resolvePinAlias("SAFETY_GATE") == "%DIN0", "resolvePinAlias updated after setPinAlias");

    // Test debounce and mode overrides
    prof.setPinDebounce("%DIN0", 120);
    TEST_ASSERT(prof.getPinDebounce("%DIN0") == 120, "getPinDebounce matches 120 ms");
    prof.setPinMode("%DIN0", "Floating");
    TEST_ASSERT(prof.getPinMode("%DIN0") == "Floating", "getPinMode matches Floating");
}

/** Theme application, palette styling, discovery banner UI, and active slot selector */
TEST(BoardPanelTheme)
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

/** Board profile configuration, page population, profile switching, and settings accessors */
TEST(ProjectSettingsDialogProfiles)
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

// The names of the pins come from the board. The project can give them others.
TEST(BoardPinNames)
{
    const QJsonObject config = QJsonDocument::fromJson(R"({"device": {"name": "Relay Card"},
        "limits": {"digital_inputs": 8, "digital_outputs": 4, "analog_inputs": 2, "analog_outputs": 1},
        "pin_map": {"digital": {"inputs": {"%DIN0": {"alias": "IN_A", "pin": 2}, "%DIN1": {"alias": "IN_B"}}, "outputs": {"%DOUT0": {"alias": "TRIP"}}},
                    "analog": {"inputs": {"%AIN0": {"alias": "CT_A"}, "%AIN1": {"alias": "CT_B"}}, "outputs": {"%AOUT0": {"alias": "METER"}}}}})").object();
    const BoardProfile card = BoardProfile::fromJson(config);
    TEST_ASSERT(card.getPinAlias("%DIN0") == "IN_A" && card.getPinAlias("%DOUT0") == "TRIP", "A board names its digital pins");
    TEST_ASSERT(card.getPinAlias("%AIN1") == "CT_B" && card.getPinAlias("%AOUT0") == "METER", "and its analog ones");
    TEST_ASSERT(card.getPinInfo("%DIN0").pin == "2", "A pin can be a number");
    const BoardLimits again = BoardProfile::fromJson(card.toJson()).limits();
    TEST_ASSERT(again.digitalInputs == 8 && again.digitalOutputs == 4 && again.analogInputs == 2 && again.analogOutputs == 1,
                QString("The board keeps its number of pins when it is saved (%1, %2, %3, %4)")
                    .arg(again.digitalInputs).arg(again.digitalOutputs).arg(again.analogInputs).arg(again.analogOutputs));

    // Names of the project
    BoardProfile named = card;
    named.applyOverrides({{"%DIN1", "START"}, {"%AIN0", "LOAD"}, {"%AIN5", "GONE"}}, {{"%DIN1", 50}});
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 1) == "START" && named.pinName(PinKind::AnalogInput, 0) == "LOAD", "The project can give other names");
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 0) == "IN_A" && named.pinName(PinKind::DigitalInput, 5) == "Input 5",
                "The others keep the name from the board, or their number");
    TEST_ASSERT((named.nameOverrides() == QMap<QString, QString>({{"%DIN1", "START"}, {"%AIN0", "LOAD"}})), "Only those belong to the project");
    TEST_ASSERT(named.limits().analogInputs == 2 && BoardProfile::fromJson(named.toJson()).limits().analogInputs == 2, "A name doesn't add a pin to the board");
    named.setPinAlias("%DIN1", "");
    TEST_ASSERT(named.pinName(PinKind::DigitalInput, 1) == "IN_B", "Without its own name, a pin has the one from the board again");

    const auto names = [](const ProjectSettingsDialog& dialog, PinKind kind, int row) {
        const QTableWidget* table = dialog.pinTable(kind);
        return table->item(row, PinPage::BoardNameColumn)->text() + "|" + table->item(row, PinPage::YourNameColumn)->text();
    };
    {
        ProjectModel project;
        project.setPinAliases({{"%DIN1", "START"}, {"%DIN7", "FAR"}});
        ProjectSettingsDialog dialog(&project, card);
        TEST_ASSERT(names(dialog, PinKind::DigitalInput, 0) == "IN_A|" && names(dialog, PinKind::DigitalInput, 1) == "IN_B|START", "The settings show both names");
        TEST_ASSERT(names(dialog, PinKind::AnalogInput, 1) == "CT_B|" && names(dialog, PinKind::AnalogOutput, 0) == "METER|", "for analog pins too");
        TEST_ASSERT(dialog.pinTable(PinKind::DigitalInput)->rowCount() == 8 && dialog.pinTable(PinKind::AnalogOutput)->rowCount() == 1, "for as many pins as the board has");
        dialog.pinTable(PinKind::AnalogInput)->item(0, PinPage::YourNameColumn)->setText("LOAD");

        // Another board, before anything is applied
        auto* boards = dialog.findChild<TargetBoardPage*>()->boardCombo();
        boards->setCurrentIndex(boards->findData("builtin:STM32F401RE-Nucleo"));
        TEST_ASSERT(dialog.selectedProfile().name() != "Relay Card", "Another board was chosen: " + dialog.selectedProfile().name());
        TEST_ASSERT(dialog.selectedProfile().getPinAlias("%DIN1") == "START" && dialog.selectedProfile().getPinAlias("%AIN0") == "LOAD", "The names of the project stay");
        TEST_ASSERT(!names(dialog, PinKind::DigitalInput, 0).startsWith("IN_A") && names(dialog, PinKind::DigitalInput, 0).endsWith("|"), "Those of the former board don't");
        dialog.onApplyClicked(); // accept() would ask about the change of board
        TEST_ASSERT(dialog.boardChanged(), "Picking another board is a change to confirm");
        TEST_ASSERT((dialog.nameOverrides() == QMap<QString, QString>({{"%DIN1", "START"}, {"%DIN7", "FAR"}, {"%AIN0", "LOAD"}})), "Nothing from a board became a name of the project");
    }
    {
        BoardProfile small = card;
        BoardLimits limits = small.limits();
        limits.digitalInputs = 1;
        limits.analogOutputs = 0;
        small.setLimits(limits);
        ProjectModel project;
        project.setPinAliases({{"%DIN1", "START"}});
        ProjectSettingsDialog dialog(&project, small);
        TEST_ASSERT(dialog.pinTable(PinKind::AnalogOutput)->rowCount() == 0, "A board without analog outputs shows none");
        TEST_ASSERT(dialog.nameOverrides().value("%DIN1") == "START", "The name of a pin that this board lacks isn't lost");
    }

    // The inspector lists the names
    {
        BoardProfile board = card;
        board.applyOverrides({{"%DIN1", "START"}}, {});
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
        input.setAddress("%DIN1");
        TEST_ASSERT(list(&input) == "IN_A,START,Input 2,Input 3,Input 4,Input 5,Input 6,Input 7>START", "The inspector lists inputs by name: " + list(&input));
        DigitalOutputNode output;
        output.setAddress("%DOUT9");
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
        board.applyOverrides({{"%DIN1", "START"}}, {});
        project.setBoardProfile(board);
        project.setPinAliases({{"%DIN1", "START"}});
        JsonSerializer serializer;
        QJsonObject file = serializer.serializeProject(&project).object();
        TEST_ASSERT(file["pin_aliases"].toObject().size() == 1, "A file has only the names of the project");
        TEST_ASSERT(BoardProfile::fromJson(file["board_profile"].toObject()).getPinAlias("%DIN1") == "IN_B", "Its board has the names from the board");
        ProjectModel loaded;
        serializer.deserializeProject(&loaded, QJsonDocument(file));
        TEST_ASSERT(loaded.boardProfile().getPinAlias("%DIN1") == "START" && loaded.boardProfile().getPinInfo("%DIN1").boardAlias == "IN_B", "Both come back");

        // Files used to have all names
        const BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        BoardProfile known;
        BoardProfile::findByName(nucleo.name(), known);
        file["board_profile"] = nucleo.toJson();
        file.remove("pin_overrides_only");
        file["pin_aliases"] = QJsonObject{{"%DIN0", known.getPinAlias("%DIN0")}, {"%DIN1", "START"}};
        ProjectModel old;
        serializer.deserializeProject(&old, QJsonDocument(file));
        TEST_ASSERT((old.pinAliases() == QMap<QString, QString>({{"%DIN1", "START"}})), "In an older file, names from the board are recognized");
        TEST_ASSERT(old.boardProfile().getPinInfo("%DIN1").boardAlias == known.getPinAlias("%DIN1"), "The name that the board had is found again");
    }

    // The same input at two places of the circuit
    {
        NodeGraph graph("Twice");
        auto* one = new DigitalInputNode;
        auto* two = new DigitalInputNode;
        auto* both = NodeFactory::instance()->createNode("AND");
        auto* out = new DigitalOutputNode;
        for (DigitalInputNode* in : {one, two}) {
            in->setAddress("%DIN0");
            in->setAlias("IN_A");
        }
        for (NodeBase* node : QList<NodeBase*>{one, two, both, out}) graph.addNode(node);
        graph.addConnection(new NodeConnection(one->outputPins().first(), both->inputPins().at(0)));
        graph.addConnection(new NodeConnection(two->outputPins().first(), both->inputPins().at(1)));
        graph.addConnection(new NodeConnection(both->outputPins().first(), out->inputPins().first()));
        const CompileResult result = CircuitCompiler().compile(&graph, card);
        TEST_ASSERT(result.success, "An input can be used twice, although both then have its name: " + result.errorMessage);

        // A pin that the board lacks
        two->setAddress("%DIN9");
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

/** Is it the board of the project? */
TEST(BoardMatch)
{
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
    fewer.digitalInputs = 2;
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

/** Changing the board of a project */
TEST(ChangeBoard)
{
    LogicElementsIDE window;
    BoardProfile nucleo = BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo");
    BoardProfile zero = BoardProfile::createDefaultRPiZero();
    TEST_ASSERT(!nucleo.name().isEmpty() && zero.limits().digitalInputs < 11, "Two boards, the second with fewer inputs");
    window.useBoard(nucleo);
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN10");
    window.currentScene()->addNode(in);
    auto* out = new DigitalOutputNode;
    out->setAddress("%DOUT0");
    window.currentScene()->addNode(out);
    window.compileCircuit();
    TEST_ASSERT(!window.compilationController()->latestBinary().isEmpty(), "A compiled program for the Nucleo");

    // 1. The review
    const BoardChange change = window.reviewBoardChange(zero);
    TEST_ASSERT(change.problems.join("|").contains("%DIN10"), "The input that the new board lacks is a problem: " + change.problems.join(" | "));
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
                  && dlg.targetBoardPage()->reviewLabel()->text().contains("%DIN10");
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
    TEST_ASSERT(log.contains("is now " + zero.name()) && log.contains("%DIN10"), "The log says so, and what to fix");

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

TEST(BoardProfileOlderConfigs)
{
    // The pins without "digital" and "analog", and the older names of the limits
    const QJsonObject pin{{"alias", "Named"}, {"pin", 7}};
    BoardProfile profile;
    profile.loadFromJson(QJsonObject{
        {"device", QJsonObject{{"name", "Older"}}},
        {"pin_map", QJsonObject{{"inputs", QJsonObject{{"%DIN3", pin}}}, {"outputs", QJsonObject{{"%DOUT0", pin}}},
                                {"analog", QJsonObject{{"%AIN1", pin}, {"%AOUT0", pin}}}}},
        {"limits", QJsonObject{{"coils", 12}, {"float_registers", 34}, {"complex_regs", 5}}}});
    TEST_ASSERT(profile.limits().digitalInputs == 4, "A pin that is described counts, with those below it");
    TEST_ASSERT(profile.limits().digitalOutputs == 1 && profile.limits().analogInputs == 2 && profile.limits().analogOutputs == 1, "Of each kind");
    TEST_ASSERT(profile.limits().boolRegs == 12 && profile.limits().floats == 34 && profile.limits().complexRegs == 5, "The older names of the limits still work");
    TEST_ASSERT(profile.toJson() == [&] { BoardProfile again; again.loadFromJson(profile.toJson()); return again.toJson(); }(), "What it writes, it reads");
}

TEST(CustomNodeEditorKeepsPinTypes)
{
    CustomNodeDefinition node;
    node.typeId = node.displayName = "Mixer";
    node.category = "Board";
    const QList<DataType> types = {DataType::Boolean, DataType::Float, DataType::Integer, DataType::Signal, DataType::Complex};
    for (DataType type : types) {
        CustomPinDef pin;
        pin.name = "p" + QString::number(node.inputs.size());
        pin.dataType = type;
        pin.direction = PinType::Input;
        node.inputs.append(pin);
        pin.direction = PinType::Output;
        node.outputs.append(pin);
    }
    CustomNodeEditorDialog dialog(node);
    dialog.accept();
    const CustomNodeDefinition saved = dialog.definition();
    for (int i = 0; i < types.size(); ++i) {
        TEST_ASSERT(saved.inputs.value(i).dataType == types[i] && saved.outputs.value(i).dataType == types[i],
                    QString("A pin keeps its type when the element is saved: %1").arg(dataTypeToString(types[i])));
    }
}

} // namespace LogicElements
