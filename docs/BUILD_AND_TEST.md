# Build and test

## Requirements

- Windows 10 or 11, 64-bit
- Visual Studio with **Desktop development with C++** and the v145 toolset
- Qt 6.9 for MSVC 2022 64-bit, with the Qt Serial Port module
- The Qt Visual Studio Tools extension, with that Qt version registered as `6.9.0_msvc2022_64`
- [LogicElements](https://github.com/TannerHollis/LogicElements), which contains the compiler

Put the two repositories next to each other, because the project looks for the compiler in `..\LogicElements`:

```
GitHub
├── LogicElements
└── LogicElements-IDE
```

## Build the program

Build LogicElements first. Then open a developer PowerShell in this repository, and run the following command:

```powershell
msbuild LogicElementsIDE.vcxproj -p:Configuration=Release -p:Platform=x64 -m
```

The program is in `x64\Release`. You can also open `LogicElementsIDE.sln` in Visual Studio.

| If you see | Do this |
| --- | --- |
| Qt isn't found | In Visual Studio, choose **Extensions > Qt VS Tools > Qt Versions**, and add the version under the name above |
| `le_compiler.h` isn't found | Check that `LogicElements` is next to this folder |
| `le_compiler_static.lib` isn't found | Build LogicElements in the same configuration |

## Build on Linux

This works in WSL too. You need a C++17 compiler, CMake 3.21, Ninja, and Qt 6.9 with the Serial Port module. Put LogicElements next to this repository here as well. CMake builds it together with the program.

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=~/Qt/6.9.0/gcc_64
cmake --build build
./build/LogicElements-IDE
```

If the window doesn't open in WSL, set `QT_QPA_PLATFORM=wayland`. Run the tests the same way, with `--test`. They need a display. On Linux, the system draws the frame of the window, so the title bar looks different from the pictures here.

The Linux version hasn't been tried with a board yet. In WSL, a board on USB also needs [usbipd-win](https://learn.microsoft.com/windows/wsl/connect-usb).

## Run the tests

```powershell
.\x64\Release\LogicElements-IDE.exe --test
```

The tests run without a window, and write their results to `selftest_results.txt`. The last lines show how many passed. They cover the compiler, the project files, the elements, and the dialogs. They don't cover a connected board.

## Update the screenshots

The pictures in these pages come from the program itself. After a change to the user interface, take them again:

```powershell
.\x64\Release\LogicElements-IDE.exe --capture-docs docs\images
```
