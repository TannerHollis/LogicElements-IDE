The first release of LogicElements IDE, for Windows and Linux.

Draw control logic, compile it, and send it to a microcontroller. [Read the guide](https://tannerhollis.github.io/LogicElements-IDE/).

## What it does

- **Draw and compile.** Logic, timers, filters, code blocks, and protection elements, on as many sheets as you need, with modules of your own.
- **Run it.** Upload to a board, watch the signals live, and record events and waveforms. Without a board, simulate it.
- **Start from an example.** A feeder relay, a transformer relay, and a line terminal.
- **Hand it over.** The project file keeps its undo history and who changed what, and two projects can be compared.
- **Automate it.** The command line reads, edits, and simulates projects, also for AI agents.

## Download

- **`LogicElements-IDE.exe`** is the program for 64-bit Windows 10 (version 1809 or later) and Windows 11. It is a single file, with the help and the examples inside. There is nothing to install or unpack: open it.
- **`LogicElements-IDE-linux-x64.tar.gz`** is the program for 64-bit Linux, for Ubuntu 24.04 and others that are at least as new. Unpack it, and run `LogicElements-IDE`.
- **`LogicElements-CLI.exe`** reads, edits, and simulates projects for scripts and AI agents. The program itself doesn't need it. On Linux, it is in the same archive.
- **`LogicElements-IDE-source.zip`** has the source of the IDE and of the LogicElements library next to each other, ready to build. The two "Source code" files that GitHub adds have only the IDE.
- **`LogicElements-IDE-licenses.zip`** has the licenses of everything inside. They are also in the program, under **Help > Licenses**.

Windows may say that it protected your PC, because the program isn't signed. Choose **More info**, then **Run anyway**. You can compare the download with `SHA256SUMS.txt` first.

The compiler inside can be replaced: choose another one under **File > Options > Compiler**.

## Before you use it

This is an early version. The automatic tests pass, but they don't cover a connected board. The protection elements aren't certified, and haven't been compared with a commercial relay. Before a circuit controls or protects real equipment, test it on the bench, and keep an independent protection in place.
