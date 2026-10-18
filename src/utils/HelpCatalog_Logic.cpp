#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogLogic()
{
    // =========================================================================
    // 2. Logic Gates & Edge Detectors
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "AND";
        d.displayName = "AND Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical AND gate (True only if all inputs are True)";
        d.formulaOrTiming = "out = in1 AND in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Resulting boolean value"} };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  AND            DIN[0]       DIN[1]       -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "OR";
        d.displayName = "OR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical OR gate (True if any input is True)";
        d.formulaOrTiming = "out = in1 OR in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Resulting boolean value"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NOT";
        d.displayName = "NOT Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Logical inverter (inverts input boolean signal)";
        d.formulaOrTiming = "out = NOT in";
        d.inputs = { {"in", "Bool", "Signal to invert"} };
        d.outputs = { {"out", "Bool", "Inverted boolean output"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "XOR";
        d.displayName = "XOR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Exclusive OR gate (True when inputs differ)";
        d.formulaOrTiming = "out = in1 XOR in2";
        d.inputs = { {"in1", "Bool", "First input operand"}, {"in2", "Bool", "Second input operand"} };
        d.outputs = { {"out", "Bool", "Result of exclusive-OR"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NAND";
        d.displayName = "NAND Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Negated AND gate";
        d.formulaOrTiming = "out = NOT (in1 AND in2)";
        d.inputs = { {"in1", "Bool", "Input 1"}, {"in2", "Bool", "Input 2"} };
        d.outputs = { {"out", "Bool", "Result of NAND"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "NOR";
        d.displayName = "NOR Gate";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Negated OR gate";
        d.formulaOrTiming = "out = NOT (in1 OR in2)";
        d.inputs = { {"in1", "Bool", "Input 1"}, {"in2", "Bool", "Input 2"} };
        d.outputs = { {"out", "Bool", "Result of NOR"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "MUX";
        d.displayName = "Multiplexer";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "2-to-1 data multiplexer based on boolean selector";
        d.formulaOrTiming = "out = (sel ? in1 : in0)";
        d.inputs = {
            {"sel", "Bool", "Selection input (0 selects in0, 1 selects in1)"},
            {"in0", "Any", "Input selected when sel is FALSE"},
            {"in1", "Any", "Input selected when sel is TRUE"}
        };
        d.outputs = { {"out", "Any", "Selected data output"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "RTRIG";
        d.displayName = "Rising Edge (R_TRIG)";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Detects low-to-high transition and emits a single-scan pulse";
        d.formulaOrTiming = "Q = (CLK AND NOT prev_CLK); prev_CLK = CLK;";
        d.inputs = { {"CLK", "Bool", "Input clock signal"} };
        d.outputs = { {"Q", "Bool", "Single scan pulse on rising transition"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FTRIG";
        d.displayName = "Falling Edge (F_TRIG)";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Detects high-to-low transition and emits a single-scan pulse";
        d.formulaOrTiming = "Q = (NOT CLK AND prev_CLK); prev_CLK = CLK;";
        d.inputs = { {"CLK", "Bool", "Input clock signal"} };
        d.outputs = { {"Q", "Bool", "Single scan pulse on falling transition"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Latch";
        d.displayName = "SR Latch";
        d.category = "Logic";
        d.standard = "IEC 61131-3";
        d.summary = "Set/Reset bistable latch with reset dominance";
        d.formulaOrTiming = "Q = (Set OR prev_Q) AND NOT Reset";
        d.inputs = {
            {"Set", "Bool", "Set input (forces output high)"},
            {"Reset", "Bool", "Reset input (forces output low with priority)"}
        };
        d.outputs = { {"Q", "Bool", "Latched output state"} };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }
}
