"""Lists the source files in the .vcxproj files and their .filters, with the folders of src as the folders in Visual Studio.

    python packaging/project_files.py            write the lists, after adding, moving, or deleting files
    python packaging/project_files.py --check    only say what is out of date, and fail if anything is

It also lists the documents and examples that are inside the program, in LogicElementsIDE_Files.qrc: those that Git knows.

CMake finds the files by itself. Visual Studio can't: it doesn't support wildcards in a C++ project that it may edit.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import uuid
from collections import Counter
from pathlib import Path, PureWindowsPath

ROOT = Path(__file__).resolve().parent.parent
# The files of each project, and those that it leaves to another one. The same as in CMakeLists.txt, and as ProjectSources in
# the projects. Other files here are only somebody's trials.
PROJECTS = {
    "LogicElementsCore": (("stdafx.*", "src/**/*.*"), "src/test/**/*.*"),
    "LogicElementsIDE": (("main.cpp", "stdafx.*", "LogicElementsIDE*.*", "src/test/**/*.*"), None),
    "LogicElementsCLI": (("stdafx.*", "LogicElementsCLI*.*"), None),
}
TAGS = {".cpp": "ClCompile", ".h": "ClInclude", ".ui": "QtUic", ".qrc": "QtRcc", ".rc": "ResourceCompile"}
ORDER = ("ClCompile", "QtMoc", "ClInclude", "QtUic", "QtRcc", "ResourceCompile")
FILE = re.compile(rf'<({"|".join(ORDER)}) Include="([^"]+)"\s*(?:/>|>(.*?)</\1>)', re.S)
GROUP = re.compile(r"[ \t]*<ItemGroup>.*?</ItemGroup>[ \t]*\n", re.S)


def tag_of(file: Path) -> str:
    # Qt's moc must read the headers with one of its macros, and complains about the others
    if file.suffix == ".h" and re.search(r"^\s*Q_(OBJECT|GADGET|NAMESPACE)", file.read_text("utf-8", "replace"), re.M):
        return "QtMoc"
    return TAGS[file.suffix]


def files_on_disk(places: tuple[str, ...], elsewhere: str | None) -> list[tuple[str, str]]:
    """The tag and the path of each file, in the order of the lists."""
    found = {f for place in places for f in ROOT.glob(place) if f.suffix in TAGS} - set(ROOT.glob(elsewhere) if elsewhere else ())
    names = Counter(f.name.lower() for f in found)
    if same := sorted(str(f.relative_to(ROOT)) for f in found if names[f.name.lower()] > 1):
        sys.exit("Files need different names, because Visual Studio puts all object files in one folder:\n  " + "\n  ".join(same))
    listed = [(tag_of(f), str(PureWindowsPath(f.relative_to(ROOT)))) for f in found]
    return sorted(listed, key=lambda item: (ORDER.index(item[0]), item[1].lower()))


def folder_of(path: str) -> str:
    """The folder in Visual Studio: that of the file, without src. The files beside the project are in none."""
    return "\\".join(PureWindowsPath(path).parts[1:-1])


def element(tag: str, path: str, inside: str | None) -> str:
    return f'    <{tag} Include="{path}"' + (f">{inside}</{tag}>\n" if inside else " />\n")


def groups(files: list[tuple[str, str]], inside: dict[str, str]) -> str:
    return "".join("  <ItemGroup>\n" + "".join(element(t, p, inside.get(p)) for t, p in files if t == tag) + "  </ItemGroup>\n"
                   for tag in ORDER if any(t == tag for t, _ in files))


def new_project(name: str, text: str, files: list[tuple[str, str]]) -> str:
    settings = {path: inside for _, path, inside in FILE.findall(text)}  # of a single file, such as stdafx.cpp
    old = [g for g in GROUP.finditer(text) if FILE.search(g[0])]
    if not old:
        sys.exit(f"There is no list of files in {name}.")
    for group in reversed(old):
        text = text[:group.start()] + text[group.end():]
    return text[:old[0].start()] + groups(files, settings) + text[old[0].start():]


def new_filters(files: list[tuple[str, str]]) -> str:
    folders = {folder_of(path) for _, path in files} - {""}
    folders |= {str(parent) for f in folders for parent in PureWindowsPath(f).parents} - {"."}
    text = '<?xml version="1.0" encoding="utf-8"?>\n'
    text += '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n  <ItemGroup>\n'
    for folder in sorted(folders):
        number = str(uuid.uuid5(uuid.NAMESPACE_URL, folder)).upper()  # the same every time
        text += f'    <Filter Include="{folder}">\n      <UniqueIdentifier>{{{number}}}</UniqueIdentifier>\n    </Filter>\n'
    inside = {path: f"\n      <Filter>{folder_of(path)}</Filter>\n    " for _, path in files if folder_of(path)}
    return text + "  </ItemGroup>\n" + groups(files, inside) + "</Project>\n"


def new_resources() -> str:
    """The help and the examples, which the program shows without any file next to it."""
    inside = subprocess.run(["git", "-C", str(ROOT), "ls-files", "docs/*.md", "docs/licenses", "docs/images", "examples/*.lep"],
                            check=True, text=True, stdout=subprocess.PIPE).stdout.splitlines()
    inside = [f for f in inside if not f.startswith("docs/guide/")]
    return '<RCC>\n    <qresource prefix="/">\n' + "".join(f"        <file>{f}</file>\n" for f in inside) + "    </qresource>\n</RCC>\n"


def differences(old: str, new: str) -> list[str]:
    """What is listed differently. The order doesn't count, because Visual Studio adds files at the end."""
    def entries(text: str) -> Counter:
        return Counter((path, tag, " ".join((inside or "").split())) for tag, path, inside in FILE.findall(text))
    before, after = entries(old), entries(new)
    missing, extra = list(after - before), list(before - after)
    moved = {item[:2] for item in missing} & {item[:2] for item in extra}
    lines = [f"  add     {path} ({tag})" for path, tag, _ in missing if (path, tag) not in moved]
    lines += [f"  remove  {path} ({tag})" for path, tag, _ in extra if (path, tag) not in moved]
    lines += [f"  move    {path} to the folder '{folder_of(path)}'" for path, _ in moved]
    return sorted(lines, key=lambda line: line[10:].lower())


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="change nothing, and fail if a list is out of date")
    check = parser.parse_args().check

    outdated, count = False, 0
    for name, (places, elsewhere) in PROJECTS.items():
        files = files_on_disk(places, elsewhere)
        count += len(files)
        for target in (ROOT / f"{name}.vcxproj", ROOT / f"{name}.vcxproj.filters"):
            raw = target.read_bytes().decode("utf-8-sig") if target.exists() else "\r\n"
            old = raw.replace("\r\n", "\n")
            new = new_project(target.name, old, files) if target.suffix == ".vcxproj" else new_filters(files)
            changes = differences(old, new)
            if changes:
                outdated = True
                print(f"{target.name}:", *changes, sep="\n")
            if not check and new != old:
                target.write_bytes(new.replace("\n", "\r\n" if "\r\n" in raw else "\n").encode("utf-8"))
                print(f"{target.name} is written.")
    resources = ROOT / "LogicElementsIDE_Files.qrc"
    if not resources.exists() or resources.read_text("utf-8") != new_resources():
        outdated = True
        print(f"{resources.name} is out of date." if check else f"{resources.name} is written.")
        if not check:
            resources.write_text(new_resources(), "utf-8", newline="\r\n")
    if check and outdated:
        sys.exit("Run: python packaging/project_files.py")
    if not outdated:
        print(f"{count} files, all listed.")


if __name__ == "__main__":
    main()
