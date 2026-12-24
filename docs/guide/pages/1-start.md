# From a sheet to a board {#path}

LogicElements IDE is a drawing program for control logic. You place elements on a sheet and connect them with wires. The IDE turns the drawing into a small program, and a microcontroller runs that program over and over: it reads the inputs, works through the logic, and sets the outputs. One pass is called a *scan*.

You can draw, compile, and simulate without a board. You need one only to upload.

This guide is about the editor. The compiler, the runtime on the board, and the HDL language belong to the LogicElements library, which has [a guide of its own](https://github.com/TannerHollis/LogicElements/blob/main/docs/guide/LogicElements-Guide.pdf).

If LogicElements IDE is new to you, start with pages {p:window} to {p:files}. After that, go to the page you need. A small square with a number, like {p:wires}, is the number of a page. Click it to go there.

===

@flow

| You have | You want | Page |
|---|---|---|
| Nothing yet | A circuit that compiles | {p:first} |
| A large sheet | Parts that you can reuse | {p:module} |
| Logic that is awkward to draw | A block of code | {p:hdl} |
| A circuit | To know if it fits the board | {p:fit} |
| A board on a cable | Your circuit running on it | {p:connect} |
| A running board | A list of what switched, and when | {p:ser} |

# The window {#window wide}

@window

===

1. **Catalog.** Every element that you can place. Type to search, then drag one out. {p:catalog}
2. **Sheet.** The drawing. Each tab is a page of the same project, and **+** adds one. {p:pages}
3. **Inspector.** The settings of what you selected. More tabs hold the board, the variables, and the history. {p:inspector}
4. **System Log.** What the IDE did and what went wrong. Behind it are the disassembly and the command line of the board. {p:compile}
5. **Layer.** Switches the sheet to a view for choosing what to record. {p:overlay}
6. **Target.** The serial port. The other board controls are to its right. If you can't see them, widen the window. {p:connect}

# A new project {#new figure}

**File > New Project** ([[Ctrl+N]]) asks five questions. The IDE also asks them when it starts without a project to open.

1. **Board.** The one the project will run on. It decides the pins, the memory, and the elements. Pick it from the list, or load the `.leconfig` file that came with the board. {p:board}
2. **Project.** A name, what it is for, who made it, and for whom. The name becomes the file name.
3. **Timing.** As often as the board can, in step with the mains (50 or 60 Hz times the samples per cycle), or at a fixed rate. {p:fit}
4. **Start.** An empty sheet, an example, or a copy of another project.
5. **Summary.** **Create** saves the project in its folder.

A new project starts clean: no program, no timing, nothing measured on the old board. Cancel keeps an empty project with the last board.

===

![Step 1: the details are those of the board that you select.](new-project-board.png){h=3.9}

![Step 3: 50 Hz with 16 samples is a scan every 1.25 ms.](new-project-timing.png){crop=58 h=2.1}

# Your first circuit {#first figure}

One button starts a conveyor two seconds later. Another button stops it.

1. Choose **File > New Project**. {p:new}
2. In the catalog, search for **Digital Input** and drag it onto the sheet. Do it twice.
3. Add a **Latch**, an **On-Delay Timer (TON)**, and a **Digital Output**.
4. Select the first input. In the inspector, set **Input** to input 4 and name it `START`. Make the other one input 5, `STOP`. Set the output to output 4, `CONVEYOR`.
5. Select the timer and set its preset to 2000 ms.
6. Connect the pins as shown: click a pin, then click the pin it goes to.
7. Press [[F7]].

`START` sets the latch and `STOP` resets it, so nobody has to hold a button down. The timer passes the signal on after it has been true for two seconds.

===

![The finished sheet.](first-circuit.png)

```
Compilation SUCCEEDED (-O2): 3 instructions, 234 bytes (.lebin),
CRC32: 0x23DED109 | Timing: 4 abstract cycles, est. scan 3.6 µs
```

*What F7 writes to the log.*

## Why three instructions

Five elements became three instructions. The inputs and the output need none of their own: the latch reads the two inputs directly. Page {p:compile} explains the rest of the line.

Save with [[Ctrl+S]]. Pages {p:module} and {p:live} use this circuit again.

# Files and backups {#files}

A project is one `.lep` file. It holds all pages, modules, and variables, the board profile, and the settings. It is JSON text, so it works in version control, and you can send it to somebody who doesn't have your modules or profiles.

The IDE opens your last project when it starts. To be asked for a new one instead, clear **Automatically reload last active project on startup** in **File > Options > General & Storage**.

## Backups

The IDE writes a backup every five minutes while the project has something in it, and keeps the latest 100. Your own file isn't touched.

To go back to one:

1. Open **File > Options > Autosave** and click **Open Autosaves Folder**.
2. Note the name of the backup. It ends with the date and time.
3. Open it with **File > Open Project**.
4. Choose **File > Save As** to put it back under a name of your own.

===

| File | What it holds |
|---|---|
| `.lep` | A project |
| `.leproj` | A backup of a project, with the same contents |
| `.leconfig` | A board profile: pins, limits, and custom elements |
| `.module.json` | One module |
| `.lebin` | A compiled program |
| `.h` | A compiled program as a C array |
| `.leser` | A saved list of events |
| `.leevr` | Saved waveforms |

## The user data folder

Backups, modules of your own, profiles, and settings are kept in one folder. **Open User Data Folder** on the **General & Storage** page shows it.

```
configs/       board profiles
modules/       My Modules
autosaves/     backups
settings.ini   options
```

# The history of a project {#history figure}

The **History** tab beside the inspector lists what was done, when, and by whom, newest first. It is saved in the project file, so whoever gets the file can read it, and [[Ctrl+Z]] works there too.

- **Click a step** to go there. What is after it is undone, in gray, and stays until you change something.
- **A save** has a disk in front of it. Saves always stay. Double-click one to go back to it.
- **Write a note** for the selected save, such as "As commissioned".
- **Compare** lists what changed between two lines. Select the second with [[Ctrl]]. With one, it compares with the project as it is now. {p:compare}

## Your name

Enter it in **File > Options > General & Storage**. Until then, the IDE takes the author of the last project that you made with the wizard, or leaves the author empty.

## Without the past

**File > Save Without History** writes a copy that doesn't tell what was done before, such as for a customer. Your own project stays as it is.

===

![Two saves, selected to compare them. The last step is undone](history.png)

# Comparing two projects {#compare figure}

**File > Compare With** lists what differs between the open project and another file. Neither project changes.

1. Open one project. Unsaved changes count too.
2. Choose **File > Compare With** and pick the other file.
3. Click a line to jump to the element.
4. After a change, click **Compare Again**.

The list has what affects the relay. Check **Names, notes, and positions too** for the rest.

## Which element is which

Elements belong together by their id, as in a copy of a project, or else by name, address, and wires. To correct that:

- **Separate**: the two elements of a line aren't the same.
- **Pair**: two are. Select one from each project, the second with [[Ctrl]].

## To keep it

**Export** saves the list as a PDF report, or as a CSV table for Excel.

===

![The feeder relay beside a changed copy. The line of `_51P1P` is open](compare.png)

| A difference in | Is shown |
|---|---|
| A variable | Once. Open the line for the settings that use it |
| A module | Once, under its name |
| A code block | With the lines that differ |

# An example: a feeder relay {#feeder figure}

`Feeder_Relay.lep`, in the `examples` folder, protects a 12.47 kV distribution feeder and recloses it. It is made to be changed: nearly every number in it is a variable. {p:variables}

1. Choose **File > Open Project** and pick the file. **New Project** would give it another board and scan rate.
2. Choose **File > Save As** to work on a copy.
3. Read the first sheet, **Read Me**.
4. Open the **Variables** tab and change what your site needs.
5. Press [[F7]].

| To change | Search for | Example |
|---|---|---|
| The site | `Site:` | `CT_PRI` = 1200. All pickups follow |
| What is on | `Switch:` | `E79` = 0 for no reclosing |
| One setting | its sheet | `_79OI2` = 15 |
| A curve | `curve` | `_51P1C` = 3 for U3 |

An element that is off also leaves the program, which makes it smaller.

> The relay was tested in simulation only. It isn't certified, so don't use it to protect real equipment. It isn't affiliated with any maker of relays.

===

![The variables of the sheet Reclosing. They exist only there, and SECOND comes from the project.](feeder-variables.png)

![Inside the module I: Phasor 3P and Symmetrical Components from the library. Ref is phase A of the voltage, so the phasors stand still at any frequency.](feeder-phasors.png)

# A second example: a transformer relay {#transformer figure}

`Transformer_Relay.lep` protects a 20 MVA, 69/12.47 kV transformer and the LT bus it feeds: two HT breakers, an LT breaker with a bypass switch, a bus tie, a capacitor bank and four feeders. It uses 31 analog inputs, so it is set up for the board **Generic-Relay-32AI**.

- **87T**: transformer differential with harmonic restraint, and a check for faults outside the zone.
- **87B**: bus differential, with an alarm for a broken wire.
- **Backups**: overcurrent on both sides and on the tie, 51G, restricted earth fault 87N, 24, 27, 59, 81, reverse power 32, the contacts 63, 26 and 49, and breaker failure 50BF.
- **Bypass**: while the LT breaker is bypassed, the relay treats transformer and bus as one zone.

Open it, and read its **Read Me** sheet, as with the feeder relay. Switches such as `E87B`, and the settings of 24, 27, 59, 81 and 32 (0 off, 1 alarm, 2 trip), are in the **Variables** tab.

The timing model estimates 317 µs per scan, of the 1042 µs that 960 scans a second allow. That includes the margin of 50 %. A Cortex-M7 at about 200 MHz is enough.

> Like the feeder relay, it was tested in simulation only, and isn't certified.

===

![One phase of the transformer differential: the per-unit currents of all nine breakers, the harmonics of the operate current, and the check for a fault outside.](transformer-differential.png)
