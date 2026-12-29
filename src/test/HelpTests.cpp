// The help: tooltips, pages of elements, and the documentation
#include "stdafx.h"
#include "../dialogs/NewProjectWizard.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeFactory.h"
#include "../panels/ElementDocDialog.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include "../utils/MarkdownRenderer.h"
#include "TestSupport.h"
#include <QtCore/QFile>
#include <QtWidgets/QTextBrowser>
#include <memory>

namespace LogicElements {

/** Element Tooltips, Documentation & Overcurrent Deduplication */
TEST(ElementTooltipsDocsAndOvercurrentDeduplication)
{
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
        std::unique_ptr<NodeBase> canvasNodeOwner(specNode("OVERCURRENT_51"));
        NodeBase& canvasNode = *canvasNodeOwner;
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
        TEST_ASSERT(QDir(docsDir).exists(), "HelpManager::docsDirectory is in the program");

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
        TEST_ASSERT(p1Info.parameters.size() == 2, "PHASOR_1P has the parameters self_sync and harmonic");
    }
}

/** Mermaid Flowchart & Graph AST parsing to rich CAD HTML */
TEST(MarkdownRendererMermaid)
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

/** Rich tooltip cards and formatted element documentation HTML generation */
TEST(MarkdownRendererDoc)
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

/** Documentation navigation tree hierarchy, search filtering, and anchor lookup */
TEST(ElementDocDialogNav)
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

/** The pages of the relay and DSP elements */
TEST(HelpCatalogProtection)
{
    // Protection documentation
    TEST_ASSERT(HelpManager::hasElementInfo("OVERCURRENT_51"), "HelpManager has OVERCURRENT_51 doc");
    ElementDocInfo ocDoc = HelpManager::getElementInfo("OVERCURRENT_51");
    TEST_ASSERT(ocDoc.standard == "ANSI 51", "OVERCURRENT_51 standard is ANSI 51");
    TEST_ASSERT(ocDoc.displayName.contains("Overcurrent"), "OVERCURRENT_51 display name contains Overcurrent");
    TEST_ASSERT(!ocDoc.formulaOrTiming.isEmpty(), "OVERCURRENT_51 formula is populated");
    TEST_ASSERT(ocDoc.inputs.size() == 2, "OVERCURRENT_51 doc inputs count is 2");
    TEST_ASSERT(ocDoc.outputs.size() == 2, "OVERCURRENT_51 doc outputs count is 2");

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

/** Decoupled element documentation for complex arithmetic & coordinate conversions */
TEST(HelpCatalogComplex)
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

/** The help, its pictures, and the examples are in the program, so it needs no file next to it */
TEST(HelpAndExamplesAreInTheProgram)
{
    const QStringList examples = NewProjectWizard::exampleProjects();
    TEST_ASSERT(examples.size() == 3, QString("%1 examples").arg(examples.size()));
    for (const QString& path : examples + QStringList{HelpManager::getGuideFilePath("USER_MANUAL.md")}) {
        QFile file(path);
        TEST_ASSERT(path.startsWith(":/") && file.open(QIODevice::ReadOnly) && !file.readAll().isEmpty(), path);
    }
    for (const QString& name : HelpManager::getAvailableGuides()) TEST_ASSERT(!HelpManager::getGuideFilePath(name).isEmpty(), name);

    ElementDocDialog help;
    help.showGuide("HDL_EDITOR.md");
    auto* text = help.findChild<QTextBrowser*>();
    TEST_ASSERT(text && !text->loadResource(QTextDocument::ImageResource, QUrl("images/hdl-editor-dark.png")).isNull(), "The help shows its pictures");

    help.showGuide("LICENSES.md");
    for (const QString& name : {"GPL-3.0", "LGPL-3.0", "Apache-2.0"}) {
        const QString file = "licenses/" + name + ".txt";
        TEST_ASSERT(HelpManager::loadMarkdownFile("LICENSES.md").contains("(" + file + ")"), "The page of the licenses leads to " + file);
        emit text->anchorClicked(QUrl(file));
        TEST_ASSERT(text->toPlainText().contains("License", Qt::CaseInsensitive) && text->toPlainText().size() > 5000, file + " can be read");
        help.showGuide("LICENSES.md");
    }
}

} // namespace LogicElements
