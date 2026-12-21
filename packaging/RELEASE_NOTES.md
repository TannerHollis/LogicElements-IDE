The first release of LogicElements IDE, for 64-bit Windows 10 (version 1809 or later) and Windows 11.

Draw control logic, compile it, and send it to a microcontroller. [Read the guide](https://tannerhollis.github.io/LogicElements-IDE/).

## Download

- **`windows-x64.zip`** is the program. Unpack all of it, and open `LogicElements-IDE.exe`. There is nothing to install.
- **`source.zip`** has the source of the IDE and of the LogicElements library next to each other, ready to build. The two "Source code" files that GitHub adds have only the IDE.

Windows may say that it protected your PC, because the program isn't signed. Choose **More info**, then **Run anyway**. You can compare the download with `SHA256SUMS.txt` first.

## Before you use it

This is an early version. The automatic tests pass, but they don't cover a connected board. The protection elements aren't certified, and haven't been compared with a commercial relay. Before a circuit controls or protects real equipment, test it on the bench, and keep an independent protection in place.
