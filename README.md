<div align="center">

<img src="resources/icons/app_icon.svg" alt="" width="120">

# LogicElements IDE

**Draw the logic. Press F7. Send it to the board.**

A visual editor for control logic on microcontrollers, from motor interlocks to protective relays.

**[Read the guide](https://tannerhollis.github.io/LogicElements-IDE/)** &nbsp;·&nbsp; [PDF](docs/guide/LogicElements-IDE-Guide.pdf) &nbsp;·&nbsp; [Get started](#get-started)

<br>

<a href="https://tannerhollis.github.io/LogicElements-IDE/">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/window-dark.png">
  <img src="docs/images/window-light.png" alt="The LogicElements IDE window with a line protection circuit. A distance relay is selected, and its reach is drawn in the inspector.">
</picture>
</a>

</div>

## The drawing is the program

Place gates, timers, filters, and relays on a sheet, and connect them. The compiler turns the sheet into a small program that the board runs at a fixed rate. To change the logic, upload a new program. The firmware stays as it is.

## Tune what you can see

<table>
  <tr>
    <td width="50%" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/images/filter-designer-dark.png">
        <img src="docs/images/filter-designer-light.png" alt="The filter designer with the frequency response of a lowpass filter.">
      </picture>
      <br><b>Filters</b><br>
      Change the cutoff, and watch the response follow.
    </td>
    <td width="50%" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/images/element-reference-dark.png">
        <img src="docs/images/element-reference-light.png" alt="The element reference, open at the distance relay.">
      </picture>
      <br><b>Every element, explained</b><br>
      Press F1 for the pins, settings, and equations.
    </td>
  </tr>
</table>

## Write the parts that are easier to write

An HDL block holds code instead of wires. This one smooths a current, and trips when it stays high for five scans:

```c
// Low-pass filter with a trip that has to hold for five scans.
float smooth(float value, float last) {
    return last + 0.2 * (value - last);
}

reg float level;
reg int   over;

level = smooth(abs(current), level);
over = level > pickup ? min(over + 1, 5) : 0;

trip = over >= 5;
```

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/hdl-completion-dark.png">
  <img src="docs/images/hdl-completion-light.png" alt="The HDL block editor with a list of matching functions and a description of the selected one.">
</picture>

The editor completes names, shows the arguments of a function, and compiles as you type. Press **Shift+Alt+F** to tidy the code. [Writing a block in HDL](https://tannerhollis.github.io/LogicElements-IDE/hdl.html) explains how.

## Know that it fits before you upload

- **Check the budget.** Each board has a profile with its pins, memory, and features. The compiler stops if the circuit needs more.
- **Read the result.** The disassembly lists each instruction, with the names of your pins.
- **Watch it run.** When you're connected, the inputs, outputs, and Boolean registers that are on light up.

## Get started

LogicElements IDE runs on Windows and Linux. You need a C++17 compiler and Qt 6.9, and the [LogicElements](https://github.com/TannerHollis/LogicElements) compiler in a folder next to this one. [Build and test](docs/BUILD_AND_TEST.md) lists everything in detail.

**Windows**, in a developer PowerShell, after building LogicElements for Release:

```powershell
msbuild LogicElementsIDE.vcxproj -p:Configuration=Release -p:Platform=x64 -m
.\x64\Release\LogicElements-IDE.exe
```

**Linux**, which builds LogicElements along with it:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=~/Qt/6.9.0/gcc_64
cmake --build build
./build/LogicElements-IDE
```

Then choose **File > Open Project**, open `examples/Line_Terminal_Protection.lep`, and look around in [the window](https://tannerhollis.github.io/LogicElements-IDE/window.html). For a larger one, see [the feeder relay](https://tannerhollis.github.io/LogicElements-IDE/feeder.html). To draw a circuit of your own, follow [Your first circuit](https://tannerhollis.github.io/LogicElements-IDE/first.html).

If the build can't find Qt or the compiler, see [Build and test](docs/BUILD_AND_TEST.md).

## Learn more

**[The LogicElements IDE guide](https://tannerhollis.github.io/LogicElements-IDE/)** covers the whole program, one subject per page, and has a search. It's also a [PDF](docs/guide/LogicElements-IDE-Guide.pdf) for reading offline.

| If you want to | Read |
| --- | --- |
| Find your way around | [The window](https://tannerhollis.github.io/LogicElements-IDE/window.html) |
| Build a circuit, step by step | [Your first circuit](https://tannerhollis.github.io/LogicElements-IDE/first.html) |
| Reuse a part of a circuit | [Making a module](https://tannerhollis.github.io/LogicElements-IDE/module.html) |
| Write code in a block | [Writing a block in HDL](https://tannerhollis.github.io/LogicElements-IDE/hdl.html) and [the language](https://tannerhollis.github.io/LogicElements/hdl-blocks.html) |
| Set up filters and relays | [Designing a filter](https://tannerhollis.github.io/LogicElements-IDE/filter.html) and [protection](https://tannerhollis.github.io/LogicElements/protection.html) |
| Look up an element or a key | [Every element](https://tannerhollis.github.io/LogicElements-IDE/elements.html) and [every key](https://tannerhollis.github.io/LogicElements-IDE/keys.html) |
| Put a circuit on a board | [Choosing a board](https://tannerhollis.github.io/LogicElements-IDE/board.html), [connecting](https://tannerhollis.github.io/LogicElements-IDE/connect.html), and [uploading](https://tannerhollis.github.io/LogicElements-IDE/upload.html) |
| Record signals and see the waveforms | [Setting up the recorder](https://tannerhollis.github.io/LogicElements-IDE/recorder.html) and [the waveform viewer](https://tannerhollis.github.io/LogicElements-IDE/waveforms.html) |
| Read, edit, and simulate projects from a script, or with an AI agent | [Scripts](https://tannerhollis.github.io/LogicElements-IDE/cli.html), [Testing with a script](https://tannerhollis.github.io/LogicElements-IDE/simulate.html), [AI agents](https://tannerhollis.github.io/LogicElements-IDE/agents.html) |
| Fix a problem | [When something goes wrong](https://tannerhollis.github.io/LogicElements-IDE/trouble.html) |
| Bring the runtime to your own board | [Port a board](https://tannerhollis.github.io/LogicElements/port-a-board.html) |
| Build, test, or change the program | [Build and test](docs/BUILD_AND_TEST.md) |

> [!IMPORTANT]
> The protection elements aren't certified, and haven't been compared with a commercial relay. Before a circuit controls or protects real equipment, test it on the bench, and keep an independent protection in place.

## License

LogicElements IDE is under the [GNU General Public License v3.0](LICENSE). Copyright 2026 TannerHollis.
