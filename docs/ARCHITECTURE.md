# Architecture

This document is the technical overview of LogicElements: the runtime engine,
the compiler pipeline, the `.lebin` binary format, the variable-arity block
mechanism, the zero-heap state workspace, the hardware abstraction layer, tooling,
and testing. It is written in the Google developer-documentation style: an
overview first, then reference detail.

---

## Overview

LogicElements is a two-sided system.

**Host / desktop side**
- A C++17 **compiler library** (`src/compiler`) that turns a circuit schematic
  (JSON) into `.lebin` bytecode, with a multi-pass optimizer, a liveness /
  register allocator, a disassembler, and a C ABI.
- **Tooling** (`tools/`) — Python ctypes SDK, board profiler, disassembler.

**Microcontroller side**
- A **zero-heap ANSI C runtime** (`src/runtime`) that loads the `.lebin` and
  sweeps a scan loop over the process image, driving hardware through a HAL.
- Stateful elements (timers, counters, PID, DSP filters, protection) get their
  state **baked into a preconfigured state image** that the loader copies
  into a static zero-heap workspace at load time — never `malloc` after boot.

```
Circuit JSON ── compiler ──► .lebin ── UART/upload ──► loader ──► VM ──► process image ──► HAL
                                                                 └─► zero-heap workspace (state image)
```

---

## Runtime engine

### Scan loop (`le_vm.c`)

`le_vm_step()` iterates the active instruction array (execute-in-place, no
copy) and calls `le_exec_instruction_ex()` for each. A `le_vm_t` holds:

| Field | Purpose |
| :--- | :--- |
| `image` | The statically allocated process image (registers + region bits). |
| `instructions` / `instruction_count` | Active `.lebin` program (flash/RAM). |
| `blocks` / `block_count` | Variable-arity block descriptors (flash/RAM). |
| `running` / `cycle_count` | Execution state and scan counter. |

### Instruction format (`le_types.h`)

Every instruction is **8 bytes**:

```c
typedef struct {
    uint8_t  opcode;    // e.g. LE_OP_ADD_F, LE_OP_TON, LE_OP_BLOCK
    uint8_t  modifier;  // flags / block instance index / function id
    uint16_t in_a;      // operand A address
    uint16_t in_b;      // operand B address (or block table index)
    uint16_t out;       // destination address
} le_instruction_t;
```

Most elements use exactly two data operands. Elements that need **more than
two** (MUX, phasor conversions, custom nodes) use `LE_OP_BLOCK` and a
**variable-arity block descriptor**.

### Process image (`le_process_image.c/.h`)

A fixed memory table of registers and per-region status bits:

| Region | Address mask | Contents |
| :--- | :--- | :--- |
| `0x0000` | DIN | Digital inputs `%I` (bit-packed) |
| `0x1000` | DOUT | Digital outputs `%Q` (bit-packed) |
| `0x2000`/`0x3000` | BOOL | Boolean coils `%M` |
| `0x4000`–`0x7000` | FLOAT | Float registers `%R` |
| `0x8000` | TIMER | Timer status bits |
| `0x9000` | COUNTER | Counter status bits |
| `0xA000` | INT | Integer registers |
| `0xB000` | AIN | Analog input channels |
| `0xC000` | CONST / LITERAL | `FALSE`, `TRUE`, `0.0f`, `1.0f` |

Accessors (`le_process_image_get_bool/float`, `set_bool/float`, and the
timer/counter/kind resolvers) are the single funnel through which handlers and
consumers read/write registers and workspace-backed state.
---

## Variable-arity block mechanism

The 8-byte instruction holds only two data operands. For elements with more
operands, the compiler emits **one `LE_OP_BLOCK` instruction** plus a compact
**descriptor** in a block table:

```c
typedef struct {
    uint8_t in_count;    // inputs
    uint8_t out_count;   // outputs
    uint8_t flags;
    uint8_t reserved;
    // followed in memory by (in_count + out_count) uint16 operand addresses:
    //   args[0..in_count)      inputs
    //   args[in_count..)       outputs
} le_block_desc_t;
```

The disassembler renders a block call with its operand list, e.g. a MUX:

```
[0000]  MUX          BLK[0]     fn:0x01   -> 3->1 [DIN[2] DIN[0] DIN[1] | DOUT[0]]
```

Built-in block functions live below `LE_FUNC_CUSTOM_BASE (0x80)`; custom node
function ids `>= 0x80` are dispatched to the board HAL `ext_call`:

| Func | Name | Signature |
| :--- | :--- | :--- |
| `0x01` | `LE_FUNC_MUX_SELECT` | `[sel, in0, in1] -> [out]` |
| `0x02` | `LE_FUNC_RECT2POLAR` | `[real, imag] -> [mag, angle]` |
| `0x03` | `LE_FUNC_POLAR2RECT` | `[mag, angle] -> [real, imag]` |
| `0x04` | `LE_FUNC_PHASOR_SHIFT` | `[real, imag, delta] -> [real', imag']` |
| `0x05` | `LE_FUNC_PHASOR_1P` | `[sample, sync_cplx] -> [cplx]` |
| `0x10` | `LE_FUNC_PHASOR_3P` | `[a, b, c, sync_cplx, freq_hz] -> [pa, pb, pc]` |
| `0x11` | `LE_FUNC_FREQ_EST` | `[sample] -> [freq_hz, valid]` |
| `0x06` | `LE_FUNC_COMPLEX2POLAR` | `[cplx] -> [mag, angle]` |
| `0x07` | `LE_FUNC_COMPLEX2RECT` | `[cplx] -> [real, imag]` |
| `0x0B` | `LE_FUNC_RECT2COMPLEX` | `[real, imag] -> [cplx]` |
| `0x0C` | `LE_FUNC_POLAR2COMPLEX` | `[mag, angle] -> [cplx]` |
| `0x0D` | `LE_FUNC_CLAMP_F` | `[value, min, max] -> [out]` |
| `0x0E` | `LE_FUNC_PHASE_COMP` | `[c_a, c_b, c_c] -> [c_a', c_b', c_c']` (87T) |

---

## Zero-heap unified RAM workspace (`src/runtime/src/le_rt.c`, `le_process_image.c`)

The runtime draws **all runtime state from one board-tunable RAM pool**
(`LE_RAM_WORKSPACE_BYTES`, a fixed static buffer inside `le_vm_t`). At load the
loader carves it into two contiguous slices:

1. **Register arena** (front) — the packed process-image registers only, sized
   from the `.lebin`'s declared register counts: a contiguous bit bucket (DIN
   bits, then DOUT, then BOOL), followed by 4-byte-aligned float, int, complex,
   and analog buckets. A 8-coil / 1-float program therefore uses a handful of
   bytes, not fixed per-type arrays.
2. **State workspace** (back) — `le_rt_workspace()`, a slice the loader fills by
   memcpy'ing a **preconfigured state image** carried in the `.lebin`. The
   compiler bakes every stateful block (defaults + all circuit properties) as
   concrete bytes; the loader just copies it and records each kind group's byte
   offset.

Register accessors (`le_process_image_get/set_*`) compute offsets into the
arena from the bound counts; stateful handlers resolve blocks via
`le_rt_state(kind, idx)`.

| Term | Meaning |
| :--- | :--- |
| `le_process_image_bind` / `le_process_image_regs_len` | Pack/locate the register arena from header counts. |
| `le_rt_bind(base, len)` / `le_rt_workspace_bytes()` | The RAM slice reserved for state after the register arena. |
| `le_rt_set_kind_base(kind, off)` / `le_rt_kind_base(kind)` | Byte offset of a kind group within the image. |
| `le_rt_state(kind, idx)` | Resolves block `idx` of `kind` to `workspace + base + idx * sizeof`. |
| `le_process_image_kind_state(kind, idx)` | Lookup used by handlers (delegates to `le_rt_state`). |

At boot the loader:

1. Computes the register arena size from the header counts and binds the process
   image to the FRONT of the pool.
2. Reads the **state-directive table** (`{ kind, count, size }`), then `memcpy`'s
   the **state image** into the remaining slice and records each kind group's
   byte offset from the directives. No allocation and no config pass.

During a scan, each stateful handler resolves its block via `le_rt_state(kind, idx)`.
"Does it fit?" is checked at load (`register arena + state image ≤
LE_RAM_WORKSPACE_BYTES`), not by any per-type element cap.

**Why:** RAM proportional to use rather than per-type maxima; one shared budget
across registers *and* state blocks (a register-heavy program leaves less room
for state and vice versa); still *zero heap* at runtime.

---

## Loader & storage (`le_loader.c`, `le_storage.c`)

`le_loader_validate()` checks the `LEB2` (v13 chunked container) magic, version, resource bounds, all
table sizes, and the IEEE 802.3 **CRC32** over the whole payload.
`le_loader_load()` zero-copy-binds instructions, block descriptors, state
slices, and config, then autostarts if flagged.

`le_storage` manages **multi-slot** flash/EEPROM partitions and slot
activation, so several independent programs can be stored and switched live.
---

## Compiler (`src/compiler`)

### Pipeline (`le_compiler_core.cpp`)

```
circuit.json + board.json
  1. Parse & validate elements/nets, map %I/%Q/%M/%R pins & aliases
  2. Build net graph & tags
  3. Optimizer (fixed-point passes: constant folding, inversion folding,
     CSE, direct-destination coalescing, dead-code elimination)
  4. Instruction generation (emits an instruction per element,
     LE_OP_BLOCK + descriptors for variable-arity, state-directives +
     a preconfigured state image for stateful elements)
  5. Pack payload (instructions + block table + state table + state image),
     header, CRC32
```

Optimization levels (`-O0`..`-Os`) are set through `le_compiler_options_t`;
`-O0` keeps the 1:1 schematic-to-bytecode mapping that the per-element assembly
tests lock in.

### Public API (`include/le_compiler.h`)

- `le_compile_json_ex(circuit, board, options, result)`
- `le_disassemble_bin(bin, ...)` → disassembly text
- `le_export_c_header(bin, name)` → embedded C byte-array header

---

## Hardware abstraction layer (`src/runtime/include/le_hal.h`)

`le_hal_t` is a function-pointer table (`g_le_hal`):

| Domain | Callbacks |
| :--- | :--- |
| Lifecycle | `init`, `shutdown`, `get_platform_name` |
| GPIO | `gpio_read`, `gpio_write` |
| Analog | `adc_read`, `adc_read_raw`, `dac_write` |
| Time | `get_time_ms`, `get_time_us` |
| UART | `uart_available`, `uart_read`, `uart_write` |
| Storage | `storage_read`, `storage_write` |
| Bus (optional) | `i2c_*`, `spi_transfer` |
| Custom nodes | `ext_call(func_id, args, in_count, out_count, img)`, `get_custom_nodes_json` |

See [PLATFORM_GUIDE.md](PLATFORM_GUIDE.md) for porting.

---

## Tooling

- `tools/compiler/le_compiler.py` — ctypes compiler SDK (plus `le_board.py`,
  `le_disasm.py`).
- `tools/sim/main.c` — simulator runner / interactive CLI.
- `le_compile` — standalone compiler CLI.

---

## Testing

The repository ships three automated suites (see root `CMakeLists.txt`):

| Suite | Coverage |
| :--- | :--- |
| `test_c_runtime` | Process image, opcodes, timers/counters, DSP, protection, loader/storage, comms, serial bus, blocks, phasors, workspace. |
| `test_compiler` | Compilation, optimizer passes, multi-output selection, state-image binding, workspace-backed timer execution. |
| `test_element_assembly` | One fixture per element -> compile + parse disassembly for the exact opcode (see [ElementFixtures.md](ElementFixtures.md)). |

---

## Desktop CAD Architecture (`LogicElementsUI`)

`LogicElementsUI` provides the graphical CAD canvas, schematic editor, and embedded hardware workbench for the LogicElements platform. To ensure maintainability, rapid compilation, and clear separation of concerns, the primary window implementation is modularized across six focused translation units:

```
LogicElementsUI (QMainWindow)
├── LogicElementsUI.cpp           (Core lifecycle, project I/O, undo/redo snapshots, view & grid)
├── LogicElementsUI_Setup.cpp     (Actions, main/hardware toolbars, dock widgets, status bar, signal wiring)
├── LogicElementsUI_Hardware.cpp  (Circuit compilation, firmware upload, live telemetry, SIL simulation, comms)
├── LogicElementsUI_Modules.cpp   (Subcircuit extraction, module instances & editor tabs, overlays, region nodes)
├── LogicElementsUI_Nodes.cpp     (Canvas node placement, hardware I/O address allocation, pin alias sync, custom nodes)
└── LogicElementsUI_Views.cpp     (View enumeration, circuit usage sync, grid style, zoom/pan/align, HW acceleration, overlay modes)
```

### Modular Compilation Units

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`LogicElementsUI.cpp`** | Project file I/O (`.leproj`), autosave timer, undo/redo history snapshots, zoom/fit/grid display settings, theme switching, dialog invocation. | `newProject`, `openProject`, `saveProject`, `captureProjectSnapshot`, `restoreProjectSnapshot`, `undo`, `redo`, `setGridStyle` |
| **`LogicElementsUI_Setup.cpp`** | Window initialization, standard and hardware toolbars, status bar widgets, core Qt signal/slot connection matrix, and orchestration of `MenuActionManager` and `DockLayoutManager`. | `setupToolBar`, `setupHardwareToolBar`, `setupDockWidgets`, `setupStatusBar`, `setupConnections` |
| **`LogicElementsUI_Hardware.cpp`** | Invocation of `CircuitCompiler`, UART firmware flashing (`BoardComms` / `le.exe`), hardware toolbar slots, live process-image telemetry polling, SIL simulation. | `compileCircuit`, `uploadCircuit`, `onConnectClicked`, `onQueryBoardClicked`, `onToggleLiveMonitoring`, `runSilSimulation`, `onProcessImageUpdated` |
| **`LogicElementsUI_Modules.cpp`** | Modular subcircuit extraction, module instance placement, module definition dialogs, multi-tab module editor sessions, edit mode visual overlays. | `createModuleInstance`, `openModuleEditor`, `closeModuleTab`, `onTabBarContextMenu`, `updateModuleEditorOverlay`, `createModuleFromSelection` |
| **`LogicElementsUI_Nodes.cpp`** | Interactive node instantiation on canvas, automatic hardware I/O address assignment (`%I`, `%Q`, `AIN`, `AOUT`, `%M`, `%R`, `%W`, timers), alias synchronization, custom node discovery. | `createNodeAtPosition`, `syncCustomNodesFromProfile`, `synchronizeAllNodeAliases`, `importCustomNodes`, `exportCustomNodes` |

---

### Controller Subsystem Architecture (`src/controllers`)

To eliminate bloated monolithic files and keep high-level window logic isolated from subsystem implementation details, `LogicElementsUI` delegates specific functional responsibilities to domain controllers:

```
src/controllers/
├── MenuActionManager.cpp         (Action creation, keyboard shortcuts, status tips, QMenuBar generation)
├── ToolBarManager.cpp            (Main and hardware toolbar construction, status bar, and run-state sync)
├── DockLayoutManager.cpp         (Dock panel positions, tabbed layout presets, visibility toggles, geometry state)
├── CompilationController.cpp     (Circuit compilation pipeline orchestration, diagnostics logging)
├── HardwareController.cpp        (Serial port enumeration, board handshake, firmware upload, timing queries)
├── ProjectManager.cpp            (Project file serialization, recent files list, template loading, autosave)
├── ExportController.cpp          (Circuit schematic export to PDF, SVG, C headers, and bytecode artifacts)
├── SheetController.cpp           (Multi-sheet schematic tab management, canvas switching, and tab duplication)
├── HelpController.cpp            (User manuals, technical reference dialogs, online help links)
├── CanvasActionController.cpp    (Node cut/copy/paste, alignment, auto-spacing, zoom/fit navigation)
├── ProjectUndoController.cpp     (Snapshot-based undo/redo history management and state restoration)
├── OverlayModeController.cpp     (Sequence of Events (SER) and Event Recorder canvas visual overlays)
└── ModuleWorkspaceController.cpp (Subcircuit module hierarchy editing sessions and breadcrumbs)
```

| Controller | Primary Responsibilities |
| :--- | :--- |
| **`MenuActionManager`** | Encapsulates all `QAction` instances, keyboard shortcuts, status tips, and the hierarchical population of File, Edit, View, Microcontroller, and Help menus. |
| **`ToolBarManager`** | Coordinates construction of the primary CAD toolbar, specialized microcontroller hardware toolbar, target device selectors, baud rate controls, execution status indicators, and status bar message dispatch. |
| **`DockLayoutManager`** | Manages dock panel registration, tabbed dock configurations, panel toggle actions, and dock layout persistence across sessions. |
| **`CompilationController`** | Bridges UI actions with `CircuitCompiler`, handling pre-compilation validation, compilation logging, and bytecode caching. |
| **`HardwareController`** | Coordinates UART comms, MCU status polling, live timing telemetry reports, and SIL execution. |
| **`ProjectManager`** | Coordinates project creation, opening, saving, autosaving, and recent project history. |
| **`ExportController`** | Handles vector graphics generation (SVG/PDF), C header generation, and raw `.lebin` export. |
| **`SheetController`** | Manages multi-sheet schematic workflows, active sheet tabs, inter-sheet references, and canvas duplication via `SceneGraphBinder`. |
| **`HelpController`** | Manages opening local PDF manuals, element docs dialogs, and web documentation. |
| **`CanvasActionController`** | Manages clipboard, node selection transforms, alignment tools, and canvas navigation. |
| **`ProjectUndoController`** | Maintains the undo/redo stack using lightweight project snapshots. |
| **`OverlayModeController`** | Controls real-time waveform and event overlays projected directly onto schematic wires. |
| **`ModuleWorkspaceController`** | Manages encapsulated hierarchical subcircuit editor tabs and breadcrumb navigation. |

---

### Properties Inspector Architecture (`PropertiesPanel`)

The `PropertiesPanel` dock widget provides real-time property inspection, parameter editing, and dynamic hardware binding across all node categories. To maintain low compilation latency and cohesive component design, its implementation is partitioned across six translation units:

```
PropertiesPanel (QWidget)
├── PropertiesPanel.cpp            (Core table widget, header layout, cell change dispatch, live signaling)
├── PropertiesPanel_Builders.cpp   (Property builder dispatch catalog across all 78 element types, generic fallback, pin summary)
├── PropertiesPanel_Hardware.cpp   (Hardware I/O pins, digital/analog channels, registers, tags, constants)
├── PropertiesPanel_Control.cpp    (Timers, counters, arithmetic, logic gates, latches, scale, clamp, bus, vars, code block)
├── PropertiesPanel_Dsp.cpp        (DSP filters, LPF/Biquad plots, interactive FIR windowed designer, moving averages, LUT 1D)
└── PropertiesPanel_Protection.cpp (SER/Event recorder, PID, Overcurrent 51, Diff 87, Dist 21, Phasors, FreqEst, PhaseComp)
```

| Module | Primary Responsibilities | Handled Elements & Key Methods |
| :--- | :--- | :--- |
| **`PropertiesPanel.cpp`** | Panel lifecycle, compact header widget, dynamic property cell change dispatcher, and property mutation signaling. | `setupUI`, `rebuildPanel`, `updateProperties`, `clearProperties`, `onCellChanged`, `notifyNodeChanged` |
| **`PropertiesPanel_Builders.cpp`** | Dispatch mapping for all 78 element types, generic property fallback table generator, and input/output pin connection summary. | `initializePropertyBuilders`, `populateGenericProperties`, `populatePinSummary` |
| **`PropertiesPanel_Hardware.cpp`** | Physical I/O and register configurations, address mapping, invert flags, debounce, scaling/calibration ranges, retentive flags. | `populateTagProperties`, `populatePortInputProperties`, `populatePortOutputProperties`, `populateDigitalInputProperties`, `populateDigitalOutputProperties`, `populateAnalogInputProperties`, `populateAnalogOutputProperties`, `populateBoolRegisterProperties`, `populateIntRegisterProperties`, `populateFloatRegisterProperties`, `populateComplexRegisterProperties`, `populateConstantProperties` |
| **`PropertiesPanel_Control.cpp`** | Discrete and arithmetic logic controls, preset times, accumulator limits, scale/clamp boundaries, bus peripheral definitions, variable scoping, and custom node/code block editors. | `populateTimerProperties`, `populateCounterProperties`, `populateScaleProperties`, `populateClampProperties`, `populateComparatorProperties`, `populateArithmeticProperties`, `populateLogicGateProperties`, `populateLatchTriggerProperties`, `populateI2CProperties`, `populateSpiProperties`, `populateVariableProperties`, `populateModuleProperties`, `populateCustomNodeProperties`, `populateCodeBlockProperties` |
| **`PropertiesPanel_Dsp.cpp`** | Digital Signal Processing (DSP) filter inspections, frequency response plots, FIR coefficient design, and time-series data hold/limiters. | `populateDspProperties` (LPF, BIQUAD, FIR, MOVING_AVG, RATE_LIMITER, DEADBAND, WASHOUT, PEAK_DETECTOR, RMS, MEDIAN_FILTER, DERIVATIVE, ZERO_CROSSING, LUT_1D, TOTALIZER, MIN_MAX_HOLD) |
| **`PropertiesPanel_Protection.cpp`** | Sequence of Events Recording (SER), high-speed transient oscillography levels, protective relays, and power system estimation. | `populateSerAndEventRecorderProperties`, `populatePidProperties`, `populateOvercurrentProperties`, `populateDiff87Properties`, `populateDist21Properties`, `populatePhasorProperties`, `populateFreqEstProperties`, `populatePhaseCompProperties` |
| **`BoundPropertyEditor.cpp`** | Standalone editor widget for binding CAD node parameters to scoped variables (`@VAR_NAME`), managing chain-link icons, variable suggestion menus, and inline creation dialogs. | `create`, `setupUI`, `getLinkVariableIcon` |

---

### Circuit Compiler Architecture (`CircuitCompiler`)

`CircuitCompiler` bridges the visual CAD schematic graph into the target-independent `.lebin` bytecode container. The compiler subsystem separates schematic graph serialization, hierarchical module elaboration, and core bytecode compilation into dedicated compilation units:

```
CircuitCompiler
├── CircuitCompiler_GraphToJson.cpp   (AST graph traversal, pin/net resolution, alias validation, circuit JSON formulation)
├── CircuitCompiler_Elaboration.cpp (Hierarchical module expansion, subcircuit cloning, port substitution, variable scoping)
└── CircuitCompiler.cpp               (C compiler API bridge, options validation, disassembly, CRC32, Ed25519)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`CircuitCompiler_GraphToJson.cpp`** | Traverses graphical canvas nodes and connections, resolves pin data types and hardware addresses, maps variable and tag references, configures SER and oscillography buffers, and serializes the complete circuit into standardized LogicElements JSON. | `graphToJson` |
| **`CircuitCompiler_Elaboration.cpp`** | Orchestrates hierarchical module elaboration, recursive subcircuit expansion, port bridging, variable scope resolution, parameter overrides, and scoped pin/node alias collision validation. | `elaborateModules`, `validateScopeAliases` |
| **`CircuitCompiler.cpp`** | Orchestrates compilation workflows, interfaces with native `le_compiler` (`le_compile_json_ex`), generates interactive disassembly listings, validates CRC32 checksums, and signs bytecode using Ed25519 cryptography. | `compile`, `compileJson`, `disassemble`, `generateEd25519Keypair`, `computeCrc32` |

---

### Node Graphics Architecture (`NodeBase`)

To maintain clean separation between scene-graph geometry, interactive context menus, variable bindings, and bytecode/circuit lowering, `NodeBase` is partitioned across five focused compilation units:

```
src/nodes/
├── NodeBase.cpp               (Core QGraphicsItem lifecycle, layout, pin alignment, bounding rect, hover & drag)
├── NodeBase_Properties.cpp    (Variable property bindings (@VAR), SER trigger, Event Recorder levels, gate arity & op switching)
├── NodeBase_Paint.cpp         (Vector watermark rendering, theme surfaces, drop shadows, SER & Event Recorder badges)
├── NodeBase_ContextMenu.cpp   (Interactive context menus, multi-selection alignment & distribution, dynamic gate/port conversions)
└── NodeBase_Serialization.cpp (Standardized circuit JSON serialization across default element types and custom nodes)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`NodeBase.cpp`** | Core `QGraphicsItem` representation, geometry management, pin positioning, visual state updating, bounding rects, and mouse drag/hover events. | `setupNode`, `layoutPins`, `boundingRect`, `mousePressEvent`, `mouseMoveEvent`, `mouseReleaseEvent` |
| **`NodeBase_Properties.cpp`** | Scoped variable property bindings (`@VAR`), Sequence of Events (SER) triggers, multi-level Event Recorder bitmask telemetry, dynamic gate input arity, and arithmetic operator polymorphism. | `setProperty`, `getProperty`, `setPropertyVariable`, `clearPropertyVariable`, `isSerEnabled`, `serTrigger`, `eventRecLevelsMask`, `switchOperation`, `setGateInputCount`, `setArithmeticDataType` |
| **`NodeBase_Paint.cpp`** | Theme-aware vector watermarks for all gates/relays/math blocks, drop shadows, SER badge overlays, and Event Recorder monitoring badges. | `paint`, `drawElementWatermark` |
| **`NodeBase_ContextMenu.cpp`** | Context menu event handling, multi-item CAD alignment and distribution actions, dynamic gate input counting, logic gate / math operator conversions, tag jumping, and SER/Event Recorder monitoring toggles. | `contextMenuEvent` |
| **`NodeBase_Serialization.cpp`** | Standardized circuit JSON serialization across all native element types (`DIGITALINPUT`, `DIGITALOUTPUT`, registers, timers, counters, math, DSP/relays, custom nodes). | `serializeToJson` |

---
### Element Node Hierarchy (`LogicNodes`)

To maintain clean separation of concerns and fast parallel compilation across dozens of graphical elements, `LogicNodes` is partitioned into domain-specific compilation units matching the `NodeFactory` category registration:

```
src/elements/
├── LogicNodes.cpp           (Architectural index and header inclusion unit)
├── LogicNodes_Io.cpp        (Physical I/O pins, registers %I/%Q/%B/%R/%W/%C, constants)
├── LogicNodes_Tags.cpp      (Project-wide variable tags, publisher/subscriber cross-sheet sync, direction toggling)
├── LogicNodes_Logic.cpp     (Combinational gates AND/OR/XOR/NOT, MUX, R_TRIG/F_TRIG, latches)
├── LogicNodes_Memory.cpp    (IEC 61131-3 timers TON/TOF/TP and counters CTU/CTD/CTUD)
├── LogicNodes_Math.cpp      (Arithmetic ADD/SUB/MUL/DIV, trigonometry, comparators, CLAMP, SCALE, phasor conversions)
├── LogicNodes_Dsp.cpp       (Digital signal processing filters, windowed FIR designer, moving averages, LUT 1D, totalizer)
├── LogicNodes_Protection.cpp (Protection relays 51/87/21, phasors, frequency estimation, symmetric components, I2C/SPI buses)
└── LogicNodes_Visual.cpp    (CAD visual organization and commentary region nodes)
```

| Module | Node Classes | Key Responsibilities |
| :--- | :--- | :--- |
| **`LogicNodes_Io.cpp`** | `InputPinNode`, `OutputPinNode`, `DigitalInputNode`, `DigitalOutputNode`, `AnalogInputNode`, `AnalogOutputNode` | Direct interface to physical microcontroller pins, ADC analog inputs, and DAC scaled outputs. |
| **`LogicNodes_Registers.cpp`** | `BoolRegisterNode`, `IntRegisterNode`, `FloatRegisterNode`, `ComplexRegisterNode` | Internal microcontroller process image memory registers (%M, %R, %N, %C), aliasing, and initial states. |
| **`LogicNodes_Constant.cpp`** | `ConstantNode` | Polymorphic numeric/boolean constants (Boolean, Integer, Float, Complex), variable binding (`@VAR`), and inline canvas editing. |
| **`LogicNodes_Tags.cpp`** | `TagNode`, `BoolTagNode`, `FloatTagNode`, `IntTagNode`, `ComplexTagNode` | Project-wide cross-sheet signal routing, publisher/subscriber name synchronization, and direction toggles. |
| **`LogicNodes_Logic.cpp`** | `AndNode`, `OrNode`, `NotNode`, `XorNode`, `NandNode`, `NorNode`, `XnorNode`, `MuxNode`, `RTrigNode`, `FTrigNode`, `EventRecTriggerNode`, `LatchNode` | Combinational logic gates, multiplexers, rising/falling edge detection triggers, and SR/RS latch bistables. |
| **`LogicNodes_Memory.cpp`** | `TonNode`, `TofNode`, `TpNode`, `CtuNode`, `CtdNode`, `CtudNode` | Standard IEC 61131-3 on-delay, off-delay, pulse timers, and up/down event counters with retentive states. |
| **`LogicNodes_Math.cpp`** | `AddNode`, `SubNode`, `MulNode`, `DivNode`, `CAddNode`, `CSubNode`, `CMulNode`, `CDivNode`, `SinNode`, `CosNode`, `TanNode`, `SqrtNode`, `AbsNode`, `CmpEqNode`, `CmpGtNode`, `CmpLtNode`, `ClampNode`, `ScaleNode`, `Rect2PolarNode`, `Polar2RectNode`, `PhasorShiftNode`, `Complex2PolarNode`, `Complex2RectNode`, `Rect2ComplexNode`, `Polar2ComplexNode` | Scalar float and complex arithmetic, trigonometry, boundary clamping, linear calibration scaling, and phasor coordinate transformations. |
| **`LogicNodes_Dsp.cpp`** | `LpfNode`, `BiquadNode`, `FirFilterNode`, `MovingAvgNode`, `DataHoldNode`, `RateLimiterNode`, `DeadbandNode`, `WashoutNode`, `PeakDetectorNode`, `RmsNode`, `MedianFilterNode`, `DerivativeNode`, `ZeroCrossingNode`, `Lut1DNode`, `TotalizerNode`, `MinMaxHoldNode` | Digital filters (IIR/FIR), moving averages, rate limiters, deadband, totalizer accumulation, and 1D look-up tables. |
| **`LogicNodes_Protection.cpp`** | `PidNode`, `Overcurrent51Node`, `Diff87Node`, `Dist21Node`, `Phasor1PNode`, `Phasor3PNode`, `FreqEstNode`, `SymCompNode`, `PhaseCompNode`, `I2cMasterNode`, `SpiMasterNode` | Protective relay logic, closed-loop PID control, sequence components, phasor extraction, frequency estimation, and serial bus communications. |
| **`LogicNodes_Visual.cpp`** | `RegionNode` | Resizable colored canvas grouping boxes for visual organization and documentation of sub-circuits. |

---

### Embedded HDL Code Editor Architecture (`CodeBlockTextEdit` & `CodeBlockEditorDialog`)

To support high-performance embedded C / HDL algorithm authoring without UI bloat, the code editor subsystem separates the core syntax-highlighted code editor widget from the modal dialog orchestration:

```
src/dialogs/
├── CodeBlockTextEdit.h / .cpp       (Standalone syntax-highlighted editor with line-number gutter and smart indentation)
└── CodeBlockEditorDialog.h / .cpp   (Modal dialog with I/O port tables, project scope integration, live syntax checker)
```

| Component | Primary Responsibilities | Key Features |
| :--- | :--- | :--- |
| **`CodeBlockHighlighter`** | Syntax highlighting for embedded C and logic expressions. | Keywords (`reg`, `wire`, `float`, `complex`), operators, numeric constants, phasor member access (`.real`, `.imag`, `.ang`), and scoped project variables. |
| **`CodeBlockTextEdit`** | Lightweight code editing surface with line numbering and CAD typography. | Dynamic gutter width scaling, auto-indentation on `{`, delimiter auto-closing (`()`, `[]`, `{}`), type-through, matched backspace, and theme styling. |
| **`CodeBlockEditorDialog`** | Container modal dialog for node configuration. | Dynamic input/output port tables, live preview, syntax validation via `le_compiler`, template snippet insertion, and documentation launcher. |

---

### Target Hardware Board Profiles (`BoardProfile`)

The target hardware configuration defines microcontroller architecture, clock frequency, cycle execution timing, pin mappings, and memory budgets:

- **`src/boards/BoardProfile.cpp`**: Board profile validation, runtime capability querying, timing calculations, and peripheral discovery.
- **`src/boards/BoardProfile_Serialization.cpp`**: JSON and `.leconfig` file serialization/deserialization (`loadFromJson`, `toJson`, `loadFromFile`, `saveToFile`).
- **`src/boards/DefaultBoardProfiles.cpp`**: Built-in target catalog (`builtinProfiles()`) containing calibrated hardware definitions for:
  - `STM32F401RE-Nucleo` (ARM Cortex-M4 @ 84 MHz)
  - `STM32F746G-DISCO` (ARM Cortex-M7 @ 216 MHz)
  - `RP2040-Pico` (Dual Cortex-M0+ @ 133 MHz)
  - `RP2350-Pico2-W` (Dual Cortex-M33 @ 150 MHz with Wi-Fi)
  - `Arduino-Uno-ATmega328P` (AVR 8-bit @ 16 MHz)
  - `Desktop-Simulator-HAL` (Host x86/x64 emulation)
  - `RPi_Zero_W_BareMetal` (ARM1176JZF-S @ 1 GHz bare-metal runtime)

---

### Help & Documentation Catalog Architecture (`HelpManager`)

`HelpManager` provides high-density HTML tooltips, technical element documentation dialogs (`ElementDocDialog`), and GitHub-flavored markdown rendering for user guides. To eliminate monolithic data files while aligning with the domain categories established across `NodeFactory` and `LogicNodes`, the element reference specifications are modularized across five domain catalog units:

```
src/utils/
├── HelpManager.h            (Central catalog queries, markdown parsing, and HTML generator)
├── HelpManager.cpp          (Singleton lifecycle, markdown-to-rich-HTML, and dialog launchers)
├── HelpCatalog_DspProt.cpp  (Protection & control relays 51/87/21, DSP filters, PID, phasors, frequency estimation)
├── HelpCatalog_Logic.cpp    (Combinational gates AND/OR/XOR/NOT/NAND/NOR, MUX, latches, edge triggers)
├── HelpCatalog_Memory.cpp   (IEC 61131-3 timers TON/TOF/TP and event counters CTU/CTD/CTUD)
├── HelpCatalog_Math.cpp     (Arithmetic, trigonometry, comparators, scale, clamp, complex coordinate conversions, FMA/FMS)
└── HelpCatalog_Io.cpp       (Microcontroller GPIO %I/%Q, ADC/DAC, memory coils/registers %M/%R/%N/%C, tags, I2C/SPI, code blocks)
```

| Catalog Unit | Method | Domain Elements Documented |
| :--- | :--- | :--- |
| **`HelpCatalog_DspProt.cpp`** | `initializeCatalogDspProt()` | `OVERCURRENT_51`, `PID`, `DIFF_87`, `DIST_21`, `PHASOR_1P`, `PHASOR_3P`, `FREQ_EST`, `SYM_COMP`, `PHASE_COMP`, `LPF`, `BIQUAD`, `FIR_FILTER`, `MOVING_AVG`, `RATE_LIMITER`, `RMS`, `DEADBAND`, `PHASOR_SHIFT`, `WASHOUT`, `DERIVATIVE`, `PEAK_DETECTOR`, `MEDIAN_FILTER`, `ZERO_CROSSING`, `LUT_1D`, `TOTALIZER`, `MIN_MAX_HOLD` |
| **`HelpCatalog_Logic.cpp`** | `initializeCatalogLogic()` | `AND`, `OR`, `NOT`, `XOR`, `NAND`, `NOR`, `MUX`, `RTRIG`, `FTRIG`, `Latch` |
| **`HelpCatalog_Memory.cpp`** | `initializeCatalogMemory()` | `TON`, `TOF`, `TP`, `CTU`, `CTD`, `CTUD` |
| **`HelpCatalog_Math.cpp`** | `initializeCatalogMath()` | `ADD`, `SUB`, `MUL`, `DIV`, `SCALE`, `CLAMP`, `CMP_GT`, `CMP_LT`, `CMP_EQ`, `NEG`, `ABS`, `MIN`, `MAX`, `CMP_GE`, `CMP_LE`, `CMP_NE`, `CADD`, `CSUB`, `CMUL`, `CDIV`, `COMPLEX2POLAR`, `COMPLEX2RECT`, `RECT2COMPLEX`, `POLAR2COMPLEX`, `RECT2POLAR`, `POLAR2RECT`, `SQRT`, `POW`, `EXP`, `LOG`, `LOG10`, `SIN`, `COS`, `TAN`, `ASIN`, `ACOS`, `ATAN`, `ATAN2`, `FMA`, `FMS` |
| **`HelpCatalog_Io.cpp`** | `initializeCatalogIo()` | `DigitalInput`, `DigitalOutput`, `AnalogInput`, `AnalogOutput`, `BoolRegister`, `FloatRegister`, `Constant`, `I2C`, `SPI`, `BoolTag`, `IntTag`, `FloatTag`, `ComplexTag`, `Tag`, `IntRegister`, `ComplexRegister`, `CODE_BLOCK` |

---

### Variable System & Spreadsheet Architecture (`VariablePanel`)

`VariablePanel` provides full CRUD management, live spreadsheet editing, and batch file interchange for project- and module-scoped PLC variables. Its implementation is partitioned across three focused units:

```
VariablePanel (QWidget)
├── VariablePanel.cpp              (Filter bar, scope combo navigation, add/edit/delete CRUD actions, status indicators)
├── VariablePanel_ImportExport.cpp (TSV spreadsheet, CSV spreadsheet, and .variables.json batch interchange dialogs)
└── VariableTableWidget.cpp        (High-density QTableWidget, Excel-style TSV clipboard copy/paste, keyboard navigation)
```

---

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`VariablePanel.cpp`** | Spreadsheet panel lifecycle, context filtering (`activeCircuit`, `activeModuleId`), CRUD operations, search filtering, and cell change propagation. | `setupUI`, `populateTable`, `setActiveContext`, `refreshVariables`, `onAddVariable`, `onDeleteVariable` |
| **`VariablePanel_ImportExport.cpp`** | File format negotiation, batch importing and exporting for TSV, CSV, and `.variables.json` variable definitions with automatic UUID generation. | `onImportVariables`, `onExportVariables` |
| **`VariableTableWidget.cpp`** | High-density Excel-like table widget, keyboard navigation, copy/paste TSV serialization, cell editing triggers. | `keyPressEvent`, `copySelection`, `pasteClipboard` |

---

### Target Board Management & Telemetry Architecture (`BoardPanel`)

`BoardPanel` displays target hardware configuration, pin mapping summaries, and real-time execution timing budgets. Visual telemetry gauges and metric computations are modularized into dedicated units:

```
BoardPanel (QWidget)
├── BoardPanel.cpp           (Board selector, profile inspector, hardware capabilities, pin maps, discovery banner)
├── BoardPanel_Telemetry.cpp (Resource budget meters, RAM workspace telemetry, timing analysis, Ed25519 signature, NVRAM wear)
└── BudgetProgressBar.cpp   (Custom-painted CAD budget gauge, three-zone RAM telemetry, drop-shadow typography)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`BoardPanel.cpp`** | Target hardware board selector, live device discovery banner, capability badges, and CAD theme styling. | `setupUI`, `applyTheme`, `setProfile`, `showDiscoveredBoard`, `hideDiscoveredBanner` |
| **`BoardPanel_Telemetry.cpp`** | Real-time resource meter updates, unified RAM workspace budget tracking, timing analysis, Ed25519 signature verification, multi-rate cadence reporting, and flash NVRAM wear-leveling endurance. | `updateUsage`, `updateTimingReport`, `updateSecurityStatus`, `updateMultiRateCadence`, `updateNvramWearTelemetry` |
| **`BudgetProgressBar.cpp`** | Custom QPainter CAD gauge with three-zone threshold colors, embedded typography, and drop-shadow overlays. | `paintEvent`, `setCustomText`, `setOverBudget` |

---

### Event Recorder & Waveform Viewer Architecture (`EventViewerDialog`)

`EventViewerDialog` provides multi-channel oscillography analysis and waveform inspection for hardware events. Graph plotting and multi-pane display management are modularized into `EventTabWidget`:

```
src/viewers/
├── EventViewerDialog.h/.cpp (Session import/export, offline/live telemetry capture, event filtering, rate controls)
├── EventTabWidget.h/.cpp     (Modular waveform displays, "+ Add Graph" dynamic plotting, marker synchronization, JSON state)
└── WaveformPlotWidget.h/.cpp (OpenGL/QPainter oscillogram traces, signal selection, measurement cursors)
```


### Project & Schematic Serialization Architecture (`JsonSerializer`)

`JsonSerializer` handles persistent storage, format versioning, and project interchange. To decouple project-level document container management from sheet graph AST traversal, serialization is partitioned across two compilation units:

```
src/serialization/
├── JsonSerializer.h             (Document schema, validation interface, and export definitions)
├── JsonSerializer.cpp           (Project model container, board profile embedding, variables, SER/ER config, file I/O, validation)
└── JsonSerializer_Graph.cpp     (Schematic graph traversal, node instantiation, pin/net serialization, module hierarchy expansion)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`JsonSerializer.cpp`** | Project file I/O (`.leproj`), schema validation, embedded hardware profiles, pin alias mappings, variable table persistence, event recorder & SER session definitions, and `.lebin` JSON export. | `serializeProject`, `deserializeProject`, `saveProjectToFile`, `loadProjectFromFile`, `validateProjectJson`, `exportLogicElementsJson` |
| **`JsonSerializer_Graph.cpp`** | Sheet scene graph serialization, node type factory resolution, dynamic pin arity restoration, connection routing pairs, property variable binding restoration, and module subcircuit referencing. | `serializeGraph`, `deserializeGraph`, `serializeNodes`, `deserializeNodes`, `serializeNode`, `deserializeNode`, `serializeConnections`, `deserializeConnections` |

---

### Target Communications & Firmware Upload Architecture (`BoardComms`)

`BoardComms` manages UART serial connectivity, live telemetry polling, and microcontroller run-state control. To separate real-time telemetry streaming from asynchronous firmware delivery and CLI subprocess orchestration, communications are partitioned into:

```
src/comms/
├── BoardComms.h                (Serial state machine, packet definitions, and comms API)
├── BoardComms.cpp              (Serial port lifecycle, live process image polling, register forcing, CRC16 slip framing, packet parser)
└── BoardComms_Upload.cpp       (Firmware flashing, CLI `le.exe` discovery, worker thread upload fallback, config slot activation, NACK diagnosis)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`BoardComms.cpp`** | Serial connection lifecycle, periodic telemetry polling timer, force I/O, pulse registers, CRC16 packet framing, slip framing parser, and packet dispatch. | `connectToPort`, `disconnectFromPort`, `setLiveMonitoringEnabled`, `forceIO`, `pulseRegister`, `buildPacket`, `processIncomingBytes`, `handleCompletePacket` |
| **`BoardComms_Upload.cpp`** | Microcontroller firmware upload via decoupled CLI (`le.exe upload`) or background worker thread, user config slot selection/switching, and NACK diagnostic code translation. | `findCliExecutable`, `uploadProgramViaCli`, `uploadProgramViaThread`, `uploadProgram`, `activateSlot`, `activateSlotViaCli`, `uploadNackDescription` |
---

### Canvas Context Menu & Selection Operations Architecture (`NodeGraphicsScene`)

`NodeGraphicsScene` coordinates interactive CAD schematic manipulation, item selections, and connection routing. Contextual manipulation, layout alignments, uniform distribution, and clipboard workflows are modularized into a dedicated unit:

```
src/canvas/
├── NodeGraphicsScene.h
├── NodeGraphicsScene.cpp              (Canvas event dispatch, node addition/removal, wire drawing state machine, grid management, module isolation)
└── NodeGraphicsScene_ContextMenu.cpp  (Selection alignment, uniform distribution, grid snapping, clipboard copy/cut/paste, module encapsulation)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`NodeGraphicsScene.cpp`** | Canvas interaction routing, node lifecycle (`addNode`, `removeNode`), connection drawing gestures, grid style & zoom scaling, boundary checks, and edit mode stack management. | `addNode`, `removeNode`, `mousePressEvent`, `mouseMoveEvent`, `mouseReleaseEvent`, `drawBackground`, `drawGrid`, `snapToGrid`, `clearSelection` |
| **`NodeGraphicsScene_ContextMenu.cpp`** | Multi-node alignment (Left, Right, Top, Bottom, Centers), uniform spacing distribution, grid snapping batch execution, clipboard interaction (`copySelection`, `cutSelection`, `pasteAtPosition`), cursor scene mapping, and module extraction triggers. | `alignSelectedNodes`, `distributeSelectedNodes`, `snapSelectedNodesToGrid`, `copySelection`, `cutSelection`, `pasteAtPosition`, `canPaste`, `currentCursorScenePosition`, `contextMenuEvent` |

---

### Variable Evaluation & Expression Parsing Architecture (`VariableEvaluator`)

`VariableEvaluator` parses arithmetic, logical, and relational expressions and resolves dependency graphs for project parameters. To decouple grammatical lexing and recursive-descent parsing from dependency cycle detection and topological evaluation, the subsystem is split across dedicated units:

```
src/variables/
├── VariableParser.h                   (Internal Lexer/Parser declarations, TokenType enum, built-in function catalog)
├── VariableEvaluator.h                (Evaluation result types, validation, topological evaluation public API)
├── VariableEvaluator_Parser.cpp       (Lexical tokenizer, Pratt/recursive-descent expression parser, built-in math/trig library)
└── VariableEvaluator.cpp              (Topological dependency sort, 3-state DFS cycle detection, `#CIRCULAR`/`#UNDEFINED` resolution, number formatting)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`VariableEvaluator_Parser.cpp`** | Lexical analysis of formula strings, token stream generation, recursive-descent parsing of ternary (`? :`), logical (`&&`, `||`, `!`), relational (`==`, `!=`, `<`, `<=`, `>`, `>=`), and power (`^`) expressions, and evaluation of 25+ built-in math/trig functions. | `Lexer::nextToken`, `Parser::parse`, `Parser::parseTernary`, `Parser::parseEquality`, `Parser::parseRelational`, `Parser::parseExpression`, `Parser::parseTerm`, `Parser::parsePower`, `Parser::parseUnary`, `Parser::parsePrimary`, `Parser::evalFunction`, `getKnownFunctions` |
| **`VariableEvaluator.cpp`** | Dependency extraction from formulas, 3-state DFS graph traversal for cycle detection (`#CIRCULAR`), propagation of invalid dependency states, topological evaluation order, and number formatting. | `extractDependencies`, `evaluateSingle`, `evaluateAll`, `formatNumber`, `isValidIdentifier` |

---

### DSP Protection & Characteristic Curve Plotting Architecture (`DspPlotWidget`)

`DspPlotWidget` renders digital signal processing filter characteristics and power system protective relay curves. Protection-specific curves (inverse-time overcurrent, differential percent restraint, and distance impedance circles) are modularized into a dedicated rendering unit:

```
src/panels/
├── DspPlotWidget.h
├── DspPlotWidget.cpp                  (Bode magnitude/phase frequency responses, step response, transfer curves, stem impulse plots, mouse inspection)
└── DspPlotWidget_Protection.cpp       (Overcurrent 51 TCC log-log curves, Differential 87 dual-slope restraint, Distance 21 Mho impedance circles)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`DspPlotWidget.cpp`** | Frequency response evaluation (IIR biquad, FIR coefficients), time-domain step response simulation, transfer curves (deadband, rate limiters, lookup tables), and interactive hover markers. | `setFirData`, `setBiquadData`, `setTransferCurveData`, `paintFrequencyResponse`, `paintTransferCurve`, `paintStepResponse`, `paintStemPlot` |
| **`DspPlotWidget_Protection.cpp`** | Log-log time-current characteristic (TCC) curve plotting with ANSI/IEEE/IEC curve models, dual-slope percentage differential restraint curves with slope breakpoints, and complex impedance plane Mho circles with line angle and offset. | `setOvercurrentData`, `setDiff87Data`, `setDist21Data`, `paintOvercurrentTcc`, `paintDiff87Restraint`, `paintDist21Mho` |

---

### Application Options & Theme Management Architecture (`ApplicationOptionsDialog`)

`ApplicationOptionsDialog` presents user preferences across autosave intervals, general storage directories, canvas grids, and hardware acceleration. The Theme & Appearance page, including CAD color swatches and interactive preview styling, is modularized into:

```
src/dialogs/
├── ApplicationOptionsDialog.h
├── ApplicationOptionsDialog.cpp       (Dialog lifecycle, Autosave tab, General & Storage tab, Canvas & Grid tab, Acceleration tab, settings persistence)
└── ApplicationOptionsDialog_Theme.cpp (Theme & Appearance tab, preset combo selection, color swatch buttons, live preview stylesheet, reset defaults)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`ApplicationOptionsDialog.cpp`** | Multi-tab dialog frame, autosave configuration, directory paths, grid step and style controls, hardware acceleration & GPU/MSAA settings, `QSettings` load and apply logic. | `loadSettings`, `applySettings`, `createAutosaveTab`, `createGeneralTab`, `createCanvasTab`, `createAccelerationTab` |
| **`ApplicationOptionsDialog_Theme.cpp`** | Theme & Appearance tab construction, theme preset synchronization (`ThemeManager`), color swatch buttons for UI/canvas/data-type colors, color dialog invocation, and preview panel styling. | `createThemeTab`, `updateColorButton`, `updateThemePreview`, `onPresetChanged`, `onResetThemeClicked`, `onPickColorClicked`, `onPreviewThemeClicked` |

---

### Markdown & Documentation Rendering Architecture (`MarkdownRenderer`)

`MarkdownRenderer` transforms Markdown specifications into CAD theme-styled HTML documentation and high-density element tooltips. Its implementation is partitioned into:

```
src/utils/
├── MarkdownRenderer.cpp         (GFM markdown parser, alert boxes, headers, lists, code blocks, math typography)
└── MarkdownRenderer_Mermaid.cpp (Mermaid flowchart AST parsing, directional layouts LR/TD, node shapes, theme tables)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`MarkdownRenderer.cpp`** | GFM headings, alert callouts (`[!NOTE]`, `[!TIP]`, `[!IMPORTANT]`, `[!WARNING]`, `[!CAUTION]`), code blocks, inline styling, and CAD theme palette HTML integration. | `toRichHtml`, `renderElementHtml`, `renderRichTooltip`, `processInline` |
| **`MarkdownRenderer_Mermaid.cpp`** | Flowchart and graph AST parsing (`graph LR`, `flowchart TD`), node label extraction, edge label parsing, arrow generation (`&#9654;`, `&#9660;`), and theme-aware HTML table generation. | `renderMermaidDiagram` |

---

### Module Definition & Boundary Ports Architecture (`ModuleDefinitionDialog`)

`ModuleDefinitionDialog` provides editing and configuration for reusable project modules, boundary I/O ports, and parameter interfaces. Its implementation is partitioned into:

```
src/modules/
├── ModuleDefinitionDialog.cpp       (Dialog lifecycle, general tab, name/ID editing, tab orchestration, validation)
└── ModuleDefinitionDialog_Ports.cpp (Boundary port tables, parameter tables, row addition, deletion, and reordering)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`ModuleDefinitionDialog.cpp`** | Tab navigation, dialog accept/reject handling, module validation against namespace collisions, and definition serialization. | `setupUI`, `loadFromDefinition`, `validateAndSave`, `onAccept` |
| **`ModuleDefinitionDialog_Ports.cpp`** | Boundary input/output port table row manipulation, parameter data types, default values, and row order shifting. | `addInputRow`, `addOutputRow`, `addParameterRow`, `moveTableRow`, `onAddInput`, `onDeleteInput`, `onMoveInputUp`, `onMoveInputDown`, `onAddOutput`, `onDeleteOutput`, `onAddParameter`, `onDeleteParameter` |

---

### Project Model & Serialization Architecture (`ProjectModel`)

`ProjectModel` serves as the root document model for circuits, submodules, target hardware profiles, pin aliases, and telemetry configurations. Its serialization and NVRAM accounting logic are partitioned into:

```
src/models/
├── ProjectModel.cpp               (Core model lifecycle, graph and module collections, modification tracking, pin debounce/aliases)
└── ProjectModel_Serialization.cpp (NVRAM byte calculation, VariantMap serialization/deserialization, disk save/load)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`ProjectModel.cpp`** | Project metadata accessor/mutator methods, graph list management, reusable module definitions, debounce and pin alias maps. | `setProjectInfo`, `addGraph`, `removeGraph`, `addModule`, `removeModule`, `setPinAliases`, `setPinDebounceOverrides` |
| **`ProjectModel_Serialization.cpp`** | Retentive node memory analysis, SER and Event Recorder buffer footprint estimation, project graph JSON tree serialization, and atomic file persistence. | `calculateTotalNvramBytes`, `toVariantMap`, `fromVariantMap`, `saveToFile`, `loadFromFile` |

---

### Transient Event Recording & Waveform Architecture (`EventViewerDialog`)

`EventViewerDialog` visualizes multi-channel oscillography waveforms captured during system trips and transient events. Its telemetry simulation and session persistence logic are partitioned into:

```
src/viewers/
├── EventViewerDialog.cpp         (UI layout, device polling timer, channel selection, live process image trigger evaluation, tab lifecycle)
└── EventViewerDialog_Session.cpp (Simulated waveform capture synthesis, JSON session file export/import, file dialog interaction)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`EventViewerDialog.cpp`** | Event list and signal table synchronization, tab bar docking, live process image monitoring for edge trigger detection, and poll interval adjustment. | `setupUi`, `pollDevice`, `onLiveProcessImageReceived`, `openEventInTab`, `closeEventTab`, `updateEventsListUI` |
| **`EventViewerDialog_Session.cpp`** | Multi-channel transient waveform synthesis across digital and analog channels, complete session JSON persistence (events, signals, tabs, cursors), and offline session restore. | `triggerSimulatedEvent`, `exportSession`, `importSession`, `onExportClicked`, `onImportClicked` |

---

### Sequence of Events Recording Architecture (`SerViewerDialog`)

`SerViewerDialog` inspects microsecond-accurate digital input and internal coil state transitions. Its table sorting, multi-criteria filtering, and session persistence are partitioned into:

```
src/viewers/
├── SerViewerDialog.cpp         (UI layout, device polling loop, table setup, clear/pause controls, live process image delta ingestion)
└── SerViewerDialog_Session.cpp (NumericTableWidgetItem custom sorting, SerEventItem JSON persistence, table filtering, session export/import)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`SerViewerDialog.cpp`** | Filter bar and action buttons construction, polling timer lifecycle, live process image transition detection, and device command dispatch. | `setupUi`, `pollDevice`, `onLiveProcessImageReceived`, `onTogglePauseClicked`, `onRateChanged` |
| **`SerViewerDialog_Session.cpp`** | High-precision numeric sorting for sequence IDs and microsecond timestamps, search query and direction/type filtering, table cell population, and session file persistence. | `NumericTableWidgetItem`, `SerEventItem::toJson`, `SerEventItem::fromJson`, `populateTableRow`, `applyFilters`, `exportSession`, `importSession` |

---

### Canvas Event Dispatch & Gesture Routing Architecture (`NodeGraphicsScene`)

`NodeGraphicsScene` coordinates interactive CAD gestures, connection creation, coordinate snapping, and visual debugging overlays. Its interactive event routing is partitioned into:

```
src/canvas/
├── NodeGraphicsScene.cpp        (Core scene initialization, background grid rendering, selection tracking, alignment, module edit mode)
└── NodeGraphicsScene_Events.cpp (Mouse/keyboard event routing, drag-drop handling, pin highlighting, connection gestures, overlay click toggling)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`NodeGraphicsScene.cpp`** | Grid rendering delegation (`GridRenderer`), coordinate snapping, alignment and distribution algorithms, clipboard cut/copy/paste, module editor entry/exit. | `drawBackground`, `snapToGrid`, `alignSelectedNodes`, `distributeSelectedNodes`, `copySelection`, `pasteAtPosition`, `setModuleEditMode` |
| **`NodeGraphicsScene_Events.cpp`** | Mouse press/move/release routing, connection drafting and target pin snapping (`ConnectionManager`), drag-drop MIME event validation, and SER/Event-Recorder overlay node click toggling. | `mousePressEvent`, `mouseMoveEvent`, `mouseReleaseEvent`, `keyPressEvent`, `dragEnterEvent`, `dragMoveEvent`, `dropEvent`, `onNodeClicked` |

---

### Application Configuration, Autosave & Export Architecture (`LogicElementsUI`)

`LogicElementsUI` orchestrates the top-level application lifecycle, CAD toolbars, dock widgets, and compilation pipeline. Its configuration and export workflows are partitioned into:

```
├── LogicElementsUI.cpp        (Main window lifecycle, tab coordination, undo/redo dispatch, zoom/pan controls, dock visibility)
└── LogicElementsUI_Config.cpp (Project settings dialog, board profile loading, autosave timer orchestration, C header/binary/disassembly export)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`LogicElementsUI.cpp`** | Core window construction, central tab widget management, dock widget action binding, status bar notifications, and zoom/pan actions. | `LogicElementsUI`, `~LogicElementsUI`, `showPropertiesPanel`, `showBoardPanel`, `showVariablePanel`, `zoomIn`, `zoomOut`, `zoomFit` |
| **`LogicElementsUI_Config.cpp`** | ProjectSettingsDialog modal lifecycle and board profile sync, user board configuration loading, autosave timer interval execution, recent project list management, and export/import delegation. | `openProjectSettings`, `loadBoardConfig`, `setupAutosaveTimer`, `performAutosave`, `openApplicationOptions`, `exportConfiguration`, `exportCHeader`, `exportDisassembly`, `importBinaryProgram` |


---

### Waveform Canvas & Signal Oscillography Architecture (`WaveformCanvas`)

`WaveformCanvas` provides high-speed vector oscillography rendering for multi-channel transient events, sequence recording, and telemetry waveforms. Its rendering pipeline is partitioned from `WaveformPlotWidget` into:

```
src/viewers/
├── WaveformPlotWidget.cpp  (Plot container lifecycle, header bar, dynamic signal legend chips, color picker dialog, visibility toggles, JSON state)
├── WaveformPlotWidget.h    (EventSignalData serialization, WaveformPlotWidget interface, canvas accessor)
├── WaveformCanvas.cpp      (Oscillography vector rendering, dual analog/digital signal lanes, time grids, trigger badges, hover inspection)
└── WaveformCanvas.h        (WaveformCanvas widget definition, signal mappings, drop events, hover time notification)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`WaveformPlotWidget.cpp`** | Plot widget container management, title bar actions, color selection dialogs, legend badge sync, and plot-level state persistence. | `setPlotTitle`, `setAvailableSignals`, `addSignal`, `removeSignal`, `updateLegend`, `saveState`, `restoreState` |
| **`WaveformCanvas.cpp`** | Multi-channel digital staircase and analog continuous spline plotting, horizontal lane separation, vertical time divisions, red trigger line badge, crosshair cursor tracking, and drag-drop signal payload ingestion. | `setSignals`, `setHoverCursorUs`, `paintEvent`, `mouseMoveEvent`, `leaveEvent`, `dragEnterEvent`, `dragMoveEvent`, `dropEvent` |

---

### Module Node Sizing & Surface Rendering Architecture (`ModuleNode_Paint`)

`ModuleNode` represents reusable subcircuit blocks with dynamic boundary ports and parameter overrides. Its interactive canvas resizing, corner grip tracking, and surface styling are partitioned into:

```
src/modules/
├── ModuleNode.cpp        (Core module node lifecycle, definition binding, boundary pin synchronization, parameter overrides, variable evaluation)
└── ModuleNode_Paint.cpp  (Interactive corner resize grips, aspect ratio / grid snapping, hover cursors, context menu dispatch, LINKED / MOD surface badges)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`ModuleNode.cpp`** | Instance parameter overrides, variable resolution, port pin synchronization with definition, and subcircuit unpack requests. | `setDefinition`, `setInstanceOverrides`, `setParameterOverride`, `syncPinsFromDefinition`, `evaluateInstanceVariables`, `getLinkedInstanceCount` |
| **`ModuleNode_Paint.cpp`** | Interactive resizing via bottom-right grip, grid snapping enforcement, hover cursor switching, context menu execution, and QPainter styling (LINKED badge for shared instances, MOD badge, corner grip lines). | `setCustomSize`, `resetToMinimumSize`, `updateNodeSize`, `isInResizeGrip`, `mousePressEvent`, `mouseMoveEvent`, `mouseReleaseEvent`, `hoverMoveEvent`, `hoverLeaveEvent`, `contextMenuEvent`, `paint` |

---

### Scoped Variable Persistence & Directory Management Architecture (`VariableManager_Storage`)

`VariableManager` acts as the central scoped symbol table for project-wide, circuit-level, and module-scoped variables. Its file persistence and export/import workflows are partitioned into:

```
src/variables/
├── VariableManager.cpp         (In-memory symbol tables, lexical scoping, hierarchical inheritance, evaluation resolution, name collision checks)
└── VariableManager_Storage.cpp (Variables directory discovery, atomic file operations, JSON disk persistence, scheduled saving, batch export/import)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`VariableManager.cpp`** | In-memory registry, variable lookup by ID and name, active circuit/module context, hierarchical value resolution with instance overrides, and identifier validation. | `registerVariable`, `unregisterVariable`, `getVariable`, `resolveVariable`, `resolveVariableValue`, `validateVariableName`, `isVariableNameAvailable` |
| **`VariableManager_Storage.cpp`** | Safe directory creation under standard AppData, atomic JSON serialization, debounced 300 ms save scheduling, and batch JSON export/import with validation. | `saveVariables`, `scheduleSaveVariables`, `loadVariables`, `exportVariables`, `importVariables`, `getVariablesDirectory`, `ensureVariablesDirectory`, `getVariableFilePath` |

---

### Hardware Description Language Code Validation Architecture (`CodeBlockEditorDialog_Validation`)

`CodeBlockEditorDialog` allows industrial users to author custom HDL and C control algorithms. Its headless compilation harness, virtual testbed synthesis, and diagnostics formatting are partitioned into:

```
src/dialogs/
├── CodeBlockEditorDialog.cpp            (Dialog modal lifecycle, tab layout, port tables, scoped variable explorer, theme application)
└── CodeBlockEditorDialog_Validation.cpp (Virtual driver synthesis, scoped variable binding, headless compiler execution, diagnostic formatting)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`CodeBlockEditorDialog.cpp`** | UI layout construction, line-numbered code editor binding, input/output port row management, and scoped variable filtering. | `setupUI`, `populateIo`, `populateVariables`, `applyTheme`, `onAddInput`, `onRemoveInput`, `onAddOutput`, `onRemoveOutput` |
| **`CodeBlockEditorDialog_Validation.cpp`** | Synthesis of standalone test circuits with virtual drivers, binding in-scope project variables, execution of `le_compile_json_ex`, error/warning extraction, and status badge styling. | `validateCodeSnippet`, `onValidateCode` |

---

### Modular & Custom Node Property Inspector Architecture (`PropertiesPanel_Custom`)

`PropertiesPanel` provides property inspection and live parameter binding across all element families. Custom hardware elements, user-defined modules, and HDL code blocks are partitioned into:

```
src/panels/
├── PropertiesPanel_Control.cpp (Core deterministic automation: timers, counters, latches, logic gates, comparators, arithmetic, scales, clamps, I2C/SPI)
└── PropertiesPanel_Custom.cpp  (Reusable subcircuit modules, custom C/C++ board elements, HDL code block parameter editors)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`PropertiesPanel_Control.cpp`** | Timer preset times, counter presets, analog scaling formulas, saturation clamps, logic gate types, and serial bus master addresses. | `populateTimerProperties`, `populateCounterProperties`, `populateScaleProperties`, `populateClampProperties`, `populateComparatorProperties`, `populateLogicGateProperties` |
| **`PropertiesPanel_Custom.cpp`** | User module dimension editors (width/height/reset), parameter override tables with live type-specific editors, BSP custom element properties, and HDL code block action triggers. | `populateModuleProperties`, `populateCustomNodeProperties`, `populateCodeBlockProperties` |
---

### HDL Syntax Highlighting & Token Classification Architecture (CodeBlockHighlighter)

CodeBlockHighlighter decouples the lexical token classification and real-time syntax coloring engine from the line-numbered text editing container (CodeBlockTextEdit):

`
src/dialogs/
├── CodeBlockTextEdit.h / .cpp       (QPlainTextEdit subclass, line number gutter widget, indent/dedent logic, brace matching, cursor highlighting)
└── CodeBlockHighlighter.h / .cpp    (QSyntaxHighlighter subclass, keyword/type regex matching, built-in DSP/math primitives, scoped variables binding, theme coloring)
`

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **CodeBlockTextEdit.cpp** | Line-numbered code gutter rendering, smart tab/backtab indentation, auto-closing delimiter pairs, type-through navigation, and cursor position tracking. | lineNumberAreaPaintEvent, lineNumberAreaWidth, handleReturn, handleTab, handleAutoClose, highlightCurrentLine |
| **CodeBlockHighlighter.cpp** | Real-time lexical analysis across C/HDL keywords (wire, eg, complex), built-in math/DSP functions (sin, clamp, polar2rect), phasor member accessors (.real, .imag), comments, and dynamic in-scope project variable highlighting. | setupRules, setScopedVariables, setDarkMode, pplyTheme, highlightBlock |

---

### Element Documentation & Rich Tooltip Layout Architecture (MarkdownRenderer_Doc)

MarkdownRenderer transforms technical specifications into responsive, theme-styled rich HTML. Its element documentation layout and tooltip card generation are partitioned into:

`
src/utils/
├── MarkdownRenderer.cpp         (GFM document parser, headings, tables, blockquotes, lists, alert badges, LaTeX math entity substitution, inline formatting)
├── MarkdownRenderer_Mermaid.cpp (Mermaid flowchart AST parsing, directional layouts LR/TD, node shapes, theme tables)
└── MarkdownRenderer_Doc.cpp     (Rich hover tooltip HTML cards, comprehensive element documentation view generator, operating equations, pin and baked parameter tables)
`

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MarkdownRenderer.cpp** | Core GitHub-Flavored Markdown to rich HTML rendering, anchor slug generation, theme color mapping, and inline typography formatting. | 	oRichHtml, processInline, makeSlugs |
| **MarkdownRenderer_Doc.cpp** | High-density rich tooltip HTML cards for canvas elements, comprehensive element documentation view generation with ANSI standard badges, operating equations, pin tables, baked runtime state properties, and lowered bytecode examples. | enderRichTooltip, enderElementHtml |

---

### Subcircuit User Library & Filesystem Persistence Architecture (ModuleWorkspaceController_Library)

ModuleWorkspaceController manages module instance placement, tab lifecycle, and subcircuit editing. Its persistent "My Modules" filesystem library operations are partitioned into:

`
src/controllers/
├── ModuleWorkspaceController.cpp         (Module instance instantiation, pin connection binding, subcircuit tab switching, selection collapse, make-unique cloning)
└── ModuleWorkspaceController_Library.cpp (Persistent "My Modules" directory discovery, variable containment conversion, JSON serialization, duplicate prompts, module deletion)
`

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ModuleWorkspaceController.cpp** | Creating module instances on canvas, wiring pin connections, subcircuit tab lifecycle, collapsing selected nodes into modules, and make-unique subcircuit cloning. | createModuleInstance, setupModuleNodeConnections, openModuleEditor, createModuleFromSelection, onModuleMakeUnique |
| **ModuleWorkspaceController_Library.cpp** | Resolving %APPDATA%/LogicElements/modules/, sanitizing module filenames, converting referenced global project variables into internal module variables for self-containment, saving .module.json files, updating palette categories, and deleting modules from disk. | saveModuleToMyModules, deleteMyModule |

---

### Module Definition Modal Validation & Graph Pin Synchronization Architecture (ModuleDefinitionDialog_Validation)

ModuleDefinitionDialog allows users to configure module metadata, interface pins, and parameters. Its modal validation and boundary pin synchronization algorithms are partitioned into:

`
src/modules/
├── ModuleDefinitionDialog.cpp            (Dialog modal lifecycle, tab widget construction, General/Boundary Ports/Parameters layout)
├── ModuleDefinitionDialog_Ports.cpp      (Port row addition, deletion, vertical reordering, parameter row operations)
└── ModuleDefinitionDialog_Validation.cpp (Module name validation, duplicate port name checks, parameter type checking, NodeGraph boundary pin synchronization, instance change notifications)
`

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ModuleDefinitionDialog.cpp** | General settings, Boundary Ports table, and Parameters table layout construction, dialog acceptance dispatch. | setupUI, loadFromDefinition, onAccept |
| **ModuleDefinitionDialog_Validation.cpp** | Validating module name uniqueness, detecting duplicate input/output pin identifiers, validating parameter syntax and default values, matching and synchronizing boundary PortInputNode/PortOutputNode elements in the underlying NodeGraph, and emitting moduleChanged. | alidateAndSave |

---

### Variable Spreadsheet Action Dispatch & Filtering Architecture (VariablePanel_Actions)

VariablePanel provides an Excel-like interface for managing scoped project, circuit, and module variables. Its user action handling and cell modification pipeline are partitioned into:

`
src/panels/
├── VariablePanel.cpp              (Widget UI construction, toolbar layout, column header formatting, table row result evaluation)
├── VariablePanel_ImportExport.cpp (Batch TSV, CSV, and JSON import/export, file dialog interaction)
└── VariablePanel_Actions.cpp      (Variable and parameter addition slots, deletion prompts, cell changed validation, result copying, real-time query search filtering)
`

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **VariablePanel.cpp** | Spreadsheet table initialization, sizing and column stretching, active circuit/module context synchronization, and row evaluation result formatting. | setupUI, populateTable, updateRowResults, setActiveContext, efreshVariables |
| **VariablePanel_Actions.cpp** | Adding scoped variables with auto-numbering, adding module parameters, deleting variables with confirmation, in-place cell editing with identifier validation and duplicate detection, double-click result copying to clipboard, and instant search query row filtering. | onAddVariable, onAddParameter, onDeleteVariable, onCellChanged, onTableDoubleClicked, onSearchTextChanged |