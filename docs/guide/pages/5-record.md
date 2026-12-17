# Choosing what to record {#overlay figure}

The *event recorder* runs on the board. It keeps a short stretch of values around a trigger, one sample per scan if you like. The *sequence of events* (SER) is a list of signals that switched. For both, you mark the signals on the sheet.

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

[[Ctrl+Shift+S]] opens the list. It adds a line when a digital input, a digital output, or a Boolean register changes while the board is connected. You can filter by name, by direction, or by kind of signal, and export the list to a file.

## How exact are the times?

The window asks the board for its state every 500 ms, or less often if you choose so, and the times are those of your computer. Two changes between two requests get the same time, and something that goes on and off again in between is missed.

That is good enough to see what an operator did. It isn't good enough to find out which of two relays tripped first.

> The window lists every signal that changes, not only those that you marked on the sheet. It doesn't read a list from the board.

===

![The viewer, with example data.](ser-viewer.png)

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
