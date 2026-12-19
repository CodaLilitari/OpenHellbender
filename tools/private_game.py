"""Stage an isolated replay install. Leave the source, saves and settings alone."""
import shutil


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
