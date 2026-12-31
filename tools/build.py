"""Builds gruntz.exe, gruntz_test.exe, re-gruntz-setup.exe and re-gruntz-launcher.exe (Release, Win32, v141_xp) to
.local/bin and runs the test (Windows). macOS: tools/build-mac.sh.

    uv run --no-project python -I tools/build.py [--no-test] [--game <folder>] [--version 0.1.0]
                                                 [--build-timeout 1800] [--test-timeout 2400] [--filter <part>]

--version sets the version number in the setup (docs/installer.md), without it the last one stays. Build and test run
have an outer time limit in seconds: then the whole process tree ends, for the test with the name of the hanging case.
The limit of the test run is above the time limit per case (tests/main.cpp, 1800 s). --filter runs only the cases whose
name contains <part>, for the loop after a change; such a run writes no test-results.json, so tools/progress.py and the
pre-push hook still need a full run.
Needs Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)".
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_names
import machine
from machine import REPO, run

BUILT = ("app/Release/gruntz.exe", "tests/Release/gruntz_test.exe", "setup/Release/re-gruntz-setup.exe",
         "launcher/Release/re-gruntz-launcher.exe")


def kill_tree(process: subprocess.Popen) -> None:
    subprocess.run(["taskkill", "/t", "/f", "/pid", str(process.pid)], capture_output=True)


def limited(what: str, seconds: float, command: list, lines: bool = False) -> None:
    """Runs a program and ends it with its children after `seconds`. lines reads the output along and remembers the last
    test case ("== name"). Not for the build: MSBuild nodes that live on inherit the pipe, it never ends."""
    pipe = {"stdout": subprocess.PIPE, "encoding": "utf-8", "errors": "replace"} if lines else {}
    last, timed_out = "", False
    with subprocess.Popen([str(part) for part in command], cwd=REPO, **pipe) as process:
        def stop() -> None:
            nonlocal timed_out
            timed_out = True
            kill_tree(process)

        timer = threading.Timer(seconds, stop)
        timer.start()
        try:
            for line in process.stdout or ():
                print(line, end="")
                if line.startswith("== "):
                    last = line[3:].rstrip()
            process.wait()
        finally:
            timer.cancel()
            if process.poll() is None:  # Ctrl+C too
                kill_tree(process)
    if timed_out:
        sys.exit(f"{what} stopped after {seconds:g} s (outer time limit)" + (f", hangs in: {last}" if last else ""))
    if process.returncode == 124 and last:
        sys.exit(f"{what}: time limit per case exceeded in {last}")
    if process.returncode:
        sys.exit(f"{what} failed, exit code {process.returncode}")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-test", action="store_true")
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--version")
    p.add_argument("--build-timeout", type=float, default=1800, metavar="SECONDS")
    p.add_argument("--test-timeout", type=float, default=2400, metavar="SECONDS")
    p.add_argument("--filter", default="", metavar="PART", help="only the test cases whose name contains PART")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("only for Windows: Visual Studio builds the XP programs; on a Mac sh tools/build-mac.sh -t")
    check_names.main()  # the same type name in two headers stops here (handbook 17)
    # Game data: the own .local/game, else the one of the main work tree (work trees have no copy).
    game = o.game.resolve() if o.game else REPO / ".local/game"
    if not o.game and not game.exists():
        game = machine.main_worktree() / ".local/game"
    build, bin_ = REPO / ".local/build", REPO / ".local/bin"

    if not (build / "CMakeCache.txt").is_file():
        run("cmake", "-S", REPO, "-B", build, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
            failure="CMake configuration failed")
    if o.version:
        done = subprocess.run(["cmake", "-S", str(REPO), "-B", str(build), f"-DGRUNTZ_VERSION={o.version}"],
                              stdout=subprocess.DEVNULL, cwd=REPO)
        if done.returncode:
            sys.exit("CMake configuration failed")
    limited("build", o.build_timeout, ["cmake", "--build", build, "--config", "Release", "--", "/nologo", "/v:minimal",
                                       "/p:XPDeprecationWarning=false"])

    bin_.mkdir(parents=True, exist_ok=True)
    for exe in BUILT:
        # A running exe (e.g. started by the desktop link of tools/desktop_link.py) is locked.
        try:
            shutil.copy2(build / exe, bin_)
        except PermissionError:
            sys.exit(f"{Path(exe).name} is running and locked: close it, then build again")
    shutil.copytree(REPO / "routes", bin_ / "routes", dirs_exist_ok=True)  # the showcase routes lie beside the exe
    print("built: " + ", ".join((bin_ / Path(exe).name).as_posix() for exe in BUILT))

    if not o.no_test:
        os.environ["GRUNTZ_BACKGROUND"] = "1"  # the test always runs in the background mode (handbook 18)
        limited("gruntz_test", o.test_timeout, [bin_ / "gruntz_test.exe", game, *([o.filter] if o.filter else [])],
                lines=True)


if __name__ == "__main__":
    main()
