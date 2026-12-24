// HDL blocks: the language, and the editor
#include "stdafx.h"
#include "../boards/BoardProfile.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../compiler/CircuitCompiler.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../dialogs/CodeBlockAssist.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../dialogs/CodeBlockFindBar.h"
#include "../dialogs/CodeBlockHighlighter.h"
#include "../dialogs/HdlLanguage.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/ElementDocDialog.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "TestSupport.h"

namespace LogicElements {

/** Code Block Element & Extended Math Elements */
TEST(CodeBlockAndExtendedMathElements)
{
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
        aOut->setAddress("%AOUT0");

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
        aOut2->setAddress("%AOUT1");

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
        aOutScoped->setAddress("%AOUT2");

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
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_MATH"); aOut->setAddress("%AOUT0");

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
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_IF"); aOut->setAddress("%AOUT0");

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
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_ARR"); aOut->setAddress("%AOUT0");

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
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_S"); aOut->setAddress("%AOUT0");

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
        auto* aOut = new AnalogOutputNode(); aOut->setNodeId("AOUT_F"); aOut->setAddress("%AOUT0");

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

        auto* dIn = new DigitalInputNode(); dIn->setNodeId("DIN"); dIn->setAddress("%DIN0");
        auto* cInt = new ConstantNode(); cInt->setNodeId("CINT"); cInt->setValue(5);
        auto* cFloat = new ConstantNode(); cFloat->setNodeId("CFLOAT"); cFloat->setValue(3.14);

        auto* dOut = new DigitalOutputNode(); dOut->setNodeId("DOUT"); dOut->setAddress("%DOUT0");
        auto* aOutFloat = new AnalogOutputNode(); aOutFloat->setNodeId("AOUT_FLT"); aOutFloat->setAddress("%AOUT0");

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
                TEST_ASSERT(fullRes.disassemblyText.contains("-> %DOUT[0]"), "test_code_block.lep drives LED_USER output %DOUT[0]");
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
            "[0000]  AND            -         %DIN[0]       %DIN[1]       %B[0]       \n"
            "[0001]  OR             -         %B[0]        %DIN[2]       %B[1]       \n"
            "[0002]  MOVE           -         %B[0]        -            %DOUT[0]     \n";

        QMap<QString, QString> testAliases;
        testAliases["%DIN0"] = "START_PB";
        testAliases["%DIN1"] = "STOP_PB";
        testAliases["%DOUT0"] = "MOTOR_RUN";
        testAliases["%B0"] = "MOTOR_LATCH";

        viewer.setDisassembly(sampleDisasm, testAliases);

        // Verify plain text matches original disassembly structure
        TEST_ASSERT(viewer.toPlainText().contains("[0000]  AND"), "toPlainText() preserves instruction text");
        TEST_ASSERT(viewer.toPlainText().contains("%DIN[0]"), "toPlainText() preserves %DIN[0]");
        TEST_ASSERT(viewer.toPlainText().contains("%B[0]"), "toPlainText() preserves %B[0]");

        // Verify precalculated highlight cache for registers
        const auto& ranges = viewer.highlightRanges();
        TEST_ASSERT(ranges.contains("%B[0]"), "Highlight cache contains %B[0]");
        TEST_ASSERT(ranges.value("%B[0]").size() == 3, "Highlight cache found all 3 occurrences of %B[0]");
        TEST_ASSERT(ranges.contains("%DIN[0]"), "Highlight cache contains %DIN[0]");
        TEST_ASSERT(ranges.value("%DIN[0]").size() == 1, "Highlight cache found 1 occurrence of %DIN[0]");
        TEST_ASSERT(ranges.contains("%DOUT[0]"), "Highlight cache contains %DOUT[0]");

        // Verify anchor hover on %B[0]
        viewer.onAnchorHighlighted(QUrl("reg:%B[0]"));
        TEST_ASSERT(viewer.activeHoveredRegister() == "%B[0]", "Active hovered register is %B[0]");
        TEST_ASSERT(viewer.toolTip() == "MOTOR_LATCH", "Tooltip resolves to MOTOR_LATCH for %B[0]");
        TEST_ASSERT(viewer.extraSelections().size() == 3, "3 ExtraSelections created highlighting all %B[0] instances");
        TEST_ASSERT(viewer.extraSelections().first().format.underlineStyle() == QTextCharFormat::NoUnderline, "Register highlight has no underline");

        // Verify anchor hover on %DIN[0]
        viewer.onAnchorHighlighted(QUrl("reg:%DIN[0]"));
        TEST_ASSERT(viewer.activeHoveredRegister() == "%DIN[0]", "Active hovered register is %DIN[0]");
        TEST_ASSERT(viewer.toolTip() == "START_PB", "Tooltip resolves to START_PB for %DIN[0]");
        TEST_ASSERT(viewer.extraSelections().size() == 1, "1 ExtraSelection created for %DIN[0]");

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

/** Validation harness, driver synthesis, compiler diagnostics, and syntax checks */
TEST(CodeBlockEditorDialogValidation)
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

/** Real-time syntax highlighter, scoped variables binding, dark mode and custom themes */
TEST(CodeBlockHighlighter)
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

/** HDL Block port tables, row additions, deletions, variable browser search filtering, and variant serialization */
TEST(CodeBlockEditorDialogPorts)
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

TEST(HdlLanguageAnalysis)
{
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

TEST(HdlFormatter)
{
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

TEST(HdlEditorWidgets)
{
    VariableManager::instance()->clearVariables(); // The editor also lists the variables of a project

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

} // namespace LogicElements
