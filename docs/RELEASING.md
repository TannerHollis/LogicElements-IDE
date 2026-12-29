# Releasing

A release is a tag. GitHub Actions builds the program, tests it, and makes a draft that you publish.

1. In [src/Version.h](../src/Version.h), change both forms of the version.
2. In [release.yml](../.github/workflows/release.yml), set `LIBRARY` to the commit of LogicElements that you built and tested with.
3. Describe the changes in [RELEASE_NOTES.md](../packaging/RELEASE_NOTES.md).
4. Merge that into `main`. The pull request builds and tests the same files for Windows and Linux, and keeps them under **Artifacts** of its run. So does every other pull request, unless it changes only the guide or the README.
5. Tag the merge, and push the tag:

   ```
   git tag v0.2.0
   git push origin v0.2.0
   ```

6. Under **Releases** on GitHub, open the draft. Download the program, and try it on a computer without Qt and Visual Studio. Then publish it.

The draft is marked as a pre-release. If the tag and `src/Version.h` differ, or a test fails, there is no draft.

## What is in it

| File | What it holds |
| --- | --- |
| `LogicElements-IDE.exe` | The program for Windows. It is a single file, with Qt, the runtime of Visual C++, the compiler, the help, and the examples inside |
| `LogicElements-CLI.exe` | The [command line](USER_MANUAL.md#14-the-command-line--ai-agents) for scripts and AI agents, also a single file. The IDE doesn't need it |
| `LogicElements-IDE-linux-x64.tar.gz` | Both programs for Linux, and the licenses. It needs a system about as new as Ubuntu 24.04 (glibc 2.38), with a desktop |
| `LogicElements-IDE-licenses.zip` | The licenses of everything inside, and the list of the parts of Qt |
| `LogicElements-IDE-source.zip` | This repository and LogicElements next to each other, at the commits of the program |
| `SHA256SUMS.txt` | Checksums of all of them |

The names have no version, so `https://github.com/TannerHollis/LogicElements-IDE/releases/latest/download/LogicElements-IDE.exe` always leads to the latest published release that isn't a pre-release.

The licenses of the IDE, Qt, and LogicElements ask for their texts and the source to go with the program. The texts are also in the program, under **Help > Licenses**. If you add a library, add it to [LICENSES.md](LICENSES.md).

## The static Qt

Qt only offers its libraries as separate files. For a single file they have to be static, so [qt.py](../packaging/qt.py) builds Qt from its source, with only the parts that the program uses. GitHub does this when that script changes, which takes about 20 minutes, and keeps the result in the cache of Actions. It deletes what nobody has used for seven days. Then the next run builds it again.

For another version of Qt, change `VERSION` and the checksums in the script, and the version in [LICENSES.md](LICENSES.md).

## On your own computer

With LogicElements next to this folder, and CMake and Ninja on the `PATH`, in a PowerShell. The first command takes about ten minutes, and you need it only once:

```powershell
python packaging/qt.py C:/Qt/6.9.0-static --source C:/Qt/6.9.0/Src
cmake -B build/static -DCMAKE_PREFIX_PATH=C:/Qt/6.9.0-static
cmake --build build/static --config Release --target LogicElements-IDE --parallel
python packaging/package.py --build build/static --qt C:/Qt/6.9.0-static
python packaging/test.py
```

Without `--source`, the script downloads the source from Qt and checks it. The files are in `dist`. On Linux the commands are the same, with other folders, and `-G Ninja -DCMAKE_BUILD_TYPE=Release` for the first `cmake`. [release.yml](../.github/workflows/release.yml) lists the packages that it needs.
