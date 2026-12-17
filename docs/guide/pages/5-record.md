# Choosing what to record {#overlay figure}

Studio has settings for two records. The *sequence of events* (SER) is a list of signals that switched. The *event recorder* keeps a short stretch of values around a trigger. For both, you mark the signals on the sheet.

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

The event recorder has three levels. Each has its own signals, its own speed, and its own length, so that one can catch a fast fault and another the slow minutes around it.

# Setting up the recorder {#recorder figure}

**Project Settings > Event Recorder & SER** sets, for each level:

- **Decimation**: record every scan, every second scan, and so on.
- **Capacity**: how many samples one record holds.
- **Pre-Trigger**: how many of them come from before the trigger.

At 960 scans a second, 32 samples cover 33 ms. With a decimation of 4, four times that.

A record needs something to start it. Place an **Event Recorder Trigger** and wire a Boolean signal to it, for instance the trip of a relay.

**NVRAM Budget** shows whether all of it fits the memory of the board.

> These settings are saved in the project, but the board doesn't record by them yet. The compiler leaves out the signals and the trigger, and the supplied board ports don't run the recorder.

===

![The settings of the recorder. This circuit has no trigger yet, and the page says so.](settings-recorder.png)

# The sequence of events {#ser figure}

[[Ctrl+Shift+S]] opens the list. It adds a line when a digital input, a digital output, or a Boolean register changes while the board is connected. You can filter by name, by direction, or by kind of signal, and export the list to a file.

## How exact are the times?

The window asks the board for its state every 500 ms, or less often if you choose so, and the times are those of your computer. Two changes between two requests get the same time, and something that goes on and off again in between is missed.

That is good enough to see what an operator did. It isn't good enough to find out which of two relays tripped first.

> The window lists every signal that changes, not only those that you marked on the sheet. It doesn't read a list from the board.

===

![The viewer, with example data.](ser-viewer.png)

# The waveform viewer {#waveforms figure}

[[Ctrl+Shift+E]] opens it. While a board is connected, it watches the signal that is wired to your **Event Recorder Trigger**, and lists the time when it changed. The line at the bottom says what it watches.

It can watch digital inputs, digital outputs, and Boolean registers that have an address. It notes one trigger, then waits until you click **Arm Capture**.

> Studio can't read waveforms from a board yet. A trigger is listed with its time, by the clock of your computer, and *no waveform*.

**Simulate Trigger** adds a record with made-up values, so that you can try out the graphs. It is marked as simulated in the list, in its tab, and in the files you save. Drag a signal onto a graph, or click **+ Add Graph Display** for another one.

**Export Session** saves the list with its graphs.

===

![A simulated record. The red line is the moment of the trigger.](event-viewer.png)
