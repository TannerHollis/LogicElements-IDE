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
3. **Inspector.** The settings of what you selected. Two more tabs hold the board and the variables. {p:inspector}
4. **System Log.** What the IDE did and what went wrong. Behind it are the disassembly and the command line of the board. {p:compile}
5. **Layer.** Switches the sheet to a view for choosing what to record. {p:overlay}
6. **Target.** The serial port. The other board controls are to its right. If you can't see them, widen the window. {p:connect}

# Your first circuit {#first figure}

One button starts a conveyor two seconds later. Another button stops it.

1. Choose **File > New Project**.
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

The IDE opens your last project when it starts. To start empty, clear **Automatically reload last active project on startup** in **File > Options > General & Storage**.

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

Backups, modules of your own, profiles, and settings are kept in one folder. **Open User Data Folder in Explorer** on the **General & Storage** page shows it.

```
configs/       board profiles
modules/       My Modules
autosaves/     backups
settings.ini   options
```
