# Build and test

LogicElements IDE builds on Windows and Linux.

## Requirements

| | Windows | Linux |
| --- | --- | --- |
| System | Windows 10 or 11, 64-bit | Tested on Ubuntu 24.04, also in WSL |
| Compiler | Visual Studio with **Desktop development with C++** and the v145 toolset | GCC 13, or another one with C++17 |
| Build tool | The Qt Visual Studio Tools extension, with Qt registered as `6.9.0_msvc2022_64` | CMake 3.21 and Ninja |
| Qt 6.9, with the Qt Serial Port module | MSVC 2022 64-bit | GCC 64-bit |

Both need [LogicElements](https://github.com/TannerHollis/LogicElements), which contains the compiler. Put the two repositories next to each other:

```
GitHub
├── LogicElements
└── LogicElements-IDE
```

## Build on Windows

Build LogicElements first. Then open a developer PowerShell in this repository, and run the following command:

```powershell
msbuild LogicElementsIDE.vcxproj -p:Configuration=Release -p:Platform=x64 -m
```

The program is in `x64\Release`, with `LogicElements-CLI.exe` and the compiler, `le_compiler.dll`, next to it. You can also open `LogicElementsIDE.sln` in Visual Studio.

CMake works too. It needs neither the Qt extension nor the v145 toolset, and builds LogicElements along with the program. It puts the compiler inside the programs. The [releases](RELEASING.md) are made this way, with a static Qt that makes each program a single file:

```powershell
cmake -B build/cmake -DCMAKE_PREFIX_PATH=C:/Qt/6.9.0/msvc2022_64
cmake --build build/cmake --config Release --target LogicElements-IDE --parallel
```

### Add, move, or delete a source file, a document, or an example

There are three projects. What they have in common is in `packaging/msvc.props` and `packaging/msvc.targets`:

| Project | What is in it |
| --- | --- |
| `LogicElementsCore` | A static library with everything in `src`, except the tests |
| `LogicElementsIDE` | The window, and the tests |
| `LogicElementsCLI` | The [command line](USER_MANUAL.md#14-the-command-line--ai-agents) |

CMake finds the files in `src` by itself. The `.vcxproj` files and their `.filters` list them, so bring the lists up to date afterwards:

```powershell
python packaging/project_files.py
```

The documents, their pictures, and the examples are inside the program. The same command lists them in `LogicElementsIDE_Files.qrc`, once Git knows them (`git add`).

If you add or remove a source file in Visual Studio, the lists follow, and you only need the command to put it in the right folder there. If a file isn't listed, the build in Visual Studio or with `msbuild` stops and names it. Every pull request is checked with `--check`, which changes nothing.

The project has no wildcards such as `src\**\*.cpp`, because Visual Studio [doesn't support them](https://learn.microsoft.com/cpp/build/reference/vcxproj-files-and-wildcards) in a C++ project that it may edit: it can crash, or replace them when it saves. It would have to treat the project as read-only, and then you couldn't add files or change settings there.

## Build on Linux

CMake builds LogicElements together with the program. Set `CMAKE_PREFIX_PATH` to the folder of your Qt:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=~/Qt/6.9.0/gcc_64
cmake --build build
./build/LogicElements-IDE
```

If the window doesn't open in WSL, set `QT_QPA_PLATFORM=wayland`.

To use serial ports, your user usually has to be in the group `dialout`. In WSL, a board on USB also needs [usbipd-win](https://learn.microsoft.com/windows/wsl/connect-usb). Uploading to a board from Linux hasn't been tested yet.

## If the build stops

| If you see | Do this |
| --- | --- |
| Qt isn't found, on Windows | In Visual Studio, choose **Extensions > Qt VS Tools > Qt Versions**, and add the version under the name above |
| Qt isn't found, on Linux | Check the path in `CMAKE_PREFIX_PATH` |
| "Not in the project, so not built" | Run `python packaging/project_files.py` |
| `le_compiler.h` or LogicElements isn't found | Check that `LogicElements` is next to this folder |
| `LogicElementsSim.lib` or `le_compiler.dll` isn't found | Build LogicElements in the same configuration |

## Run the tests

| System | Command |
| --- | --- |
| Windows | `.\x64\Release\LogicElements-IDE.exe --test` |
| Linux | `./build/LogicElements-IDE --test` |

The tests open no window that you have to use. On Linux without a display, set `QT_QPA_PLATFORM=offscreen`. They write their results to `selftest_results.txt`. The last lines show how many passed. They cover the compiler, the project files, the elements, and the dialogs. They don't cover a connected board. [Test coverage](TEST_COVERAGE.md) lists them, and shows how to add one.

To finish sooner, run them in parts at once: with `LE_TEST_PART=k/n` set, a run takes every n-th test from the k-th, and writes `selftest_results_k.txt`. Run `k` from 1 to `n`, each from the repository folder, and add the totals.

Every pull request that changes the program is built and tested on both systems by [release.yml](../.github/workflows/release.yml).

## Update the screenshots

The pictures in these pages come from the program itself. After a change to the user interface, take them again:

| System | Command |
| --- | --- |
| Windows | `.\x64\Release\LogicElements-IDE.exe --capture-docs docs\images` |
| Linux | `./build/LogicElements-IDE --capture-docs docs/images` |

The pictures in the repository come from Windows. On Linux, the title bar is the same, but the fonts look a little different.
