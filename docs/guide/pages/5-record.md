# Choosing what to record {#overlay figure}

The *event recorder* runs on the board. It keeps a short stretch of values around a trigger, one sample per scan if you like. The *sequence of events* (SER), also on the board, is a list of the moments at which signals switched. For both, you mark the signals on the sheet.

1. Set **Layer** in the toolbar to **SER Overlay** or to one of the **Event Recorder** levels.
2. Click the elements to record. Those that can't be recorded are dimmed.
3. Set **Layer** back to **Normal View**.

You can't edit the circuit while a layer is on. If [[Delete]] does nothing, look at **Layer** first.

A right-click in the normal view does it too: **SER: Monitored Channel** and **Event Recorder: Monitored Channel**.

===

![START is recorded when it switches on. CONVEYOR is recorded both ways.](overlay-ser.png)

| Layer | Click | What each click does |
|---|---|---|
| SER | Digital inputs and outputs, Boolean registers | Rising, falling, both, off |
| Event recorder | Registers | On, off |

The event recorder has three levels. Each has its own signals, up to 16, its own speed, and its own length, so that one can catch a fast fault and another the slow minutes around it.

To record a pin, wire it to a register and mark that.

# Setting up the recorder {#recorder figure}

**Project Settings > Event Recorder & SER** sets, for each level that is enabled:

- **Decimation**: record every scan, every second scan, and so on.
- **Capacity**: how many samples one record holds.
- **Pre-Trigger**: how many of them come from before the trigger.

At 960 scans a second, 32 samples cover 33 ms. With a decimation of 4, four times that.

A record needs something to start it. Place an **Event Recorder Trigger** and wire a Boolean signal to it, for instance the trip of a relay. It starts all levels, unless you give it one of them. Its **ACTIVE** pin does not work yet, and a wire on it stops the circuit from compiling.

Then compile and upload. From there on the board records by itself, whether the IDE is connected or not.

**Memory Budget** shows whether all of it fits the board. Records are kept in RAM, so they are gone when the board loses power, restarts, or gets a new program.

To leave the recorder out of the program, clear **Enable Event Recorder**. Your marks stay.

===

![Level 1 records three signals when TRIP switches on. A third of each record comes from before that.](settings-recorder.png)

# The sequence of events {#ser figure}

The board compares the marked signals after every scan and notes each change with the time of that scan. [[Ctrl+Shift+S]] opens the list. While a board is connected, the window asks it for new changes. You can filter them by name, by direction, or by kind of signal, and export the list to a file.

## How exact are the times?

As exact as the scan. At 960 scans a second, a pulse of 2 ms shows up, and so does which of two relays tripped first. Changes in the same scan have the same time. **Delta** is the time since the change before, by the clock of the board. The time of day is worked out from the clock of your computer, so it can be off by some milliseconds.

## What the board keeps

The newest 64 changes, or as many as you set in **Project Settings > Event Recorder & SER**, whether the IDE is connected or not. If newer changes replaced some before the IDE read them, the line at the bottom says how many. The list is kept in RAM, so it is gone when the board loses power, restarts, or gets a new program.

**Clear Events** empties the window. **Clear Board** removes from the board what the IDE has read.

===

![A motor trips. The current swings around the limit, so TRIP switches a few times within milliseconds.](ser-viewer.png)

Up to 64 signals can be marked. As with records, names come from your project, if it compiles to the program on the board.

> If the program has no marked signals, or the firmware is too old to keep a list, the window compares the state of the board at each poll instead. Those times are from your computer, and it misses what goes on and off between two polls. The line at the bottom tells you.

# The waveform viewer {#waveforms figure}

[[Ctrl+Shift+E]] opens it. While a board is connected, the viewer asks it for new records and downloads them. The line at the bottom says what each level is doing.

Samples are taken by the board in step with its scans, and timed by its clock. The time of day in the list is worked out from the clock of your computer.

## After a record

A level stops when its record is full, and the board keeps that record. Click **Arm Again** to make the level wait for the next trigger. That discards the record on the board, so it is possible only after the IDE has read it. With **Arm automatically**, the IDE does it for you.

===

![A motor that draws too much. The red line is the moment of the trigger.](event-viewer.png)

## Names

The board knows registers, not names. The IDE takes the names from your project, if it compiles to the same recorder as the program on the board. If not, the signals are called by their registers, such as `%M3`, and the tab says so. Open the project that you uploaded.

## Trying it without a board

**Simulate Trigger** adds a record with made-up values, so that you can try out the graphs. It is marked as simulated in the list, in its tab, and in the files you save. Drag a signal onto a graph, or click **+ Add Graph Display** for another one.

**Export Session** saves the list with its graphs.
