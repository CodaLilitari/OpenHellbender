"""Fly the first campaign mission through the standalone MCP server.

    python3 -B tools/fly_morbos.py --host PROGRAM --game DIR

A closed-loop example and regression test. One ship, default difficulty, no
wingmen or graphics device. Each decision uses only observations from MCP.
No frame script, save files or precomputed positions.
"""
import argparse
import json
import math
from pathlib import Path

if __package__:
    from .mcp_client import Client
else:
    from mcp_client import Client


def distance(point):
    return math.hypot(point["height"], point["distance"])


def direction(ship, point):
    """From map bearing and elevation into a banking ship's right, up and forward."""
    pitch, roll, bearing = map(math.radians, (ship["pitch"], ship["roll"], point["bearing"]))
    forward = point["distance"] * math.cos(bearing)
    right = point["distance"] * math.sin(bearing)
    high = point["height"]
    up = high * math.cos(pitch) - forward * math.sin(pitch)
    size = distance(point) + .0001
    return ((right * math.cos(roll) - up * math.sin(roll)) / size,
            (right * math.sin(roll) + up * math.cos(roll)) / size,
            (forward * math.cos(pitch) + high * math.sin(pitch)) / size)


def stick(value):
    return round(max(-1, min(1, value)), 4)


def throttle(ahead, tight, length):
    if ahead < .3:
        return 5
    if ahead < .78:
        return 26
    if tight and ahead < .94:
        return 44
    if tight and length < 14:
        return 72
    return 100


def fly(call):
    state = call("ohb_start", mission=1, difficulty=1, width=640, height=480)
    guards = []
    previous = None
    for i in range(3400):
        if not state["in_flight"]:
            return state
        ship, goal = state["ship"], state["objective"]
        if goal["index"] != previous:
            previous = goal["index"]
            print(f"Tick {state['frame']:5}   objective {previous:2}   {goal['kind']:<10}   hull {ship['hull']:.1f}%")
        route = call("ohb_route")
        target = route["destination"]
        underground = ship["y"] < 0
        switch = route["action"] == "shoot_switch"
        fight = (route["actor"] is not None and route["terrain_line_of_sight"] and not switch
                 and distance(target) < (100 if underground else 65))

        # A tunnel guardian on a collision course takes priority, unless
        # stopping to fight would leave us under a moving door.
        if not underground or switch or ship["moving_terrain"]:
            guards = []
        elif i % 3 == 0:
            guards = call("ohb_things", nearest=6, flying=True, within=42)["things"]
        for guard in guards:
            if guard["friendly"] or guard["model"] not in ("cylon", "mtwship") or guard["y"] >= 0:
                continue
            if distance(guard) >= 35 or direction(ship, guard)[2] <= .5:
                continue
            if i % 3 == 0 and not call("ohb_route", actor=guard["index"])["terrain_line_of_sight"]:
                continue
            fight, target = True, guard
            break

        point = target if fight else route["next"] or target
        length = distance(point)
        tight = underground or route["ceiling_y"] is not None or length < 14
        # Climb past a tower that blocks a surface leg.
        if (not fight and route["action"] == "fly" and not route["leg_clear"] and ship["y"] > 0
                and route["ceiling_y"] is None and (length > 15 or "contact" in state.get("events", {}))):
            point = {**point, "height": max(point["height"], min(12, .45 * point["distance"]))}
        right, up, ahead = direction(ship, point)
        if ahead < 0:
            right = 1 if right >= 0 else -1
        gain = 3 if tight or fight else 2.25
        turn = stick(right * gain)
        frames = 8 if tight or switch or fight or ahead < .9 else 12
        speed = throttle(ahead, tight, length)
        if switch or (fight and distance(target) < 26) or (route["action"] == "wait_at_point" and length < 8):
            speed = 0
        if ship["moving_terrain"]:
            speed = max(73, speed)

        buttons, tap = [], []
        if ship["throttle"] < speed - (0 if speed == 100 else 6):
            buttons.append("accelerate")
        elif ship["throttle"] > speed + (0 if not speed else 6):
            buttons.append("decelerate")
        if (switch and ahead > .997) or (fight and ahead > .99) or (underground and not switch and ahead > .9):
            buttons.append("fire")
        if ship["shield_energy"] < 70 and ship["ship_energy"] > 23 and i % 3 == 0:
            tap.append("power_to_shields")
        if ship["weapon_energy"] < 40 and ship["ship_energy"] > 36 and i % 3 == 1:
            tap.append("power_to_weapons")
        # Compensate for the ship's automatic bank into a turn (flight/ship.c).
        state = call("ohb_step", frames=frames, buttons=buttons, tap=tap, turn=turn, pitch=stick(up * gain),
                     roll=stick(-.732 * turn), until=["objective", "destroyed"])
    return state


def check_restores(call):
    # Check the flight after the switches change again. The picture and
    # even the exact state at the point of a restore used to look correct.
    inputs = call("ohb_recording")
    call("ohb_replay", frame=0)
    count = 0
    for i, step in enumerate(inputs["steps"], 1):
        state = call("ohb_step", **{k: v for k, v in step.items() if k != "data_hash"})
        if state["data_hash"] != step["data_hash"]:
            raise SystemExit(f"Flight diverged after {count} restores at decision {i}, tick {state['frame']}")
        if "moving_terrain" in state["events"]:
            call("ohb_save")
            call("ohb_restore")
            count += 1
    if not count or call("ohb_recording") != inputs:
        raise SystemExit("Did not reproduce the same flight through the moving terrain")
    print(f"Verified {count} restores at moving terrain through the end of the mission.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--check-restores", action="store_true", help="also replay through a checkpoint at each moving door")
    parser.add_argument("--record", type=Path, help="optional new JSON file outside the checkout")
    args = parser.parse_args()
    with Client("--engine", "standalone", "--host", args.host, "--game", args.game, "--no-gpu") as client:
        end = fly(client.call)
        if args.record:
            recording = client.call("ohb_recording")
            with args.record.open("x", encoding="utf-8") as out:
                json.dump(recording, out, separators=(",", ":"))
        print(f"Tick {end['frame']:5}   {end['end']}   hull {end['ship']['hull']:.1f}%   hash {end['data_hash']}")
        if end["end"] != "won":
            raise SystemExit("The pilot did not finish Morbos")
        replay = client.call("ohb_replay")
        if (replay["end"], replay["data_hash"], replay["frame"]) != ("won", end["data_hash"], end["frame"]):
            raise SystemExit("Replay did not reproduce the win")
        print(f"Verified {replay['verified_steps']} decisions through tick {replay['verified_through']}.")
        if args.check_restores:
            check_restores(client.call)


if __name__ == "__main__":
    main()
