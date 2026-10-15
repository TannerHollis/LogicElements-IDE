# C-Style Code Block Technical Reference & Circuit Design Guide

The **C-Style Code Block** is a programmatic circuit authoring element. Rather than executing as sequential software on a microcontroller CPU, the Code Block functions as a **Hardware Description Language (HDL)**: it defines **combinatorial logic, arithmetic dataflow, multiplexers, and retentive state registers** that synthesize directly into the discrete virtual machine execution image with **zero runtime interpreter overhead**.

---

## 1. Core Concept: Circuit Design via HDL (Not CPU Software)

A common point of confusion is treating a Code Block like an imperative C program running step-by-step over time. **A Code Block is a declarative circuit schematic described in C syntax.**

| Circuit Construct | You Author (C Syntax) | Hardware Synthesis Result |
| :--- | :--- | :--- |
| **Arithmetic & Gates** | `out = in_a + in_b * 2.5;` | Combinatorial `MUL_F` into `ADD_F` ALU primitives |
| **Multiplexers (MUX)** | `out = sel ? in_b : in_a;` | Hardware 2-to-1 data multiplexer |
| **Priority Selectors** | `if (a) out = 1; else if (b) out = 2; else out = 0;` | Cascaded `MUX` selector chain (deterministic scan time) |
| **State Registers** | `static bool s[5];` | 5 dedicated retentive hardware registers (`%B` / `%F` / `%N`) |
| **Loop Expansion** | `for (int i = 0; i < 4; i++) acc += arr[i];` | Unrolled parallel ALU chain (zero jump / loop overhead) |

### Key Architectural Principles

- **Combinatorial Dataflow**: Expressions (e.g. `a + b * c`, `x && y`) define networks of arithmetic and logic gates. All combinatorial signals propagate through the execution image simultaneously during the scan cycle.
- **Multiplexers Instead of CPU Jumps**: Conditionals (`if / else`, ternary `? :`) do not branch or skip clock ticks. They synthesize into **hardware multiplexers (MUXes)**, evaluating candidate signals with guaranteed constant scan latency.
- **Compile-Time Loop Unrolling**: Loops with constant bounds are unrolled during compilation into an expanded chain of arithmetic primitives (analogous to `generate for` loops in Verilog/VHDL).
- **Declarative State Connections**: Declaring `static` variables instantiates permanent state register nodes in the circuit graph. Assigning to a static variable connects its input net, while reading it taps its output. Statement order describes connectivity, not a sequential timeline.

---

## 2. Port Configuration & Dialect Specifications

### External I/O Ports
The left panel of the editor defines the external signal pins exposed on the canvas symbol.
- **Scalar Ports Only**: Input and output ports must be strictly scalar signals (`float`, `int`, `bool`, or `complex`). They represent physical terminal wires, analog channels, or discrete registers in the cyclic execution image. External ports cannot be arrays.
- **Vector Interfacing**: To interface with multi-channel data, create discrete scalar pins (e.g. `in_0`, `in_1`, `in_2`) and assign them to internal array buffers in your code.

### Supported Language Dialect & Types
| Element | Specification & Supported Syntax | Notes |
| :--- | :--- | :--- |
| **Data Types** | `float`, `int`, `bool`, `complex`, `void` | Single-precision IEEE 754 float; 32-bit signed int |
| **Literals** | Decimal integers (`0`, `15`, `255`), floats (`0.0`, `1.5f`), `true`, `false` | Hex (`0x...`) is not supported; use decimal values |
| **Arrays** | `type[N] name;` or `type name[N];` | Internal fixed-size buffers with compile-time dimensions |
| **State Storage** | `static <type> <name>;` or `static <type>[N] <name>;` | Instantiates retentive hardware registers across scans |
| **Arithmetic** | `+`, `-`, `*`, `/`, `%`, `++`, `--`, `+=`, `-=`, `*=`, `/=` | Direct ALU operations |
| **Logic & Compare** | `&&`, `||`, `!`, `==`, `!=`, `<`, `<=`, `>`, `>=` | Boolean gates and comparators |
| **Bitwise** | `&`, `|`, `^`, `~` | Integer bit-masking primitives |
| **Conditionals** | `if`, `else if`, `else`, ternary `? :` | Synthesizes to hardware multiplexers |
| **User Functions** | `float my_func(float a, float b) { ... return ...; }` | Inlined directly into calling expressions |

---

## 3. Verified Circuit Design Examples

Every example below is verified to compile cleanly into discrete virtual machine bytecode.

### Example 1: Signal Conditioning & Clamping
Applies calibration gain and offset, then clamps the signal to safe operating boundaries.
- **Inputs**: `in_val` (float), `gain` (float), `offset` (float), `min_limit` (float), `max_limit` (float)
- **Outputs**: `out_val` (float)

```c
float scaled = in_val * gain + offset;
out_val = clamp(scaled, min_limit, max_limit);
```

---

### Example 2: Mode Selector Multiplexer (Priority Selection)
Selects between manual override, automated closed-loop setpoint, or a safe default.
- **Inputs**: `manual_mode` (bool), `manual_cmd` (float), `auto_enable` (bool), `auto_target` (float)
- **Outputs**: `out_ctrl` (float)

```c
if (manual_mode) {
    out_ctrl = manual_cmd;
} else if (auto_enable) {
    out_ctrl = auto_target;
} else {
    out_ctrl = 0.0;
}
```
*Synthesizes to a 2-stage cascaded MUX chain with deterministic single-cycle propagation.*

---

### Example 3: Unrolled Array FIR Filter / Weighted Sum
Calculates a 4-sample weighted average using compile-time loop unrolling.
- **Inputs**: `samples` (float[4]) *(or discrete scalar pins `s0`, `s1`, `s2`, `s3`)*
- **Outputs**: `out_filtered` (float)

```c
float weights[4];
weights[0] = 0.4;
weights[1] = 0.3;
weights[2] = 0.2;
weights[3] = 0.1;

float acc = 0.0;
for (int i = 0; i < 4; i++) {
    acc += samples[i] * weights[i];
}
out_filtered = acc;
```
*The `for` loop is fully unrolled into 4 parallel multiply-accumulate operations with zero runtime loop overhead.*

---

### Example 4: Stateful Shift Register / Pipeline Delay Line
Implements a 5-stage shift register using retentive static memory. Because statements declare netlist connections, statement order is order-independent: `out = s[4];` can be placed before or after the loop with identical circuit results.
- **Inputs**: `in_a` (bool), `in_b` (bool)
- **Outputs**: `out` (bool)

```c
static bool s[5];

// 1. Output tap from stage 4
out = s[4];

// 2. Shift stages forward
for (int i = 4; i > 0; i--) {
    s[i] = s[i - 1];
}

// 3. New input injected into stage 0
s[0] = in_a && in_b;
```

---

### Example 5: Stateful Rising Edge Detector (One-Shot Pulse)
Detects a transition from `0` to `1` on a digital signal, emitting a one-scan high pulse.
- **Inputs**: `trigger` (bool)
- **Outputs**: `pulse` (bool)

```c
static bool prev = false;

// Emits true for exactly one scan cycle when trigger transitions high
pulse = trigger && !prev;
prev = trigger;
```

---

### Example 6: Discrete Counter / Integrator with Reset
An accumulator register with synchronous clear and count-enable inputs.
- **Inputs**: `reset` (bool), `enable` (bool)
- **Outputs**: `out_count` (int)

```c
static int count = 0;

if (reset) {
    count = 0;
} else if (enable) {
    count = count + 1;
}

out_count = count;
```

---

### Example 7: Inlined Local Helper Functions
Encapsulates reusable mathematical sub-circuits that inline cleanly into expressions.
- **Inputs**: `in_a` (float), `in_b` (float)
- **Outputs**: `out_a` (float), `out_b` (float)

```c
float deadband(float val, float thresh) {
    if (abs(val) < thresh) return 0.0;
    return val;
}

out_a = deadband(in_a, 0.1);
out_b = deadband(in_b, 0.1);
```

---

### Example 8: Complex Phasor Math (Magnitude & Phase Extraction)
Extracts polar coordinates (magnitude and phase angle) from a complex phasor signal.
- **Inputs**: `in_phasor` (complex)
- **Outputs**: `out_mag` (float), `out_phase` (float)

```c
float mag = sqrt(in_phasor.real * in_phasor.real + in_phasor.imag * in_phasor.imag);
float angle = atan2(in_phasor.imag, in_phasor.real);

out_mag = mag;
out_phase = angle;
```

---

### Example 9: Bitwise Masking & Logic
Performs bit-masking and bit-toggling operations on integer registers.
- **Inputs**: `in_bits` (int), `mask` (int)
- **Outputs**: `out_bits` (int)

```c
// Note: Use decimal integers (e.g. 15 for 0x0F, 128 for 0x80)
int masked = (in_bits & mask) ^ 15;
out_bits = masked | 128;
```

---

## 4. Built-in Mathematical Functions

Code blocks provide direct access to hardware-accelerated mathematical built-ins:

| Function | Signature | Description |
| :--- | :--- | :--- |
| `sqrt(x)` | `float sqrt(float)` | Square root ($\sqrt{x}$) |
| `sin(x)` | `float sin(float)` | Sine (radians) |
| `cos(x)` | `float cos(float)` | Cosine (radians) |
| `tan(x)` | `float tan(float)` | Tangent (radians) |
| `asin(x)` | `float asin(float)` | Arc sine (radians) |
| `acos(x)` | `float acos(float)` | Arc cosine (radians) |
| `atan(x)` | `float atan(float)` | Arc tangent (radians) |
| `atan2(y, x)` | `float atan2(float, float)` | Four-quadrant arc tangent (radians) |
| `abs(x)` | `float abs(float)` | Absolute value |
| `min(a, b)` | `float min(float, float)` | Minimum of two values |
| `max(a, b)` | `float max(float, float)` | Maximum of two values |
| `clamp(x, lo, hi)` | `float clamp(float, float, float)` | Clamps $x$ to range $[lo, hi]$ |
| `exp(x)` | `float exp(float)` | Exponential ($e^x$) |
| `log(x)` | `float log(float)` | Natural logarithm ($\ln x$) |
| `log10(x)` | `float log10(float)` | Base-10 logarithm ($\log_{10} x$) |
| `pow(base, exp)` | `float pow(float, float)` | Exponentiation ($base^{exp}$) |

---

## 5. Scoped Project & Module Variables

Variables defined in the project's **Variable Manager** (or module-scoped parameters) are visible in the left pane under **Scoped Variables**.

You can reference these variables by name directly in your code as **compile-time constants**. When you modify the variable in the Variable Manager, all code blocks referencing it automatically receive the updated constant value upon the next build.

---

## 6. Hardware Synthesis Diagnostics & Lint Rules

Because Code Blocks describe hardware circuits rather than sequential software programs, the compiler performs static synthesis analysis to detect common Hardware Description Language (HDL) design errors:

| Diagnostic Token | Condition | Synthesis Impact & Remedy |
| :--- | :--- | :--- |
| `[WARNING]` | **Multiple Unconditional Drivers** | Assigning to a single net or variable multiple times within the same basic block or across loop iterations creates bus contention. In circuit synthesis, each net can only have one active driver per execution path. Multiplex signals using `if/else` conditionals instead of sequential overwrites. |
| `[NOTICE]` | **Unused Input Pin** | An input pin declared in the element interface is never referenced in circuit expressions. The compiler synthesizes the block without this input, but flags it so you can verify that external wiring is not missing. |
| `[WARNING]` | **Undriven Output Pin** | An output pin declared in the element interface is never assigned by your code. Unconnected output pins float in hardware and lead to undefined state. Assign a driving expression or remove the unneeded output pin. |
| `[WARNING]` | **Inferred Latch** | A non-static variable is assigned inside an `if` branch but has no corresponding assignment in an `else` branch (and no pre-assigned default value). To retain state across scan cycles, declare the variable explicitly as `static` or supply an `else` branch to synthesize a pure combinatorial multiplexer. |
| `[WARNING]` | **Combinatorial Feedback Loop** | A non-static variable reads its own value or is evaluated before being initialized in the current scan cycle. Combinatorial feedback without a clocked register creates timing races and glitch hazards. Declare the variable as `static` to allocate a dedicated clocked state register. |
| `[ERROR]` | **Bitwise Type Mismatch** | Bitwise operators (`&`, `|`, `^`, `~`) are applied to floating-point or complex variables. In hardware, bitwise gates operate on bit vectors (`int` and `bool`). Use logical operators (`&&`, `||`, `!`) or cast numeric data to integer types. |

Always click **Verify Syntax** in the Code Block Editor before closing the dialog:
1. The compiler verifies syntax, validates types, bounds unrolled loops, and checks all synthesis lint rules.
2. If syntax errors or fatal type mismatches occur, the editor displays an `[ERROR]` banner with the offending line number.
3. If HDL synthesis warnings exist, the editor displays an amber `[WARNING]` or `[NOTICE]` banner alongside the instruction count: `Syntax valid with warnings: Lowers to N hardware instructions...`.
4. If code is fully compliant, the editor displays a green success banner: `Syntax valid: Lowers to N hardware instructions (M bytes binary) [K scoped variables bound]`.
