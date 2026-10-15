# C-Style Code Block User Guide & Technical Reference

The **C-Style Code Block** element allows you to author sequential, conditional, and algorithmic logic within the LogicElements schematic using standard C-like syntax. During circuit compilation, your code is deterministically lowered into discrete PLC virtual machine bytecode and hardware primitives (ALUs, multiplexers, and retentive registers) with **zero interpreter overhead**.

---

## 1. Overview & Workspace Integration

To add a Code Block to your schematic:
1. Drag the **C-Style Code Block** element from the **Embedded Code** category in the Element Palette onto the canvas.
2. Double-click the element body (or right-click and select **Edit Code...**) to open the **Code Block Editor**.
3. Configure your input and output ports in the left panel, author your logic in the syntax-highlighted editor, click **Verify Syntax** to test-compile, and click **OK** to apply.

---

## 2. Input & Output Signal Ports

The left panel of the editor defines the external signal pins exposed on the canvas symbol.

### Scalar Port Requirement
> [!IMPORTANT]
> **Input and output ports are strictly scalar signals** (`float`, `int`, `bool`, or `complex`). They represent physical terminal wires, analog channels, or discrete registers in the cyclic execution image. **Inputs and outputs cannot be declared as arrays.**
>
> If you need to process multi-channel data or vector elements, create discrete indexed scalar pins (e.g., `in_0`, `in_1`, `in_2`) and assign them to internal array buffers in your code.

### Supported Port Data Types
- `float`: 32-bit single-precision IEEE 754 floating-point signal.
- `int`: 32-bit signed integer.
- `bool`: Digital binary signal (`0` or `1`).
- `complex`: Complex phasor signal comprising real and imaginary components.

---

## 3. Arrays & Iteration in Code Blocks

While external I/O pins cannot be arrays, you can declare and use **internal scratchpad arrays** within the code block body for coefficient lookup, signal buffering, and iterative loops.

### Array Declaration & Initialization
```c
// Declare an array of 4 coefficients
float[4] coeffs;
coeffs[0] = 0.1;
coeffs[1] = 0.2;
coeffs[2] = 0.3;
coeffs[3] = 0.4;
```

### Iteration Loops
You can iterate through arrays using standard bounded `for` loops:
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

---

## 4. Retentive Static Registers

By default, local variables declared inside a code block are temporary scratchpad values re-initialized on every scan cycle.

If you need a variable to retain its value between successive scan cycles (for instance, to track elapsed state, edge detection, or integrators), use the `static` storage qualifier:

```c
// Retains value across scan cycles
static int scan_counter = 0;
static float prev_input = 0.0;

scan_counter = scan_counter + 1;
float delta = in_val - prev_input;
prev_input = in_val;

out_delta = delta;
out_scans = scan_counter;
```

---

## 5. Control Flow & Conditionals

The compiler supports full structured branching, including `if`, `else if`, `else`, nested conditions, and the ternary operator (`? :`).

### How Nested Ifs Compile
In a cyclic scan PLC architecture, branching is lowered into **multiplexer logic** and **conditional register latches**:
- The compiler computes the condition expression into a Boolean predicate.
- True and false branches are evaluated and merged through conditional assignment primitives (`MUX` / `SEL`).
- Nested conditionals form a cascaded priority selector chain, preserving exact execution order without non-deterministic jump latency.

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
- When valid, the compiler confirms `Syntax verification passed` with estimated instruction count.
