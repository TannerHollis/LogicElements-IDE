#include "stdafx.h"
#include "LogicNodes.h"

// The implementation of LogicNodes is organized across modular domain compilation units:
//   - LogicNodes_Io.cpp:      Hardware I/O pins, registers, constants, and tags.
//   - LogicNodes_Logic.cpp:   Combinational logic gates, edge triggers, and latches.
//   - LogicNodes_Memory.cpp:  Industrial IEC 61131-3 timers and counters.
//   - LogicNodes_Math.cpp:    Float and complex arithmetic, trigonometry, and comparators.
//   - LogicNodes_Dsp.cpp:        Digital signal processing (DSP) filters, moving averages, and data processing.
//   - LogicNodes_Protection.cpp: Protection & control relays, power systems, and serial buses.
//   - LogicNodes_Visual.cpp:  Schematic CAD visual organization regions (RegionNode).
