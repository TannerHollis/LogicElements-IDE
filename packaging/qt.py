"""Builds the Qt that goes into the releases: static, so that LogicElements IDE is a single file, and only the parts it uses.

    python packaging/qt.py C:/Qt/6.9.0-static                              download the source, check it, and build it
    python packaging/qt.py C:/Qt/6.9.0-static --source C:/Qt/6.9.0/Src     with the source that Qt's installer put there

Give the folder to CMake as CMAKE_PREFIX_PATH. It needs CMake and Ninja on the PATH, and Visual Studio on Windows. It takes about
ten minutes on a fast computer. On Linux, it also needs the packages that .github/workflows/release.yml installs.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

VERSION = "6.9.0"
MODULES = {  # with the SHA-256 of the source, as Qt publishes it
    "qtbase": "c1800c2ea835801af04a05d4a32321d79a93954ee3ae2172bbeacf13d1f0598c",
    "qtsvg": "ec359d930c95935ea48af58b100c2f5d0d275968ec8ca1e0e76629b7159215fc",
    "qtserialport": "fbe762f5ca6b3e58fbbf51604928b50cf14628b670eaeab57751e07a4086b954",
}
WINDOWS = sys.platform == "win32"

OPTIONS = ["-static", "-release", "-opensource", "-confirm-license", "-nomake", "examples", "-nomake", "tests",
           "-no-feature-sql", "-no-feature-testlib", "-no-feature-network", "-no-feature-vulkan", "-no-icu", "-no-openssl",
           "-qt-zlib", "-qt-libpng", "-qt-libjpeg", "-qt-pcre", "-qt-harfbuzz"]
CMAKE = ["-G", "Ninja"]
if WINDOWS:
    OPTIONS += ["-static-runtime", "-no-dbus"]
else:
    # These two are loaded when they are there: libudev for the names of the serial ports, and D-Bus for the file dialogs of the
    # desktop and for typing Chinese or Japanese
    OPTIONS += ["-no-libudev", "-fontconfig", "-no-glib", "-no-gtk", "-no-zstd", "-no-eglfs", "-no-linuxfb", "-no-kms", "-no-gbm",
                "-no-evdev", "-no-libinput", "-no-mtdev", "-no-tslib"]
    # Many computers lack these small libraries, above all libxcb-cursor. CMakeLists.txt has the same list
    CMAKE += [f"-DUSE_XCB_{part}_STATIC=ON" for part in ("CURSOR", "ICCCM", "IMAGE", "KEYSYMS", "RENDERUTIL")]
    CMAKE += ["-DFEATURE_dbus_linked=OFF"]  # configure ignores its own option for it, -dbus-runtime
    CMAKE += ["-DOpenGL_GL_PREFERENCE=LEGACY"]  # libGL, which every desktop has, and not libOpenGL


def compiler_environment() -> dict[str, str]:
    """On Windows, that of the developer command prompt."""
    if not WINDOWS or shutil.which("cl"):
        return dict(os.environ)
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    studio = subprocess.run([where, "-latest", "-products", "*", "-property", "installationPath"], check=True, text=True, stdout=subprocess.PIPE).stdout.strip()
    batch = Path(studio) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
    lines = subprocess.run(f'"{batch}" >nul && set', shell=True, check=True, text=True, stdout=subprocess.PIPE).stdout.splitlines()
    return dict(line.split("=", 1) for line in lines if "=" in line)


def download(module: str, checksum: str, folder: Path) -> None:
    name = f"{module}-everywhere-src-{VERSION}"
    address = f"https://download.qt.io/archive/qt/{VERSION.rsplit('.', 1)[0]}/{VERSION}/submodules/{name}.tar.xz"
    print(f"Downloading {address}", flush=True)
    file = folder / f"{module}.tar.xz"
    with urllib.request.urlopen(address) as source, file.open("wb") as target:
        shutil.copyfileobj(source, target)
    if hashlib.sha256(file.read_bytes()).hexdigest() != checksum:
        sys.exit(f"The checksum of {address} is wrong.")
    with tarfile.open(file) as archive:
        archive.extractall(folder, filter="data")
    (folder / name).rename(folder / module)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", type=Path, help="the folder for the finished Qt")
    parser.add_argument("--source", type=Path, help="a folder with qtbase, qtsvg, and qtserialport")
    o = parser.parse_args()
    target = o.target.resolve()
    for tool in ("cmake", "ninja"):
        if not shutil.which(tool):
            sys.exit(f"{tool} isn't on the PATH.")
    environment = compiler_environment()

    with tempfile.TemporaryDirectory(prefix="qt", ignore_cleanup_errors=True) as temporary:
        source = o.source.resolve() if o.source else Path(temporary) / "src"
        if not o.source:
            source.mkdir()
            for module, checksum in MODULES.items():
                download(module, checksum, source)
        script = ".bat" if WINDOWS else ""
        for module in MODULES:
            build = Path(temporary) / module
            build.mkdir()
            if module == "qtbase":
                configure = [source / module / f"configure{script}", "-prefix", target, *OPTIONS, "--", *CMAKE]
            else:
                configure = [target / "bin" / f"qt-configure-module{script}", source / module]
            for command in (configure, ["cmake", "--build", ".", "--parallel"], ["cmake", "--install", "."]):
                print(f"{module}:", *command, flush=True)
                subprocess.run([str(c) for c in command], check=True, cwd=build, env=environment)
    print(f"Qt {VERSION} is in {target}")


if __name__ == "__main__":
    main()
