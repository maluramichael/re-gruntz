"""Tries the fresh build right at the spot it is about (level jump, autopilot leg), without menu and intro. The spots are
in tools/try.txt. Without a name you get the list.

    uv run --no-project python -I tools/try.py                  list, then type a number or a name
    uv run --no-project python -I tools/try.py level13          starts it
    uv run --no-project python -I tools/try.py level13 --shot   unseen: a picture to .local/shots after some seconds, then ends
    uv run --no-project python -I tools/try.py alle             every spot at once, each in its window

--card 3751 also puts the pictures into ~/.claude/screenshots/re-gruntz/<card>/.
Template: re-sacredgold tools/try.ps1 (handbook 29).
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from machine import REPO, WINDOWS

SHOT_LIMIT_S = 120
# Elsewhere tools/build-mac.sh builds, and the game data is where that script looks for it.
PROGRAM = REPO / (".local/bin/gruntz.exe" if WINDOWS else ".local/bin-mac/gruntz")
GAME = REPO / ".local/game" if WINDOWS else Path(os.environ.get("GRUNTZ_GAME_DIR") or Path.home() / "Games/gruntz")


def spots() -> dict[str, tuple[str, list[str]]]:
    """Name to description and switches."""
    found = {}
    for line in (REPO / "tools/try.txt").read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            name, text, switches = line.split("|")[:3]
            found[name] = (text, switches.split())
    return found


def choose(known: dict) -> str:
    for number, (name, (text, _)) in enumerate(known.items(), 1):
        print(f"{number}  {name:<10} {text}")
    print("   alle       all at once")
    pick = input("number or name: ").strip()
    return list(known)[int(pick) - 1] if pick.isdigit() and 0 < int(pick) <= len(known) else pick


def start(name: str, switches: list[str], shot: bool, card: str) -> None:
    command = [str(PROGRAM), "-data", str(GAME), *switches]
    if not shot:
        os.environ.pop("GRUNTZ_BACKGROUND", None)
        subprocess.Popen(command, cwd=PROGRAM.parent)
        return
    os.environ["GRUNTZ_BACKGROUND"] = "1"
    picture = REPO / f".local/shots/try-{name}.bmp"
    picture.parent.mkdir(parents=True, exist_ok=True)
    command += ["-shot", picture.as_posix(), "-shot-at", "3"]
    try:
        code = subprocess.run(command, cwd=PROGRAM.parent, timeout=SHOT_LIMIT_S).returncode
    except subprocess.TimeoutExpired:
        sys.exit(f"try: stopped after {SHOT_LIMIT_S} s")
    print(f"picture: {picture.as_posix()} (exit {code})")
    if card:  # keep the proofs per card
        keep = Path.home() / ".claude/screenshots/re-gruntz" / card
        keep.mkdir(parents=True, exist_ok=True)
        shutil.copy2(picture, keep)


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("name", nargs="?")
    p.add_argument("--shot", action="store_true")
    p.add_argument("--card", default="")
    o = p.parse_args(argv)
    known = spots()
    name = o.name or choose(known)
    if name != "alle" and name not in known:
        sys.exit(f"try: unknown spot '{name}' (list: tools/try.py)")
    for spot in known if name == "alle" else [name]:
        start(spot, known[spot][1], o.shot, o.card)


if __name__ == "__main__":
    main()
