# DSP & Electrical Protection Engineering Guide

This guide provides an in-depth reference for control engineers, relay technicians, and embedded DSP designers utilizing **LogicElements IDE**.

---

# Table of Contents

1. [Electrical Protection Suite Overview](#1-electrical-protection-suite-overview)
2. [ANSI 51: Time-Overcurrent Protection](#2-ansi-51-time-overcurrent-protection)
3. [ANSI 87: Percentage Differential Protection](#3-ansi-87-percentage-differential-protection)
4. [ANSI 21: Distance Protection & Mho Characteristics](#4-ansi-21-distance-protection--mho-characteristics)
5. [ANSI 50, 27/59, 81 Protection Elements](#5-ansi-50-2759-81-protection-elements)
6. [Phasor Estimation & Symmetrical Components](#6-phasor-estimation--symmetrical-components)
7. [Digital Signal Processing (DSP) Suite](#7-digital-signal-processing-dsp-suite)
8. [FIR & Biquad IIR Filter Design](#8-fir--biquad-iir-filter-design)
9. [Signal Envelope, RMS & Frequency Tracking](#9-signal-envelope-rms--frequency-tracking)

---

# 1. Electrical Protection Suite Overview

LogicElements IDE provides a utility-grade protection relay engine executing directly inside resource-constrained embedded microcontrollers. 

### Why Deterministic Cyclic Scan Matters for Protection

In power system protection, a trip decision delayed by 10 milliseconds can result in transformer tank rupture, generator stator damage, or wide-area grid instability. The LogicElements engine evaluates all protection elements on a strictly timed periodic scan (typically $1\text{ ms} = 1000\text{ Hz}$ or sub-millisecond rates on high-speed STM32/RP2040 platforms), ensuring deterministic clearing times without operating system overhead.

---

# 2. ANSI 51: Time-Overcurrent Protection

The **`OVERCURRENT_51`** element implements standard inverse-time characteristic curves according to IEEE C37.112 and IEC 60255-151 standards.

### Mathematical Formulation

Operating time $t_{operate}$ is calculated dynamically as a function of the multiple of pickup current $M$:

$$M = \frac{|I_{input}|}{I_{pickup}}$$

For $M > 1.0$, the element accumulates operate time according to:

$$t_{operate}(M) = \text{TimeDial} \times \left( \frac{A}{M^p - 1} + B \right)$$

When current drops below pickup ($M < 1.0$), the element cools along an electromechanical or linear reset curve:

$$t_{reset}(M) = \text{TimeDial} \times \left( \frac{t_{reset\_constant}}{1 - M^2} \right)$$

### Standard Curve Parameters

| Curve Name | Standard | $A$ | $B$ | $p$ | Reset Const | Typical Application |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **IEC Normal Inverse** | IEC 60255 | 0.14 | 0.00 | 0.02 | 4.6 | General feeder protection |
| **IEC Very Inverse** | IEC 60255 | 13.50 | 0.00 | 1.00 | 4.6 | Feeders with high through-faults |
| **IEC Extremely Inverse**| IEC 60255 | 80.00 | 0.00 | 2.00 | 4.6 | Transformer inrush / grading |
| **IEC Long-Time Inverse** | IEC 60255 | 120.00 | 0.00 | 1.00 | 4.6 | Neutral resistors and other slow heating |
| **IEC Short-Time Inverse** | IEC 60255 | 0.05 | 0.00 | 0.04 | 4.6 | Short lines and fast backup |
| **US Moderately Inverse** (U1) | U.S. | 0.0104 | 0.0226 | 0.02 | 4.6 | Coordination with relays in North America |
| **US Inverse** (U2) | U.S. | 5.95 | 0.18 | 2.00 | 4.6 | The same |
| **US Very Inverse** (U3) | U.S. | 3.88 | 0.0963 | 2.00 | 4.6 | The same |
| **US Extremely Inverse** (U4) | U.S. | 5.67 | 0.0352 | 2.00 | 4.6 | The same, with fuses |
| **US Short-Time Inverse** (U5) | U.S. | 0.00342 | 0.00262 | 0.02 | 4.6 | Fast backup |
| **IEEE Moderately Inv** | IEEE C37 | 0.0515| 0.114| 0.02 | 4.6 | Coordinated industrial breakers |
| **IEEE Very Inverse** | IEEE C37 | 19.61 | 0.491| 2.00 | 4.6 | Fast coordination with fuses |
| **IEEE Extremely Inv** | IEEE C37 | 28.2 | 0.1217| 2.00 | 4.6 | Distribution transformer protection |
| **Definite Time** | Custom | 0.00 | 1.00 | 0.00 | 0.0 | A fixed delay. The time dial is the delay in seconds, and 0 trips at once |

### Pickup

The output **Pickup** is on as soon as the current is above the pickup, long before **Trip**. Use it to start an event recording, to hold a recloser, or as an alarm.

### Gated Directional Supervision

The element features a dedicated boolean **Enable** pin. In directional overcurrent schemes, connect a directional element (such as an impedance or reverse power detector) to this pin. When `Enable = FALSE`, the element will immediately halt forward integration and cool along its reset curve.

### Direction (ANSI 67), reclosing (ANSI 79), and breaker failure (ANSI 50BF)

- **`DIRECTIONAL_67`** compares a voltage with a current, and has the outputs `Forward` and `Reverse`. Use the method `Impedance` for the negative and zero sequence, and `Angle` for phases and the positive sequence. Connect one of the outputs to the `Enable` pin of an `OVERCURRENT_51`.
- **`RECLOSE_79`** closes a breaker again after a trip. It needs a trip at `Start` and a breaker contact at `Closed`. Everything else is optional: up to eight shots, inputs to hold, permit, skip, and block, and the outputs `Shot`, `State`, and `Reason` to build your own scheme around it.
- **`BREAKER_FAILURE_50BF`** trips the breakers around one that didn't open. Connect the trip of the breaker to `Start`, and its currents to `A`, `B`, and `C`. If a current still flows after the trip time, `Trip` comes on. `Retrip` gives the same breaker a second chance.

The [element reference](ELEMENTS.md#directional_67) lists all their pins and settings.

---

# 3. ANSI 87: Percentage Differential Protection

The **`DIFF_87`** block implements high-speed dual-slope percentage differential protection with restraint.

### Operating and Restraint Currents

For an $N$-terminal differential zone with complex phasor currents $\vec{I}_1, \vec{I}_2, \dots, \vec{I}_N$:

$$\vec{I}_{operate} = \left| \sum_{k=1}^N \vec{I}_k \right|$$

$$I_{restraint} = \sum_{k=1}^N |\vec{I}_k|$$

Many relays use *half* the sum, or the largest current. Choose that with **Restraint Current** in the inspector, or convert settings that come from another relay.

### Dual-Slope Characteristic

```
  Operate Current (I_op)
       ▲
       │                                     / Slope 2 (slp2 = 70%)
       │                                   /
       │                    Slope 1      /
       │                 (slp1 = 35%)  /
       │                     ┌───────/
       │                   / │
       │                 /   │
  o87p ┼───────────────/     │
  (0.3)│               │     │
       └───────────────┴─────┴─────────────────────────► Restraint Current (I_res)
                       0    irs1 (Break 1 = 2.0 pu)
```

1. **Minimum Pickup ($o87p$)**: Guards against small magnetizing currents and zero-load noise.
2. **Slope 1 ($slp1$)**: Operates up to breakpoint $irs1$ (typically $1.5 \dots 2.5\text{ pu}$). Compares differential current against restraint to compensate for nominal CT ratio errors and transformer off-nominal tap changer positions.
3. **Slope 2 ($slp2$)**: Active above $irs1$ (typically $50\% \dots 80\%$). Highly desensitized against severe external through-faults causing deep CT core saturation.

In many relays, the first slope starts at zero, and the pickup is only a floor. Set **Slope Starts At** to `Zero` for that. The plot in the inspector shows the result.

### Transformers: harmonics and the unrestrained trip

When a transformer is switched on, it can draw several times its rated current, and only on one side. This *inrush* looks like a fault, but it has a large second harmonic, and often a fourth. With too much voltage, a transformer draws a fifth harmonic.

1. Turn on **More Pins** in the inspector of the `DIFF_87`.
2. Measure the harmonics of the operate current with `PHASOR_1P` or `PHASOR_3P` elements. Set their **Harmonic** to 2, 4, and 5.
3. Connect them to `Second`, `Fourth`, and `Fifth`, with the same phase compensation as the currents.
4. Set **Unrestrained** above the largest inrush, such as 8 to 10 times the rated current. Faults above it trip whatever the harmonics are, because a saturated current transformer makes harmonics too.

A harmonic needs more than two scans in each of its cycles: at 60 Hz, that's 300 scans per second for the second one, and 660 for the fifth. The compiler warns if the scan rate is too low.

---

# 4. ANSI 21: Distance Protection & Mho Characteristics

**`DISTANCE_21`** is one zone for a line with three phases. It measures the six loops at once, each with a mho circle, a quadrilateral, or both:

- Loops to ground: $Z_{AG} = V_A / (I_A + k_0 I_R)$, with the residual current $I_R = I_A + I_B + I_C$ and $k_0 = (Z_0 - Z_1) / (3 Z_1)$.
- Loops between phases: $Z_{AB} = (V_A - V_B) / (I_A - I_B)$.
- Every loop is polarized by the positive-sequence voltage from before the fault. A fault right at the relay trips if it is in front, and not if it is behind.
- The quadrilateral reaches faults with resistance: its sides are `resistance` ohms from the line, its top is at the reach, tilted by `tilt`.
- `Direction` `Reverse` turns the zone around, for the reverse zone of POTT and DCB. `Block`, `Phase_Permit`, and `Ground_Permit` take loss of potential, power swing blocking, and fault-type selection.

**`FAULT_TYPE`** tells which phases a fault involves, from the three currents. In a fault of two phases to ground, the loop to ground of the healthy phase can see an impedance inside its zone, so a single-pole trip would open the wrong phase. Its outputs `AG` to `CA` say which loops may trip: connect each to the same loop of `DISTANCE_21` through an `AND` gate. `Single` is on for one phase to ground, where a single-pole trip is right. It uses the angle between the negative-sequence and the zero-sequence current, and the largest phase current.

The older **`DIST_21`** compares one voltage and one current with a mho circle.

### Mho Circle Formulation

Given measured loop impedance $Z_{meas} = R + jX$:

$$\text{Trip Zone}: \left| Z_{meas} - \frac{Z_{reach}}{2} \right| \le \left| \frac{Z_{reach}}{2} \right|$$

Where:
- $Z_{reach} = \text{Reach} \times e^{j \cdot \text{LineAngle}}$
- **Zone 1 (Underreaching)**: Typically set to $80\% \dots 85\%$ of the line impedance with $0\text{ ms}$ delay.
- **Zone 2 (Overreaching)**: Set to $120\% \dots 150\%$ of the line impedance with a $200 \dots 400\text{ ms}$ coordination delay.

---

# 5. ANSI 50, 27/59, 81 Protection Elements

- **`OVERCURRENT_50` (Instantaneous Overcurrent)**: Trips in $< 1\text{ ms}$ whenever current magnitude exceeds a high-set threshold.
- **`VOLTAGE_27` (Undervoltage)**: Detects phase or bus undervoltage for motor shedding and islanding.
- **`VOLTAGE_59` (Overvoltage)**: Protects against load rejection and Ferranti effect overvoltages.
- **`FREQ_81` (Under/Over Frequency)**: Accurate zero-crossing frequency estimation for grid tie and load shedding.

---

# 6. Phasor Estimation & Symmetrical Components

- **`PHASOR_1P` & `PHASOR_3P`**: Converts raw sampled time-domain voltage/current waveforms into calibrated complex phasors $\vec{V} = V_{mag} \angle \theta$ using sliding Discrete Fourier Transform (DFT).
- **`SYM_COMP` (Fortescue Symmetrical Components)**:
  Decomposes 3-phase unbalanced phasors $(\vec{A}, \vec{B}, \vec{C})$ into:
  $$\vec{V}_0 = \frac{1}{3} (\vec{A} + \vec{B} + \vec{C}) \quad \text{(Zero Sequence)}$$
  $$\vec{V}_1 = \frac{1}{3} (\vec{A} + a\vec{B} + a^2\vec{C}) \quad \text{(Positive Sequence)}$$
  $$\vec{V}_2 = \frac{1}{3} (\vec{A} + a^2\vec{B} + a\vec{C}) \quad \text{(Negative Sequence)}$$
  Where $a = e^{j 120^\circ} = -\frac{1}{2} + j \frac{\sqrt{3}}{2}$.

---

# 7. Digital Signal Processing (DSP) Suite

### Real-Time Mathematical Engine

The DSP library in LogicElements executes using IEEE 754 32-bit single-precision floating point instructions. Stateful filters maintain internal delay lines across scan cycles without dynamic allocation.

---

# 8. FIR & Biquad IIR Filter Design

### Biquad IIR Filter (`BIQUAD`)

Implements a Direct Form II Transposed biquad section:

$$y[n] = b_0 x[n] + b_1 x[n-1] + b_2 x[n-2] - a_1 y[n-1] - a_2 y[n-2]$$

Use the built-in **DSP Filter Designer** to automatically generate coefficients for Butterworth, Chebyshev, and Bessel filters.

### Finite Impulse Response Filter (`FIR_FILTER`)

Implements an $M$-tap linear-phase convolution filter:

$$y[n] = \sum_{k=0}^{M-1} h[k] x[n-k]$$

Guarantees exact linear phase (constant group delay), eliminating phase distortion in critical waveform measurements.

---

# 9. Signal Envelope, RMS & Frequency Tracking

- **`RMS`**: True RMS energy calculation over an arbitrary configurable window.
- **`PEAK_DETECTOR`**: Measures peak instantaneous transients with zero attack delay.
- **`FREQ_EST`**: High-precision zero-crossing frequency estimator with hysteresis to eliminate false triggers caused by harmonic distortion.
