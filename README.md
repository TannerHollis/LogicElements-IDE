# LogicElements Studio (IDE)

LogicElements Studio is an open-source graphical IDE and programmable logic controller (PLC) engineering suite designed for embedded microcontrollers.

It enables engineers to visually design, simulate, compile, and upload deterministic logic circuits to resource-constrained microcontrollers (STM32, RP2040, Arduino, ESP32) without requiring JTAG/SWD programmers or firmware recompilation.

---

## Key features

- **Visual schematic canvas**: Infinite pan/zoom canvas supporting drag-and-drop logic gates, timers, counters, analog scaling, mathematical operators, and custom hardware peripheral blocks.
- **Digital signal processing & real-time filtering**: Built-in visual suite of lowpass, biquad IIR, moving average, slew rate limiters, deadbands, washout DC blocks, peak envelope followers, and true RMS energy calculators for sensor conditioning and power monitoring.
- **Unified canonical compiler**: 100% of circuit compilation is delegated directly to the canonical C++17 LogicElements engine (`le_compiler_static.lib`).
- **Multi-pass compiler optimizations**: Configurable optimization levels (`-O0`, `-O1`, `-O2`, `-Os`) that eliminate redundant instructions, fold hardware inversions, coalesce destination writes, and prune dead code.
- **Live hardware monitoring**: Real-time process image polling over UART serial, displaying live signal propagation, active wire colors, and register values directly on the schematic.
- **Target board management**: Enforces physical microcontroller limits (digital inputs, digital outputs, analog inputs, boolean coils, float registers, flash slot sizes) using self-describing `.leconfig` profiles.
- **Pin aliasing and debounce configuration**: Map physical addresses (such as `%I0` or `%Q0`) to symbolic industrial tags (such as `EMERGENCY_STOP` or `CONVEYOR_MOTOR`) with per-pin hardware debounce overrides.
- **Interactive serial terminal**: Built-in VT100-compatible terminal with XMODEM-CRC binary file transfer, ASCII hex pasting, variable forcing, and real-time process image inspection.
- **Multi-sheet projects**: Organize complex circuits into modular sheets connected via global off-page tag receivers and transmitters.
- **C embedded header export**: Export compiled circuits as self-contained static C arrays (`le_program.h`) for zero-overhead firmware compilation.

---

## Architectural overview

LogicElements Studio is built with **Qt 6 (C++17)** and follows a decoupled Model-View-Controller (MVC) architecture:

```
┌────────────────────────────────────────────────────────────────────────┐
│                          LOGICELEMENTS STUDIO                          │
│                                                                        │
│   Canvas UI (QGraphicsScene)         Panels & Windows                  │
│   ├── NodeGraphicsScene              ├── BoardPanel (Hardware Budgets) │
│   ├── NodeGraphicsView               ├── PropertiesPanel (Inspector)   │
│   ├── NodeBase / NodePin             ├── ConsolePanel (Build Logs)     │
│   └── NodeConnection (Wires)         └── Interactive Terminal (UART)   │
│                 │                                  │                   │
│                 ▼                                  ▼                   │
│   Project Domain Model               Hardware Communications           │
│   ├── ProjectModel                   └── BoardComms                    │
│   ├── NodeGraph (Multi-Sheet)            ├── Framed Binary Protocol    │
│   └── JsonSerializer (.lep)              ├── Process Image Poller      │
│                 │                        └── XMODEM / Hex Uploader     │
│                 │                                                      │
│                 ▼                                                      │
│   CircuitCompiler (Qt -> JSON Bridge)                                  │
│   └── CircuitCompiler::graphToJson()                                   │
└─────────────────┼──────────────────────────────────────────────────────┘
                  │
                  ▼ (Direct C API Call: le_compile_json_ex)
┌────────────────────────────────────────────────────────────────────────┐
│                   CANONICAL LOGICELEMENTS ENGINE                       │
│                    (le_compiler_static.lib)                            │
│                                                                        │
│   • Board Limit & Feature Validation                                   │
│   • Multi-Pass Optimizer (-O0, -O1, -O2, -Os)                          │
│   • Liveness Analysis & Scratchpad Register Allocator                  │
│   • .lebin Bytecode Generator (26B Header + IEEE 802.3 CRC32)          │
│   • Multi-Format Disassembly & C Header Exporter                       │
└────────────────────────────────────────────────────────────────────────┘
```

---

## Unified compiler integration

LogicElements Studio does **not** maintain an independent or duplicate compiler. All circuit compilation is routed through the single source of truth: `le_compiler_static.lib`.

### How compilation works

1. **Serialization (`graphToJson`)**: When you click **Compile** or **Upload**, `CircuitCompiler::graphToJson()` traverses all active canvas nodes and connections, converting the Qt visual graph into a canonical circuit JSON document (`elements` and `nets`).
2. **Board limits validation**: The compiler validates the circuit against the target board profile (`BoardProfile`), ensuring digital I/O counts, analog inputs, and memory footprints do not exceed physical microcontroller limits.
3. **Multi-pass optimization**: The canonical compiler executes the selected optimization level (`-O0`, `-O1`, `-O2`, `-Os`), pruning dead code and coalescing destination registers.
4. **Result generation**: The compiler returns a `CompileResult` struct containing:
   - Validated `.lebin` binary payload and CRC32 checksum.
   - Formatted human-readable disassembly text.
   - Embeddable C static header code.
   - Optimization metrics (`eliminatedInstructions`, `eliminatedRegisters`).
5. **UI reflection**: The IDE updates the **Disassembly dock**, logs optimization metrics to the **Console Panel**, and refreshes resource budget progress bars in the **Target Board Panel**.

---

## Configuring optimization levels

You can configure the compiler optimization level globally for each project:

1. Open **Project** $ightarrow$ **Project Settings...** from the main menu bar.
2. Under the **Target Board & Compilation** group, select your preferred optimization level from the **Optimization Level** dropdown:
   - **`-O2: Full Optimization (Default)`**: Enables all optimization passes (Inversion Folding, Constant Propagation, CSE, Direct Destination Coalescing, Dead Code Elimination). Recommended for production deployment.
   - **`-O1: Basic Optimization`**: Performs safe structural cleanups (Direct Destination Coalescing, Dead Code Elimination).
   - **`-O0: None (1:1 Schematic Debugging)`**: Emits instructions 1:1 matching visual canvas gates with zero coalescing. Recommended when stepping through intermediate wires during hardware diagnostics.
   - **`-Os: Optimize for Flash Size`**: Maximum bytecode compression targeting constrained flash slots.
3. Click **OK**. The chosen optimization level is persisted in the project file (`.lep`) and applied automatically on all subsequent builds and uploads.

> [!TIP]
> When compiling with `-O1`, `-O2`, or `-Os`, the **Console Panel** reports the exact number of instructions and registers eliminated by the optimizer:
> ```
> [Console] Compilation SUCCEEDED (-O2): 2 instructions, 42 bytes (.lebin), CRC32: 0x47B0E63D [Optimized: -1 instrs, -1 regs]
> ```

---

## Building from source

### Prerequisites

- **Operating System**: Windows 10 / 11 (x64)
- **Compiler Toolchain**: Microsoft Visual Studio 2022 (MSVC v143 toolset) with C++17 support
- **Qt Framework**: Qt 6.9.0 (MSVC 2022 64-bit) installed at `C:\Qt\6.9.0\msvc2022_64` (or configured via `QTDIR`)
- **Canonical Engine**: `LogicElements` repository cloned and built with CMake, producing `le_compiler_static.lib` at:
  `C:\Users\tanne\OneDrive\Documents\GitHub\LogicElements\build\Debug\le_compiler_static.lib`

### Building with Visual Studio 2022

1. Open `LogicElementsUI.sln` in Visual Studio 2022.
2. Select the **Debug** or **Release** configuration and **x64** platform.
3. Press **Build** $ightarrow$ **Build Solution** (`Ctrl+Shift+B`).

### Building via command line (MSBuild)

Run the following command in PowerShell:

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" LogicElementsUI.vcxproj /p:Configuration=Debug /p:Platform=x64
```

The output executable is generated at:
```
x64/Debug/LogicElementsUI.exe
```

---

## Automated self-test suite

LogicElements Studio includes an automated self-test and regression verification suite (`src/test/SelfTest.cpp`) with 725 test assertions across 20 categories.

To run the self-test suite in headless mode:

```powershell
Start-Process "x64\Release\LogicElementsUI.exe" -ArgumentList "--test" -Wait -NoNewWindow
```

The test runner executes all test modules and outputs detailed results to `selftest_results.txt`:

```
============================================================
 LogicElementsUI Self-Test & Automated Verification Suite
============================================================
  [PASS] BoardProfile default constructor sets valid defaults
  ...
=== Test 19: Canonical LogicElements Native Compiler JSON Interface ===
  [PASS] CircuitCompiler::compileJson (-O0) succeeded
  [PASS] compileJson (-O0) emitted exactly 2 instructions
  [PASS] CircuitCompiler::compileJson (-O2) succeeded
  [PASS] compileJson (-O2) emitted 1 coalesced instruction
  [PASS] compileJson (-O2) eliminated 1 redundant MOVE instruction
  [PASS] ProjectModel optLevel set to 1
  [PASS] Direct DIN->DOUT wire compiled to 1 instruction
=== Test 20: Digital Signal Processing (DSP) Filter Nodes and Compilation ===
  [PASS] LpfNode nodeType is LPF
  [PASS] BiquadNode default filterType is Lowpass
  [PASS] NodeFactory contains DSP node type: LPF
  [PASS] CircuitCompiler::compile succeeded for circuit containing DSP nodes
  [PASS] Disassembly contains LPF_1P instruction
  [PASS] Compilation fails when target board has dsp = false
  [PASS] Compilation fails when circuit DSP count exceeds board dspFilters limit
------------------------------------------------------------
 Test Summary: 725/725 passed (0 failed)
============================================================
```

---

## User workflow guide

### 1. Create a project and select a target board
1. Select **File** $ightarrow$ **New Project**.
2. Open **Project** $ightarrow$ **Project Settings...** and choose your target microcontroller profile (e.g. `STM32F401RE-Nucleo`, `RP2040-Pico`, or `Arduino Uno`).
3. Set your target optimization level (`-O2` recommended).

### 2. Place elements and wire connections
1. Locate the **Elements Palette** dock on the left.
2. Drag and drop digital inputs (`DIN`), outputs (`DOUT`), logic gates (`AND`, `OR`, `NOT`, `LATCH`), or math functions onto the canvas.
3. Click an output pin (on the right border of an element) and drag a wire to an input pin (on the left border of another element).

### 3. Assign addresses and symbolic aliases
1. Click any input or output node to select it.
2. In the **Properties Panel**, set the physical address (e.g. `%I0` or `%Q0`).
3. Assign a descriptive tag name or alias (e.g. `START_BUTTON` or `COOLING_PUMP`).

### 4. Compile and inspect bytecode
1. Click **Compile** on the main toolbar (or press `Ctrl+B`).
2. The **Disassembly dock** opens automatically, displaying the compiled opcode listing and memory allocation summary:
   ```
   ============================================================
    LOGICELEMENTS BINARY DISASSEMBLY (.lebin)
   ============================================================
   Magic:               0x4C454231 ('LEB1')
   Version:             1
   Flags:               0x0001 (Autostart: True)
   Instruction Count:   1
   I/O Allocation:      DIN:2  DOUT:1  BOOL:0  FLOAT:0
   Header CRC32:        0x47B0E63D
   Payload Integrity:   MATCH (OK)
   ------------------------------------------------------------
   INDEX   OPCODE         IN_A         IN_B         OUT         
   ------------------------------------------------------------
   [0000]  AND            DIN[0]       DIN[1]       DOUT[0]     
   ```

### 5. Connect and upload to hardware
1. Select your microcontroller's serial port (e.g. `COM3`) from the hardware toolbar dropdown.
2. Click **Connect**.
3. Click **Upload** (or press `Ctrl+U`). The IDE compiles the circuit, calculates the IEEE 802.3 CRC32, frames the binary payload into UART chunks, and streams it to the microcontroller's non-volatile slot storage.
4. Toggle **Live Monitoring** to observe live digital states and analog values updating directly on the schematic canvas.

---

## In-App Documentation & Engineering Guides

LogicElements Studio provides comprehensive built-in documentation accessible via `F1` or the **Help** menu:

- **[User Manual & Engineering Bible](docs/USER_MANUAL.md)**: Complete guide covering core philosophy, canvas navigation, 5 hands-on tutorials, variables, modules, and troubleshooting.
- **[DSP & Electrical Protection Guide](docs/DSP_AND_PROTECTION_GUIDE.md)**: Deep dive into ANSI 51/87/21 relays, FIR/IIR biquad filter design, RMS, and phasor estimation.
- **[Hierarchical Modules & Variables Guide](docs/MODULES_AND_VARIABLES_GUIDE.md)**: Guide to creating reusable subcircuits, custom ports, and scoped parameters.
- **[Complete Elements Reference](docs/ELEMENTS.md)**: Technical catalog of all 75+ compiled logic, math, DSP, and protection elements.
- **[Compiler & Bytecode Guide](docs/COMPILER_GUIDE.md)**: Deep technical specification of `.lebin` binary layout, VM opcodes, and optimization passes.
- **[Target Microcontroller Platforms](docs/PLATFORM_GUIDE.md)**: Supported boards (STM32, RP2040, ESP32, Arduino), pin mappings, and hardware timers.
- **[Board Profiles & Communications](docs/COMMUNICATIONS_BOARD_PROFILES.md)**: Serial Pulse Protocol, framed binary packets, and real-time telemetry.
- **[System Architecture](docs/ARCHITECTURE.md)**: Model-View-Controller architecture and developer extensibility guide.
