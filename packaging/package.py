"""Puts the files of a release together, from a build with CMake and the static Qt of packaging/qt.py.

    python packaging/package.py --build build/cmake --qt C:/Qt/6.9.0-static [--library ../LogicElements] [--tag v0.1.0]

Writes to dist/, on Windows:
    LogicElements-IDE.exe            the program: a single file that needs nothing else
    LogicElements-CLI.exe            the same for scripts and AI agents
    LogicElements-IDE-licenses.zip   the licenses of everything inside
    LogicElements-IDE-source.zip     this repository and LogicElements next to each other, as they were built
On Linux:
    LogicElements-IDE-linux-x64.tar.gz   both programs and the licenses. An archive, because a download loses that it may run
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
QT_MODULES = ("qtbase", "qtsvg", "qtserialport")
WINDOWS = sys.platform == "win32"
PROGRAMS = [name + (".exe" if WINDOWS else "") for name in ("LogicElements-IDE", "LogicElements-CLI")]


def run(*command: str | Path, **options) -> str:
    return subprocess.run([str(c) for c in command], check=True, text=True, stdout=subprocess.PIPE, **options).stdout.strip()


def version() -> str:
    text = (ROOT / "src" / "Version.h").read_text("utf-8")
    name = re.search(r'IDE_VERSION "(\d+\.\d+\.\d+)"', text)
    numbers = re.search(r"VERSION_NUMBERS (\d+), (\d+), (\d+), 0", text)
    if not name or not numbers or name[1] != ".".join(numbers.groups()):
        sys.exit("The two versions in src/Version.h don't agree.")
    return name[1]


def add_licenses(folder: Path, qt: Path) -> None:
    """The texts that are in the program, too, and what they leave out: the small parts of Qt."""
    folder.mkdir()
    shutil.copy2(ROOT / "docs" / "LICENSES.md", folder)
    shutil.copytree(ROOT / "docs" / "licenses", folder / "licenses")
    for module in QT_MODULES:
        file = next((qt / "sbom").glob(f"{module}-*.*.?.spdx"), None)
        if not file:
            sys.exit(f"Qt has no list of the parts of {module} in {qt / 'sbom'}.")
        shutil.copy2(file, folder / "licenses")
    for file in Path("/usr/share/doc").glob("libxcb-*-dev/copyright"):  # on Linux, the small libraries of packaging/qt.py
        if any(part in file.parent.name for part in ("cursor", "icccm", "image", "keysyms", "render-util", "util")):
            shutil.copyfile(file, folder / "licenses" / f"{file.parent.name.removesuffix('-dev')}.txt")


def zip_folder(folder: Path, target: Path) -> None:
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for file in sorted(f for f in folder.rglob("*") if f.is_file()):
            out.write(file, file.relative_to(folder.parent))


def add_source(target: Path, folders: dict[str, Path]) -> None:
    """Exactly what is committed, with the line ends of the repository."""
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for name, folder in folders.items():
            part = target.with_suffix(".part")
            run("git", "-C", folder, "-c", "core.autocrlf=false", "archive", "--format=zip", f"--prefix={target.stem}/{name}/", "-o", part, "HEAD")
            with zipfile.ZipFile(part) as source:
                for entry in source.infolist():
                    out.writestr(entry, source.read(entry), zipfile.ZIP_DEFLATED)
            part.unlink()


def main() -> None:
    options = argparse.ArgumentParser()
    options.add_argument("--build", type=Path, help="the folder of the build with CMake")
    options.add_argument("--qt", type=Path, help="the folder of the static Qt")
    options.add_argument("--library", type=Path, default=ROOT.parent / "LogicElements")
    options.add_argument("--out", type=Path, default=ROOT / "dist")
    options.add_argument("--tag", help="stops if this isn't the tag of the version in src/Version.h")
    options.add_argument("--check", action="store_true", help="only checks the version")
    o = options.parse_args()
    now = version()
    if o.tag and o.tag != f"v{now}":
        sys.exit(f"The tag is {o.tag}, but src/Version.h says {now}.")
    if o.check:
        return print(f"Version {now}")
    if not o.build or not o.qt:
        options.error("--build and --qt are needed")
    for name, folder in (("this repository", ROOT), ("LogicElements", o.library)):
        if run("git", "-C", folder, "status", "--porcelain", "--untracked-files=no"):
            print(f"warning: {name} has changes that aren't committed, so the source doesn't match the program")

    o.out.mkdir(parents=True, exist_ok=True)
    build = o.build / "Release" if (o.build / "Release" / PROGRAMS[0]).exists() else o.build  # Visual Studio has a folder for it
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temporary:  # and not in dist, which OneDrive may hold on to
        folder = Path(temporary) / f"LogicElements-IDE-{now}"
        add_licenses(folder, o.qt)
        if WINDOWS:
            made = [o.out / name for name in (*PROGRAMS, "LogicElements-IDE-licenses.zip", "LogicElements-IDE-source.zip")]
            for name in PROGRAMS:
                shutil.copyfile(build / name, o.out / name)
            zip_folder(folder, made[2])
            add_source(made[3], {"LogicElements-IDE": ROOT, "LogicElements": o.library})
        else:
            made = [o.out / "LogicElements-IDE-linux-x64.tar.gz"]
            for name in PROGRAMS:
                shutil.copy2(build / name, folder)
                run("strip", folder / name)
            with tarfile.open(made[0], "w:gz") as out:
                out.add(folder, folder.name)
    for file in made:
        print(f"{file.name}: {file.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
