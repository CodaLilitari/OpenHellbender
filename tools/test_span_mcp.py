"""Compare real software drawer paths through independent stdio MCP servers."""
import argparse
import hashlib
from pathlib import Path

if __package__:
    from .mcp_client import Client
else:
    from mcp_client import Client


def connect(options, host, drawer):
    args = ["--host", host, "--game", options.game]
    if options.ini:
        args.extend(("--ini", options.ini))
    if drawer:
        args.extend(("--span-drawer", drawer))
    if options.replay:
        args.extend(("--span-replay", options.replay))
    return Client(*args)


def unpack(tool, reply):
    if tool != "ohb_view":
        return reply
    label, (width, height, rgb) = reply
    if (width, height) != (640, 480):
        raise RuntimeError(f"Unexpected software capture {width}x{height}")
    return label, rgb


def compare_rgb(expected, actual, frame, source):
    if expected != actual:
        byte = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
        pixel, channel = divmod(byte, 3)
        y, x = divmod(pixel, 640)
        raise RuntimeError(f"{source} frame {frame} ({x}, {y}) {'RGB'[channel]} "
                           f"expected {expected[byte]} got {actual[byte]}")


def exercise(options):
    digest = hashlib.sha256()
    pictures = set()
    samples = total = active_steps = 0
    clients = {}
    try:
        for drawer in ("native", "lifted"):
            clients[drawer] = connect(options, options.host, drawer)
        if options.baseline:
            clients["baseline"] = connect(options, options.baseline, None)

        def all_calls(tool, **args):              # the servers work side by side
            calls = [(c, c.start_call(tool, **args)) for c in clients.values()]
            return [unpack(tool, c.finish_call(number)) for c, number in calls]

        def measure(tool, **args):
            nonlocal samples, total, previous, active_steps
            states = all_calls(tool, **args)
            observed = all_calls("ohb_state")
            for state, current in zip(states, observed):
                if any(state[k] != current[k] for k in current):
                    raise RuntimeError("Step and pause point disagree")
            native = states[0].pop("native_spans")
            lifted = states[1].pop("lifted_spans")
            fallback = states[0].pop("lifted_spans")
            other = states[1].pop("native_spans")
            if native != lifted or fallback or other or native < previous:
                raise RuntimeError(f"Drawer counts native={native}/{fallback}, lifted={other}/{lifted}")
            if args.get("frames") == 1 and native > previous:
                active_steps += 1
            total += native - previous
            previous = native
            first = states[1]  # the explicitly lifted reference
            frame = first["frame"]
            if args.get("frames") == 1 and first["advanced_frames"] != 1:
                raise RuntimeError(f"Expected one presented frame at {frame}")
            if set(first["held"]) != set(args.get("buttons", [])):
                raise RuntimeError(f"Unexpected held keys at {frame}")
            views = all_calls("ohb_view", enhanced=False)
            label, rgb = views[1]
            if not label.startswith(f"Frame {frame} at {first['virtual_us']} us, "):
                raise RuntimeError(f"Stale picture at {frame}")
            for source, state, (description, pixels) in zip(clients, states, views):
                if description != label:
                    raise RuntimeError(f"{source} capture mismatch at {frame}")
                compare_rgb(rgb, pixels, frame, source)
                if state != first:
                    keys = [k for k in state.keys() | first.keys()
                            if k not in state or k not in first or state[k] != first[k]]
                    raise RuntimeError(f"{source} state mismatch at {frame}: {sorted(keys)}")
            samples += 1
            digest.update(rgb)
            pictures.add(hashlib.sha256(rgb).digest())
            if options.verbose or samples <= 4 or samples % 100 == 0:
                print(samples, label, "calls", native, "picture", first["picture_hash"],
                      "data", first["data_hash"], "level", first["level_index"], flush=True)
            return first, rgb

        def stop():
            if not all(result["stopped"] for result in all_calls("ohb_stop")):
                raise RuntimeError("Missing stop acknowledgement")

        previous = 0
        initial = measure("ohb_start", mode="software", start="new")
        if not previous or len(set(initial[1])) < 3:
            raise RuntimeError("No textured spans or blank start")
        if options.replay:
            state = initial[0]
            drawn = set()
            while state["level_index"] != 23:
                level, count = state["level_index"], previous
                state, _ = measure("ohb_step", milliseconds=1000, frames=1)
                if level == state["level_index"] and previous > count:
                    drawn.add(level)
            if drawn != set(range(23)) or state["frame"] - initial[0]["frame"] != samples - 1:
                raise RuntimeError(f"Incomplete sweep, levels with drawer calls: {sorted(drawn)}")
            stop()
            print(f"span MCP {options.replay} passed: {len(clients)} hosts, "
                  f"frames {initial[0]['frame']}..{state['frame']}, {samples} comparisons, "
                  f"{active_steps} single steps with drawer calls across {len(drawn)} levels, "
                  f"{total} calls per counted host, RGB SHA-256 {digest.hexdigest()}", flush=True)
            return
        coast, coast_image = measure("ohb_step", milliseconds=1000)
        stop()
        previous = 0
        if measure("ohb_start", mode="software", start="new") != initial:
            raise RuntimeError("Restart diverged")
        turn, turn_image = measure("ohb_step", milliseconds=1000, buttons=["right", "accelerate"])
        if coast_image == turn_image or coast["ship"]["heading"] == turn["ship"]["heading"]:
            raise RuntimeError("Input control failed to change the picture and turn state")
        before = previous
        for held in (["right", "accelerate"], ["accelerate", "fire"], ["up", "fire"],
                     ["left", "accelerate"], [], ["down", "left"], ["decelerate", "fire"],
                     ["right"], ["up", "accelerate", "fire"], []):
            for _ in range(options.frames_per_input):
                measure("ohb_step", milliseconds=1000, frames=1, buttons=held)
        if previous <= before:
            raise RuntimeError("No spans during the flight sequence")
        stop()
        if options.demo:
            previous = 0
            measure("ohb_start", mode="software", start="demo")
            for _ in range(20):
                measure("ohb_step", milliseconds=1000)
            if not previous:
                raise RuntimeError("No demo spans")
            stop()
    finally:
        for client in clients.values():
            client.close()
    print(f"span MCP passed: {len(clients)} hosts, {samples} comparisons, "
          f"{active_steps}/{options.frames_per_input * 10} single steps with drawer calls, "
          f"{len(pictures)} distinct RGB frames, {total} calls per counted host, "
          f"RGB SHA-256 {digest.hexdigest()}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True, help="Agent build with span counters")
    parser.add_argument("--baseline", type=Path, help="Optional earlier agent build without the replacement")
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--frames-per-input", type=int)
    parser.add_argument("--demo", action="store_true")
    parser.add_argument("--replay", choices=("campaign", "flight"),
                        help="Compare every frame from the first pause to the ending")
    parser.add_argument("--verbose", action="store_true")
    options = parser.parse_args()
    if options.replay and (options.demo or options.frames_per_input is not None):
        parser.error("Fixed replays supply their own inputs and start mode")
    if options.frames_per_input is None:
        options.frames_per_input = 3
    if not 1 <= options.frames_per_input <= 1000:
        parser.error("Choose 1 to 1000 frames per input")
    exercise(options)
