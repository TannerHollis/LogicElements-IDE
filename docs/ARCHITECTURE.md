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
Circuit JSON â”€â”€ compiler â”€â”€â–º .lebin â”€â”€ UART/upload â”€â”€â–º loader â”€â”€â–º VM â”€â”€â–º process image â”€â”€â–º HAL
                                                                 â””â”€â–º zero-heap workspace (state image)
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
| `0x0000` | DIN | Digital inputs `%DIN` (bit-packed) |
| `0x1000` | DOUT | Digital outputs `%DOUT` (bit-packed) |
| `0x2000`/`0x3000` | BOOL | Boolean coils `%B` |
| `0x4000`–`0x7000` | FLOAT | Float registers `%F` |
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
| `0x12` | `LE_FUNC_MUX_SELECT_F` | `[sel, in0_f, in1_f] -> [out_f]` (Float MUX) |
| `0x13` | `LE_FUNC_MUX_SELECT_I` | `[sel, in0_i, in1_i] -> [out_i]` (Int32 MUX) |
| `0x14` | `LE_FUNC_MUX_SELECT_C` | `[sel, in0_c, in1_c] -> [out_c]` (Complex MUX) |
| `0x15` | `LE_FUNC_SYM_COMP` | `[c_a, c_b, c_c] -> [c_0, c_1, c_2]` |
| `0x16` | `LE_FUNC_DIRECTIONAL_67` | `[v_c, i_c, enable, restraint_c] -> [forward, reverse, value]` (ANSI 67) |
| `0x17` | `LE_FUNC_RECLOSE_79` | `[start, closed, enable, block, pause, permit, advance, reset, dead_time] -> [close, ready, cycle, lockout, success, shot, state, reason, time_left]` (ANSI 79) |
| `0x18` | `LE_FUNC_PHASOR_1P_HARMONIC` | As `0x0B`, for a multiple of the frequency |
| `0x19` | `LE_FUNC_PHASOR_3P_HARMONIC` | As `0x10`, for a multiple of the frequency |
| `0x1A` | `LE_FUNC_OVERCURRENT_51_PICKUP` | `[i_c, enable] -> [trip, pickup]` (ANSI 51) |
| `0x1B` | `LE_FUNC_DIFF_87_HARMONIC` | `[cph0..cphN-1, second, fourth, fifth, enable, block] -> [trip, restrained, unrestrained, blocked, operate, restraint]` (ANSI 87) |
| `0x1C` | `LE_FUNC_BREAKER_FAILURE_50BF` | `[start, c_a, c_b, c_c, closed, enable, reset] -> [trip, retrip, timing, flowing, time_left]` (ANSI 50BF) |
| `0x1D` | `LE_FUNC_DISTANCE_21` | `[va, vb, vc, ia, ib, ic, enable, block, phase_permit, ground_permit] -> [trip, phase, ground, ag, bg, cg, ab, bc, ca, polarized]` (ANSI 21) |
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
"Does it fit?" is checked at load (`register arena + state image â‰¤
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
  1. Parse & validate elements/nets, map %DIN/%DOUT/%B/%F pins & aliases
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
- `le_disassemble_bin(bin, ...)` â†’ disassembly text
- `le_export_c_header(bin, name)` â†’ embedded C byte-array header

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

## Desktop CAD Architecture (`LogicElementsIDE`)

`LogicElementsIDE` provides the graphical CAD canvas, schematic editor, and embedded hardware workbench for the LogicElements platform. To ensure maintainability, rapid compilation, and clear separation of concerns, the primary window implementation is modularized across six focused translation units:

```
LogicElementsIDE (QMainWindow)
â”œâ”€â”€ LogicElementsIDE.cpp           (Core lifecycle, project I/O, undo/redo snapshots, view & grid)
â”œâ”€â”€ LogicElementsIDE_Setup.cpp     (Actions, main/hardware toolbars, dock widgets, status bar, signal wiring)
â”œâ”€â”€ LogicElementsIDE_Hardware.cpp  (Circuit compilation, firmware upload, live telemetry, SIL simulation, comms)
â”œâ”€â”€ LogicElementsIDE_Modules.cpp   (Subcircuit extraction, module instances & editor tabs, overlays, region nodes)
â”œâ”€â”€ LogicElementsIDE_Nodes.cpp     (Canvas node placement, hardware I/O address allocation, pin alias sync, custom nodes)
â””â”€â”€ LogicElementsIDE_Views.cpp     (View enumeration, circuit usage sync, grid style, zoom/pan/align, HW acceleration, overlay modes)
```

### Modular Compilation Units

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`LogicElementsIDE.cpp`** | Project file I/O (`.leproj`), autosave timer, undo/redo history snapshots, zoom/fit/grid display settings, theme switching, dialog invocation. | `newProject`, `openProject`, `saveProject`, `captureProjectSnapshot`, `restoreProjectSnapshot`, `undo`, `redo`, `setGridStyle` |
| **`LogicElementsIDE_Setup.cpp`** | Window initialization, standard and hardware toolbars, status bar widgets, core Qt signal/slot connection matrix, and orchestration of `MenuActionManager` and `DockLayoutManager`. | `setupToolBar`, `setupHardwareToolBar`, `setupDockWidgets`, `setupStatusBar`, `setupConnections` |
| **`LogicElementsIDE_Hardware.cpp`** | Invocation of `CircuitCompiler`, UART firmware flashing (`BoardComms` / `le`), hardware toolbar slots, live process-image telemetry polling, SIL simulation. | `compileCircuit`, `uploadCircuit`, `onConnectClicked`, `onQueryBoardClicked`, `onToggleLiveMonitoring`, `runSilSimulation`, `onProcessImageUpdated` |
| **`LogicElementsIDE_Modules.cpp`** | Modular subcircuit extraction, module instance placement, module definition dialogs, multi-tab module editor sessions, edit mode visual overlays. | `createModuleInstance`, `openModuleEditor`, `closeModuleTab`, `onTabBarContextMenu`, `updateModuleEditorOverlay`, `createModuleFromSelection` |
| **`LogicElementsIDE_Nodes.cpp`** | Interactive node instantiation on canvas, automatic hardware I/O address assignment (`%DIN`, `%DOUT`, `AIN`, `AOUT`, `%B`, `%F`, `%W`, timers), alias synchronization, custom node discovery. | `createNodeAtPosition`, `syncCustomNodesFromProfile`, `synchronizeAllNodeAliases`, `importCustomNodes`, `exportCustomNodes` |

---

### Controller Subsystem Architecture (`src/controllers`)

To eliminate bloated monolithic files and keep high-level window logic isolated from subsystem implementation details, `LogicElementsIDE` delegates specific functional responsibilities to domain controllers:

```
src/controllers/
â”œâ”€â”€ MenuActionManager.cpp         (Action creation, keyboard shortcuts, status tips, QMenuBar generation)
â”œâ”€â”€ ToolBarManager.cpp            (Main and hardware toolbar construction, status bar, and run-state sync)
â”œâ”€â”€ DockLayoutManager.cpp         (Dock panel positions, tabbed layout presets, visibility toggles, geometry state)
â”œâ”€â”€ CompilationController.cpp     (Circuit compilation pipeline orchestration, diagnostics logging)
â”œâ”€â”€ HardwareController.cpp        (Serial port enumeration, board handshake, firmware upload, timing queries)
â”œâ”€â”€ ProjectManager.cpp            (Project file serialization, recent files list, template loading, autosave)
â”œâ”€â”€ ExportController.cpp          (Circuit schematic export to PDF, SVG, C headers, and bytecode artifacts)
â”œâ”€â”€ SheetController.cpp           (Multi-sheet schematic tab management, canvas switching, and tab duplication)
â”œâ”€â”€ HelpController.cpp            (User manuals, technical reference dialogs, online help links)
â”œâ”€â”€ CanvasActionController.cpp    (Node cut/copy/paste, alignment, auto-spacing, zoom/fit navigation)
â”œâ”€â”€ ProjectUndoController.cpp     (Snapshot-based undo/redo history management and state restoration)
â”œâ”€â”€ OverlayModeController.cpp     (Sequence of Events (SER) and Event Recorder canvas visual overlays)
â””â”€â”€ ModuleWorkspaceController.cpp (Subcircuit module hierarchy editing sessions and breadcrumbs)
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
â”œâ”€â”€ PropertiesPanel.cpp            (Core table widget, header layout, cell change dispatch, live signaling)
â”œâ”€â”€ PropertiesPanel_Builders.cpp   (Property builder dispatch catalog across all 78 element types, generic fallback, pin summary)
â”œâ”€â”€ PropertiesPanel_Hardware.cpp   (Hardware I/O pins, digital/analog channels, registers, tags, constants)
â”œâ”€â”€ PropertiesPanel_Control.cpp    (Timers, counters, arithmetic, logic gates, latches, scale, clamp, bus, vars, code block)
â”œâ”€â”€ PropertiesPanel_Dsp.cpp        (DSP filters, LPF/Biquad plots, interactive FIR windowed designer, moving averages, LUT 1D)
â””â”€â”€ PropertiesPanel_Protection.cpp (SER/Event recorder, PID, Overcurrent 51, Diff 87, Dist 21, Phasors, FreqEst, PhaseComp)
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
â”œâ”€â”€ CircuitCompiler_GraphToJson.cpp   (AST graph traversal, pin/net resolution, alias validation, circuit JSON formulation)
â”œâ”€â”€ CircuitCompiler_Elaboration.cpp (Hierarchical module expansion, subcircuit cloning, port substitution, variable scoping)
â””â”€â”€ CircuitCompiler.cpp               (C compiler API bridge, options validation, disassembly, CRC32, Ed25519)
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
â”œâ”€â”€ NodeBase.cpp               (Core QGraphicsItem lifecycle, layout, pin alignment, bounding rect, hover & drag)
â”œâ”€â”€ NodeBase_Properties.cpp    (Variable property bindings (@VAR), SER trigger, Event Recorder levels, gate arity & op switching)
â”œâ”€â”€ NodeBase_Paint.cpp         (Vector watermark rendering, theme surfaces, drop shadows, SER & Event Recorder badges)
â”œâ”€â”€ NodeBase_ContextMenu.cpp   (Interactive context menus, multi-selection alignment & distribution, dynamic gate/port conversions)
â””â”€â”€ NodeBase_Serialization.cpp (Standardized circuit JSON serialization across default element types and custom nodes)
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
â”œâ”€â”€ LogicNodes.cpp           (Architectural index and header inclusion unit)
â”œâ”€â”€ LogicNodes_Io.cpp        (Physical I/O pins, registers %DIN/%DOUT/%B/%F/%W/%C, constants)
â”œâ”€â”€ LogicNodes_Tags.cpp      (Project-wide variable tags, publisher/subscriber cross-sheet sync, direction toggling)
â”œâ”€â”€ LogicNodes_Logic.cpp     (Combinational gates AND/OR/XOR/NOT, MUX, R_TRIG/F_TRIG, latches)
â”œâ”€â”€ LogicNodes_Memory.cpp    (IEC 61131-3 timers TON/TOF/TP and counters CTU/CTD/CTUD)
â”œâ”€â”€ LogicNodes_Math.cpp      (Arithmetic ADD/SUB/MUL/DIV, trigonometry, comparators, CLAMP, SCALE, phasor conversions)
â”œâ”€â”€ LogicNodes_Dsp.cpp       (Digital signal processing filters, windowed FIR designer, moving averages, LUT 1D, totalizer)
â”œâ”€â”€ LogicNodes_Protection.cpp (Protection relays 51/87/21, phasors, frequency estimation, symmetric components, I2C/SPI buses)
â””â”€â”€ LogicNodes_Visual.cpp    (CAD visual organization and commentary region nodes)
```

| Module | Node Classes | Key Responsibilities |
| :--- | :--- | :--- |
| **`LogicNodes_Io.cpp`** | `InputPinNode`, `OutputPinNode`, `DigitalInputNode`, `DigitalOutputNode`, `AnalogInputNode`, `AnalogOutputNode` | Direct interface to physical microcontroller pins, ADC analog inputs, and DAC scaled outputs. |
| **`LogicNodes_Registers.cpp`** | `BoolRegisterNode`, `IntRegisterNode`, `FloatRegisterNode`, `ComplexRegisterNode` | Internal microcontroller process image memory registers (%B, %F, %N, %C), aliasing, and initial states. |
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
â”œâ”€â”€ CodeBlockTextEdit.h / .cpp       (Standalone syntax-highlighted editor with line-number gutter and smart indentation)
â””â”€â”€ CodeBlockEditorDialog.h / .cpp   (Modal dialog with I/O port tables, project scope integration, live syntax checker)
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
  - `Desktop-Simulator-HAL` (Host x86/x64 emulation)
  - `Generic-Relay-32AI` (no product: 32 analog inputs, assumed ARM Cortex-M7 @ 600 MHz)
  - `RPi_Zero_W_BareMetal` (ARM1176JZF-S @ 1 GHz bare-metal runtime)

---

### Help & Documentation Catalog Architecture (`HelpManager`)

`HelpManager` provides high-density HTML tooltips, technical element documentation dialogs (`ElementDocDialog`), and GitHub-flavored markdown rendering for user guides. To eliminate monolithic data files while aligning with the domain categories established across `NodeFactory` and `LogicNodes`, the element reference specifications are modularized across five domain catalog units:

```
src/utils/
â”œâ”€â”€ HelpManager.h            (Central catalog queries, markdown parsing, and HTML generator)
â”œâ”€â”€ HelpManager.cpp          (Singleton lifecycle, markdown-to-rich-HTML, and dialog launchers)
â”œâ”€â”€ HelpCatalog_DspProt.cpp  (Protection & control relays 51/87/21, DSP filters, PID, phasors, frequency estimation)
â”œâ”€â”€ HelpCatalog_Logic.cpp    (Combinational gates AND/OR/XOR/NOT/NAND/NOR, MUX, latches, edge triggers)
â”œâ”€â”€ HelpCatalog_Memory.cpp   (IEC 61131-3 timers TON/TOF/TP and event counters CTU/CTD/CTUD)
â”œâ”€â”€ HelpCatalog_Math.cpp     (Arithmetic, trigonometry, comparators, scale, clamp, complex coordinate conversions, FMA/FMS)
â””â”€â”€ HelpCatalog_Io.cpp       (Microcontroller GPIO %DIN/%DOUT, ADC/DAC, memory coils/registers %B/%F/%N/%C, tags, I2C/SPI, code blocks)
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
â”œâ”€â”€ VariablePanel.cpp              (Filter bar, scope combo navigation, add/edit/delete CRUD actions, status indicators)
â”œâ”€â”€ VariablePanel_ImportExport.cpp (TSV spreadsheet, CSV spreadsheet, and .variables.json batch interchange dialogs)
â””â”€â”€ VariableTableWidget.cpp        (High-density QTableWidget, Excel-style TSV clipboard copy/paste, keyboard navigation)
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
â”œâ”€â”€ BoardPanel.cpp           (Board selector, profile inspector, hardware capabilities, pin maps, discovery banner)
â”œâ”€â”€ BoardPanel_Telemetry.cpp (Resource budget meters, RAM workspace telemetry, timing analysis, Ed25519 signature, kept values)
â””â”€â”€ BudgetProgressBar.cpp   (Custom-painted CAD budget gauge, three-zone RAM telemetry, drop-shadow typography)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`BoardPanel.cpp`** | Target hardware board selector, live device discovery banner, capability badges, and CAD theme styling. | `setupUI`, `applyTheme`, `setProfile`, `showDiscoveredBoard`, `hideDiscoveredBanner` |
| **`BoardPanel_Telemetry.cpp`** | Real-time resource meter updates, unified RAM workspace budget tracking, timing analysis, Ed25519 signature verification, multi-rate cadence reporting, and the Kept Values meter (what the board keeps through a restart, from the compile result). | `updateUsage`, `updateTimingReport`, `updateSecurityStatus`, `updateMultiRateCadence`, `updateKeptValues`, `keptRoomBytes` |
| **`BudgetProgressBar.cpp`** | Custom QPainter CAD gauge with three-zone threshold colors, embedded typography, and drop-shadow overlays. | `paintEvent`, `setCustomText`, `setOverBudget` |

---

### Event Recorder & Waveform Viewer Architecture (`EventViewerDialog`)

`EventViewerDialog` provides multi-channel oscillography analysis and waveform inspection for hardware events. Graph plotting and multi-pane display management are modularized into `EventTabWidget`:

```
src/viewers/
â”œâ”€â”€ EventViewerDialog.h/.cpp (Session import/export, offline/live telemetry capture, event filtering, rate controls)
â”œâ”€â”€ EventTabWidget.h/.cpp     (Modular waveform displays, "+ Add Graph" dynamic plotting, marker synchronization, JSON state)
â””â”€â”€ WaveformPlotWidget.h/.cpp (OpenGL/QPainter oscillogram traces, signal selection, measurement cursors)
```


### Project & Schematic Serialization Architecture (`JsonSerializer`)

`JsonSerializer` handles persistent storage, format versioning, and project interchange. To decouple project-level document container management from sheet graph AST traversal, serialization is partitioned across two compilation units:

```
src/serialization/
â”œâ”€â”€ JsonSerializer.h             (Document schema, validation interface, and export definitions)
â”œâ”€â”€ JsonSerializer.cpp           (Project model container, board profile embedding, variables, SER/ER config, file I/O, validation)
â””â”€â”€ JsonSerializer_Graph.cpp     (Schematic graph traversal, node instantiation, pin/net serialization, module hierarchy expansion)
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
â”œâ”€â”€ BoardComms.h                (Serial state machine, packet definitions, and comms API)
â”œâ”€â”€ BoardComms.cpp              (Serial port lifecycle, live process image polling, register forcing, CRC16 slip framing, packet parser)
â””â”€â”€ BoardComms_Upload.cpp       (Firmware flashing, CLI `le` discovery, worker thread upload fallback, config slot activation, NACK diagnosis)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`BoardComms.cpp`** | Serial connection lifecycle, periodic telemetry polling timer, force I/O, pulse registers, CRC16 packet framing, slip framing parser, and packet dispatch. | `connectToPort`, `disconnectFromPort`, `setLiveMonitoringEnabled`, `forceIO`, `pulseRegister`, `buildPacket`, `processIncomingBytes`, `handleCompletePacket` |
| **`BoardComms_Upload.cpp`** | Microcontroller firmware upload via decoupled CLI (`le upload`) or background worker thread, user config slot selection/switching, and NACK diagnostic code translation. | `findCliExecutable`, `uploadProgramViaCli`, `uploadProgramViaThread`, `uploadProgram`, `activateSlot`, `activateSlotViaCli`, `uploadNackDescription` |
---

### Canvas Context Menu & Selection Operations Architecture (`NodeGraphicsScene`)

`NodeGraphicsScene` coordinates interactive CAD schematic manipulation, item selections, and connection routing. Contextual manipulation, layout alignments, uniform distribution, and clipboard workflows are modularized into a dedicated unit:

```
src/canvas/
â”œâ”€â”€ NodeGraphicsScene.h
â”œâ”€â”€ NodeGraphicsScene.cpp              (Canvas event dispatch, node addition/removal, wire drawing state machine, grid management, module isolation)
â””â”€â”€ NodeGraphicsScene_ContextMenu.cpp  (Selection alignment, uniform distribution, grid snapping, clipboard copy/cut/paste, module encapsulation)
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
â”œâ”€â”€ VariableParser.h                   (Internal Lexer/Parser declarations, TokenType enum, built-in function catalog)
â”œâ”€â”€ VariableEvaluator.h                (Evaluation result types, validation, topological evaluation public API)
â”œâ”€â”€ VariableEvaluator_Parser.cpp       (Lexical tokenizer, Pratt/recursive-descent expression parser, built-in math/trig library)
â””â”€â”€ VariableEvaluator.cpp              (Topological dependency sort, 3-state DFS cycle detection, `#CIRCULAR`/`#UNDEFINED` resolution, number formatting)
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
â”œâ”€â”€ DspPlotWidget.h
â”œâ”€â”€ DspPlotWidget.cpp                  (Bode magnitude/phase frequency responses, step response, transfer curves, stem impulse plots, mouse inspection)
â””â”€â”€ DspPlotWidget_Protection.cpp       (Overcurrent 51 TCC log-log curves, Differential 87 dual-slope restraint, Distance 21 Mho impedance circles)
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
â”œâ”€â”€ ApplicationOptionsDialog.h
â”œâ”€â”€ ApplicationOptionsDialog.cpp       (Dialog lifecycle, Autosave tab, General & Storage tab, Canvas & Grid tab, Acceleration tab, settings persistence)
â””â”€â”€ ApplicationOptionsDialog_Theme.cpp (Theme & Appearance tab, preset combo selection, color swatch buttons, live preview stylesheet, reset defaults)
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
â”œâ”€â”€ MarkdownRenderer.cpp         (GFM markdown parser, alert boxes, headers, lists, code blocks, math typography)
â””â”€â”€ MarkdownRenderer_Mermaid.cpp (Mermaid flowchart AST parsing, directional layouts LR/TD, node shapes, theme tables)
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
â”œâ”€â”€ ModuleDefinitionDialog.cpp       (Dialog lifecycle, general tab, name/ID editing, tab orchestration, validation)
â””â”€â”€ ModuleDefinitionDialog_Ports.cpp (Boundary port tables, parameter tables, row addition, deletion, and reordering)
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
â”œâ”€â”€ ProjectModel.cpp               (Core model lifecycle, graph and module collections, modification tracking, pin debounce/aliases)
â””â”€â”€ ProjectModel_Serialization.cpp (NVRAM byte calculation, VariantMap serialization/deserialization, disk save/load)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`ProjectModel.cpp`** | Project metadata accessor/mutator methods, graph list management, reusable module definitions, debounce and pin alias maps. | `setProjectInfo`, `addGraph`, `removeGraph`, `addModule`, `removeModule`, `setPinAliases`, `setPinDebounceOverrides` |
| **`ProjectModel_Serialization.cpp`** | Project graph JSON tree serialization, and atomic file persistence. | `toVariantMap`, `fromVariantMap`, `saveToFile`, `loadFromFile` |

---

### Transient Event Recording & Waveform Architecture (`EventViewerDialog`)

`EventViewerDialog` visualizes multi-channel oscillography waveforms captured during system trips and transient events. The board records them, and `EventRecordReader` downloads them over the serial protocol. The viewer is partitioned into:

```
src/viewers/
â”œâ”€â”€ EventViewerDialog.cpp         (UI layout, device polling timer, channel selection, tab lifecycle)
â”œâ”€â”€ EventViewerDialog_Board.cpp   (Records from the board: names, values, arming, status line)
â””â”€â”€ EventViewerDialog_Session.cpp (Simulated waveform capture synthesis, JSON session file export/import, file dialog interaction)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`EventViewerDialog.cpp`** | Event list and signal table synchronization, tab bar docking, and poll interval adjustment. | `setupUi`, `openEventInTab`, `closeEventTab`, `updateEventsListUI` |
| **`EventViewerDialog_Board.cpp`** | Turns a record into named signals. Names come from the project, if its compiled levels are the ones that the board reports. | `pollDevice`, `onRecordRead`, `eventFromRecord`, `onArmClicked`, `boardState` |
| **`EventViewerDialog_Session.cpp`** | Multi-channel transient waveform synthesis across digital and analog channels, complete session JSON persistence (events, signals, tabs, cursors), and offline session restore. | `triggerSimulatedEvent`, `exportSession`, `importSession`, `onExportClicked`, `onImportClicked` |
| **`comms/EventRecordReader.cpp`** | Reads the state of each level and its samples in pieces, asks again if a reply is lost, and arms only what has been read. | `poll`, `arm`, `handlePacket` |
| **`compiler/RecordedLevel.cpp`** | Which signals and which trigger each level has, by the marks on the sheets, and what the compiler made of them. | `recordedLevels`, `readCompiledLevels` |
| **`compiler/ElementExpansion.cpp`** | Writes elements that the compiler doesn't have as HDL blocks (Scale, the FIR filter, comparators with hysteresis, counters with PV, Reset, or Load wired). Wires the limits of a clamp and the alpha of a low-pass filter or derivative as constants, inverts XOR and NOT, and reports what can't work. | `expandElements`, `unsupportedElements`, `hasSafeOutputs` |
| **`compiler/CompilerNames.cpp`** | Translates the older type names that the IDE still uses (`CODE_BLOCK`) into those of the compiler (`HDL_BLOCK`). Signals have the same names in both. | `withCompilerNames` |

`test/SimulatedBoard.h` runs the real runtime and serial protocol in the same process. The self-tests and the guide's pictures use it.

---

### Sequence of Events Recording Architecture (`SerViewerDialog`)

The board notes the changes of the marked signals, and `SerReader` follows its list over the serial protocol. `SerViewerDialog` shows them. If the board has no list, the viewer compares process images instead and marks the times as the computer's. It is partitioned into:

```
src/viewers/
â”œâ”€â”€ SerViewerDialog.cpp         (UI layout, polling timer, clear and pause controls, changes seen by comparing process images)
â”œâ”€â”€ SerViewerDialog_Board.cpp   (Changes from the board: names, times, status line)
â””â”€â”€ SerViewerDialog_Session.cpp (NumericTableWidgetItem custom sorting, SerEventItem JSON persistence, table filtering, session export/import)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`SerViewerDialog.cpp`** | Filter bar and action buttons, polling timer, and the comparison of process images for boards without a list. | `setupUi`, `onLiveProcessImageReceived`, `onTogglePauseClicked`, `onRateChanged` |
| **`SerViewerDialog_Board.cpp`** | Turns changes into named rows. Names come from the project, if its compiled signals are the ones that the board reports. | `pollDevice`, `onChangesRead`, `findNames`, `boardState` |
| **`SerViewerDialog_Session.cpp`** | High-precision numeric sorting for sequence IDs and microsecond timestamps, search query and direction/type filtering, table cell population, and session file persistence. | `NumericTableWidgetItem`, `SerEventItem::toJson`, `SerEventItem::fromJson`, `populateTableRow`, `applyFilters`, `exportSession`, `importSession` |
| **`comms/SerReader.cpp`** | Asks for the changes after the last one it has, so that nothing is lost or doubled when a reply or the connection drops. Notices a restarted board and counts the changes that were replaced. | `poll`, `clearBoard`, `handlePacket` |
| **`compiler/SerProgram.cpp`** | Which signals are watched, by the marks on the sheets, and what the compiler made of them. | `serProgram`, `readCompiledSer` |

---

### Canvas Event Dispatch & Gesture Routing Architecture (`NodeGraphicsScene`)

`NodeGraphicsScene` coordinates interactive CAD gestures, connection creation, coordinate snapping, and visual debugging overlays. Its interactive event routing is partitioned into:

```
src/canvas/
â”œâ”€â”€ NodeGraphicsScene.cpp        (Core scene initialization, background grid rendering, selection tracking, alignment, module edit mode)
â””â”€â”€ NodeGraphicsScene_Events.cpp (Mouse/keyboard event routing, drag-drop handling, pin highlighting, connection gestures, overlay click toggling)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`NodeGraphicsScene.cpp`** | Grid rendering delegation (`GridRenderer`), coordinate snapping, alignment and distribution algorithms, clipboard cut/copy/paste, module editor entry/exit. | `drawBackground`, `snapToGrid`, `alignSelectedNodes`, `distributeSelectedNodes`, `copySelection`, `pasteAtPosition`, `setModuleEditMode` |
| **`NodeGraphicsScene_Events.cpp`** | Mouse press/move/release routing, connection drafting and target pin snapping (`ConnectionManager`), drag-drop MIME event validation, and SER/Event-Recorder overlay node click toggling. | `mousePressEvent`, `mouseMoveEvent`, `mouseReleaseEvent`, `keyPressEvent`, `dragEnterEvent`, `dragMoveEvent`, `dropEvent`, `onNodeClicked` |

---

### Application Configuration, Autosave & Export Architecture (`LogicElementsIDE`)

`LogicElementsIDE` orchestrates the top-level application lifecycle, CAD toolbars, dock widgets, and compilation pipeline. Its configuration and export workflows are partitioned into:

```
â”œâ”€â”€ LogicElementsIDE.cpp        (Main window lifecycle, tab coordination, undo/redo dispatch, zoom/pan controls, dock visibility)
â””â”€â”€ LogicElementsIDE_Config.cpp (Project settings dialog, board profile loading, autosave timer orchestration, C header/binary/disassembly export)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`LogicElementsIDE.cpp`** | Core window construction, central tab widget management, dock widget action binding, status bar notifications, and zoom/pan actions. | `LogicElementsIDE`, `~LogicElementsIDE`, `showPropertiesPanel`, `showBoardPanel`, `showVariablePanel`, `zoomIn`, `zoomOut`, `zoomFit` |
| **`LogicElementsIDE_Config.cpp`** | ProjectSettingsDialog modal lifecycle and board profile sync, user board configuration loading, autosave timer interval execution, recent project list management, and export/import delegation. | `openProjectSettings`, `loadBoardConfig`, `setupAutosaveTimer`, `performAutosave`, `openApplicationOptions`, `exportConfiguration`, `exportCHeader`, `exportDisassembly`, `importBinaryProgram` |


---

### Waveform Canvas & Signal Oscillography Architecture (`WaveformCanvas`)

`WaveformCanvas` provides high-speed vector oscillography rendering for multi-channel transient events, sequence recording, and telemetry waveforms. Its rendering pipeline is partitioned from `WaveformPlotWidget` into:

```
src/viewers/
â”œâ”€â”€ WaveformPlotWidget.cpp  (Plot container lifecycle, header bar, dynamic signal legend chips, color picker dialog, visibility toggles, JSON state)
â”œâ”€â”€ WaveformPlotWidget.h    (EventSignalData serialization, WaveformPlotWidget interface, canvas accessor)
â”œâ”€â”€ WaveformCanvas.cpp      (Oscillography vector rendering, dual analog/digital signal lanes, time grids, trigger badges, hover inspection)
â””â”€â”€ WaveformCanvas.h        (WaveformCanvas widget definition, signal mappings, drop events, hover time notification)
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
â”œâ”€â”€ ModuleNode.cpp        (Core module node lifecycle, definition binding, boundary pin synchronization, parameter overrides, variable evaluation)
â””â”€â”€ ModuleNode_Paint.cpp  (Interactive corner resize grips, aspect ratio / grid snapping, hover cursors, context menu dispatch, LINKED / MOD surface badges)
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
â”œâ”€â”€ VariableManager.cpp         (In-memory symbol tables, lexical scoping, hierarchical inheritance, evaluation resolution, name collision checks)
â””â”€â”€ VariableManager_Storage.cpp (Variables directory discovery, atomic file operations, JSON disk persistence, scheduled saving, batch export/import)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`VariableManager.cpp`** | In-memory registry, variable lookup by ID and name, active circuit/module context, hierarchical value resolution with instance overrides, and identifier validation. | `registerVariable`, `unregisterVariable`, `getVariable`, `resolveVariable`, `resolveVariableValue`, `validateVariableName`, `isVariableNameAvailable` |
| **`VariableManager_Storage.cpp`** | Safe directory creation in the user data folder, atomic JSON serialization, debounced 300 ms save scheduling, and batch JSON export/import with validation. | `saveVariables`, `scheduleSaveVariables`, `loadVariables`, `exportVariables`, `importVariables`, `getVariablesDirectory`, `ensureVariablesDirectory`, `getVariableFilePath` |

---

### Hardware Description Language Code Validation Architecture (`CodeBlockEditorDialog_Validation`)

`CodeBlockEditorDialog` allows industrial users to author custom HDL and C control algorithms. Its headless compilation harness, virtual testbed synthesis, and diagnostics formatting are partitioned into:

```
src/dialogs/
â”œâ”€â”€ CodeBlockEditorDialog.cpp            (Dialog modal lifecycle, tab layout, port tables, scoped variable explorer, theme application)
â””â”€â”€ CodeBlockEditorDialog_Validation.cpp (Virtual driver synthesis, scoped variable binding, headless compiler execution, diagnostic formatting)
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
â”œâ”€â”€ PropertiesPanel_Control.cpp (Core deterministic automation: timers, counters, latches, logic gates, comparators, arithmetic, scales, clamps, I2C/SPI)
â””â”€â”€ PropertiesPanel_Custom.cpp  (Reusable subcircuit modules, custom C/C++ board elements, HDL code block parameter editors)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`PropertiesPanel_Control.cpp`** | Timer preset times, counter presets, analog scaling formulas, saturation clamps, logic gate types, and serial bus master addresses. | `populateTimerProperties`, `populateCounterProperties`, `populateScaleProperties`, `populateClampProperties`, `populateComparatorProperties`, `populateLogicGateProperties` |
| **`PropertiesPanel_Custom.cpp`** | User module dimension editors (width/height/reset), parameter override tables with live type-specific editors, BSP custom element properties, and HDL code block action triggers. | `populateModuleProperties`, `populateCustomNodeProperties`, `populateCodeBlockProperties` |
---

### HDL Syntax Highlighting & Token Classification Architecture (CodeBlockHighlighter)

CodeBlockHighlighter decouples the lexical token classification and real-time syntax coloring engine from the line-numbered text editing container (CodeBlockTextEdit):

```
src/dialogs/
â”œâ”€â”€ CodeBlockTextEdit.h / .cpp       (QPlainTextEdit subclass, line number gutter widget, indent/dedent logic, brace matching, cursor highlighting)
â””â”€â”€ CodeBlockHighlighter.h / .cpp    (QSyntaxHighlighter subclass, keyword/type regex matching, built-in DSP/math primitives, scoped variables binding, theme coloring)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **CodeBlockTextEdit.cpp** | Line-numbered code gutter rendering, smart tab/backtab indentation, auto-closing delimiter pairs, type-through navigation, and cursor position tracking. | lineNumberAreaPaintEvent, lineNumberAreaWidth, handleReturn, handleTab, handleAutoClose, highlightCurrentLine |
| **CodeBlockHighlighter.cpp** | Real-time lexical analysis across C/HDL keywords (wire, eg, complex), built-in math/DSP functions (sin, clamp, polar2rect), phasor member accessors (.real, .imag), comments, and dynamic in-scope project variable highlighting. | setupRules, setScopedVariables, setDarkMode, pplyTheme, highlightBlock |

---

### Element Documentation & Rich Tooltip Layout Architecture (MarkdownRenderer_Doc)

MarkdownRenderer transforms technical specifications into responsive, theme-styled rich HTML. Its element documentation layout and tooltip card generation are partitioned into:

```
src/utils/
â”œâ”€â”€ MarkdownRenderer.cpp         (GFM document parser, headings, tables, blockquotes, lists, alert badges, LaTeX math entity substitution, inline formatting)
â”œâ”€â”€ MarkdownRenderer_Mermaid.cpp (Mermaid flowchart AST parsing, directional layouts LR/TD, node shapes, theme tables)
â””â”€â”€ MarkdownRenderer_Doc.cpp     (Rich hover tooltip HTML cards, comprehensive element documentation view generator, operating equations, pin and baked parameter tables)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MarkdownRenderer.cpp** | Core GitHub-Flavored Markdown to rich HTML rendering, anchor slug generation, theme color mapping, and inline typography formatting. | 	oRichHtml, processInline, makeSlugs |
| **MarkdownRenderer_Doc.cpp** | High-density rich tooltip HTML cards for canvas elements, comprehensive element documentation view generation with ANSI standard badges, operating equations, pin tables, baked runtime state properties, and lowered bytecode examples. | enderRichTooltip, enderElementHtml |

---

### Subcircuit User Library & Filesystem Persistence Architecture (ModuleWorkspaceController_Library)

ModuleWorkspaceController manages module instance placement, tab lifecycle, and subcircuit editing. Its persistent "My Modules" filesystem library operations are partitioned into:

```
src/controllers/
â”œâ”€â”€ ModuleWorkspaceController.cpp         (Module instance instantiation, pin connection binding, subcircuit tab switching, selection collapse, make-unique cloning)
â””â”€â”€ ModuleWorkspaceController_Library.cpp (Persistent "My Modules" directory discovery, variable containment conversion, JSON serialization, duplicate prompts, module deletion)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ModuleWorkspaceController.cpp** | Creating module instances on canvas, wiring pin connections, subcircuit tab lifecycle, collapsing selected nodes into modules, and make-unique subcircuit cloning. | createModuleInstance, setupModuleNodeConnections, openModuleEditor, createModuleFromSelection, onModuleMakeUnique |
| **ModuleWorkspaceController_Library.cpp** | Resolving the modules folder of the user data, sanitizing module filenames, converting referenced global project variables into internal module variables for self-containment, saving .module.json files, updating palette categories, and deleting modules from disk. | saveModuleToMyModules, deleteMyModule |

---

### Module Definition Modal Validation & Graph Pin Synchronization Architecture (ModuleDefinitionDialog_Validation)

ModuleDefinitionDialog allows users to configure module metadata, interface pins, and parameters. Its modal validation and boundary pin synchronization algorithms are partitioned into:

```
src/modules/
â”œâ”€â”€ ModuleDefinitionDialog.cpp            (Dialog modal lifecycle, tab widget construction, General/Boundary Ports/Parameters layout)
â”œâ”€â”€ ModuleDefinitionDialog_Ports.cpp      (Port row addition, deletion, vertical reordering, parameter row operations)
â””â”€â”€ ModuleDefinitionDialog_Validation.cpp (Module name validation, duplicate port name checks, parameter type checking, NodeGraph boundary pin synchronization, instance change notifications)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ModuleDefinitionDialog.cpp** | General settings, Boundary Ports table, and Parameters table layout construction, dialog acceptance dispatch. | setupUI, loadFromDefinition, onAccept |
| **ModuleDefinitionDialog_Validation.cpp** | Validating module name uniqueness, detecting duplicate input/output pin identifiers, validating parameter syntax and default values, matching and synchronizing boundary PortInputNode/PortOutputNode elements in the underlying NodeGraph, and emitting moduleChanged. | alidateAndSave |

---

### Variable Spreadsheet Action Dispatch & Filtering Architecture (VariablePanel_Actions)

VariablePanel provides an Excel-like interface for managing scoped project, circuit, and module variables. Its user action handling and cell modification pipeline are partitioned into:

```
src/panels/
â”œâ”€â”€ VariablePanel.cpp              (Widget UI construction, toolbar layout, column header formatting, table row result evaluation)
â”œâ”€â”€ VariablePanel_ImportExport.cpp (Batch TSV, CSV, and JSON import/export, file dialog interaction)
â””â”€â”€ VariablePanel_Actions.cpp      (Variable and parameter addition slots, deletion prompts, cell changed validation, result copying, real-time query search filtering)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **VariablePanel.cpp** | Spreadsheet table initialization, sizing and column stretching, active circuit/module context synchronization, and row evaluation result formatting. | setupUI, populateTable, updateRowResults, setActiveContext, efreshVariables |
| **VariablePanel_Actions.cpp** | Adding scoped variables with auto-numbering, adding module parameters, deleting variables with confirmation, in-place cell editing with identifier validation and duplicate detection, double-click result copying to clipboard, and instant search query row filtering. | onAddVariable, onAddParameter, onDeleteVariable, onCellChanged, onTableDoubleClicked, onSearchTextChanged |

---

### Element Property Inspection Dispatch Architecture (PropertiesPanel_Dispatch)

`PropertiesPanel_Dispatch` decouples runtime element type discrimination, table row construction, and specialized property routing out of `PropertiesPanel`:

```
src/panels/
├── PropertiesPanel.cpp            (Panel lifecycle, header layout, cell change dispatch, live signaling)
├── PropertiesPanel_Dispatch.cpp   (Dynamic element type discrimination, populateTable routing, I/O, registers, modules, regions)
├── PropertiesPanel_Builders.cpp   (Property builder dispatch catalog across 78 element types, generic fallback, pin summary)
├── PropertiesPanel_Hardware.cpp   (Hardware I/O pins, digital/analog channels, registers, tags, constants)
├── PropertiesPanel_Control.cpp    (Timers, counters, arithmetic, logic gates, latches, scale, clamp, bus, vars, code block)
├── PropertiesPanel_Custom.cpp     (Reusable subcircuit modules, custom C/C++ board elements, HDL code block parameter editors)
├── PropertiesPanel_Dsp.cpp        (DSP filters, LPF/Biquad plots, interactive FIR windowed designer, moving averages, LUT 1D)
└── PropertiesPanel_Protection.cpp (SER/Event recorder, PID, Overcurrent 51, Diff 87, Dist 21, Phasors, FreqEst, PhaseComp)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel.cpp** | Panel lifecycle, compact header widget, dynamic property cell change dispatcher, and property mutation signaling. | setupUI, ebuildPanel, updateProperties, clearProperties, onCellChanged, 
otifyNodeChanged |
| **PropertiesPanel_Dispatch.cpp** | Element type routing for hardware I/O (DigitalInputNode, DigitalOutputNode, AnalogInputNode, AnalogOutputNode, PortInputNode, PortOutputNode), constants (ConstantNode), registers (BoolRegisterNode, IntRegisterNode, FloatRegisterNode, ComplexRegisterNode), subcircuit modules (ModuleNode), boundary regions (RegionNode), common title identification, predicate builders, generic fallback, and SER/Event recorder configuration. | populateTable |

---

### Target Communications Packet Decoding Architecture (BoardComms_Packet)

`BoardComms_Packet` encapsulates the complete packet decoding engine, real-time bitstream unpacking, and firmware upload acknowledgment state machine out of `BoardComms`:

```
src/comms/
├── BoardComms.h          (Serial state machine, packet definitions, and comms API)
├── BoardComms.cpp        (Serial port lifecycle, live process image polling, register forcing, CRC16 slip framing, streaming parser)
├── BoardComms_Packet.cpp (Complete packet decoding, process image bitstream unpacking, timing report parsing, upload ACK/NACK state machine)
└── BoardComms_Upload.cpp (Firmware flashing, CLI le discovery, worker thread upload fallback, config slot activation, NACK diagnosis)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **BoardComms.cpp** | Serial connection lifecycle, periodic telemetry polling timer, force I/O, pulse registers, CRC16 packet framing, slip framing parser, and command dispatch. | connectToPort, disconnectFromPort, setLiveMonitoringEnabled, orceIO, pulseRegister, uildPacket, processIncomingBytes, queryCapabilities |
| **BoardComms_Packet.cpp** | Handling complete packets (handleCompletePacket), decoding target capabilities (CMD_CAPS_DATA), custom peripheral node definitions (CMD_CUSTOM_NODES_DATA), unpack bitstream from unified RAM process image and timing reports (CMD_IMAGE_DATA), advancing chunked firmware upload / CRC32 verification / slot activation / auto-run (CMD_ACK), and translating error codes (CMD_NACK). | handleCompletePacket |

---

### Node Palette Item Generation & Guard Filtering Architecture (NodePalettePanel_Tree)

`NodePalettePanel_Tree` decouples palette category tree population, target board feature guard filtering, and project subcircuit module tree synchronization out of `NodePalettePanel`:

```
src/panels/
├── NodePalettePanel.h / .cpp       (Dock widget container, search edit, filter pill buttons, tree widget layout, drag-and-drop startDrag)
└── NodePalettePanel_Tree.cpp       (Category generation, node item construction, feature guard filters, search query filtering, module sync)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **NodePalettePanel.cpp** | Palette container UI construction, search edit, guard filter buttons (DSP, Protection, Analog, Complex), and custom tree drag initiation. | setupUI, populateNodeTree, setScene, setProjectModel, setBoardProfile |
| **NodePalettePanel_Tree.cpp** | Category item sorting, element node creation with rich tooltip documentation cards, board feature guard filtering (LE_ENABLE_DSP, LE_ENABLE_PROTECTION, LE_ENABLE_ANALOG, LE_ENABLE_COMPLEX), instant search query text filtering across categories and children, item double-click scene placement, and project subcircuit module tree synchronization. | efreshProjectModules, ddCategory, ddNodeType, updateFilterButtons, onFilterToggled, isNodeAllowedByGuardFilters, ilterNodes, onSearchTextChanged, onItemDoubleClicked, onItemClicked |

---

### Target Hardware Upload & SIL Simulation Architecture (HardwareController_Upload)

`HardwareController_Upload` encapsulates firmware binary upload preflight checks, running slot conflict detection, bytecode packaging, and Software-in-the-Loop (SIL) simulation execution out of `HardwareController`:

```
src/controllers/
├── HardwareController.h / .cpp         (Toolbar button states, connection lifecycle, slot resolution, PLC start/stop/reset, live monitoring)
└── HardwareController_Upload.cpp       (Preflight verification, running slot conflict prompts, upload orchestration, SIL subprocess simulation)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **HardwareController.cpp** | Microcontroller serial connection management, target slot resolution, active running slot detection, PLC execution controls (run/stop/reset), toolbar enabled/disabled states, live process image update dispatch to scene pins, and serial CLI monitor. | setContext, updateHardwareToolbarState, efreshPorts, connectOrDisconnect, queryBoard, unPLC, stopPLC, esetPLC, 	oggleLiveMonitoring, esolveTargetSlot, isTargetSlotRunning, onCommsConnected, onCommsDisconnected, onCapsReceived, onProcessImageUpdated |
| **HardwareController_Upload.cpp** | Preflight circuit compilation, binary verification, warning prompts when targeting an actively running microcontroller slot with confirmation requirement, progress bar binding, upload initiation via BoardComms, and headless Software-In-The-Loop desktop simulation (le sim) with real-time stdout/stderr capture and temporary binary lifecycle cleanup. | uploadCircuit, unSilSimulation |

---

### Digital Signal Processing FIR Filter Design Architecture (FirFilter_Design)

`FirFilter_Design` decouples digital signal processing filter synthesis, window generation algorithms, and gain normalization out of `LogicNodes_Dsp`:

```
src/elements/
├── LogicNodes_Dsp.h / .cpp  (LPF, Biquad, Moving Average, Rate Limiter, Deadband, Washout, Peak Detector, RMS, Median, Derivative, Zero Crossing, LUT 1D, Totalizer, Min/Max Hold nodes)
└── FirFilter_Design.cpp     (Windowed-sinc FIR synthesis, Hamming/Hann/Blackman/Rectangular windows, Type I symmetry, DC/center gain normalization)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **LogicNodes_Dsp.cpp** | DSP element node instantiation, pin specifications, properties getters/setters, FIR taps and coefficient string serialization. | 	aps, setTaps, coefficients, setCoefficients, parsedCoefficients, setParsedCoefficients, ilterType, setFilterType, cutoffHz, setCutoffHz, cutoff2Hz, setCutoff2Hz, windowType, setWindowType |
| **FirFilter_Design.cpp** | Mathematical windowed-sinc synthesis: ideal lowpass prototype sinc calculation, highpass delta-lowpass subtraction, bandpass dual-cutoff subtraction, bandstop notch calculation, window application (Hamming $\alpha=0.54$, Hann, Blackman 3-term, Rectangular), Type I odd-tap symmetry enforcement for highpass/bandstop filters to prevent Nyquist zero, and DC / center frequency unity gain calibration. | FirFilterNode::designFilter |

---

### Board Profile Pin Mapping & Address Normalization Architecture (BoardProfile_Pins)

`BoardProfile_Pins` decouples pin assignment tables, physical/logical address normalization, alias resolution, debounce timings, and I/O mode settings out of `BoardProfile`:

```
src/boards/
â”œâ”€â”€ BoardProfile.h / .cpp       (Target profile lifecycle, limits, feature guards, circuit capacity validation, user config discovery)
â”œâ”€â”€ BoardProfile_Serialization.cpp (JSON and .leconfig file serialization, schema translation)
â””â”€â”€ BoardProfile_Pins.cpp       (Pin mappings, address key normalization, alias resolution, debounce, hardware pin modes)
```

Every pin has two names: `PinInfo::boardAlias` comes from the config, and `PinInfo::alias` is the one in use. The project stores only the names that differ (`ProjectModel::pinAliases()`), and `LogicElementsIDE::useBoard()` applies them to every board that becomes the board of the project. Saved projects mark this with `pin_overrides_only`. Files without it have all names there, and loading tells them apart with the config of the board.

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **BoardProfile.cpp** | Target profile container, hardware resource budgets, capability guard checking, deterministic execution cycle timing budget model, and user config file directory scanning. | validateCircuit, fromCapsPayload, defaultConfigsDirectory, userConfigsDirectory, loadUserConfigs, saveUserConfig |
| **BoardProfile_Pins.cpp** | Address key normalization: every older spelling (`%I0`, `IN0`, `Input 0`, `%Q0`, `AIN0`, `%M0`, `%R0`) becomes the library's (`%DIN0`, `%DOUT0`, `%AIN0`, `%B0`, `%F0`), logical alias resolution, physical pin lookup, input debounce configuration, and electrical pin mode settings (Pull-Up, Push-Pull, Floating). | setPinMapping, normalizeAddressKey, setPinAlias, setPinDebounce, getPinDebounce, setPinMode, getPinMode, setAnalogPinMapping, getPinInfo, resolvePinAlias, getPinAlias, applyOverrides, nameOverrides, withoutOverrides, pinName |

---

### Target Hardware Panel Theme Styling & Discovered Hardware Architecture (BoardPanel_Theme)

`BoardPanel_Theme` decouples interactive UI styling, discovery banner actions, and active microcontroller slot selection out of `BoardPanel`:

```
src/boards/
â”œâ”€â”€ BoardPanel.h / .cpp       (Panel UI layout, resource meter creation, timing report labels, profile synchronization)
â”œâ”€â”€ BoardPanel_Telemetry.cpp  (Live telemetry updating, usage meter calculations, timing feasible badges, kept values)
â””â”€â”€ BoardPanel_Theme.cpp      (Dynamic theme palette styling, discovery banner orchestration, active slot switching menu)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **BoardPanel.cpp** | Scroll area layout, target hardware status group, resource meter widgets, execution timing display, and feature badge setup. | setupUI, setProfile, updateFeatureBadges |
| **BoardPanel_Theme.cpp** | Theme color propagation across group boxes, buttons, labels, and meters; detected hardware discovery banner display and dismissal; saving detected board profiles to user configs directory; and active execution slot dropdown selection menu. | applyTheme, refreshBoardSelector, showDiscoveredBoard, hideDiscoveredBanner, onApplyDiscoveredClicked, onSaveDiscoveredClicked, onSwitchSlotClicked |

---

### JSON Project Configuration Export & Validation Architecture (JsonSerializer_Export)

`JsonSerializer_Export` decouples project configuration export, circuit schema validation, and LogicElements JSON generation out of `JsonSerializer`:

```
src/serialization/
â”œâ”€â”€ JsonSerializer.h / .cpp       (Project serialization lifecycle, file reading/writing, project info JSON parsing)
â”œâ”€â”€ JsonSerializer_Graph.cpp     (NodeGraph, NodeBase, Pin, and Wire Connection serialization and deserialization)
â””â”€â”€ JsonSerializer_Export.cpp    (Standalone configuration export, schema validation, LogicElements JSON circuit export)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **JsonSerializer.cpp** | Core `.lep` project file read/write, document serialization, embedded board profile saving, SER/Event Recorder config, and module serialization. | serializeProject, deserializeProject, saveProjectToFile, loadProjectFromFile, serializeProjectInfo, deserializeProjectInfo |
| **JsonSerializer_Export.cpp** | Full configuration extraction across all graphs, validation checks for project and graph document structures with diagnostic error recording, file export, and standalone `.json` circuit compilation export via CircuitCompiler invocation. | exportConfiguration, exportGraphConfiguration, exportConfigurationToFile, exportLogicElementsJson, validateProjectJson, validateGraphJson, getValidationErrors, createConfigurationHeader, createNodeConfigurations, createConnectionConfigurations |

---

### Project History MRU & Autosave Orchestration Architecture (ProjectManager_History)

`ProjectManager_History` decouples most-recently-used (MRU) project history, autosave background triggers, and user directory persistence out of `ProjectManager`:

```
src/controllers/
â”œâ”€â”€ ProjectManager.h / .cpp        (Project lifecycle: newProject, openProject, saveProject, saveProjectAs, unsaved changes prompt)
â””â”€â”€ ProjectManager_History.cpp     (Recent projects MRU management, QSettings persistence, autosave timer, location memory)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ProjectManager.cpp** | User project actions, save confirmation dialog, tab widget cleanup, project model resets, scene deserialization synchronization, and file dialog interactions. | setContext, maybeSave, newProject, openProject, openProjectFile, saveProject, saveProjectAs |
| **ProjectManager_History.cpp** | Maintaining recent project file paths with MRU deduplication up to 10 entries, building dynamic QMenu action lists with keyboard accelerators, background periodic autosave timer management with disk quota pruning, and remembering last open/save directories. | recentProjects, addRecentProject, clearRecentProjects, updateRecentProjectsMenu, setupAutosaveTimer, performAutosave, lastOpenLocation, setLastOpenLocation, lastSaveLocation, setLastSaveLocation |

---

### Canvas Viewport Zoom Scaling & Pan Coordinates Architecture (NodeGraphicsView_Zoom)

`NodeGraphicsView_Zoom` decouples canvas zoom scaling limits, selection fitting, pan coordinate translations, and grid toggling out of `NodeGraphicsView`:

```
src/canvas/
â”œâ”€â”€ NodeGraphicsView.h / .cpp      (Viewport initialization, OpenGL hardware acceleration, FPS tracking, mouse/keyboard event dispatch)
â””â”€â”€ NodeGraphicsView_Zoom.cpp     (Zoom level bounding, fit-to-view calculations, pan centering, and grid visibility/snapping states)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **NodeGraphicsView.cpp** | Viewport construction, antialiasing flags, background rendering via NodeGraphicsScene, middle-click/space pan dragging, rubber band selection, FPS calculation, and hardware acceleration toggling. | setupView, wheelEvent, mousePressEvent, mouseMoveEvent, mouseReleaseEvent, keyPressEvent, drawBackground, recordInteraction, recordFrame, checkLowFpsCondition, simulateFpsForTest, setHardwareAcceleration |
| **NodeGraphicsView_Zoom.cpp** | Stepped zoom in/out with 0.1x to 5.0x bounds, zooming to fit all scene items or current selection bounding rect, 1:1 zoom reset, pan coordinate translation, scene center tracking, and grid visibility / snap-to-grid state propagation. | zoomIn, zoomOut, zoomFit, zoomToSelection, resetZoom, updateZoom, panTo, centerOnContent, updatePan, currentPan, setGridVisible, isGridVisible, setSnapToGrid, snapToGrid |

---

### Serial Bus Communication Elements Architecture (LogicNodes_Bus)

LogicNodes_Bus decouples synchronous/asynchronous microcontroller peripheral bus interfaces (I2CNode, SpiNode) out of LogicNodes_Protection:

```
src/elements/
├── LogicNodes_Protection.cpp    (Protective relaying: ANSI 51 Overcurrent, ANSI 87 Differential, ANSI 21 Distance, Symmetrical Components, Frequency Estimation, Phase Compensation, PID)
└── LogicNodes_Bus.cpp           (Hardware bus masters: I2C Master device addressing, registers, and clock rates; SPI Master CS pin, SPI modes, bus frequency)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **LogicNodes_Protection.cpp** | Protection relays, ANSI curves, complex phasor transforms, differential restraint boundaries, mho circles, and continuous PID control loops. | PidNode, OvercurrentNode, Phasor1PNode, Phasor3PNode, FreqEstNode, SymCompNode, Diff87Node, Dist21Node, PhaseCompNode |
| **LogicNodes_Bus.cpp** | I2C and SPI peripheral bus master elements, device address formatting, register offsets, transaction polling rates, SPI chip select routing, and clock speed negotiation. | I2CNode, devAddr, setDevAddr, reg, setReg, speed, setSpeed, pollRateMs, setPollRateMs, SpiNode, csPin, setCsPin, mode, setMode |

---

### Module Definition JSON Serialization & Validation Architecture (ModuleDefinition_Serialization)

ModuleDefinition_Serialization decouples JSON serialization, deserialization, deep cloning, and schema validation out of ModuleDefinition:

```
src/modules/
├── ModuleDefinition.h / .cpp             (Module definition runtime container, port and parameter binding, internal graph synchronization)
└── ModuleDefinition_Serialization.cpp    (JSON schema generation, parsing, deep cloning, and port/parameter validation)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ModuleDefinition.cpp** | Subcircuit module definition container, port lists, parameter lists, internal variable references, graph synchronization, and timestamp mutation tracking. | ModuleDefinition, ~ModuleDefinition, setGraph, syncFromGraph, parameters, addParameter, removeParameter, hasParameter, getParameter, moduleVariables, addModuleVariable, hasModuleVariable, getModuleVariable, updateModified |
| **ModuleDefinition_Serialization.cpp** | Full .toJson / .fromJson JSON document serialization for user modules, recursive parameter/variable export, deep cloning with UUID generation, and pin name duplicate validation checks. | clone, toJson, fromJson, isValid, validationErrors |

---

### Memory Register & Constant Element Properties Architecture (PropertiesPanel_Registers)

PropertiesPanel_Registers decouples hardware memory registers and constant element property forms out of PropertiesPanel_Hardware:

```
src/panels/
├── PropertiesPanel_Hardware.cpp    (Physical target board I/O pin properties: digital inputs/outputs, analog inputs/outputs, and sub-sheet ports/tags)
└── PropertiesPanel_Registers.cpp   (Volatile memory registers: Bool, Int, Float, Complex registers; Constant literal and expression editors)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Hardware.cpp** | Physical board I/O pin channels, aliases, debounce timing, safe output state, and sub-sheet Port/Tag publishers/subscribers. | populateTagProperties, populatePortInputProperties, populatePortOutputProperties, populateDigitalInputProperties, populateDigitalOutputProperties, populateAnalogInputProperties, populateAnalogOutputProperties |
| **PropertiesPanel_Registers.cpp** | Memory register aliases, header synchronizations, constant data types (Boolean, Integer, Float), live value editing, and scoped variable expression bindings (@VAR). | populateBoolRegisterProperties, populateIntRegisterProperties, populateFloatRegisterProperties, populateComplexRegisterProperties, populateConstantProperties |

---

### DSP Mathematical Response & Simulation Architecture (DspPlotWidget_Compute)

DspPlotWidget_Compute decouples frequency response calculations, transfer curves, and transient step simulations out of DspPlotWidget:

```
src/panels/
├── DspPlotWidget.h / .cpp           (Widget viewport lifecycle, hover crosshairs, size policies, and vector curve rendering)
├── DspPlotWidget_Protection.cpp    (ANSI protection curve plotting: 51 inverse-time, 87 dual-slope restraint, 21 mho circle)
└── DspPlotWidget_Compute.cpp       (FIR/Biquad frequency response math, PID step response, lowpass/washout impulse, and rate limiter curves)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **DspPlotWidget.cpp** | Viewport paint events, vector curve styling, coordinate remapping, hover tracking, crosshair inspection, and stem plot rendering. | clearPlot, mouseMoveEvent, leaveEvent, paintEvent, paintFrequencyResponse, paintTransferCurve, paintStepResponse, paintStemPlot |
| **DspPlotWidget_Compute.cpp** | Mathematical evaluation: 120-bin FIR DFT synthesis with -3dB cutoff detection, biquad second-order transfer function evaluation, numerical second-order plant simulation with PID feedback, deadband characteristics, and rate limiter slopes. | setFirData, setBiquadData, setTransferCurveData, setDeadbandData, setRateLimiterData, setPidStepResponse, setLpfStepResponse, setWashoutStepResponse, computeFirResponse, computeBiquadResponse, computePidResponse |

---

### Application Options Storage & Autosave Management Architecture (ApplicationOptionsDialog_Storage)

ApplicationOptionsDialog_Storage decouples autosave configuration tabs, user data paths, and disk quota pruning out of ApplicationOptionsDialog:

```
src/dialogs/
├── ApplicationOptionsDialog.h / .cpp          (Dialog lifecycle, general/canvas configuration tabs, GPU acceleration options, settings persistence)
├── ApplicationOptionsDialog_Theme.cpp         (Color palette customizer, preset themes, and live color swatch rendering)
└── ApplicationOptionsDialog_Storage.cpp       (Autosave tab construction, directory explorers, backup retention pruning, and storage statistics)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ApplicationOptionsDialog.cpp** | Multi-tab dialog frame, general settings, canvas preferences, OpenGL GPU acceleration selection, MSAA antialiasing, and dialog commit/cancel slots. | ApplicationOptionsDialog, setupUI, createGeneralTab, createCanvasTab, loadSettings, applySettings, accept, reject, onApplyClicked |
| **ApplicationOptionsDialog_Storage.cpp** | Autosave backup interval/retention UI, storage path displays, opening OS file explorer, user data folder redirection, backup pruning, batch deletion prompts, and disk consumption calculation. | createAutosaveTab, onOpenAutosavesFolder, onOpenUserDataFolder, onBrowseUserDataFolder, onResetUserDataFolder, onPurgeAutosaves, onClearAllAutosaves, refreshStorageStats |

---

### Microcontroller Target & Help Menu Controller Architecture (MenuActionManager_Microcontroller)

MenuActionManager_Microcontroller decouples physical target board programming, SIL simulation, runtime PLC execution controls, and documentation reference actions out of MenuActionManager:

```
src/controllers/
├── MenuActionManager.h / .cpp             (File, Edit, and View menu bars, alignment/distribution actions, and dock panel visibility toggles)
└── MenuActionManager_Microcontroller.cpp  (Microcontroller compile, upload to flash, SIL simulation, PLC start/stop/reset, and Help documentation actions)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MenuActionManager.cpp** | Project file lifecycle (New, Open, Save, Save As), canvas editing (Undo, Redo, Module creation, alignment, distribution, grid snap), View menus (Zoom In/Out/Fit, Grid style, Panels menu, Layer overlays). | createActions, setupFileMenuActions, setupEditMenuActions, setupViewMenuActions |
| **MenuActionManager_Microcontroller.cpp** | Target microcontroller management: circuit compilation (F7), firmware flash upload (F5), Software-in-the-Loop SIL simulation (F6), board configuration loading, PLC start/stop/reset commands; and Help menu documentation guides (F1 User Manual, Element Reference, DSP & Protection, Compiler, Platform, About). | setupMicrocontrollerMenuActions, setupHelpMenuActions |

---

### Hardware NVRAM Allocation & Telemetry Budget Architecture (EventRecorderPage_Budget)

EventRecorderPage_Budget decouples the memory footprint calculations (retained values checked with the library's `le_nvram_plan`, the rule a board uses itself) and project settings persistence out of EventRecorderPage:

```
src/boards/settings/
├── EventRecorderPage.h / .cpp       (Settings tab layout, trigger block tables, 3-level capture configuration, and SER channel tables)
└── EventRecorderPage_Budget.cpp     (NVRAM and RAM estimation, retentive memory calculation, SER ring buffer allocation, and project config persistence)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **EventRecorderPage.cpp** | Multi-level oscillography tab construction, trigger source signal summary, rate divider/sample length/pre-trigger spinboxes, and SER capacity UI. | EventRecorderPage, setupUI, levelRegistersTable, triggerTable, serRegistersTable |
| **EventRecorderPage_Budget.cpp** | Memory footprint calculation (NVRAM: retentive variables; RAM: waveform samples and the sequence of events), board allocation limit validation, real-time feasibility badges, and bidirectional project settings synchronization. | populateEventRecorderSettings, saveEventRecorderSettings, updateMemoryBudget |

---

### Element Documentation Navigation & Search Architecture (ElementDocDialog_Nav)

ElementDocDialog_Nav decouples category tree population, real-time search query filtering, documentation link dispatching, and heading anchor scrolling out of ElementDocDialog:

```
src/panels/
├── ElementDocDialog.h / .cpp   (Dialog lifecycle, top action bar, markdown HTML browser, clipboard copying, and theme styling)
└── ElementDocDialog_Nav.cpp    (Hierarchical guide/element tree construction, search filtering, external link dispatch, and heading slug scrolling)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ElementDocDialog.cpp** | Top search/action bar layout, split-pane layout, markdown text browser, clipboard text copying, external system viewer dispatch, and dynamic theme propagation. | ElementDocDialog, setupUI, showElement, showGuide, applyTheme, renderCurrentSelection, onOpenExternalClicked, onCopyClicked |
| **ElementDocDialog_Nav.cpp** | Hierarchical guide and 78-element catalog tree generation, fuzzy text search filtering, element type and markdown file tree selection, cross-reference anchor dispatch (`doc:`, `element:`, `.md`), and QTextDocument heading slug anchor scrolling. | populateNavTree, selectElementInTree, selectGuideInTree, onItemSelectionChanged, onSearchTextChanged, onAnchorClicked, scrollToHeadingOrAnchor |

---

### Sequence of Events & Transient Telemetry Properties Architecture (PropertiesPanel_Ser)

PropertiesPanel_Ser decouples Sequence of Events Recording (SER) edge-trigger inspection and multi-level Transient Event Recorder telemetry assignment out of PropertiesPanel_Protection:

```
src/panels/
├── PropertiesPanel_Protection.cpp  (Protective relaying: ANSI 51 Overcurrent, ANSI 87 Differential, ANSI 21 Distance, Symmetrical Components, Frequency Estimation, Phase Compensation, and PID control)
└── PropertiesPanel_Ser.cpp         (Sequence of Events Recording [SER] edge triggers, and Level 1/2/3 Transient Event Recorder channel assignments)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Protection.cpp** | Protective relay forms: ANSI 51 inverse-time curves, ANSI 87 dual-slope restraint boundaries, ANSI 21 mho circle reach, phasor estimators, sequence component transforms, and PID loops. | populatePidProperties, populateOvercurrentProperties, populateDiff87Properties, populateDist21Properties, populatePhasorProperties, populateFreqEstProperties, populatePhaseCompProperties |
| **PropertiesPanel_Ser.cpp** | Telemetry inspection: SER buffer monitoring checkbox, transition edge selection (rising, falling, both edges) for boolean registers and digital I/O, and multi-rate Transient Event Recorder channel masks (Level 1 fast 1 kHz, Level 2 medium, Level 3 slow). | populateSerAndEventRecorderProperties |

---

### Theme Catalog Presets & Custom Theme Storage Architecture (ThemeManager_Presets)

ThemeManager_Presets decouples built-in color preset palette definitions and persistent custom theme configuration storage out of ThemeManager:

```
src/styles/
├── ThemeManager.h / .cpp      (Singleton lifecycle, active theme resolution, runtime stylesheet synthesis, and theme change signal broadcasting)
└── ThemeManager_Presets.cpp   (Built-in theme preset catalog [VS Dark, VS Blue, Cyberpunk, Nordic Frost, Matrix, Solarized Dark, Studio Light] and QSettings custom theme storage)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ThemeManager.cpp** | Theme singleton instance, preset retrieval (`preset`, `hasPreset`), active theme application to target windows, and full QSS Qt stylesheet string generation for buttons, menus, tables, canvas, and dock widgets. | instance, ThemeManager, hasPreset, preset, applyTheme, applyCustomTheme, generateStyleSheet |
| **ThemeManager_Presets.cpp** | Catalog initialization of 7 high-contrast engineering palettes (surfaces, text, canvas, grid, pin data types: bool/int/float/complex, active wire), default theme fallback, and QSettings custom theme persistence. | initPresets, defaultTheme, loadCustomTheme, saveCustomTheme |

---

### Complex Arithmetic & Phasor Coordinate Transforms Architecture (LogicNodes_Complex)

LogicNodes_Complex decouples complex arithmetic operations and polar/rectangular phasor conversions out of LogicNodes_Math:

```
src/elements/
├── LogicNodes_Math.cpp      (Real floating-point arithmetic, clamp, scale, min/max, square root, powers, logs, trigonometry, and comparison operators)
└── LogicNodes_Complex.cpp   (Complex arithmetic [CADD, CSUB, CMUL, CDIV] and phasor polar/rectangular coordinate conversions [COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT])
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **LogicNodes_Math.cpp** | Real-valued scalar floating-point math: additions, subtractions, multiplications, divisions, negations, absolute values, limits (clamp, min, max), linear scale transformations, transcendentals (sqrt, pow, exp, log), trigonometric functions (sin, cos, tan, asin, acos, atan), and comparison checks (GT, LT, GE, LE, EQ, NE). | AddNode, SubtractNode, MultiplyNode, DivideNode, NegNode, AbsNode, MinNode, MaxNode, ClampNode, ScaleNode, SqrtNode, PowNode, ExpNode, LogNode, SinNode, CosNode, TanNode, AsinNode, AcosNode, AtanNode, CmpGtNode, CmpLtNode, CmpGeNode, CmpLeNode, CmpEqNode, CmpNeNode |
| **LogicNodes_Complex.cpp** | Complex algebra elements and AC phasor coordinate transforms: complex addition, subtraction, multiplication, and division; rectangular-to-polar and polar-to-rectangular conversions, and phase angle rotation. | CAddNode, CSubNode, CMulNode, CDivNode, Complex2PolarNode, Complex2RectNode, Rect2ComplexNode, Polar2ComplexNode, Rect2PolarNode, Polar2RectNode, PhasorShiftNode |

---

### Project Settings & Board Profile Lifecycle Architecture (ProjectSettingsDialog_Profiles)

ProjectSettingsDialog_Profiles decouples board profile loading, saving, configuration synchronization, live MCU queries, and page accessor delegations out of ProjectSettingsDialog:

```
src/boards/
├── ProjectSettingsDialog.h / .cpp         (Dialog lifecycle, main horizontal splitter styling, category navigation tree, and search query filtering)
└── ProjectSettingsDialog_Profiles.cpp     (Board profile loading, .leconfig file persistence, MCU live telemetry querying, page synchronizations, and setting accessors)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **ProjectSettingsDialog.cpp** | Dialog shell construction, category tree setup, page stacking, splitter resizing persistence, fuzzy search query filtering, and dialog accept/apply orchestration. | ProjectSettingsDialog, setupUI, accept, onApplyClicked, showEvent, onCategoryTreeItemChanged, onFilterTextChanged |
| **ProjectSettingsDialog_Profiles.cpp** | Board profile lifecycle: builtin vs. user profile switching (`onBoardComboChanged`), file persistence (`onLoadProfileClicked`, `onSaveProfileClicked`), live board hardware interrogation (`onQueryLiveClicked`), default restoration (`onRestoreDefaultsClicked`), custom node actions, and page accessor delegations (`projectName`, `scanRateHz`, `registersTable`, `variablesTable`, `serRegistersTable`, etc.). | populateAllPages, saveAllPages, onAddVariableClicked, onRemoveVariableClicked, onAddCustomNodeClicked, onEditCustomNodeClicked, onRemoveCustomNodeClicked, onImportCustomNodesClicked, onExportCustomNodesClicked, onBoardComboChanged, onLoadProfileClicked, onSaveProfileClicked, onQueryLiveClicked, onRestoreDefaultsClicked, projectName, projectVersion, projectDescription, selectedOptLevel, scanRateHz, safetyMarginPct, registersTable, tagsTable, variablesTable, analogOutputsTable, analogInputsTable, mainTabWidget, eventRecorderRegistersTable, eventRecorderTriggerTable, serRegistersTable |

---

### Serial Bus Master Property Inspection Architecture (PropertiesPanel_Bus)

PropertiesPanel_Bus decouples I2C Master and SPI Master peripheral communication property tables out of PropertiesPanel_Control:

```
src/panels/
├── PropertiesPanel_Control.cpp  (Timers [TON/TOF/TP], counters [CTU/CTD/CTUD], arithmetic, comparators, boolean logic gates, latches, triggers, and variables)
└── PropertiesPanel_Bus.cpp      (I2C Master device addressing, register hex offsets, bus speeds, SPI CS pin routing, clock speeds, and SPI modes)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Control.cpp** | PLC control element forms: timer preset time & resolution, counter preset counts & modes, arithmetic and comparison properties, logic gate input counts & inversion, and latches/triggers. | populateTimerProperties, populateCounterProperties, populateScaleProperties, populateClampProperties, populateComparatorProperties, populateArithmeticProperties, populateLogicGateProperties, populateLatchTriggerProperties, populateVariableProperties |
| **PropertiesPanel_Bus.cpp** | Serial communication master element forms: I2C device index, 7-bit/10-bit hardware slave address hex string, register offset byte spinbox with @VAR binding, bus transfer speeds (100k, 400k, 1M), SPI device index, CS GPIO pin selection, SPI modes (0-3: CPOL/CPHA), clock frequencies, and polling rate timers. | populateI2CProperties, populateSpiProperties |

---

### HDL Block Port & Scoped Variable Browser Architecture (CodeBlockEditorDialog_Ports)

CodeBlockEditorDialog_Ports decouples HDL block port definition tables, row mutation actions, and scoped variable table filtering out of CodeBlockEditorDialog:

```
src/dialogs/
├── CodeBlockEditorDialog.h / .cpp           (Dialog layout, splitters, code editor integration, document links, and theme styling)
├── CodeBlockEditorDialog_Validation.cpp    (Virtual compiler driver, syntax analysis, instruction count estimation, and diagnostics)
└── CodeBlockEditorDialog_Ports.cpp         (Dynamic input/output port tables, row additions/deletions, scoped variable browser, and search filter)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **CodeBlockEditorDialog.cpp** | Dialog window geometry, action button layouts, code editor text binding, documentation manual links, and live theme styling. | CodeBlockEditorDialog, blockTitle, setBlockTitle, setActiveScope, setupUI, applyTheme, onOpenDocs, code |
| **CodeBlockEditorDialog_Ports.cpp** | HDL port table population (`populateIo`), row insertions and deletions (`onAddInput`, `onRemoveInput`, `onAddOutput`, `onRemoveOutput`), QVariantMap port serialization (`inputs`, `outputs`), scoped variable inspection table population with data type & resolved values (`populateVariables`), and real-time case-insensitive search filtering (`onVariableSearchFilter`). | populateIo, populateVariables, onVariableSearchFilter, onAddInput, onRemoveInput, onAddOutput, onRemoveOutput, inputs, outputs |

---

### Canvas Grid Configuration & Theme Background Architecture (NodeGraphicsScene_Grid)

NodeGraphicsScene_Grid decouples canvas grid rendering, sizing, coordinate snapping geometry, and theme background invalidation out of NodeGraphicsScene:

```
src/canvas/
├── NodeGraphicsScene.h / .cpp         (Scene graph lifecycle, node/connection lifetime, selection manager, and overlay modes)
├── NodeGraphicsScene_ContextMenu.cpp  (Right-click canvas context menus, node alignment, distribution, and clipboard actions)
├── NodeGraphicsScene_Events.cpp       (SER and Event Recorder overlay telemetry modes, click routing, and level toggles)
└── NodeGraphicsScene_Grid.cpp         (Canvas grid visibility, step size, snap-to-grid coordinate calculations, grid styles [Lines, Points], and background painting)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **NodeGraphicsScene.cpp** | Scene graph root container: node registration and dereferencing, connection routing and destruction, selection bounds, module editing transitions, and state modification notifications. | NodeGraphicsScene, ~NodeGraphicsScene, addNode, removeNode, addConnection, removeConnection, clearSelection, getContentBounds, updateSelection, enterModuleEditMode, exitModuleEditMode, setModuleEditMode, loadModuleContent, saveModuleContent, handleModuleBoundaryNode, handleModuleBoundaryNodeRemoval |
| **NodeGraphicsScene_Grid.cpp** | Canvas visual workspace: grid visibility toggling, grid pitch scaling (8-64 px), snap-to-grid coordinate quantization math, grid visual styles (Lines, Points), full viewport background clearing with subcircuit module tinting, and theme background brush updates. | setGridVisible, setGridSize, setSnapToGrid, setGridStyle, gridStyle, snapToGrid, drawBackground, applyTheme |

---

### View Menu, Navigation & Dock Panel Actions Architecture (MenuActionManager_View)

MenuActionManager_View decouples View menu setup, zoom commands, grid configurations, overlay mode actions, viewer tool actions, and dock panel visibility toggles out of MenuActionManager:

```
src/controllers/
├── MenuActionManager.h / .cpp           (Controller lifecycle, File and Edit menu setup, action caching, and event wiring)
├── MenuActionManager_Microcontroller.cpp (Microcontroller target actions, compilation, upload to flash, desktop SIL, PLC start/stop/reset, and Help menu)
└── MenuActionManager_View.cpp            (View menu actions, zoom commands, grid styles, overlay modes, viewer shortcuts, and dock panel visibility)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MenuActionManager.cpp** | Controller construction, File menu creation (New, Open, Save, Save As, Project Settings, Custom Nodes, Binary / Header exports), and Edit menu creation (Undo, Redo, Module Exit, Alignments, Distribution). | MenuActionManager, setupFileMenuActions, setupEditMenuActions |
| **MenuActionManager_View.cpp** | View menu assembly: canvas zoom controls (`zoomIn`, `zoomOut`, `zoomFit`), grid visibility & snap toggles (`toggleGrid`, `toggleSnapToGrid`), radio action groups for grid rendering styles (Lines, Points, Lines & Points), exclusive layer overlay modes (Normal View, SER Overlay, Event Recorder Levels 1-3), standalone viewer dialog triggers (`openSerViewer`, `openEventViewer`), and docking panel visibility actions (`propertiesDockAction`, `nodePaletteDockAction`, `boardPanelAction`, `variablePanelAction`, `consoleDockAction`, `disasmDockAction`, `terminalDockAction`, `resetLayoutAction`). | setupViewMenuActions |

---

### AC Phasor Analysis & Frequency Estimation Property Inspection Architecture (PropertiesPanel_Phasors)

PropertiesPanel_Phasors decouples AC phasor analysis, frequency estimation, and phase compensation property forms out of PropertiesPanel_Protection:

```
src/panels/
├── PropertiesPanel_Protection.cpp  (Protective relaying: ANSI 51 Overcurrent, ANSI 87 Differential, ANSI 21 Distance, Symmetrical Components, and PID control)
└── PropertiesPanel_Phasors.cpp     (AC phasor analysis [Phasor1P, Phasor3P], frequency estimation [FreqEst], and phase compensation [PhaseComp])
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Protection.cpp** | Protective relay forms: ANSI 51 inverse-time curves, ANSI 87 dual-slope restraint boundaries, ANSI 21 mho circle reach, sequence component transforms, and PID closed-loop control. | populatePidProperties, populateOvercurrentProperties, populateDiff87Properties, populateDist21Properties |
| **PropertiesPanel_Phasors.cpp** | AC power system instrument forms: single-phase and three-phase phasor extraction parameters (nominal frequency, samples per cycle, self-sync tracking, filter windowing), dynamic frequency estimation configuration (tracking rate, deadband, hysteresis, nominal carrier rate), and transformer phase compensation parameters (vector group connection, zero-sequence elimination, ratio matching). | populatePhasorProperties, populateFreqEstProperties, populatePhaseCompProperties |

---

### Signal Conditioning & Non-Linear Property Inspection Architecture (PropertiesPanel_Conditioning)

PropertiesPanel_Conditioning decouples non-linear and time-domain signal conditioning property forms out of PropertiesPanel_Dsp:

```
src/panels/
├── PropertiesPanel_Dsp.cpp           (Frequency-domain digital filters: LPF, Biquad, FIR windowed designer, and moving averages)
└── PropertiesPanel_Conditioning.cpp  (Non-linear & time-domain signal conditioning: Rate Limiter, Deadband, Washout, Peak Detector, RMS, Median, Derivative, Zero-Crossing, 1D LUT, Totalizer, Min/Max Hold)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Dsp.cpp** | Frequency-domain filter forms: Low-Pass Filter cutoff frequencies, Biquad filter types and Q factor, interactive FIR filter designer modal launch, and moving average sample buffer size. | populateDspProperties |
| **PropertiesPanel_Conditioning.cpp** | Non-linear and time-domain signal conditioning element forms: rate limiter rising/falling slew rates, deadband width thresholds, washout filter time constants, peak detector decay modes, true RMS calculation windows, median filter window lengths, derivative time steps, zero-crossing threshold/hysteresis, 1D look-up table interpolation breakpoints, totalizer accumulation scale/reset, and min/max hold tracking modes. | populateConditioningProperties |

---

### Complex Math & Phasor Node Registration Architecture (RegisterComplexNodes)

RegisterComplexNodes decouples complex arithmetic and phasor coordinate transformation element registration out of RegisterMathNodes:

```
src/nodes/
├── RegisterMathNodes.cpp     (Real scalar arithmetic, powers, transcendentals, trigonometry, and comparison elements)
└── RegisterComplexNodes.cpp  (Complex algebra [CADD, CSUB, CMUL, CDIV] and phasor polar/rectangular coordinate conversions [COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT])
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **RegisterMathNodes.cpp** | Registration of real arithmetic (ADD, SUB, MUL, DIV, NEG, ABS, MIN, MAX, CLAMP, SCALE), transcendentals (SQRT, POW, EXP, LOG), trigonometric functions (SIN, COS, TAN, ASIN, ACOS, ATAN), and relational comparators (GT, LT, GE, LE, EQ, NE). | registerMathNodes |
| **RegisterComplexNodes.cpp** | Registration of complex arithmetic nodes (`CADD`, `CSUB`, `CMUL`, `CDIV`) and coordinate transformation nodes (`COMPLEX2POLAR`, `COMPLEX2RECT`, `RECT2COMPLEX`, `POLAR2COMPLEX`, `RECT2POLAR`, `POLAR2RECT`, `PHASOR_SHIFT`) with typed pins, category tagging ("Complex Math & Phasors"), and factory instantiation lambdas. | registerComplexNodes |

---

### Project Variable Table & Topological DAG Evaluation Architecture (VariablePanel_Table)

VariablePanel_Table decouples spreadsheet table population, hierarchical scope sorting, topological DAG evaluation, and live cell updates out of VariablePanel:

```
src/panels/
├── VariablePanel.h / .cpp           (Panel container lifecycle, toolbar controls, search bar, responsive layout modes, and scope context tracking)
├── VariablePanel_Actions.cpp        (Row action dispatch, add/remove variable buttons, cell edit committing, type selection, and parameter change notifications)
├── VariablePanel_ImportExport.cpp   (Batch TSV/CSV/.variables.json file importing, exporting, and validation)
└── VariablePanel_Table.cpp          (Spreadsheet table population, hierarchical scope sorting, topological DAG evaluation, and live row results)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **VariablePanel.cpp** | Variable panel widget container: toolbar layout, search filtering input, responsive display modes, active scope combo tracking, and panel size constraints. | VariablePanel, ~VariablePanel, setupUI, applyTheme, updateViewMode, searchFilter |
| **VariablePanel_Table.cpp** | Spreadsheet data presentation: table row population (`populateTable`), hierarchical scope sorting (Globals first, then Module scopes, then alphabetical ID), live expression evaluation via topological DAG resolution (`updateRowResults`), cyclic dependency detection, and cell visual styling (datatype badges, formatted values, and unit strings). | populateTable, updateRowResults |

---

### One Description per Element (`ElementSpec`)

An element with a description is written down once, in `src/elements/ElementSpecs_*.cpp`. Everything the IDE shows or saves for it comes from there:

```
src/elements/
├── ElementSpec.h                (ElementSpec, PinSpec, SettingSpec, SpecNode, and the ElementSpecs functions)
├── ElementSpec.cpp              (Lookup, saving for the compiler, board features, help page, SpecNode)
├── ElementSpecs_Protection.cpp  (DIRECTIONAL_67, RECLOSE_79, BREAKER_FAILURE_50BF, DISTANCE_21)
├── ElementSpecs_MathLogic.cpp   (math, comparators, gates, MUX, triggers, Latch, EVENT_REC_TRIG)
└── ElementSpecs_TimersSignals.cpp (timers, counters, signal blocks such as RATE_LIMITER, LUT_1D, TOTALIZER)
```

| What the IDE needs | Made from the description by |
| :--- | :--- |
| Palette entry | `NodeFactory::initializeDefaultNodes`, a loop over `ElementSpecs::all()` |
| Node on the canvas: pins, title, color, default settings | `SpecNode`. It looks its description up by its current type, because a node can switch type in its family (ADD to SUBTRACT). `titleOf` remakes the title when a setting in `titleFrom` changes |
| Loading a project | `NodeFactory::normalizeTypeId` finds a description by its type, its node type, or one of its `aliases` (`SUBTRACT`, `LE_CLAMP`) |
| Settings in the compiler's JSON | `ElementSpecs::writeSettings`, called first in `NodeBase::serializeToJson`. Each setting says when it goes out (`send`: if set, always, only if changed, never), under which name (`json`), and in which form (`format`). An older property name in `oldKeys` is read too. A default that isn't `stored` is used without being written into the node. The `save` hook writes what isn't one value per setting |
| Inspector rows | `PropertiesPanel::populateSpecProperties`. A row with `shown` appears only when that holds; `changesRows` rebuilds the rows when it changes |
| Help page and tooltip | `ElementSpecs::toDoc`, registered in `HelpManager::initializeCatalog` |
| Board features (protection, complex numbers) | `ElementSpecs::usesProtection` / `usesComplex`, used by the resource estimate and `CompilationController` |

What can't be described as data stays code, in the `before` and `after` maps of `PropertiesPanel_Builders.cpp`: the rows that switch an element to another type of its family (`populateArithmeticProperties`, `addComparisonRow`, `populateLogicGateProperties`), the plots (`addDistancePlot`, and `addRateLimiterPlot` and the others through `addSpecPlot`, which draws again whenever a setting changes), and the retentive row of the latch. The self-test `testElementSpecs` checks every description: palette, node, defaults within their range and choices, and help for each setting.

To add an element with a description: add its `ElementSpec` to an `ElementSpecs_*.cpp` file, then its section in `docs/ELEMENTS.md` and its tests. Elements without a description still use their own node class, registration, saving branch, inspector builder, and help entry.

---

### Protection & Control Node Registration Architecture (RegisterProtectionNodes)

RegisterProtectionNodes decouples ANSI protection and control relay element registration out of RegisterDspNodes:

```
src/nodes/
├── RegisterDspNodes.cpp         (Digital filters [LPF, BIQUAD, FIR], rate limiters, RMS, deadband, washout, peak detector, median filter, LUT 1D, totalizers)
└── RegisterProtectionNodes.cpp  (ANSI Protective Relays: OVERCURRENT_51, DIRECTIONAL_67, RECLOSE_79, BREAKER_FAILURE_50BF, DISTANCE_21, PHASOR_1P, PHASOR_3P, FREQ_EST, SYM_COMP, DIFF_87, DIST_21, PHASE_COMP)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **RegisterDspNodes.cpp** | Registration of DSP signal processing blocks: LPF, BIQUAD, FIR_FILTER, MOVING_AVG, RATE_LIMITER, RMS, DEADBAND, WASHOUT, DERIVATIVE, PEAK_DETECTOR, MEDIAN_FILTER, ZERO_CROSSING, LUT_1D, TOTALIZER, MIN_MAX_HOLD. | registerDspNodes |
| **RegisterProtectionNodes.cpp** | Registration of ANSI protection and control relay elements (`OVERCURRENT_51`, `PHASOR_1P`, `PHASOR_3P`, `FREQ_EST`, `SYM_COMP`, `DIFF_87`, `DIST_21`, `PHASE_COMP`) with typed pins, protection red badge colors (`#C62828`), and factory instantiation lambdas, plus every element that has a description (`DIRECTIONAL_67`, `RECLOSE_79`, `BREAKER_FAILURE_50BF`, `DISTANCE_21`). | registerProtectionNodes |

---

### Decoupled Element Documentation Catalogs Architecture (HelpCatalog_Protection & HelpCatalog_Dsp)

Replaced the monolithic `HelpCatalog_DspProt.cpp` by cleanly partitioning documentation definitions between power system protection relays and digital signal processing:

```
src/utils/
├── HelpCatalog_Protection.cpp  (Documentation for ANSI Protective Relaying, AC instruments, Fortescue sequences, and PID controllers)
└── HelpCatalog_Dsp.cpp         (Documentation for digital filters, signal conditioning, moving averages, RMS, and non-linear mathematical transforms)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **HelpCatalog_Protection.cpp** | Element documentation for protective relaying and AC power systems: ANSI 51 (Inverse Overcurrent), ANSI 87 (Transformer Differential), ANSI 21 (Mho Distance Zone), Grid / 81 (Frequency Estimator), Symmetrical Components (Fortescue decomposition), Phase Compensation (87T transformer matrices), Single-Phase and Three-Phase Phasor extractors, and industrial PID controllers. | initializeCatalogProtection |
| **HelpCatalog_Dsp.cpp** | Element documentation for digital signal processing: Low-Pass Filter, Biquad, FIR filter, Moving Average, Rate Limiter, true RMS, Deadband, Phasor Shift, Washout, Derivative, Peak Detector, Median Filter, Zero Crossing, 1D Look-Up Table, Totalizer, and Min/Max Hold. Includes backwards-compatible `initializeCatalogDspProt()` forwarder. | initializeCatalogDsp, initializeCatalogDspProt |

---

### Schematic Tag & Module Boundary Port Property Inspection Architecture (PropertiesPanel_Tags)

PropertiesPanel_Tags decouples schematic tag publishers/subscribers and hierarchical module boundary port property forms out of PropertiesPanel_Hardware:

```
src/panels/
├── PropertiesPanel_Hardware.cpp  (Bare-metal microcontroller I/O pins: DigitalInputNode, DigitalOutputNode, AnalogInputNode, AnalogOutputNode)
└── PropertiesPanel_Tags.cpp      (Schematic wire tags and hierarchical module boundary ports: TagNode, PortInputNode, PortOutputNode)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Hardware.cpp** | Physical MCU peripheral pin configuration: GPIO pin number/address, pull-up/pull-down resistor modes, debounce filtering, analog input scaling (Raw, Normalized 0-1, Engineering Units with min/max), and analog output drive parameters. | populateDigitalInputProperties, populateDigitalOutputProperties, populateAnalogInputProperties, populateAnalogOutputProperties |
| **PropertiesPanel_Tags.cpp** | Schematic tag and subcircuit port configuration: TagNode tag name, publisher/subscriber direction toggle, tag data type selection, port name, and module boundary data type binding. | populateTagProperties, populatePortInputProperties, populatePortOutputProperties |

---

### Edit Menu Actions, Undo/Redo & Layout Organization Architecture (MenuActionManager_Edit)

MenuActionManager_Edit decouples Edit menu actions, dynamic undo/redo text tracking, and canvas layout organization tools out of MenuActionManager:

```
src/controllers/
├── MenuActionManager.h / .cpp       (Controller lifecycle, File menu setup, action caching, and action coordinator)
├── MenuActionManager_Edit.cpp       (Edit menu actions, dynamic QUndoStack hooks, module edit exit, alignment suite, and grid distribution)
├── MenuActionManager_Microcontroller.cpp (Microcontroller target actions, compilation, upload to flash, desktop SIL, PLC start/stop/reset, and Help menu)
└── MenuActionManager_View.cpp       (View menu actions, zoom commands, grid styles, overlay modes, viewer shortcuts, and dock panel visibility)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MenuActionManager.cpp** | Coordinator construction and File menu creation (New, Open, Save, Save As, Board Profile load, Project Settings). | MenuActionManager, setupFileMenuActions, createActions |
| **MenuActionManager_Edit.cpp** | Edit menu action construction: dynamic Undo/Redo actions with `QUndoStack::undoTextChanged` and `redoTextChanged` hook updates, module edit exit action, alignment tools (Align Left, Right, Top, Bottom, Center Horizontally, Center Vertically), distribution tools (Distribute Horizontally, Distribute Vertically), and Snap to Grid action (`Ctrl+Shift+G`). | setupEditMenuActions |

---

### Central Reactive Signal-Slot Interconnect Architecture (LogicElementsIDE_Connections)

LogicElementsIDE_Connections decouples the central reactive signal-slot wiring of the main window out of LogicElementsIDE_Setup.cpp into a dedicated source unit:

```
src/
├── LogicElementsIDE_Setup.cpp        (Main window geometry, status bar, docks, toolbar initialization, menu bar assembly)
└── LogicElementsIDE_Connections.cpp  (Central reactive wiring across tabs, views, scenes, comms telemetry, compiler, variables, and modules)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **LogicElementsIDE_Setup.cpp** | UI widget layout, QDockWidget instantiation, menu bar and status bar construction, and toolbar population. | setupStatusBar, setupDockWidgets, setupPanelsMenu, createActions, setupToolBar, setupHardwareToolBar |
| **LogicElementsIDE_Connections.cpp** | Central signal-slot reactive interconnect: multi-sheet tab switching (`currentChanged`), scene selection synchronization, view coordinate tracking to status bar, compile error reporting to console panel, board comms telemetry / live timing reports, variable value synchronization, project modification tracking, and module change reload triggers. | setupConnections |

---

### Complex Arithmetic & Coordinate Conversions Documentation Architecture (HelpCatalog_Complex)

HelpCatalog_Complex decouples complex phasor arithmetic and polar/rectangular coordinate conversion documentation out of HelpCatalog_Math:

```
src/utils/
├── HelpCatalog_Math.cpp     (Real scalar arithmetic, clamping, scaling, absolute value, and transcendental functions)
└── HelpCatalog_Complex.cpp  (Complex phasor arithmetic [CADD, CSUB, CMUL, CDIV] and coordinate conversions [COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT])
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **HelpCatalog_Math.cpp** | Documentation for real scalar operations: Addition, Subtraction, Multiplication, Division, Linear Scaler, Clamp, Negate, Absolute Value, Min, Max, Square Root, Power, Exponential, Logarithms (natural & base-10), Trigonometric functions (sin, cos, tan, asin, acos, atan, atan2), and Fused Multiply-Add / Subtract (FMA, FMS). | initializeCatalogMath |
| **HelpCatalog_Complex.cpp** | Documentation for complex arithmetic & phasor representations: CADD, CSUB, CMUL, CDIV, COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, and POLAR2RECT with formula definitions and pin documentation. | initializeCatalogComplex |

---

### Numeric & Boolean Comparator Node Registration Architecture (RegisterComparatorNodes)

RegisterComparatorNodes decouples boolean comparator element registration out of RegisterMathNodes into a dedicated node registration unit:

```
src/nodes/
├── RegisterMathNodes.cpp        (Scalar arithmetic and transcendental math: ADD, SUB, MUL, DIV, NEG, ABS, MIN, MAX, CLAMP, SCALE, SQRT, POW, EXP, LOG, TRIG, FMA, FMS)
└── RegisterComparatorNodes.cpp  (Numeric and boolean comparators: CMP_GT, CMP_LT, CMP_GE, CMP_LE, CMP_EQ, CMP_NE)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **RegisterMathNodes.cpp** | Registration of floating-point arithmetic and trigonometric node types: ADD, SUB, MUL, DIV, NEG, ABS, MIN, MAX, CLAMP, SCALE, SQRT, POW, EXP, LOG, LOG10, SIN, COS, TAN, ASIN, ACOS, ATAN, ATAN2, FMA, FMS. | registerMathNodes |
| **RegisterComparatorNodes.cpp** | Registration of numeric relational comparators (`CMP_GT`, `CMP_LT`, `CMP_GE`, `CMP_LE`, `CMP_EQ`, `CMP_NE`) with typed inputs, boolean outputs, category tagging, and node creator lambdas. | registerComparatorNodes |

---

### Help Menu Actions & Documentation Architecture (MenuActionManager_Help)

MenuActionManager_Help decouples Help menu construction and documentation actions out of MenuActionManager_Microcontroller:

```
src/controllers/
├── MenuActionManager_Microcontroller.cpp  (Microcontroller target actions, compilation, upload to flash, desktop SIL, PLC start/stop/reset)
└── MenuActionManager_Help.cpp             (Help menu assembly, Getting Started Guide, Element Reference Guide, platform guides, docs folder, and About dialog)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **MenuActionManager_Microcontroller.cpp** | Microcontroller hardware commands: circuit compilation, flashing firmware, SIL simulation, board profile loading, binary program import, PLC run/stop/reset, and SER/event viewer dialog triggers. | setupMicrocontrollerMenuActions |
| **MenuActionManager_Help.cpp** | Help menu creation: User Manual (F1), Element Reference, DSP & Protection Guide, Modules Guide, Compiler Guide, Platform Guide, Custom Nodes Guide, Board Profiles Guide, docs folder explorer, and About LogicElements dialog. | setupHelpMenuActions |

---

### Logic Gate & Latch/Trigger Property Inspection Architecture (PropertiesPanel_Logic)

PropertiesPanel_Logic decouples boolean logic gate operations (AND/OR/XOR/NAND/NOR, arity, invert result) and latch/trigger configuration (SR/RS dominance, EventRecTrigger level/edge) out of PropertiesPanel_Control:

```
src/panels/
├── PropertiesPanel_Control.cpp  (IEC 61131-3 timers, counters, linear scaling, clamping, arithmetic data type, and variable property forms)
└── PropertiesPanel_Logic.cpp    (Boolean logic gates [operation switch, invert output, arity] and latch/trigger elements [dominance, edge, target level])
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **PropertiesPanel_Control.cpp** | Property editors for timers (TON, TOF, TP), counters (CTU, CTD, CTUD), numeric scaling / clamping, arithmetic data type selection, and global / scoped variable binding. | populateTimerProperties, populateCounterProperties, populateScaleProperties, populateClampProperties, populateComparatorProperties, populateArithmeticProperties, populateVariableProperties |
| **PropertiesPanel_Logic.cpp** | Property editors for boolean logic gates (AND, OR, XOR, NAND, NOR with dynamic operation switching, invert output toggle, dynamic pin count 2..16) and latches/triggers (SR/RS dominance, EventRecTrigger target level and trigger edge). | populateLogicGateProperties, populateLatchTriggerProperties |

---

### Help Subsystem & Documentation Launcher Architecture (LogicElementsIDE_Help)

LogicElementsIDE_Help decouples documentation launchers, contextual element help routing, and the About dialog out of LogicElementsIDE:

```
src/
├── LogicElementsIDE.cpp       (Application coordinator lifecycle, event filter, window state management, and tab bar layout)
└── LogicElementsIDE_Help.cpp  (User manual launcher, contextual element help, topic-specific architecture guides, docs directory opener, and About dialog)
```

| Compilation Unit | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **LogicElementsIDE.cpp** | Main window core: auto-load project state, window resize/key events, close confirmation, add-tab button positioning, and undo/redo dispatch. | closeEvent, resizeEvent, keyPressEvent, eventFilter, updateAddTabButtonPosition, createNewGraph, openGraph |
| **LogicElementsIDE_Help.cpp** | Documentation routing and dialog management: User Manual, contextual help (F1), Modules Guide, DSP & Protection Guide, Compiler Guide, Platform Guide, Custom Nodes Guide, Board Profiles Guide, local docs folder shell opening, and About dialog presentation. | openUserManual, openDocumentation, openModulesGuide, openDspProtectionGuide, openCompilerGuide, openPlatformGuide, openCustomNodesGuide, openBoardProfilesGuide, openDocsFolder, openAboutDialog |
