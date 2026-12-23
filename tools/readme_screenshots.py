#!/usr/bin/env python3
"""The README's pictures of flight: the same moments as in 1996 and enhanced.

The same steps are flown twice through the agent's interface (docs/agent.md):
in the game's own software picture at its best, 640 x 480 (it comes set to
320 x 400), and in widescreen on the graphics card with a texture pack. A replay repeats, so each pair is one
moment. The pictures show the game's art: docs/screenshots/README.md says on
what terms they are in the repository.

    python3 tools/readme_screenshots.py --host build-linux/hellbender --pack hd

Needs Pillow. A machine without a graphics card can draw them too, slowly,
with HLE_GPU_ANY=1 and Mesa's software Vulkan.
"""
import argparse
import os
import re
import sys
import tempfile

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ohb_agent import Game

GO, FIRE = ["accelerate"], ["accelerate", "fire"]
# Each picture: its name, its mission, and what is flown before it, as (milliseconds, buttons, turn, pitch).
TURN_IN = [(300, [], 0, 0), (1500, GO, .3, 0), (1500, FIRE, -.35, -.1)]
PICTURES = (("morbos", 1, TURN_IN), ("iowah", 6, TURN_IN), ("chimera", 12, [(300, [], 0, 0)]))


def take(game, out, ending):
    game.step(6000)
    for name, mission, flight in PICTURES:
        if mission > 1:
            game.go_to_mission(mission)
        game.step(1500)
        game.step(200, tap=["change_view"])              # from the cockpit to behind the ship
        for milliseconds, buttons, turn, pitch in flight:
            game.step(milliseconds, buttons, turn=turn, pitch=pitch)
        width, height, _, pixels = game.image()
        path = os.path.join(out, name + ending)
        Image.frombytes("RGB", (width, height), pixels).save(path, quality=88, subsampling=0)
        ship = game.state()["ship"]
        print(f"{path}: {width}x{height}, {os.path.getsize(path)} bytes, ship at {ship['x']}, {ship['y']}, {ship['z']}", flush=True)
        for _ in range(2):                               # round to the cockpit again
            game.step(200, tap=["change_view"])


def best_original(ini, folder):
    """A copy of these settings with the game's largest picture, 640 x 480."""
    with open(ini, "rb") as f:
        text = f.read()
    text, n = re.subn(rb"(?m)^(preferredDisplay\s*=\s*)\d+", rb"\g<1>2", text)   # 1 is 320 x 400 (docs/renderer.md)
    if not n:
        sys.exit(f"{ini} has no preferredDisplay")
    path = os.path.join(folder, "HELLBEND.INI")
    with open(path, "wb") as f:
        f.write(text)
    return path


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--host", default=os.path.join(root, "build-linux", "hellbender"))
    ap.add_argument("--game", default=os.path.join(root, "game"))
    ap.add_argument("--ini", help="a HELLBEND.INI to fly with, in place of the game folder's")
    ap.add_argument("--pack", default="hd", help="the texture pack: a name, or a folder")
    ap.add_argument("--out", default=os.path.join(root, "docs", "screenshots"))
    ap.add_argument("--only", choices=("1996", "enhanced"))
    a = ap.parse_args()
    ini = a.ini or os.path.join(a.game, "system", "HELLBEND.INI")
    if a.only != "enhanced":
        with tempfile.TemporaryDirectory() as folder, Game(a.host, a.game, ini=best_original(ini, folder)) as game:
            take(game, a.out, "-1996.png")
    if a.only != "1996":
        with Game(a.host, a.game, mode="wide", ini=a.ini, size=(1920, 1080), gpu=True, antialias=8, textures=a.pack) as game:
            take(game, a.out, ".jpg")


if __name__ == "__main__":
    main()
