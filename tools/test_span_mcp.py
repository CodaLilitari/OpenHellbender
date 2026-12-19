"""Compare real software drawer paths through independent stdio MCP servers."""
import argparse
import asyncio
import base64
from contextlib import AsyncExitStack
import hashlib
from io import BytesIO
import json
from pathlib import Path
import sys

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client
from PIL import Image


async def connect(stack, options, host, drawer):
    args = ["-B", str(Path(__file__).with_name("ohb_mcp.py")), "--host", str(host),
            "--game", str(options.game)]
    if options.ini:
        args.extend(("--ini", str(options.ini)))
    if drawer:
        args.extend(("--span-drawer", drawer))
    if options.replay:
        args.extend(("--span-replay", options.replay))
    params = StdioServerParameters(command=sys.executable, args=args)
    streams = await stack.enter_async_context(stdio_client(params))
    client = await stack.enter_async_context(ClientSession(*streams))
    await client.initialize()
    names = {t.name for t in (await client.list_tools()).tools}
    if not {"ohb_start", "ohb_step", "ohb_state", "ohb_view", "ohb_stop"} <= names:
        raise RuntimeError(f"Missing MCP tools on {drawer or 'baseline'}")
    return client


async def call(client, tool, **args):
    reply = await client.call_tool(tool, args)
    if reply.isError:
        raise RuntimeError(f"{tool} failed: {reply.content[0].text[:300]}")
    if tool != "ohb_view":
        return reply.structuredContent or json.loads(reply.content[0].text)
    label, item = reply.content
    if item.type != "image" or item.mimeType != "image/png":
        raise RuntimeError("Expected a PNG")
    with Image.open(BytesIO(base64.b64decode(item.data, validate=True))) as image:
        image.load()
        if image.format != "PNG" or image.mode != "RGB" or image.size != (640, 480):
            raise RuntimeError(f"Unexpected software capture {image.format} {image.mode} {image.size}")
        return label.text, image.tobytes()


def compare_rgb(expected, actual, frame, source):
    if expected != actual:
        byte = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
        pixel, channel = divmod(byte, 3)
        y, x = divmod(pixel, 640)
        raise RuntimeError(f"{source} frame {frame} ({x}, {y}) {'RGB'[channel]} "
                           f"expected {expected[byte]} got {actual[byte]}")


async def exercise(options):
    digest = hashlib.sha256()
    pictures = set()
    samples = total = active_steps = 0
    async with AsyncExitStack() as stack:
        clients = {d: await connect(stack, options, options.host, d) for d in ("native", "lifted")}
        if options.baseline:
            clients["baseline"] = await connect(stack, options, options.baseline, None)

        async def all_calls(tool, **args):
            return await asyncio.gather(*(call(c, tool, **args) for c in clients.values()))

        async def measure(tool, **args):
            nonlocal samples, total, previous, active_steps
            states = await all_calls(tool, **args)
            observed = await all_calls("ohb_state")
            for state, current in zip(states, observed):
                if {k: state[k] for k in current} != current:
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
            views = await all_calls("ohb_view", enhanced=False)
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

        async def stop():
            if not all(result["stopped"] for result in await all_calls("ohb_stop")):
                raise RuntimeError("Missing stop acknowledgement")

        previous = 0
        initial = await measure("ohb_start", mode="software", start="new")
        if not previous or len(set(initial[1])) < 3:
            raise RuntimeError("No textured spans or blank start")
        if options.replay:
            state = initial[0]
            drawn = set()
            while state["level_index"] != 23:
                level, count = state["level_index"], previous
                state, _ = await measure("ohb_step", milliseconds=1000, frames=1)
                if level == state["level_index"] and previous > count:
                    drawn.add(level)
            if drawn != set(range(23)) or state["frame"] - initial[0]["frame"] != samples - 1:
                raise RuntimeError(f"Incomplete sweep, levels with drawer calls: {sorted(drawn)}")
            await stop()
            print(f"span MCP {options.replay} passed: {len(clients)} hosts, "
                  f"frames {initial[0]['frame']}..{state['frame']}, {samples} comparisons, "
                  f"{active_steps} single steps with drawer calls across {len(drawn)} levels, "
                  f"{total} calls per counted host, RGB SHA-256 {digest.hexdigest()}", flush=True)
            return
        coast, coast_image = await measure("ohb_step", milliseconds=1000)
        await stop()
        previous = 0
        if await measure("ohb_start", mode="software", start="new") != initial:
            raise RuntimeError("Restart diverged")
        turn, turn_image = await measure("ohb_step", milliseconds=1000, buttons=["right", "accelerate"])
        if coast_image == turn_image or coast["turn_a"] == turn["turn_a"]:
            raise RuntimeError("Input control failed to change the picture and turn state")
        before = previous
        for held in (["right", "accelerate"], ["accelerate", "fire"], ["up", "fire"],
                     ["left", "accelerate"], [], ["down", "left"], ["decelerate", "fire"],
                     ["right"], ["up", "accelerate", "fire"], []):
            for _ in range(options.frames_per_input):
                await measure("ohb_step", milliseconds=1000, frames=1, buttons=held)
        if previous <= before:
            raise RuntimeError("No spans during the flight sequence")
        await stop()
        if options.demo:
            previous = 0
            await measure("ohb_start", mode="software", start="demo")
            for _ in range(20):
                await measure("ohb_step", milliseconds=1000)
            if not previous:
                raise RuntimeError("No demo spans")
            await stop()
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
    asyncio.run(exercise(options))
