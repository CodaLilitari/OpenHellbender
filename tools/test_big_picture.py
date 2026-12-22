"""Fly in the cockpit and hold the card's big picture against the game's own (docs/direct3d.md, On the graphics card).

    python3 tools/test_big_picture.py HOST [GAME] [--ini FILE]

Above and below the 3D view all is the game's drawing: the cockpit, the
instruments, the text. Each of its pixels has to be there at its place, over
just the area it scales to, with nothing left of an earlier frame. Any Vulkan
will do, also one in software (HLE_GPU_ANY=1).
"""
import argparse
from pathlib import Path

from ohb_agent import Game

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 640, 480                 # the game's own picture
VIEW = range(52, 360)                    # its rows that the 3D reaches, in the cockpit: under the last three of them too
# Mode, size, scaling, and how many of the pixels may differ: the compass's needle and horizon are 3D too, so their edges
# are finer in the big picture, and what is right beside them is laid there by whole pixels.
RUNS = (("d3d", (1280, 960), "sharp", 0.0003), ("wide", (1920, 1080), "sharp", 0.0015), ("wide", (1920, 1080), "nearest", 0.0003))


def shares(small, large, whole):
    """For each pixel of a row of `large`: the ones of `small` that it covers, and how much of it each of them has."""
    out = []
    for at in range(large):
        left, right = at * small, (at + 1) * small                   # in steps of which one of `small` is `large` wide
        touched = range(left // large, (right - 1) // large + 1)
        out.append([(touched[-1], 1.0)] if whole else
                   [(t, (min(right, (t + 1) * large) - max(left, t * large)) / small) for t in touched])
    return out


def strays(own, big, width, height, whole):
    """The share of the big picture's pixels, outside the view, that are not what the game's own picture makes them."""
    across, down = shares(WIDTH, width, whole), shares(HEIGHT, height, whole)
    lines, wrong, count = {}, 0, 0
    for y, parts in enumerate(down):
        if any(t in VIEW for t, _ in parts):
            continue
        for t, _ in parts:
            if t not in lines:
                row = own[t * WIDTH * 3:(t + 1) * WIDTH * 3]
                lines[t] = [sum(w * row[3 * x + c] for x, w in pixel) for pixel in across for c in range(3)]
        want = [sum(w * v for w, v in zip((w for _, w in parts), values)) for values in zip(*(lines[t] for t, _ in parts))]
        have = big[y * width * 3:(y + 1) * width * 3]
        far = [abs(a - b) > 8 for a, b in zip(want, have)]           # a step of the game's 16 bits: its own needle's colour
        wrong += sum(far[i] or far[i + 1] or far[i + 2] for i in range(0, len(far) - 9, 3))     # the last column has a mend
        count += width
    return wrong / count


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("host", type=Path)
    parser.add_argument("game", type=Path, nargs="?", default=ROOT / "game")
    parser.add_argument("--ini", type=Path)
    args = parser.parse_args()
    for mode, size, scale, limit in RUNS:
        width, height = size[1] * 4 // 3, size[1]
        with Game(args.host, args.game, mode=mode, ini=args.ini, size=size, gpu=True, antialias=1, extra=("--scale", scale)) as game:
            game.step(6000)
            log = game.log(400)
            if "[gpu]" not in log or "[gpu] no " in log:
                raise SystemExit("There is no graphics card to test with (HLE_GPU_ANY=1 lets a Vulkan in software draw)")
            found = []
            for turn, pitch in ((0.8, 0.2), (-0.7, -0.1), (0.4, 0.3), (-0.9, 0.0)):
                game.step(500, ["accelerate"], turn=turn, pitch=pitch)
                big = game.image(crop=((size[0] - width) // 2, 0, width, height))
                assert big[:3] == (width, height, "enhanced"), big[:3]
                found.append(strays(game.image(enhanced=False)[3], big[3], width, height, scale == "nearest"))
            text = f"{size[0]} x {size[1]}, {height / HEIGHT:g} to one, {scale}: " + ", ".join(f"{f:.3%}" for f in found)
            assert max(found) <= limit, text
            print(text, "of the pixels are not the game's", flush=True)
    print("test_big_picture: all checks passed")


if __name__ == "__main__":
    main()
