"""The Linux download: builds re-<game>-linux-<machine>.tar.gz and starts it on another distribution. Needs Docker.

    uv run --no-project python -I tools/linux_package.py build [--version 0.3.0]
    uv run --no-project python -I tools/linux_package.py try [--image debian:12] [--data <game folder>]

build compiles in the container of tools/linux/Dockerfile (old glibc, SDL2 built in), runs the test program of the block
there without game data and packs the programs and the further files to .local/bin. Without --version the version is
the one of project() in CMakeLists.txt, or with VERSION_FROM_PROJECT off the build is a dev build. try unpacks the archive in a fresh container of another distribution and starts
launcher and game on a virtual screen: without game data the game has to get as far as naming what is missing, with
--data it draws a picture of the game. Pictures and logs end up in .local/linux-try. The same steps run in the job
"linux" of .github/workflows/build.yml.

Template: re-playbook/templates/tools/linux_package.py, with tools/linux/Dockerfile, tools/linux/README.txt and
test_linux_package.py (handbook 13). In a project only the block "Project" changes.
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import os
import platform
import re
import shlex
import shutil
import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import machine
from machine import REPO, run

# Project
PROJECT = "re-gruntz"  # the one folder in the archive and the start of its name
TARGETS = ("gruntz", "re_gruntz_launcher", "gruntz_test")
PROGRAMS = {"bin/gruntz": "gruntz", "bin/re-gruntz-launcher": "re-gruntz-launcher"}  # build path: name in the archive
BUILD_FILES = {  # build path of a further file that the configure or the build leaves there: name in the archive
    "bin/TimGM6mb.sf2": "TimGM6mb.sf2",  # cmake/LinuxMusic.cmake
    "_deps/anvil-src/third_party/archivo/OFL.txt": "OFL-Archivo.txt",  # the font inside the launcher
}
FILES = ("LICENSE", "NOTICE", "THIRD_PARTY.md", "tools/linux/README.txt",
         "tools/linux/TimGM6mb-LICENSE.txt")  # files of the repo, packed beside the programs
FOLDERS = {"routes": "*.route"}  # folders of the repo and what of them is packed
VERSION_OPTION = "GRUNTZ_VERSION"
VERSION_FROM_PROJECT = False  # cmake/Version.cmake names an unreleased build dev-<commit>
# One folder for the programs and the SoundFont.
CMAKE_OPTIONS = ("-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=/src/.local/build-linux-package/bin",)
NEWEST_GLIBC = (2, 28)  # what README.txt promises, the glibc of tools/linux/Dockerfile
TEST_PROGRAM = ("bin/gruntz_test", "/nonexistent")  # build path and arguments, run in the build container
BACKGROUND_ENV = "GRUNTZ_BACKGROUND"
# try: what runs and what counts as far enough. /try is the folder the pictures go to, /game the game data.
LAUNCHER = ("re-gruntz-launcher", "-background", "-shot", "/try/launcher.png", "-quit")
GAME = ("gruntz", "-data", "/game", "-background", "-menu", "main", "-shot", "/try/menu.bmp", "-shot-at", "1",
        "-quit", "2")
DATA_ARGS = ()
LOG = "gruntz.log"  # the log of the game beside the program
READY = "game folder: /game"  # in the log: the game started (app/main.cpp)
MISSING = "Abbruch:"  # in the log without game data: it stopped and said why
MISSING_EXIT = 1  # exit code of the game without game data

IMAGE = f"{PROJECT}-linux-build"
BUILD = ".local/build-linux-package"
STAGE = REPO / ".local/linux-package"
TRY = REPO / ".local/linux-try"
MACHINE = {"arm64": "aarch64", "aarch64": "aarch64"}.get(platform.machine(), "x86_64")  # Docker builds for its host
SDL_LICENSE = "SDL2-LICENSE.txt"  # copied out of the build container, SDL2 is built into the programs


def archive_path() -> Path:
    return REPO / f".local/bin/{PROJECT}-linux-{MACHINE}.tar.gz"


def project_version(cmake_lists: str) -> str:
    found = re.search(r"\bproject\s*\([^)]*?\bVERSION\s+([0-9][0-9.]*)", cmake_lists)
    if not found:
        sys.exit("no version in project() of CMakeLists.txt, give --version")
    return found[1]


def build_steps(version: str | None) -> str:
    options = [*CMAKE_OPTIONS]
    # -U: a build folder from a release build keeps the option in its cache.
    chosen = (f' -D{VERSION_OPTION}="$VERSION"' if version else f" -U{VERSION_OPTION}") if VERSION_OPTION else ""
    targets = f" --target {shlex.join(TARGETS)}" if TARGETS else ""
    lines = [
        "set -eu",
        f"cmake -S . -B {BUILD} -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/sdl2{chosen} {shlex.join(options)} \\",
        '  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc -Wl,--as-needed"',
        f'cmake --build {BUILD} --parallel "$(nproc)"{targets}',
    ]
    if TEST_PROGRAM:
        program, *arguments = TEST_PROGRAM
        lines.append(f"{BACKGROUND_ENV}=1 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 "
                     f"xvfb-run -a {shlex.join([f'{BUILD}/{program}', *arguments])}")
    stage = STAGE.relative_to(REPO).as_posix()
    for path, name in PROGRAMS.items():
        lines.append(f"strip -o {shlex.quote(f'{stage}/{name}')} {shlex.quote(f'{BUILD}/{path}')}")
        lines.append(f"objdump -p {shlex.quote(f'{BUILD}/{path}')} > {shlex.quote(f'{stage}/{name}.needs')}")
    for path, name in BUILD_FILES.items():
        lines.append(f"cp {shlex.quote(f'{BUILD}/{path}')} {shlex.quote(f'{stage}/{name}')}")
    lines.append(f"cp /opt/sdl2/LICENSE.txt {stage}/{SDL_LICENSE}")
    return "\n".join(lines) + "\n"


def try_steps() -> str:
    launcher = ""
    if LAUNCHER:
        launcher = f"""status=0
timeout 60 xvfb-run -a {shlex.join([f"{PROJECT}/{LAUNCHER[0]}", *LAUNCHER[1:]])} || status=$?
echo "$status" > launcher.exit
"""
    game = shlex.join([f"{PROJECT}/{GAME[0]}", *GAME[1:]])
    return f"""set -eu
export DEBIAN_FRONTEND=noninteractive
if command -v apt-get > /dev/null; then
  apt-get -qq update && apt-get -qq install -y --no-install-recommends xvfb xauth libgl1 libgl1-mesa-dri > /dev/null
else
  dnf -q -y install xorg-x11-server-Xvfb xorg-x11-xauth mesa-libGL mesa-dri-drivers > /dev/null
fi
. /etc/os-release && echo "$PRETTY_NAME, $(ldd --version | head -n 1)"
cd /try && tar xzf /archive.tar.gz
export SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 {BACKGROUND_ENV}=1
{launcher}status=0
timeout 300 xvfb-run -a {game} "$@" || status=$?
echo "$status" > game.exit
chown -R "$OWNER" /try
"""


def owner() -> str:
    return "0:0" if machine.WINDOWS else f"{os.getuid()}:{os.getgid()}"


def clean_folder(folder: Path) -> None:
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)


def needs(dump: str) -> tuple[list[str], tuple[int, ...]]:
    """Libraries and the newest glibc that a program asks for, from "objdump -p"."""
    words = dump.split()
    libraries = [after for word, after in zip(words, words[1:]) if word == "NEEDED"]
    versions = [tuple(map(int, word[6:].split("."))) for word in words
                if word.startswith("GLIBC_") and word[6:].replace(".", "").isdigit()]
    return libraries, max(versions, default=(0,))


def pack(stage: Path, repo: Path, archive: Path) -> None:
    """The archive: programs, BUILD_FILES and the SDL2 licence from stage, FILES and FOLDERS from repo, all in one
    folder PROJECT. The same input gives the same bytes."""
    sources = {name: stage / name for name in (*PROGRAMS.values(), *BUILD_FILES.values(), SDL_LICENSE)}
    sources |= {Path(file).name: repo / file for file in FILES}
    for folder, pattern in FOLDERS.items():
        found = sorted((repo / folder).glob(pattern))
        if not found:
            sys.exit(f"missing for the archive: {repo / folder / pattern}")
        sources |= {f"{folder}/{path.name}": path for path in found}
    missing = [str(path) for path in sources.values() if not path.is_file()]
    if missing:
        sys.exit("missing for the archive: " + ", ".join(missing))

    def entry(name: str, mode: int) -> tarfile.TarInfo:
        info = tarfile.TarInfo(name)  # owner 0 and time 0 are the defaults
        info.mode = mode
        return info

    archive.parent.mkdir(parents=True, exist_ok=True)
    with archive.open("wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as packed, \
            tarfile.open(fileobj=packed, mode="w") as tar:
        for name in (PROJECT, *(f"{PROJECT}/{folder}" for folder in FOLDERS)):
            folder = entry(name, 0o755)
            folder.type = tarfile.DIRTYPE
            tar.addfile(folder)
        for name, path in sorted(sources.items()):
            data = path.read_bytes()
            info = entry(f"{PROJECT}/{name}", 0o755 if name in PROGRAMS.values() else 0o644)
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))


def build(version: str | None) -> None:
    if not version and VERSION_FROM_PROJECT:
        version = project_version((REPO / "CMakeLists.txt").read_text(encoding="utf-8"))
    clean_folder(STAGE)
    run("docker", "build", "-t", IMAGE, REPO / "tools/linux")
    run("docker", "run", "--rm", "--init", "--user", owner(), "-e", "HOME=/tmp", "-e", f"VERSION={version or ''}",
        "-v", f"{REPO}:/src", "-w", "/src", IMAGE, "sh", "-c", build_steps(version),
        failure="build in the container failed")
    for name in PROGRAMS.values():
        libraries, glibc = needs((STAGE / f"{name}.needs").read_text(encoding="utf-8"))
        print(f"{name}: glibc {'.'.join(map(str, glibc))}, {', '.join(libraries)}")
        if glibc > NEWEST_GLIBC or any("SDL" in lib or "stdc++" in lib for lib in libraries):
            sys.exit(f"{name} needs more than an old system has")
    archive = archive_path()
    pack(STAGE, REPO, archive)
    print(f"{archive}, {archive.stat().st_size / 1e6:.1f} MB, version {version or 'dev'}")
    print(f"SHA256 {hashlib.sha256(archive.read_bytes()).hexdigest()}")


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def picture(args: tuple[str, ...], folder: Path) -> Path | None:
    """The file in folder that a start writes its picture to: the argument below /try."""
    return next((folder / arg.removeprefix("/try/") for arg in args if arg.startswith("/try/")), None)


def try_problems(folder: Path, with_data: bool) -> list[str]:
    """What is wrong with the starts whose files lie in folder."""
    log = read(folder / PROJECT / LOG)
    game_exit = read(folder / "game.exit").strip()
    problems = []
    if LAUNCHER:
        shot = picture(LAUNCHER, folder)
        if read(folder / "launcher.exit").strip() != "0" or (shot and not shot.is_file()):
            problems.append("the launcher did not draw its window")
    if READY not in log:
        problems.append(f"the log of the game lacks {READY!r}")
    if with_data:
        shot = picture(GAME, folder)
        if game_exit != "0" or (shot and not shot.is_file()):
            problems.append("the game drew no picture")
    elif game_exit != str(MISSING_EXIT) or MISSING.upper() not in log.upper():
        problems.append("the game did not stop with the reason")
    return problems


def try_archive(image: str, data: Path | None) -> None:
    archive = archive_path()
    if not archive.is_file():
        sys.exit(f"no archive at {archive}, build it first")
    clean_folder(TRY)
    game = ["-v", f"{data.resolve()}:/game:ro"] if data else []
    run("docker", "run", "--rm", "--init", "-e", f"OWNER={owner()}", "-v", f"{archive}:/archive.tar.gz:ro",
        "-v", f"{TRY}:/try", *game, image, "sh", "-c", try_steps(), "try", *(DATA_ARGS if data else ()),
        failure=f"{image}: container failed")
    log = TRY / PROJECT / LOG
    print(read(log) or f"no {LOG}")
    problems = try_problems(TRY, data is not None)
    if problems:
        sys.exit(f"{image}: " + ", ".join(problems))
    print(f"{image}: the programs start")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = p.add_subparsers(dest="command", required=True)
    b = commands.add_parser("build")
    b.add_argument("--version", help="without it see VERSION_FROM_PROJECT")
    t = commands.add_parser("try")
    t.add_argument("--image", default="debian:12")
    t.add_argument("--data", type=Path)
    o = p.parse_args(argv)
    if o.command == "build":
        build(o.version)
    else:
        try_archive(o.image, o.data)


if __name__ == "__main__":
    main()
