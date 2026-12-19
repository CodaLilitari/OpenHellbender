"""Step a private, headless Linux game. No SDK is needed for this API."""
from pathlib import Path
import os
import socket
import struct
import subprocess
import tempfile
import time

if __package__:
    from .private_game import SPAN_REPLAYS, span_inputs, stage
else:
    from private_game import SPAN_REPLAYS, span_inputs, stage


BUTTONS = ("left", "right", "up", "down", "accelerate", "decelerate",
           "fire", "enter", "escape")
MODES = {"software": (), "d3d": ("--direct3d",),
         "wide": ("--direct3d", "--wide", "--hires", "960x540")}
COMMAND = struct.Struct("<3I")
STATE = struct.Struct("<12Q")
SPAN_COUNTS = struct.Struct("<2Q")
LIMIT_SECONDS = 300


def signed(value):
    return value - 2**32 if value >= 2**31 else value


class Game:
    """Single-owner, synchronous session. Use as a context manager."""

    def __init__(self, host, game, mode="software", start="new", ini=None, *,
                 span_drawer=None, span_replay=None):
        if mode not in MODES or start not in ("new", "demo"):
            raise ValueError("Expected software, d3d or wide and new or demo")
        if span_drawer not in (None, "native", "lifted"):
            raise ValueError("Expected native or lifted span drawer")
        if span_replay is not None and (span_replay not in SPAN_REPLAYS or
                                        (mode, start) != ("software", "new")):
            raise ValueError("A span replay requires a known script and a new software game")
        self.mode, self.start, self.span_drawer = mode, start, span_drawer
        self.span_replay = span_replay
        self.limit_seconds = SPAN_REPLAYS.get(span_replay, LIMIT_SECONDS)
        self.child = self.sock = None
        self.temp = tempfile.TemporaryDirectory(prefix="ohb-agent-")
        root = Path(self.temp.name)
        try:
            stage(Path(game), ini or Path(game) / "system/HELLBEND.INI", root / "game")
            env = os.environ.copy()
            for name in ("OHB_LIFTED", "OHB_TEST_POLYGON_PIPE", "OHB_TEST_SPAN_PIPE",
                         "HB_MP_HOST", "HB_MP_PORT", "HB_MP_BIND"):
                env.pop(name, None)
            env.setdefault("HLE_D3DTHREADS", "4")
            if span_drawer == "lifted":
                env["OHB_LIFTED"] = "004A7C18"
            self.sock, peer = socket.socketpair()
            with peer, (root / "host.log").open("wb") as log:
                args = [Path(host).resolve(strict=True), "--run", "--headless", "--mute",
                        "--no-pad", "--replay", "--start", start, "--watchdog", str(self.limit_seconds),
                        "--agent-fd", str(peer.fileno()), *MODES[mode]]
                if start == "new":
                    args.extend(("--key", "0x0D@3"))
                if span_replay:
                    args.extend(span_inputs(span_replay))
                self.child = subprocess.Popen(args, cwd=root, env=env, stdin=subprocess.DEVNULL,
                                              stdout=log, stderr=log, pass_fds=(peer.fileno(),))
            self._observe(time.monotonic() + 45)
        except BaseException:
            self.close()
            raise

    def _read(self, length, deadline):
        data = bytearray()
        while len(data) < length:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("The game missed its response deadline")
            self.sock.settimeout(remaining)
            chunk = self.sock.recv(min(65536, length - len(data)))
            if not chunk:
                raise RuntimeError("Game exited. Check the agent-enabled build, install and replay limit")
            data.extend(chunk)
        return bytes(data)

    def _observe(self, deadline):
        version, us, frame, picture, data, held, level, a, b, material, queued, scans = STATE.unpack(
            self._read(STATE.size, deadline))
        if version != 1:
            raise RuntimeError("Unsupported OpenHellbender agent protocol")
        self._state = dict(mode=self.mode, start=self.start, virtual_us=us, frame=frame,
                           picture_hash=f"{picture:016x}", data_hash=f"{data:016x}",
                           held=[k for i, k in enumerate(BUTTONS) if held & (1 << i)],
                           level_index=signed(level), turn_a=signed(a), turn_b=signed(b),
                           material_index=signed(material), speed_word=signed(material),
                           queued_polygons=queued, scan_word=scans)
        if self.span_drawer:
            self.sock.sendall(COMMAND.pack(0, 0, 2))
            native, lifted = SPAN_COUNTS.unpack(self._read(SPAN_COUNTS.size, deadline))
            self._state.update(native_spans=native, lifted_spans=lifted)
        return self.state()

    def state(self):
        """Last pause point. The decoded words are observations, not physical units."""
        if self.child is None or self.child.poll() is not None:
            raise RuntimeError("No live game")
        return {**self._state, "held": list(self._state["held"])}

    def step(self, milliseconds=100, buttons=(), frames=0):
        """Replace the held buttons and pause at the first time or frame limit."""
        if type(milliseconds) is not int or not 1 <= milliseconds <= 10000:
            raise ValueError("milliseconds must be an integer from 1 to 10000")
        if type(frames) is not int or not 0 <= frames <= 1000:
            raise ValueError("frames must be an integer from 0 to 1000")
        if not isinstance(buttons, (tuple, list)) or len(buttons) > len(BUTTONS):
            raise ValueError("Expected a list of buttons")
        mask = 0
        for k in buttons:
            if k not in BUTTONS or mask & (1 << BUTTONS.index(k)):
                raise ValueError("Choose distinct buttons from " + ", ".join(BUTTONS))
            mask |= 1 << BUTTONS.index(k)
        before = self.state()
        if self.span_replay and buttons:
            raise ValueError("A fixed span replay supplies its own buttons")
        if before["virtual_us"] + milliseconds * 1000 >= self.limit_seconds * 1000000:
            raise ValueError("This step would reach the replay watchdog. Start a fresh session")
        try:
            self.sock.sendall(COMMAND.pack(milliseconds, frames, mask))
            after = self._observe(time.monotonic() + 180)
        except BaseException:
            self.close()
            raise
        after["advanced_frames"] = after["frame"] - before["frame"]
        after["elapsed_us"] = after["virtual_us"] - before["virtual_us"]
        return after

    def image(self, enhanced=True):
        """(width, height, source name, RGB bytes) from the paused game only."""
        self.state()
        try:
            self.sock.sendall(COMMAND.pack(0, 0, int(bool(enhanced))))
            deadline = time.monotonic() + 15
            w, h, source = COMMAND.unpack(self._read(COMMAND.size, deadline))
            if not 0 < w <= 4096 or not 0 < h <= 2160 or source > 2:
                raise RuntimeError("Invalid game image")
            return w, h, ("window", "directdraw", "enhanced")[source], self._read(w*h*3, deadline)
        except BaseException:
            self.close()
            raise

    def close(self):
        """Disconnect, reap only the owned child, then discard the private copy."""
        if self.sock is not None:
            self.sock.close()
            self.sock = None
        if self.child is not None:
            try:
                self.child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.child.kill()
                self.child.wait(timeout=5)
            self.child = None
        self.temp.cleanup()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()
