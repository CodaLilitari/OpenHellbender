"""Fly with texture packs on the graphics card and compare the pictures (docs/textures.md).

    python3 tools/test_texture_pack.py HOST [GAME] [--ini FILE]

A pack of the game's own texels has to give the same picture as no pack, to the
last bit, and no pack may change the game itself. Any Vulkan will do, also one
in software (HLE_GPU_ANY=1). The packs are made from your game, in a temporary
folder.
"""
import argparse
from pathlib import Path
import tempfile

from ohb_agent import Game
from textures import SIDE, Art, export, png

ROOT = Path(__file__).resolve().parents[1]
SIZE = (640, 360)


def fly(args, textures, mission):
    """The pictures of a short flight, the game's data after it, and what the program said of its textures."""
    with Game(args.host, args.game, mode="wide", ini=args.ini, size=SIZE, gpu=True, antialias=1, textures=textures) as game:
        game.step(6000)
        if mission > 1:
            game.go_to_mission(mission)
        pictures = []
        for turn, pitch in ((0.3, 0.0), (-0.5, 0.2), (0.0, -0.3)):
            data = game.step(900, ["accelerate", "fire"], turn=turn, pitch=pitch)["data_hash"]
            pictures.append(game.image()[3])
        log = game.log(400)
        if "[gpu]" not in log or "[gpu] no " in log:
            raise SystemExit("There is no graphics card to test with (HLE_GPU_ANY=1 lets a Vulkan in software draw)")
        return pictures, data, [line for line in log.splitlines() if line.startswith("[textures]")]


def apart(a, b):
    """The largest difference between two pictures, and the share of their values that differ by more than 8."""
    steps = [abs(x - y) for x, y in zip(a, b)]
    return max(steps), sum(s > 8 for s in steps) / len(steps)


def purity(pictures, channel):
    """The share of the pixels in which one colour alone shines."""
    count = hits = 0
    for data in pictures:
        for i in range(0, len(data), 3):
            pixel = data[i:i + 3]
            count += 1
            hits += pixel[channel] > 24 and sum(pixel) - pixel[channel] < pixel[channel]
    return hits / count


def flat(folder, names, colour):
    folder.mkdir(parents=True, exist_ok=True)
    data = png(SIDE, SIDE, *(bytes([c]) * (SIDE * SIDE) for c in colour))
    for name in names:
        (folder / f"{name.lower()}.PNG").write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("host", type=Path)
    parser.add_argument("game", type=Path, nargs="?", default=ROOT / "game")
    parser.add_argument("--ini", type=Path)
    args = parser.parse_args()
    art = Art(args.game)
    with tempfile.TemporaryDirectory(prefix="ohb-packs-") as temp:
        temp = Path(temp)
        export(art, temp / "same", [], True)
        for mission in (1, 4):
            smooth = fly(args, "smooth", mission)
            same = fly(args, temp / "same", mission)
            assert same[2] and "pictures" in same[2][0], same[2]
            assert smooth[1] == same[1], "a pack changed the game"
            assert smooth[0] == same[0], [apart(a, b) for a, b in zip(smooth[0], same[0])]
            print(f"mission {mission}: a pack of the game's own texels, the same {len(same[0])} pictures, data {same[1]}")
            if mission == 1:
                game = fly(args, "game", mission)
                assert game[1] == smooth[1] and all(a != b for a, b in zip(game[0], smooth[0]))
                print("the game's own way, the same data, other pictures:", [f"{apart(a, b)[1]:.2%}" for a, b in zip(game[0], smooth[0])])

        # Mission 2 is the level MORBOS2, of the world MORBOS: red for all, green for the world, blue for the level.
        level = [n for n in art.names if "MORBOS2" in art.levels_of(n)]
        flat(temp / "red", level, (255, 0, 0))
        flat(temp / "green", level, (255, 0, 0)), flat(temp / "green" / "Morbos", level, (0, 255, 0))
        flat(temp / "blue", level, (255, 0, 0)), flat(temp / "blue" / "morbos", level, (0, 255, 0))
        flat(temp / "blue" / "MORBOS2", level, (0, 0, 255)), flat(temp / "blue" / "hoth", level, (255, 255, 255))
        before = fly(args, "smooth", 2)
        for channel, pack in enumerate(("red", "green", "blue")):
            pictures, data, _ = fly(args, temp / pack, 2)
            usual, now = purity(before[0], channel), purity(pictures, channel)
            assert data == before[1] and now > usual + 0.2, (pack, usual, now)
            print(f"mission 2, {pack}: {usual:.1%} of the picture before, {now:.1%} with the pack")
    print("test_texture_pack: all checks passed")


if __name__ == "__main__":
    main()
