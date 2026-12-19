"""Stage an isolated replay install. Leave the source, saves and settings alone."""
import shutil


SPAN_REPLAYS = {"campaign": 666, "flight": 1272}


def span_inputs(replay):
    """Fixed software replay scripts, shared by the CLI and MCP checks."""
    if replay == "campaign":
        for t in range(20, SPAN_REPLAYS[replay] - 4, 28):
            yield "--type"
            yield f"IMSTUCK@{t}"
        return
    if replay != "flight":
        raise ValueError("Unknown span replay")
    for mission in range(23):
        base = 55 * mission
        turn, counter = (0x25, 0x27) if mission % 2 else (0x27, 0x25)
        for key, second, hold in ((0x58, 7, 16000), (turn, 7, 5000), (0x20, 11, 8800),
                                  (0x26, 15, 1400), (counter, 18, 4500), (0x28, 23, 1700),
                                  (0x5A, 25, 4900), (0x20, 29, 5300)):
            yield "--key"
            yield f"0x{key:02X}@{base + second}:{hold}"
        yield "--type"
        yield f"IMSTUCK@{base + 42}"


def stage(source, ini, game, movies=False):
    if any((p / ".git").exists() for p in game.resolve().parents):
        raise ValueError("Set TMPDIR to scratch space outside a checkout")
    (game / "system").mkdir(parents=True)
    (game / "data").mkdir()
    for name in ("HELLBEND.EXE", "SMACKW32.DLL", "system/GAME.POD",
                 "system/STARTUP.POD", "system/HELLBEND.INF"):
        shutil.copyfile(source / name, game / name)
    shutil.copyfile(ini, game / "system/HELLBEND.INI")
    if movies:
        story = game / "system/Story"
        story.mkdir()
        for path in (source / "system/Story").iterdir():
            if path.is_file() and path.suffix.lower() == ".smk":
                shutil.copyfile(path, story / path.name)
