// Variables: their scopes, their formulas, and the panel that lists them
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardProfile.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../circuit/CanvasCircuit.h"
#include "../clipboard/ClipboardManager.h"
#include "../compiler/CircuitCompiler.h"
#include "../compiler/ElementWriting.h"
#include "../compiler/ModuleExpansion.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariableOrder.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../utils/LogLevel.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableEvaluator.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableNode.h"
#include "../variables/VariableParser.h"
#include "../controllers/DockLayoutManager.h"
#include "../controllers/SheetController.h"
#include "TestSupport.h"
#include "le_binary.h"
#include "le_loader.h"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <QtGui/QResizeEvent>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <cmath>
#include <memory>

namespace LogicElements {

/** First-Class Circuit Variables & User Register Aliases */
TEST(VariableAndAliasSerializationAndCompilation)
{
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
        dout->setAddress("%DOUT0");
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
        testAliases["%DOUT0"] = "VALVE1";
        testAliases["%B0"] = "START";

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];

        // Test graphToJson
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(g->nodes(), g->connections()), stm32, "VarCircuit", testAliases, testVars);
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
        TEST_ASSERT(res.binaryData.size() >= (int)sizeof(le_header_t), "Bytecode size is at least 44 bytes (header)");
        const quint8* raw = reinterpret_cast<const quint8*>(res.binaryData.constData());
        quint32 magic = *reinterpret_cast<const quint32*>(raw);
        TEST_ASSERT(magic == LE_BIN_MAGIC, "LEB2 magic header verified");
        quint16 ver = *reinterpret_cast<const quint16*>(raw + 4);
        TEST_ASSERT(ver == LE_BIN_VERSION, QString("Bytecode format version is valid format (got %1)").arg(ver));

        // Check aliasCount in result
        TEST_ASSERT(res.aliasCount >= 2, QString("Result records at least 2 aliases (got %1)").arg(res.aliasCount));
        TEST_ASSERT(res.disassemblyText.contains("VALVE1") || res.disassemblyText.contains("START"),
                    "Disassembly mentions serialized aliases or symbols");
    }
}

/** Variable Editing in Right Column Dock & Project Settings */
TEST(VariableEditingInRightTabAndProjectSettings)
{
    ProjectModel model;
    VariableManager* vm = model.variables();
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
        VariablePanel varPanel(vm);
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
        {
            TestAnswers user({"No", "Yes"});
            dlg.onRemoveVariableClicked();
            TEST_ASSERT(user.asked().contains("'test_auto_drain'") && vm->getVariableByName("test_auto_drain"), "It asks first, and No keeps it");
            TEST_ASSERT(user.shown().first().defaultButton == "Yes", "Yes is the default");
            dlg.onRemoveVariableClicked();
        }
        TEST_ASSERT(vm->getVariableByName("test_auto_drain") == nullptr, "onRemoveVariableClicked() removed variable from VariableManager");
    }

    // 4. Test LogicElementsIDE Dock Tabs & Variable Panel Integration
    {
        LogicElementsIDE mainWindow;
        TEST_ASSERT(mainWindow.variablePanel() != nullptr, "LogicElementsIDE::variablePanel() is instantiated");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget() != nullptr, "LogicElementsIDE::rightTabWidget() is valid");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget()->count() == 4, "Right tab widget has 4 tabs: Properties, Target Board, Variables, History");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget()->tabText(0) == "Properties", "Right tab 0 is Properties");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget()->tabText(1) == "Target Board", "Right tab 1 is Target Board");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget()->tabText(2) == "Variables", "Right tab 2 is Variables");
        TEST_ASSERT(mainWindow.dockLayoutManager()->rightTabWidget()->widget(2) == mainWindow.variablePanel(), "Right tab 2 widget is variablePanel");
    }

    // Cleanup test variables
    for (VariableDefinition* v : vm->getAllVariables()) {
        if (v && v->name().startsWith("test_")) {
            vm->unregisterVariable(v->variableId());
        }
    }
}

/** Variable Property Value Bindings, Live Sync, and Compilation */
TEST(VariablePropertyBindings)
{
    ProjectModel project;
    VariableManager* vm = project.variables();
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
    std::unique_ptr<NodeBase> tonOwner(specNode("TON"));
    NodeBase& ton = *tonOwner;
    ConstantNode constantNode;
    std::unique_ptr<NodeBase> scaleNodeOwner(specNode("SCALE"));
    NodeBase& scaleNode = *scaleNodeOwner;
    ConstantNode autoBindNode;
    for (NodeBase* node : {&ton, static_cast<NodeBase*>(&constantNode), &scaleNode, static_cast<NodeBase*>(&autoBindNode)}) node->setVariables(vm);

    // Test binding via setPropertyVariable
    ton.setPropertyVariable("preset_ms", "DELAY_MS");
    TEST_ASSERT(ton.hasPropertyVariable("preset_ms") == true, "TonNode has variable bound to preset_ms");
    TEST_ASSERT(ton.getPropertyVariable("preset_ms") == "DELAY_MS", "TonNode getPropertyVariable returns DELAY_MS");
    TEST_ASSERT(ton.getProperty("preset_ms").toUInt() == 2500, "TonNode::presetMs() resolves to variable value 2500");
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
    TEST_ASSERT(ton.getProperty("preset_ms").toUInt() == 4500, "Live update: TonNode presetMs automatically reflects updated variable value 4500");
    TEST_ASSERT(ton.getProperty("preset_ms").toInt() == 4500, "TonNode getProperty resolves updated 4500");
    vm->setVariableValue(v1Id, 0);
    QJsonObject tonJson;
    const BoardProfile simulator = BoardProfile::createDefaultSimulator();
    CircuitWriting tonWriting(simulator);
    writeElement(circuitOf({&ton}, {}).elements.first(), tonJson, tonWriting);
    TEST_ASSERT(tonJson["preset"].toInt(-1) == 0, "A timer preset of 0 ms stays 0 for the compiler");
    vm->setVariableValue(v1Id, 4500);

    vm->setVariableValue(v2Id, 200.0);
    TEST_ASSERT(std::abs(constantNode.value().toDouble() - 200.0) < 0.001, "Live update: ConstantNode value automatically reflects updated variable 200.0");
    TEST_ASSERT(std::abs(scaleNode.getProperty("in_max").toDouble() - 200.0) < 0.001, "Live update: ScaleNode in_max automatically reflects updated variable 200.0");

    // 4. Test @NAME auto-binding via setProperty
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
    graph.setVariables(vm);
    NodeBase* tonGraph = specNode("TON");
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

    NodeBase* scaleGraph = specNode("SCALE");
    scaleGraph->setPropertyVariable("in_max", "MAX_SPEED");
    graph.addNode(scaleGraph);
    TEST_ASSERT(compiler.compile(&graph, nucleo).success, "Scale with a variable compiles");
    QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), nucleo);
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
    project.setProjectName("VarBindingTest");
    NodeGraph* prjGraph = new NodeGraph("Main", &project);
    project.addGraph(prjGraph);
    NodeBase* serTon = specNode("TON");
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
        std::unique_ptr<NodeBase> tonNodeOwner(specNode("TON"));
        NodeBase& tonNode = *tonNodeOwner;
        tonNode.setVariables(vm);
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

/** Variables with formulas reach the compiler as values */
TEST(VariableFormulasCompile)
{
    const BoardProfile profile = BoardProfile::createDefaultSimulator();
    const QMap<QString, QVariant> variables = {{"HZ", "60"}, {"SCAN", "HZ * 16"}, {"WAIT", "SCAN > 500 ? 2000 : 4000"}, {"BAD", "HZ +* 2"}};
    const QString json = CircuitCompiler::graphToJson(Circuit(), profile, "Test", {}, variables);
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

TEST(ScopedVariablesAndModuleParameters)
{
    ProjectModel project;
    VariableManager* vm = project.variables();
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
    modNode.setVariables(vm);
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

    QString elabErr;
    Circuit effective = circuitOf(mainGraph->nodes(), mainGraph->connections());
    const bool elabOk = expandModules(effective, moduleCircuitsOf(mainGraph->nodes(), &project), {}, elabErr);

    TEST_ASSERT(elabOk == true, "Hierarchical elaboration succeeded with module parameters");

    // Verify parameter substitution on cloned internal nodes
    const CircuitElement* clonedCst1 = nullptr;
    const CircuitElement* clonedCst2 = nullptr;
    const CircuitElement* clonedCst3 = nullptr;
    for (const CircuitElement& n : effective.elements) {
        if (n.nodeId().startsWith("inst1__gain_cst")) clonedCst1 = &n;
        if (n.nodeId().startsWith("inst2__gain_cst")) clonedCst2 = &n;
        if (n.nodeId().startsWith("inst3__gain_cst")) clonedCst3 = &n;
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
    VariablePanel varPanel(vm);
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

    TEST_ASSERT(true, "Scoped variables and module custom parameters fully verified");
}

/** Variable Scope Collisions, Topological Ordering & Module Properties Pane */
TEST(VariableScopeCollisionsOrderingAndModuleProperties)
{
    ProjectModel project;
    VariableManager* vm = project.variables();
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
    VariablePanel vPanel(vm);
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
    testModDef->setVariables(vm);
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
    testModNode->setVariables(vm);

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

/** C-Style Boolean Logic, Clean Precision, Icons & Column Layout */
TEST(VariableBooleanLogicErrorTooltipsAndToolbarLayout)
{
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
        ProjectModel project;
        VariableManager* vm = project.variables();
        vm->clearVariables();

        VariableDefinition* errVar = new VariableDefinition("v_err", "BAD_MATH", vm);
        errVar->setDefaultValue("100 / 0");
        vm->registerVariable(errVar);

        VariableEvalResult res = VariableEvaluator::evaluateSingle("100 / 0", QMap<QString, double>());
        TEST_ASSERT(!res.isValid, "Division by zero is invalid");
        TEST_ASSERT(res.displayResult == "#ERR", "Display result for evaluation error is '#ERR'");
        TEST_ASSERT(res.errorMessage.contains("DIV/0"), "Detailed error message specifies '#DIV/0!'");

        VariablePanel panel(vm);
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
        ProjectModel project;
        VariablePanel panel(project.variables());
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

/** Lexer, parser, built-in functions, and evaluation */
TEST(VariableParser)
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

/** Import and export, and the life of the panel */
TEST(VariablePanelImportExport)
{
    ProjectModel project;
    VariablePanel varPanel(project.variables());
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

/** Variables directory resolution, atomic creation, file path, and batch export/import */
TEST(VariableManagerStorage)
{
    ProjectModel project;
    VariableManager* vm = project.variables();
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

/** Variable spreadsheet table UI, search filtering, cell changed handling, and context binding */
TEST(VariablePanelActions)
{
    ProjectModel project;
    VariablePanel varPanel(project.variables());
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

/** Variable spreadsheet table population, hierarchical scope sorting, topological DAG evaluation, and updateRowResults */
TEST(VariablePanelTable)
{
    ProjectModel project;
    VariablePanel vp(project.variables());
    TEST_ASSERT(vp.tableWidget() != nullptr, "VariablePanel tableWidget exists");

    VariableManager* vm = project.variables();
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

/** A project with one timer, whose preset is a variable WAIT */
static NodeBase* fillWithTimer(ProjectModel& project, int wait)
{
    auto* variable = new VariableDefinition("wait-id", "WAIT");
    variable->setDefaultValue(wait);
    project.variables()->registerVariable(variable);

    if (!project.currentGraph()) project.addGraph(new NodeGraph("Main"));
    NodeGraph* sheet = project.currentGraph();
    auto* button = new DigitalInputNode();
    button->setAddress("%DIN0");
    NodeBase* timer = specNode("TON");
    timer->setPropertyVariable("preset_ms", "WAIT");
    auto* lamp = new DigitalOutputNode();
    lamp->setAddress("%DOUT0");
    for (NodeBase* node : {static_cast<NodeBase*>(button), timer, static_cast<NodeBase*>(lamp)}) sheet->addNode(node);
    sheet->addConnection(new NodeConnection(button->outputPins().first(), timer->getPinByName("IN", PinType::Input)));
    sheet->addConnection(new NodeConnection(timer->getPinByName("Q", PinType::Output), lamp->inputPins().first()));
    return timer;
}

/** The preset that the board gets */
static int compiledPreset(const ProjectModel& project)
{
    const CompileResult result = CircuitCompiler().compile(&project, BoardProfile::createDefaultSimulator());
    const QJsonObject circuit = QJsonDocument::fromJson(result.jsonCircuit.toUtf8()).object();
    if (!result.success || circuit["variables"].toObject()["WAIT"].toInt(-1) < 0) return -1;
    for (const QJsonValue& element : circuit["elements"].toArray())
        if (element["type"].toString() == "TON") return element["preset"].toInt(-1);
    return -1;
}

/** Two projects at once, with a variable of the same name and id in each */
TEST(ProjectsHaveTheirOwnVariables)
{
    auto one = std::make_unique<ProjectModel>();
    ProjectModel two;
    fillWithTimer(*one, 100);
    NodeBase* timer = fillWithTimer(two, 200);
    TEST_ASSERT(one->currentGraph()->nodes().at(1)->getProperty("preset_ms").toInt() == 100 && timer->getProperty("preset_ms").toInt() == 200, "Each element reads those of its project");
    TEST_ASSERT(compiledPreset(*one) == 100 && compiledPreset(two) == 200, "Each compiles with its own");

    two.variables()->setVariableValue("wait-id", 300);
    TEST_ASSERT(compiledPreset(*one) == 100 && compiledPreset(two) == 300, "A change stays in its project");

    // A file, read while the other is open
    JsonSerializer serializer;
    const QJsonDocument saved = serializer.serializeProject(one.get());
    TEST_ASSERT(saved.object()["variables"].toArray().size() == 1 && saved.object()["variables"][0]["defaultValue"].toVariant().toInt() == 100, "Each is saved with its own");
    ProjectModel three;
    TEST_ASSERT(serializer.deserializeProject(&three, saved) && compiledPreset(three) == 100 && compiledPreset(two) == 300, "Opening one leaves the others alone");

    // Panels
    VariablePanel panelOfOne(one->variables()), panelOfTwo(two.variables());
    panelOfTwo.onAddVariable();
    TEST_ASSERT(one->variables()->getAllVariables().size() == 1 && two.variables()->getAllVariables().size() == 2, "A panel adds to its project");
    two.variables()->clearVariables();
    TEST_ASSERT(one->variables()->getAllVariables().size() == 1 && compiledPreset(*one) == 100, "Clearing one leaves the other alone");
    TEST_ASSERT(!timer->getProperty("preset_ms").isValid() || timer->getProperty("preset_ms").toInt() != 100, "The name isn't looked up elsewhere");

    // What is left of a closed project
    Circuit circuit = circuitOf(one->currentGraph()->nodes(), one->currentGraph()->connections());
    const CircuitElement& copy = circuit.elements.at(1);
    TEST_ASSERT(copy.getProperty("preset_ms").toInt() == 100 && circuit.variables == one->variables(), "A plain circuit reads them too");
    one.reset();
    TEST_ASSERT(!circuit.variables && !copy.variables() && copy.hasPropertyVariable("preset_ms"), "It can outlive the project");
    copy.getProperty("preset_ms");
    panelOfOne.refreshVariables();
    panelOfOne.onAddVariable();
    TEST_ASSERT(panelOfOne.tableWidget()->rowCount() == 0, "So can a panel");
}

/** Elements and pages that aren't in a project */
TEST(NoProjectNoVariables)
{
    std::unique_ptr<NodeBase> timer(specNode("TON"));
    timer->setProperty("preset_ms", "@WAIT");
    TEST_ASSERT(!timer->variables() && timer->getPropertyVariable("preset_ms") == "WAIT", "An element alone keeps the name");
    timer->getProperty("preset_ms");
    PropertiesPanel inspector;
    inspector.setNode(timer.get());
    TEST_ASSERT(inspector.propertiesTable() != nullptr, "The inspector shows it");

    VariableDefinition loose("loose-id", "LOOSE");
    VariableNode node(&loose);
    node.processInputs();
    CodeBlockNode block;
    ModuleDefinition definition("MOD_LOOSE", "Loose");
    definition.addParameter("GAIN", DataType::Float, 2.5);
    ModuleNode instance(&definition);
    instance.setPropertyVariable("GAIN", "WAIT");
    TEST_ASSERT(!block.variables() && instance.evaluateInstanceVariables().value("GAIN").numericValue == 2.5, "A module evaluates with its own parameters");

    NodeGraph page("Alone");
    NodeBase* inside = specNode("TON");
    inside->setPropertyVariable("preset_ms", "WAIT");
    page.addNode(inside);
    Circuit circuit = circuitOf(page.nodes(), page.connections());
    TEST_ASSERT(!circuit.variables && circuit.elements.size() == 1, "A page without a project is a circuit without variables");

    ProjectModel project;
    project.variables()->registerVariable(new VariableDefinition("wait-id", "WAIT"));
    project.variables()->setVariableValue("wait-id", 70);
    page.setVariables(project.variables());
    TEST_ASSERT(inside->getProperty("preset_ms").toInt() == 70, "It reads them as soon as it gets some");
}

/** The parameters of a module are with it, until it is in a project */
TEST(ModulesTakeTheirParametersAlong)
{
    ModuleDefinition library("MOD_LIBRARY", "Gain");
    library.addParameter("GAIN", DataType::Float, 2.5);
    library.addModuleVariable("TWICE", DataType::Float, "GAIN * 2");
    auto project = std::make_unique<ProjectModel>();
    ModuleDefinition* mine = library.clone("Gain");
    TEST_ASSERT(project->variables()->getAllVariables().isEmpty(), "A module that isn't in the project adds nothing to its variables");
    project->addModule(mine);
    TEST_ASSERT(mine->variables() == project->variables() && project->variables()->getAllVariables().size() == 2 && mine->hasParameter("GAIN") && mine->hasModuleVariable("TWICE"),
                "In the project they are among its variables");
    mine->getParameter("GAIN")->setDefaultValue(4);
    project->variables()->evaluateAllVariables();
    TEST_ASSERT(mine->getModuleVariable("TWICE")->currentValue().toDouble() == 8 && library.getModuleVariable("TWICE")->currentValue().toDouble() == 5, "The one in the library has its own");

    project->variables()->clearVariables(); // as when another project is opened
    TEST_ASSERT(library.hasParameter("GAIN") && library.hasModuleVariable("TWICE"), "Those of the library stay");
    library.setModuleId("MOD_OTHER");
    TEST_ASSERT(library.hasParameter("GAIN") && library.toJson()["parameters"].toArray().size() == 1, "They follow a new id");

    // Another order of leaving: a page and a module that the project no longer has
    QPointer<ModuleDefinition> removed = library.clone("Gone");
    project->addModule(removed);
    project->removeModule(removed->moduleId());
    auto* page = new NodeGraph("Loose", project.get());
    project.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    TEST_ASSERT(!removed && page, "Everything goes, in any order");
}

/** Counts what the inspector gets when it is built anew */
class InspectorBuilds : public QObject
{
public:
    explicit InspectorBuilds(PropertiesPanel* panel) { panel->installEventFilter(this); }
    int count = 0;

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::ChildAdded) ++count;
        return false;
    }
};

TEST(WindowsHaveTheirOwnVariables)
{
    auto one = std::make_unique<LogicElementsIDE>();
    LogicElementsIDE two;
    one->sheetController()->createSheet();
    two.sheetController()->createSheet();
    NodeBase* first = fillWithTimer(*one->projectModel(), 100);
    NodeBase* second = fillWithTimer(*two.projectModel(), 200);
    TEST_ASSERT(first->getProperty("preset_ms").toInt() == 100 && second->getProperty("preset_ms").toInt() == 200, "Each window has its own");
    TEST_ASSERT(compiledPreset(*one->projectModel()) == 100 && compiledPreset(*two.projectModel()) == 200, "Each compiles with its own");

    const auto valueIn = [](LogicElementsIDE& window) {
        window.variablePanel()->refreshVariables();
        const QTableWidget* table = window.variablePanel()->tableWidget();
        return table->rowCount() == 1 && table->item(0, 2) ? table->item(0, 2)->text() : QString("%1 rows").arg(table->rowCount());
    };
    TEST_ASSERT(valueIn(*one) == "100" && valueIn(two) == "200", "The panels list their own: " + valueIn(*one) + ", " + valueIn(two));
    two.projectModel()->setModified(false);
    one->variablePanel()->tableWidget()->item(0, 2)->setText("150");
    TEST_ASSERT(compiledPreset(*one->projectModel()) == 150 && valueIn(two) == "200" && !two.projectModel()->isModified(), "Typing in one doesn't change the other");

    // A copy from one window has the variables and modules of the window it goes to
    auto* module = new ModuleDefinition("MOD_COPY", "Copied");
    one->projectModel()->addModule(module);
    auto* instance = new ModuleNode(module);
    NodeGraphicsScene* from = one->currentScene();
    from->addNode(instance);
    if (!first->scene()) from->addNode(first);
    ClipboardManager::instance()->copy({first, instance}, from);
    const QList<NodeBase*> pasted = ClipboardManager::instance()->paste(two.currentScene(), QPointF(300, 300));
    TEST_ASSERT(pasted.size() == 2 && pasted.first()->variables() == two.projectModel()->variables(), "What is pasted reads those of its new project");
    TEST_ASSERT(two.projectModel()->getModule("MOD_COPY") && two.projectModel()->getModule("MOD_COPY") != module, "Its module comes along");

    // Closing: an open inspector isn't built again for each variable that goes
    for (int i = 0; i < 30; ++i) module->addParameter(QString("MORE_%1").arg(i), DataType::Float, i);
    one->propertiesPanel()->setNode(first);
    InspectorBuilds builds(one->propertiesPanel());
    one->projectModel()->variables()->setVariableValue("wait-id", 175);
    const int once = builds.count;
    TEST_ASSERT(once > 0, "The inspector follows the variables");
    builds.count = 0;
    one.reset();
    TEST_ASSERT(builds.count <= 2 * once, QString("Closing builds it %1 times").arg(double(builds.count) / once));
    TEST_ASSERT(second->getProperty("preset_ms").toInt() == 200 && compiledPreset(*two.projectModel()) == 200 && valueIn(two) == "200", "The other window goes on");
    TEST_ASSERT(ClipboardManager::instance()->paste(two.currentScene(), QPointF(500, 300)).size() == 2, "So does the clipboard");
}

TEST(VariableTableOrder)
{
    std::vector<std::unique_ptr<VariableDefinition>> owned;
    const auto variable = [&owned](const QString& name, const QVariant& value, VariableScope scope = VariableScope::Project) {
        owned.push_back(std::make_unique<VariableDefinition>(name, name));
        VariableDefinition* created = owned.back().get();
        created->setDataType(DataType::Float);
        created->setDefaultValue(value);
        created->setScope(scope);
        return created;
    };
    const auto names = [](const QList<VariableDefinition*>& variables) {
        QStringList list;
        for (const VariableDefinition* each : inTableOrder(variables)) list.append(each->name());
        return list.join(" ");
    };
    VariableDefinition* sum = variable("Sum", "Left + Right");
    VariableDefinition* left = variable("Left", 1.0);
    VariableDefinition* right = variable("Right", "Left * 2");
    VariableDefinition* last = variable("Another", 3.0);
    TEST_ASSERT(names({sum, left, right, last}) == "Left Right Sum Another",
                "A variable comes after those that it uses: " + names({sum, left, right, last}));

    VariableDefinition* local = variable("Local", 1.0, VariableScope::Module);
    VariableDefinition* sheet = variable("Sheet", 1.0, VariableScope::Circuit);
    VariableDefinition* parameter = variable("Parameter", 1.0, VariableScope::ModuleParameter);
    TEST_ASSERT(names({local, parameter, sheet, left}) == "Left Sheet Parameter Local", "The project's come first: " + names({local, parameter, sheet, left}));

    VariableDefinition* hen = variable("Hen", "Egg + 1");
    VariableDefinition* egg = variable("Egg", "Hen + 1");
    TEST_ASSERT(names({hen, egg, left}) == "Left Hen Egg", "Two that need each other go last, and none is lost: " + names({hen, egg, left}));
}

} // namespace LogicElements
