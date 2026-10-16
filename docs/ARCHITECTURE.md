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

`le_loader_validate()` checks the `LEB1` magic, version, resource bounds, all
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

`LogicElementsUI` provides the graphical CAD canvas, schematic editor, and embedded hardware workbench for the LogicElements platform. To ensure maintainability, rapid compilation, and clear separation of concerns, the primary window implementation is modularized across five focused translation units:

```
LogicElementsUI (QMainWindow)
├── LogicElementsUI.cpp           (Core lifecycle, project I/O, undo/redo snapshots, view & grid)
├── LogicElementsUI_Setup.cpp     (Actions, main/hardware toolbars, dock widgets, status bar, signal wiring)
├── LogicElementsUI_Hardware.cpp  (Circuit compilation, firmware upload, live telemetry, SIL simulation, comms)
├── LogicElementsUI_Modules.cpp   (Subcircuit extraction, module instances & editor tabs, overlays, region nodes)
└── LogicElementsUI_Nodes.cpp     (Canvas node placement, hardware I/O address allocation, pin alias sync, custom nodes)
```

### Modular Compilation Units

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`LogicElementsUI.cpp`** | Project file I/O (`.leproj`), autosave timer, undo/redo history snapshots, zoom/fit/grid display settings, theme switching, dialog invocation. | `newProject`, `openProject`, `saveProject`, `captureProjectSnapshot`, `restoreProjectSnapshot`, `undo`, `redo`, `setGridStyle` |
| **`LogicElementsUI_Setup.cpp`** | Menu and action generation, standard and hardware toolbars, dockable inspector layouts, status bar widgets, core Qt signal/slot connection matrix. | `createActions`, `setupToolBar`, `setupHardwareToolBar`, `setupDockWidgets`, `setupPanelsMenu`, `setupStatusBar`, `setupConnections` |
| **`LogicElementsUI_Hardware.cpp`** | Invocation of `CircuitCompiler`, UART firmware flashing (`BoardComms` / `le.exe`), hardware toolbar slots, live process-image telemetry polling, SIL simulation. | `compileCircuit`, `uploadCircuit`, `onConnectClicked`, `onQueryBoardClicked`, `onToggleLiveMonitoring`, `runSilSimulation`, `onProcessImageUpdated` |
| **`LogicElementsUI_Modules.cpp`** | Modular subcircuit extraction, module instance placement, module definition dialogs, multi-tab module editor sessions, edit mode visual overlays. | `createModuleInstance`, `openModuleEditor`, `closeModuleTab`, `onTabBarContextMenu`, `updateModuleEditorOverlay`, `createModuleFromSelection` |
| **`LogicElementsUI_Nodes.cpp`** | Interactive node instantiation on canvas, automatic hardware I/O address assignment (`%I`, `%Q`, `AIN`, `AOUT`, `%M`, `%R`, `%W`, timers), alias synchronization, custom node discovery. | `createNodeAtPosition`, `syncCustomNodesFromProfile`, `synchronizeAllNodeAliases`, `importCustomNodes`, `exportCustomNodes` |

---

### Properties Inspector Architecture (`PropertiesPanel`)

The `PropertiesPanel` dock widget provides real-time property inspection, parameter editing, and dynamic hardware binding across all node categories. To maintain low compilation latency and cohesive component design, its implementation is partitioned across four translation units:

```
PropertiesPanel (QWidget)
├── PropertiesPanel.cpp            (Core table widget, header layout, dispatch matrix, generic props, pin summaries)
├── PropertiesPanel_Hardware.cpp   (Hardware I/O pins, digital/analog channels, registers, tags, constants)
├── PropertiesPanel_Control.cpp    (Timers, counters, arithmetic, logic gates, latches, scale, clamp, bus, vars, code block)
└── PropertiesPanel_DspProt.cpp    (SER/Event recorder, PID, Overcurrent 51, Diff 87, Dist 21, Phasors, FreqEst, DSP filters)
```

| Module | Primary Responsibilities | Handled Elements & Key Methods |
| :--- | :--- | :--- |
| **`PropertiesPanel.cpp`** | Panel lifecycle, compact header widget, dynamic generic property fallback, pin summary, cell change dispatcher, and property mutation signaling. | `setupUI`, `rebuildPanel`, `populateTable`, `populateGenericProperties`, `populatePinSummary`, `onCellChanged`, `notifyNodeChanged` |
| **`PropertiesPanel_Hardware.cpp`** | Physical I/O and register configurations, address mapping, invert flags, debounce, scaling/calibration ranges, retentive flags. | `populateTagProperties`, `populatePortInputProperties`, `populatePortOutputProperties`, `populateDigitalInputProperties`, `populateDigitalOutputProperties`, `populateAnalogInputProperties`, `populateAnalogOutputProperties`, `populateBoolRegisterProperties`, `populateIntRegisterProperties`, `populateFloatRegisterProperties`, `populateComplexRegisterProperties`, `populateConstantProperties` |
| **`PropertiesPanel_Control.cpp`** | Discrete and arithmetic logic controls, preset times, accumulator limits, scale/clamp boundaries, bus peripheral definitions, variable scoping, and custom node/code block editors. | `populateTimerProperties`, `populateCounterProperties`, `populateScaleProperties`, `populateClampProperties`, `populateComparatorProperties`, `populateArithmeticProperties`, `populateLogicGateProperties`, `populateLatchTriggerProperties`, `populateI2CProperties`, `populateSpiProperties`, `populateVariableProperties`, `populateModuleProperties`, `populateCustomNodeProperties`, `populateCodeBlockProperties` |
| **`PropertiesPanel_DspProt.cpp`** | Digital signal processing, Sequence of Events Recording (SER), high-speed transient oscillography levels, protection elements, and power system estimation. | `populateSerAndEventRecorderProperties`, `populatePidProperties`, `populateOvercurrentProperties`, `populateDiff87Properties`, `populateDist21Properties`, `populatePhasorProperties`, `populateFreqEstProperties`, `populatePhaseCompProperties`, `populateDspProperties` |

---

### Circuit Compiler Architecture (`CircuitCompiler`)

`CircuitCompiler` bridges the visual CAD schematic graph into the target-independent `.lebin` bytecode container. The compiler subsystem separates schematic graph serialization from the core compilation and optimization pipeline:

```
CircuitCompiler
├── CircuitCompiler_GraphToJson.cpp (AST graph traversal, pin/net resolution, alias validation, circuit JSON formulation)
└── CircuitCompiler.cpp             (C compiler API bridge, options validation, module elaboration, disassembly, Ed25519)
```

| Module | Primary Responsibilities | Key Methods |
| :--- | :--- | :--- |
| **`CircuitCompiler_GraphToJson.cpp`** | Traverses graphical canvas nodes and connections, resolves pin data types and hardware addresses, maps variable and tag references, configures SER and oscillography buffers, and serializes the complete circuit into standardized LogicElements JSON. | `graphToJson` |
| **`CircuitCompiler.cpp`** | Orchestrates compilation workflows, executes hierarchical module elaboration (`elaborateModules`), validates scoped alias namespaces, interfaces with native `le_compiler` (`le_compile_json_ex`), generates interactive disassembly listings, validates CRC32 checksums, and signs bytecode using Ed25519 cryptography. | `compile`, `compileJson`, `elaborateModules`, `validateScopeAliases`, `disassemble`, `generateEd25519Keypair`, `computeCrc32` |
