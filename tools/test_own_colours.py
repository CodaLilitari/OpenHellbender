"""Does the game show each texture in the colours it was saved in? (docs/textures.md)

    python3 tools/test_own_colours.py HOST [GAME]

250 textures have a palette by their name, an .ACT, and the game fits them from
its colours into the level's. For 58 of them that is wrong: they are in the
level's colours already. This goes by the files first: in the right colours, a
texel is more like its neighbours. The 58 have to be the ones that are smoother
in the level's, and the same in tools/textures.py and the program, whose
texture memory it then reads in mission 6: with the repair, and without it.
"""
from pathlib import Path
import struct
import sys

from ohb_agent import Game
from textures import NOT_THEIR_PALETTE, SIDE, Art, pairs

ROOT = Path(__file__).resolve().parents[1]
RECORDS, RECORD = 0x5D29F0, 76           # `textures` in symbols/hellbender_retail.csv


def roughness(texels, colours):
    """How far neighbours are apart, across and down."""
    channels = [texels.translate(bytes(c[k] for c in colours)) for k in range(3)]
    return sum(abs(a - b) for c in channels for y in range(SIDE) for row in [c[y * SIDE:(y + 1) * SIDE]] for a, b in zip(row, row[1:])) + \
        sum(abs(a - b) for c in channels for a, b in zip(c, c[SIDE:]))


def loaded(game):
    """(name, texels) of the 64 x 64 textures in the renderer's memory: rows 256 bytes apart in a page."""
    records, = game.read((RECORDS, 800 * RECORD))
    for i in range(800):
        name = records[i * RECORD:i * RECORD + 16].split(b"\0")[0].decode("latin-1").upper()
        page, across, down = struct.unpack_from("<i12xi12xi", records, i * RECORD + 28)
        if name.endswith(".RAW") and page:
            at = page + ((down & 0xFFFF00FF) >> 8) + (across >> 16)
            rows, = game.read((at, 256 * (SIDE - 1) + SIDE))
            yield name[:-4], b"".join(rows[256 * y:256 * y + SIDE] for y in range(SIDE))


def in_flight(host, folder, art, mission, original):
    """Which of the game's textures with an .ACT are as saved, and which fitted from its colours into a world's: this
    level's, or an earlier one's for the few that the game keeps from mission to mission."""
    seen = {"as saved": set(), "fitted": set(), "neither": set()}
    worlds = {world: level for level, world in art.worlds.items()}.values()
    with Game(host, folder, lifted="489C10" if original else None) as game:
        game.step(6000)
        game.go_to_mission(mission)
        for name, texels in loaded(game):
            if name + ".ACT" in art.files:
                saved = art.files[name + ".RAW"]
                fitted = {saved.translate(art.fitted(name, level)) for level in worlds}
                if saved not in fitted:         # else there is nothing to tell them apart
                    seen["as saved" if texels == saved else "fitted" if texels in fitted else "neither"].add(name)
    return seen


def main():
    host = Path(sys.argv[1])
    folder = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "game"
    art, failed = Art(folder), 0

    def check(what, good):
        nonlocal failed
        failed += not good
        print("ok  " if good else "FAIL", what, flush=True)

    palettes = [n for n in art.names if n + ".ACT" in art.files]
    listed = {n for n in palettes if NOT_THEIR_PALETTE.fullmatch(n)}
    ratio = {}
    for name in palettes:
        texels = art.files[name + ".RAW"]
        in_level = roughness(texels, art.palettes[art.levels_of(name)[0]])
        ratio[name] = roughness(texels, pairs(art.files[name + ".ACT"])) / max(in_level, 1)
    rough = {n for n in palettes if ratio[n] > 1.01}
    check(f"{len(palettes)} textures have a palette by their name; {len(rough)} are smoother in the level's, "
          f"by {min(ratio[n] for n in rough):.2f} to {max(ratio[n] for n in rough):.2f} times, the others by "
          f"{max(ratio[n] for n in palettes if n not in rough):.2f} at most; the list has these {len(listed)}", rough == listed)

    for original in (False, True):
        seen = in_flight(host, folder, art, 6, original)
        theirs = seen["fitted"] | seen["as saved"]
        good = not seen["neither"] and seen["as saved"] == (set() if original else theirs & listed) and len(theirs & listed) >= 48
        check(f"mission 6, {'as in the original' if original else 'repaired'}: {len(seen['fitted'])} fitted from their palette, "
              f"{len(seen['as saved'])} as saved, {len(seen['neither'])} neither", good)
    print("failed" if failed else "passed")
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())
