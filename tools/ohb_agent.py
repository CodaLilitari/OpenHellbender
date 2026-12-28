"""Play a private, hidden game step by step from Python (docs/agent.md).

    with Game("hellbender", "path/to/the/game", mode="d3d") as game:
        game.step(6000)
        game.step(1000, ["accelerate"], turn=0.5)
        print(game.state()["ship"])

Works on Linux and on Windows, with nothing but Python's own library. Between
two steps the game stands still; the same steps give the same game.
"""
from pathlib import Path
import os
import queue
import struct
import subprocess
import sys
import tempfile
import threading
import time

if __package__:
    from . import ohb_state
    from .private_game import SPAN_REPLAYS, game_keys, span_inputs, stage
else:
    import ohb_state
    from private_game import SPAN_REPLAYS, game_keys, span_inputs, stage


MODES = ("software", "d3d", "wide")
STARTS = ("new", "demo", "menu", "dialog")
LIMIT_SECONDS = 3600                    # of the game's time
PROTOCOL = 2
STEP, PICTURE, READ, SPANS = 1, 2, 3, 4                  # src/portable/agent.c
HEAD, PAUSE = struct.Struct("<2I"), struct.Struct("<6Q")
STEP_HEAD = struct.Struct("<2I2i2I2i2I")
PICTURE_ASK, PICTURE_HEAD = struct.Struct("<6I"), struct.Struct("<5I")
SPAN_COUNTS = struct.Struct("<2Q")
TAP_MS = 100
LETTER_MS = 300
STICK_BUTTONS = {"fire": 1, "next_weapon": 2}


class Refused(ValueError):
    """The game goes on, but not with this request."""


class Channel:
    """Messages to and from a game started with --agent."""

    def __init__(self, args, cwd, env, log):
        flags = subprocess.CREATE_NO_WINDOW if sys.platform == "win32" else 0
        self.child = subprocess.Popen(args, cwd=cwd, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                      stderr=log, bufsize=0, creationflags=flags)
        self._chunks, self._have = queue.Queue(), bytearray()
        threading.Thread(target=self._pump, daemon=True).start()

    def _pump(self):                    # a pipe has no time limit of its own on Windows: a thread waits, not the caller
        try:
            while chunk := self.child.stdout.read(1 << 20):
                self._chunks.put(chunk)
        except (OSError, ValueError):
            pass
        self._chunks.put(b"")

    def _take(self, size, deadline):
        while len(self._have) < size:
            try:
                chunk = self._chunks.get(timeout=max(0.0, deadline - time.monotonic()))
            except queue.Empty:
                raise TimeoutError("The game did not answer in time") from None
            if not chunk:
                self._chunks.put(b"")
                raise RuntimeError("The game has ended")
            self._have += chunk
        data = bytes(self._have[:size])
        del self._have[:size]
        return data

    def send(self, what, data=b""):
        try:
            self.child.stdin.write(HEAD.pack(what, len(data)) + data)
        except OSError:
            raise RuntimeError("The game has ended") from None

    def answer(self, seconds):
        deadline = time.monotonic() + seconds
        refused, size = HEAD.unpack(self._take(HEAD.size, deadline))
        if refused > 1 or size > 1 << 28:       # its usage, most likely
            raise RuntimeError("This program does not speak the agent's protocol: build it anew from these sources")
        data = self._take(size, deadline)
        if refused:
            raise Refused(data.decode("utf-8", "replace"))
        return data

    def ask(self, what, data=b"", seconds=30):
        self.send(what, data)
        return self.answer(seconds)

    def close(self, seconds=5):
        """Close the channel, which ends the game; its exit code."""
        try:
            self.child.stdin.close()
        except OSError:
            pass
        try:
            self.child.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            self.child.kill()
            self.child.wait(timeout=10)
        self.child.stdout.close()
        return self.child.returncode


def size_text(size):
    """'1280x720' or (1280, 720), as --hires takes it."""
    w, h = (int(n) for n in (size.lower().split("x") if isinstance(size, str) else size))
    if not (320 <= w <= 3840 and 200 <= h <= 2160):
        raise ValueError("A picture is 320x200 to 3840x2160")
    return f"{w}x{h}"


def texture_pack(name):
    """"game", "smooth", or a texture pack's folder: a path, or a name in textures/."""
    if name in ("game", "smooth"):
        return name
    for folder in (Path(__file__).resolve().parents[1] / "textures" / name, Path(name)):
        if folder.is_dir():
            return str(folder.resolve())
    raise ValueError(f"There is no texture pack {name!r}")


class Session:
    """Common lifetime and error handling of a private game on two pipes."""

    def _over(self, error):
        """End a game that no longer answers, and say why, with what its log ends in: from the fault on, if it had one."""
        log = self.log(200)
        tail = log[log.rindex("=== fault"):].splitlines()[:16] if "=== fault" in log else log.splitlines()[-8:]
        self.close()
        if isinstance(error, (RuntimeError, TimeoutError)) and tail:
            raise RuntimeError(f"{error}. Its log ends:\n" + "\n".join(tail)) from None

    def _ask(self, what, data=b"", seconds=30):
        if self.channel is None:
            raise RuntimeError("No live game")
        try:
            return self.channel.ask(what, data, seconds)
        except Refused:
            raise
        except BaseException as error:
            self._over(error)
            raise

    def log(self, lines=40):
        """The end of what the program has said so far."""
        try:
            return "\n".join(self.log_path.read_text("utf-8", "replace").splitlines()[-lines:])
        except OSError:
            return ""

    def close(self):
        """End this game and discard its temporary files."""
        channel, self.channel = self.channel, None
        if channel is not None:
            channel.close()
        self.temp.cleanup()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


class Game(Session):
    """One private game. Use it in a with block, or close() it."""

    def __init__(self, host, game, mode="software", start="new", ini=None, *, size=None, gpu=False,
                 antialias=None, textures=None, stick=True, movies=False, span_drawer=None, span_replay=None, lifted=None,
                 extra=()):
        if mode not in MODES or start not in STARTS:
            raise ValueError(f"The mode is one of {MODES}, the start one of {STARTS}")
        if span_drawer not in (None, "native", "lifted"):
            raise ValueError("Expected native or lifted span drawer")
        if span_replay is not None and (span_replay not in SPAN_REPLAYS or (mode, start) != ("software", "new")):
            raise ValueError("A span replay requires a known script and a new software game")
        if mode == "software" and (size or gpu or antialias):
            raise ValueError("The software picture is always the game's own 640x480: use d3d or wide")
        if antialias not in (None, 1, 2, 4, 8):
            raise ValueError("antialias is 1, 2, 4 or 8")
        if textures and not gpu:
            raise ValueError("textures is for the graphics card: gpu=True")
        if mode == "wide" and not size:
            size = "960x540"
        self.mode, self.start, self.size = mode, start, size_text(size) if size else None
        self.span_drawer, self.span_replay = span_drawer, span_replay
        self.limit_seconds = SPAN_REPLAYS.get(span_replay, LIMIT_SECONDS)
        self.channel = None
        self.temp = tempfile.TemporaryDirectory(prefix="ohb-agent-", ignore_cleanup_errors=True)
        root = Path(self.temp.name)
        self.log_path = root / "host.log"
        try:
            ini = Path(ini) if ini else Path(game) / "system/HELLBEND.INI"      # none yet: the game makes its own
            stage(Path(game), ini, root / "game", movies)
            self.keys = game_keys(ini)
            args = [str(Path(host).resolve(strict=True)), "--run", "--headless", "--mute", "--replay", "--start",
                    start, "--watchdog", str(self.limit_seconds), "--agent"]
            if mode != "software":
                args.append("--direct3d")
            if mode == "wide":
                args.append("--wide")
            if self.size:
                args += ["--hires", self.size, "--gpu" if gpu else "--no-gpu"]
                if antialias:
                    args += ["--antialias", str(antialias)]
                if textures:
                    args += ["--textures", texture_pack(textures)]
            if not stick or span_replay:
                args.append("--no-pad")
            if start == "new":
                args += ["--key", "0x0D@3"]
            if span_replay:
                args += span_inputs(span_replay)
            env = {k: v for k, v in os.environ.items()
                   if k not in ("OHB_LIFTED", "OHB_TEST_POLYGON_PIPE", "OHB_TEST_SPAN_PIPE",
                                "HB_MP_HOST", "HB_MP_PORT", "HB_MP_BIND")}
            env.setdefault("HLE_D3DTHREADS", "4")
            if span_drawer == "lifted":
                lifted = ",".join(filter(None, ("004A7C18", lifted)))
            if lifted:                          # the original's functions, for comparing (docs/replacements.md)
                env["OHB_LIFTED"] = lifted
            with self.log_path.open("wb") as log:
                self.channel = Channel([*args, *extra], root, env, log)
            self._held = []
            self._pause(self.channel.answer(60))
        except BaseException as error:
            self._over(error)
            raise

    def _pause(self, data):
        version, us, frame, picture, game, doing = PAUSE.unpack(data)
        if version != PROTOCOL:
            raise RuntimeError("This program speaks another version of the agent's protocol")
        self._state = {"mode": self.mode, "start": self.start, "virtual_us": us, "frame": frame,
                       "picture_hash": f"{picture:016x}", "data_hash": f"{game:016x}", "held": list(self._held),
                       "in_flight": bool(doing & 1), "dialog": bool(doing & 2), "menu_bar": bool(doing & 4)}
        self._state.update(ohb_state.read(self.read))
        if self.span_drawer:
            native, lifted = SPAN_COUNTS.unpack(self._ask(SPANS))
            self._state.update(native_spans=native, lifted_spans=lifted)

    def read(self, *ranges):
        """The game's own bytes at (address, size), ..., as they are at this pause."""
        data = self._ask(READ, b"".join(struct.pack("<2I", a, n) for a, n in ranges))
        out, at = [], 0
        for _, n in ranges:
            out.append(data[at:at + n])
            at += n
        return out

    def state(self):
        """What the game's data say at this pause (docs/agent.md)."""
        if self.channel is None:
            raise RuntimeError("No live game")
        return {**self._state, "held": list(self._state["held"])}

    def things(self, nearest=12, within=None):
        """The level's things that are alive, the nearest first."""
        return ohb_state.things(self.read, nearest, within)

    def objectives(self):
        """Every objective of the mission, in its order."""
        return ohb_state.objectives(self.read)

    def _key(self, name):
        if name not in self.keys:
            raise ValueError(f"No button {name!r}. There are: {', '.join(sorted(self.keys))}")
        return self.keys[name]

    def step(self, milliseconds=100, buttons=(), frames=0, *, tap=(), turn=0.0, pitch=0.0, text="", click=None,
             click_button="left"):
        """Let the game go on for a time, or fewer frames, with these controls.

        buttons are held for the whole step, and through to the next if it
        holds them too; tap presses for a tenth of a second. turn (right) and
        pitch (nose up) are the stick, -1 to 1. text is typed, click an (x, y)
        in the 640x480 picture.
        """
        if type(milliseconds) is not int or not 1 <= milliseconds <= 60000:
            raise ValueError("milliseconds must be an integer from 1 to 60000")
        if type(frames) is not int or not 0 <= frames <= 3600:
            raise ValueError("frames must be an integer from 0 to 3600")
        for names in (buttons, tap):
            if not isinstance(names, (tuple, list)) or len(set(names)) != len(names):
                raise ValueError("Expected a list of different buttons")
        if set(buttons) & set(tap):
            raise ValueError("Hold a button or tap it, not both")
        for value in (turn, pitch):
            if not isinstance(value, (int, float)) or not -1 <= value <= 1:
                raise ValueError("turn and pitch are -1 to 1")
        if text and (len(text) > 100 or not all(c.isascii() and (c.isalnum() or c == " ") for c in text)):
            raise ValueError("text is up to 100 letters, digits and spaces")
        keys = [self._key(name) for name in buttons] + [self._key(name) | TAP_MS << 16 for name in tap]
        if self.span_replay and (keys or turn or pitch or text or click):
            raise ValueError("A fixed span replay supplies its own buttons")
        before = self.state()
        if before["virtual_us"] + milliseconds * 1000 >= self.limit_seconds * 1000000:
            raise ValueError("This step would reach the end of the session. Start a new one")
        x, y = click or (0, 0)
        kind = 0 if click is None else {"left": 1, "right": 2}[click_button]
        letters = text.upper().encode()
        data = STEP_HEAD.pack(milliseconds, frames, round(turn * 32767), round(pitch * 32767), 0, kind, int(x), int(y),
                              len(keys), len(letters)) + struct.pack(f"<{len(keys)}I", *keys) + letters
        self._held = list(buttons)
        self._pause(self._ask(STEP, data, 60 + milliseconds / 50))
        after = self.state()
        after["advanced_frames"] = after["frame"] - before["frame"]
        after["elapsed_us"] = after["virtual_us"] - before["virtual_us"]
        return after

    def go_to_mission(self, number):
        """From flight on to this mission, 1 to 23, by the game's own IMSTUCK; its state once in flight there."""
        if not 1 <= number <= 23:
            raise ValueError("The missions are 1 to 23")
        state = self.state()
        view = state["view"]
        while state["level_index"] < number - 1:
            # The game counts the letters of its words as they come, and one that does not go on
            # with the last is lost with them: no word has a Q, so after it the count is 0.
            level, state = state["level_index"], self.step(2800, text="QIMSTUCK")
            for _ in range(90):                         # the ending, the briefing, the way in: Enter passes each
                if state["level_index"] > level and state["in_flight"]:
                    break
                state = self.step(1000, tap=["enter"])
            else:
                raise RuntimeError(f"Mission {level + 2} did not start")
        for key, part in (("instruments", "cockpit"), ("map", "map"), ("crosshair", "crosshair")):
            for _ in range(3):                          # the word's own letters are keys too: put the view back
                if state["view"][part] != view[part]:
                    state = self.step(200, tap=[key])
        return state

    def image(self, enhanced=True, crop=None, width=0):
        """(width, height, where from, RGB bytes) of the paused game: crop is
        (x, y, width, height) in the whole picture, width makes it smaller."""
        x, y, w, h = crop or (0, 0, 0, 0)
        data = self._ask(PICTURE, PICTURE_ASK.pack(int(bool(enhanced)), x, y, w, h, width))
        ow, oh, source, self.full_width, self.full_height = PICTURE_HEAD.unpack_from(data)
        if source > 2 or len(data) != PICTURE_HEAD.size + 3 * ow * oh:
            raise RuntimeError("Invalid game image")
        return ow, oh, ("window", "directdraw", "enhanced")[source], data[PICTURE_HEAD.size:]
