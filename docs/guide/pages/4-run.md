# Choosing a board {#board figure}

A *board profile* tells the IDE what the hardware has: its pins, memory, speed, and the features built into its firmware. Choose one before you get far, because the pins that you can pick depend on it.

A new project asks for the board first. {p:new} The project keeps a copy of the profile, so whoever opens it gets the right board.

To change it, choose **Microcontroller > Change Board**. It opens **Project Settings > Target Hardware**. Pick a built-in or saved profile, **Load Profile** for a `.leconfig` file, or **Read from Board** for the one on the cable. {p:connect}

For a relay with many currents, `Generic-Relay-32AI` has 32 analog inputs. It is for designing and simulating: there is no firmware for it.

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

**Kept Values** is what the board keeps through a restart: **Retentive** registers, then the list of changes, then records, as far as there is room. Retentive registers that don't fit stop the compile; the others only give a warning.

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

To see the logic respond, upload it to a board on your desk, or simulate it with inputs of your own. {p:simulate}

===

```
 LOGICELEMENTS SIMULATOR RUNNER
Running for:      50 scan cycles
[Cycle    0 |     0 ms] %DIN[0]=0, %DIN[1]=0  ==>  %DOUT[0]=0, %DOUT[1]=0
…
Simulation completed successfully.
```

*The output, shortened.*

> The simulation is done by `le` (`le.exe` on Windows), the command line tool of LogicElements. The IDE looks for it next to its own program, then in a `LogicElements` folder beside this repository, then on the `PATH`. If the log says that it wasn't found, copy it next to the program.

# Connecting a board {#connect}

Everything about the board on the cable is in one window, **Connect & Upload**. Open it with [[Ctrl+B]] or the board button in the toolbar, which names the board on the cable, with ⚠ if it isn't the project's.

1. Plug in the board.
2. Choose its port. If it isn't there, click the refresh button beside the list.
3. Click **Connect**. The connection runs at 115,200 baud.

The button says **Cancel** until the board answers with its name, limits, and slots. If nothing answers within five seconds, the IDE closes the port.

Then the window compares the board with the project's and with the last compile:

- **Green**: the project's board.
- **Amber**: maybe another board. Upload asks first.
- **Red**: the program needs more than the board has. Upload is blocked.

Connecting doesn't change the project. A banner offers the board: **Use in Project** reviews the change {p:board}, and **Save to Configs** keeps it for other projects.

> Only one program can use a serial port. Close other terminals first.

===

![Connect & Upload with a board that isn't the project's. The program is too big for its slots, so Upload is blocked.](connect-upload.png){h=3.7}

| In the window | What it does | Needs a board |
|---|---|---|
| **Connect** | Opens and closes the port | |
| **Read Board Again** | Asks the board what it is, and which slot runs | Yes |
| **Slot**, **Upload** | Where to upload, and the upload. {p:upload} | Yes |
| **Start Slot** | Runs the program in that slot | Yes |
| **Run**, **Stop**, **Reset** | Controls the program that runs | Yes |

# Uploading {#upload}

**Upload** ([[F5]]) compiles the circuit and checks it against the board on the cable. A program that needs pins, memory, or features that this board lacks isn't sent. If the board only looks like another one, by its name or its custom elements, the IDE says so, and **Cancel** is the default.

## Slots

The board keeps several programs, one in each slot, and runs one of them. The IDE never sends a program to that slot: in the **Slot** list it is marked **(Running)**. **Auto (Safe Slot)** picks another.

The program arrives in a hidden slot first. Only when all of it is there, with the right checksum, does the board copy it into your slot. A broken transfer changes nothing.

| Choose | What happens |
|---|---|
| **Store Only** | The board keeps running the old program |
| **Store and Run** | The board switches to the new one at once |

To start a stored program later, choose its slot and click **Start Slot**. A board with one slot offers **Replace and Run**: it stops the old program once the new one has arrived.

===

@slots

> When a circuit stops, each output takes the **Safe State** or **Safe Value** from its inspector: off or 0, unless you changed it. Older firmware ignores this, and leaves the outputs as they are. The IDE warns you about it in the console. A safe state doesn't help when the power fails or the board hangs. When a circuit starts, the outputs change at once. Before you choose **Store and Run**, switch slots, or press **Run**, stop, or reset, make sure that nothing connected to the board can do harm.

## Testing an output

To see whether a relay picks up, select its digital output and click **Pulse (1s)** in the inspector. After you confirm, the output is on for one second, whatever the running program says and past every interlock in it. Then the program has it back. A stopped program refuses the pulse. With older firmware, the program overwrites the pulse at once.

# Watching it run {#live figure}

Turn on **Live Telemetry**. The IDE asks the board for its state ten times a second, and colors what is on.

It covers digital inputs, digital outputs, and Boolean registers, on the page that you're looking at. Numbers aren't shown. A pulse shorter than a tenth of a second can fall between two requests and never light up.

To see inside the logic, put a **Bool Register** on the wire that interests you, then compile and upload again.

## The command line of the board

**Interactive Microcontroller CLI**, next to the log, is a terminal for the shell in the firmware. Type a command and press [[Enter]]. Which commands there are depends on the firmware.

===

![START is pressed and the latch is set. The timer is still counting, so the conveyor is off.](telemetry.png)

*Drawn with example values, in the colors of {theme}.*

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

# Scripts {#cli}

`LogicElements-CLI`, next to the program, reads and edits a project without opening a window. It can't reach a board. An AI agent can use it too. {p:agents}

```
LogicElements-CLI summary Feeder.lep
LogicElements-CLI elements Feeder.lep --type TON
```

| Command | What it does |
|---|---|
| `summary` | Sheets, modules, the board, and the latest history |
| `elements` | Elements with their settings and wires |
| `variables` | Values, and which settings use them |
| `pins` | The inputs and outputs in use |
| `types` | What an element does, and its pins and settings |
| `compile` | Errors, warnings, and the memory it takes |
| `compare` | What differs from another project, or from an earlier state |
| `history` | Who did what, and when |
| `edit` | Adds, sets, wires, and removes: elements, variables, sheets, and modules |
| `undo` | Takes back your last edit |
| `simulate` | Runs it with inputs that you give. {p:simulate} |

`LogicElements-CLI elements --help` lists the options of a command. `--json` writes JSON for scripts. The exit code is 0 if it worked, 1 if it failed or the project doesn't compile, and 2 for a wrong option.

Long lists stop after a while and say how to go on. `compile --output Feeder.lebin` also writes the program to that file.

===

## Editing

`edit` takes a list of operations in a file. It does all of them, or none if one can't be done:

```
[
  {"do": "set_variable",
   "sheet": "Trip & Breaker Failure",
   "name": "RETRIP_MS", "value": "BFD_MS / 2"},
  {"do": "add", "type": "TON", "name": "62RT",
   "sheet": "Trip & Breaker Failure",
   "settings": {"preset_ms": "@RETRIP_MS"},
   "inputs": {"IN": "Does current flow?.failing"}}
]
```

```
LogicElements-CLI edit Feeder.lep
  --what "Add a retrip timer" --operations retrip.json
```

Type the command on one line.

- The answer lists what changed, and says whether the project compiles now.
- It is one step in the **History** tab, where you can go back. {p:history}
- `--try` shows the changes and saves nothing.
- `edit --help` lists all operations.

# Testing with a script {#simulate}

`simulate` runs a project on your computer in the same runtime as on the board. You say what happens at the inputs, and it shows what the outputs do and when. This is a fault on the feeder relay of the examples:

```
[
  {"set": {"%DIN0": true,
           "%AIN0": 1.65, "%AIN1": 1.65, "%AIN2": 1.65}},
  {"at_ms": 1000,
   "set": {"%AIN0": {"rms": 0.33, "offset": 1.65}}},
  {"when": "%DOUT0", "after_ms": 50,
   "set": {"%DIN0": false, "%AIN0": 1.65}}
]
```

```
LogicElements-CLI simulate Feeder_Relay.lep 2000 fault.json
  --watch %DOUT0,%DOUT2
```

Type the command on one line. 2000 is the time to simulate, in milliseconds.

- A step has a time, or `when`: each time that signal turns on. Here the breaker opens 50 ms after the trip.
- An input gets on or off, a number, or a wave, and keeps it until another step.

===

```
Ms        Signal  Value
0         %DIN0   yes
1032.622  %DOUT0  yes
1082.638  %DIN0   no
1182.67   %DOUT0  no
```

*The changes. Without the last step the breaker is stuck, and `%DOUT2`, the breaker failure trip, comes 200 ms after the first.*

- An analog input gets **what the board reads at its pin**, before the scaling of its element. This relay has 0 A at 1.65 V.
- `--watch` takes pins, tags, and outputs of elements, such as `62BF.Q`. `HT1/Peak to rms.a` is one inside the module `HT1`.
- Numbers come as rows of values, and with their smallest and largest. `--every_ms` sets the time between rows.
- `never_set` in the answer lists inputs that no step sets. They are off, or 0.

> The runtime is that of the board, but the rest isn't there: the converter with its noise, the debounce of inputs, the time that a scan takes, and the wiring. It doesn't replace the test on the real relay.

# AI agents {#agents}

With `mcp`, the same commands are tools for an AI agent that supports the Model Context Protocol. Most agents have a settings file for such servers, with entries like this one:

```
{
  "mcpServers": {
    "logicelements": {
      "command": "C:/LogicElements-IDE/LogicElements-CLI.exe",
      "args": ["mcp"]
    }
  }
}
```

Use the full path of the program on your computer. Then ask, for example: *Read C:/Relays/Feeder.lep. Which settings decide when 51A trips?* Or: *Add a retrip timer to the breaker failure logic, and simulate a stuck breaker.*

===

## Working together

- It works on files, so save the project first. The IDE notices when an agent has changed the open project, and offers to open the new version.
- **Check each edit before you use it.** An agent can be wrong. The **History** tab shows its edits under its name, and **Compare With...** what they changed.
- It can simulate its edits. Ask it which cases it tried.
- It can't upload, or switch an output. Do that yourself in the IDE.
- With `"args": ["mcp", "--read-only"]` it can't edit either.

> What the agent reads goes to whoever runs it. The notes and names in a project from somebody else are also text that it reads, and could try to mislead it.
