"""The game's textures as PNG files, for making a texture pack (docs/textures.md).

    python3 tools/textures.py export                     all of them, into textures/original
    python3 tools/textures.py export --out work/rocks "ROCK*" MORBOS01
    python3 tools/textures.py check "textures/my pack"   what a pack has, and what the game cannot use

They are the game's art: for your own copy of the game, not to pass on or commit.
"""
import argparse
from collections import defaultdict
from fnmatch import fnmatch
from pathlib import Path
import re
import struct
import sys
import zlib

SIDE = 64                                # texels, of every texture the graphics card gets
LEVEL_COLOURS = range(224, 256)          # 16 that a world's palette has of its own, and 16 of the level's sky
TOO_LARGE, HALVED = 4096, 1024           # src/portable/textures.c
# These have a palette by their name that is not theirs: they are in the level's colours already, and in its colours
# they are noise (src/replace/00489C10_texture_size_load.c, which has the same list; tools/test_own_colours.py).
NOT_THEIR_PALETTE = re.compile(r"(MS|TR)TEAM\d\d|ENCA\d{4}|BACK2|EXP1")
NAMED = re.compile(rb"[\w\-~!#$%&()'@^`{}]{1,12}\.\w{3}")
WITHOUT_NAMES = (".RAW", ".ACT", ".MAP", ".SMK", ".WAV", ".MOD", ".CLR", ".LTE", ".CL0", ".CL1", ".CL2",
                 ".RA0", ".RA1", ".RA2", ".RA3", ".RA4", ".RA5")


def find(folder, *names):
    """folder/names, in whatever case they are on this disk."""
    for name in names:
        folder = next((p for p in folder.iterdir() if p.name.lower() == name.lower()), None) if folder.is_dir() else None
        if folder is None:
            raise SystemExit(f"There is no {'/'.join(names)} in the game's folder")
    return folder


def pod(path):
    """The files of one of Terminal Reality's archives: a count, a comment of 80 bytes, then (name, size, offset)."""
    data = path.read_bytes()
    count, = struct.unpack_from("<I", data)
    for i in range(count):
        name, size, at = struct.unpack_from("<32s2I", data, 84 + 40 * i)
        yield name.split(b"\0")[0].decode("latin-1").upper().rsplit("\\", 1)[-1], data[at:at + size]


def pairs(data):
    return [data[i:i + 3] for i in range(0, 768, 3)]


class Art:
    def __init__(self, game):
        self.files = {}
        for name in ("GAME.POD", "STARTUP.POD"):
            for file, data in pod(find(Path(game), "system", name)):
                self.files.setdefault(file, data)
        self.names = sorted(n[:-4] for n, d in self.files.items() if n.endswith(".RAW") and len(d) == SIDE * SIDE)
        self.names.remove("SHADOW")              # the game draws the ship's into it, anew for each frame
        self.worlds, self.palettes = {}, {}      # by level: its world, which is its palette's name; its 256 colours
        for name, data in self.files.items():
            if name.endswith(".LVL"):
                lines = [line.strip().upper() for line in data.decode("latin-1").splitlines()]
                level, colours = name[:-4], pairs(self.files[lines[4]])
                self.worlds[level] = lines[4][:-4]
                if lines[10].endswith(".RAW"):          # a sky of clouds brings its colours; one of stars does not
                    colours[240:] = pairs(self.files[lines[11]])[192:208]
                self.palettes[level] = colours
        self.levels = sorted(self.worlds)
        self._named, self._seen = {}, None
        self.see_through = self._see_through()

    def named(self, file):
        """The game's files that one of them names."""
        if file not in self._named:
            text = b"" if file.endswith(WITHOUT_NAMES) else self.files[file]
            self._named[file] = {n for n in (m.decode("latin-1").upper() for m in NAMED.findall(text)) if n in self.files}
        return self._named[file]

    def _see_through(self):
        """The textures the game draws see-through where they are 0. In a model, those on its faces of command 15. In no
        model, those that no file names: the program puts them up itself, for its effects. It draws all others solid."""
        faces = defaultdict(set)
        for file in self.files:
            if file.endswith(".BIN"):
                data = self.files[file]
                word = struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4])
                for i in range(5, len(word) - 7):       # a display list's command 13, a texture, or 29, some in turn
                    names = ()
                    if word[i] == 13 and not word[i + 1]:
                        names, then = [4 * i + 8], i + 6
                    elif word[i] == 29 and not word[i + 1] and 0 < word[i + 2] < 100:
                        names, then = [4 * i + 28 + 32 * k for k in range(word[i + 2])], i + 7 + 8 * word[i + 2]
                    for at in names:
                        name = data[at:at + 16].split(b"\0")[0].decode("latin-1").upper()
                        if name.endswith(".RAW") and then < len(word):
                            faces[name].add(word[then])
        named = set().union(*(self.named(file) for file in self.files))
        return {n for n in self.names if (15 in faces[n + ".RAW"] if n + ".RAW" in faces else n + ".RAW" not in named)}

    def levels_of(self, name):
        """Where a texture can turn up: the levels that name it, or name a model or a list that does."""
        if self._seen is None:
            self._seen = defaultdict(set)
            for level in self.levels:
                reached, todo = {level + ".LVL"}, [level + ".LVL"]
                while todo:
                    new = {n for n in self.named(todo.pop()) - reached if not n.endswith(".LVL")}
                    reached |= new
                    todo += new
                for file in reached:
                    self._seen[file].add(level)
        return sorted(self._seen.get(name + ".RAW") or self.levels)

    def own_palette(self, name):
        """Whether a texture was drawn with 256 colours of its own."""
        return name + ".ACT" in self.files and not NOT_THEIR_PALETTE.fullmatch(name)

    def fitted(self, name, level):
        """Which of the world's colours the game takes for each value of a texture with a palette of its own."""
        near = self.files[self.worlds[level] + ".MAP"]
        return bytes(near[r >> 3 << 10 | g >> 3 << 5 | b >> 3] for r, g, b in pairs(self.files[name + ".ACT"]))

    def picture(self, name, level, shown=False):
        """(red, green, blue, alpha), a byte a texel, as this level has it. shown: in the colours the game has for it."""
        data, own = self.files[name + ".RAW"], self.own_palette(name)
        colours = pairs(self.files[name + ".ACT"]) if own and not shown else self.palettes[level]
        index = self.fitted(name, level) if own else bytes(range(256))
        if shown:                        # 15 bits a texel on the card, and nothing where it is see-through
            colours = [bytes((c >> 3) * 255 // 31 + ((c >> 3) * 255 % 31 > 15) for c in colours[i]) if i else bytes(3) for i in index]
        elif own:
            colours = [c if i else bytes(3) for c, i in zip(colours, index)]
        channels = [data.translate(bytes(c[k] for c in colours)) for k in range(3)]
        return (*channels, data.translate(bytes(0 if not i and name in self.see_through else 255 for i in index)))


def spread(red, green, blue, alpha):
    """The colours carried on a little way under what is see-through, so that scaling up leaves no dark rims."""
    texel = list(zip(red, green, blue))
    known = bytearray(alpha)
    edge = [i for i in range(SIDE * SIDE) if not alpha[i]]
    for _ in range(8):
        new = {}
        for i in edge:
            x, y = i % SIDE, i // SIDE
            near = [texel[v * SIDE + u] for u, v in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
                    if 0 <= u < SIDE and 0 <= v < SIDE and known[v * SIDE + u]]
            if near:
                new[i] = tuple(sum(c) // len(near) for c in zip(*near))
        if not new:
            break
        for i, colour in new.items():
            texel[i], known[i] = colour, 255
        edge = [i for i in edge if i not in new]
    return [bytes(c) for c in zip(*texel)]


def png(width, height, *channels):
    """A PNG file of three or four channels, a byte a pixel each."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    n = len(channels)
    pixels = bytearray(width * height * n)
    for k, channel in enumerate(channels):
        pixels[k::n] = channel
    rows = b"".join(b"\0" + pixels[y * width * n:(y + 1) * width * n] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2 if n == 3 else 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def pictures(art, names, shown=False):
    """(file, the four channels) of each: one for all levels, and more for a world or a level with other colours for it."""
    for name in names:
        levels, own = art.levels_of(name), art.own_palette(name)
        if not (shown if own else any(i in LEVEL_COLOURS for i in art.files[name + ".RAW"])):
            levels = levels[:1]
        looks = {level: art.picture(name, level, shown) for level in levels}
        usual = max(looks.values(), key=list(looks.values()).count)
        yield name + ".png", usual
        for world in sorted({art.worlds[level] for level in levels}):
            here = {level: look for level, look in looks.items() if art.worlds[level] == world}
            if len(set(here.values())) == 1:
                here = {world: next(iter(here.values()))}
                if here[world] == usual:
                    continue
            for folder, look in here.items():
                yield f"{folder}/{name}.png", look


def export(art, out, wanted, shown):
    names = [n for n in art.names if not wanted or any(fnmatch(n, w.upper().removesuffix(".RAW").removesuffix(".PNG")) for w in wanted)]
    if not names:
        raise SystemExit("The game has no texture of that name")
    count = new = 0
    for file, (red, green, blue, alpha) in pictures(art, names, shown):
        path = out / file
        path.parent.mkdir(parents=True, exist_ok=True)
        solid = all(alpha)
        colours = (red, green, blue) if solid or shown else spread(red, green, blue, alpha)
        data = png(SIDE, SIDE, *colours, *(() if solid else (alpha,)))
        count += 1
        if not path.is_file() or path.read_bytes() != data:      # the others keep their date: tools/upscale.py goes by it
            path.write_bytes(data)
            new += 1
    print(f"{count} pictures of {len(names)} textures in {out}, {new} of them new or changed")


def check(art, pack):
    """What the program will make of a pack (src/portable/textures.c)."""
    known, covered, odd, count = set(art.names), set(), [], 0
    for path in sorted(p for p in pack.rglob("*") if p.is_file() and not p.name.startswith(".")):
        parts, name = path.relative_to(pack).parts, path.stem.upper()
        with path.open("rb") as file:
            head = file.read(26)
        at = [n for n in art.levels if parts[0].upper() in (n, art.worlds[n])] if parts[1:] else art.levels_of(name)
        why = None
        if path.suffix.lower() != ".png" or head[:8] != b"\x89PNG\r\n\x1a\n" or len(head) < 26:
            why = "not a PNG file"
        elif len(parts) > 2 or len(parts) == 2 and not at:
            why = f"the folder is not a level or a world: {', '.join(sorted({*art.levels, *art.worlds.values()}))}"
        elif name not in known:
            why = "the game has no texture of this name"
        else:
            width, height, _, kind = struct.unpack(">2I2B", head[16:26])
            count += 1
            covered.add(name)
            if width > TOO_LARGE or height > TOO_LARGE:
                why = f"{width} x {height} is too large: at most {TOO_LARGE} a side"
            elif width != height:
                why = f"{width} x {height}: the game's are square, so it will be stretched"
            elif width > HALVED:
                why = f"{width} x {height}: halved to {HALVED} as it is read"
            elif kind in (0, 2) and 0 in art.picture(name, at[0])[3]:
                why = "no alpha channel, though the game's is see-through in places: the holes will be the game's"
        if why:
            odd.append(f"{path.relative_to(pack)}: {why}")
    print("\n".join(odd[:200]))
    if len(odd) > 200:
        print(f"... and {len(odd) - 200} more")
    print(f"{count} pictures for {len(covered)} of the game's {len(known)} textures; {len(odd)} to look at")


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", type=Path, default=root / "game", help="your game's folder (default: game)")
    does = parser.add_subparsers(dest="does", required=True)
    out = does.add_parser("export", help="write the game's textures as PNG files")
    out.add_argument("--out", type=Path, default=root / "textures" / "original")
    out.add_argument("--as-shown", action="store_true", help="in the game's 256 colours, not a texture's own where it has them")
    out.add_argument("names", nargs="*", metavar="NAME", help="only these; * and ? stand for any letters")
    look = does.add_parser("check", help="look through a pack")
    look.add_argument("pack", type=Path)
    args = parser.parse_args()
    if args.does == "export":
        export(Art(args.game), args.out, args.names, args.as_shown)
    elif args.pack.is_dir():
        check(Art(args.game), args.pack)
    else:
        raise SystemExit(f"There is no folder {args.pack}")


if __name__ == "__main__":
    sys.exit(main())
