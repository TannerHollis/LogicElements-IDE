"""Puts a release of LogicElements IDE for Windows together, from a build with CMake.

    python packaging/package.py --build build/cmake --qt C:/Qt/6.9.0/msvc2022_64 [--library ../LogicElements] [--tag v0.1.0]

Writes to dist/:
    LogicElements-IDE-<version>-windows-x64.zip   the program, with everything it needs
    LogicElements-IDE-<version>-source.zip        this repository and LogicElements next to each other, as they were built
    SHA256SUMS.txt
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
QT_MODULES = ("qtbase", "qtsvg", "qtserialport")
RUNTIME = ("msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "vcruntime140.dll", "vcruntime140_1.dll")


def run(*command: str | Path, **options) -> str:
    return subprocess.run([str(c) for c in command], check=True, text=True, stdout=subprocess.PIPE, **options).stdout.strip()


def version() -> str:
    text = (ROOT / "src" / "Version.h").read_text("utf-8")
    name = re.search(r'IDE_VERSION "(\d+\.\d+\.\d+)"', text)
    numbers = re.search(r"VERSION_NUMBERS (\d+), (\d+), (\d+), 0", text)
    if not name or not numbers or name[1] != ".".join(numbers.groups()):
        sys.exit("The two versions in src/Version.h don't agree.")
    return name[1]


def compiler_runtime() -> Path:
    """The newest runtime of Visual C++ on this computer. It also runs programs of older compilers."""
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    found = [f for studio in run(where, "-products", "*", "-property", "installationPath").splitlines()
             for f in Path(studio).glob("VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT")]
    if not found:
        sys.exit("The runtime of Visual C++ isn't in any Visual Studio on this computer.")
    return max(found, key=lambda f: [int(n) for n in re.findall(r"\d+", f.parents[1].name)])


def add_program(folder: Path, build: Path, qt: Path) -> None:
    for name in ("LogicElements-IDE.exe", "LogicElements-CLI.exe", "le.exe", "le_compiler.dll"):
        shutil.copy2(build / name, folder)
    # The program has no use for the network, and Windows has the compilers for shaders
    run(qt / "bin" / "windeployqt.exe", "--release", "--no-translations", "--no-compiler-runtime", "--no-system-d3d-compiler", "--no-system-dxc-compiler",
        "--skip-plugin-types", "generic,networkinformation,tls", folder / "LogicElements-IDE.exe")
    runtime = compiler_runtime()
    for name in RUNTIME:
        shutil.copy2(runtime / name, folder)


def add_documents(folder: Path, library: Path, qt: Path, commits: dict[str, str]) -> None:
    tracked = run("git", "-C", ROOT, "ls-files", "docs", "examples").splitlines()
    for name in tracked:
        if not name.startswith("docs/guide/") or name.endswith(".pdf"):  # the guide itself, and not what it's made from
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, folder / name)
    licenses = folder / "licenses"
    licenses.mkdir()
    shutil.copy2(ROOT / "LICENSE", licenses / "GPL-3.0.txt")
    shutil.copy2(library / "LICENSE", licenses / "LogicElements-Apache-2.0.txt")
    shutil.copy2(HERE / "licenses" / "LGPL-3.0.txt", licenses)
    for module in QT_MODULES:
        file = next((qt / "sbom").glob(f"{module}-*.*.?.spdx"), None)
        if not file:
            sys.exit(f"Qt has no list of the parts of {module} in {qt / 'sbom'}.")
        shutil.copy2(file, licenses)
    for source, target in (("README.txt", folder), ("licenses/NOTICES.txt", licenses)):
        text = (HERE / source).read_text("utf-8")
        for name, value in commits.items():
            text = text.replace("{" + name + "}", value)
        (target / Path(source).name).write_text(text, "utf-8", newline="\r\n")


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
    options.add_argument("--qt", type=Path)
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
    for old in [*o.out.glob("LogicElements-IDE-*.zip"), *o.out.glob("SHA256SUMS.txt")]:
        old.unlink()
    name = f"LogicElements-IDE-{now}"
    program, source = o.out / f"{name}-windows-x64.zip", o.out / f"{name}-source.zip"
    commits = {"version": now, "ide_commit": run("git", "-C", ROOT, "rev-parse", "HEAD"), "library_commit": run("git", "-C", o.library, "rev-parse", "HEAD")}
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temporary:  # and not in dist, which OneDrive may hold on to
        folder = Path(temporary) / name
        folder.mkdir()
        add_program(folder, o.build.resolve() / "Release", o.qt)
        add_documents(folder, o.library, o.qt, commits)
        with zipfile.ZipFile(program, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
            for file in sorted(f for f in folder.rglob("*") if f.is_file()):
                out.write(file, file.relative_to(temporary))
    add_source(source, {"LogicElements-IDE": ROOT, "LogicElements": o.library})
    sums = "".join(f"{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n" for f in (program, source))
    (o.out / "SHA256SUMS.txt").write_text(sums, "utf-8", newline="\n")
    for file in (program, source):
        print(f"{file.name}: {file.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
