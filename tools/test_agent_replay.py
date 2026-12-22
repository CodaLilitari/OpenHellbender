"""A program that only pauses the game, reads it and looks at it must not change
it, and the same controls must give the same flight however they are cut into
steps. Linux and Windows."""
import argparse
import hashlib
from pathlib import Path
import struct
import sys
import tempfile

if __package__:
    from .ohb_agent import HEAD, PAUSE, PICTURE, PICTURE_ASK, PICTURE_HEAD, READ, SPANS, STEP, STEP_HEAD, Channel, Refused
    from .private_game import stage
    from .trace_compare import compare_frames
else:
    from ohb_agent import HEAD, PAUSE, PICTURE, PICTURE_ASK, PICTURE_HEAD, READ, SPANS, STEP, STEP_HEAD, Channel, Refused
    from private_game import stage
    from trace_compare import compare_frames

MODES = {"software": (), "d3d": ("--direct3d",), "wide": ("--direct3d", "--wide", "--hires", "960x540")}
ACCELERATE, RIGHT, FIRE = 0x58, 0x27, 0x20


def step(ms, frames=0, keys=(), turn=0, letters=b""):
    return STEP_HEAD.pack(ms, frames, turn, 0, 0, 0, 0, 0, len(keys), len(letters)) + \
        struct.pack(f"<{len(keys)}I", *keys) + letters


def start(options, folder, *more, agent=True):
    stage(options.game, options.ini or options.game / "system/HELLBEND.INI", folder / "game")
    args = [str(options.host.resolve()), "--run", "--headless", "--mute", "--start", "new", "--key", "0x0D@3", "--replay",
            "--frame-log", "trace.frames", *MODES[options.mode], *more]
    if options.mode != "software":
        args += ["--no-gpu", "--d3d-log", "batches.log"]
    with (folder / "host.log").open("wb") as log:
        return Channel([*args, *(["--agent"] if agent else [])], folder, None, log)


def refusals(options, folder):
    """Nonsense is refused with a reason, and the game goes on."""
    game = start(options, folder, "--watchdog", "8")
    first = PAUSE.unpack(game.answer(60))
    assert first[0] == 2
    for what, data in ((99, b""), (STEP, b""), (STEP, step(0)), (STEP, step(60001)), (STEP, step(10, 3601)),
                       (STEP, step(10, keys=[0])), (STEP, step(10, keys=[0x158])), (STEP, step(10) + b"x"), (READ, b""),
                       (READ, struct.pack("<2I", 0x10, 4)), (READ, struct.pack("<2I", 0x878350, 32)),
                       (READ, struct.pack("<2I", 0xFFFFFFF0, 32)), (PICTURE, b"x"),
                       (PICTURE, PICTURE_ASK.pack(0, 5000, 0, 0, 0, 0))):
        try:
            game.ask(what, data)
        except Refused as why:
            assert str(why)
        else:
            raise AssertionError(f"accepted: {what} {data!r}")
    assert PAUSE.unpack(game.ask(STEP, step(50)))[1] >= first[1] + 50000
    assert game.close() == 0                    # a closed channel is a normal end


def half_a_message(options, folder):
    game = start(options, folder, "--watchdog", "8")
    game.answer(60)
    game.child.stdin.write(b"x")
    assert game.close() == 1
    game = start(options, folder / "second", "--watchdog", "8")
    game.answer(60)
    game.child.stdin.write(HEAD.pack(STEP, 400) + b"x")
    assert game.close() == 1


def passive(options, folder):
    game = start(options, folder, "--no-pad", "--watchdog", "8", agent=False)
    assert game.child.wait(timeout=300) == 4


def observed(options, folder):
    game = start(options, folder, "--no-pad", "--watchdog", "8")
    first = PAUSE.unpack(game.answer(60))
    for at in (5500, 200, 200):
        state = PAUSE.unpack(game.ask(STEP, step(at), 180))
        assert state[2] > first[2]
        seen = []
        for _ in range(2):
            counts = struct.unpack("<2Q", game.ask(SPANS))
            assert options.mode != "software" or (counts[0] > 0 and counts[1] == 0)
            picture = game.ask(PICTURE, PICTURE_ASK.pack(1, 0, 0, 0, 0, 0))
            w, h, source, full_w, full_h = PICTURE_HEAD.unpack_from(picture)
            assert (w, h) == (full_w, full_h) and len(picture) == PICTURE_HEAD.size + 3 * w * h
            assert (w, h, source) == {"software": (640, 480, 0), "d3d": (640, 480, 1), "wide": (960, 540, 2)}[options.mode]
            small = game.ask(PICTURE, PICTURE_ASK.pack(1, 0, 0, 0, 0, 213))
            assert PICTURE_HEAD.unpack_from(small)[:2] == (213, h * 213 // w)
            part = game.ask(PICTURE, PICTURE_ASK.pack(1, 100, 50, 40, 30, 0))
            rows = picture[PICTURE_HEAD.size:]
            assert part[PICTURE_HEAD.size:] == b"".join(rows[3 * (w * y + 100):3 * (w * y + 140)] for y in range(50, 80))
            data = game.ask(READ, struct.pack("<4I", 0x500000, 0x378360, 0x5B3830, 24))
            assert len(data) == 0x378360 + 24
            seen.append((counts, picture, small, hashlib.sha256(data).digest()))
        assert seen[0] == seen[1]
    game.send(STEP, step(5000))
    assert game.child.wait(timeout=300) == 4    # the watchdog's end, as without an agent


def cut(options, folder):
    """Two seconds of the same controls in one step, and in one step a frame."""
    ends = []
    for name, steps in (("whole", 1), ("cut", 100)):
        game = start(options, folder / name, "--watchdog", "20")
        game.answer(60)
        game.ask(STEP, step(6000), 180)
        held = [ACCELERATE, RIGHT, FIRE]
        for _ in range(steps):
            state = PAUSE.unpack(game.ask(STEP, step(60000, 100 // steps, held, turn=9000), 180))
        ends.append(PAUSE.unpack(game.ask(STEP, step(500), 180)))
        assert game.close() == 0 and state[5] & 1
    assert ends[0] == ends[1], ends
    return ends[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--mode", choices=MODES, default="software")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ohb-control-test-", ignore_cleanup_errors=True) as temp:
        root = Path(temp)
        (root / "half_a_message" / "second").mkdir(parents=True)
        for name in ("whole", "cut"):
            (root / "cut" / name).mkdir(parents=True)
        for action in (refusals, half_a_message, passive, observed, cut):
            folder = root / action.__name__
            folder.mkdir(exist_ok=True)
            result = action(options, folder)
            print(action.__name__, "passed", *([f"frame {result[2]} data {result[4]:016x}"] if result else []), flush=True)
        if compare_frames(root / "passive/trace.frames", root / "observed/trace.frames", sys.stdout):
            raise RuntimeError("Observing changed the replay")
        if options.mode != "software":
            baseline = (root / "passive/batches.log").read_bytes()
            if not baseline or baseline != (root / "observed/batches.log").read_bytes():
                raise RuntimeError("Missing or differing Direct3D batches")


if __name__ == "__main__":
    main()
