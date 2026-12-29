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

## LogicElements IDE self-tests

`LogicElements-IDE --test` runs 283 tests with about 6,620 checks. They are in `src/test`, one file per area:

| File | What it covers |
| :--- | :--- |
| `BoardTests.cpp` | Board profiles and their files, pins with the names of the board or the project, limits and features, custom elements, project settings, whether the connected board is the one of the project, and changing the board |
| `CanvasTests.cpp` | Drawing and replacing wires, selecting, deleting, copying and pasting, several sheets, tags, alignment, the grid, zoom, and hardware acceleration |
| `CommandTests.cpp` | The command line and the MCP server: the same elements, values, and program as in the IDE for both relays, limits, wrong calls, broken messages, and the built program itself. Commands that read change no project and no setting |
| `CommsTests.cpp` | Packets and their checksum, uploading and its errors, slots, the process image, pulses, closing the connection, the simulation, and the **Connect & Upload** window, against a simulated board with the real runtime |
| `CompareTests.cpp` | Comparing two projects: values, wires, variables, modules, code, and matching without ids; the window, corrections, and the PDF and CSV |
| `CompilerTests.cpp` | The circuit as plain data, registers and their reuse, constants, feedback, names, scan times, safe outputs, kept values, signing, and the limits and memory of the library |
| `EditTests.cpp` | The commands that change a project: every type and setting, wires, names, modules inside each other, what is refused, undo, the name of the agent, and a file that changes while the IDE has it open |
| `SimulateTests.cpp` | The command that simulates a project: faults on the feeder relay with a breaker that opens, recloses, or is stuck, the large transformer relay, signals inside modules, that watching changes nothing, and what is refused |
| `ElementTests.cpp` | Every element compiles with all pins wired; descriptions, pins, defaults, and settings; what filters, counters, scaling, and complex numbers do on the real runtime |
| `HdlTests.cpp` | The HDL language, its formatter, checking, highlighting, completion, search, and the ports of a block |
| `HelpTests.cpp` | Tooltips and help pages of every element, Markdown and its diagrams, and searching the documentation |
| `HistoryTests.cpp` | The history in the project file: differences both ways, saves that outlive steps, undo after opening, damaged histories, its size, the panel, notes, comparing two saves, and a save that fails |
| `InspectorTests.cpp` | The rows of the inspector for each kind of element |
| `MessageTests.cpp` | What the program tells and asks: the boxes, unsaved changes, and deleting variables, modules, and autosaves |
| `ModuleTests.cpp` | Making, editing, linking, resizing, exporting, and expanding modules, also inside each other; their ports and parameters |
| `ProjectTests.cpp` | Saving and opening, old files, autosave, undo, folders, the wizard, statistics and when they are out of date, and which changes have to be saved |
| `ProtectionTests.cpp` | Overcurrent, direction, distance, differential, fault type, and reclosing on the real runtime; the feeder and transformer relays, and the other examples |
| `RecorderTests.cpp` | Event recorder and sequence of events, from the sheet to the viewer: settings, lost replies, a dropped connection, clearing, and saved records |
| `ThemeTests.cpp` | Colors come from the theme, text can be read in every theme, and icons show in light and dark |
| `VariableTests.cpp` | Formulas, scopes, module parameters, variables in settings, the panel, and import and export |
| `WindowTests.cpp` | Menus, docks, tabs, title bars, icons, themes, options, and the palette |

`SelfTest.cpp` finds and runs them, and `TestSupport.h` has what each of them uses. `SimulatedBoard.h` is a board without a cable. `ElementBench.h` runs a single element on it.

### Adding a test

Write it in the file of its area. The program finds it by itself:

```cpp
/** What it is about */
TEST(WireEndsAtItsPin)
{
    TEST_ASSERT(wire.end() == pin.pos(), "The wire ends at the pin");
}
```

A failure names the file and the line. Each test starts without variables and custom elements, and with the default theme. A test must not rely on another one, because they also run in parts, at the same time.

### Running the UI suite

Windows:

```powershell
.\x64\Release\LogicElements-IDE.exe --test | Out-Null # waits until they are done
Select-String "\[FAIL|\[EXC|Summary" selftest_results.txt
```

Linux:

```bash
./build/LogicElements-IDE --test
grep -E "\[FAIL|\[EXC|Summary" selftest_results.txt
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
