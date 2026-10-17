#include "stdafx.h"
#include "LogicNodes.h"

// The implementation of LogicNodes is organized across modular domain compilation units:
//   - LogicNodes_Io.cpp:      Hardware I/O pins, registers, constants, and tags.
//   - LogicNodes_Logic.cpp:   Combinational logic gates, edge triggers, and latches.
//   - LogicNodes_Memory.cpp:  Industrial IEC 61131-3 timers and counters.
//   - LogicNodes_Math.cpp:    Float and complex arithmetic, trigonometry, and comparators.
//   - LogicNodes_DspProt.cpp: Protection relays, DSP filters, serial buses, and data processing.
//   - LogicNodes_Visual.cpp:  Schematic CAD visual organization regions (RegionNode).
