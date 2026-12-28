"""Verify solo wins through the standalone MCP server, without changing player files.

Supply --recordings DIR with mission01.json through mission23.json for separate
starts, or --campaign FILE for a single continuous run. Each file comes from
ohb_recording. Use --missions 1 7 23 to check a subset of separate starts.
Each line of output is a JSON result. A missing, incomplete, mismatched or
losing flight fails the run. The game needs the player's own installed data.
"""
import argparse
import hashlib
import json
from pathlib import Path

if __package__:
    from .mcp_client import Client, ToolError
    from .standalone_agent import CAMPAIGN, FORMAT, recording_frames
else:
    from mcp_client import Client, ToolError
    from standalone_agent import CAMPAIGN, FORMAT, recording_frames


def verify(host, game, path, mission=None):
    """Return one result per verified win. With no mission, require all 23 in order."""
    raw = path.read_bytes()
    flight = json.loads(raw)
    ticks = recording_frames(flight)
    campaign = mission is None
    legs = [*flight.get("previous", []), flight]
    if campaign:
        if flight["format"] != CAMPAIGN or len(legs) != 23:
            raise ValueError("Expected one campaign from mission 1 through 23")
    elif flight["format"] != FORMAT or flight["mission"] != mission:
        raise ValueError(f"Expected a fresh start of mission {mission}")
    if flight["difficulty"] != 1 or not flight["steps"]:
        raise ValueError("Expected a nonempty recording on the default difficulty")
    # Register at launch. Neither the game nor its MCP tools take a client-provided path.
    with Client("--engine", "standalone", "--host", host, "--game", game,
                "--recording", "win", path, "--no-gpu") as client:
        pending = client.start_call("ohb_replay", example="win")
        end = client.finish_call(pending, seconds=1800 if campaign else 300)
        if (end["campaign_start"] != legs[0]["mission"] or end["in_flight"]
                or end["verified_through"] != ticks or end["verified_steps"] != len(flight["steps"])):
            raise ValueError("Replay did not verify the entire flight")
        if end["mission"] == 23:
            try:
                client.call("ohb_next_mission")
            except ToolError as error:
                if "No more campaign missions" not in str(error):
                    raise
            else:
                raise ValueError("The last mission must not advance")
        if path.read_bytes() != raw:
            raise ValueError("Recording changed during verification")
    results = end["previous_wins"] + [{**end, "hull": end["ship"]["hull"], "steps": end["verified_steps"]}]
    if len(results) != len(legs):
        raise ValueError("Replay omitted a mission")
    stamp = hashlib.sha256(raw).hexdigest()
    rows = []
    for result, leg in zip(results, legs):
        n = leg["mission"]
        if (result["mission"] != n or result["difficulty"] != 1 or result["end"] != "won" or result["failed"]
                or result["frame"] != sum(s["frames"] for s in leg["steps"]) or result["steps"] != len(leg["steps"])
                or result["data_hash"] != leg["steps"][-1]["data_hash"]):
            raise ValueError(f"Expected a verified win in mission {n}, got {result['end']} at {result['frame']}")
        fields = ("mission", "level", "difficulty", "end", "steps", "hull", "wards_lost", "destroyed", "data_hash")
        rows.append({**{k: result[k] for k in fields}, "ticks": result["frame"], "sha256": stamp,
                     "run": "campaign" if campaign else "individual"})
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", required=True, type=Path)
    parser.add_argument("--game", required=True, type=Path)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--recordings", type=Path)
    group.add_argument("--campaign", type=Path)
    parser.add_argument("--missions", type=int, nargs="+", choices=range(1, 24))
    args = parser.parse_args()
    if args.campaign and args.missions:
        parser.error("--campaign always checks every mission")
    missions = args.missions or range(1, 24)
    if len(set(missions)) != len(missions):
        parser.error("List each mission only once")
    errors = 0
    for n in [None] if args.campaign else missions:
        path = args.campaign or args.recordings / f"mission{n:02}.json"
        try:
            rows = verify(args.host, args.game, path, n)
        except (OSError, RuntimeError, ValueError) as error:
            rows = [{"mission": n, "error": str(error)}]
            errors += 1
        for row in rows:
            print(json.dumps(row, sort_keys=True), flush=True)
    return int(bool(errors))


if __name__ == "__main__":
    raise SystemExit(main())
