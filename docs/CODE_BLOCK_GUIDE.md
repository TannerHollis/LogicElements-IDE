# C-Style Code Block User Guide & Technical Reference

The **C-Style Code Block** element allows you to author complex circuit designs programmatically using familiar C-like syntax. Rather than running as a sequential software script on a CPU, the Code Block functions as a **Hardware Description Language (HDL)**: it defines **combinatorial logic, arithmetic relationships, multiplexers, and state registers** that synthesize directly into the circuit schematic with **zero runtime interpreter overhead**.

---

## 1. Core Concept: Circuit Design via HDL (Not Sequential Software)

A common point of confusion is treating a Code Block like a sequential C program executed line-by-line over time. **A Code Block is a circuit description, not a microcontroller script.**

```
+--------------------------------------------------------------------------------+
|                             C-Style Code Block                                 |
|                                                                                |
|   You Write (C Syntax):                  Synthesizes To (Circuit Netlist):     |
|   --------------------                   --------------------------------      |
|   out = a + b * c;         ======>       [MUL] -> [ADD] -> [out]               |
|                                                                                |
|   y = cond ? in1 : in0;    ======>       [MUX (cond)]                          |
|                                             |-- 0: in0                         |
|                                             +-- 1: in1                         |
|                                                                                |
|   static bool s[5];        ======>       5 dedicated retentive registers       |
|   s[4] = s[3];                           wired into the circuit graph          |
|   out = s[4];                                                                  |
+--------------------------------------------------------------------------------+
```

### Key HDL Principles:
1. **Combinatorial Dataflow**:
   Expressions (e.g. `a + b * c`, `x && y`) define networks of arithmetic logic gates (`ADD`, `MUL`, `AND`). All combinatorial paths propagate data through the virtual machine scan without software instruction branching.
2. **Multiplexers Instead of CPU Jumps**:
   Conditionals (`if / else`, ternary `? :`) do not jump or skip execution time. They synthesize into **hardware multiplexers (MUXes)** where all candidate signals are evaluated and selected based on boolean conditions.
3. **Compile-Time Loop Unrolling**:
   Loops (`for`) with constant bounds are **unrolled at compile time**, instantiating parallel hardware structures (analogous to `generate for` loops in Verilog or VHDL).
4. **Declarative State Connections**:
   When you declare a `static` variable (such as `static bool s[5];`), you instantiate permanent state register nodes in the circuit graph. Statements like `s[4] = s[3];` connect input wires to those registers, while `out = s[4];` connects an output wire from that register. Because statements describe **connections**, statement order defines topology, not a sequential timeline.

---

## 2. Workspace Integration & Pin Configuration

To add a Code Block to your schematic:
1. Drag the **C-Style Code Block** element from the **Embedded Code** category in the Element Palette onto the canvas.
2. Double-click the element body (or right-click and select **Edit Code...**) to open the **Code Block Editor**.
3. Configure your input and output ports in the left panel, author your circuit logic in the editor, click **Verify Syntax** to test-compile, and click **OK** to apply.

### Scalar Port Requirement
> [!IMPORTANT]
> **Input and output ports are strictly scalar signals** (`float`, `int`, `bool`, or `complex`). They represent physical terminal wires, analog channels, or discrete registers in the cyclic execution image. **External ports cannot be declared as arrays.**
>
> If you need to interface with multi-channel data, create discrete scalar pins (e.g., `in_0`, `in_1`, `in_2`) and assign them to internal array buffers in your code.

### Supported Port Data Types
- `float`: 32-bit single-precision IEEE 754 floating-point signal.
- `int`: 32-bit signed integer.
- `bool`: Digital binary signal (`0` or `1`).
- `complex`: Complex phasor signal comprising real and imaginary components.

---

## 3. Arrays & Compile-Time Loop Unrolling

You can declare internal arrays within the code block for coefficient tables, intermediate stage taps, and iterative structures.

### Array Declaration & Initialization
```c
// Declare an array of 4 coefficients
float[4] coeffs;
coeffs[0] = 0.1;
coeffs[1] = 0.2;
coeffs[2] = 0.3;
coeffs[3] = 0.4;
```

### Iteration Loops (Unrolled Hardware)
Loops with constant bounds unroll during compilation into an expanded chain of arithmetic primitives:
```c
float[4] coeffs;
coeffs[0] = 0.25;
coeffs[1] = 0.25;
coeffs[2] = 0.25;
coeffs[3] = 0.25;

float acc = 0.0;
for (int i = 0; i < 4; ++i) {
    acc = acc + in_val * coeffs[i];
}
out_filtered = acc;
```
*At compile time, this loop unrolls into 4 multiply-accumulate (`FMA` / `ADD`) nodes with zero loop counter overhead.*

---

## 4. Retentive Static Registers (State Elements)

By default, standard local variables are temporary internal wires whose values are synthesized into direct combinatorial connections.

When you need a variable to retain its state across scan cycles (such as accumulators, edge detectors, integrators, or shift stages), declare it with the `static` storage qualifier:

```c
// Instantiates retentive state registers in the circuit
static int scan_counter = 0;
static float prev_input = 0.0;

scan_counter = scan_counter + 1;
float delta = in_val - prev_input;
prev_input = in_val;

out_delta = delta;
out_scans = scan_counter;
```

### Order-Independent Circuit Connections
Because `static` variables represent dedicated hardware nodes, referencing them taps the register's output, and assigning to them wires the register's input. For example, both of the following circuit descriptions synthesize into the exact same 5-stage pipeline:

```c
// Style A: Output wired after shift
static bool[5] s;
for (int i = 4; i > 0; i--) {
    s[i] = s[i - 1];
}
s[0] = in_a && in_b;
out = s[4];
```

```c
// Style B: Output wired before shift
static bool[5] s;
out = s[4];
for (int i = 4; i > 0; i--) {
    s[i] = s[i - 1];
}
s[0] = in_a && in_b;
```
*Both styles declare the identical circuit: `out` is wired to the 5th register (`s[4]`), and each register is fed by the previous stage.*

---

## 5. Control Flow & Multiplexer Synthesis

Branching constructs (`if`, `else if`, `else`, and `? :`) are synthesized directly into **multiplexer (MUX) logic**:

- The condition expression is evaluated into a boolean control signal.
- The `then` and `else` expressions form the data inputs to the multiplexer.
- Cascaded conditions synthesize into priority selector chains, guaranteeing deterministic execution time regardless of signal values.

```c
if (enable) {
    if (in_a > threshold_high) {
        out_state = 2;
    } else if (in_a > threshold_low) {
        out_state = 1;
    } else {
        out_state = 0;
    }
} else {
    out_state = -1;
}
```

### Ternary Operator
For concise branch expressions:
```c
out_clamped = (in_val > max_limit) ? max_limit : in_val;
```

---

## 6. Built-in Mathematical Functions

Code blocks provide direct access to hardware-accelerated mathematical built-ins:

| Function | Signature | Description |
| :--- | :--- | :--- |
| `sqrt(x)` | `float sqrt(float)` | Square root ($\sqrt{x}$) |
| `sin(x)` | `float sin(float)` | Sine (radians) |
| `cos(x)` | `float cos(float)` | Cosine (radians) |
| `tan(x)` | `float tan(float)` | Tangent (radians) |
| `abs(x)` | `float abs(float)` | Absolute value |
| `min(a, b)` | `float min(float, float)` | Minimum of two values |
| `max(a, b)` | `float max(float, float)` | Maximum of two values |
| `clamp(x, lo, hi)` | `float clamp(float, float, float)` | Clamps $x$ to range $[lo, hi]$ |
| `exp(x)` | `float exp(float)` | Exponential ($e^x$) |
| `log(x)` | `float log(float)` | Natural logarithm ($\ln x$) |
| `pow(base, exp)` | `float pow(float, float)` | Exponentiation ($base^{exp}$) |

---

## 7. Bitwise Logic Operators

For integer registers and bit-masking operations:
- Bitwise AND: `a & b`
- Bitwise OR: `a | b`
- Bitwise XOR: `a ^ b`
- Bitwise NOT: `~a`
- Left Shift: `a << n`
- Right Shift: `a >> n`

---

## 8. Scoped Project & Module Variables

Variables defined in the project's **Variable Manager** (or module-scoped parameters) are visible in the left pane under **Scoped Variables**.

You can reference these variables by name directly in your code as **compile-time constants**. When you modify the variable in the Variable Manager, all code blocks referencing it automatically receive the updated constant value upon the next build.

---

## 9. Syntax Verification & Diagnostics

Always click **Verify Syntax** before closing the dialog:
- The internal compiler analyzes syntax, type consistency, and variable scoping.
- If errors exist, the status banner highlights the exact line and reason for failure.
- When valid, the compiler confirms `Syntax valid: Lowers to N hardware instructions (M bytes binary)`.
