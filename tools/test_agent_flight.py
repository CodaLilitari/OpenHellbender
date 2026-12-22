"""Every control does what its name says, and the state says what the game
shows: flown in a private game. Linux and Windows."""
import argparse
import math
from pathlib import Path
import struct

if __package__:
    from .ohb_agent import Game
    from .ohb_state import DISTANCE
else:
    from ohb_agent import Game
    from ohb_state import DISTANCE


def shown_distance(game):
    return struct.unpack("<i", game.read((DISTANCE, 4))[0])[0]


def clamp(value):
    return max(-1.0, min(1.0, value))


def controls(options):
    with Game(options.host, options.game, options.mode, ini=options.ini) as game:
        s = game.step(6000)
        ship = s["ship"]
        assert s["in_flight"] and not s["dialog"] and s["level_index"] == 0 and s["weapon"] == "Valkyrie Cannon"
        assert ship["speed"] == 0 and ship["throttle"] == 0 and ship["hull"] == 100 and ship["fuel"] == 100
        assert s["objective"]["index"] == 1 and s["objective"]["kind"] == "target" and s["objective"]["targets_left"] == 5
        assert abs(s["objective"]["distance"] - shown_distance(game)) < 1.5

        s = game.step(2500, ["accelerate"])
        assert s["held"] == ["accelerate"] and s["ship"]["throttle"] == 100 and s["ship"]["speed"] == 16
        before, s = s, game.step(1000)
        assert not s["held"] and s["ship"]["speed"] == 16                                   # the throttle stays
        gone = math.hypot(s["ship"]["x"] - before["ship"]["x"], s["ship"]["z"] - before["ship"]["z"])
        assert abs(gone - 16 * s["elapsed_us"] / 1e6) < 0.5, gone                           # units a second, as it says

        def turned(**how):
            was = game.state()["ship"]
            now = game.step(500, **how)["ship"]
            game.step(700)
            return (now["heading"] - was["heading"] + 180) % 360 - 180, now
        right, _ = turned(turn=1)
        left, _ = turned(turn=-1)
        half, _ = turned(turn=0.5)
        assert right > 20 and left < -20 and 5 < half < right, (right, left, half)
        _, up = turned(pitch=1)
        _, down = turned(pitch=-1)
        assert up["pitch"] > 15 and up["velocity"][1] > 3 and down["pitch"] < up["pitch"] - 15, (up, down)
        _, roll = turned(buttons=["roll_right"])
        assert roll["roll"] > 10, roll
        game.step(2000)                                                                     # it levels by itself
        _, roll = turned(buttons=["roll_left"])
        assert roll["roll"] < -10, roll

        for button, name in (("viper_missile", "Viper Missile"), ("cruise_missile", "Cruise Missile"),
                             ("dead_on_missile", "Dead On Missile"), ("servo_kinetic", "Servo Kinetic Laser"),
                             ("valkyrie", "Valkyrie Cannon")):
            s = game.step(300, tap=[button])
            assert s["weapon"] == name and not s["held"], (button, s["weapon"])
        s = game.step(1000, ["afterburner"])
        assert s["ship"]["afterburner"] and s["ship"]["speed"] > 40 and s["ship"]["fuel"] < 99 and s["weapon"] == "Valkyrie Cannon"
        s = game.step(1000)
        assert not s["ship"]["afterburner"] and s["ship"]["speed"] == 16

        was = s["ship"]
        s = game.step(300, tap=["power_to_weapons"])
        assert 12 < s["ship"]["weapon_energy"] - was["weapon_energy"] < 13, (was, s["ship"])        # an eighth
        assert s["ship"]["ship_energy"] < was["ship_energy"] - 12
        was = s["ship"]
        s = game.step(300, tap=["power_to_shields"])
        assert 12 < s["ship"]["shield_energy"] - was["shield_energy"] < 13, (was, s["ship"])
        s = game.step(500, ["cloak"])
        assert s["ship"]["cloaked"] and not game.step(300)["ship"]["cloaked"]               # for as long as it is held
        s = game.step(300, tap=["next_objective"])
        assert s["objective"]["index"] == 2 and abs(s["objective"]["distance"] - shown_distance(game)) < 1.5
        mission = game.objectives()
        assert [o["index"] for o in mission[:4]] == [0, 1, 2, 3] and mission[0]["done"] and not mission[1]["done"]
        assert mission[2]["text"] == s["objective"]["text"]
        near = game.things(500)
        assert len(near) > 200 and [t["distance"] for t in game.things(5, within=200)]
        assert all(0 < t["health"] <= 100 and -180 <= t["bearing"] <= 180 for t in near)
        s = game.step(2500, ["decelerate"])
        assert s["ship"]["throttle"] == 0 and s["ship"]["speed"] == 0
        assert s["view"] == {"camera": "cockpit", "cockpit": "full", "map": False, "crosshair": True}
        s = game.step(300, tap=["change_view", "instruments", "map", "crosshair"])
        assert s["view"] == {"camera": "chase", "cockpit": "none", "map": True, "crosshair": False}, s["view"]
        s = game.step(300, tap=["instruments"])
        s = game.go_to_mission(4)
        assert s["level_index"] == 3 and s["in_flight"] and s["objective"]["text"].startswith("Destroy the Communications Relay")
        assert s["view"]["cockpit"] == "gauges" and s["view"]["map"] and not s["view"]["crosshair"], s["view"]
        return s


def hunt(options):
    """Fly to the nearest fighter, by the state alone, lock a missile on it and shoot it down."""
    with Game(options.host, options.game, options.mode, ini=options.ini) as game:
        game.step(6000)
        s = game.step(1500, ["accelerate"], tap=["viper_missile"])
        prey = next(t for t in game.things(500) if t["flies"] and t["y"] > 30)
        assert prey["health"] == 100
        locked = shots = 0
        for _ in range(400):
            now = next((t for t in game.things(500) if t["index"] == prey["index"]), None)
            if now is None:
                break
            climb = math.degrees(math.atan2(now["height"], max(now["distance"], 0.1))) - s["ship"]["pitch"]
            ahead = abs(now["bearing"]) < 8 and abs(climb) < 8 and now["distance"] < 60
            if s["target"] and s["target"]["index"] == prey["index"]:
                locked += 1
            missiles = s["ammo"].get("Viper Missile", 0)
            if not missiles and s["weapon"] == "Viper Missile":
                s = game.step(200, tap=["valkyrie"])
            tap = ["missile_lock"] if ahead and not s["target"] and missiles else ["fire"] if ahead and missiles else []
            s = game.step(200, ["fire"] if ahead and not missiles else [], tap=tap,
                          turn=clamp(now["bearing"] / 25), pitch=clamp(climb / 20))
            shots += s["ammo"].get("Viper Missile", 0) < missiles
        else:
            raise AssertionError(f"never shot it down: {now}")
        assert shots or locked
        return s, prey, shots, locked


def menus(options):
    """The title's menu bar and the first dialog, with the mouse."""
    with Game(options.host, options.game, "software", "menu", options.ini) as game:
        s = game.step(4000)
        assert s["menu_bar"] and not s["in_flight"] and game.image()[:2] == (640, 500)
        s = game.step(500, click=(20, 10))                                                  # Game
        assert s["dialog"]
        s = game.step(500, click=(50, 32))                                                  # New Game
        assert s["dialog"] and s["menu_bar"]
        s = game.step(6000, click=(434, 231))                                               # Begin Mission
        assert s["in_flight"] and not s["dialog"] and not s["menu_bar"], s
        s = game.step(500, tap=["escape"])                                                  # End without saving? (Y/N)
        assert not s["in_flight"]
        s = game.step(1500, tap=["key_n"])
        assert s["in_flight"]
    with Game(options.host, options.game, "software", "dialog", options.ini) as game:
        assert game.step(4000)["dialog"]
        s = game.step(1000, click=(365, 281))                                               # New Game
        s = game.step(6000, tap=["enter"])                                                  # Begin Mission
        assert s["in_flight"] and not s["dialog"], s
        return s


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--mode", choices=("software", "d3d", "wide"), default="software")
    options = parser.parse_args()
    s = controls(options)
    print("controls passed, frame", s["frame"], "data", s["data_hash"], flush=True)
    s, prey, shots, locked = hunt(options)
    print(f"hunt passed, frame {s['frame']} data {s['data_hash']}: {prey['about'][:18]!r} down after {shots} missiles, "
          f"locked on for {locked} steps", flush=True)
    s = menus(options)
    print("menus passed, frame", s["frame"], "data", s["data_hash"], flush=True)


if __name__ == "__main__":
    main()
