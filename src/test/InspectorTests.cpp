// The inspector: the settings of the selected element
#include "stdafx.h"
#include "../boards/BoardProfile.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/CustomNode.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "TestSupport.h"
#include <memory>

namespace LogicElements {

/** Intuitive Element Properties & Board Pin Integration */
TEST(PropertiesPanel)
{
    PropertiesPanel panel;
    TEST_ASSERT(panel.currentNode() == nullptr, "Initial properties panel node is null (empty state)");

    // 1. Board Profile Integration
    BoardProfile nucleo = BoardProfile::createDefaultSTM32();
    panel.setBoardProfile(nucleo);
    TEST_ASSERT(panel.boardProfile().name() == "STM32F401RE-Nucleo", "Board profile set to STM32 Nucleo on panel");
    TEST_ASSERT(panel.boardProfile().inputPins().contains("%DIN0"), "Nucleo profile has %DIN0 mapped");
    PinInfo i0Info = panel.boardProfile().getPinInfo("%DIN0");
    TEST_ASSERT(i0Info.pin == "PC13", "Pin %DIN0 maps to physical pin PC13");
    TEST_ASSERT(i0Info.alias == "USER_BUTTON", "Pin %DIN0 has alias USER_BUTTON");
    PinInfo i3Info = panel.boardProfile().getPinInfo("%DIN3");
    TEST_ASSERT(i3Info.alias == "ESTOP", "Pin %DIN3 has alias ESTOP");

    // 2. DigitalInputNode properties & title sync
    DigitalInputNode din;
    panel.setNode(&din);
    TEST_ASSERT(panel.currentNode() == &din, "DigitalInputNode bound to properties panel");
    TEST_ASSERT(din.address() == "%DIN0", "Default digital input address is %DIN0");

    din.setAddress("%DIN1");
    TEST_ASSERT(din.address() == "%DIN1", "Updated address to %DIN1");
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
    TEST_ASSERT(dout.address() == "%DOUT0", "Default digital output address is %DOUT0");

    dout.setAddress("%DOUT2");
    dout.setAlias("MOTOR_RUN");
    TEST_ASSERT(dout.title() == "MOTOR_RUN", "DigitalOutput title reflects alias (MOTOR_RUN)");
    dout.setAlias("");
    TEST_ASSERT(dout.title() == "Output 2", "DigitalOutput title reverts to default name (Output 2) when alias is empty");
    dout.setSafeState(1);
    TEST_ASSERT(dout.safeState() == 1, "DigitalOutput safe state set to 1 (High/Energized)");

    // 4. BoolRegisterNode properties & latch mode
    BoolRegisterNode boolReg;
    panel.setNode(&boolReg);
    TEST_ASSERT(boolReg.address() == "%B0", "Default bool register address is %B0");
    boolReg.setAddress("%B15");
    boolReg.setAlias("CYCLE_RUNNING");
    TEST_ASSERT(boolReg.title() == "CYCLE_RUNNING", "Bool register title reflects assigned name");
    boolReg.setAlias("");
    TEST_ASSERT(boolReg.title().startsWith("B_REG"), "Bool register fallback title starts with B_REG");
    boolReg.setRegisterMode("Set");
    TEST_ASSERT(boolReg.registerMode() == "Set", "Register mode set to Set Dominant (Latch)");

    // 4b. IntRegisterNode properties
    const IntRegisterNode earlier;
    IntRegisterNode intReg;
    panel.setNode(&intReg);
    TEST_ASSERT(intReg.address().toInt() == earlier.address().toInt() + 1, "A new int register has the address after the one before");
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
    TEST_ASSERT(flt.address() == "%F0", "Default register address is %F0");
    flt.setAddress("%F5");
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
    std::unique_ptr<NodeBase> tonOwner(specNode("TON"));
    NodeBase& ton = *tonOwner;
    panel.setNode(&ton);
    ton.setProperty("preset_ms", 2500);
    TEST_ASSERT(ton.getProperty("preset_ms").toUInt() == 2500, "TON preset is 2500 ms");
    TEST_ASSERT(ton.title().contains("2500ms"), "TON title contains 2500ms");

    std::unique_ptr<NodeBase> tofOwner(specNode("TOF"));
    NodeBase& tof = *tofOwner;
    panel.setNode(&tof);
    tof.setProperty("preset_ms", 5000);
    TEST_ASSERT(tof.getProperty("preset_ms").toUInt() == 5000, "TOF preset is 5000 ms");

    std::unique_ptr<NodeBase> tpOwner(specNode("TP"));
    NodeBase& tp = *tpOwner;
    panel.setNode(&tp);
    tp.setProperty("preset_ms", 150);
    TEST_ASSERT(tp.getProperty("preset_ms").toUInt() == 150, "TP preset is 150 ms");

    // 8. Counters (CTU, CTD, CTUD)
    std::unique_ptr<NodeBase> ctuOwner(specNode("CTU"));
    NodeBase& ctu = *ctuOwner;
    panel.setNode(&ctu);
    ctu.setProperty("preset", 50);
    ctu.setProperty("auto_reset", true);
    TEST_ASSERT(ctu.getProperty("preset").toInt() == 50, "CTU preset value is 50");
    TEST_ASSERT(ctu.getProperty("auto_reset").toBool() == true, "CTU auto-reset flag is true");
    TEST_ASSERT(ctu.title().contains("PV: 50"), "CTU title contains PV: 50");

    // 9. Scale and Clamp
    std::unique_ptr<NodeBase> scaleOwner(specNode("SCALE"));
    NodeBase& scale = *scaleOwner;
    panel.setNode(&scale);
    scale.setProperty("in_min", 4.0);
    scale.setProperty("in_max", 20.0);
    scale.setProperty("out_min", 0.0);
    scale.setProperty("out_max", 100.0);
    TEST_ASSERT(scale.getProperty("in_min", 0.0).toDouble() == 4.0 && scale.getProperty("in_max", 100.0).toDouble() == 20.0, "Scale input span is 4..20");
    TEST_ASSERT(scale.getProperty("out_min", 0.0).toDouble() == 0.0 && scale.getProperty("out_max", 1000.0).toDouble() == 100.0, "Scale output span is 0..100");

    std::unique_ptr<NodeBase> clampOwner(specNode("CLAMP"));
    NodeBase& clamp = *clampOwner;
    panel.setNode(&clamp);
    clamp.setProperty("min_val", -10.0);
    clamp.setProperty("max_val", 50.0);
    TEST_ASSERT(clamp.getProperty("min_val", 0.0).toDouble() == -10.0 && clamp.getProperty("max_val", 100.0).toDouble() == 50.0, "Clamp bounds are -10..50");

    // 10. Protection & Control (PID, Overcurrent, Diff87, Dist21)
    std::unique_ptr<NodeBase> pidOwner(specNode("PID"));
    NodeBase& pid = *pidOwner;
    panel.setNode(&pid);
    pid.setProperty("kp", 3.2);
    pid.setProperty("ki", 0.8);
    pid.setProperty("kd", 0.15);
    pid.setProperty("sample_time_ms", 50);
    pid.setProperty("min_output", -100.0);
    pid.setProperty("max_output", 100.0);
    TEST_ASSERT(pid.getProperty("kp").toDouble() == 3.2, "PID Kp is 3.2");
    TEST_ASSERT(pid.getProperty("ki").toDouble() == 0.8, "PID Ki is 0.8");
    TEST_ASSERT(pid.getProperty("kd").toDouble() == 0.15, "PID Kd is 0.15");
    TEST_ASSERT(pid.getProperty("sample_time_ms").toInt() == 50, "PID sample time is 50 ms");
    TEST_ASSERT(NodeFactory::instance()->getNodeMetadata("PID").category == "DSP & Filtering", "PID NodeFactory category is DSP & Filtering");
    TEST_ASSERT(pid.backgroundColor() == QColor(0, 150, 136), "PID background color is DSP teal");

    std::unique_ptr<NodeBase> ovcOwner(specNode("OVERCURRENT_51"));
    NodeBase& ovc = *ovcOwner;
    panel.setNode(&ovc);
    ovc.setProperty("pickup", 8.5);
    ovc.setProperty("time_dial", 0.75);
    ovc.setProperty("curve_type", "IEEE Very Inverse");
    TEST_ASSERT(ovc.getProperty("pickup").toDouble() == 8.5, "Overcurrent pickup is 8.5 A");
    TEST_ASSERT(ovc.getProperty("time_dial").toDouble() == 0.75, "Overcurrent time dial is 0.75");
    TEST_ASSERT(ovc.getProperty("curve_type").toString() == "IEEE Very Inverse", "Overcurrent curve is IEEE Very Inverse");

    std::unique_ptr<NodeBase> d87Owner(specNode("DIFF_87"));
    NodeBase& d87 = *d87Owner;
    panel.setNode(&d87);
    d87.setProperty("slp1", 0.35);
    d87.setProperty("slp2", 0.70);
    d87.setProperty("o87p", 0.50);
    TEST_ASSERT(d87.getProperty("slp1").toDouble() == 0.35, "Diff87 slope 1 is 35%");
    TEST_ASSERT(d87.getProperty("slp2").toDouble() == 0.70, "Diff87 slope 2 is 70%");
    TEST_ASSERT(d87.getProperty("o87p").toDouble() == 0.50, "Diff87 pickup is 0.50 pu");

    std::unique_ptr<NodeBase> d21Owner(specNode("DIST_21"));
    NodeBase& d21 = *d21Owner;
    panel.setNode(&d21);
    d21.setProperty("reach", 12.5);
    d21.setProperty("line_angle", 82.0);
    d21.setProperty("prefault_duration_ms", 150);
    TEST_ASSERT(d21.getProperty("reach").toDouble() == 12.5, "Dist21 reach is 12.5 Ohms");
    TEST_ASSERT(d21.getProperty("line_angle").toDouble() == 82.0, "Dist21 angle is 82.0 deg");
    TEST_ASSERT(d21.getProperty("prefault_duration_ms").toInt() == 150, "Dist21 delay is 150 ms");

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

    std::unique_ptr<NodeBase> testPidOwner(specNode("PID"));
    NodeBase& testPid = *testPidOwner;
    verifyNodePropertyRows(&testPid, "PidNode");

    std::unique_ptr<NodeBase> testScaleOwner(specNode("SCALE"));
    NodeBase& testScale = *testScaleOwner;
    verifyNodePropertyRows(&testScale, "ScaleNode");

    std::unique_ptr<NodeBase> testClampOwner(specNode("CLAMP"));
    NodeBase& testClamp = *testClampOwner;
    verifyNodePropertyRows(&testClamp, "ClampNode");

    std::unique_ptr<NodeBase> testDiffOwner(specNode("DIFF_87"));
    NodeBase& testDiff = *testDiffOwner;
    verifyNodePropertyRows(&testDiff, "Diff87Node");

    std::unique_ptr<NodeBase> testDistOwner(specNode("DIST_21"));
    NodeBase& testDist = *testDistOwner;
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

/** Property dispatch builders, table population, and lifecycle */
TEST(PropertiesPanelBuilders)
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

    std::unique_ptr<NodeBase> testGateOwner(specNode("AND"));
    NodeBase& testGate = *testGateOwner;
    testGate.setTitle("TestGate4");
    propPanel.setNode(&testGate);
    TEST_ASSERT(propPanel.currentNode() == &testGate, "PropertiesPanel setNode set active node");
    TEST_ASSERT(propPanel.propertiesTable() != nullptr, "PropertiesPanel propertiesTable created when node selected");
    TEST_ASSERT(propPanel.propertiesTable()->rowCount() > 0, "PropertiesPanel populated property rows for AndNode");

    propPanel.clearNode();
    TEST_ASSERT(propPanel.currentNode() == nullptr, "PropertiesPanel clearNode cleared active node");
    TEST_ASSERT(propPanel.propertiesTable() == nullptr, "PropertiesPanel propertiesTable reset to null on clearNode");
}

/** Custom node inspection, HDL block summary, and module parameter overrides */
TEST(PropertiesPanelCustom)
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

/** Element type discrimination and specialized table property population */
TEST(PropertiesPanelDispatch)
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

/** Register and constant element property forms */
TEST(PropertiesPanelRegisters)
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

/** Sequence of Events Recording (SER) inspection and multi-level Event Recorder telemetry */
TEST(PropertiesPanelSer)
{
    PropertiesPanel panel;
    BoolRegisterNode boolNode;
    boolNode.setProperty("address", "%B42");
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

/** Peripheral bus master properties: I2C device addressing, register offsets, bus speed, SPI CS pin, SPI modes */
TEST(PropertiesPanelBus)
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

/** AC phasor analysis, frequency estimation, and phase compensation property inspectors */
TEST(PropertiesPanelPhasors)
{
    PropertiesPanel panel;
    BoardProfile profile = BoardProfile::createDefaultSTM32();
    panel.setBoardProfile(profile);

    // Phasor1PNode inspection
    std::unique_ptr<NodeBase> ph1Owner(specNode("PHASOR_1P"));
    NodeBase& ph1 = *ph1Owner;
    ph1.setProperty("samples_per_cycle", 16);
    ph1.setProperty("self_sync", true);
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
    std::unique_ptr<NodeBase> ph3Owner(specNode("PHASOR_3P"));
    NodeBase& ph3 = *ph3Owner;
    ph3.setProperty("samples_per_cycle", 32);
    ph3.setProperty("self_sync", false);
    panel.setNode(&ph3);
    foundSpc = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Samples Per Cycle")) foundSpc = true;
    }
    TEST_ASSERT(!(foundSpc), "Phasor3P has no row for samples per cycle");

    // FreqEstNode inspection
    std::unique_ptr<NodeBase> feOwner(specNode("FREQ_EST"));
    NodeBase& fe = *feOwner;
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
    std::unique_ptr<NodeBase> pcOwner(specNode("PHASE_COMP"));
    NodeBase& pc = *pcOwner;
    pc.setProperty("compensation", 5);
    panel.setNode(&pc);
    bool foundComp = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Compensation")) foundComp = true;
    }
    TEST_ASSERT(foundComp, "PhaseComp Compensation row displayed");
}

/** Signal conditioning elements: RateLimiter, Deadband, Washout, PeakDetector, RMS, Median, Derivative, ZeroCrossing, LUT1D, Totalizer, MinMaxHold */
TEST(PropertiesPanelConditioning)
{
    PropertiesPanel panel;
    BoardProfile profile = BoardProfile::createDefaultSTM32();
    panel.setBoardProfile(profile);

    // RateLimiter
    std::unique_ptr<NodeBase> rateOwner(specNode("RATE_LIMITER"));
    NodeBase& rate = *rateOwner;
    rate.setProperty("rising_rate", 5.0);
    rate.setProperty("falling_rate", 2.5);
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
    std::unique_ptr<NodeBase> deadOwner(specNode("DEADBAND"));
    NodeBase& dead = *deadOwner;
    dead.setProperty("threshold", 0.25);
    dead.setProperty("center", 10.0);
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
    std::unique_ptr<NodeBase> washOwner(specNode("WASHOUT"));
    NodeBase& wash = *washOwner;
    wash.setProperty("alpha", 0.15);
    panel.setNode(&wash);
    bool foundWashAlpha = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Washout Alpha")) foundWashAlpha = true;
    }
    TEST_ASSERT(foundWashAlpha, "Washout Alpha row displayed");

    // PeakDetector
    std::unique_ptr<NodeBase> peakOwner(specNode("PEAK_DETECTOR"));
    NodeBase& peak = *peakOwner;
    peak.setProperty("decay_rate", 0.05);
    panel.setNode(&peak);
    bool foundDecay = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Decay Factor")) foundDecay = true;
    }
    TEST_ASSERT(foundDecay, "PeakDetector Decay Factor row displayed");

    // RMS
    std::unique_ptr<NodeBase> rmsOwner(specNode("RMS"));
    NodeBase& rms = *rmsOwner;
    rms.setProperty("window_size", 32);
    panel.setNode(&rms);
    bool foundRmsWin = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("RMS Window Samples")) foundRmsWin = true;
    }
    TEST_ASSERT(foundRmsWin, "RMS Window Samples row displayed");

    // MedianFilter
    std::unique_ptr<NodeBase> medOwner(specNode("MEDIAN_FILTER"));
    NodeBase& med = *medOwner;
    med.setProperty("window_size", 7);
    panel.setNode(&med);
    bool foundMedWin = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Window Length")) foundMedWin = true;
    }
    TEST_ASSERT(foundMedWin, "MedianFilter Window Length row displayed");

    // Derivative
    std::unique_ptr<NodeBase> derivOwner(specNode("DERIVATIVE"));
    NodeBase& deriv = *derivOwner;
    deriv.setProperty("alpha", 0.2);
    deriv.setProperty("gain", 10.0);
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
    std::unique_ptr<NodeBase> zcOwner(specNode("ZERO_CROSSING"));
    NodeBase& zc = *zcOwner;
    zc.setProperty("hysteresis", 0.05);
    panel.setNode(&zc);
    bool foundZcHyst = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Hysteresis")) foundZcHyst = true;
    }
    TEST_ASSERT(foundZcHyst, "ZeroCrossing Hysteresis row displayed");

    // Lut1D
    std::unique_ptr<NodeBase> lutOwner(specNode("LUT_1D"));
    NodeBase& lut = *lutOwner;
    lut.setProperty("points", "0:0, 50:100, 100:250");
    panel.setNode(&lut);
    bool foundPoints = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Points")) foundPoints = true;
    }
    TEST_ASSERT(foundPoints, "Lut1D Points row displayed");

    // Totalizer
    std::unique_ptr<NodeBase> totOwner(specNode("TOTALIZER"));
    NodeBase& tot = *totOwner;
    tot.setProperty("time_base_sec", 60.0);
    tot.setProperty("scale_factor", 2.0);
    tot.setProperty("max_limit", 1000.0);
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
    std::unique_ptr<NodeBase> mmOwner(specNode("MIN_MAX_HOLD"));
    NodeBase& mm = *mmOwner;
    mm.setProperty("mode", 1);
    panel.setNode(&mm);
    bool foundMode = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text().contains("Tracking Mode")) foundMode = true;
    }
    TEST_ASSERT(foundMode, "MinMaxHold Tracking Mode row displayed");
}

/** Dedicated property inspector for TagNode (publisher/subscriber) and PortNodes (IN_PORT/OUT_PORT) */
TEST(PropertiesPanelTags)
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

/** Dedicated property inspector for Logic Gates (AND/OR/XOR/NAND/NOR) and Latches/Triggers */
TEST(PropertiesPanelLogic)
{
    PropertiesPanel panel;
    BoardProfile profile = BoardProfile::createDefaultSTM32();
    panel.setBoardProfile(profile);

    // Boolean Gate (AndNode) inspection
    std::unique_ptr<NodeBase> andNodeOwner(specNode("AND"));
    NodeBase& andNode = *andNodeOwner;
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
    std::unique_ptr<NodeBase> latchNodeOwner(specNode("Latch"));
    NodeBase& latchNode = *latchNodeOwner;
    latchNode.setProperty("dominant", "Set Dominant");
    panel.setNode(&latchNode);
    bool foundDominance = false;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
        QTableWidgetItem* it = panel.propertiesTable()->item(r, 0);
        if (it && it->text() == "Dominance") foundDominance = true;
    }
    TEST_ASSERT(foundDominance, "Dominance row displayed for LatchNode");

    // EventRecTriggerNode inspection
    panel.clearNode();
    std::unique_ptr<NodeBase> trigNodeOwner(specNode("EVENT_REC_TRIG"));
    NodeBase& trigNode = *trigNodeOwner;
    trigNode.setProperty("target_level", 2);
    trigNode.setProperty("trigger_edge", "falling");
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

} // namespace LogicElements
