"""What the game's own data say about the flight, in plain units.

Lengths are the cockpit's: its "Dist" counts them, and flat out the ship does
16 of them a second. x grows to the east and z to the north, y is up; the
world is 1024 across and wraps around. Angles are degrees: heading 0 is north,
90 east; bearings are to the right of the nose, or to the left below zero.
Addresses and evidence: symbols/hellbender_retail.csv, docs/agent.md.
"""
import math
import struct

LEVEL, CLOAKED = 0x611C18, 0x51261C
SHIP, HULL, VELOCITY = 0x5B3830, 0x5B39EC, 0x5B3A00
SPEED, THROTTLE = 0x50CC50, 0x512588
WEAPON, WEAPON_BEFORE, AMMO, TARGET = 0x612220, 0x613C88, 0x61BCE0, 0x50E6FC
WEAPON_ENERGY, SHIP_ENERGY, SHIELD_ENERGY = 0x62D678, 0x62D63C, 0x62D6E0
OBJECTIVES, OBJECTIVE, DISTANCE, OBJECTIVE_COUNT = 0x625140, 0x6283BC, 0x6283C0, 0x6283AC
THINGS, TYPES, THING_COUNT = 0x50074C, 0x500748, 0x781848
OBJECTIVE_SIZE, THING_SIZE, TYPE_SIZE = 0x100, 0x194, 0x298
MAX_OBJECTIVES, MAX_THINGS, MAX_TYPES = 50, 500, 100
COCKPIT, CAMERA, MAP, CROSSHAIR = 0x5125D4, 0x512568, 0x512590, 0x512584
AFTERBURNER = 22
WEAPONS = (             # the pointers at 0x50E700, and the cockpit's words at 0x50E798
    "Purple Laser", "Servo Kinetic Laser", "Dispersion Cannon 14", "Rapid Fire Laser", "Fire Ball", "Green Laser",
    "Red Laser", "Blue Laser", "Bullet", "Purple Ball for Mine", "Blue Fireball for Artic", "Gold ball for Canyon",
    "Atom Weapon for asteroid", "Purple Ring", "Boss W6", "Boss W7", "Boss W8", "Enemy missile", "Dead On Missile",
    "Viper Missile", "Super missile", "Smart bomb", "Afterburner", "Valkyrie Cannon", "Cruise Missile",
    "Cluster Missile", "MIRV Missile", "Guided MIRV Missile", "Floating Mine", "Cloak", "Super Weapon")
COCKPITS, CAMERAS = ("none", "gauges", "full"), ("cockpit", "chase", "outside")
KINDS = {0: "target", 1: "tunnel", 2: "checkpoint", 3: "jump", 4: "exit", 5: "guardian", 6: "start", 7: "sync",
         8: "restore", 9: "end", 11: "beacon", 12: "establish", 13: "message", 14: "target", 15: "player"}
FLYING = frozenset((2, 4, 7, 8, 16, 17, 18, 25, 26, 28, 29, 32, 35, 38, 39, 40, 43, 44, 46, *range(48, 61), 63, 64))   # 0x40DCA0
GONE = 301                # a thing's state once it is blown up (the radar leaves it out, 0x436FE0)


def _words(memory, address, count):
    return struct.unpack(f"<{count}i", memory((address, 4 * count))[0])


def _text(data):
    return data.split(b"\0", 1)[0].decode("latin-1").strip()


def _part(value):
    """A gauge, 65536 or 65535 when full, in percent."""
    return round(max(0, min(value, 65536)) / 655.36, 1)


def _degrees(turn):
    """65536 a turn, as -180 to 180."""
    return round(((turn + 32768) % 65536 - 32768) * 360 / 65536, 1)


def _way(ship, x, y, z):
    """From the ship: distance on the map, bearing, height above it."""
    dx, dz = ((d + 512) % 1024 - 512 for d in (x - ship["x"], z - ship["z"]))
    bearing = math.degrees(math.atan2(dx, dz)) - ship["heading"]
    return {"distance": round(math.hypot(dx, dz), 1), "bearing": round((bearing + 180) % 360 - 180, 1),
            "height": round(y - ship["y"], 1)}


def _ship(memory):
    x, y, z, pitch, bank, heading = _words(memory, SHIP, 6)
    velocity = _words(memory, VELOCITY, 3)
    return motion((x, y, z), (pitch, bank, heading), velocity, _words(memory, SPEED, 1)[0])


def motion(at, angles, velocity, speed):
    """The same positions and rates from typed engine fields or retail memory."""
    x, y, z = at
    pitch, bank, heading = angles
    return {"x": round(x / 65536, 2), "y": round(y / 65536, 2), "z": round(z / 65536, 2),
            "heading": round(heading % 65536 * 360 / 65536, 1), "pitch": _degrees(-pitch), "roll": _degrees(-bank),
            "speed": round(speed / 65536, 2),
            "velocity": [round(v / 65536, 2) for v in velocity]}


def _things(memory):
    """(raw things, how many, raw types): empty before a level is loaded."""
    base, count, types = (_words(memory, a, 1)[0] & 0xFFFFFFFF for a in (THINGS, THING_COUNT, TYPES))
    if not base or not types or not 0 < count <= MAX_THINGS:
        return b"", 0, b""
    return (*memory((base, count * THING_SIZE)), count, *memory((types, MAX_TYPES * TYPE_SIZE)))


def _thing(ship, raw, types, index):
    f = struct.unpack_from("<10i", raw, index * THING_SIZE)
    kind_at = f[6] * TYPE_SIZE
    if not 0 <= f[6] < MAX_TYPES:
        return None
    kind = struct.unpack_from("<i", types, kind_at + 0xC)[0]
    x, y, z = (v / 65536 for v in f[:3])
    return {"index": index, "about": _text(types[kind_at + 0xF0:kind_at + 0x240]),
            "model": _text(types[kind_at + 0x44:kind_at + 0x64]).removesuffix(".bin"),
            "flies": kind in FLYING, "health": _part(65536 * f[7] // f[9]) if f[9] > 0 else 0.0,
            "x": round(x, 1), "y": round(y, 1), "z": round(z, 1), **_way(ship, x, y, z)}


def _alive(raw, index):
    at = index * THING_SIZE
    return struct.unpack_from("<i", raw, at + 0x1C)[0] > 0 and struct.unpack_from("<i", raw, at + 0x64)[0] != GONE


def _objective(ship, data, index, raw, count):
    x, y, z, kind = struct.unpack_from("<4i", data)
    shown, _, done = struct.unpack_from("<3i", data, 0x60)
    out = {"index": index, "kind": KINDS.get(kind, str(kind)), "text": _text(data[0x10:0x60]), "done": bool(done),
           "x": round(x / 65536, 1), "y": round(y / 65536, 1), "z": round(z / 65536, 1),
           **_way(ship, x / 65536, y / 65536, z / 65536)}
    if kind == 0:                                        # how many targets, and which things they are
        many, *which = struct.unpack_from("<17i", data, 0xBC)
        which = [i for i in which[:max(0, min(many, 16))] if 0 <= i < count]
        out["targets"] = which
        out["targets_left"] = sum(_alive(raw, i) for i in which)
    elif kind == 5:                                      # a guardian: the thing itself, whose health the cockpit shows
        out["targets"] = list(struct.unpack_from("<1i", data, 0xBC))
    return out


def objectives(memory):
    """Every point of the mission, in its order."""
    count = _words(memory, OBJECTIVE_COUNT, 1)[0]
    if not 0 < count <= MAX_OBJECTIVES:
        return []
    ship, (raw, things_count, _) = _ship(memory), _things(memory)
    data, = memory((OBJECTIVES, count * OBJECTIVE_SIZE))
    found = [_objective(ship, data[i * OBJECTIVE_SIZE:(i + 1) * OBJECTIVE_SIZE], i, raw, things_count) for i in range(count)]
    return [o for o in found if o["kind"] not in ("end", "sync")]


def things(memory, nearest=12, within=None):
    """What is alive in the level, the nearest first."""
    ship, (raw, count, types) = _ship(memory), _things(memory)
    found = [t for i in range(count) if _alive(raw, i) and (t := _thing(ship, raw, types, i))]
    return nearby(found, nearest, within)


def nearby(found, nearest, within):
    found.sort(key=lambda t: math.hypot(t["distance"], t["height"]))
    if within is not None:
        found = [t for t in found if t["distance"] <= within]
    return found[:nearest]


def view(memory):
    """What is on the screen: the keys instruments, change_view, map and crosshair turn each on by one."""
    cockpit, camera, chart, cross = (_words(memory, a, 1)[0] for a in (COCKPIT, CAMERA, MAP, CROSSHAIR))
    return {"camera": CAMERAS[camera] if camera in (0, 1, 2) else str(camera),
            "cockpit": COCKPITS[cockpit] if cockpit in (0, 1, 2) else str(cockpit), "map": bool(chart), "crosshair": bool(cross)}


def read(memory):
    """The flight at this pause. Outside a mission most of it is what the last one left."""
    ship = _ship(memory)
    weapon, before, target = (_words(memory, a, 1)[0] for a in (WEAPON, WEAPON_BEFORE, TARGET))
    ammo = _words(memory, AMMO, 2 * len(WEAPONS))[::2]
    ship.update(throttle=_part(_words(memory, THROTTLE, 1)[0]), afterburner=weapon == AFTERBURNER,
                cloaked=bool(_words(memory, CLOAKED, 1)[0]),
                hull=_part(_words(memory, HULL, 1)[0]), fuel=_part(ammo[AFTERBURNER]),
                weapon_energy=_part(_words(memory, WEAPON_ENERGY, 1)[0]),
                ship_energy=_part(_words(memory, SHIP_ENERGY, 1)[0]),
                shield_energy=_part(_words(memory, SHIELD_ENERGY, 1)[0]))
    chosen = before if weapon == AFTERBURNER else weapon
    raw, count, types = _things(memory)
    out = {"level_index": _words(memory, LEVEL, 1)[0], "ship": ship,
           "weapon": WEAPONS[chosen] if 0 <= chosen < len(WEAPONS) else None,
           "ammo": {name: n if n >= 0 else "unlimited" for i, (name, n) in enumerate(zip(WEAPONS, ammo))
                    if n and i != AFTERBURNER},
           "objective": None, "target": None, "view": view(memory)}
    now, points = _words(memory, OBJECTIVE, 1)[0], _words(memory, OBJECTIVE_COUNT, 1)[0]
    if 0 <= now < points <= MAX_OBJECTIVES:
        data, = memory((OBJECTIVES + now * OBJECTIVE_SIZE, OBJECTIVE_SIZE))
        out["objective"] = _objective(ship, data, now, raw, count)
    if 0 <= target < count:
        out["target"] = _thing(ship, raw, types, target)
    return out
