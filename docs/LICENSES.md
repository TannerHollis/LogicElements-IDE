# Licenses

LogicElements IDE is free software, without any warranty. It is a single file, so the parts below are inside it. Each [release](https://github.com/TannerHollis/LogicElements-IDE/releases) has the source of the IDE and of LogicElements, and lists every small part of Qt in `LogicElements-IDE-licenses.zip`.

## LogicElements IDE

Copyright 2026 TannerHollis. [GNU General Public License v3.0](licenses/GPL-3.0.txt). It also covers the program as a whole.

Source: [github.com/TannerHollis/LogicElements-IDE](https://github.com/TannerHollis/LogicElements-IDE)

## LogicElements

The compiler, the runtime, and the connection to the board. Copyright 2024-2026 TannerHollis. [Apache License 2.0](licenses/Apache-2.0.txt).

Source: [github.com/TannerHollis/LogicElements](https://github.com/TannerHollis/LogicElements)

## Qt 6.9.0

The windows, the drawing, and the serial port. Copyright The Qt Company Ltd. and other contributors. [GNU Lesser General Public License v3.0](licenses/LGPL-3.0.txt), which adds to the [GPL](licenses/GPL-3.0.txt).

It is the code of The Qt Company, without changes. To use another version of Qt, or your own, build the program with it. [Build and test](BUILD_AND_TEST.md) shows how.

Source: [download.qt.io/archive/qt/6.9/6.9.0/submodules](https://download.qt.io/archive/qt/6.9/6.9.0/submodules/)

Qt contains parts by others, such as FreeType, HarfBuzz, libpng, libjpeg-turbo, PCRE2, and zlib. The `.spdx` files in `LogicElements-IDE-licenses.zip` list them, with their licenses and copyrights. This software is based in part on the work of the Independent JPEG Group.

## Microsoft Visual C++ runtime, on Windows

Copyright Microsoft Corporation. It is part of the program under the terms of Visual Studio.

## XCB utility libraries, on Linux

xcb-util-cursor, xcb-util-image, xcb-util-keysyms, xcb-util-renderutil, and xcb-util-wm. They are under the MIT license of the X Consortium. The folder `licenses` in the download has their copyrights and the text.
