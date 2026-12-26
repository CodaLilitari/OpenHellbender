#!/usr/bin/env python3
"""OpenHellbender's MCP server: an agent flies a private, hidden game (docs/agent.md).

Python 3.10 or newer and nothing else, on Windows and on Linux. It speaks over
its standard input and output, one JSON message a line, and opens no port. The
program and the game's files are the operator's choice, on this command line;
no tool can name a file.
"""
import argparse
import base64
import json
from pathlib import Path
import queue
import shutil
import struct
import sys
import tempfile
import threading
import time
import traceback
import zlib

if __package__:
    from .ohb_agent import MODES, STARTS, Game, Refused
else:
    from ohb_agent import MODES, STARTS, Game, Refused

VERSION = "2.0.0"
PROTOCOLS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
ROOT = Path(__file__).resolve().parent.parent
PICTURE_BYTES = 700_000                 # Claude's apps refuse an answer over 1 MB, and base64 adds a third
INSTRUCTIONS = """\
You fly Hellbender (1996) in a private copy that nobody else sees. ohb_start first, then ohb_step again and again: \
time stands still between two calls, so think as long as you like, and the same steps always give the same flight.

Flying: hold accelerate for a second to get going (the ship keeps its throttle), steer with turn and pitch (the stick, \
-1 to 1, full turn is about 100 degrees a second). objective.bearing is how far right of your nose it lies: turn until \
it is near 0. Steps of 200 to 500 ms suit a fight, 1000 or more a long way. The ship slides over hills by itself, but \
keep an eye on height: tunnels and bases lie below ground.

Fighting: fire shoots the weapon in use along the nose; tap a weapon's name to choose it. Viper missiles lock on flying \
things, cruise missiles on ground ones: tap missile_lock with the target ahead, then fire. ohb_things lists what is near.

Look with ohb_view, or ask a step for its picture with view. Menus and dialogs take clicks and enter, escape and tab."""


# ---- PNG, for a picture that is flat textures and flat metal: rows as they are ---------------

def png(width, height, rgb):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    row = 3 * width
    rows = b"".join(b"\0" + rgb[y * row:(y + 1) * row] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


# ---- the tools ------------------------------------------------------------------------------

def number(text, low, high, default=None, kind="integer"):
    out = {"type": kind, "description": text, "minimum": low, "maximum": high}
    return out if default is None else {**out, "default": default}


def choice(text, values, default):
    return {"type": "string", "enum": list(values), "description": text, "default": default}


BUTTONS = {"type": "array", "items": {"type": "string"}, "uniqueItems": True, "default": []}
VIEW = {"type": "boolean", "description": "Add the picture at the end of the step.", "default": False}
TOOLS = {}


def tool(title, about, reads=False, **properties):
    required = [name for name, schema in properties.items() if schema.pop("required", False)]

    def add(method):
        TOOLS[method.__name__] = {
            "name": method.__name__, "title": title, "description": about,
            "inputSchema": {"type": "object", "properties": properties, "additionalProperties": False,
                            **({"required": required} if required else {})},
            "annotations": {"title": title, "readOnlyHint": reads, "destructiveHint": False, "openWorldHint": False}}
        return method
    return add


def check(schema, value, name):
    """The few rules of JSON Schema these tools use; the value, or ValueError."""
    kind = schema["type"]
    if kind == "integer" and isinstance(value, float) and value.is_integer():
        value = int(value)
    fits = {"integer": type(value) is int, "number": type(value) in (int, float), "string": isinstance(value, str),
            "boolean": isinstance(value, bool), "array": isinstance(value, list), "object": isinstance(value, dict)}
    if not fits[kind]:
        raise ValueError(f"{name} must be of type {kind}")
    if "enum" in schema and value not in schema["enum"]:
        raise ValueError(f"{name} is one of: {', '.join(schema['enum'])}")
    if kind in ("integer", "number") and not schema.get("minimum", value) <= value <= schema.get("maximum", value):
        raise ValueError(f"{name} is from {schema['minimum']} to {schema['maximum']}")
    if kind == "array":
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", len(value)):
            raise ValueError(f"{name} has {schema['minItems']} values")
        value = [check(schema["items"], v, name) for v in value]
    if kind == "object":
        for key in value.keys() - schema["properties"].keys():
            raise ValueError(f"There is no {key}. There are: {', '.join(schema['properties']) or 'none'}")
        for key in schema.get("required", ()):
            if key not in value:
                raise ValueError(f"{key} is missing")
        value = {k: check(s, value[k], k) if k in value else s["default"]
                 for k, s in schema["properties"].items() if k in value or "default" in s}
    return value


class Tools:
    def __init__(self, options):
        self.options, self.game = options, None

    def playing(self):
        if self.game is None or self.game.channel is None:
            raise ValueError("No game is running: call ohb_start")
        return self.game

    def picture(self, enhanced=True, crop=None, width=0):
        """The label and the PNG, made smaller until an app takes it."""
        game = self.playing()
        while True:
            w, h, source, rgb = game.image(enhanced, crop, width)
            data = png(w, h, rgb)
            if len(data) <= PICTURE_BYTES or w <= 160:
                break
            width = int(w * max(0.5, min(0.9, (PICTURE_BYTES / len(data)) ** 0.5)))
        state = game.state()
        of = "" if (w, h) == (game.full_width, game.full_height) else f" of a {game.full_width}x{game.full_height} picture"
        label = f"Frame {state['frame']} at {state['virtual_us']} us, {source} {w}x{h}{of}"
        return [label, {"type": "image", "data": base64.b64encode(data).decode(), "mimeType": "image/png"}]

    @tool("Start a game",
          "Start a private, hidden, muted game and let it run for 6 seconds: a new game is then in flight at the start of "
          "its mission. One game at a time; ohb_stop ends it. Your own game's settings and saves are never touched.",
          mode=choice("The 3D picture: wide is 16:9 and d3d 4:3, both at size and on the graphics card if there is one; "
                      "software is the original 640x480.", MODES, "wide"),
          start=choice("new: a mission. demo: the game plays itself. menu: the title with its menu bar. "
                       "dialog: the first dialog.", STARTS, "new"),
          mission=number("Which mission a new game starts in; each one passed over takes a few seconds.", 1, 23, 1),
          width=number("Width of the enhanced picture (wide and d3d).", 320, 3840, 960),
          antialias={"type": "integer", "enum": [1, 2, 4, 8], "default": 4,
                     "description": "Samples a pixel, on the graphics card."},
          textures={"type": "string", "default": "smooth",
                    "description": "There: smooth, as a player's window has them; game, as they were in 1996; or a texture "
                                   "pack, by its folder's name in textures or by a path."})
    def ohb_start(self, mode, start, mission, width, antialias, textures):
        if self.game is not None and self.game.channel is not None:
            raise ValueError("A game is running: ohb_stop ends it")
        o, more = self.options, {}
        if o.host is None or not o.host.is_file():
            raise ValueError(f"There is no program at {o.host}: name it with --host" if o.host else
                             f"No 64-bit program is built in {ROOT}: build it (README.md), or name one with --host")
        if not (o.game / "HELLBEND.EXE").is_file():
            raise ValueError(f"There is no HELLBEND.EXE in {o.game}: name the installed game's folder with --game")
        if o.span_replay or o.span_drawer:
            more = {"span_drawer": o.span_drawer, "span_replay": o.span_replay}
        if mode != "software":
            width &= ~1
            more.update(size=(width, width * (9 if mode == "wide" else 12) // 16), gpu=o.gpu,
                        antialias=antialias if o.gpu else None, textures=textures if o.gpu else None)
        self.game = Game(o.host, o.game, mode, start, o.ini, **more)
        state = self.game.step(6000)
        if start == "new" and mission > 1:
            state = self.game.go_to_mission(mission)
        said = [line for line in self.game.log(400).splitlines() if line.startswith(("[gpu]", "[textures]"))]
        if mode != "software":
            state["drawn_by"] = said or ["the processor: no graphics card was used"]
        state["buttons"] = sorted(k for k in self.game.keys if not k.startswith("key_")) + ["key_a ... key_9"]
        return state

    @tool("Let time pass",
          "Go on for some game time with these controls, then pause and return the state. All the controls of the last "
          "step are let go unless they are given again.",
          milliseconds=number("How long.", 1, 60000, 500),
          frames=number("Stop sooner, after this many frames (0: do not).", 0, 3600, 0),
          turn=number("The stick to the right (1) or left (-1).", -1, 1, 0, "number"),
          pitch=number("The nose up (1) or down (-1).", -1, 1, 0, "number"),
          buttons={**BUTTONS, "description": "Held for the whole step: accelerate, decelerate, fire, afterburner, roll_left, "
                                             "roll_right ... (ohb_start lists them all)."},
          tap={**BUTTONS, "description": "Pressed for a tenth of a second: a weapon (viper_missile), missile_lock, "
                                         "next_objective, change_view, enter ..."},
          text={"type": "string", "description": "Typed, a letter each 0.3 s."},
          click={"type": "array", "items": {"type": "integer", "minimum": 0, "maximum": 640}, "minItems": 2, "maxItems": 2,
                 "description": "A click at x, y in the picture of a menu or dialog (640 wide)."},
          click_button=choice("Which button clicks.", ("left", "right"), "left"),
          view=VIEW)
    def ohb_step(self, milliseconds, frames, turn, pitch, buttons, tap, click_button, view, text="", click=None):
        state = self.playing().step(milliseconds, buttons, frames, tap=tap, turn=turn, pitch=pitch, text=text, click=click,
                                    click_button=click_button)
        return [state, *self.picture()] if view else state

    @tool("Read the state", "The state at this pause: the ship (position, heading, speed, hull, energies), weapon and "
          "ammunition, the objective with its bearing and distance, the locked target. Time stands still.", reads=True)
    def ohb_state(self):
        return self.playing().state()

    @tool("Look", "The paused picture. crop and width let you look closely, or cheaply.", reads=True,
          enhanced={"type": "boolean", "default": True, "description": "At the size of ohb_start, or the game's own 640x480."},
          crop={"type": "array", "items": {"type": "integer", "minimum": 0, "maximum": 3840}, "minItems": 4, "maxItems": 4,
                "description": "Only this part of the whole picture: x, y, width, height."},
          width=number("Make it this wide, if it is wider.", 16, 3840))
    def ohb_view(self, enhanced, crop=None, width=0):
        return self.picture(enhanced, crop, width)

    @tool("List what is around", "What is alive in the level, the nearest first: what it is, its health, whether it flies, and "
          "its distance, bearing (right of the nose) and height from the ship.", reads=True,
          nearest=number("At most this many.", 1, 100, 12),
          within=number("Only nearer than this.", 1, 1024, kind="number"),
          flying={"type": "boolean", "description": "Only what flies, or only what does not."})
    def ohb_things(self, nearest, within=None, flying=None):
        found = self.playing().things(500, within)
        return {"things": [t for t in found if flying is None or t["flies"] == flying][:nearest]}

    @tool("Read the mission", "Every objective of this mission in order, with its place, its targets and whether it is done.",
          reads=True)
    def ohb_mission(self):
        return {"objectives": self.playing().objectives()}

    @tool("Read the game's memory", "Dwords of the game's own data at a paused moment, for finding out what they mean "
          "(symbols/hellbender_retail.csv names those already known).", reads=True,
          address={"type": "string", "description": "Hexadecimal: 0x5B3830", "required": True},
          count=number("How many dwords.", 1, 256, 1))
    def ohb_read(self, address, count):
        at = int(address, 16)
        if not 0 <= at < 2 ** 32:
            raise ValueError("address is a 32-bit number")
        data, = self.playing().read((at, 4 * count))
        return {"address": f"0x{at:08X}", "dwords": [f"0x{v:08X}" for v in struct.unpack(f"<{count}I", data)],
                "signed": list(struct.unpack(f"<{count}i", data)), "floats": [round(v, 6) if v == v and abs(v) < 1e30 else None
                                                                             for v in struct.unpack(f"<{count}f", data)]}

    @tool("Read the log", "The end of what the program has written about itself.", reads=True,
          lines=number("How many lines.", 1, 200, 40))
    def ohb_log(self, lines):
        return self.playing().log(lines)

    @tool("End the game", "End the private game and discard its files.")
    def ohb_stop(self):
        game, self.game = self.game, None
        if game is None:
            return {"stopped": False}
        game.close()
        return {"stopped": True}

    def call(self, name, arguments):
        """The answer's content blocks."""
        if name not in TOOLS:
            raise KeyError(name)
        out = getattr(self, name)(**check(TOOLS[name]["inputSchema"], arguments, "arguments"))
        return [block if isinstance(block, dict) and block.get("type") == "image" else
                {"type": "text", "text": block if isinstance(block, str) else json.dumps(block)}
                for block in (out if isinstance(out, list) else [out])]


# ---- JSON-RPC over standard input and output ------------------------------------------------

class Server:
    def __init__(self, tools, source, sink):
        self.tools, self.source, self.sink = tools, source, sink
        self.lock, self.calls = threading.Lock(), queue.Queue()

    def send(self, **message):
        data = json.dumps({"jsonrpc": "2.0", **message}, separators=(",", ":")).encode() + b"\n"
        with self.lock:
            self.sink.write(data)
            self.sink.flush()

    def work(self):                     # one tool at a time, while the reader goes on answering pings
        while (call := self.calls.get()) is not None:
            number, name, arguments = call
            try:
                self.send(id=number, result={"content": self.tools.call(name, arguments), "isError": False})
            except KeyError:
                self.send(id=number, error={"code": -32602, "message": f"Unknown tool: {name}"})
            except (Refused, ValueError, OSError, RuntimeError, TimeoutError) as error:
                self.send(id=number, result={"content": [{"type": "text", "text": str(error) or repr(error)}], "isError": True})
            except Exception as error:
                traceback.print_exc()
                self.send(id=number, result={"content": [{"type": "text", "text": f"Internal error: {error!r}"}],
                                             "isError": True})

    def handle(self, message):
        if not isinstance(message, dict) or message.get("jsonrpc") != "2.0":
            self.send(id=None, error={"code": -32600, "message": "Not a JSON-RPC 2.0 message"})
            return
        number, method, params = message.get("id"), message.get("method"), message.get("params") or {}
        if "id" not in message or not isinstance(method, str):
            return                      # a notification, or an answer to something never asked
        if not isinstance(params, dict):
            self.send(id=number, error={"code": -32602, "message": "params must be an object"})
        elif method == "initialize":
            asked = params.get("protocolVersion")
            self.send(id=number, result={"protocolVersion": asked if asked in PROTOCOLS else PROTOCOLS[0],
                                         "capabilities": {"tools": {"listChanged": False}},
                                         "serverInfo": {"name": "openhellbender", "title": "OpenHellbender", "version": VERSION},
                                         "instructions": INSTRUCTIONS})
        elif method == "ping":
            self.send(id=number, result={})
        elif method == "tools/list":
            self.send(id=number, result={"tools": list(TOOLS.values())})
        elif method == "tools/call":
            self.calls.put((number, params.get("name"), params.get("arguments") or {}))
        else:
            self.send(id=number, error={"code": -32601, "message": f"Unknown method: {method}"})

    def run(self):
        worker = threading.Thread(target=self.work)
        worker.start()
        try:
            for line in iter(self.source.readline, b""):
                if not line.strip():
                    continue
                try:
                    message = json.loads(line)
                except ValueError:
                    self.send(id=None, error={"code": -32700, "message": "Not JSON"})
                    continue
                self.handle(message)
        except (BrokenPipeError, KeyboardInterrupt):
            pass
        finally:
            self.calls.put(None)
            worker.join()
            self.tools.ohb_stop()


def sweep(days=2):
    """Discard private copies that a killed server left behind."""
    for path in Path(tempfile.gettempdir()).glob("ohb-agent-*"):
        try:
            if time.time() - path.stat().st_mtime > days * 86400:
                shutil.rmtree(path, ignore_errors=True)
        except OSError:
            pass


def built():
    """The 64-bit program this checkout has built, if it has (build_windows.py --recompiled, build-linux.sh)."""
    program = ROOT / ("build-windows/hellbender.exe" if sys.platform == "win32" else "build-linux/hellbender")
    return program if program.is_file() else None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", type=Path, default=built(), help="the 64-bit program (default: this checkout's build)")
    parser.add_argument("--game", type=Path, default=ROOT / "game", help="the installed game (default: this checkout's game folder)")
    parser.add_argument("--ini", type=Path, help="a HELLBEND.INI for every session (default: a copy of the game's own)")
    parser.add_argument("--no-gpu", dest="gpu", action="store_false", help="draw wide and d3d with the processor")
    parser.add_argument("--span-drawer", choices=("native", "lifted"),
                        help="compare 0x4A7C18 and count its paths in the state (docs/spans.md)")
    parser.add_argument("--span-replay", choices=("campaign", "flight"),
                        help="run a fixed software comparison script; a step then takes no controls")
    options = parser.parse_args()
    sweep()
    source, sink = sys.stdin.buffer, sys.stdout.buffer
    sys.stdout = sys.stderr             # nothing but messages goes to the client
    Server(Tools(options), source, sink).run()


if __name__ == "__main__":
    main()
