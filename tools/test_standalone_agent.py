"""Exercise the actual standalone pipes, Python interface and stdio MCP server.

    python3 -B tools/test_standalone_agent.py --host PROGRAM --game DIR [--all-missions] [--no-gpu]

Uses the player's archives in place. No window, installed profiles or multiplayer.
"""
import argparse
from copy import deepcopy
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

if __package__:
    from .fly_morbos import fly
    from .mcp_client import Client, ToolError
    from .ohb_agent import HEAD, Refused
    from .standalone_agent import HZ, StandaloneGame
    from .test_own_campaign import LEVELS
else:
    from fly_morbos import fly
    from mcp_client import Client, ToolError
    from ohb_agent import HEAD, Refused
    from standalone_agent import HZ, StandaloneGame
    from test_own_campaign import LEVELS


def digest(data):
    return hashlib.sha256(data).hexdigest()


class Flight(unittest.TestCase):
    def flight(self, **options):
        options.setdefault("state_only", True)
        return StandaloneGame(HOST, GAME, **options)

    def test_pipe(self):
        # Raw requests exercise the C checks independently of Python validation.
        args = [HOST, "--agent", "--state-only", "--game", GAME]
        requests = [HEAD.pack(99, 0), HEAD.pack(1, 44) + bytes(44), HEAD.pack(2, 20) + bytes(20),
                    HEAD.pack(5, 4) + struct.pack("<I", 4), HEAD.pack(6, 4) + bytes(4),
                    HEAD.pack(11, 4) + bytes(4), HEAD.pack(11, 12) + bytes(12),
                    HEAD.pack(11, 12) + struct.pack("<3i", 0, 0, -128 * 65536 - 1)]
        p = subprocess.run(args, input=b"".join(requests), capture_output=True, timeout=45, check=True)
        offset = 0
        for i in range(1 + len(requests)):
            refused, size = HEAD.unpack_from(p.stdout, offset)
            self.assertEqual(refused, int(i > 0))
            offset += HEAD.size
            data = p.stdout[offset:offset + size]
            self.assertEqual(len(data), size)
            if i == 0:
                self.assertEqual(json.loads(data)["state"]["frame"], 0)
            else:
                self.assertTrue(data.decode())
            offset += size
        self.assertEqual(offset, len(p.stdout))
        for data in (b"\1", HEAD.pack(1, 44) + b"\0", HEAD.pack(1, 0xffffffff)):
            p = subprocess.run(args, input=data, capture_output=True, timeout=45)
            self.assertEqual(p.returncode, 1)
        with tempfile.TemporaryDirectory() as folder:
            for other in (["--mission", "24"], ["--mission", "1.5"], ["--size", "4096x2160"],
                          ["--shot", "unexpected.png"], ["--host", "Test"], ["--run", "1"], ["--check-game"]):
                p = subprocess.run([*args, *other], input=b"", capture_output=True, cwd=folder, timeout=15)
                self.assertEqual(p.returncode, 2, other)
            self.assertFalse(list(Path(folder).iterdir()))

    def test_flight(self):
        with patch.dict(os.environ, SDL_VIDEO_DRIVER="no-such-driver", SDL_AUDIO_DRIVER="no-such-driver"), self.flight() as g:
            directory = Path(g.temp.name)
            self.assertFalse((directory / "game").exists())
            first = g.state()
            self.assertEqual((first["frame"], first["virtual_us"], first["mission"], first["level"].lower()), (0, 0, 1, "morbos"))
            self.assertEqual(first["objective"]["targets_left"], 5)
            self.assertEqual(first["objective"], g.objectives()[1])
            self.assertEqual(first["weapon"], "Valkyrie Cannon")
            self.assertTrue(len(g.things(500)) > 200)
            for t in g.things(12, within=200):
                self.assertLessEqual(t["distance"], 200)
                self.assertTrue(-180 <= t["bearing"] <= 180)
            with self.assertRaises(Refused):
                g.image()
            with self.assertRaises(Refused):
                g.restore(4)
            for values in ({"milliseconds": 0}, {"buttons": ["fire", "fire"]}, {"frames": 3601}, {"roll": float("nan")},
                           {"turn": True}, {"mouse": [1]}, {"buttons": ["faster"], "tap": ["accelerate"]}, {"tap": ["talk"]}):
                with self.assertRaises(ValueError, msg=values):
                    g.step(**values)
            self.assertEqual(g.state(), first)
            self.assertEqual(g.recording()["steps"], [])
            first["ship"].clear()
            self.assertEqual(g.state()["ship"]["hull"], 100)
            self.assertEqual(g.step(1)["advanced_frames"], 1)
            self.assertEqual(g.step(17)["advanced_frames"], 2)
            self.assertEqual(g.step(500, frames=3)["advanced_frames"], 3)
            s = g.step(1000, buttons=["accelerate"])
            self.assertEqual(s["ship"]["throttle"], 100)
            self.assertEqual(s["elapsed_us"], 1_000_000)
            self.assertEqual(s["held"], ["accelerate"])
            turned = g.step(frames=23, turn=.62, pitch=.4)
            self.assertGreater(turned["ship"]["heading"], s["ship"]["heading"] + 10)
            self.assertGreater(turned["ship"]["pitch"], 10)
            self.assertEqual(turned["held"], [])
            self.assertEqual(g.step(frames=1, tap=["next_objective"])["objective"]["index"], 2)
            self.assertEqual(g.step(frames=9, buttons=["next_objective"])["objective"]["index"], 2)
            g.step(frames=1)
            self.assertEqual(g.step(frames=1, tap=["next_objective"], shift=True)["objective"]["index"], 1)
        self.assertFalse(directory.exists())

    def test_branch(self):
        down = ["accelerate", "left", "fire", "headlight", "map", "change_view"]
        with self.flight() as g:
            g.save()
            g.step(frames=12, buttons=down, mouse=[66, 22], roll=-.3)
            branch = g.state()
            self.assertEqual(branch["mouse"], [66, 22])
            self.assertTrue(branch["ship"]["headlight"] and branch["view"]["map"])
            self.assertEqual(branch["view"]["camera"], "chase")
            g.save(2)
            g.step(frames=48, buttons=down, roll=-.3)
            expected = g.state()
            g.save(4)
            g.restore()
            self.assertEqual(g.recording()["steps"], [])
            g.step(frames=60, buttons=down, mouse=[66, 22], roll=-.3)
            self.assertEqual(g.state(), expected)
            self.assertEqual(g.restore(2), branch)
            self.assertEqual(g.step(frames=5, center=True, buttons=["slower"])["mouse"], [0, 0])
            self.assertEqual(g.restore(4), expected)
            self.assertEqual([s["frames"] for s in g.recording()["steps"]], [12, 48])
            recording = json.loads(json.dumps(g.recording()))
        with StandaloneGame.replay(HOST, GAME, recording, state_only=True) as replay:
            self.assertEqual(replay.state(), expected)
            self.assertEqual(replay.recording(), recording)

    def test_events(self):
        with self.flight(size=(640, 480)) as g:
            for invalid in (["fuel"], ["lock", "lock"], "damage", [5]):
                with self.assertRaises(ValueError):
                    g.step(frames=1, until=invalid)
            self.assertEqual(g.state()["frame"], 0)
            g.save()
            # The lock is inside a long turn. Verify the exact tick by
            # flying it again one frame at a time, without any stop flags.
            g.step(frames=90, buttons=["accelerate"], tap=["viper_missile"])
            g.save(2)
            stopped = g.step(frames=150, turn=1, until=["lock", "damage"])
            self.assertEqual(stopped["stopped_on"], ["lock"])
            self.assertLess(stopped["advanced_frames"], 150)
            self.assertEqual(stopped["events"]["lock"], stopped["frame"])
            locked = g.state()
            recording = g.recording()
            self.assertEqual(recording["steps"][-1]["frames"], stopped["advanced_frames"])
            self.assertNotIn("until", recording["steps"][-1])
            history = g.events(types=["lock"])
            self.assertEqual(history["events"], [{"frame": stopped["frame"], "step": 2, "types": ["lock"]}])
            g.restore(2)
            self.assertFalse(g.events()["events"])
            for _ in range(150):
                if g.step(frames=1, turn=1)["target"]:
                    break
            self.assertEqual(g.state(), locked)
            g.restore()
            selected = g.step(frames=120, tap=["next_objective"], until=["objective"])
            self.assertEqual(selected["frame"], 1)
            self.assertEqual(selected["events"]["objective"], 1)
            self.assertEqual(selected["advanced_frames"], 1)
        with StandaloneGame.replay(HOST, GAME, recording, state_only=True) as replay:
            self.assertEqual(replay.state(), locked)
            self.assertEqual(replay.events(types=["lock"]), history)
            self.assertFalse(replay.events(after=history["frame"])["events"])

    def test_route(self):
        with self.flight() as g:
            g.save()
            first = g.state()
            nearby = g.things(3)
            route = g.route()
            self.assertEqual(route, g.route(objective=first["objective"]["index"]))
            self.assertIn(route["actor"], first["objective"]["targets"])
            self.assertEqual(route["action"], "fly")
            self.assertNotIn("guns_clear", route)
            self.assertFalse(route["terrain_line_of_sight"])
            self.assertTrue(route["leg_clear"])
            self.assertLess(route["next"]["distance"], route["destination"]["distance"])
            later = g.route(objective=7)
            self.assertEqual(len(later["gate"]), 3)
            self.assertEqual(later, g.route(objective=7, gate=later["gate"]))
            self.assertEqual(route, g.route())
            self.assertLess(route["floor_y"], first["ship"]["y"])
            self.assertIsNone(route["ceiling_y"])
            with self.assertRaises(ValueError):
                g.route(actor=3, objective=1)
            with self.assertRaises(Refused):
                g.route(actor=0x7fffffff)
            for item in nearby:
                self.assertEqual(g.route(actor=item["index"])["actor"], item["index"])
            self.assertEqual(g.state(), first)
            self.assertEqual(g.recording()["steps"], [])
            g.step(frames=135, buttons=["accelerate"])
            self.assertNotEqual(g.route()["next"], route["next"])
            g.restore()
            self.assertEqual(g.route(), route)

    def test_radar(self):
        # The final mission starts in a firefight. Do not mutate actor
        # parts, resample AI, or advance the game to gather information.
        with self.flight(mission=23) as g:
            before = g.state()
            g.save()
            radar = g.radar(64, armed=True)
            self.assertGreater(len(radar["contacts"]), 1)
            self.assertTrue(all(t["reload_seconds"] > 0 for t in radar["contacts"]))
            self.assertTrue(all(len(t["velocity"]) == 3 for t in radar["contacts"]))
            self.assertEqual(radar["contacts"][:2], g.radar(2, armed=True)["contacts"])
            self.assertEqual(before, g.state())
            g.step(frames=80, buttons=["accelerate"])
            observed = g.radar(64)
            self.assertEqual(observed["frame"], 80)
            bolt = observed["projectiles"][0]
            self.assertFalse(bolt["missile"])
            self.assertTrue(0 < bolt["seconds_left"] < 2)
            g.step(frames=1)
            later = g.radar(64)["projectiles"][0]
            self.assertEqual(bolt["velocity"], later["velocity"])
            self.assertAlmostEqual(bolt["seconds_left"] - later["seconds_left"], 1 / 60, delta=.001)
            for k, speed in zip("xyz", bolt["velocity"]):
                self.assertAlmostEqual(later[k] - bolt[k], speed / 60, delta=.11)
            g.restore()
            self.assertEqual(radar, g.radar(64, armed=True))
            g.step(frames=80, buttons=["accelerate"])
            self.assertEqual(observed, g.radar(64))
            with self.assertRaises(ValueError):
                g.radar(65)
            with self.assertRaises(ValueError):
                g.radar(armed=1)

    def test_clearance(self):
        with self.flight() as g:
            before = g.state()
            sample = g.clearance()
            self.assertEqual(sample["frame"], 0)
            self.assertEqual(len(sample["probes"]), 18)
            self.assertEqual(sample["probes"][0]["offset"], [0, 0, 32])
            self.assertEqual(sample["probes"][4]["offset"], [32, 0, 0])
            self.assertEqual(sample["probes"][-1]["offset"], [0, -32, 0])
            rays = [[0, 1, 0], [0, -128, 0], [0, -2, 0], [0, -128, 0]]
            a, b, c, d = g.clearance(rays)["probes"]
            self.assertTrue(a["clear"] and c["clear"])
            self.assertFalse(b["clear"])
            self.assertEqual(b, d)
            self.assertTrue(c["free"] < b["free"] < 128)
            self.assertEqual(g.clearance(), sample)
            for bad in ([], [[1, 0, 0]] * 33, [[0, 0, 0]], [[129, 0, 0]], [[1, math.nan, 2]], [[0]], ["xyz"]):
                with self.assertRaises(ValueError):
                    g.clearance(bad)
            self.assertEqual(g.state(), before)
            self.assertFalse(g.recording()["steps"])
            g.step(frames=20, buttons=["accelerate"])
            self.assertEqual(g.clearance()["frame"], 20)
            recording = g.recording()
        with StandaloneGame.replay(HOST, GAME, recording, state_only=True) as g:
            self.assertEqual(g.recording(), recording)

    def test_pickups(self):
        with self.flight(mission=3) as g:
            before = g.recording()
            goal = next(q for q in g.objectives() if q.get("action") == "collect_message")
            pod = next(q for q in g.pickups(299, category="other") if q["kind"] == "message")
            self.assertGreater(pod["radius"], 0)
            self.assertNotIn(pod, g.pickups(category="repair"))
            route = g.route(pickup=pod["index"])
            self.assertEqual(route["pickup"], pod["index"])
            self.assertIsNone(route["actor"])
            self.assertIsNone(route["objective"])
            self.assertEqual(route["destination"], g.route(objective=goal["index"])["destination"])
            for k in "xyz":
                self.assertEqual(route["destination"][k], pod[k])
            with self.assertRaises(ValueError):
                g.pickups(category="alligator")
            with self.assertRaises(ValueError):
                g.route(actor=1, pickup=0)
            with self.assertRaises(Refused):
                g.route(pickup=298)
            for bad in ([], [0, 0, -1], [0, 0, 9], [32768, 0, 0], [0, 65536, 0]):
                with self.assertRaises(ValueError):
                    g.route(gate=bad)
            self.assertEqual(before, g.recording())

    def test_rewind(self):
        # Cut through a tap with a mouse delta. The containing step's hash
        # must be checked, even though there is no reference at frame 13.
        with self.flight() as g:
            g.step(frames=11, buttons=["accelerate"])
            g.save()
            stick = dict(tap=["map", "right"], mouse=[14, 42], turn=.25)
            g.step(frames=31, **stick)
            recording = g.recording()
            g.restore()
            g.step(frames=2, **stick)
            expected = g.state()
            prefix = g.recording()
        with StandaloneGame.replay(HOST, GAME, recording, state_only=True, frame=13) as replay:
            self.assertEqual(replay.state(), expected)
            self.assertEqual(replay.recording(), prefix)
            self.assertEqual((replay.verified_steps, replay.verified_through), (2, 42))
            with self.assertRaises(Refused):
                replay.restore()
        for tick in (-1, 43, True):
            with self.assertRaises(ValueError):
                StandaloneGame.replay(HOST, GAME, recording, state_only=True, frame=tick)
        recording["steps"][1]["tap"] = []
        with self.assertRaisesRegex(ValueError, "step 2"):
            StandaloneGame.replay(HOST, GAME, recording, state_only=True, frame=13)

    def test_mission_end(self):
        # On the hardest setting this straight course loses a ship in the
        # second minute. Stop at the terminal tick even in a long request.
        with self.flight(mission=12, difficulty=3) as g:
            g.step(frames=3600, buttons=["accelerate"])
            g.save()
            end = g.step(frames=3600)
            self.assertEqual(end["end"], "lost")
            self.assertFalse(end["in_flight"])
            self.assertLess(end["advanced_frames"], 3600)
            g.save(2)
            with self.assertRaises(Refused):
                g.step()
            g.restore()
            self.assertEqual(g.step(frames=3600), end)
            g.restore(2)
            recording = g.recording()
        with StandaloneGame.replay(HOST, GAME, recording, state_only=True) as replay:
            self.assertEqual(replay.state()["end"], "lost")
            self.assertEqual(replay.state()["frame"], end["frame"])

    def test_continue_requires_win(self):
        with self.flight() as g:
            g.step(frames=4)
            before = g.state()
            with self.assertRaises(Refused):
                g.next_mission()
            self.assertEqual(g.state(), before)
            with self.assertRaises(ValueError):
                g.recording_page(mission=2)
            leg = g.recording()
        # A valid flight shape is not proof of a victory. Neither a gap nor
        # a setting change nor an unfinished mission can advance the pilot.
        for prior, mission in (([], 2), ([leg], 3), ([dict(leg, difficulty=2)], 2), ([leg], 2)):
            bad = dict(leg, format="openhellbender-campaign-1", mission=mission, previous=prior)
            with self.assertRaises(ValueError):
                StandaloneGame.replay(HOST, GAME, bad, state_only=True)

    def test_continue_mcp(self):
        if not ALL_MISSIONS:
            self.skipTest("Use --all-missions for a complete flight")
        with Client("--engine", "standalone", "--host", HOST, "--game", GAME, "--no-gpu") as c:
            call = c.call
            switches = []

            def watched(name, **request):
                reply = call(name, **request)
                if reply.get("action") == "shoot_switch":
                    switches.append(reply["guns_clear"])
                return reply

            end = fly(watched)
            self.assertEqual(end["end"], "won")
            self.assertIn(True, switches)
            first = call("ohb_recording")
            call("ohb_save")
            start = call("ohb_next_mission")
            self.assertEqual((start["start"], start["campaign_start"], start["mission"], start["frame"]),
                             ("continue", 1, 2, 0))
            self.assertEqual(start["held"], [])
            self.assertEqual([x["data_hash"] for x in start["previous_wins"]], [end["data_hash"]])
            self.assertEqual(start["ammo"], end["ammo"])
            for key in ("ship_energy", "weapon_energy", "shield_energy"):
                self.assertEqual(start["ship"][key], end["ship"][key])
            self.assertEqual(start["ship"]["hull"], 100)
            with self.assertRaises(ToolError):
                call("ohb_restore")
            with self.assertRaises(ToolError):
                call("ohb_next_mission")
            first_page = call("ohb_recording", mission=1, limit=3)
            self.assertEqual(first_page["steps"], first["steps"][:3])
            self.assertEqual(first_page["data_hash"], end["data_hash"])
            self.assertEqual((first_page["first_mission"], first_page["last_mission"]), (1, 2))
            call("ohb_save")
            call("ohb_step", frames=15, tap=["next_objective"])
            self.assertEqual(call("ohb_restore")["data_hash"], start["data_hash"])
            call("ohb_step", frames=10, buttons=["accelerate"])
            live = call("ohb_state")
            second_page = call("ohb_recording", mission=2)
            recording = call("ohb_recording")
            self.assertEqual(recording, dict(second_page["header"], format="openhellbender-campaign-1",
                                             steps=second_page["steps"], previous=[first]))
            bad = deepcopy(recording)
            bad["previous"][0]["steps"][0]["data_hash"] = "0" * 16
            with self.assertRaises(ToolError):
                call("ohb_replay", recording=bad)
            self.assertEqual(call("ohb_review", frame=0)["data_hash"], start["data_hash"])
            self.assertEqual(call("ohb_review", mission=1, frame=0)["data_hash"], first["initial_hash"])
            with self.assertRaises(ToolError):
                call("ohb_replay", mission=3, frame=0)
            self.assertEqual(call("ohb_state"), live)
            checked = call("ohb_replay", recording=recording)
            self.assertEqual(checked["data_hash"], live["data_hash"])
            self.assertEqual(checked["previous_wins"], start["previous_wins"])
            self.assertEqual(call("ohb_recording"), recording)
            branched = call("ohb_replay", mission=1, frame=first["steps"][0]["frames"])
            self.assertEqual(branched["data_hash"], first["steps"][0]["data_hash"])
            self.assertEqual(call("ohb_recording"), dict(first, steps=first["steps"][:1]))

    def test_campaign(self):
        if not ALL_MISSIONS:
            self.skipTest("use --all-missions to load and replay each mission")
        recordings = []
        for mission, level in enumerate(LEVELS, 1):
            with self.subTest(level=level), self.flight(mission=mission, difficulty=mission % 4) as g:
                first = g.state()
                self.assertEqual(first["level"].lower(), level)
                self.assertEqual(first["level_index"], mission - 1)
                self.assertTrue(g.objectives())
                self.assertEqual(g.route()["objective"], first["objective"]["index"])
                self.assertTrue(g.things())
                g.save()
                g.step(frames=47, buttons=["accelerate", "left", "fire"], mouse=[50, -25],
                       tap=["map", "nav_computer", "headlight", "missile_lock", "next_weapon", "change_view"],
                       turn=.43, roll=-.6)
                g.save(2)
                cmd = dict(frames=201, buttons=["accelerate", "fire", "afterburner"], pitch=.3, turn=-.85)
                expected = g.step(**cmd)
                self.assertEqual(g.restore(), first)
                g.restore(2)
                self.assertEqual(g.step(**cmd), expected)
                recordings.append(g.recording())
        for mission, recording in enumerate(recordings, 1):
            with self.subTest(replay=mission), StandaloneGame.replay(HOST, GAME, recording, state_only=True) as g:
                self.assertEqual(g.recording(), recording)
        print("Campaign input and state digest", digest(json.dumps(recordings, sort_keys=True).encode()))

    def test_picture(self):
        if NO_GPU:
            self.skipTest("state only")
        # First match an ordinary offscreen flight without any instruments.
        with tempfile.TemporaryDirectory() as folder:
            frames = Path(folder) / "frames.bgra"
            subprocess.run([HOST, "--game", GAME, "--size", "320x200", "--view", "cockpit", "--antialias", "1",
                            "--textures", "smooth", "--run", "0.075", "--hold", "faster@0:1000", "--frames", frames],
                           cwd=folder, timeout=60, check=True, capture_output=True)
            raw = frames.read_bytes()
            self.assertEqual(len(raw), 320 * 200 * 4 * 3)
            raw = raw[-320 * 200 * 4:]               # 30 Hz capture after ticks 1, 3 and 5
            rgb = bytearray(320 * 200 * 3)
            rgb[::3], rgb[1::3], rgb[2::3] = raw[2::4], raw[1::4], raw[::4]
        with self.flight(state_only=False, size=(320, 200), display=False) as g:
            g.step(frames=5, buttons=["accelerate"])
            self.assertEqual(digest(g.image()[3]), digest(rgb))
        # At rest the cockpit compass and distance should already agree
        # with the first update. At tick zero both used to read as zero.
        with self.flight(state_only=False, size=(640, 480)) as g:
            distance = (320, 24, 64, 17)
            compass = (527, 22, 56, 48)
            first = [g.image(crop=c)[3] for c in (distance, compass)]
            self.assertTrue(all(len(set(pixels)) > 4 for pixels in first))
            g.step(frames=1)
            self.assertEqual([g.image(crop=c)[3] for c in (distance, compass)], first)
        # Combat at the moment of a flash. The flight save alone omits
        # its light. Reading at a different cadence must not change the picture.
        with self.flight(state_only=False, difficulty=3, camera="behind", size=(480, 320), picture="clear") as g:
            taps = [["servo_kinetic"], ["viper_missile"], ["valkyrie"], ["dead_on_missile"], ["cruise_missile"],
                    ["change_view", "headlight", "map"]]
            for i, n in enumerate((1, 3, 5, 7, 10, 15, 29, 61, 83)):
                g.step(frames=n, buttons=["accelerate", "fire"], tap=taps[i % len(taps)], pitch=.23, turn=.64, roll=.15)
                before = g.state()
                pixels = digest(g.image()[3])
                self.assertEqual(before, g.state())
            self.assertEqual(before["frame"], 214)
            g.save()
            g.step(frames=1)
            self.assertEqual(g.restore(), before)
            self.assertEqual(digest(g.image()[3]), pixels)
            recording = g.recording()
        with StandaloneGame.replay(HOST, GAME, recording) as replay:
            self.assertEqual(digest(replay.image()[3]), pixels)
            self.assertEqual(replay.state(), before)

    def test_pursuit(self):
        # Like test_agent_flight.hunt, steer only from the observations.
        # This exercises sorting, bearings, the missile lock and live target removal.
        with Client("--engine", "standalone", "--host", HOST, "--game", GAME, "--no-gpu") as c:
            def fighters():
                return c.call("ohb_things", nearest=100, flying=True)["things"]

            def stick(n):
                return max(-1, min(1, n))

            c.call("ohb_start", width=640, height=480)
            s = c.call("ohb_step", frames=90, buttons=["accelerate"], tap=["viper_missile"])
            prey = next(t for t in fighters() if t["y"] > 30)
            self.assertEqual(prey["health"], 100)
            locked = False
            for _ in range(80):
                t = next((row for row in fighters() if row["index"] == prey["index"]), None)
                if t is None:
                    break
                climb = math.degrees(math.atan2(t["height"], max(t["distance"], .1))) - s["ship"]["pitch"]
                ahead = abs(t["bearing"]) < 8 and abs(climb) < 8 and t["distance"] < 60
                missiles = s["ammo"].get("Viper Missile", 0)
                if s["target"] and s["target"]["index"] == t["index"]:
                    locked = True
                tap = ["missile_lock"] if ahead and not s["target"] and missiles else ["fire"] if ahead and missiles else []
                s = c.call("ohb_step", frames=12, buttons=["fire"] if ahead and not missiles else [], tap=tap,
                           turn=stick(t["bearing"] / 25), pitch=stick(climb / 20))
            else:
                self.fail("The pursuit failed to reach its target")
            self.assertTrue(locked)
            self.assertLess(s["ammo"].get("Viper Missile", 0), 5)
            self.assertEqual(c.call("ohb_replay")["data_hash"], s["data_hash"])

    def test_examples(self):
        # Register one input file, then work with its short name. An MCP
        # client needs neither the full JSON nor access to the recording path.
        with self.flight() as g:
            for _ in range(3):
                g.step(frames=5, tap=["next_objective"])
                g.step(frames=5)
            recording, expected = g.recording(), g.state()
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "flight inputs.json"
            path.write_text(json.dumps(recording), encoding="utf-8")
            with Client("--engine", "standalone", "--host", HOST, "--game", GAME, "--no-gpu",
                        "--recording", "tour", path) as c:
                self.assertIn("tour", c.info["instructions"])
                schemas = {t["name"]: t["inputSchema"]["properties"] for t in c.request("tools/list")["tools"]}
                for name in ("ohb_replay", "ohb_review"):
                    self.assertEqual(schemas[name]["example"]["enum"], ["tour"])
                path.unlink()  # the operator's files were read once, at server startup
                call = c.call
                self.assertEqual(call("ohb_review", example="tour", frame=13)["verified_through"], 15)
                with self.assertRaises(ToolError):
                    call("ohb_state")
                call("ohb_start", mission=2)
                live = call("ohb_state")
                call("ohb_save")
                self.assertEqual(call("ohb_review", example="tour", frame=30)["data_hash"], expected["data_hash"])
                for bad in (str(path), "missing", ""):
                    with self.assertRaises(ToolError):
                        call("ohb_replay", example=bad)
                with self.assertRaises(ToolError):
                    call("ohb_replay", example="tour", recording=recording)
                self.assertEqual(call("ohb_state"), live)
                self.assertEqual(call("ohb_restore"), live)
                self.assertEqual(call("ohb_replay", example="tour")["verified_steps"], 6)
                self.assertEqual(call("ohb_recording"), recording)
                self.assertEqual(call("ohb_state"), expected)
                page = call("ohb_events", types=["objective"], limit=2)
                self.assertEqual([e["frame"] for e in page["events"]], [1, 11])
                self.assertEqual(page["next_after"], 11)
                tail = call("ohb_events", types=["objective"], after=page["next_after"])
                self.assertEqual([e["frame"] for e in tail["events"]], [21])
                self.assertIsNone(tail["next_after"])
                for bad in ({"after": 31}, {"limit": 0}, {"types": ["bad"]}, {"types": ["lock", "lock"]}):
                    with self.assertRaises(ToolError):
                        call("ohb_events", **bad)
                self.assertEqual(call("ohb_state"), expected)
                call("ohb_replay", frame=10)
                self.assertEqual(len(call("ohb_events", types=["objective"])["events"]), 1)
                self.assertEqual(call("ohb_review", frame=9)["frame"], 9)

    def test_mcp(self):
        base = {"ohb_start", "ohb_step", "ohb_state", "ohb_things", "ohb_mission", "ohb_log", "ohb_stop",
                "ohb_save", "ohb_restore", "ohb_recording", "ohb_replay", "ohb_route", "ohb_review", "ohb_events",
                "ohb_radar", "ohb_pickups", "ohb_next_mission", "ohb_clearance"}
        for pictures in ([False] if NO_GPU else [False, True]):
            extra = [] if pictures else ["--no-gpu"]
            if HOST.stem.lower() != "openhellbender" or not pictures:
                extra += ["--engine", "standalone"]
            with self.subTest(pictures=pictures), Client("--host", HOST, "--game", GAME, *extra) as c:
                call = c.call
                tools = {t["name"]: t["inputSchema"]["properties"] for t in c.request("tools/list")["tools"]}
                self.assertEqual(set(tools), base | ({"ohb_view"} if pictures else set()))
                self.assertEqual("view" in tools["ohb_step"], pictures)
                self.assertEqual("view" in tools["ohb_review"], pictures)
                self.assertNotIn("example", tools["ohb_replay"])
                self.assertEqual(c.request("ping"), {})
                self.assertEqual(c.receive(c.start_call("ohb_read"))["error"]["code"], -32602)
                for tool, values in (("ohb_state", {}), ("ohb_start", {"mission": 24}), ("ohb_start", {"game": "."})):
                    with self.assertRaises(ToolError):
                        call(tool, **values)
                if pictures:
                    with self.assertRaisesRegex(ToolError, "antialias"):
                        call("ohb_start", antialias=3)
                start = call("ohb_start", width=640, height=480)
                self.assertIn("accelerate", start["buttons"])
                self.assertIn("damage", start["step_events"])
                self.assertIn("moving_terrain", start["step_events"])
                self.assertFalse(start["ship"]["moving_terrain"] or start["ship"]["crushed"])
                self.assertEqual(call("ohb_route"), call("ohb_route", objective=1))
                self.assertEqual(call("ohb_radar", nearest=1)["frame"], 0)
                self.assertEqual(len(call("ohb_clearance")["probes"]), 18)
                self.assertEqual(call("ohb_clearance", offsets=[[0, 0.25, 0]])["probes"][0]["free"], 0.25)
                with self.assertRaises(ToolError):
                    call("ohb_clearance", offsets=[[0, 0, 0]])
                self.assertIn("pickups", call("ohb_pickups", category="repair"))
                for tool, options in (("ohb_route", {"gate": [0, 0, 999]}), ("ohb_route", {"gate": [0]}),
                                      ("ohb_radar", {"armed": "yes"}), ("ohb_pickups", {"category": "bad"})):
                    with self.assertRaises(ToolError):
                        call(tool, **options)
                with self.assertRaises(ToolError):
                    call("ohb_route", objective=1, actor=0)
                self.assertEqual(start["pictures"], pictures)
                paused = call("ohb_state")
                self.assertLessEqual(paused.items(), start.items())
                self.assertEqual(paused["objective"], call("ohb_mission")["objectives"][1])
                self.assertTrue(all(t["flies"] for t in call("ohb_things", flying=True)["things"]))
                for bad in ({"until": ["lock", "lock"]}, {"until": ["go"]}, {"frames": 0}, {"buttons": ["accelerate", "faster"]}, {"tap": ["no_such_key"]},
                            {"roll": 1.01}, {"mouse": [1]}, {"click": [0, 0]}, {"text": "go"}):
                    with self.assertRaises(ToolError):
                        call("ohb_step", **bad)
                if not pictures:
                    with self.assertRaises(ToolError):
                        call("ohb_step", view=True)
                self.assertEqual(paused, call("ohb_state"))
                call("ohb_save")
                one = call("ohb_step", frames=90, tap=["next_objective"], until=["objective"])
                self.assertEqual(one["stopped_on"], ["objective"])
                self.assertEqual(one["events"]["objective"], 1)
                self.assertEqual(call("ohb_restore"), paused)
                s = call("ohb_step", frames=37, turn=.3, buttons=["accelerate", "fire"], mouse=[45, 3])
                self.assertEqual(s["frame"], 37)
                self.assertEqual(call("ohb_save", slot=2)["frame"], 37)
                args = dict(milliseconds=500, center=True, tap=["headlight", "change_view"])
                out = call("ohb_step", **args, **({"view": True} if pictures else {}))
                expected = call("ohb_state")
                self.assertEqual(expected["frame"], 67)
                if pictures:
                    step, label, (w, h, rgb) = out
                    self.assertEqual((w, h), (640, 480))
                    self.assertEqual(step["advanced_frames"], HZ // 2)
                    self.assertIn("Frame 67", label)
                    self.assertGreater(len(set(rgb)), 32)
                    _, (cw, ch, crop) = call("ohb_view", crop=[11, 12, 43, 15])
                    self.assertEqual((cw, ch), (43, 15))
                    self.assertEqual(crop, b"".join(rgb[(w*y+11)*3:(w*y+54)*3] for y in range(12, 27)))
                    self.assertEqual(call("ohb_view", width=160)[1][:2], (160, 120))
                    with self.assertRaises(ToolError):
                        call("ohb_view", crop=[600, 0, 80, 80])
                recording = call("ohb_recording")
                page = call("ohb_recording", limit=1)
                last = call("ohb_recording", offset=page["next_offset"])
                self.assertEqual(last["offset"], 1)
                self.assertIsNone(last["next_offset"])
                self.assertEqual(last["total_steps"], 2)
                self.assertEqual(last["data_hash"], expected["data_hash"])
                self.assertEqual({**page["header"], "steps": page["steps"] + last["steps"]}, recording)
                with self.assertRaises(ToolError):
                    call("ohb_recording", offset=3)
                with self.assertRaises(ToolError):
                    call("ohb_recording", limit=401)
                report = call("ohb_review", frame=42, nearest=2)
                self.assertEqual((report["frame"], len(report["things"])), (42, 2))
                self.assertEqual((report["verified_steps"], report["verified_through"]), (2, 67))
                self.assertEqual(call("ohb_review", frame=0)["data_hash"], start["data_hash"])
                self.assertEqual(call("ohb_review", frame=37)["verified_steps"], 1)
                if pictures:
                    review, label, shot = call("ohb_review", frame=67, view=True)
                    self.assertEqual(shot, (640, 480, rgb))
                    self.assertIn("Frame 67", label)
                    self.assertEqual(review["data_hash"], expected["data_hash"])
                else:
                    with self.assertRaises(ToolError):
                        call("ohb_review", frame=0, view=True)
                for bad in ({}, {"frame": -1}, {"frame": 68}):
                    with self.assertRaises(ToolError):
                        call("ohb_review", **bad)
                self.assertEqual(call("ohb_recording"), recording)
                self.assertEqual(call("ohb_state"), expected)
                self.assertEqual(call("ohb_restore", slot=2)["frame"], 37)
                call("ohb_step", **args)
                self.assertEqual(call("ohb_state"), expected)
                wrong = deepcopy(recording)
                wrong["steps"][-1]["tap"].append("map")
                with self.assertRaisesRegex(ToolError, "step 2"):
                    call("ohb_replay", recording=wrong)
                self.assertEqual(call("ohb_state"), expected)
                self.assertEqual(call("ohb_replay")["verified_steps"], 2)
                with self.assertRaises(ToolError):
                    call("ohb_restore", slot=2)
                self.assertEqual(call("ohb_replay", frame=42)["data_hash"], report["data_hash"])
                self.assertEqual(call("ohb_recording")["steps"][-1]["frames"], 5)
                self.assertEqual(call("ohb_replay")["verified_through"], 42)
                self.assertTrue(call("ohb_stop")["stopped"])
                self.assertEqual(call("ohb_replay", recording=recording)["verified_steps"], 2)
                self.assertEqual(call("ohb_state"), expected)
                if pictures:
                    self.assertEqual(digest(call("ohb_view")[1][2]), digest(rgb))
                # Leave this flight open. The client closes stdin and waits for the server.


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--no-gpu", action="store_true")
    parser.add_argument("--all-missions", action="store_true")
    args = parser.parse_args()
    HOST, GAME = args.host.resolve(), args.game.resolve()
    NO_GPU, ALL_MISSIONS = args.no_gpu, args.all_missions
    unittest.main(argv=[__file__], verbosity=2)
