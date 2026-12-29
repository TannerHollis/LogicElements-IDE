# LogicElements IDE: The Definitive User Manual & Engineering Bible

Welcome to **LogicElements IDE**—the visual design environment, deterministic compiler, and real-time execution engine for embedded programmable logic controllers (PLCs), digital signal processing (DSP), and power system protection relays.

Whether you are designing a microsecond-deterministic motor interlock, a sensor signal conditioning pipeline with digital filtering, or a full ANSI three-phase transformer differential protection scheme, LogicElements IDE bridges the gap between intuitive graphical schematic capture and bare-metal microcontroller performance.

---

# Table of Contents

1. [Fundamental Philosophy & Architecture](#1-fundamental-philosophy--architecture)
   - [The Cyclic Scan Execution Model](#the-cyclic-scan-execution-model)
   - [Determinism vs. Event Loops](#determinism-vs-event-loops)
   - [Memory Architecture: Registers, I/O & Scratchpad](#memory-architecture-registers-io--scratchpad)
2. [Workspace & User Interface Tour](#2-workspace--user-interface-tour)
   - [A New Project](#a-new-project)
   - [Changing the Board](#changing-the-board)
   - [Visual Canvas & Navigation](#visual-canvas--navigation)
   - [Grid Styling & Visual Watermarks](#grid-styling--visual-watermarks)
   - [The Element Palette](#the-element-palette)
   - [The Properties Panel & Variable Binding](#the-properties-panel--variable-binding)
   - [Target Board Hardware Budgets](#target-board-hardware-budgets)
3. [Data Types, Addressing & Signal Routing](#3-data-types-addressing--signal-routing)
   - [Supported Data Types](#supported-data-types)
   - [Inputs, Outputs & Names](#inputs-outputs--names)
   - [Type-Safe Wiring & Automatic Conversions](#type-safe-wiring--automatic-conversions)
   - [Safe States & Power-On Defaults](#safe-states--power-on-defaults)
4. [Step-by-Step Hands-On Tutorials](#4-step-by-step-hands-on-tutorials)
   - [Tutorial 1: Motor Start/Stop Seal-In Circuit with Safety Interlock](#tutorial-1-motor-startstop-seal-in-circuit-with-safety-interlock)
   - [Tutorial 2: Analog Temperature Sensing with Deadband, Scaling & PID](#tutorial-2-analog-temperature-sensing-with-deadband-scaling--pid)
   - [Tutorial 3: Transformer Differential (ANSI 87) & Inverse-Time Overcurrent (ANSI 51)](#tutorial-3-transformer-differential-ansi-87--inverse-time-overcurrent-ansi-51)
   - [Tutorial 4: Sensor Signal Conditioning with Biquad/FIR Filtering, Moving Average & Peak Detection](#tutorial-4-sensor-signal-conditioning-with-biquadfir-filtering-moving-average--peak-detection)
   - [Tutorial 5: Hierarchical Reusable Modules with Custom I/O Ports](#tutorial-5-hierarchical-reusable-modules-with-custom-io-ports)
5. [Variables & Parameter Binding System](#5-variables--parameter-binding-system)
   - [Global Project Variables vs. Scoped Module Variables](#global-project-variables-vs-scoped-module-variables)
   - [Live Property Binding to Variables](#live-property-binding-to-variables)
6. [Hierarchical Subcircuits & Reusable Modules](#6-hierarchical-subcircuits--reusable-modules)
   - [The Dedicated Module Editor Window](#the-dedicated-module-editor-window)
7. [Digital Signal Processing (DSP) & Math Library](#7-digital-signal-processing-dsp--math-library)
   - [Filter Design Dialog (FIR & IIR Biquad)](#filter-design-dialog-fir--iir-biquad)
   - [RMS, Peak Envelope & Moving Average](#rms-peak-envelope--moving-average)
8. [Power System & Industrial Protection Suite](#8-power-system--industrial-protection-suite)
   - [ANSI 51: Time-Overcurrent (IEEE & IEC Curves)](#ansi-51-time-overcurrent-ieee--iec-curves)
   - [ANSI 87: Percentage Differential Protection (Dual-Slope)](#ansi-87-percentage-differential-protection-dual-slope)
9. [Target Microcontrollers & Hardware Profiles](#9-target-microcontrollers--hardware-profiles)
   - [Built-in Board Profiles](#built-in-board-profiles)
   - [Board Profile Files (.leconfig)](#board-profile-files-leconfig)
10. [The Canonical Compiler & Optimization Engine](#10-the-canonical-compiler--optimization-engine)
    - [Optimization Levels](#optimization-levels)
    - [Interactive Disassembly Viewer](#interactive-disassembly-viewer)
11. [Hardware Deployment, Live Telemetry & Monitoring](#11-hardware-deployment-live-telemetry--monitoring)
    - [USB/UART Virtual COM Port Flashing](#usbuart-virtual-com-port-flashing)
    - [Live Signal Wire Highlighting](#live-signal-wire-highlighting)
12. [High-Speed Sequence of Events (SER) & Event Recorder](#12-high-speed-sequence-of-events-ser--event-recorder)
    - [SER Trip Logging](#ser-trip-logging)
    - [Waveform Analysis with EventViewer](#waveform-analysis-with-eventviewer)
13. [Application Preferences & Customization](#13-application-preferences--customization)
    - [Hardware Accelerated Rendering & GPU Selection](#hardware-accelerated-rendering--gpu-selection)
    - [Color Themes & Visual Presets](#color-themes--visual-presets)
14. [The Command Line & AI Agents](#14-the-command-line--ai-agents)
15. [Troubleshooting, Common Traps & FAQ](#15-troubleshooting-common-traps--faq)

---

# 1. Fundamental Philosophy & Architecture

### The Cyclic Scan Execution Model

Traditional software written in Python, JavaScript, or general-purpose C++ relies on an **event-driven** execution model: code sleeps until an interrupt or callback fires. In safety-critical embedded systems and industrial automation, event-driven loops are susceptible to jitter, priority inversions, buffer overflows, and race conditions.

LogicElements IDE employs the time-tested **Cyclic Scan Model** codified by IEC 61131-3:

```
  ┌────────────────────────────────────────────────────────┐
  │                   1. READ INPUTS                       │
  │  Copy physical microcontroller GPIOs & ADCs to the     │
  │  Process Image Input Table (%DIN, %AIN).                │
  └──────────────────────────┬─────────────────────────────┘
                             │
                             ▼
  ┌────────────────────────────────────────────────────────┐
  │                   2. EXECUTE LOGIC                     │
  │  Execute compiled circuit instructions deterministically│
  │  from first gate to last in strict topological order.  │
  └──────────────────────────┬─────────────────────────────┘
                             │
                             ▼
  ┌────────────────────────────────────────────────────────┐
  │                  3. WRITE OUTPUTS                      │
  │  Latch computed results from Process Image Output      │
  │  Table (%DOUT, %AOUT) directly onto hardware pins.      │
  └──────────────────────────┬─────────────────────────────┘
                             │
                             ▼
  ┌────────────────────────────────────────────────────────┐
  │               4. BACKGROUND COMMS & SER                │
  │  Service serial telemetry, check event triggers, and   │
  │  sleep until the hardware timer initiates the next     │
  │  periodic scan period (e.g., precisely 1.000 ms).      │
  └────────────────────────────────────────────────────────┘
```

### Determinism vs. Event Loops

Every circuit compiled by LogicElements compiles into compact, relocatable `.lebin` bytecode executed by a zero-allocation, fixed-capacity virtual machine engine (`le_vm`). 

- **Zero Dynamic Allocation**: Memory is never allocated or freed during runtime execution. No heap fragmentation, no garbage collection pauses, and no `malloc()` failures.
- **Constant Execution Time**: Logic execution finishes well within the allocated scan period ($T_{scan}$, typically $1\text{ ms} = 1000\text{ Hz}$).
- **Safe States**: When a program stops or a scan fails, each output takes the safe state or safe value that you chose for it.

### Memory Architecture: Registers, I/O & Scratchpad

Microcontroller RAM is partitioned into isolated, strictly validated memory spaces:

| Zone | Identifier | Type | Purpose | Persistence |
| :--- | :--- | :--- | :--- | :--- |
| **Digital Inputs** | `%DIN0` .. `%DINn` | Boolean | Mirrored physical digital input pins | Overwritten every scan from GPIO |
| **Digital Outputs** | `%DOUT0` .. `%DOUTn` | Boolean | Commanded physical digital output relays | Latched to GPIO at end of scan |
| **Analog Inputs** | `%AIN0` .. `%AINn` | Float | Scaled physical analog sensor inputs | Overwritten every scan from ADC |
| **Analog Outputs** | `%AOUT0` .. `%AOUTn` | Float | Commanded physical DAC or PWM outputs | Latched to DAC/PWM at end of scan |
| **Boolean Registers** | `%B0` .. `%Bn` | Boolean | Internal logic flags, latches, coils | Retentive across scans |
| **Integer Registers** | `%N0` .. `%Nn` | Int32 | Counters, state machine states, offsets | Retentive across scans |
| **Float Registers** | `%F0` .. `%Fn` | Float32 | Process variables, calculations, setpoints | Retentive across scans |
| **Complex Registers**| `%C0` .. `%Cn` | Phasor | Complex electrical phasors (Real + Imag) | Retentive across scans |
| **Scratchpad Temp** | `T_BOOL`, `T_FLT` | Temp | Intermediate net evaluation storage | Automatically recycled by compiler |

---

# 2. Workspace & User Interface Tour

The LogicElements IDE interface is arranged to maximize visual productivity and situational awareness:

![The main window](images/window-light.png)

- **Title bar**: the menus File, Edit, View, Microcontroller, and Help, and the name of the project. On Linux, **File > Options > General & Storage > Use the title bars of the system** gives the windows the frame of your desktop instead, from the next start.
- **Toolbar**: file commands, undo, zoom, alignment, and the connection to the board.
- **Logic Elements Catalog**, on the left: every element that you can place.
- **Sheets**, in the middle: one tab for each sheet or module.
- **Inspector**, on the right: the settings of the selection, the board, and the variables.
- **System Log, Disassembly, and Microcontroller CLI**, at the bottom.

### A New Project

**File > New Project** (Ctrl+N) opens a wizard. The IDE also opens it when it starts without a project to load.

1. **Board**: the board that the project runs on, from the built-in and saved configs, or a `.leconfig` file. A file that you load can be kept in your configs. The pane on the right shows its inputs and outputs, slots, memory, and firmware features.
2. **Project**: name, description, author, customer or site, version, and folder. The name becomes the file name, and an existing file is never overwritten.
3. **Timing**: free-running, in step with the mains (50 or 60 Hz times the samples per cycle), or a fixed rate.
4. **Start**: an empty sheet, an example, or a copy of another project. A copy keeps its sheets, modules, and variables, and takes the board, name, and timing from the wizard.
5. **Summary**: **Create** saves the project.

A new project starts clean: the compiled program and the timing of the last project are gone. Author and customer can be changed later in **Project Settings > Project Metadata**.

### Changing the Board

The board of a project changes in one place: **Project Settings > Target Hardware**. **Microcontroller > Change Board**, **File > Change Board**, and **Use in Project** on the banner of a connected board all open that page. Nothing switches the board without it.

1. Pick a built-in or saved profile, **Load Profile (.leconfig)**, or **Read from Board** for the board on the cable.
2. The **Changing the Board** box shows what that means. It compiles the circuit for the new board without telling anyone, and lists:
   - what doesn't fit: pins that the new board lacks, custom elements that it doesn't have, and limits that the circuit exceeds there;
   - what differs: fewer inputs or slots, less memory, a slower board, missing firmware features;
   - what applying does: the compiled program and the timing are cleared.
3. **Keep** returns to the project's board. **Apply and Close** asks once more, then changes the board and lists the problems in the System Log.

The names that the project gives to pins stay, also for pins that the new board doesn't have, so going back restores them.

### Comparing Two Projects

**File > Compare With** lists what differs between the open project, with its unsaved changes, and another project file. Neither project changes.

- The list shows what affects the relay: settings, elements, wires, variables, pins, recorders, the scan rate, and the board. **Names, notes, and positions too** adds the rest.
- A click on a line jumps to the element. **Compare Again** brings the list up to date after a change.
- A variable is one line that opens to the settings that use it. A module is compared once, and the settings of each of its uses are listed on their own.
- Numbers are compared as numbers, so `5` is the same as `5.0`. A setting that a file leaves out has its default. Comments in code blocks, the names of tags, and the order of the inputs of a gate don't count.
- Elements belong together by their id, or else by name, address, and wires. **Pair** and **Separate** correct that until you compare with another file or close the program.
- **Export** saves the list as a PDF report or as a CSV table for Excel, with or without names, notes, and positions as in the window.

### Project History

The **History** tab beside the inspector (**View > Panels > History**) lists what was done in the project, with the time and the author, and every save. The project file keeps it, so undo and redo go on after a restart and on another computer.

- A click on a step goes there, as undo and redo do. What comes after it is gray, and goes with the next change.
- A save that changed something is a line with a disk. Saves stay when you go back and change something, and beyond the limit of steps. A double-click or **Go There** goes back to one. If no steps lead there any more, going there is a new step, so undo leads back.
- A selected save can get a note, such as "As commissioned". Saving never asks for one.
- **Compare** lists what changed between two selected lines, or from one until now, with the same export as **Compare With**.
- Settings and variables are steps too, named **Change Settings**. The compiler options and the signing keys aren't in the history.
- The limit of steps and your name are in **File > Options > General & Storage**. Without a name there, the author of your last new project is used. The IDE never takes the name of your account.
- **File > Save Without History** writes a copy that doesn't tell what was done before.
- Backups that the IDE makes by itself have the history, but are no line in it. A history that is damaged is left out, and the log says so: the project still opens.

### Visual Canvas & Navigation

- **Pan Canvas**: Click and hold the **Middle Mouse Button** (or hold **Spacebar + Left Click**) and drag across the canvas.
- **Zoom In / Out**: Scroll the **Mouse Wheel** to zoom centered under the cursor. Alternatively, use `Ctrl + +` and `Ctrl + -`.
- **Select Elements**: Left-click any element, wire, or drag a selection box around multiple nodes.
- **Align & Distribute**: Select multiple nodes and use the **Edit → Align** and **Edit → Distribute** commands (`Align Left`, `Align Top`, `Distribute Horizontally`, `Distribute Vertically`) to maintain clean, professional schematics.

### Grid Styling & Visual Watermarks

Under **View → Grid Style** or in **File → Options → Canvas & Grid**, choose your preferred visual appearance:
- **Grid Lines**: Continuous subtle orthogonal grid lines for traditional CAD drafting.
- **Grid Points**: Clean intersection dots at grid corners for a modern, distraction-free visual environment.
- **Element Watermarks**: When enabled in **File → Options → Canvas → Show Element Watermarks**, elements draw a faint symbol of their function inside their body: the ANSI/IEEE shape of a gate, a clock for timers, steps for counters, a wave, a filter curve, a register box, an arrow for I/O, or a sign such as + or ≥ for math and comparators. This setting is disabled by default to maintain minimalist CAD rendering.

- **Lines & Points**: Combined major grid lines with accented intersection dots.

### The Element Palette

The left-side **Palette Dock** categorizes elements into searchable folders:
- **Logic Gates**: AND, OR, NOT, XOR, NAND, NOR, MUX, Latch.
- **Timers & Counters**: On-Delay (TON), Off-Delay (TOF), Pulse (TP), Up Counter (CTU), Down Counter (CTD), Up/Down Counter (CTUD).
- **Math & Comparison**: ADD, SUB, MUL, DIV, ABS, MIN, MAX, CMP_GT, CMP_LT, CMP_EQ, SCALE, CLAMP.
- **Digital Signal Processing**: FIR Filter, Biquad IIR, RMS, Peak Detector, Moving Average, Low-Pass Filter, Rate Limiter, Deadband.
- **Power System Protection**: Overcurrent 51, Differential 87, Distance 21, Instantaneous 50, Under/Over Voltage 27/59, Frequency 81.
- **Hardware I/O & Registers**: Digital Inputs/Outputs, Analog Inputs/Outputs, Boolean/Integer/Float/Complex Registers.
- **User Modules**: Custom subcircuits created in your project library.

Drag any item from the palette directly onto the canvas to place it.

### The Properties Panel & Variable Binding

Selecting any node on the canvas populates the **Properties Panel** on the right side:
- **Clean Numeric Entry**: Type values directly without frustrating increment/decrement steppers.
- **Live Preview Graphs**: Stateful nodes (such as PID, Biquad, FIR, ANSI 51, and ANSI 87) display real-time preview plots directly in the properties table.
- **Dynamic Variable Binding**: Click the link icon next to any property to bind it to a **Global or Scoped Variable** instead of a hardcoded constant.

### Target Board Hardware Budgets

The **Target Board Panel** monitors your microcontroller's physical capacity in real time:
- **Digital Inputs & Outputs**: Checks if your schematic exceeds physical pin counts.
- **Analog Channels**: Validates ADC and DAC channels.
- **Memory Workspace**: Displays percentage utilization of the target microcontroller's state RAM and flash bytecode slots.

Before the first compile, the meters are an estimate from the elements on the sheets. A compile replaces them with what the program really needs, and the line above the meters says when it ran, with the number of instructions and the CRC.

These statistics are saved in the project file, so they are back when you open the project. When the circuit changes after a compile, **Hardware Budget & Capacities** and **Execution & Cycle Timing** get a `*` within a second, and still show the last compile until you compile again (F7). What counts is what the program does: the elements, their settings and addresses, the wires, the modules on the sheets with the values of their parameters and formulas, the scan rate, the optimization level, and the board. Moving or selecting elements doesn't. If you undo a change, the `*` goes away.

**Read Live Timing** measures the board. When the circuit hasn't changed since the compile, the measurement is saved with the statistics, and the line under the times says it was measured, and when. Changing the board clears the statistics.

---

# 3. Data Types, Addressing & Signal Routing

### Supported Data Types

Every terminal pin on an element has an enforced data type indicated by color-coded connection dots:

| Type Name | Wire Color | Bit Width | Description |
| :--- | :--- | :--- | :--- |
| **Boolean** | Green (`#4caf50`) | 1-bit | Logic states: `0` (FALSE/Low) or `1` (TRUE/High). |
| **Integer** | Cyan (`#00bcd4`) | 32-bit | Signed 32-bit integer: $-2,147,483,648 \dots 2,147,483,647$. |
| **Float** | Orange (`#ff9800`)| 32-bit | Single-precision IEEE 754 floating-point numbers. |
| **Complex** | Purple (`#ba68c8`)| 64-bit | Electrical phasor: Real + Imaginary 32-bit float pair. |

### Inputs, Outputs & Names

The config of the board (`.leconfig`) says how many digital and analog inputs and outputs it has, and names each one.

- **Choose a pin**: Select an input or output element. The inspector lists the pins of the board by name.
- **Give it your own name**: Open **Project Settings > Board I/O** and write it under **Your Name**. There is a page each for digital inputs, digital outputs, analog inputs, and analog outputs. Clear the field to get the name from the board back.
- **Change the board**: Your names stay with the project. All others come from the new board.
- **Registers** have only a name. The compiler chooses their place in memory.

The disassembly and the `.leconfig` files write pins as codes: `%DIN0` is the first digital input, `%DOUT0` the first digital output, `%AIN0` the first analog input, and `%AOUT0` the first analog output. You don't need them to draw a circuit.

### Type-Safe Wiring & Automatic Conversions

When dragging a wire from an output pin to an input pin:
- Connecting identical types (e.g., Bool to Bool) connects instantly.
- The compiler automatically allows compatible promotions where mathematically sound.
- If explicit conversion is required, use the conversion elements (`INT_TO_FLOAT`, `FLOAT_TO_INT`, `BOOL_TO_INT`, `RECT2POLAR`, `POLAR2RECT`).

### Safe States & Power-On Defaults

- **Safe State**: Select an output, and set its **Safe State** or **Safe Value** in the inspector. The output takes it when the program stops or a scan fails. At first, it's off or 0.
- **What it can't do**: A safe state needs a running processor. It doesn't help when the power fails, or the board hangs or restarts. Anything that must switch off in a fault needs protection outside the program, such as an emergency stop that cuts the power.
- **Older firmware**: It ignores safe states, and the outputs keep their last value. The IDE warns you about this in the console when you upload.
- **Initial Values**: For registers, specify initial power-on values loaded during boot before the first scan cycle begins.

---

# 4. Step-by-Step Hands-On Tutorials

---

### Tutorial 1: Motor Start/Stop Seal-In Circuit with Safety Interlock

**Goal**: Implement the standard industrial three-wire motor starter circuit with a physical Start pushbutton, Stop pushbutton, Emergency Stop (E-Stop) safety interlock, and a 5-second automatic run timer.

#### Schematic Layout:
```
  [Start Button] ───────────┐
                            ├─── [OR] ───┐
  [Motor Aux Contact] ──────┘            │
                                         ├─── [AND] ─── [TON: 5000ms] ───┬───► [Motor Coil]
  [Stop Button (NC)] ────────────────────┤                               └───► [Aux Latch]
                                         │
  [E-Stop (NC)] ─────────────────────────┘
```

#### Step-by-Step Instructions:
1. **Place Digital Inputs**:
   - Drag three `DigitalInput` nodes from the palette.
   - In **Project Settings > Digital Inputs**, name the first three inputs `START_PB`, `STOP_PB`, and `ESTOP_PB`.
   - Select each node and choose one of these under **Input**.
2. **Place Logic Gates**:
   - Drag an `OR` gate and an `AND` gate onto the canvas.
   - Configure the `AND` gate in Properties to have **3 Inputs** (`in_a`, `in_b`, `in_c`).
3. **Place the Run Timer & Coils**:
   - Drag a `TON` (On-Delay Timer) node. In Properties, set `preset_ms` to `5000`.
   - Drag a `DigitalOutput` node. Name an output `MOTOR_CONTACTOR` in **Project Settings > Digital Outputs**, and choose it under **Output**.
   - Drag a `BoolRegister` node: Set Alias to `MOTOR_RUN_AUX`.
4. **Wire the Circuit**:
   - Wire `START_PB.out` to `OR.in_a`.
   - Wire `MOTOR_RUN_AUX.out` to `OR.in_b`.
   - Wire `OR.out` to `AND.in_a`.
   - Wire `STOP_PB.out` to `AND.in_b`.
   - Wire `ESTOP_PB.out` to `AND.in_c`.
   - Wire `AND.out` to `TON.in`.
   - Wire `TON.out` to both `MOTOR_CONTACTOR.in` and `MOTOR_RUN_AUX.in`.
5. **Compile & Test**:
   - Click **Microcontroller → Compile Circuit** (`F7`).
   - The Console will confirm successful compilation with zero errors.

---

### Tutorial 2: Analog Temperature Sensing with Deadband, Scaling & PID

**Goal**: Read a temperature sensor that gives $0 \dots 3.3$ V, scale it to engineering units ($-20.0^\circ\text{C} \dots 120.0^\circ\text{C}$), filter out sensor noise with a deadband, and feed it into a closed-loop PID controller driving a heating element.

#### Schematic Layout:
```
  [Analog Input] ► [SCALE: 0..3.3 V -> -20..120] ─► [DEADBAND: 0.5] ──► [PID Controller] ──► [Heater Output]
                                                                               ▲
  [Target Setpoint = 65.0] ────────────────────────────────────────────────────┘
```

#### Step-by-Step Instructions:
1. **Place the Analog Input**:
   - Drag an `AnalogInput` node.
   - Name an input `TEMP_SENSOR_RAW` in **Project Settings > Analog Inputs**, and choose it under **Input**.
2. **Configure Scaling**:
   - Drag a `SCALE` node.
   - In Properties, set:
     - `raw_min = 0.0`
     - `raw_max = 3.3`: boards supply an analog input in volts
     - `scale_min = -20.0`
     - `scale_max = 120.0`
     - `clamp = true`
3. **Configure Noise Rejection**:
   - Drag a `DEADBAND` node.
   - Set `threshold = 0.5` (ignores thermal jitter within $\pm 0.5^\circ\text{C}$).
4. **Configure PID Controller**:
   - Drag a `PID` node.
   - Set:
     - `kp = 2.5` (Proportional gain)
     - `ki = 0.4` (Integral gain)
     - `kd = 0.05` (Derivative gain)
     - `out_min = 0.0` (0% heater output)
     - `out_max = 100.0` (100% PWM heater output)
5. **Connect Setpoint & Output**:
   - Drag a `FloatRegister` node: Initial Value `65.0`, Alias `TEMP_SP`.
   - Drag an `AnalogOutput` node. Name an output `HEATER_PWM` in **Project Settings > Analog Outputs**, and choose it under **Output**.
   - Wire `TEMP_SP.out` to `PID.Setpoint`.
   - Wire `DEADBAND.out` to `PID.ProcessValue`.
   - Wire `PID.ControlOutput` to `HEATER_PWM.in`.

---

### Tutorial 3: Transformer Differential (ANSI 87) & Inverse-Time Overcurrent (ANSI 51)

**Goal**: Implement an industrial utility-grade generator/transformer protection scheme utilizing dual-slope percentage differential protection combined with backup inverse-time phase overcurrent protection.

#### Schematic Layout:
```
  [Primary CT Current]   ────────┬───► [DIFF_87: Slope 1=35%, Slope 2=70%] ───┬───► [OR] ──► [TRIP COIL]
                                 │                                             │
  [Secondary CT Current] ────────┘                                             │
                                                                               │
  [Primary CT Current]   ────────────► [OVERCURRENT_51: IEC Very Inverse] ────┘
```

#### Step-by-Step Instructions:
1. **Place CT Phasor Inputs**:
   - Drag two `ComplexRegister` nodes representing calibrated CT secondary currents:
     - Node 1: Alias `CT_PRIMARY_PHASOR`.
     - Node 2: Alias `CT_SECONDARY_PHASOR`.
2. **Configure Dual-Slope Differential (ANSI 87)**:
   - Drag a `DIFF_87` node.
   - In Properties, set:
     - `input_count = 2`
     - `o87p = 0.30` (Minimum pickup threshold in per-unit)
     - `slp1 = 0.35` (35% slope for normal through-fault restraint)
     - `irs1 = 2.00` (Break point 1 in per-unit restraint current)
     - `slp2 = 0.70` (70% slope for severe CT saturation zone)
3. **Configure Inverse-Time Overcurrent (ANSI 51)**:
   - Drag an `OVERCURRENT_51` node.
   - In Properties, set:
     - `pickup = 5.0` (5 Amps secondary rating)
     - `time_dial = 1.0`
     - `curve_type = "IEC Very Inverse"`
   - Drag a `Constant` node set to `Bool: TRUE` and wire it to `OVERCURRENT_51.Enable`.
4. **Combine Trip Signals**:
   - Drag an `OR` gate.
   - Wire `DIFF_87.Trip` to `OR.in_a`.
   - Wire `OVERCURRENT_51.Trip` to `OR.in_b`.
   - Drag a `DigitalOutput` node. Name an output `BREAKER_TRIP_RELAY` in **Project Settings > Digital Outputs**, and choose it under **Output**.
   - Wire `OR.out` to `BREAKER_TRIP_RELAY.in`.

---

### Tutorial 4: Sensor Signal Conditioning with Biquad/FIR Filtering, Moving Average & Peak Detection

**Goal**: Build a digital signal conditioning pipeline for a vibration or acoustic transducer to remove high-frequency noise, compute true running average, and latch peak mechanical shocks.

#### Schematic Layout:
```
  [Analog Vibration Sensor] ──► [BIQUAD: Low-Pass 100 Hz] ──► [MOVING_AVG: 16 Samples] ──► [PEAK_DETECTOR]
                                                                                                 │
                                                                                                 ▼
                                                                                      [Peak Shock]
```

#### Step-by-Step Instructions:
1. **Place Sensor Input**:
   - Place an `AnalogInput` node and choose the second analog input of the board.
2. **Design the Biquad Filter**:
   - Drag a `BIQUAD` node onto the canvas.
   - Select the node, and open the **DSP Filter Designer** from the Inspector.
   - Select **Lowpass**, set Sample Rate to `1000 Hz`, Cutoff Frequency to `100 Hz`, and $Q = 0.707$ (Butterworth).
   - Click **Apply Coefficients**: $b_0, b_1, b_2, a_1, a_2$ are automatically populated into the node properties.
3. **Add Moving Average**:
   - Drag a `MOVING_AVG` node. Set `window_size = 16`.
4. **Add Peak Envelope Follower**:
   - Drag a `PEAK_DETECTOR` node. Set `decay_rate = 0.05` (smooth peak hold).
5. **Connect & Store**:
   - Wire `AnalogInput.out` → `BIQUAD.in`.
   - Wire `BIQUAD.out` → `MOVING_AVG.in`.
   - Wire `MOVING_AVG.out` → `PEAK_DETECTOR.in`.
   - Place a `FloatRegister` named `PEAK_VIBRATION` and wire `PEAK_DETECTOR.out` to it.

---

### Tutorial 5: Hierarchical Reusable Modules with Custom I/O Ports

**Goal**: Encapsulate a repetitive dual-sensor cross-checking safety interlock into a reusable modular block with custom input and output ports.

#### Step-by-Step Instructions:
1. **Design the Subcircuit**:
   - On a new sheet, place two `PortInput` nodes:
     - Name: `SensorA`, Data Type: `Float`.
     - Name: `SensorB`, Data Type: `Float`.
   - Place a `SUB` node, an `ABS` node, and a `CMP_LT` node.
   - Wire `SensorA` and `SensorB` to `SUB`.
   - Wire `SUB.out` to `ABS.in`.
   - Wire `ABS.out` to `CMP_LT.in_a`.
   - Place a `Constant` node set to `Float: 2.0` (maximum tolerance) and wire to `CMP_LT.in_b`.
   - Place a `PortOutput` node: Name `SensorsValid`, Data Type: `Bool`.
   - Wire `CMP_LT.out` to `SensorsValid.in`.
2. **Convert to a Reusable Module**:
   - Select all nodes in the subcircuit.
   - Right-click and choose **Create Module from Selection...**.
   - Enter Module Name: `SensorDiscrepancyCheck`.
   - The selected nodes are neatly encapsulated into a single compact `ModuleNode` with pins `SensorA`, `SensorB`, and `SensorsValid`.
3. **Instantiate Across Sheets**:
   - Open your main schematic.
   - The new `SensorDiscrepancyCheck` module now appears in your **Palette Dock** under **User Modules**.
   - Drag multiple instances onto the canvas to protect different sensor channels without duplicating logic.

---

# 5. Variables & Parameter Binding System

LogicElements IDE provides a centralized **Variable System** enabling parameters to be adjusted globally across dozens of elements simultaneously.

### Global Project Variables vs. Scoped Module Variables

- **Global Variables**: Defined at the project root level. Accessible by all canvas sheets and elements. Ideal for plant-wide settings (e.g., `SYSTEM_FREQUENCY = 60.0`, `SAMPLE_RATE_HZ = 1000.0`, `EMERGENCY_SHUTDOWN_DELAY_MS = 250`).
- **Scoped Module Variables**: Defined inside a specific Module. Isolated to that module's internal instances, preventing naming collisions.

### Live Property Binding to Variables

Rather than hardcoding static numbers inside element properties:
1. In the **Properties Panel**, locate any parameter (such as `pickup`, `preset_ms`, or `kp`).
2. Click the **Variable Binding** button (link icon).
3. Select an existing variable from the dropdown or click **Create New Variable**.
4. The property now dynamically inherits its value from the variable. Updating the variable automatically reconfigures every bound element across your entire project.

---

# 6. Hierarchical Subcircuits & Reusable Modules

As projects grow from 10 gates to 500+ gates, organizing logic into clean hierarchical subcircuits is vital.

### The Dedicated Module Editor Window

Double-clicking any `ModuleNode` opens the **Module Editor Window**:
- **Isolated Tab**: Edit the subcircuit without cluttering your main canvas.
- **Port Synchronization**: Adding, removing, or renaming a `PortInput` or `PortOutput` instantly updates the external pins on the parent `ModuleNode` across all sheets.
- **Undo and Redo**: Changes in a module are steps of the project's history, like those on a sheet.

---

# 7. Digital Signal Processing (DSP) & Math Library

LogicElements IDE features a comprehensive real-time DSP calculation engine operating with 32-bit floating point precision:

### Filter Design Dialog (FIR & IIR Biquad)

Select a Biquad or FIR element, and open the designer from the **Inspector**:
- **Biquad IIR Filter**: Generates 2nd-order Direct Form II Transposed sections for Lowpass, Highpass, Bandpass, and Notch responses.
- **FIR Filter Designer**: Windowed sinc FIR design (Rectangular, Hann, Hamming, Blackman) with up to 64 taps. Computes frequency and phase response curves in real time.

### RMS, Peak Envelope & Moving Average

- **`RMS`**: Computes true Root Mean Square power/energy over an arbitrary sliding window:
  $$V_{RMS} = \sqrt{\frac{1}{N} \sum_{k=0}^{N-1} x[k]^2}$$
- **`PEAK_DETECTOR`**: Asymmetric peak follower with instantaneous attack and configurable exponential decay.
- **`MOVING_AVG`**: Ring-buffer sliding window averager for DC level estimation.

---

# 8. Power System & Industrial Protection Suite

LogicElements IDE includes IEEE and IEC compliant utility protection algorithms:

### ANSI 51: Time-Overcurrent (IEEE & IEC Curves)

Evaluates complex current magnitude against a pickup threshold and integrates standard inverse-time curves:
$$t_{operate} = \text{time\_dial} \times \left( \frac{A}{M^p - 1} + B \right), \quad M = \frac{|I|}{I_{pickup}}$$

Standard curves supported:
- **IEC Normal Inverse** ($A = 0.14, p = 0.02$)
- **IEC Very Inverse** ($A = 13.5, p = 1.0$)
- **IEC Extremely Inverse** ($A = 80.0, p = 2.0$)
- **IEC Long-Time Inverse**, **IEC Short-Time Inverse**
- **US** curves U1 to U5: **Moderately Inverse**, **Inverse**, **Very Inverse**, **Extremely Inverse**, **Short-Time Inverse**
- **IEEE Moderately Inverse**, **IEEE Very Inverse**, **IEEE Extremely Inverse**
- **Definite Time**, where the time dial is the delay in seconds

The output **Pickup** is on as soon as the current is above the pickup, before the trip.

### ANSI 67, 79, and 50BF: Direction, Reclosing, and Breaker Failure

`DIRECTIONAL_67` tells whether a fault is in front of or behind the relay. `RECLOSE_79` closes the breaker again after a trip, with up to eight shots, and has inputs and outputs for your own scheme. `BREAKER_FAILURE_50BF` trips the breakers around one that got a trip and didn't open. The [element reference](ELEMENTS.md#directional_67) describes all three.

### ANSI 21: Distance

`DISTANCE_21` is one distance zone for a line with three phases. Connect the three voltages and the three currents, as phasors. It measures all six fault loops (`AG`, `BG`, `CG`, `AB`, `BC`, `CA`), each with a mho circle, a quadrilateral, or both. The inspector draws the zone in the R-X plane: point at it to see whether an impedance trips. Use one element for each zone, add the zone's time with a `TON`, and set `Direction` to `Reverse` for a zone that looks behind the relay. The [element reference](ELEMENTS.md#distance_21) lists all its pins and settings. The older `DIST_21` measures one voltage and one current.

`FAULT_TYPE` tells which phases a fault involves, from the three currents. Connect its loop outputs (`AG` to `CA`) with the same loops of `DISTANCE_21` through `AND` gates, so that only the faulted loops trip; `Single` tells when a single-pole trip is right. The [element reference](ELEMENTS.md#fault_type) explains how it decides.

### ANSI 87: Percentage Differential Protection (Dual-Slope)

Provides high-speed phase differential protection for transformers, generators, and busbars with dual-slope restraint:
- **Slope 1**: Guards against normal CT mismatch and tap-changer variations during through-faults.
- **Slope 2**: Guards against severe CT saturation under heavy external fault currents.
- **Unrestrained**: Trips above this operate current, whatever the harmonics are.
- **More Pins**: Adds inputs for the second, fourth, and fifth harmonic, which hold back the trip when a transformer is switched on, and outputs for the measured currents. The [protection guide](DSP_AND_PROTECTION_GUIDE.md) explains how to use them.

---

# 9. Target Microcontrollers & Hardware Profiles

### Built-in Board Profiles

The IDE comes with these profiles. You choose one in the New Project wizard, or later in Project Settings.

| Profile | Board | Digital in / out | Analog in | Slots |
| :--- | :--- | :--- | :--- | :--- |
| `Raspberry Pi Pico 2 W RP2350` | Raspberry Pi Pico 2 W | 4 / 3 | 4 | 2 x 1 MB |
| `RPi_Zero_W_BareMetal` | Raspberry Pi Zero W, without an operating system | 8 / 8 | 4 | 4 x 16 KB |
| `STM32F746G-DISCO` | STM32F746G Discovery kit | 16 / 16 | 6 | 2 x 16 KB |
| `STM32F401RE-Nucleo` | Nucleo-F401RE | 16 / 16 | 6 | 3 x 2 KB |
| `RaspberryPi-Pico-RP2040` | Raspberry Pi Pico | 16 / 16 | 3 | 4 x 4 KB |
| `Desktop-Simulator-HAL` | No board: the simulator in the IDE | 64 / 64 | 16 | 4 x 4 KB |
| `Generic-Relay-32AI` | No product: a relay for several breakers | 32 / 32 | 32 | 2 x 64 KB |

On the STM32F746G Discovery kit, analog inputs 0 to 5 are A0 to A5 of the Arduino header, and all six are sampled at the start of each scan interval. They take 0 to 3.3 V, so an AC signal needs a circuit that scales it down and moves its center to half of that. Its analog outputs have no pin, because the camera and USB use the pins of the converter.

The first four boards have LogicElements firmware of their own. The Nucleo-F401RE and the Pico use the reference ports of the LogicElements runtime. For any other board, write a port as the Platform Guide describes, and give the IDE its `.leconfig` file.

`Generic-Relay-32AI` is for protection that needs many currents, such as a transformer with its bus and feeders. You can draw, compile, and simulate for it, but no firmware exists. Its memory is 256 KB, and its time per step of 50 ns assumes a processor like a Cortex-M7 at about 600 MHz. For your own hardware, start from this profile, change the numbers, and set `LE_MAX_ANALOG_IN` to 32 in the firmware, where the default is 16.

### Board Profile Files (`.leconfig`)

Target board capabilities are defined in clean JSON `.leconfig` files specifying physical pins, UART baud rates, ADC reference voltages, and hardware timers.

![Project settings](images/project-settings-light.png)

---

# 10. The Canonical Compiler & Optimization Engine

LogicElements IDE routes 100% of circuit builds through the canonical C++17 compiler of LogicElements.

The compiler is a library of its own: `le_compiler.dll`, or `lible_compiler.so` on Linux. The IDE has one inside, so there is nothing to install. To use another one, such as a newer version, choose its file under **File → Options → General & Storage → Compiler**. The line below the field shows its version, or why it can't be used. The IDE and `LogicElements-CLI` use the first of these:

1. The file that you chose. If it is missing, compiling stops and says so. No other compiler takes its place silently.
2. A `le_compiler.dll` in the folder of the program.
3. The one inside the program.

If you replace the file while the IDE runs, the next compile loads the new one. The log names the compiler after each compile. The simulation runs in the IDE itself, so it can't run a program with elements that only a newer runtime knows.

### Optimization Levels

Configure via **File → Project Settings**:
- **`-O0` (Schematic Debugging)**: 1:1 mapping from canvas gates to instructions. All intermediate wires exist as inspectable registers. Ideal for step-by-step diagnostics.
- **`-O1` (Basic Optimization)**: Safe destination register coalescing and basic dead-code elimination.
- **`-O2` (Full Optimization - Recommended)**: Enables Constant Folding, Common Subexpression Elimination (CSE), Hardware Inversion Folding, and Liveness-based Scratchpad Register Recycling.
### Interactive Disassembly Viewer

When you compile a circuit (**Microcontroller → Compile Circuit**, or `F7`), the **Disassembly Panel** displays the lowered virtual machine bytecode in an interactive viewer:

- **Register Cross-Highlighting**: Hovering over any register operand (such as `%B[0]`, `%DIN[1]`, or `%F[3]`) immediately highlights every other occurrence of that register across the entire disassembly listing. This allows you to visually trace dataflow and signal dependencies through the execution sequence.
- **Hardware Pin Alias Tooltips**: Pausing the cursor over a register displays a tooltip resolving its physical board alias (e.g., `%DIN[0] → START_PB`, `%DOUT[0] → MOTOR_RUN`), bridging the gap between low-level bytecode and physical schematic wiring.
- **Theme-Aware Syntax Styling**: The viewer automatically adapts to Light, Dark, and High-Contrast IDE color schemes with clear token differentiation for opcodes, registers, immediate constants, and comment annotations.

---

# 11. Hardware Deployment, Live Telemetry & Monitoring


### USB/UART Virtual COM Port Flashing

Everything about the board on the cable is in one window: **Microcontroller → Connect & Upload** (`Ctrl+B`), or the board button at the left of the hardware toolbar. It doesn't block the editor, so you can leave it open.

1. Connect your target board via USB.
2. In **Connect & Upload**, select the serial port and click **Connect**. The IDE calls it connected once the board has answered with its name and limits, and it closes the port again if nothing answers within five seconds.
3. The **Board** part compares the board with the project's and with the last compile. Green: it is the project's board. Amber: it may be another board, and Upload asks you to confirm. Red: the program needs more inputs, memory, or slot space than the board has, and Upload is blocked. The toolbar button shows a warning sign for amber and red.
4. The **Program** part shows the last compile, with a `*` when the circuit has changed since. Upload compiles again anyway.
5. Choose a **Slot** and click **Upload** (`F5`). The IDE compiles, checks the program against the connected board, and asks: **Store Only**, **Store and Run**, or **Cancel**. A program that doesn't fit that board isn't sent. The slot that runs can't be chosen.
6. To run a stored program later, choose its slot and click **Start Slot**. The IDE asks first, because the outputs can change at once. **Run**, **Stop** and **Reset** control the program that runs.
7. The program goes to a hidden slot in packets of 64 bytes, each checked with a CRC16, and the board copies it into the chosen slot only after its CRC32 matches. The slot that runs is never overwritten. A board with one slot stops its program just before the copy.

A config can say what the firmware calls its board, in `device.platform_name`, such as `"Raspberry Pi Zero W (BCM2835)"`. The IDE then accepts that name only. Without it, the IDE compares the words of the names, so `Raspberry Pi Pico 2 W RP2350` matches `RP2350 / Raspberry Pi Pico 2 W`.

### Live Signal Wire Highlighting

During hardware monitoring:
- Active Boolean wires highlight in bright glowing green (`TRUE`).
- Inactive wires appear in dark muted green (`FALSE`).
- Numeric registers and analog wires display their live floating-point values directly above each pin.

---

# 12. High-Speed Sequence of Events (SER) & Event Recorder

### SER Trip Logging

Mark digital inputs, digital outputs, and Boolean registers in the **SER Overlay** (rising, falling, or both), and upload. The board then compares them after every scan and keeps the newest changes in RAM, 64 unless you set another number in **Project Settings → Event Recorder & SER**.

Open the list via **Microcontroller → Sequence of Events**:
- While a board is connected, the window reads the new changes. Each has its number and the time of its scan, by the clock of the board.
- The line at the bottom says how many changes were replaced before the IDE read them, and whether the names of the open project fit the program on the board.
- **Clear Events** empties the window. **Clear Board** removes from the board what was read.
- If the program marks no signals, or the firmware keeps no list, the window compares the state of the board at each poll. Those times are from your computer, and shorter pulses can be missed.

### Waveform Analysis with EventViewer

Open via **Microcontroller → Event Recorder (Oscillography) Viewer**:
- Mark registers for one of the three **Event Recorder** levels, wire an **Event Recorder Trigger**, and upload. The board then records by itself and keeps each record in RAM.
- While a board is connected, the viewer downloads new records and shows them with the names from your project.
- **Arm Again** makes the levels wait for the next trigger. **Arm automatically** does that after each download.
- **Simulate Trigger** adds a record with made-up values, marked as simulated, to try out the graphs.

---

# 13. Application Preferences & Customization

### Hardware Accelerated Rendering & GPU Selection

Under **File → Options → Canvas & Grid**:
- **Hardware Acceleration**: Renders the canvas via a hardware-accelerated `QOpenGLWidget` viewport. If the graphics driver can't do it, as in some virtual machines, the sheets are drawn without it.
- **Discrete GPU Selection**: On multi-GPU systems (such as laptops with both integrated AMD/Intel GPUs and discrete NVIDIA GeForce RTX), select high-performance GPU execution.
- **MSAA Antialiasing**: Enable 2x, 4x, or 8x multisample antialiasing for razor-sharp wire routing.
- **Low FPS Monitoring**: If software rendering drops below 30 FPS, a non-intrusive banner offers one-click hardware acceleration activation.

### Color Themes & Visual Presets

![The theme page of the options](images/options-light.png)

Under **File → Options → Theme & Appearance**:
- Choose from 5 tailored presets: **Dark (Default)**, **Light**, **High Contrast**, **Midnight Blue**, and **Industrial Slate**.
- Fully customize canvas background, grid lines, surface colors, and accent highlights.

---

# 14. The Command Line & AI Agents

`LogicElements-CLI` (`LogicElements-CLI.exe` on Windows) is next to the program. It reads and edits project files for scripts, automated checks, and AI agents, and opens no window. It can't connect to a board.

| Command | What it does | Its options |
| :--- | :--- | :--- |
| `summary <project>` | Sheets, modules, board, counts, and the latest history | |
| `elements <project>` | Elements with their settings and wires | `--name`, `--type`, `--sheet`, `--module`, `--limit`, `--offset` |
| `variables <project>` | Variables, their values, and what uses them | `--name`, `--limit`, `--offset` |
| `pins <project>` | The inputs and outputs in use | `--all` also lists the free ones |
| `types` | The types of elements, or one of them with its pins and settings | `--type`, `--search`, `--project` |
| `compile <project>` | Errors, warnings, and what the program takes of the board | `--output` writes the program to a `.lebin` file |
| `compare <project>` | What differs from another project, or from an earlier state of the same one | `--other`, `--state`, `--all`, `--limit`, `--offset` |
| `history <project>` | What was done, when, and by whom | `--saves`, `--limit`, `--offset` |
| `edit <project>` | Changes elements, wires, settings, variables, sheets, and modules | `--what`, `--operations`, `--try`, `--author` |
| `undo <project>` | Takes back your last edit | `--author` |
| `simulate <project> <for_ms>` | Runs it on your computer with inputs that you give | `--steps`, `--watch`, `--every_ms`, `--limit`, `--offset` |

- `--json` writes JSON. Errors go to the standard error output.
- The exit code is 0 if it worked, 1 if it failed or the project doesn't compile, and 2 if the call was wrong.
- A list has a limit. If it leaves something out, it says how much, and how to get the rest.
- `compile` gives the same program as **Compile** in the IDE right after opening the file.

For example, a script can stop when a project doesn't compile:

```powershell
LogicElements-CLI compile Feeder.lep
if ($LASTEXITCODE) { throw "Feeder.lep doesn't compile" }
```

### Editing a Project

`edit` takes a list of operations, in a file or as text. This one adds a timer with its time in a variable:

```json
[
  {"do": "set_variable", "sheet": "Trip & Breaker Failure", "name": "RETRIP_MS", "value": "BFD_MS / 2"},
  {"do": "add", "type": "TON", "sheet": "Trip & Breaker Failure", "name": "62RT",
   "settings": {"preset_ms": "@RETRIP_MS"}, "inputs": {"IN": "Does current flow?.failing"}}
]
```

```powershell
LogicElements-CLI edit Feeder.lep --what "Add a retrip timer" --operations retrip.json
```

- The operations are `add`, `set`, `move`, `remove`, `connect`, `disconnect`, `add_sheet`, `rename_sheet`, `remove_sheet`, `set_variable`, `remove_variable`, `name_pin`, and `add_module`. `edit --help` lists their fields.
- It does all of them, or none if one can't be done. The message then says which one, and why.
- The answer lists what changed, and says whether the project compiles now. It saves a project that doesn't compile too, so that you can go on in steps.
- Together they are one step in the history, with the text of `--what` and your name from the options. `--author` gives another name.
- `--try` shows what would change, and saves nothing.
- `undo` takes back the last step, but only if it is by the same author. The **History** tab can go back to any step.
- An element without `x` and `y` gets a free place next to what it reads.

When the IDE has the project open, it notices the change and asks whether to open the new version. If you have changes that you haven't saved, it asks when you save: you can save yours under another name, and compare the two.

### Simulating a Project

`simulate` runs the compiled project on your computer, in the runtime that the boards have. A list of steps says what happens at the inputs. This one is a fault on the example `Feeder_Relay.lep`, with a breaker that opens 50 ms after the trip:

```json
[
  {"set": {"%DIN0": true,
           "%AIN0": 1.65, "%AIN1": 1.65, "%AIN2": 1.65}},
  {"at_ms": 1000,
   "set": {"%AIN0": {"rms": 0.33, "offset": 1.65}}},
  {"when": "%DOUT0", "after_ms": 50,
   "set": {"%DIN0": false, "%AIN0": 1.65}}
]
```

```powershell
LogicElements-CLI simulate Feeder_Relay.lep 2000 fault.json --watch "%DOUT0,%DOUT2,IA_A"
```

- A step happens at `at_ms`, or `after_ms` after each time that the signal in `when` turns on. With `"is": false`, each time that it turns off. A step without a time happens at the start.
- `set` gives a digital input `true` or `false`, and an analog input a number or a wave with `peak` or `rms`, `hz` (60 without it), `degrees`, and `offset`. It can also set a register that nothing is wired to. The value stays until another step changes it.
- An analog input gets what the board reads at its pin, such as volts, before the scaling of its element. An input that no step sets is off, or 0. The answer lists those in `never_set`: in a relay whose inputs swing around 1.65 V, 0 V is a strong signal.
- `--watch` takes pins by address or name, tags, and outputs as `Element.Q`. `Instance/Element.Q` is one inside a module. Without it, the outputs of the board are followed.
- The answer has each change of what is on or off with its time, rows of values for numbers, their smallest and largest, and all values at the end. A phasor is its size and its angle in degrees. The angle is that of the wave that was given.
- It runs up to 600 seconds of simulated time, much faster than real time. Each run starts anew and gives the same.

The simulation has no converter with its noise and its limits, no debounce of inputs, and no wiring, and it doesn't check that a scan is done in time. `compile` estimates that time. Custom elements with code of the board can't be simulated. It doesn't replace the test on the real relay.

### AI Agents

`LogicElements-CLI mcp` offers the same commands to an AI agent through the [Model Context Protocol](https://modelcontextprotocol.io), on the standard input and output. The agent starts it by itself, once you add it to the agent's settings. The names there differ a little between agents:

```json
{
  "mcpServers": {
    "logicelements": {
      "command": "C:/LogicElements-IDE/LogicElements-CLI.exe",
      "args": ["mcp"]
    }
  }
}
```

It works on the saved file, not on what is open in the IDE. Its edits are in the history under the name of the agent, such as "claude-code (AI agent)". An agent can be wrong, so check each edit before you use the project. With `"args": ["mcp", "--read-only"]` it can't edit. Uploading and switching outputs aren't among the tools at all. What it reads goes to whoever runs the agent. The notes, names, and code in a project are written by its author. If that is somebody you don't trust, they could try to mislead the agent.

---

# 15. Troubleshooting, Common Traps & FAQ

### Q: Why won't my wire connect between two pins?
**A**: Terminal pins enforce strict data types. You cannot connect a 32-bit Float output directly into a 1-bit Boolean input without an explicit comparison (`CMP_GT`, `CMP_EQ`) or conversion block (`FLOAT_TO_BOOL`).

### Q: What is a "Combinatorial Feedback Loop" error?
**A**: If the output of a logic gate connects back to its own input with zero intervening delay or latch, the value is mathematically undefined within a single scan period. Insert a `Latch`, `R_TRIG`, or a 1-cycle delay register (`%B`) to break the instantaneous loop.

### Q: The console reports "Hardware Budget Exceeded". What does this mean?
**A**: Your circuit uses more physical inputs or outputs than your selected target board profile possesses (e.g., using 10 digital inputs when the Raspberry Pi Pico 2 W profile provides 4). Switch to a larger board profile (e.g., STM32 Nucleo) or reduce physical pin usage.

---

*LogicElements IDE Documentation &copy; 2026. Designed for mission-critical determinism.*
