# LogicElements Studio: The Definitive User Manual & Engineering Bible

Welcome to **LogicElements Studio**—the visual design environment, deterministic compiler, and real-time execution engine for embedded programmable logic controllers (PLCs), digital signal processing (DSP), and power system protection relays.

Whether you are designing a microsecond-deterministic motor interlock, a sensor signal conditioning pipeline with digital filtering, or a full ANSI three-phase transformer differential protection scheme, LogicElements Studio bridges the gap between intuitive graphical schematic capture and bare-metal microcontroller performance.

---

# Table of Contents

1. [Fundamental Philosophy & Architecture](#1-fundamental-philosophy--architecture)
   - [The Cyclic Scan Execution Model](#the-cyclic-scan-execution-model)
   - [Determinism vs. Event Loops](#determinism-vs-event-loops)
   - [Memory Architecture: Registers, I/O & Scratchpad](#memory-architecture-registers-io--scratchpad)
2. [Workspace & User Interface Tour](#2-workspace--user-interface-tour)
   - [Visual Canvas & Navigation](#visual-canvas--navigation)
   - [Grid Styling: Lines vs. CAD Dots](#grid-styling-lines-vs-cad-dots)
   - [The Element Palette](#the-element-palette)
   - [The Properties Panel & Variable Binding](#the-properties-panel--variable-binding)
   - [Target Board Hardware Budgets](#target-board-hardware-budgets)
   - [Interactive Serial Terminal & Console](#interactive-serial-terminal--console)
3. [Data Types, Addressing & Signal Routing](#3-data-types-addressing--signal-routing)
   - [Supported Data Types](#supported-data-types)
   - [Standard IEC Address Prefixes (%I, %Q, %M, %N, %R, %C)](#standard-iec-address-prefixes)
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
   - [Converting Canvas Selections into Modules](#converting-canvas-selections-into-modules)
   - [The Dedicated Module Editor Window](#the-dedicated-module-editor-window)
   - [Multi-Type Port Pins & Signal Flow](#multi-type-port-pins--signal-flow)
   - [Module Export, Import & Library Reuse](#module-export-import--library-reuse)
7. [Digital Signal Processing (DSP) & Math Library](#7-digital-signal-processing-dsp--math-library)
   - [Filter Design Dialog (FIR & IIR Biquad)](#filter-design-dialog-fir--iir-biquad)
   - [RMS, Peak Envelope & Moving Average](#rms-peak-envelope--moving-average)
   - [Complex Numbers, Polar/Rectangular & Phasors](#complex-numbers-polarrectangular--phasors)
   - [Symmetrical Components & Frequency Estimation](#symmetrical-components--frequency-estimation)
8. [Power System & Industrial Protection Suite](#8-power-system--industrial-protection-suite)
   - [ANSI 51: Time-Overcurrent (IEEE & IEC Curves)](#ansi-51-time-overcurrent-ieee--iec-curves)
   - [ANSI 87: Percentage Differential Protection (Dual-Slope)](#ansi-87-percentage-differential-protection-dual-slope)
   - [ANSI 21: Distance Protection (Mho Impedance Zones)](#ansi-21-distance-protection-mho-impedance-zones)
   - [ANSI 50, 27/59, and 81 Functions](#ansi-50-2759-and-81-functions)
9. [Target Microcontrollers & Hardware Profiles](#9-target-microcontrollers--hardware-profiles)
   - [Supported Hardware: STM32, RP2040, ESP32, Arduino](#supported-hardware-stm32-rp2040-esp32-arduino)
   - [Board Profile Files (.leconfig)](#board-profile-files-leconfig)
   - [Hardware Debouncing & Pin Aliasing](#hardware-debouncing--pin-aliasing)
10. [The Canonical Compiler & Optimization Engine](#10-the-canonical-compiler--optimization-engine)
    - [The Compilation Pipeline](#the-compilation-pipeline)
    - [Optimization Levels (-O0, -O1, -O2, -Os)](#optimization-levels-o0-o1-o2-os)
    - [Reading the Lowered Disassembly](#reading-the-lowered-disassembly)
    - [Exporting Static C Embedded Arrays](#exporting-static-c-embedded-arrays)
11. [Hardware Deployment, Live Telemetry & Monitoring](#11-hardware-deployment-live-telemetry--monitoring)
    - [USB/UART Virtual COM Port Flashing](#usbuart-virtual-com-port-flashing)
    - [Live Signal Wire Highlighting](#live-signal-wire-highlighting)
    - [Live Forcing & Overriding Variables](#live-forcing--overriding-variables)
12. [High-Speed Sequence of Events (SER) & Event Recorder](#12-high-speed-sequence-of-events-ser--event-recorder)
    - [SER Trip Logging Architecture](#ser-trip-logging-architecture)
    - [Multi-Rate Transient Fault Capture](#multi-rate-transient-fault-capture)
    - [Waveform Analysis with EventViewer](#waveform-analysis-with-eventviewer)
13. [Application Preferences & Customization](#13-application-preferences--customization)
    - [Hardware Accelerated Rendering & GPU Selection](#hardware-accelerated-rendering--gpu-selection)
    - [Color Themes & Visual Presets](#color-themes--visual-presets)
    - [Autosave, Backups & Crash Recovery](#autosave-backups--crash-recovery)
14. [Troubleshooting, Common Traps & FAQ](#14-troubleshooting-common-traps--faq)

---

# 1. Fundamental Philosophy & Architecture

### The Cyclic Scan Execution Model

Traditional software written in Python, JavaScript, or general-purpose C++ relies on an **event-driven** execution model: code sleeps until an interrupt or callback fires. In safety-critical embedded systems and industrial automation, event-driven loops are susceptible to jitter, priority inversions, buffer overflows, and race conditions.

LogicElements Studio employs the time-tested **Cyclic Scan Model** codified by IEC 61131-3:

```
  ┌────────────────────────────────────────────────────────┐
  │                   1. READ INPUTS                       │
  │  Copy physical microcontroller GPIOs & ADCs to the     │
  │  Process Image Input Table (%I, %IW).                  │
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
  │  Table (%Q, %QW) directly onto physical hardware pins. │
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
- **Guaranteed Safe States**: If communications drop or hardware detects an unhandled fault, outputs drop immediately to their user-configured safe states.

### Memory Architecture: Registers, I/O & Scratchpad

Microcontroller RAM is partitioned into isolated, strictly validated memory spaces:

| Zone | Identifier | Type | Purpose | Persistence |
| :--- | :--- | :--- | :--- | :--- |
| **Digital Inputs** | `%I0` .. `%In` | Boolean | Mirrored physical digital input pins | Overwritten every scan from GPIO |
| **Digital Outputs** | `%Q0` .. `%Qn` | Boolean | Commanded physical digital output relays | Latched to GPIO at end of scan |
| **Analog Inputs** | `%IW0` .. `%IWn` | Float | Scaled physical analog sensor inputs | Overwritten every scan from ADC |
| **Analog Outputs** | `%QW0` .. `%QWn` | Float | Commanded physical DAC or PWM outputs | Latched to DAC/PWM at end of scan |
| **Boolean Registers** | `%M0` .. `%Mn` | Boolean | Internal logic flags, latches, coils | Retentive across scans |
| **Integer Registers** | `%N0` .. `%Nn` | Int32 | Counters, state machine states, offsets | Retentive across scans |
| **Float Registers** | `%R0` .. `%Rn` | Float32 | Process variables, calculations, setpoints | Retentive across scans |
| **Complex Registers**| `%C0` .. `%Cn` | Phasor | Complex electrical phasors (Real + Imag) | Retentive across scans |
| **Scratchpad Temp** | `T_BOOL`, `T_FLT` | Temp | Intermediate net evaluation storage | Automatically recycled by compiler |

---

# 2. Workspace & User Interface Tour

The LogicElements Studio interface is arranged to maximize visual productivity and situational awareness:

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│ Menu Bar: File  Edit  View  Project  Hardware  Tools  Help                      │
├─────────────────────────────────────────────────────────────────────────────────┤
│ Toolbar: [New] [Open] [Save] | [Undo] [Redo] | [Zoom] [Grid] | [Compile] [Flash] │
├───────────────┬───────────────────────────────────────────────┬─────────────────┤
│ PALETTE DOCK  │               MAIN CANVAS TABS                │ PROPERTIES DOCK │
│ ────────────  │ ┌───────────────┬───────────────┬───────────┐ │ ─────────────── │
│ ► Logic Gates │ │ Sheet 1: Main │ Sheet 2: Temp │ Module:PID│ │ Node: Diff87    │
│ ► Timers/Cnt  │ ├───────────────┴───────────────┴───────────┤ │ Type: DIFF_87   │
│ ► DSP & Math  │ │                                           │ │ ─────────────── │
│ ► Protection  │ │      [IN0] ───┐                           │ │ Slope 1: 0.35   │
│ ► I/O & Regs  │ │               ├──── [AND1] ───► [OUT0]    │ │ Slope 2: 0.70   │
│ ► Modules     │ │      [IN1] ───┘                           │ │ Pickup:  0.50   │
├───────────────┤                                               ├─────────────────┤
│ PROJECT TREE  │                                               │ TARGET BOARD    │
│ ────────────  │                                               │ ─────────────── │
│ ▼ Project     │                                               │ STM32F401RE     │
│   ├── Sheets  │                                               │ Digital In: 4/8 │
│   └── Modules │                                               │ Flash: 24% used │
├───────────────┴───────────────────────────────────────────────┴─────────────────┤
│ CONSOLE & VT100 SERIAL TERMINAL: Build logs, optimization stats & live packets  │
└─────────────────────────────────────────────────────────────────────────────────┘
```

### Visual Canvas & Navigation

- **Pan Canvas**: Click and hold the **Middle Mouse Button** (or hold **Spacebar + Left Click**) and drag across the canvas.
- **Zoom In / Out**: Scroll the **Mouse Wheel** to zoom centered under the cursor. Alternatively, use `Ctrl + +` and `Ctrl + -`.
- **Select Elements**: Left-click any element, wire, or drag a selection box around multiple nodes.
- **Align & Distribute**: Select multiple nodes and use the **View $\rightarrow$ Align** commands (`Align Left`, `Align Top`, `Distribute Horizontally`, `Distribute Vertically`) to maintain clean, professional schematics.

### Grid Styling & Visual Watermarks

Under **View $\rightarrow$ Grid Style** or in **Tools $\rightarrow$ Options $\rightarrow$ Canvas & Grid**, choose your preferred visual appearance:
- **Grid Lines**: Continuous subtle orthogonal grid lines for traditional CAD drafting.
- **Grid Points**: Clean intersection dots at grid corners for a modern, distraction-free visual environment.
- **Element Watermarks**: When enabled in **Tools $\rightarrow$ Options $\rightarrow$ Canvas $\rightarrow$ Show Element Watermarks**, logic gates render a faint, elegant watermark of their symbolic function (e.g., standard ANSI/IEEE logic shape) inside the element body. This setting is disabled by default to maintain minimalist CAD rendering.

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

### Standard IEC Address Prefixes

LogicElements Studio adopts standard industrial IEC 61131-3 address prefixes:
- `%I0`, `%I1`, `%I2`: Physical digital inputs (switches, pushbuttons, optocouplers).
- `%Q0`, `%Q1`, `%Q2`: Physical digital outputs (relays, contactors, pilot lamps, solenoid valves).
- `%IW0`, `%IW1`: Physical analog inputs (0-10V, 4-20mA, RTDs, thermocouples).
- `%QW0`, `%QW1`: Physical analog outputs (variable speed drives, proportional valves).
- `%M0` .. `%M1023`: Internal memory coils (boolean flags).
- `%N0` .. `%N255`: Internal integer data registers.
- `%R0` .. `%R255`: Internal floating-point registers.
- `%C0` .. `%C63`: Internal complex phasor registers.

### Type-Safe Wiring & Automatic Conversions

When dragging a wire from an output pin to an input pin:
- Connecting identical types (e.g., Bool to Bool) connects instantly.
- The compiler automatically allows compatible promotions where mathematically sound.
- If explicit conversion is required, use the conversion elements (`INT_TO_FLOAT`, `FLOAT_TO_INT`, `BOOL_TO_INT`, `RECT2POLAR`, `POLAR2RECT`).

### Safe States & Power-On Defaults

In industrial systems, unintended motion during boot-up or fault conditions must be prevented:
- **Safe State**: For every `DigitalOutputNode`, you can configure whether its de-energized/fault state is `0` (Low/Open) or `1` (High/Closed).
- **Initial Values**: For all Registers (`%M`, `%N`, `%R`), specify initial power-on values loaded during boot before the first scan cycle begins.

---

# 4. Step-by-Step Hands-On Tutorials

---

### Tutorial 1: Motor Start/Stop Seal-In Circuit with Safety Interlock

**Goal**: Implement the standard industrial three-wire motor starter circuit with a physical Start pushbutton, Stop pushbutton, Emergency Stop (E-Stop) safety interlock, and a 5-second automatic run timer.

#### Schematic Layout:
```
  [Start Button: %I0] ──────┐
                            ├─── [OR] ───┐
  [Motor Aux Contact: %M0] ─┘            │
                                         ├─── [AND] ─── [TON: 5000ms] ───┬───► [Motor Coil: %Q0]
  [Stop Button (NC): %I1] ───────────────┤                               └───► [Aux Latch: %M0]
                                         │
  [E-Stop (NC): %I2] ────────────────────┘
```

#### Step-by-Step Instructions:
1. **Place Digital Inputs**:
   - Drag three `DigitalInput` nodes from the palette.
   - Select node 1: Set Address to `%I0`, Alias to `START_PB`.
   - Select node 2: Set Address to `%I1`, Alias to `STOP_PB`.
   - Select node 3: Set Address to `%I2`, Alias to `ESTOP_PB`.
2. **Place Logic Gates**:
   - Drag an `OR` gate and an `AND` gate onto the canvas.
   - Configure the `AND` gate in Properties to have **3 Inputs** (`in_a`, `in_b`, `in_c`).
3. **Place the Run Timer & Coils**:
   - Drag a `TON` (On-Delay Timer) node. In Properties, set `preset_ms` to `5000`.
   - Drag a `DigitalOutput` node: Set Address to `%Q0`, Alias to `MOTOR_CONTACTOR`.
   - Drag a `BoolRegister` node: Set Address to `%M0`, Alias to `MOTOR_RUN_AUX`.
4. **Wire the Circuit**:
   - Wire `START_PB.out` to `OR.in_a`.
   - Wire `MOTOR_RUN_AUX.out` to `OR.in_b`.
   - Wire `OR.out` to `AND.in_a`.
   - Wire `STOP_PB.out` to `AND.in_b`.
   - Wire `ESTOP_PB.out` to `AND.in_c`.
   - Wire `AND.out` to `TON.in`.
   - Wire `TON.out` to both `MOTOR_CONTACTOR.in` and `MOTOR_RUN_AUX.in`.
5. **Compile & Test**:
   - Click **Project $\rightarrow$ Compile Circuit** (`F7`).
   - The Console will confirm successful compilation with zero errors.

---

### Tutorial 2: Analog Temperature Sensing with Deadband, Scaling & PID

**Goal**: Read a raw 12-bit ADC temperature sensor ($0 \dots 4095$ counts), scale it to engineering units ($-20.0^\circ\text{C} \dots 120.0^\circ\text{C}$), filter out sensor noise with a deadband, and feed it into a closed-loop PID controller driving a heating element.

#### Schematic Layout:
```
  [ADC: %IW0] ──► [SCALE: 0..4095 -> -20..120] ──► [DEADBAND: 0.5] ──► [PID Controller] ──► [Heater: %QW0]
                                                                               ▲
  [Target Setpoint: %R0 = 65.0] ───────────────────────────────────────────────┘
```

#### Step-by-Step Instructions:
1. **Place the Analog Input**:
   - Drag an `AnalogInput` node.
   - Set Address to `%IW0`, Channel to `0`, Alias to `TEMP_SENSOR_RAW`.
2. **Configure Scaling**:
   - Drag a `SCALE` node.
   - In Properties, set:
     - `raw_min = 0.0`
     - `raw_max = 4095.0`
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
   - Drag a `FloatRegister` node: Address `%R0`, Initial Value `65.0`, Alias `TEMP_SP`.
   - Drag an `AnalogOutput` node: Address `%QW0`, Alias `HEATER_PWM`.
   - Wire `TEMP_SP.out` to `PID.Setpoint`.
   - Wire `DEADBAND.out` to `PID.ProcessValue`.
   - Wire `PID.ControlOutput` to `HEATER_PWM.in`.

---

### Tutorial 3: Transformer Differential (ANSI 87) & Inverse-Time Overcurrent (ANSI 51)

**Goal**: Implement an industrial utility-grade generator/transformer protection scheme utilizing dual-slope percentage differential protection combined with backup inverse-time phase overcurrent protection.

#### Schematic Layout:
```
  [Primary CT Current: %C0]   ───┬───► [DIFF_87: Slope 1=35%, Slope 2=70%] ───┬───► [OR] ──► [TRIP COIL: %Q0]
                                 │                                             │
  [Secondary CT Current: %C1] ───┘                                             │
                                                                               │
  [Primary CT Current: %C0]   ───────► [OVERCURRENT_51: IEC Very Inverse] ────┘
```

#### Step-by-Step Instructions:
1. **Place CT Phasor Inputs**:
   - Drag two `ComplexRegister` nodes representing calibrated CT secondary currents:
     - Node 1: Address `%C0`, Alias `CT_PRIMARY_PHASOR`.
     - Node 2: Address `%C1`, Alias `CT_SECONDARY_PHASOR`.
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
   - Drag a `DigitalOutput` node: Address `%Q0`, Alias `BREAKER_TRIP_RELAY`.
   - Wire `OR.out` to `BREAKER_TRIP_RELAY.in`.

---

### Tutorial 4: Sensor Signal Conditioning with Biquad/FIR Filtering, Moving Average & Peak Detection

**Goal**: Build a digital signal conditioning pipeline for a vibration or acoustic transducer to remove high-frequency noise, compute true running average, and latch peak mechanical shocks.

#### Schematic Layout:
```
  [Analog Vibration Sensor] ──► [BIQUAD: Low-Pass 100 Hz] ──► [MOVING_AVG: 16 Samples] ──► [PEAK_DETECTOR]
                                                                                                 │
                                                                                                 ▼
                                                                                      [Peak Shock: %R5]
```

#### Step-by-Step Instructions:
1. **Place Sensor Input**:
   - Place an `AnalogInput` node configured for ADC channel 1 (`%IW1`).
2. **Design the Biquad Filter**:
   - Drag a `BIQUAD` node onto the canvas.
   - Double-click the node or open the **DSP Filter Designer** from the Tools menu.
   - Select **Lowpass**, set Sample Rate to `1000 Hz`, Cutoff Frequency to `100 Hz`, and $Q = 0.707$ (Butterworth).
   - Click **Apply Coefficients**: $b_0, b_1, b_2, a_1, a_2$ are automatically populated into the node properties.
3. **Add Moving Average**:
   - Drag a `MOVING_AVG` node. Set `window_size = 16`.
4. **Add Peak Envelope Follower**:
   - Drag a `PEAK_DETECTOR` node. Set `decay_rate = 0.05` (smooth peak hold).
5. **Connect & Store**:
   - Wire `AnalogInput.out` $\rightarrow$ `BIQUAD.in`.
   - Wire `BIQUAD.out` $\rightarrow$ `MOVING_AVG.in`.
   - Wire `MOVING_AVG.out` $\rightarrow$ `PEAK_DETECTOR.in`.
   - Place a `FloatRegister` (`%R5`, `PEAK_VIBRATION`) and wire `PEAK_DETECTOR.out` to it.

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

LogicElements Studio provides a centralized **Variable System** enabling parameters to be adjusted globally across dozens of elements simultaneously.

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
- **Independent Undo/Redo**: Full undo/redo history scoped to the active module.

---

# 7. Digital Signal Processing (DSP) & Math Library

LogicElements Studio features a comprehensive real-time DSP calculation engine operating with 32-bit floating point precision:

### Filter Design Dialog (FIR & IIR Biquad)

Access via **Tools $\rightarrow$ DSP Filter Designer**:
- **Biquad IIR Filter**: Generates 2nd-order Direct Form II Transposed sections for Lowpass, Highpass, Bandpass, and Notch responses.
- **FIR Filter Designer**: Windowed sinc FIR design (Rectangular, Hann, Hamming, Blackman) with up to 64 taps. Computes frequency and phase response curves in real time.

### RMS, Peak Envelope & Moving Average

- **`RMS`**: Computes true Root Mean Square power/energy over an arbitrary sliding window:
  $$V_{RMS} = \sqrt{\frac{1}{N} \sum_{k=0}^{N-1} x[k]^2}$$
- **`PEAK_DETECTOR`**: Asymmetric peak follower with instantaneous attack and configurable exponential decay.
- **`MOVING_AVG`**: Ring-buffer sliding window averager for DC level estimation.

---

# 8. Power System & Industrial Protection Suite

LogicElements Studio includes IEEE and IEC compliant utility protection algorithms:

### ANSI 51: Time-Overcurrent (IEEE & IEC Curves)

Evaluates complex current magnitude against a pickup threshold and integrates standard inverse-time curves:
$$t_{operate} = \text{time\_dial} \times \left( \frac{A}{M^p - 1} + B \right), \quad M = \frac{|I|}{I_{pickup}}$$

Standard curves supported:
- **IEC Normal Inverse** ($A = 0.14, p = 0.02$)
- **IEC Very Inverse** ($A = 13.5, p = 1.0$)
- **IEC Extremely Inverse** ($A = 80.0, p = 2.0$)
- **IEEE Moderately Inverse**, **IEEE Very Inverse**, **IEEE Extremely Inverse**
- **Definite Time**

### ANSI 87: Percentage Differential Protection (Dual-Slope)

Provides high-speed phase differential protection for transformers, generators, and busbars with dual-slope restraint:
- **Slope 1**: Guards against normal CT mismatch and tap-changer variations during through-faults.
- **Slope 2**: Guards against severe CT saturation under heavy external fault currents.

---

# 9. Target Microcontrollers & Hardware Profiles

### Supported Hardware

LogicElements natively targets standard commercial microcontrollers:
1. **STMicroelectronics STM32**:
   - Nucleo-F401RE, Nucleo-F446RE, Nucleo-F767ZI, Nucleo-G474RE.
2. **Raspberry Pi RP2040**:
   - Raspberry Pi Pico, Pico W, Waveshare RP2040.
3. **Espressif ESP32**:
   - ESP32-WROOM-32, ESP32-S3.
4. **Arduino**:
   - Uno (ATmega328P), Mega 2560 (ATmega2560).

### Board Profile Files (`.leconfig`)

Target board capabilities are defined in clean JSON `.leconfig` files specifying physical pins, UART baud rates, ADC reference voltages, and hardware timers.

---

# 10. The Canonical Compiler & Optimization Engine

LogicElements Studio routes 100% of circuit builds through the canonical C++17 `le_compiler_static.lib` engine.

### Optimization Levels

Configure via **Project $\rightarrow$ Project Settings**:
- **`-O0` (Schematic Debugging)**: 1:1 mapping from canvas gates to instructions. All intermediate wires exist as inspectable registers. Ideal for step-by-step diagnostics.
- **`-O1` (Basic Optimization)**: Safe destination register coalescing and basic dead-code elimination.
- **`-O2` (Full Optimization - Recommended)**: Enables Constant Folding, Common Subexpression Elimination (CSE), Hardware Inversion Folding, and Liveness-based Scratchpad Register Recycling.
### Interactive Disassembly Viewer

When you compile a circuit (**Project $\rightarrow$ Compile Circuit** or `Ctrl + B`), the **Disassembly Panel** displays the lowered virtual machine bytecode in an interactive viewer:

- **Register Cross-Highlighting**: Hovering over any register operand (such as `%B[0]`, `%IN[1]`, or `%R[3]`) immediately highlights every other occurrence of that register across the entire disassembly listing. This allows you to visually trace dataflow and signal dependencies through the execution sequence.
- **Hardware Pin Alias Tooltips**: Pausing the cursor over a register displays a tooltip resolving its physical board alias (e.g., `%IN[0] → START_PB`, `%OUT[0] → MOTOR_RUN`), bridging the gap between low-level bytecode and physical schematic wiring.
- **Theme-Aware Syntax Styling**: The viewer automatically adapts to Light, Dark, and High-Contrast IDE color schemes with clear token differentiation for opcodes, registers, immediate constants, and comment annotations.

---

# 11. Hardware Deployment, Live Telemetry & Monitoring


### USB/UART Virtual COM Port Flashing

1. Connect your target board via USB.
2. Select your serial port in the **Hardware** menu.
3. Click **Hardware $\rightarrow$ Flash to Board** (`Ctrl + U`).
4. The IDE transmits the compiled binary payload using framed **Pulse Protocol** packets verified with an IEEE 802.3 CRC32 checksum.

### Live Signal Wire Highlighting

During hardware monitoring:
- Active Boolean wires highlight in bright glowing green (`TRUE`).
- Inactive wires appear in dark muted green (`FALSE`).
- Numeric registers and analog wires display their live floating-point values directly above each pin.

---

# 12. High-Speed Sequence of Events (SER) & Event Recorder

### SER Trip Logging

Up to 128 digital channels can be marked as **SER Channels**. When a trip or state change occurs, the microcontroller timestamps the event with microsecond resolution and buffers it into non-volatile event storage.

### Waveform Analysis with EventViewer

Open via **Tools $\rightarrow$ Event Recorder Waveform Viewer**:
- View pre-fault and post-fault analog and digital waveforms.
- Measure fault clearing times using dual interactive cursors ($\Delta t, \Delta V, \Delta I$).

---

# 13. Application Preferences & Customization

### Hardware Accelerated Rendering & GPU Selection

Under **Tools $\rightarrow$ Options $\rightarrow$ Canvas & Grid**:
- **Hardware Acceleration**: Renders the canvas via a hardware-accelerated `QOpenGLWidget` viewport.
- **Discrete GPU Selection**: On multi-GPU systems (such as laptops with both integrated AMD/Intel GPUs and discrete NVIDIA GeForce RTX), select high-performance GPU execution.
- **MSAA Antialiasing**: Enable 2x, 4x, or 8x multisample antialiasing for razor-sharp wire routing.
- **Low FPS Monitoring**: If software rendering drops below 30 FPS, a non-intrusive banner offers one-click hardware acceleration activation.

### Color Themes & Visual Presets

Under **Tools $\rightarrow$ Options $\rightarrow$ Theme & Appearance**:
- Choose from 5 tailored presets: **Dark (Default)**, **Light**, **High Contrast**, **Midnight Blue**, and **Industrial Slate**.
- Fully customize canvas background, grid lines, surface colors, and accent highlights.

---

# 14. Troubleshooting, Common Traps & FAQ

### Q: Why won't my wire connect between two pins?
**A**: Terminal pins enforce strict data types. You cannot connect a 32-bit Float output directly into a 1-bit Boolean input without an explicit comparison (`CMP_GT`, `CMP_EQ`) or conversion block (`FLOAT_TO_BOOL`).

### Q: What is a "Combinatorial Feedback Loop" error?
**A**: If the output of a logic gate connects back to its own input with zero intervening delay or latch, the value is mathematically undefined within a single scan period. Insert a `Latch`, `R_TRIG`, or a 1-cycle delay register (`%M`) to break the instantaneous loop.

### Q: The console reports "Hardware Budget Exceeded". What does this mean?
**A**: Your circuit uses more physical inputs or outputs than your selected target board profile possesses (e.g., using 10 digital inputs when an Arduino Uno profile provides 8). Switch to a larger board profile (e.g., STM32 Nucleo) or reduce physical pin usage.

---

*LogicElements Studio Documentation &copy; 2026. Designed for mission-critical determinism.*
