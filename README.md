<div align="center">

<img src="resources/icons/app_icon.svg" alt="" width="120">

# LogicElements IDE

**Draw the logic. Press F7. Send it to the board.**

A visual editor for control logic on microcontrollers, from motor interlocks to protective relays.

[Guided tour](docs/GUIDED_TOUR.md) &nbsp;·&nbsp; [Get started](#get-started) &nbsp;·&nbsp; [Guide (PDF)](docs/guide/LogicElements-IDE-Guide.pdf) &nbsp;·&nbsp; [All documentation](docs/README.md) &nbsp;·&nbsp; [Element reference](docs/ELEMENTS.md)

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/window-dark.png">
  <img src="docs/images/window-light.png" alt="The LogicElements IDE window with a line protection circuit. A distance relay is selected, and its reach is drawn in the inspector.">
</picture>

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

The editor completes names, shows the arguments of a function, and compiles as you type. Press **Shift+Alt+F** to tidy the code. See [The HDL editor](docs/HDL_EDITOR.md).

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

Then choose **File > Open Project**, open `examples/Line_Terminal_Protection.lep`, and follow the [guided tour](docs/GUIDED_TOUR.md).

If the build can't find Qt or the compiler, see [Build and test](docs/BUILD_AND_TEST.md).

## Learn more

| If you want to | Read |
| --- | --- |
| Learn the whole program, one subject per page | [LogicElements IDE guide (PDF)](docs/guide/LogicElements-IDE-Guide.pdf) |
| Find your way around in ten minutes | [Guided tour](docs/GUIDED_TOUR.md) |
| Build five circuits, step by step | [User manual](docs/USER_MANUAL.md) |
| Write code in a block | [The HDL editor](docs/HDL_EDITOR.md) and [the language](docs/HDL_BLOCK_GUIDE.md) |
| Set up filters and relays | [DSP and protection](docs/DSP_AND_PROTECTION_GUIDE.md) |
| Bring the runtime to your own board | [Platform guide](docs/PLATFORM_GUIDE.md) |
| Build, test, or change the program | [Build and test](docs/BUILD_AND_TEST.md) |

> [!IMPORTANT]
> The protection elements aren't certified, and haven't been compared with a commercial relay. Before a circuit controls or protects real equipment, test it on the bench, and keep an independent protection in place.

## License

LogicElements IDE is under the [GNU General Public License v3.0](LICENSE). Copyright 2026 TannerHollis.
