"""Stage an isolated replay install. Leave the source, saves and settings alone."""
import shutil

# The game's controls as an agent names them: what HELLBEND.INI calls each, and
# the key it is on (a scan code) unless the settings say otherwise.
CONTROLS = {
    "left": ("leftKey", 75), "right": ("rightKey", 77), "up": ("upKey", 72), "down": ("downKey", 80),
    "roll_left": ("rollLeftKey", 71), "roll_right": ("rollRightKey", 73), "accelerate": ("throttleUpKey", 45),
    "decelerate": ("throttleDownKey", 44), "fire": ("fireKey", 57), "afterburner": ("weaponKey", 33),
    "missile_lock": ("keyMissileLock", 47), "valkyrie": ("keyVulcanCannon", 41),
    "dispersion": ("keyDispersionCannon", 2), "servo_kinetic": ("keySKL", 3), "rapid_fire": ("keyRFL20", 4),
    "dead_on_missile": ("keyDOM", 5), "cruise_missile": ("keyCruiseMissile", 6),
    "viper_missile": ("keyViperMissile", 7), "cluster_missile": ("keyClusterMissile", 8),
    "mirv_missile": ("keyMIRVMissile", 9), "guided_mirv": ("keyGuidedMIRV", 10), "mine": ("keyMine", 11),
    "previous_weapon": ("keySelectPrevWeapon", 12), "next_weapon": ("keySelectNextWeapon", 13),
    "cloak": ("keyCloak", 46), "beacon": ("keyBeacon", 48), "headlight": ("keyHeadlight", 38),
    "power_to_weapons": ("keyTransferWeapon", 51), "power_to_shields": ("keyTransferShields", 52),
    "nav_computer": ("keyNaviComp", 49), "next_objective": ("keyNavChoose", 15), "map": ("keyMap", 50),
    "map_zoom_in": ("keyMapZoomIn", 26), "map_zoom_out": ("keyMapZoomOut", 27), "crosshair": ("keyCrosshair", 20),
    "change_view": ("keyChangeViews", 24), "instruments": ("keyInstrument", 23), "labels": ("keyCockpitLabel", 53),
    "look_left": ("keyViewLeft", 82), "look_right": ("keyViewRight", 83), "look_ahead": ("keyViewForward", 74),
    "look_back": ("keyViewBack", 78),
}
# Windows' virtual key of each scan code the game's settings can hold.
VIRTUAL_KEYS = {
    1: 0x1B, 12: 0xBD, 13: 0xBB, 14: 0x08, 15: 0x09, 26: 0xDB, 27: 0xDD, 28: 0x0D, 29: 0x11, 39: 0xBA, 40: 0xDE,
    41: 0xC0, 42: 0x10, 43: 0xDC, 51: 0xBC, 52: 0xBE, 53: 0xBF, 55: 0x6A, 56: 0x12, 57: 0x20, 71: 0x24, 72: 0x26,
    73: 0x21, 74: 0x6D, 75: 0x25, 77: 0x27, 78: 0x6B, 79: 0x23, 80: 0x28, 81: 0x22, 82: 0x2D, 83: 0x2E, 87: 0x7A,
    88: 0x7B, **{59 + i: 0x70 + i for i in range(10)}, **{2 + i: ord(c) for i, c in enumerate("1234567890")},
    **{16 + i: ord(c) for i, c in enumerate("QWERTYUIOP")}, **{30 + i: ord(c) for i, c in enumerate("ASDFGHJKL")},
    **{44 + i: ord(c) for i, c in enumerate("ZXCVBNM")},
}
# Keys of their own names: menus and dialogs want them whatever the settings say.
KEYS = {"enter": 0x0D, "escape": 0x1B, "tab": 0x09, "space": 0x20, "backspace": 0x08, "shift": 0x10,
        **{f"f{i}": 0x6F + i for i in range(1, 13) if i != 10},
        **{f"key_{c.lower()}": ord(c) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"}}


def game_keys(ini):
    """{name: virtual key} of everything an agent can press, by these settings."""
    settings = {}
    for line in ini.read_text("latin-1").splitlines() if ini.is_file() else ():
        name, found, value = line.partition("=")
        if found and value.strip().isdigit():
            settings[name.strip().lower()] = int(value)
    keys = dict(KEYS)
    for name, (setting, usual) in CONTROLS.items():
        key = VIRTUAL_KEYS.get(settings.get(setting.lower(), usual))
        if key:
            keys[name] = key
    return keys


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
    if ini.is_file():
        shutil.copyfile(ini, game / "system/HELLBEND.INI")
    if movies:
        story = game / "system/Story"
        story.mkdir()
        for path in (source / "system/Story").iterdir():
            if path.is_file() and path.suffix.lower() == ".smk":
                shutil.copyfile(path, story / path.name)
