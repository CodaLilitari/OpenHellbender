"""Drive the standalone campaign through the engine's private --agent pipes.

    with StandaloneGame(host, game, mission=1, state_only=True) as flight:
        flight.step(1000, ["accelerate"])
        flight.save()
        print(flight.step(frames=30, turn=.5)["ship"])
        flight.restore()
        recording = flight.recording()

No executable from the original game, staging copies or player saves. See
docs/agent.md. The operator supplies the program and the archive directory.
"""
from copy import deepcopy
import json
import math
import os
from pathlib import Path
import struct
import tempfile

if __package__:
    from . import ohb_state as state
    from .ohb_agent import Channel, LIMIT_SECONDS, Refused, Session, size_text
    from .private_game import CONTROLS
else:
    import ohb_state as state
    from ohb_agent import Channel, LIMIT_SECONDS, Refused, Session, size_text
    from private_game import CONTROLS


ADVANCE, PICTURE, THINGS, GOALS, SAVE, RESTORE, ROUTE = range(1, 8)  # src/standalone/agent.c
STEP = struct.Struct("<IQQ5iI")
HZ, SLOTS = 60, 4
EVENTS = ("lock", "lost_lock", "incoming", "damage", "wrecked", "destroyed", "objective", "failed", "contact",
          "moving_terrain", "crushed")
FORMAT = "openhellbender-flight-1"
ENDS = ("flying", "won", "ejected", "failed", "lost")
CAMERAS = ("cockpit", "behind")
PICTURES = ("original", "clear", "lifted")


def _integer(name, n, low, high):
    if type(n) is not int or not low <= n <= high:
        raise ValueError(f"{name} must be an integer from {low} to {high}")
    return n


def _point(ship, at):
    x, y, z = (v / 65536 for v in at)
    return {"x": round(x, 1), "y": round(y, 1), "z": round(z, 1), **state._way(ship, x, y, z)}


def _place(ship, raw):
    return {"index": raw["index"], **_point(ship, raw["at"])}


def _thing(ship, raw):
    if raw is None:
        return None
    return {**_place(ship, raw), "about": raw["about"].strip(), "model": raw["model"].strip().removesuffix(".bin"),
            "health": state._part(65536 * raw["hp"] // raw["whole"]) if raw["whole"] > 0 else 0.0,
            "flies": raw["kind"] in state.FLYING, "friendly": bool(raw["friendly"])}


def _goal(ship, raw):
    if raw is None:
        return None
    kind = raw["kind"]
    return {**_place(ship, raw), "kind": state.KINDS.get(kind, str(kind)), "text": raw["text"].strip(),
            "done": bool(raw["done"]), "optional": bool(raw["optional"]),
            **({"seconds_left": round(raw["time"] / 65536, 2)} if "time" in raw else {}),
            **{k: raw[k] for k in ("targets", "targets_left") if k in raw}}


def event_names(names):
    if (not isinstance(names, (list, tuple)) or any(event not in EVENTS for event in names)
            or len(set(names)) != len(names)):
        raise ValueError("Supply distinct events from " + ", ".join(EVENTS))
    return names


def recording_frames(recording):
    """Check the shape and duration before starting a replay. The engine
    checks the actual controls and hashes while flying the requested part."""
    keys = {"format", "mission", "difficulty", "size", "camera", "initial_hash", "render", "steps"}
    if not isinstance(recording, dict) or set(recording) != keys or recording["format"] != FORMAT:
        raise ValueError("Expected an OpenHellbender flight recording")
    _integer("mission", recording["mission"], 1, 23)
    _integer("difficulty", recording["difficulty"], 0, 3)
    size, steps, render = recording["size"], recording["steps"], recording["render"]
    if not isinstance(render, dict) or set(render) != {"picture", "antialias", "display", "textures"}:
        raise ValueError("Invalid recorded display settings")
    if not isinstance(size, list) or len(size) != 2 or any(type(x) is not int for x in size):
        raise ValueError("Expected the recorded width and height")
    if not isinstance(steps, list) or len(steps) > LIMIT_SECONDS * HZ:
        raise ValueError("Invalid recorded step list")
    fields = {"frames", "buttons", "tap", "turn", "pitch", "roll", "mouse", "center", "shift", "data_hash"}
    for step in steps:
        if not isinstance(step, dict) or step.keys() - fields or "data_hash" not in step:
            raise ValueError("Invalid recorded flight step")
        _integer("frames", step.get("frames"), 1, 60 * HZ)
    total = sum(s["frames"] for s in steps)
    if total > LIMIT_SECONDS * HZ:
        raise ValueError("Recording exceeds an hour of flight")
    return total


class StandaloneGame(Session):
    """A paused mission at tick zero. Only step() advances the simulation."""

    def __init__(self, host, game=None, *, mission=1, difficulty=1, camera="cockpit", size=(960, 540),
                 state_only=False, picture="original", antialias=1, display=True, textures="smooth"):
        _integer("mission", mission, 1, 23)
        _integer("difficulty", difficulty, 0, 3)
        if camera not in CAMERAS or picture not in PICTURES or textures not in ("smooth", "auto"):
            raise ValueError("Unknown camera, picture or texture setting")
        if type(antialias) is not int or antialias not in (1, 2, 4, 8):
            raise ValueError("antialias is 1, 2, 4 or 8")
        if not host or not Path(host).is_file():
            raise ValueError("Build the standalone OpenHellbender program or give its path with --host")
        size = size_text(size)
        self.full_width, self.full_height = map(int, size.split("x"))
        if type(state_only) is not bool or type(display) is not bool:
            raise ValueError("state_only and display must be booleans")
        self.state_only = state_only
        self._steps, self._events, self._saves = [], [], {}
        self.verified_steps, self.verified_through = 0, 0
        args = [str(Path(host).resolve(strict=True)), "--agent", "--mission", str(mission), "--difficulty", str(difficulty),
                "--view", camera, "--size", size, "--antialias", str(antialias), "--picture", picture, "--textures", textures]
        if game is not None:
            args.extend(("--game", str(Path(game).resolve())))
        if state_only:
            args.append("--state-only")
        elif display:
            args.append("--display")
        self.channel = None
        self.temp = tempfile.TemporaryDirectory(prefix="ohb-standalone-", ignore_cleanup_errors=True)
        root = Path(self.temp.name)
        self.log_path = root / "host.log"
        try:
            with self.log_path.open("wb") as log:
                self.channel = Channel(args, root, os.environ.copy(), log)
            hello = json.loads(self.channel.answer(90))
            if (hello.get("protocol") != "standalone-1" or hello["hz"] != HZ or hello["slots"] != SLOTS
                    or hello.get("events") != list(EVENTS)):
                raise RuntimeError("Use a standalone engine built with this version of the agent")
            if bool(hello["pictures"]) != (not state_only):
                raise RuntimeError("Unexpected standalone renderer mode")
            # Match the original agent's vocabulary by the common control setting.
            aliases = {ini: name for name, (ini, _) in CONTROLS.items()}
            self.keys, self._names = {}, {}
            for name, (bit, ini) in hello["controls"].items():
                self._names[bit] = aliases.get(ini, name)
                self.keys[name] = self.keys[self._names[bit]] = 1 << bit
            self._pause(hello["state"])
            self._start = {"format": FORMAT, "mission": mission, "difficulty": difficulty, "camera": camera,
                           "size": [self.full_width, self.full_height], "initial_hash": self._state["data_hash"],
                           "render": {"display": display, "picture": picture, "antialias": antialias, "textures": textures}}
        except BaseException as error:
            self._over(error)
            raise

    def _names_for(self, bits):
        return [name for bit, name in self._names.items() if (bits >> bit) & 1]

    def _pause(self, raw):
        ship = state.motion(raw["at"], raw["angle"], raw["velocity"], raw["speed"])
        weapon, ammo = raw["weapon"], raw["ammo"]
        turbo = weapon == state.AFTERBURNER
        chosen = raw["before"] if turbo else weapon
        ship.update({k: state._part(raw[k]) for k in ("throttle", "hull", "ship_energy", "weapon_energy", "shield_energy")})
        ship.update(afterburner=turbo, fuel=state._part(ammo[state.AFTERBURNER]), cloaked=bool(raw["cloaked"]),
                    headlight=bool(raw["headlight"]), moving_terrain=bool(raw["moving_terrain"]), crushed=bool(raw["crushed"]))
        view = {"camera": state.CAMERAS[raw["camera"]], "cockpit": ("full", "gauges", "none")[raw["cockpit"]],
                "map": bool(raw["map"]), "crosshair": bool(raw["crosshair"])}
        self._state = {
            "mode": "standalone", "start": "new", "level_index": raw["level_index"], "mission": raw["level_index"] + 1,
            "level": raw["level"], "difficulty": raw["difficulty"], "frame": raw["frame"], "hz": HZ,
            "virtual_us": raw["frame"] * 1_000_000 // HZ, "in_flight": not raw["end"], "end": ENDS[raw["end"]],
            "data_hash": raw["data_hash"], "held": self._names_for(raw["held"][0] | raw["held"][1] << 32),
            "mouse": raw["mouse"], "ship": ship, "weapon": state.WEAPONS[chosen] if 0 <= chosen < len(state.WEAPONS) else None,
            "ammo": {name: n if n >= 0 else "unlimited" for i, (name, n) in enumerate(zip(state.WEAPONS, ammo))
                     if n and i != state.AFTERBURNER}, "objective": _goal(ship, raw["objective"]),
            "target": _thing(ship, raw["target"]), "view": view, "look": ("ahead", "left", "back", "right")[raw["look"]],
            "last_hit": _thing(ship, raw["last_hit"]),
            "incoming": bool(raw["incoming"]), "failed": bool(raw["failed"]), "message": raw["message"],
            "destroyed": dict(zip(("ground", "air", "water"), raw["destroyed"])), "wards_lost": raw["wards_lost"],
            "nav_computer": bool(raw["nav"]), "map_cells": raw["cells"], "pictures": not self.state_only,
        }

    def state(self):
        if self.channel is None:
            raise RuntimeError("No live game")
        return deepcopy(self._state)

    def things(self, nearest=12, within=None):
        ship = self._state["ship"]
        found = [_thing(ship, t) for t in json.loads(self._ask(THINGS)) if t is not None]
        return state.nearby(found, nearest, within)

    def objectives(self):
        found = [_goal(self._state["ship"], g) for g in json.loads(self._ask(GOALS))]
        return [g for g in found if g["kind"] not in ("end", "sync")]

    def route(self, *, objective=None, actor=None):
        """One navigation hint from the campaign pilot. No inputs or time pass."""
        if objective is not None and actor is not None:
            raise ValueError("Pick an objective or an actor, not both")
        kind, index = 0, 0
        if objective is not None:
            kind, index = 1, _integer("objective", objective, 0, state.MAX_OBJECTIVES - 1)
        if actor is not None:
            kind, index = 2, _integer("actor", actor, 0, 0x7fffffff)
        raw = json.loads(self._ask(ROUTE, struct.pack("<2I", kind, index)))
        ship = self._state["ship"]

        def leg(at):
            point = _point(ship, at)
            slope = math.degrees(math.atan2(point["height"], point["distance"]))
            return {**point, "pitch_delta": round(slope - ship["pitch"], 1)}

        action = ("no_route" if "next" not in raw else "shoot_switch" if raw["opens"] else
                  "wait_at_point" if raw["waits"] else "fly")
        return {"frame": self._state["frame"], "objective": raw["goal"] if raw["goal"] >= 0 else None,
                "actor": raw["actor"] if raw["actor"] >= 0 else None, "destination": leg(raw["at"]),
                "terrain_line_of_sight": bool(raw["sees"]), "action": action,
                "next": leg(raw["next"]) if "next" in raw else None, "leg_clear": bool(raw.get("clear")),
                "floor_y": round(raw["below"] / 65536, 2),
                "ceiling_y": None if raw["above"] == 256 * 65536 else round(raw["above"] / 65536, 2)}

    def _mask(self, values):
        if not isinstance(values, (tuple, list)) or len(values) > len(self._names):
            raise ValueError("Supply a list of flight controls")
        bits = 0
        for key in values:
            if not isinstance(key, str) or key not in self.keys:
                raise ValueError(f"Unknown flight control: {key!r}")
            if bits & self.keys[key]:
                raise ValueError(f"Duplicate flight control: {key}")
            bits |= self.keys[key]
        return bits

    def step(self, milliseconds=None, buttons=(), frames=0, *, tap=(), turn=0, pitch=0, roll=0, mouse=(0, 0),
             center=False, shift=False, until=()):
        """Advance at 60 Hz. Milliseconds round up. frames alone specifies an
        exact count, with milliseconds it sets an earlier stop. Buttons persist
        only when supplied again. A tap lasts up to six ticks. Mouse movement
        occurs once and the pointer stays put until moved or centered. Stop
        on the first tick of any requested event, within this step."""
        _integer("frames", frames, 0, 60 * HZ)
        if milliseconds is None and not frames:
            milliseconds = 100
        if milliseconds is not None:
            _integer("milliseconds", milliseconds, 1, 60000)
            frames = min(frames or 60 * HZ, (milliseconds * HZ + 999) // 1000)
        if self._state["frame"] + frames > LIMIT_SECONDS * HZ:
            raise ValueError("This step exceeds an hour of flight. Start a new mission")
        held, tapped = self._mask(buttons), self._mask(tap)
        if held & tapped:
            raise ValueError("A control cannot be held and tapped in the same step")
        axes = (turn, pitch, roll)
        if any(type(v) not in (int, float) or not -1 <= v <= 1 for v in axes):
            raise ValueError("turn, pitch and roll must be from -1 to 1")
        if type(center) is not bool or type(shift) is not bool:
            raise ValueError("center and shift must be booleans")
        if not isinstance(mouse, (list, tuple)) or len(mouse) != 2:
            raise ValueError("mouse is a pair of pixel deltas")
        dx, dy = (_integer("mouse", n, -65536, 65536) for n in mouse)
        stops = sum(1 << EVENTS.index(name) for name in event_names(until))
        flags = shift | center << 1 | stops << 2
        data = STEP.pack(frames, held, tapped, *(round(v * 65536) for v in axes), dx, dy, flags)
        before = self._state
        raw = json.loads(self._ask(ADVANCE, data, 90))
        self._pause(raw)
        after = self.state()
        after["events"] = raw["events"]
        after["stopped_on"] = [name for name in until if raw["events"].get(name) == after["frame"]]
        after["advanced_frames"] = after["frame"] - before["frame"]
        after["elapsed_us"] = after["virtual_us"] - before["virtual_us"]
        # Canonical names and exact tick counts, independent of wall time, observations or checkpoints.
        inputs = {"buttons": self._names_for(held), "tap": self._names_for(tapped), "turn": turn, "pitch": pitch,
                  "roll": roll, "shift": shift, "center": center, "mouse": [dx, dy] if dx or dy else None}
        self._steps.append({"frames": after["advanced_frames"], **{k: v for k, v in inputs.items() if v},
                            "data_hash": after["data_hash"]})
        # A sparse index of actual observations, separate from portable inputs.
        # Several events can coincide, including damage and a fatal impact.
        for tick in sorted(set(raw["events"].values())):
            names = tuple(name for name, when in raw["events"].items() if when == tick)
            self._events.append((tick, len(self._steps), names))
        return after

    def events(self, *, after=0, types=(), limit=24):
        """First tick of each event per step, in time order on this branch.
        A filter matches whole ticks so simultaneous events stay together."""
        frame = self.state()["frame"]
        _integer("after", after, 0, frame)
        _integer("limit", limit, 1, 100)
        wanted = set(event_names(types))
        rows, next_after = [], None
        for tick, step, names in self._events:
            if tick <= after or (wanted and wanted.isdisjoint(names)):
                continue
            if len(rows) == limit:
                next_after = rows[-1]["frame"]
                break
            rows.append({"frame": tick, "step": step, "types": list(names)})
        return {"frame": frame, "events": rows, "next_after": next_after}

    def image(self, enhanced=True, crop=None, width=0):
        """The offscreen renderer's picture, optionally cropped then reduced, as RGB bytes."""
        if not enhanced or self.state_only:
            raise Refused("Only a full renderer session has a standalone picture")
        if crop is None:
            crop = (0, 0, self.full_width, self.full_height)
        if not isinstance(crop, (tuple, list)) or len(crop) != 4:
            raise ValueError("crop is x, y, width, height")
        x, y, w, h = (_integer("crop", n, 0, 3840) for n in crop)
        if not w or not h or x + w > self.full_width or y + h > self.full_height:
            raise ValueError("The crop must fit in the picture")
        wide = min(w, _integer("width", width, 0, 3840) or w)
        tall = max(1, h * wide // w)
        rgb = self._ask(PICTURE, struct.pack("<5I", x, y, w, h, wide), 90)
        if len(rgb) != 3 * wide * tall:
            raise RuntimeError("Invalid standalone image")
        return wide, tall, "standalone", rgb

    def save(self, slot=1):
        """Only in this session. Keeps the recording up to this branch point."""
        _integer("slot", slot, 1, SLOTS)
        self._ask(SAVE, struct.pack("<I", slot - 1))
        self._saves[slot] = (self._state, self._steps.copy(), self._events.copy())
        return {"slot": slot, "frame": self._state["frame"], "data_hash": self._state["data_hash"]}

    def restore(self, slot=1):
        _integer("slot", slot, 1, SLOTS)
        if slot not in self._saves:
            raise Refused(f"Checkpoint {slot} is empty")
        expected, steps, events = self._saves[slot]
        self._pause(json.loads(self._ask(RESTORE, struct.pack("<I", slot - 1), 90)))
        self._steps, self._events = steps.copy(), events.copy()
        if expected != self._state:
            raise RuntimeError(f"Checkpoint {slot} did not restore exactly at frame {expected['frame']}")
        return self.state()

    def recording(self):
        """A JSON-compatible flight plan, with a reference hash at every pause."""
        return deepcopy({**self._start, "steps": self._steps})

    @classmethod
    def replay(cls, host, game, recording, *, state_only=False, frame=None):
        """Replay to a tick or the end. Verify all steps up to and including
        the one containing that tick. Return a new paused session."""
        total = recording_frames(recording)
        size, steps, render = recording["size"], recording["steps"], recording["render"]
        stop = total if frame is None else _integer("frame", frame, 0, total)
        flight = cls(host, game, mission=recording["mission"], difficulty=recording["difficulty"], size=size,
                     camera=recording["camera"], state_only=state_only, **render)
        try:
            if flight._state["data_hash"] != recording["initial_hash"]:
                raise ValueError("Replay differs at mission start. Check the archives and engine version")
            for i, step in enumerate(steps, 1):
                left = stop - flight._state["frame"]
                if not left:
                    break
                controls = {k: v for k, v in step.items() if k not in ("data_hash", "frames")}
                # An arbitrary tick has no reference hash. Check the full
                # step first, then return to its start and fly just the prefix.
                if left < step["frames"]:
                    flight.save()
                result = flight.step(frames=step["frames"], **controls)
                if result["advanced_frames"] != step["frames"] or result["data_hash"] != step["data_hash"]:
                    raise ValueError(f"Replay differs at step {i}, frame {result['frame']}: "
                                     f"expected {step['data_hash']}, got {result['data_hash']}")
                flight.verified_steps, flight.verified_through = i, result["frame"]
                if left < step["frames"]:
                    flight.restore()
                    flight._saves.clear()
                    flight.step(frames=left, **controls)
                    break
            return flight
        except BaseException:
            flight.close()
            raise
