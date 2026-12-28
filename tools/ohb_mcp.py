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
import re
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
    from .standalone_agent import (CAMERAS, CAMPAIGN, CATEGORIES, EVENTS, FORMAT, HZ, PICTURES, SLOTS,
                                   StandaloneGame, recording_frames)
else:
    from ohb_agent import MODES, STARTS, Game, Refused
    from standalone_agent import (CAMERAS, CAMPAIGN, CATEGORIES, EVENTS, FORMAT, HZ, PICTURES, SLOTS,
                                  StandaloneGame, recording_frames)

VERSION = "2.1.0"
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


def tool(title, about, reads=False, *, catalog=TOOLS, required=(), **properties):
    def add(method):
        catalog[method.__name__] = {
            "name": method.__name__, "title": title, "description": about,
            "inputSchema": {"type": "object", "properties": properties, "additionalProperties": False,
                            **({"required": list(required)} if required else {})},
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
        raise ValueError(f"{name} is one of: {', '.join(map(str, schema['enum']))}")
    if kind in ("integer", "number") and not schema.get("minimum", value) <= value <= schema.get("maximum", value):
        raise ValueError(f"{name} is from {schema['minimum']} to {schema['maximum']}")
    if kind == "array":
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", len(value)):
            raise ValueError(f"Invalid number of values for {name}")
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
    catalog = TOOLS
    instructions = INSTRUCTIONS

    def __init__(self, options):
        self.options, self.game = options, None

    def playing(self):
        if self.game is None or self.game.channel is None:
            raise ValueError("No game is running: call ohb_start")
        return self.game

    def picture(self, enhanced=True, crop=None, width=0, *, game=None):
        """The label and the PNG, made smaller until an app takes it."""
        if game is None:
            game = self.playing()
        while True:
            w, h, source, rgb = game.image(enhanced, crop, width)
            data = png(w, h, rgb)
            if len(data) <= PICTURE_BYTES:
                break
            if w <= 1 or (width and w > width):
                raise Refused("The picture could not be reduced to fit an MCP reply")
            width = max(1, int(w * max(0.5, min(0.9, (PICTURE_BYTES / len(data)) ** 0.5))))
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
          required=("address",), address={"type": "string", "description": "Hexadecimal: 0x5B3830"},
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
        if not isinstance(name, str) or name not in self.catalog:
            raise KeyError(name)
        out = getattr(self, name)(**check(self.catalog[name]["inputSchema"], arguments, "arguments"))
        return [block if isinstance(block, dict) and block.get("type") == "image" else
                {"type": "text", "text": block if isinstance(block, str) else json.dumps(block)}
                for block in (out if isinstance(out, list) else [out])]


# ---- standalone campaign --------------------------------------------------------------------

STANDALONE_TOOLS = {name: TOOLS[name] for name in ("ohb_state", "ohb_things", "ohb_mission", "ohb_log", "ohb_stop")}
SLOT = number("In-memory slot in this flight.", 1, SLOTS, 1)
STICK = {
    "turn": number("Turn right (+1) or left (-1).", -1, 1, 0, "number"),
    "pitch": number("Nose up (+1) or down (-1).", -1, 1, 0, "number"),
    "roll": number("Roll right (+1) or left (-1).", -1, 1, 0, "number"),
    "buttons": {**BUTTONS, "description": "Hold through this step. Repeat to keep holding. ohb_start lists the names."},
    "tap": {**BUTTONS, "description": "Hold for the first six ticks or until this step ends. Release before tapping again."},
    "mouse": {"type": "array", "items": {"type": "integer", "minimum": -65536, "maximum": 65536},
              "minItems": 2, "maxItems": 2, "description": "Move the flight pointer once in pixels [right, down]. It stays there."},
    "center": {"type": "boolean", "description": "Center the mouse before moving it.", "default": False},
    "shift": {"type": "boolean", "description": "With next_objective, go to the previous objective.", "default": False},
}
FLIGHT = {
    "description": "A complete ohb_recording result. Omit to replay the current flight from the beginning.",
    "type": "object", "additionalProperties": False,
    "required": ["format", "mission", "difficulty", "camera", "size", "initial_hash", "render", "steps"],
    "properties": {
        "format": {"type": "string", "enum": [FORMAT]}, "mission": number("Mission.", 1, 23),
        "difficulty": number("Difficulty.", 0, 3), "camera": {"type": "string", "enum": list(CAMERAS)},
        "size": {"type": "array", "items": {"type": "integer", "minimum": 200, "maximum": 3840}, "minItems": 2, "maxItems": 2},
        "initial_hash": {"type": "string"},
        "render": {"type": "object", "additionalProperties": False, "required": ["display", "picture", "antialias", "textures"],
                   "properties": {"display": {"type": "boolean"}, "picture": {"type": "string", "enum": list(PICTURES)},
                                  "antialias": {"type": "integer", "enum": [1, 2, 4, 8]},
                                  "textures": {"type": "string", "enum": ["smooth", "auto"]}}},
        "steps": {"type": "array", "maxItems": 3600 * HZ, "items": {
            "type": "object", "additionalProperties": False, "required": ["frames", "data_hash"],
            "properties": {"frames": number("Ticks.", 1, 60 * HZ), "data_hash": {"type": "string"}, **STICK}}},
    },
}


RECORDING = {**FLIGHT, "properties": {
    **FLIGHT["properties"],
    "format": {"type": "string", "enum": [FORMAT, CAMPAIGN]},
    "previous": {"type": "array", "minItems": 1, "maxItems": 22, "items": FLIGHT,
                 "description": "Earlier consecutive wins, oldest first. Required only in a campaign recording."},
}}


def load_examples(pairs):
    """Only the operator picks files, once, before the server starts."""
    examples = {}
    for name, filename in pairs:
        if not re.fullmatch(r"[A-Za-z0-9_-]{1,48}", name) or name in examples:
            raise ValueError("Use unique recording names of 1 to 48 letters, digits, underscores or hyphens")
        data = json.loads(Path(filename).read_text(encoding="utf-8"))
        total = recording_frames(data)
        examples[name] = (data, total)
    return examples


class StandaloneTools(Tools):
    instructions = (
        "Fly the standalone OpenHellbender campaign in a private, muted simulation. ohb_start begins a mission at tick zero. "
        "After a win, ohb_next_mission continues with your equipment. Only ohb_step flies the ship. "
        "Hold accelerate for a second, then steer with turn and pitch. The throttle stays put. "
        "A positive objective bearing means turn right. Use ohb_radar for live threats and ohb_pickups for repairs. "
        "Tap a weapon or missile_lock, hold fire. "
        "Use ohb_route for the next waypoint or switch, and until on ohb_step to pause on a lock or hit. "
        "Save with ohb_save and branch with ohb_restore. Export the current input history with ohb_recording. "
        "Find event ticks with ohb_events, then inspect one with ohb_review without losing progress. "
        "ohb_replay verifies a recording in a fresh flight. "
        "ohb_stop discards the flight and its checkpoints."
    )
    catalog = STANDALONE_TOOLS

    def __init__(self, options, examples=None):
        super().__init__(options)
        self.examples = examples or {}
        self.catalog = self.catalog.copy()
        if options.gpu:
            self.instructions += " Use ohb_view for a paused picture, or set view on a step."
        else:
            self.instructions += " This session is state only. There is no renderer."
            del self.catalog["ohb_view"]
            for name, omit in (("ohb_step", {"view"}), ("ohb_review", {"view"}),
                               ("ohb_start", {"antialias", "picture", "textures", "display"})):
                item = self.catalog[name]
                schema = item["inputSchema"]
                props = {k: v for k, v in schema["properties"].items() if k not in omit}
                self.catalog[name] = {**item, "inputSchema": {**schema, "properties": props}}

        if self.examples:
            titles = ", ".join(f"{key} (mission {data['mission']}, frames 0 to {total})"
                               for key, (data, total) in self.examples.items())
            self.instructions += " Use example on ohb_review or ohb_replay without starting a flight. Available: " + titles
            option = {"type": "string", "enum": list(self.examples),
                      "description": "A recording selected at server launch. Omit recording. Available: " + titles}
            for name in ("ohb_review", "ohb_replay"):
                item = self.catalog[name]
                schema = item["inputSchema"]
                props = {**schema["properties"], "example": option}
                self.catalog[name] = {**item, "inputSchema": {**schema, "properties": props}}

    def _inputs(self, example, recording=None):
        if example is not None:
            if recording is not None:
                raise ValueError("Choose either example or recording")
            return self.examples[example][0]
        return self.playing().recording() if recording is None else recording

    def _started(self):
        game = self.playing()
        return {**game.state(), "buttons": sorted(game.keys), "step_events": list(EVENTS),
                "size": [game.full_width, game.full_height], "previous_wins": game.previous_wins()}

    @tool("Start a campaign flight", "Open a mission directly at frame zero, using the operator's game archives. "
          "End any existing flight with ohb_stop first.", catalog=STANDALONE_TOOLS,
          mission=number("Campaign mission, one-based.", 1, 23, 1),
          difficulty=number("Difficulty.", 0, 3, 1),
          camera=choice("Starting camera.", CAMERAS, "cockpit"),
          width=number("Width in pixels, also used for mouse steering.", 320, 3840, 960),
          height=number("Height in pixels. Defaults to 16:9, at least 200.", 200, 2160),
          picture=choice("Final picture filter.", PICTURES, "original"),
          textures=choice("Smooth or use the player's installed texture pack if present.", ("smooth", "auto"), "smooth"),
          antialias={"type": "integer", "description": "Samples per pixel.", "enum": [1, 2, 4, 8], "default": 1},
          display={"type": "boolean", "description": "Include the cockpit and instruments.", "default": True})
    def ohb_start(self, mission, difficulty, camera, width, height=None, **render):
        if self.game is not None and self.game.channel is not None:
            raise ValueError("A game is running: ohb_stop ends it")
        o = self.options
        self.game = StandaloneGame(o.host, o.game, mission=mission, difficulty=difficulty, camera=camera,
                                   size=(width, height or max(200, width * 9 // 16)), state_only=not o.gpu, **render)
        return self._started()

    @tool("Continue after a win", "Start the next mission at tick zero with the equipment earned in this flight. "
          "Clears old checkpoints. The recording retains every completed mission. No skips or retries.",
          catalog=STANDALONE_TOOLS)
    def ohb_next_mission(self):
        self.playing().next_mission()
        return self._started()

    @tool("Fly and pause", "Give flight controls for exact ticks or milliseconds. Stops at mission end. "
          "No inputs means release all keys. The mouse pointer is persistent.", catalog=STANDALONE_TOOLS,
          milliseconds=number("Rounds up to 60 Hz. Defaults to 500 ms if no duration is given.", 1, 60000),
          until={"type": "array", "items": {"type": "string", "enum": list(EVENTS)}, "default": [],
                 "description": "Pause on the first of these events. The step reports the first tick of each event as events.",
                 "uniqueItems": True, "maxItems": len(EVENTS)},
          frames=number("Exact ticks, or an earlier stop if milliseconds is also set.", 1, 60 * HZ), view=VIEW, **STICK)
    def ohb_step(self, milliseconds=None, frames=0, view=False, **controls):
        state = self.playing().step(milliseconds if frames or milliseconds else 500, frames=frames, **controls)
        return [state, *self.picture()] if view else state

    @tool("Look", "Read the paused standalone picture. Crop before reducing the size.", reads=True, catalog=STANDALONE_TOOLS,
          crop=TOOLS["ohb_view"]["inputSchema"]["properties"]["crop"],
          width=number("Reduce to at most this width.", 16, 3840))
    def ohb_view(self, crop=None, width=0):
        return self.picture(crop=crop, width=width)

    @tool("Scan the battle", "Active, uncloaked contacts with aim points, weapon multipliers, terrain visibility "
          "and velocities. Also lists hostile bolts and missiles. Each list is nearest first in three dimensions. "
          "Velocities are world units per second, bolt damage is percent before shields. Never advances the game.",
          reads=True, catalog=STANDALONE_TOOLS, nearest=number("At most this many per list.", 1, 64, 8),
          armed={"type": "boolean", "default": False, "description": "Only contacts with a positive weapon reload time."})
    def ohb_radar(self, nearest, armed):
        return self.playing().radar(nearest, armed=armed)

    @tool("Check free space", "Test straight paths from the ship against current terrain and solid objects. "
          "Approximate the hull with its centre and corners. Return clear and free distance in request order. "
          "Omit offsets for 16 compass rays from +Z towards +X, then up and down, all 32 units. No time passes.",
          reads=True, catalog=STANDALONE_TOOLS,
          offsets={"type": "array", "minItems": 1, "maxItems": 32,
                   "description": "World offsets [dx, dy, dz]. Y points up. Use a nonzero vector.",
                   "items": {"type": "array", "minItems": 3, "maxItems": 3,
                             "items": {"type": "number", "minimum": -128, "maximum": 128}}})
    def ohb_clearance(self, offsets=None):
        return self.playing().clearance(offsets)

    @tool("Find pickups", "Available supplies and mission items ordered by 3D distance. "
          "Fly through one to collect it. Use its index as pickup on ohb_route.",
          reads=True, catalog=STANDALONE_TOOLS, nearest=number("Maximum results.", 1, 299, 12),
          category=choice("Type of pickup.", CATEGORIES, "all"))
    def ohb_pickups(self, nearest, category):
        return {"pickups": self.playing().pickups(nearest, category=category)}

    @tool("Plan a route", "Ask the campaign pilot for a waypoint toward the active objective, a numbered objective, "
          "actor or pickup. Includes terrain sight, clearance, local floor and ceiling and door hints. No time passes.",
          reads=True, catalog=STANDALONE_TOOLS, objective=number("An index from ohb_mission.", 0, 49),
          actor=number("An index from ohb_things or ohb_radar. Omit objective and pickup.", 0, 0x7fffffff),
          pickup=number("An index from ohb_pickups. Omit objective and actor.", 0, 298),
          gate={"type": "array", "minItems": 3, "maxItems": 3, "items": number("Gate reference.", 0, 65535),
                "description": "Pass back the last gate for this destination to follow a switch detour. "
                               "Drop it on a new goal, restore or change of destination."})
    def ohb_route(self, objective=None, actor=None, pickup=None, gate=None):
        return self.playing().route(objective=objective, actor=actor, pickup=pickup, gate=gate)

    @tool("Save checkpoint", "Remember this pause in memory, replacing any previous save in this slot.",
          catalog=STANDALONE_TOOLS, slot=SLOT)
    def ohb_save(self, slot):
        return self.playing().save(slot)

    @tool("Restore checkpoint", "Return to the saved pause and its input history. Other slots stay available.",
          catalog=STANDALONE_TOOLS, slot=SLOT)
    def ohb_restore(self, slot):
        return self.playing().restore(slot)

    @tool("Find event ticks", "List the first tick of each event type per step on this branch. "
          "Review a tick with ohb_review. Use next_after as after for the next page.",
          catalog=STANDALONE_TOOLS, reads=True,
          after=number("Only later ticks.", 0, 3600 * HZ, 0), limit=number("Maximum number of ticks.", 1, 100, 24),
          types={"type": "array", "items": {"type": "string", "enum": list(EVENTS)}, "default": [],
                 "description": "Ticks with any of these events. Simultaneous events stay together. Empty means all.",
                 "uniqueItems": True, "maxItems": len(EVENTS)})
    def ohb_events(self, after, limit, types):
        return self.playing().events(after=after, limit=limit, types=types)

    @tool("Export inputs", "Return a portable recording of the active branch. For a long flight, set offset=0 and "
          "repeat with next_offset until null. Keep the flight paused. Combine the header and concatenated steps "
          "for each mission. For multiple missions use format openhellbender-campaign-1 on the last one, "
          "with previous containing the earlier flights in order.", catalog=STANDALONE_TOOLS, reads=True,
          offset=number("Zero-based step index. Supply this for a page.", 0, 3600 * HZ),
          mission=number("Page this mission of the active campaign. Defaults to the latest.", 1, 23),
          limit=number("Steps per page. Implies offset=0 if omitted.", 1, 400))
    def ohb_recording(self, offset=None, limit=None, mission=None):
        game = self.playing()
        if offset is not None or limit is not None or mission is not None:
            return game.recording_page(offset or 0, limit or 400, mission)
        return game.recording(max_bytes=PICTURE_BYTES)

    @tool("Inspect a past tick", "Replay the current input history up to frame in a temporary flight. Check the "
          "containing step. Leave the live flight, its recording and save slots alone.", reads=True, catalog=STANDALONE_TOOLS,
          required=("frame",), frame=number("Tick to inspect, starting at zero.", 0, 3600 * HZ),
          mission=number("Choose a recorded mission. Defaults to the latest one.", 1, 23),
          nearest=number("Also return this many nearby actors.", 0, 24, 0), view=VIEW)
    def ohb_review(self, frame, nearest, view=False, example=None, mission=None):
        o = self.options
        with StandaloneGame.replay(o.host, o.game, self._inputs(example), state_only=not o.gpu,
                                   frame=frame, mission=mission) as past:
            report = {**past.state(), "verified_steps": past.verified_steps, "verified_through": past.verified_through}
            if nearest:
                report["things"] = past.things(nearest)
            return [report, *self.picture(game=past)] if view else report

    @tool("Verify a flight", "Replay to the end or an earlier frame. Check prior wins and report them "
          "in previous_wins. Success replaces the game, "
          "including its checkpoint slots. A mismatch leaves the current game intact.",
          catalog=STANDALONE_TOOLS, recording=RECORDING,
          mission=number("Branch in this recorded mission. Defaults to the latest one.", 1, 23),
          frame=number("Branch from this tick of the selected mission.", 0, 3600 * HZ))
    def ohb_replay(self, recording=None, frame=None, example=None, mission=None):
        recording = self._inputs(example, recording)
        o = self.options
        fresh = StandaloneGame.replay(o.host, o.game, recording, state_only=not o.gpu, frame=frame, mission=mission)
        if self.game is not None:
            self.game.close()
        self.game = fresh
        return {**self._started(), "verified_steps": fresh.verified_steps, "verified_through": fresh.verified_through}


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
                                         "instructions": self.tools.instructions})
        elif method == "ping":
            self.send(id=number, result={})
        elif method == "tools/list":
            self.send(id=number, result={"tools": list(self.tools.catalog.values())})
        elif method == "tools/call":
            self.calls.put((number, params.get("name"), params.get("arguments", {})))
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


def built(engine="recompiled"):
    """The default out-of-tree standalone build, or the optional recompiled program."""
    if engine == "standalone":
        program = ROOT.parent / ("build-standalone-windows/openhellbender.exe" if sys.platform == "win32"
                                 else "build-standalone-linux/openhellbender")
    else:
        program = ROOT / ("build-windows/hellbender.exe" if sys.platform == "win32" else "build-linux/hellbender")
    return program if program.is_file() else None


def backend(parser, options):
    # Preserve the old command lines, including custom names for the recompiled host.
    if options.engine is None:
        if options.recording:
            standalone = True
        elif options.host:
            standalone = options.host.stem.lower() == "openhellbender"
        else:
            standalone = not (options.ini or options.span_drawer or options.span_replay or built()) and built("standalone")
        options.engine = "standalone" if standalone else "recompiled"
    if not options.host:
        options.host = built(options.engine)
    if options.engine == "standalone":
        if options.ini or options.span_drawer or options.span_replay:
            parser.error("The standalone engine has no HELLBEND.INI or recompiled span drawer")
        if options.game is None and options.host:
            # setup.sh remembers the archive location. Otherwise let the engine
            # look beside its executable, including the installer's game/ folder.
            config = options.host.resolve().with_name("game-folder.txt")
            if config.is_file():
                with config.open(encoding="utf-8") as f:
                    folder = f.readline(4096).rstrip("\r\n")
                if folder:
                    options.game = Path(folder)
        try:
            return StandaloneTools(options, load_examples(options.recording))
        except (OSError, ValueError) as error:
            parser.error(f"--recording: {error}")
    if options.recording:
        parser.error("--recording needs the standalone engine")
    options.game = options.game or ROOT / "game"
    sweep()
    return Tools(options)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--engine", choices=("standalone", "recompiled"), help="select the engine explicitly for custom builds")
    parser.add_argument("--host", type=Path, help="engine executable (openhellbender selects standalone automatically)")
    parser.add_argument("--game", type=Path, help="archive directory for standalone, or the installed game for recompiled")
    parser.add_argument("--recording", nargs=2, metavar=("NAME", "FILE"), action="append", default=[],
                        help="offer a named input recording for standalone review and replay (repeatable)")
    parser.add_argument("--ini", type=Path, help="a HELLBEND.INI for every session (default: a copy of the game's own)")
    parser.add_argument("--no-gpu", dest="gpu", action="store_false", help="state-only standalone flight, or recompiled software rendering")
    parser.add_argument("--span-drawer", choices=("native", "lifted"),
                        help="compare 0x4A7C18 and count its paths in the state (docs/spans.md)")
    parser.add_argument("--span-replay", choices=("campaign", "flight"),
                        help="run a fixed software comparison script; a step then takes no controls")
    tools = backend(parser, parser.parse_args())
    source, sink = sys.stdin.buffer, sys.stdout.buffer
    sys.stdout = sys.stderr             # nothing but messages goes to the client
    Server(tools, source, sink).run()


if __name__ == "__main__":
    main()
