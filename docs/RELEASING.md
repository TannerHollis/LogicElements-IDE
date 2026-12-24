# Releasing

A release is a tag. GitHub Actions builds the program, tests it, and makes a draft that you publish.

1. In [src/Version.h](../src/Version.h), change both forms of the version.
2. In [release.yml](../.github/workflows/release.yml), set `LIBRARY` to the commit of LogicElements that you built and tested with.
3. Describe the changes in [RELEASE_NOTES.md](../packaging/RELEASE_NOTES.md).
4. Merge that into `main`. The pull request builds and tests the same zip, builds and tests the program on Linux, and keeps it under **Artifacts** of its run. So does every other pull request, unless it changes only the guide or the README.
5. Tag the merge, and push the tag:

   ```
   git tag v0.1.0
   git push origin v0.1.0
   ```

6. Under **Releases** on GitHub, open the draft. Download the zip, and try it on a computer without Qt and Visual Studio. Then publish it.

The draft is marked as a pre-release. If the tag and `src/Version.h` differ, or a test fails, there is no draft.

## What is in it

| File | What it holds |
| --- | --- |
| `LogicElements-IDE-<version>-windows-x64.zip` | The program, `LogicElements-CLI.exe`, `le.exe`, Qt, the runtime of Visual C++, the documentation, the example, and the licenses |
| `LogicElements-IDE-<version>-source.zip` | This repository and LogicElements next to each other, at the commits of the program |
| `SHA256SUMS.txt` | Checksums of both |

The licenses of the IDE, Qt, and LogicElements ask for their texts and the source to go with the program. If you add a library, add it to [NOTICES.txt](../packaging/licenses/NOTICES.txt).

## On your own computer

With LogicElements next to this folder, in a PowerShell:

```powershell
cmake -B build/cmake -DCMAKE_PREFIX_PATH=C:/Qt/6.9.0/msvc2022_64
cmake --build build/cmake --config Release --target LogicElements-IDE --parallel
python packaging/package.py --build build/cmake --qt C:/Qt/6.9.0/msvc2022_64
./packaging/test.ps1
```

The files are in `dist`.
