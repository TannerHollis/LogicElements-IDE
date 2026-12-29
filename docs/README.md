# The LogicElements IDE guide

Start with the tour, and look up the rest when you need it. You can also read these pages in the program: choose **Help**, or press **F1**.

The program runs on Windows and Linux, and the pages are for both. Where a command starts with `python`, most Linux systems need `python3`.

## Start here

| Page | What it covers |
| --- | --- |
| [LogicElements IDE guide (PDF)](guide/LogicElements-IDE-Guide.pdf) | The whole program in 47 pages, one subject per page. [How it is made](guide/README.md) |
| [Guided tour](GUIDED_TOUR.md) | Open the example, change a relay, compile, and write a block |
| [User manual](USER_MANUAL.md) | How a scan works, five tutorials, and answers to common questions |
| [Keyboard shortcuts](SHORTCUTS.md) | All keys on one page |

## Design circuits

| Page | What it covers |
| --- | --- |
| [The HDL editor](HDL_EDITOR.md) | Completion, problems, formatting, and keys |
| [HDL language](HDL_BLOCK_GUIDE.md) | Wires, registers, types, operators, and examples |
| [Code block examples](CODE_BLOCK_GUIDE.md) | The same language, under its earlier name, with more examples |
| [Modules and variables](MODULES_AND_VARIABLES_GUIDE.md) | Reuse a circuit, and share settings between elements |
| [DSP and protection](DSP_AND_PROTECTION_GUIDE.md) | Filters, phasors, and relay elements |
| [Element reference](ELEMENTS.md) | Every element with its pins and settings |

## Work with boards

| Page | What it covers |
| --- | --- |
| [Board profiles and communication](COMMUNICATIONS_BOARD_PROFILES.md) | What a profile contains, and how the program talks to a board |
| [Platform guide](PLATFORM_GUIDE.md) | Port the runtime to your hardware |
| [Custom nodes](CUSTOM_NODES_GUIDE.md) | Add elements for the peripherals of a board |

These pages, and the compiler guide, come from the [LogicElements](https://github.com/TannerHollis/LogicElements) repository, which has the runtime and the compiler. When they change there, copy them here. The element reference has a section of its own at the end, on modules and variables.

## Understand and change the program

| Page | What it covers |
| --- | --- |
| [Build and test](BUILD_AND_TEST.md) | Requirements, tests, and the screenshots in these pages |
| [Releasing](RELEASING.md) | The version, the tag, and what is in a release |
| [Licenses](LICENSES.md) | What is inside the program, and under which license |
| [Compiler](COMPILER_GUIDE.md) | Optimization levels, the file format, and the instructions |
| [Architecture](ARCHITECTURE.md) | How the source code is organized |
| [Test coverage](TEST_COVERAGE.md) | What the built-in tests check |
