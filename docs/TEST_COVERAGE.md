# Test Bench Coverage Matrix

This document is the coverage contract for the LogicElements test bench. It maps
every runtime subsystem and compiler feature to the test(s) that exercise it, so
a new feature or regression has a known home. Any opcode marked **RUN** is
executed on the VM (behavior asserted); **ASM** means the assembly-fixture suite
verifies correct opcode emission; **EMIT** means a compiler test proves the
circuit compiles into expected bytecode/state.

## Suites

| Suite | Binary | Assertions (current) | Focus |
| :--- | :--- | :--- | :--- |
| Runtime | `test_c_runtime.c` | 450 | opcode behavior, loader/CRC, comms, storage, CLI, pulses |
| Compiler | `test_compiler.cpp` | 47 tests | JSON -> bytecode pipeline, optimizer, aliases, gate decomposition, error paths |
| Assembly | `test_element_assembly.c` | 80 oracle rows | element -> opcode emission parity |

## Opcode coverage

| Opcode family | ASM | Compiler EMIT/RUN | Runtime RUN | Notes |
| :--- | :--- | :--- | :--- | :--- |
| MOVE / NOT / AND / OR | Y | Y | Y | truth tables + invert modifiers |
| XOR / NAND / NOR | Y | Y | Y | full truth tables |
| Multi-input gates (AND/OR/XOR/NAND/NOR) | Y | Y | Y | N=2..5 exhaustive truth + 0/1-input identity; left-fold -> N-1 instr |
| MUX | Y | Y | Y | scalar out=in_a; N-arity via test_mux_block |
| RTRIG / FTRIG | Y | Y | Y | rising/falling edge incl. re-arm |
| SR / RS | Y | Y | Y | set/reset dominance |
| TON / TOF / TP | Y | Y | Y | bake-in + heap binding |
| CTU / CTD / CTUD | Y | Y | Y | count up/down/dual, preset |
| MOVE_F..MAX_F | Y | Y | Y | div-by-0 guard, NaN, -0 sign |
| SCALE_F | Y | Y | Y | linear remap + clamp |
| CLAMP_F | Y | Y | - | block builtin |
| CADD/CSUB/CMUL/CDIV/MOVE_C | Y | Y | Y | LE_ENABLE_COMPLEX-gated |
| CMP_GT/LT/GE/LE/EQ/NE | Y | Y | Y | 1e-6 EQ, INVERT_OUT |
| PID | Y | Y | - | state bake-in |
| OVERCURRENT | Y | Y | Y | ANSI-51 curve + clear |
| Rect/Polar conversions (6) | Y | Y | Y | |
| PHASOR_1P | Y | Y | Y | DFT golden |
| PHASOR_3P | Y | Y | Y | 3x DFT golden (shared sync/freq) |
| FREQ_EST | Y | Y | Y | 81U/81O tracking + fallback + cadence |
| SYM_COMP | Y | Y | Y | seq 0/1/2 |
| DIST_21 | Y | Y | Y | Mho zone trip + baked reach |
| DIFF_87 | Y | Y | Y | N-input dual-slope |
| PHASE_COMP | Y | Y | Y | 33-transform |
| I2C / SPI | Y | Y | Y | startup code + mock bus |
| EXT_CALL | Y | Y | Y | sim fns 0x81..0x84 |
| BLOCK | Y | Y | Y | variable-arity dispatch |
| All 14 DSP ops | Y | Y | Y | compile + run per filter |

## Deep runtime coverage (expansion)

| Area | Test |
| :--- | :--- |
| CRC32 IEEE 802.3 | test_crc32_known_answers - known-answer 0xCBF43926, NULL/empty, bit-flip |
| Loader negatives | test_loader_negative_paths - magic/version/truncation/OOB (block/state/alias)/CRC/capacity |
| State-desc edges | test_loader_state_desc_edges - NONE/count-0 skip; timer bake-in; OOB index NULL |
| Kind-count hardening | le_rt_state declared-count bounds - OOB index -> NULL |
| Pulse semantics | test_pulse_duration_expiry + test_comms_pulse_command - arm/anchor/expiry, refresh, exhaustion, wire 0x41, const NACK |
| Comms negatives | test_comms_negative_paths - unknown cmd, oversize, OOB chunk, empty PROG_END |
| Edge/latch/compare | test_edge_latch_compare_opcodes + test_gates_mux_compare_opcodes |
| Float edge cases | test_float_edge_cases + test_scale_opcode_with_state |
| Inspector settings | Self-test of the IDE: changes every setting of 95 elements, and compares what the element does on the real runtime. Trip times of all overcurrent curves |
| Safe outputs | Self-test of the IDE: stop, start, and recognizing older firmware |
| Arena access | test_arena_boundary_access + test_arena_unaligned_reject |
| Storage integrity | test_storage_corrupt_slot - corruption detected, siblings isolated |
| CLI surface | test_cli_new_surface - force mnemonics, pulse durations, junk input |

## Compiler coverage (expansion)

| Area | Test |
| :--- | :--- |
| Hard error paths | test_json_error_paths (malformed JSON, non-object root) |
| Lenient-contract locks | test_net_error_paths (dangling/self-loop tolerated + defaults; unknown types emit 0 instr) |
| Alias validation | test_alias_error_paths (name length, unresolvable target, 33-alias table resolves) |
| Determinism | test_binary_determinism (byte-identical repeat compiles) |
| Header format | test_binary_header_fields (40-byte header, all count fields, rsvd==0) |
| Disassembly | test_disasm_content (%DIN/%DOUT/%F mnemonics + alias table) |
| Optimizer guards | test_dce_preserves_stateful + test_inversion_combinations |
| Full pipeline | test_integrated_pipeline_step (multi-scan DIN->TON->AND->DOUT + float->CMP->DOUT) |
| Capacity contract | test_register_limits_load_reject (compile ok, loader LE_ERR_CAPACITY) |
| Wire end-to-end | test_comms_upload_endtoend (compile -> PROG upload -> run -> GET_IMAGE) |

## LogicElements IDE Self-Test Suite

Integrated Qt UI self-tests run via `LogicElements-IDE --self-test` (or `--test`). As of the most recent build: **5,506 / 5,506 assertions pass (0 failed)**, in the suites below.

| # | Test Suite | Assertions | Scope |
| :--- | :--- | :--- | :--- |
| 1 | Node Creation & Pin Layout | ~30 | NodeBase ctor, pin count per type, bounding rects |
| 2 | Wire Routing & Connection | ~25 | WireItem routing, pin pairing, connection validity |
| 3 | Canvas Serialization (JSON) | ~40 | Round-trip circuit JSON save/load, node positions, connections |
| 4 | Compiler: Basic Logic | ~35 | AND/OR/NOT/XOR emit correct bytecode |
| 5 | Compiler: Timer Elements | ~30 | TON/TOF/TP preset baking, state image |
| 6 | Compiler: Counters | ~20 | CTU/CTD/CTUD preset baking |
| 7 | Compiler: Arithmetic | ~25 | ADD/SUB/MUL/DIV/SCALE emit, float path |
| 8 | Compiler: Comparison | ~18 | CMP_GT/LT/EQ/NE/GE/LE emit |
| 9 | Compiler: PID | ~15 | PID state baking, gain ordering |
| 10 | Compiler: DSP Filters | ~30 | LPF/BIQUAD/MOVING_AVG/RMS baking |
| 11 | Compiler: Protection Elements | ~30 | OVERCURRENT_51/DIFF_87/DIST_21/PHASOR_1P/PHASOR_3P/FREQ_EST |
| 12 | Compiler: Complex & Phasor | ~20 | CADD/CSUB/CMUL/CDIV/SYM_COMP/PHASE_COMP |
| 13 | Compiler: Tags & Registers | ~20 | DigitalIn/Out/AnalogIn/BoolReg/FloatReg wire names |
| 14 | Compiler: Capacity Limits | ~25 | Register count overflow, workspace overflow â†’ compile error |
| 15 | NodeFactory Registry | ~30 | All 78 registered types present, createNode, isValidNodeType |
| 16 | NodeFactory Palette | ~20 | getAvailableNodeTypes sort, category grouping |
| 17 | NodeFactory Metadata | ~25 | displayName, category, color, icon for key types |
| 18 | Properties Panel | ~30 | rebuildPanel for TON/PID/OVERCURRENT_51, field count, doc footer |
| 19 | Node Palette Panel | ~20 | Tree population, drag MIME type, right-click menu presence |
| 20 | Project Save / Load Round-Trip | ~45 | Full .leproj JSON: nodes, wires, canvas state, variables |
| 21 | Project Model Integration | ~30 | ProjectModel fields, slot count, embedded board profile |
| 22 | Compiler: Variable Bindings | ~18 | Variable references in TON preset, CONST value, SCALE in_max |
| 23 | Undo / Redo Stack | ~20 | Add/delete/move node undoable, redo restores |
| 24 | Multi-Select & Group | ~15 | Multi-select rubber band, group move, copy-paste |
| 25 | Canvas Zoom & Pan | ~10 | Zoom in/out bounds, pan offset persistence |
| 26 | Status Bar & Notifications | ~15 | Compile success/failure banner, error count label |
| 27 | System Log Dock | ~20 | Log lines appended, error highlight, dock visibility on failure |
| 28 | Board Panel & Profiles | ~35 | Built-in profiles: RP2040/RP2350/STM32, I/O limits, workspace |
| 29 | Compiler: Board Capability Guards | ~30 | DSP-disabled board rejects DSP circuits, analog cap enforced |
| 30 | Scan Rate / Timing Budget | ~12 | Compilation fails when scan rate violates timing budget |
| 31 | CLI Comms Delegation | ~15 | `le` path resolution, buildPacket CRC, upload paths |
| 32 | Host Comms: CRC & Packet Format | ~12 | computeCrc16 matches le_host_crc16, packet header fields |
| 33 | Dock Size Stability | ~20 | InspectorDock sizeHint/minimumSizeHint, user-resize persistence |
| 34 | Right-Column Dock Resize | ~21 | 340 px default, tab-switch stability, user adjustment to 410 px |
| 35 | Variable Property Bindings | ~33 | Live sync, compilation resolution, JSON round-trip |
| 36 | Host Comms & Board Profiles | ~27 | CRC, packet, upload paths, RP2350 profile fields |
| 37 | Tooltips, Docs & OVERCURRENT Dedup | **77** | Rich tooltips all 78 types, ElementDocDialog, OVERCURRENT alias, catalog coverage |
| 38 | Modular Units & Decomposition | **41** | EventTabWidget dynamic plotting & state serialization, TagNode publisher/subscriber sync & typed subclasses, BoardProfile_Serialization JSON round-trip, NodeBase_Paint watermark validation |
| 39 | Architectural Decomposition (Phase 2) | **49** | LogicNodes_Registers (%B/%F/%N/%C), LogicNodes_Constant (polymorphic types, @VAR binding), JsonSerializer_Graph round-trip, BoardComms_Upload (CLI resolution, NACK translation), BoardPanel_Telemetry (usage, timing, security, multi-rate, kept values) |
| 40 | Architectural Decomposition (Phase 3) | **66** | VariableParser recursive descent parser & VariableEvaluator topological cycles, DspPlotWidget_Protection TCC/87/21 curves, ApplicationOptionsDialog_Theme preset & swatch configuration, NodeGraphicsScene_ContextMenu alignment & clipboard, LogicElementsIDE_Views view synchronization & grid propagation |
| 41 | Architectural Decomposition (Phase 4) | **56** | NodeBase_Properties (@VAR bindings, SER triggers, Event Recorder masks, gate input arity, operator switching), MarkdownRenderer_Mermaid (Mermaid flowchart AST parsing, directional layouts LR/TD, node shapes, theme tables), VariablePanel_ImportExport (TSV/CSV/.variables.json batch import/export, UI context & size bounds), PropertiesPanel_Builders (property builder dispatch catalog across 78 element types, dynamic table population & reset), ModuleDefinitionDialog_Ports (boundary port tables, parameter tables, row addition, deletion, and reordering) |
| 42 | Architectural Decomposition (Phase 5) | **99** | ProjectModel_Serialization (NVRAM byte calculation, retentive nodes, SER & Event Recorder memory footprint, variant map serialization, file save/load), EventViewerDialog_Session (RecordedEventData JSON serialization, waveform telemetry synthesis, session export/import), SerViewerDialog_Session (SerEventItem JSON serialization, table filtering by address/alias/direction, session export/import), NodeGraphicsScene_Events (SER and Event Recorder overlay modes, click gesture routing, multi-level telemetry toggling), LogicElementsIDE_Config (autosave timer orchestration, recent projects history, project options and export integration) |
| 43 | Architectural Decomposition (Phase 6) | **49** | WaveformCanvas (oscillography vector rendering, dual analog/digital signal lanes, time grids, trigger badges, hover inspection), ModuleNode_Paint (interactive corner resize grips, aspect ratio / grid snapping, hover cursors, context menu dispatch, LINKED / MOD surface badges), VariableManager_Storage (variables directory, ensure path, atomic save/load, JSON export/import), CodeBlockEditorDialog_Validation (virtual drivers, compilation testbed, syntax diagnostics), PropertiesPanel_Custom (custom node BSP properties, HDL editor triggers, module parameter overrides) |
| 44 | Architectural Decomposition (Phase 7) | **40** | CodeBlockHighlighter (syntax highlighting rules, token regexes, keywords, built-ins, scoped variables binding, dark/light themes), MarkdownRenderer_Doc (rich element tooltip HTML cards, formatted documentation page rendering, equations, truth tables, pin/parameter tables), ModuleWorkspaceController_Library (My Modules persistent directory discovery, variable containment conversion, JSON serialization, deletion), ModuleDefinitionDialog_Validation (module dialog modal validation, name uniqueness, port collision checks, NodeGraph boundary pin synchronization), VariablePanel_Actions (spreadsheet table action dispatch, search filtering, cell edit committing, parameter change notifications) |
| 45 | Architectural Decomposition (Phase 8) | **61** | NodePalettePanel_Tree (category sorting, node item creation, board feature guard filtering, and module tree synchronization), BoardComms_Packet (packet decoding, unified RAM process image bitstream unpacking, timing report extraction, firmware upload ACK/NACK state machine progression, slot activation, auto-start), PropertiesPanel_Dispatch (element type discrimination, table row construction, I/O, registers, modules, regions, title properties, and dynamic property fallback), HardwareController_Upload (firmware preflight checks, slot conflict resolution, compilation packaging, upload lifecycle hooks, and Software-in-the-Loop SIL simulation), FilterDesign (windowed-sinc FIR synthesis, Hamming/Hann/Blackman/Rect windows, odd-tap Type I highpass symmetry, and DC/center frequency gain normalization) |
| 46 | Architectural Decomposition (Phase 9) | **63** | BoardProfile_Pins (pin mapping, address normalization, alias lookup, input debounce, pin modes, analog pin assignments), BoardPanel_Theme (theme styling, discovery banner UI, slot switching), JsonSerializer_Export (configuration export, schema validation, LogicElements JSON generation), ProjectManager_History (recent projects MRU list, autosave orchestration, location persistence), NodeGraphicsView_Zoom (viewport zoom, pan coordinates, grid toggling) |
| 47 | Architectural Decomposition (Phase 10) | **77** | LogicNodes_Bus (I2C Master and SPI Master elements, device addressing, register offsets, SPI chip select routing, modes, and bus speeds), ModuleDefinition_Serialization (JSON export, import, deep cloning with UUID regeneration, and duplicate pin name validation), PropertiesPanel_Registers (Bool/Int/Float/Complex registers, Constant element polymorphic data type, literal values, and @VAR variable bindings), DspPlotWidget_Compute (FIR 120-bin DFT response with -3dB cutoff detection, biquad second-order response, numerical second-order plant simulation with PID feedback, transfer curves, deadband, rate limiter), ApplicationOptionsDialog_Storage (Autosave tab construction, directory explorers, backup retention pruning, batch deletion prompts, and disk consumption calculation) |
| 48 | Architectural Decomposition (Phase 11) | **63** | MenuActionManager_Microcontroller (Microcontroller target actions, compilation, upload to flash, desktop SIL simulation, PLC start/stop/reset, and Help menu documentation links), EventRecorderPage_Budget (retained values against the board's storage for kept values, 3-level transient event buffer calculations, SER capacity allocation, and project settings persistence), ElementDocDialog_Nav (Hierarchical documentation navigation tree, real-time query filtering across elements and guides, URL anchor routing, and fuzzy heading slug resolution), PropertiesPanel_Ser (Sequence of Events Recording SER edge-trigger inspection and multi-level Transient Event Recorder telemetry channel assignment), ThemeManager_Presets (Built-in theme preset catalog [vs_dark, vs_blue, cyberpunk, nordic_frost, matrix, solarized_dark, studio_light], palette validation, and user theme persistence) |
| 49 | Architectural Decomposition (Phase 12) | **71** | LogicNodes_Complex (Complex algebra [CADD, CSUB, CMUL, CDIV] and AC phasor coordinate conversions [COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT]), ProjectSettingsDialog_Profiles (Board profile lifecycle, .leconfig file persistence, live MCU queries, setting page population/saving, and setting accessors), PropertiesPanel_Bus (I2C Master device addressing, register hex offsets, bus speeds, SPI CS pin routing, clock speeds, and SPI modes), CodeBlockEditorDialog_Ports (Dynamic HDL input/output port tables, row additions/deletions, scoped variable browser, and search filter), NodeGraphicsScene_Grid (Canvas grid visibility, step size, snap-to-grid coordinate calculations, grid styles [Lines, Points], and background painting) |
| 50 | Architectural Decomposition (Phase 13) | **76** | MenuActionManager_View (View menu actions, zoom commands, grid styles, overlay modes, viewer shortcuts, and dock panel visibility), PropertiesPanel_Phasors (Phasor 1P/3P samples per cycle and self-sync, frequency estimator nominal/tracking rates, phase compensation vector group connection and zero-sequence elimination), PropertiesPanel_Conditioning (rate limiters, deadband, washout, peak detector, true RMS windowing, median filters, derivative, zero crossing, 1D look-up table, totalizer accumulation, and min/max hold), RegisterComplexNodes (NodeFactory registration for CADD, CSUB, CMUL, CDIV, COMPLEX2POLAR, COMPLEX2RECT, RECT2COMPLEX, POLAR2COMPLEX, RECT2POLAR, POLAR2RECT, PHASOR_SHIFT), VariablePanel_Table (Spreadsheet table population, hierarchical scope sorting, topological DAG evaluation, and live cell updates) |
| 51 | Architectural Decomposition (Phase 14) | **106** | RegisterProtectionNodes (NodeFactory registration of ANSI 51 Overcurrent, Phasor 1P/3P, Frequency Estimator, Symmetrical Components, ANSI 87 Differential, ANSI 21 Distance Zone, ANSI 87T Phase Compensation), HelpCatalog_Protection (ANSI protective relaying, AC instrument transformers, symmetrical components, and PID documentation), HelpCatalog_Dsp (digital filter, moving average, signal conditioning, RMS, and non-linear element documentation), PropertiesPanel_Tags (TagNode publisher/subscriber, PortInputNode, and PortOutputNode schematic boundary property inspection), MenuActionManager_Edit (Edit menu actions, dynamic QUndoStack text hooks, alignment suite, distribution, and grid snap), LogicElementsIDE_Connections (Central reactive signal-slot interconnect, multi-sheet tabs, theme propagation, variable synchronization, and BoardComms live timing reports) |
| 52 | Records From the Board | **54** | Sheet to compiler to a simulated board (real runtime and serial protocol) to the viewer: every sample, names, arming, lost replies, other project on the board, firmware without a recorder, settings after reopening |
| 53 | Every Element Compiles | **100** | Each element of the palette with all pins wired, against the names that the compiler accepts, variables with formulas, and the example projects |
| 54 | Elements That the IDE Expands | **21** | On the real runtime: clamp limits, Scale with and without clamp and with wired ranges, FIR filters with 2 to 128 taps, counters with a wired PV against the built-in ones, CTUD Reset and Load. In the inspector: no safe state, safe value, or reset time, and I2C and SPI marked as unsupported. |
| 55 | Board Pin Names | **29** | Names from a board config for all four kinds of pins, names of the project in the settings, the inspector, and the file, changing the board, older files, one input used twice, pins that a board lacks |
| 56 | Connecting to a Board and Uploading | **22** | Connect only to a board that answers, and give up after ten tries; store, or store and run; the running slot refused; a program over 64 KB refused; a lost connection ends the upload |
| 57 | Is It the Board of the Project? | **12** | Board names in any word order, or exactly the `platform_name` of a config; fewer inputs, a missing custom element, or another function number as differences or problems |
| 58 | Connecting Changes Nothing in the Project | **10** | Connecting leaves the board and the custom elements of the project alone; the running slot can't be chosen; the upload asks first, and Cancel sends nothing |
| 59 | New Project Wizard | **44** | Boards, search, details, and a `.leconfig` from a file; name, folder, and no overwrite; timing; an empty sheet or an example; the summary; the project is made, saved, and opens again |
| 60 | Changing the Board of a Project | **24** | Pins that the new board lacks, and what the change resets; Keep and Cancel change nothing; Change Board drops the old program; Use in Project for the board on the cable |
| 61 | Statistics Saved With the Project | **29** | The statistics of a compile saved in the file; `*` after a change that matters, not after moving; undo; a measurement; Clear Results forgets them |
| 62 | Connect & Upload Window | **34** | The state of the link; the verdict in green, amber, or red; too many inputs block the upload; slots, and starting one; the toolbar button |
| 63 | Sequence of Events From the Board | **48** | Marks on two sheets to the compiler, a simulated board, and the viewer: a pulse of 3 ms, exact times, names, lost replies, a dropped connection, more changes than the board keeps, clearing, saved lists, another program, old firmware, the memory budget |
| 64 | Descriptions of Elements | **3** | Each `ElementSpec` makes its palette entry, node (pins, title, defaults), and help page; defaults within their range and among their choices; a label and help for every setting; lookup by type in any case; elements without a description still count for the board |
| 65 | The Circuit as Plain Data | **8** | `circuitOf` gives the elements, pins and wires of the canvas, whichever end a wire was drawn from; an element that only a wire reaches; missing nodes; a later change on the canvas doesn't change the copy; it compiles the same, and the recorders read it, after the nodes are deleted |
| 66 | Modules in the Plain Circuit | **12** | `expandModules`: a module inside another keeps its wires and gets the value the outer one hands on; a module wired back to itself; a wire straight through a module; both at once; a parameter that takes a pin away, with its wire; the module itself doesn't change; no wire ends nowhere; it compiles; a circle of ports ends |
| 67 | What Makes the Statistics Out of Date | **18** | A parameter of an instance, a default or a formula of a module, another variable for a setting inside it; not a module that no sheet uses, nor the drawing order; the window marks the numbers by itself after typing a value or a formula or drawing a wire, and the field stays for more typing |
| 68 | Which Changes a Project Has to Be Saved For | **19** | Not opening a project, selecting or clicking an element, opening and closing a module, or the check of the statistics; but moving an element, undo, a setting, a wire, and a variable that is new, changed or gone; nothing after saving |
| 69 | The Pulse Button | **12** | **Pulse (1s)** of a digital output against a simulated board: it asks first, and Cancel sends no pulse; it turns on that output and no other, for one second, against the running program; a stopped board refuses it, and the console says so |
| 70 | The Library's Limits and Memory Count | **11** | The feeder and transformer relays fit in the memory of their boards; as many registers as an address can name pass and one more doesn't, with the limits from the library's header; the register memory is what `le_process_image_bind` takes; a program for a board larger than the library's own limits on the computer: its timers count too, and it opens from a file |

> [!NOTE]
> Test 37 grew to 77 assertions after the catalog was completed to cover all 78 registered element types — every type now has a rich HTML tooltip, full pin/parameter documentation, and a docs-browser page with formula or timing model.

### Running the UI suite

Windows:

```powershell
.\x64\Release\LogicElements-IDE.exe --test | Out-Null # waits until they are done
Select-String "FAIL|Summary" selftest_results.txt
```

Linux:

```bash
./build/LogicElements-IDE --test
grep -E "FAIL|Summary" selftest_results.txt
```

Results are also written to `selftest_results.txt` in the working directory.

## How to run

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Keeping this matrix honest

- Every element fixture in tests/element_fixtures/ must have a row in the
  g_oracle[] table in tests/test_element_assembly.c (and vice versa).
- New opcodes must land in **two** of the three columns (ASM or compiler RUN,
  plus a runtime behavior check) before this matrix is considered updated.
- The runtime "Results" line and compiler "Summary" line are the source of
  truth for the assertion counts above.
