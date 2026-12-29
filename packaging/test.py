"""Tests the files of a release in dist, as somebody who downloads them has them: alone, without Qt or a compiler.

    python packaging/test.py

It checks what the programs need of the system, compiles an example, and runs the self-tests. On Linux, a display isn't needed,
but with one (or xvfb-run) the tests use it.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"
WINDOWS = sys.platform == "win32"
# What has to be inside the programs, because other computers may not have it
INSIDE = ("Qt6Core.dll", "Qt6Gui.dll", "VCRUNTIME140.dll", "MSVCP140.dll") if WINDOWS else ("libQt6", "libstdc++", "libxcb-cursor", "libxcb-icccm", "libxcb-image", "libxcb-keysyms", "libxcb-render-util")


def check_needs(program: Path) -> None:
    if WINDOWS:
        content = program.read_bytes()
        found = [name for name in INSIDE if name.encode() in content]
    else:
        needs = subprocess.run(["ldd", program], check=True, text=True, stdout=subprocess.PIPE).stdout
        print(f"{program.name} needs", ", ".join(sorted(re.findall(r"^\s*(\S+) =>", needs, re.M))))
        found = [name for name in (*INSIDE, "not found") if name in needs]
    if found:
        sys.exit(f"{program.name} isn't a single file. It needs: {', '.join(found)}")


def run_tests(program: Path, part: int, parts: int, environment: dict[str, str]) -> tuple[int, int, list[str]]:
    """The checks that passed, all checks, and what the user should read."""
    data = program.parent / f"data{part}"
    data.mkdir()
    results = ROOT / f"selftest_results_{part}.txt"
    results.unlink(missing_ok=True)
    environment = environment | {"LE_TEST_PART": f"{part}/{parts}", "LOGICELEMENTS_USER_DIR": str(data), "XDG_CONFIG_HOME": str(data)}
    try:
        with (data / "log.txt").open("wb") as log:
            code = subprocess.run([program, "--test"], cwd=ROOT, env=environment, stdout=log, stderr=log, timeout=900).returncode
    except subprocess.TimeoutExpired:
        code = "a time-out"
    text = results.read_text("utf-8", "replace") if results.exists() else ""
    results.unlink(missing_ok=True)
    total = re.search(r"Test Summary.*?(\d+)/(\d+)", text)
    lines = [line for line in text.splitlines() if "[FAIL]" in line or "[EXCEPTION]" in line or "  OpenGL: " in line]
    if not total:
        return 0, 1, [*lines, f"Part {part} ended with {code}, without results:", *(data / "log.txt").read_text("utf-8", "replace").splitlines()[-30:]]
    return int(total[1]), int(total[2]), lines + ([f"Part {part} ended with {code}"] if code else [])


def main() -> None:
    environment = dict(os.environ)
    if WINDOWS:
        windows = Path(os.environ["SystemRoot"])
        environment["PATH"] = f"{windows / 'System32'};{windows}"
    elif not os.environ.get("DISPLAY"):
        environment["QT_QPA_PLATFORM"] = "offscreen"

    with tempfile.TemporaryDirectory(prefix="LogicElements IDE test ", ignore_cleanup_errors=True) as temporary:  # with spaces, as on many computers
        folder = Path(temporary)
        if WINDOWS:
            for name in ("LogicElements-IDE.exe", "LogicElements-CLI.exe"):
                shutil.copy2(DIST / name, folder)
        else:
            with tarfile.open(DIST / "LogicElements-IDE-linux-x64.tar.gz") as archive:
                archive.extractall(folder, filter="tar")
            folder = next(folder.iterdir())
        ide, cli = (folder / f"LogicElements-{name}{'.exe' if WINDOWS else ''}" for name in ("IDE", "CLI"))
        for program in (ide, cli):
            check_needs(program)

        compiled = json.loads(subprocess.run([cli, "compile", ROOT / "examples" / "Feeder_Relay.lep", "--json"], check=True, env=environment, stdout=subprocess.PIPE).stdout)
        if not compiled["compiles"] or "built in" not in json.dumps(compiled):
            sys.exit(f"The command line doesn't compile the feeder relay with the compiler inside it: {compiled}")
        print("LogicElements-CLI compiles the feeder relay")

        parts = min(6, os.cpu_count() or 1)
        with ThreadPoolExecutor(parts) as pool:
            results = list(pool.map(lambda part: run_tests(ide, part, parts, environment), range(1, parts + 1)))
        for _, _, lines in results:
            print(*lines, sep="\n", end="\n" if lines else "")
        passed, total = sum(r[0] for r in results), sum(r[1] for r in results)
        print(f"{passed} of {total} checks passed")
        if passed != total or any("ended with" in line for r in results for line in r[2]):
            sys.exit("The self-tests failed")


if __name__ == "__main__":
    main()
