# Choosing a board {#board figure}

A *board profile* tells the IDE what the hardware has: its pins, memory, speed, and the features built into its firmware. Choose one before you get far, because the pins that you can pick depend on it.

A new project asks for the board first. {p:new} The project keeps a copy of the profile, so whoever opens it gets the right board.

To change it, choose **Microcontroller > Change Board**. It opens **Project Settings > Target Hardware**. Pick a built-in or saved profile, **Load Profile** for a `.leconfig` file, or **Read from Board** for the one on the cable. {p:connect}

Before anything changes, a box lists what the circuit uses that the new board lacks, such as pins or custom elements, and how the boards differ. **Keep** goes back. **Apply and Close** asks once more, then clears the compiled program and lists in the log what to fix.

===

![The example, made for an STM32H743, on the smaller F401: its program is too big for a slot there.](change-board.png){crop=68}

|  | STM32F401RE Nucleo | STM32F746 Discovery |
|---|---|---|
| Slots | 3 of 2,048 bytes | 2 of 16,384 bytes |
| Time per step | 600 ns | 150 ns |

# Project settings {#settings figure}

[[Ctrl+Alt+S]] opens them.

| Page | What's there |
|---|---|
| Project Metadata | Name, optimization, scan rate, signing |
| Target Hardware | The board. {p:board} |
| Digital Inputs, Digital Outputs, Analog Inputs, Analog Outputs | Names for the pins of the board. {p:addresses} |
| Dynamic Registers | The registers of the project |
| Global Variables | The variables of the project. {p:variables} |
| Aliases & Tags | Names and tags. {p:pages} |
| Custom Nodes | Elements of your own. {p:custom} |
| Event Recorder & SER | What to record. {p:recorder} |

The scan rate decides how often the circuit runs. Set one if you use filters, phasors, or anything else that counts samples. The example runs at 960 Hz, which is 16 samples per cycle at 60 Hz.

Leave the optimization level at `-O2`, the default, unless you want to compare the program with the drawing element by element. For that, use `-O0`.

===

![Project Metadata.](settings-metadata.png)

# Does it fit? {#fit}

The **Target Board** tab compares the circuit with the board: the size of the program in its slot, and the memory for registers, timers, and filters. The bar for memory turns yellow at 85%. A circuit that is over a limit doesn't compile, and the log names the limit.

Before the first compile the meters add up the elements on the sheets. After it, they show what the compile found, and the line above them says when. These numbers are saved with the project. When the circuit changes, the two groups get a `*` and keep the numbers of the last compile until you compile again. Moving elements around on a sheet doesn't count.

## Is it fast enough?

Below that is the time for one scan, worked out from the number of steps and the speed of the board. The estimate is multiplied by the **Safety Margin** from the project settings: 150% means that a scan counted as 100 µs is taken to be 150 µs.

With a fixed scan rate, the time must be shorter than the interval. To measure instead of estimate, connect the board and click **Read Live Timing**. The measurement is saved with the numbers of the compile, and the line under the times says which one you see.

===

![The example project: 277 µs of work in an interval of 1.04 ms.](target-board.png){h=6.2}

# Compiling {#compile figure}

[[F7]] compiles all pages into one program. The result is in **System Log**.

| In the log | Means |
|---|---|
| `-O2` | The optimization level |
| `15 instructions` | What the board runs in each scan |
| `2611 bytes` | The size of the program, settings included |
| `CRC32` | A checksum, to tell two programs apart |
| `est. scan` | The time per scan, safety margin included |
| `margin` | What is left of the interval |

If it fails, the log opens with the reasons. {p:trouble}

**Disassembly (.lebin)** lists what the circuit became. Rest the pointer on an address: every place that uses it lights up, and you see its name. That's a quick way to find out what reads a signal, and what writes it.

===

```
Compilation SUCCEEDED (-O2): 15 instructions, 2611 bytes (.lebin),
CRC32: 0xF23A7F94 | Timing: 308 abstract cycles, est. scan 277.2 µs
(Fixed 960 Hz, 1041.7 µs period, margin: 764.5 µs / 73.4%)
```

*The log of the example project.*

![The same program, instruction by instruction.](disassembly.png){zoom=76}

# Trying it without a board {#sim}

[[F6]] compiles the circuit and runs it on your computer for 50 scans. The output is in **System Log**, in the lines that begin with `[SIL Sim]`.

It answers one question: does the program load and run through without an error? All inputs stay off for the whole run. You can't press a button in it.

To see the logic respond, upload it to a board on your desk.

===

```
 LOGICELEMENTS SIMULATOR RUNNER
Running for:      50 scan cycles
[Cycle    0 |     0 ms] %I[0]=0, %I[1]=0  ==>  %Q[0]=0, %Q[1]=0
…
Simulation completed successfully.
```

*The output, shortened.*

> The simulation is done by `le` (`le.exe` on Windows), the command line tool of LogicElements. The IDE looks for it next to its own program, then in a `LogicElements` folder beside this repository, then on the `PATH`. If the log says that it wasn't found, copy it next to the program.

# Connecting a board {#connect}

1. Plug in the board.
2. In the toolbar, choose its port under **Target**. If it isn't there, click the refresh button beside the list.
3. Click **Connect**. The connection runs at 115,200 baud.

The button says **Cancel** until the board answers with its name, its limits, and its slots. Only then does the IDE call it connected. If nothing answers within five seconds, the IDE closes the port again and says so. An Arduino restarts when the port opens, which takes up to two seconds of that.

Then the IDE compares the board with the one in the project. The status bar shows what is on the cable if it isn't the project's board, and the log lists the differences, such as fewer inputs. Connecting doesn't change the project. A banner offers the board in case you want it:

- **Use in Project** opens **Target Hardware** with it, to review the change. {p:board}
- **Save to Configs** keeps the profile for other projects.

> Only one program can use a serial port. Close other terminals first.

===

| In the toolbar | What it does | Needs a board |
|---|---|---|
| **Target** | The serial port | |
| **Connect** | Opens and closes the port | |
| **Query Board** | Asks the board again what it is | Yes |
| **Compile** | Same as [[F7]] | |
| **Slot** | Where to upload. {p:upload} | Yes |
| **Upload** | Compiles and uploads | Yes |
| **Run**, stop, reset | Controls the circuit on the board | Yes |
| **Live Telemetry** | Shows signals on the sheet. {p:live} | Yes |
| **SER**, **Events** | Opens the viewers. {p:ser} {p:waveforms} | |

# Uploading {#upload}

**Upload** compiles the circuit and checks it against the board on the cable. A program that needs pins, memory, or features that this board lacks isn't sent. If the board only looks like another one, by its name or its custom elements, the IDE says so, and **Cancel** is the default.

## Slots

The board keeps several programs, one in each slot, and runs one of them. The IDE never sends a program to that slot: in the **Slot** list it is marked **(Running)**. **Auto (Safe Slot)** picks another.

The program arrives in a hidden slot first. Only when all of it is there, with the right checksum, does the board copy it into your slot. A broken transfer changes nothing.

| Choose | What happens |
|---|---|
| **Store Only** | The board keeps running the old program |
| **Store and Run** | The board switches to the new one at once |

To switch later, or back, click **Switch Slot** in the **Target Board** tab. A board with one slot offers **Replace and Run**: it stops the old program once the new one has arrived.

===

@slots

> When a circuit stops, each output takes the **Safe State** or **Safe Value** from its inspector: off or 0, unless you changed it. Older firmware ignores this, and leaves the outputs as they are. The IDE warns you about it in the console. A safe state doesn't help when the power fails or the board hangs. When a circuit starts, the outputs change at once. Before you choose **Store and Run**, switch slots, or press **Run**, stop, or reset, make sure that nothing connected to the board can do harm.

# Watching it run {#live figure}

Turn on **Live Telemetry**. The IDE asks the board for its state ten times a second, and colors what is on.

It covers digital inputs, digital outputs, and Boolean registers, on the page that you're looking at. Numbers aren't shown. A pulse shorter than a tenth of a second can fall between two requests and never light up.

To see inside the logic, put a **Bool Register** on the wire that interests you, then compile and upload again.

## The command line of the board

**Interactive Microcontroller CLI**, next to the log, is a terminal for the shell in the firmware. Type a command and press [[Enter]]. Which commands there are depends on the firmware.

===

![START is pressed and the latch is set. The timer is still counting, so the conveyor is off.](telemetry.png)

*Drawn with example values, in the colors of Studio Light.*

# Exporting {#export}

| File menu | Writes |
|---|---|
| **Export Circuit JSON** | The circuit as text, for the LogicElements compiler or a script |
| **Export C Embedded Header** | The program as a C array, for building it into firmware |
| **Export Disassembly Listing** | The instructions as text, for a review |

**Import Binary Program** goes the other way: it reads a `.lebin` file and shows what is in it. It can't turn the program back into a drawing, so keep the `.lep`.

===

## Signed programs

A board can be set up to accept only programs that carry the right signature. Signing is in **Project Settings > Project Metadata**, with a button that makes a pair of Ed25519 keys. The public key goes into the firmware. The secret key signs the program.

> Guard the secret key. Anyone who has it can sign programs for your boards.

## Several speeds

Multi-rate scanning, on the same page, lets slow logic run less often than fast logic. Two divisors say how much less: at a base rate of 960 Hz, a divisor of 48 gives 20 Hz, and 480 gives 2 Hz.
