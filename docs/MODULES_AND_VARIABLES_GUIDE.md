# Hierarchical Modules, Subsheets & Variables Guide

This guide covers the architecture, creation, parameterization, and lifecycle of **Hierarchical Modules** and **Dynamic Variables** in **LogicElements IDE**.

---

# Table of Contents

1. [Why Modular Architecture Matters](#1-why-modular-architecture-matters)
2. [Global vs. Scoped Variables](#2-global-vs-scoped-variables)
3. [Creating Reusable Modules](#3-creating-reusable-modules)
4. [Port Configurations & Multi-Type Signal Routing](#4-port-configurations--multi-type-signal-routing)
5. [The Module Editor Window & Tab Lifecycle](#5-the-module-editor-window--tab-lifecycle)
6. [Module Library, Export & Sharing](#6-module-library-export--sharing)
7. [Compilation & Inlining Architecture](#7-compilation--inlining-architecture)

---

# 1. Why Modular Architecture Matters

In large industrial control and protection projects, schematics can quickly span hundreds of logic gates, analog scaling blocks, timers, and mathematical functions. Storing entire circuits on a single flat canvas leads to "spaghetti schematics" that are difficult to debug, maintain, and verify.

LogicElements IDE provides a dual modularization paradigm:
1. **Multi-Sheet Schematics**: Break a flat project into logical functional sheets (e.g., *Power Supply Supervision*, *Conveyor Belt Control*, *Emergency Shutdown*), linked seamlessly across sheets using **Tag Transmitters and Receivers** (`TagNode`).
2. **Hierarchical Modules (`ModuleNode`)**: True black-box modularization. Encapsulate a complete subcircuit into an instantiable block with custom input and output pins, internal scoped variables, and parameter override capabilities.

---

# 2. Global vs. Scoped Variables

LogicElements IDE includes a comprehensive **Variable Management System** accessible via the **Variables Panel** (`Alt + V`).

### Global Variables

- **Scope**: Project-wide. Accessible by all canvas sheets and top-level elements.
- **Use Cases**: System clock rates (`SAMPLE_RATE_HZ = 1000`), plant-wide emergency thresholds (`E_STOP_TIMEOUT_MS = 250`), or global calibration coefficients (`VOLTAGE_PT_RATIO = 120.0`).
- **Storage**: Defined in the project root file (`.lep`).

### Scoped Module Variables

- **Scope**: Local to a specific Module Definition.
- **Use Cases**: Internal filter gains, tuning coefficients, timer presets, or state variables that must remain isolated to prevent naming conflicts when multiple instances of the same module are placed on the canvas.
- **Parameterization**: Module variables can be designated as **Public Parameters**. When placing a module on the canvas, each instance can override these parameters independently (e.g., Module Instance A with `Cutoff = 50.0 Hz` and Module Instance B with `Cutoff = 250.0 Hz`).

### Variable Data Types

Variables support three primitive data types:
1. **`Bool`**: True / False binary states.
2. **`Integer`**: Signed 32-bit integer values with optional minimum and maximum bounds.
3. **`Float`**: 32-bit floating-point values with optional unit tags (e.g., `A`, `V`, `Hz`, `ms`, `pu`).

---

# 3. Creating Reusable Modules

There are two primary workflows for creating a module:

### Workflow A: Create from Selected Canvas Nodes (Fastest)

1. On your current canvas, highlight the group of nodes you wish to encapsulate.
2. Right-click and choose **Create Module from Selection...**.
3. In the creation dialog:
   - Enter a **Module Name** (e.g., `DualChannelInterlock`).
   - Enter a **Description** and **Category** for palette sorting.
   - The dialog automatically detects all external wires entering or leaving the selection and suggests `PortInput` and `PortOutput` pins.
4. Click **Create Module**.
5. The selected canvas nodes are extracted into a new module definition, and replaced on your canvas with a compact `ModuleNode` with matching pins.

### Workflow B: Create from Scratch via Module Definition Dialog

1. Open the **Modules** menu and select **New Module Definition...**.
2. Specify the module name, category, and default icon color.
3. A blank module editor opens in a dedicated tab.
4. Place `PortInput` and `PortOutput` nodes to define external connections.
5. Place and wire your internal logic gates, timers, and DSP blocks.
6. Save the module. It is immediately registered in your **Palette Dock** under **User Modules**.

---

# 4. Port Configurations & Multi-Type Signal Routing

Modules interface with the outside schematic via **Port Nodes**:

### `PortInputNode`
- Represents an incoming signal terminal on the left edge of the parent `ModuleNode`.
- Configurable **Port Name** and **Data Type** (`Bool`, `Integer`, `Float`, `Complex Phasor`).
- Includes a **Default Value** used if the pin is left unconnected on the parent schematic.

### `PortOutputNode`
- Represents an outgoing signal terminal on the right edge of the parent `ModuleNode`.
- Configurable **Port Name** and **Data Type**.

Pins automatically arrange themselves alphabetically or in user-defined order on the parent `ModuleNode` with clear terminal labels and type-matched connection colors.

---

# 5. The Module Editor Window & Tab Lifecycle

Double-clicking any `ModuleNode` opens the **Module Editor**:
- **Independent Canvas Workspace**: Features full zoom, pan, grid styling, and wiring tools identical to the main schematic.
- **Dynamic Port Synchronization**: Adding, deleting, or renaming a port node inside the editor immediately updates all parent instances across all sheets in your project in real time.
- **Nested Hierarchies**: Modules can themselves contain child modules, enabling deep hierarchical nesting.
- **Handing Values On**: Bind a parameter of a child module to a parameter of the module around it, and each instance hands its own value on.

---

# 6. Module Library, Export & Sharing

### Project-Embedded vs. Global User Modules

- **Project-Embedded Modules**: Stored directly inside your project file (`.lep`). Self-contained—when you email or commit the `.lep` file to Git, all submodules travel with the project.
- **Global User Modules**: Saved to your local user data directory (`%APPDATA%\LogicElements-IDE\modules` on Windows, `~/.local/share/LogicElements-IDE/modules` on Linux). Automatically appear in your palette across all projects.

### Exporting & Importing

- **Export**: Right-click a module in the catalog and select **Save Module to 'My Modules'**. Under **My Modules**, right-click it and select **Export Module File...**.
- **Import**: Right-click **My Modules**, select **Open 'My Modules' Folder**, and copy the module file into it. Then select **Refresh 'My Modules'**.

---

# 7. Compilation & Inlining Architecture

When you click **Compile** (`F7`):
1. **Hierarchical Elaboration**: The compiler recursively expands each `ModuleNode`, creating unique instance-namespaced registers and nodes.
2. **Port Wire Splicing**: External nets connected to `PortInput` pins are directly spliced to internal consumer pins with zero instruction overhead.
3. **Parameter Substitution**: Overridden parameters are evaluated and baked directly into the lowered bytecode.
4. **Canonical Engine Optimization**: The canonical C++17 optimizer passes (`-O1`, `-O2`, `-Os`) run across the unified elaborated netlist, eliminating redundant buffers and coalescing registers seamlessly across module boundaries.
