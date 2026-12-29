"""Finds a way through all of Old Site, from the first room to the telephone, with every strawberry.

  python route.py FOLDER [--seconds N]

Builds solver.c in FOLDER (which needs a 64-bit gcc for Windows) and runs it for
one room after another, several at once, and keeps the shortest way each time. The
result, FOLDER/route.bin, has the PICO-8's buttons for each tick of the game. If it is
there already, continues it.
"""
import argparse
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SEARCHES = 6
ROOMS = 31
# Object types of common/rooms.c that give a strawberry.
FRUIT_OBJECTS = ("strawberry", "flying berry", "chest", "fake wall")


def build(folder):
    sources = ["bench/oldsite/solver.c", "src/port/common.c", "src/assets/oldsite/common/rooms.c"]
    subprocess.run(["gcc", "-O2", "-std=gnu17", "-DPORT_USES_COMMON", "-DOLD_SITE=1", "-Isrc", "-Isrc/port",
                    "-o", str(folder / "solver.exe"), *sources], cwd=ROOT, check=True)


def search(folder, seconds, needs_fruit):
    """Continue the route by one room. False if no search found the way."""
    route = folder / "route.bin"
    tries = []
    for seed in range(1, SEARCHES + 1):
        path = folder / f"try{seed}.bin"
        shutil.copyfile(route, path)
        tries.append((path, subprocess.Popen([str(folder / "solver.exe"), str(path), str(seed), str(seconds), str(needs_fruit)],
                                             stdout=subprocess.PIPE, text=True)))
    found = []
    for path, process in tries:
        said = process.communicate()[0].strip()
        if process.returncode == 0:
            found.append((path.stat().st_size, said, path))
    if found:
        _, said, path = min(found)
        print(said, f"({len(found)} of {SEARCHES} found a way)", flush=True)
        shutil.copyfile(path, route)
    return bool(found)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--seconds", type=int, default=12)
    options = parser.parse_args()
    folder = options.folder.resolve()
    build(folder)
    (folder / "route.bin").touch()
    done_file = folder / "rooms.txt"
    done = int(done_file.read_text()) if done_file.exists() else 0
    for room in range(done + 1, ROOMS + 1):
        # First with a new strawberry; if there is none to be had, without.
        if not search(folder, options.seconds, 1) and not search(folder, options.seconds, 0):
            raise SystemExit(f"no way out of room {room} was found")
        done_file.write_text(str(room))
    print("the telephone was answered after", (folder / "route.bin").stat().st_size, "ticks")


if __name__ == "__main__":
    main()
