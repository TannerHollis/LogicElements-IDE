#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogMemory()
{
    // =========================================================================
    // 3. Timers & Counters
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "TON";
        d.displayName = "On-Delay Timer (TON)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Delays output activation until input has remained TRUE for preset time";
        d.formulaOrTiming = "Q goes TRUE after IN has been continuously TRUE for preset_ms milliseconds";
        d.inputs = {
            {"IN", "Bool", "Timer enable input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Timer output (TRUE when elapsed time >= preset)"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Default preset duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  TON            TIMER[0]     DIN[0]       1000 -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TOF";
        d.displayName = "Off-Delay Timer (TOF)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Extends output activation for preset time after input transitions to FALSE";
        d.inputs = {
            {"IN", "Bool", "Timer trigger input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Timer output (holds TRUE for preset_ms after IN goes low)"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Preset hold duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "TP";
        d.displayName = "Pulse Timer (TP)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Emits a fixed-duration pulse of preset_ms when triggered by rising edge";
        d.inputs = {
            {"IN", "Bool", "Rising edge trigger input"},
            {"PT", "Integer", "Optional runtime preset time override (ms)"}
        };
        d.outputs = {
            {"Q", "Bool", "Fixed-width pulse output"},
            {"ET", "Integer", "Elapsed time in milliseconds"}
        };
        d.parameters = {
            {"preset_ms", "Integer", "1000", "Pulse duration in milliseconds"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTU";
        d.displayName = "Count Up (CTU)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Increments count value on rising edge of CU up to preset limit PV";
        d.inputs = {
            {"CU", "Bool", "Count-up rising edge trigger"},
            {"Reset", "Bool", "Sets the count to 0 when it switches on"},
            {"PV", "Integer", "Optional preset. When wired, it wins over the one in the inspector"}
        };
        d.outputs = {
            {"Q", "Bool", "Count threshold reached boolean flag"},
            {"CV", "Integer", "Current accumulated count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset count threshold"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTD";
        d.displayName = "Count Down (CTD)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Decrements count value on rising edge of CD down to zero";
        d.inputs = {
            {"CD", "Bool", "Count-down rising edge trigger"},
            {"Load", "Bool", "Sets the count to the preset when it switches on"},
            {"PV", "Integer", "Optional preset. When wired, it wins over the one in the inspector"}
        };
        d.outputs = {
            {"Q", "Bool", "TRUE when count reaches 0"},
            {"CV", "Integer", "Current count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset load count value"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "CTUD";
        d.displayName = "Up/Down Counter (CTUD)";
        d.category = "Timers & Counters";
        d.standard = "IEC 61131-3";
        d.summary = "Bi-directional up/down counter with independent count and reset inputs";
        d.inputs = {
            {"CU", "Bool", "Count-up trigger"},
            {"CD", "Bool", "Count-down trigger"},
            {"Reset", "Bool", "Sets the count to 0 when it switches on"},
            {"Load", "Bool", "Sets the count to the preset when it switches on"},
            {"PV", "Integer", "Optional preset. When wired, it wins over the one in the inspector"}
        };
        d.outputs = {
            {"QU", "Bool", "High when CV >= PV"},
            {"QD", "Bool", "High when CV <= 0"},
            {"CV", "Integer", "Current count value"}
        };
        d.parameters = {
            {"preset", "Integer", "10", "Preset count limit"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }
}
